#if WITH_EDITOR
#include "DepotTests.h"
#include "DepotCharacter.h"
#include "DepotRange.h"
#include "DepotReloadNotify.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimTypes.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Engine/World.h"

void TickRuntimeTest(ADepotCharacter& Player, APlayerController& PC)
{
	auto Range = Player.GetWorld()->GetAuthGameMode<ADepotRange>();
	if(!Range)
	{
		return;
	}
	static int32 Step = 100;
	static int32 Magazine = 0, ReserveCap = 0, AfterMagOut = 0, Loaded = 0, Left = 0;
	auto Key = [&](FKey K, bool Down)
	{
		PC.InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0), K, Down ? IE_Pressed : IE_Released, Down ? 1.f : 0.f, false,
									   FPlatformTime::Cycles64()));
	};
	auto Fail = [&](const TCHAR* Where)
	{
		UE_LOG(LogTemp, Error, TEXT("RuntimeTest failed: %s phase=%d switching=%d ammo=%d reserve=%d"), Where, int32(Player.ReloadPhase),
			   Player.IsSwitching() ? 1 : 0, Player.Ammo, Player.Reserve);
		ensureAlways(false);
		Step = 999;
	};
	if(Step == 100)
	{
		auto Clip = Cast<UAnimSequence>(Player.Loadout->ReloadClip);
		if(!Clip)
		{
			Fail(TEXT("missing reload clip"));
			return;
		}
		auto HasEvent = [&](FName Name)
		{
			for(const FAnimNotifyEvent& Event : Clip->Notifies)
			{
				if(auto Notify = Cast<UDepotReloadNotify>(Event.Notify.Get()))
				{
					if(Notify->Event == Name)
					{
						return true;
					}
				}
			}
			return false;
		};
		auto AddEvent = [&](FName Name, float Fraction)
		{
			if(HasEvent(Name))
			{
				return;
			}
			FAnimNotifyEvent Event;
			Event.NotifyName = Name;
			auto Notify = NewObject<UDepotReloadNotify>(Clip);
			Notify->Event = Name;
			Event.Notify = Notify;
			Event.Link(Clip, Clip->GetPlayLength() * Fraction);
			Clip->Notifies.Add(Event);
		};
		AddEvent(TEXT("MagOut"), .35f);
		AddEvent(TEXT("MagIn"), .75f);
		AddEvent(TEXT("ReloadReady"), .999f);
		AddEvent(TEXT("ReloadCancelReady"), .20f);
		Clip->SortNotifies();
		Player.Loadout->CancelClip = Clip;
		Magazine = Player.WeaponComp->Stats.Magazine;
		ReserveCap = Player.WeaponComp->Stats.Reserve;
		AfterMagOut = ReserveCap;
		Loaded = Magazine;
		Left = ReserveCap - 1;
		Player.Ammo = Magazine - 1;
		Player.Reserve = ReserveCap;
		if(!Player.ReloadWeapon())
		{
			Fail(TEXT("start reload"));
			return;
		}
		Step = 101;
	}
	else if(Step == 101)
	{
		if(Player.ReloadPhase == EDepotReloadPhase::Stage2)
		{
			if(Player.Ammo != 0 || Player.Reserve != AfterMagOut)
			{
				Fail(TEXT("MagOut"));
				return;
			}
			Step = 102;
		}
	}
	else if(Step == 102)
	{
		if(Player.ReloadPhase == EDepotReloadPhase::Stage3)
		{
			if(Player.Ammo != Loaded || Player.Reserve != Left)
			{
				Fail(TEXT("MagIn"));
				return;
			}
			Step = 103;
		}
	}
	else if(Step == 103)
	{
		if(Player.ReloadPhase == EDepotReloadPhase::None)
		{
			if(Player.Ammo != Loaded || Player.Reserve != Left)
			{
				Fail(TEXT("ReloadReady"));
				return;
			}
			UE_LOG(LogTemp, Display, TEXT("RuntimeTest full reserve reload %d/%d"), Player.Ammo, Player.Reserve);
			Step = 104;
		}
	}
	else if(Step == 104)
	{
		Player.Ammo = 10;
		Player.Reserve = 40;
		if(!Player.ReloadWeapon())
		{
			Fail(TEXT("start cancel reload"));
			return;
		}
		Step = 105;
	}
	else if(Step == 105)
	{
		if(Player.ReloadPhase == EDepotReloadPhase::Stage1)
		{
			Key(EKeys::LeftMouseButton, true);
			Step = 106;
		}
	}
	else if(Step == 106)
	{
		if(Player.ReloadPhase == EDepotReloadPhase::CancelRecover)
		{
			Key(EKeys::LeftMouseButton, false);
			Step = 107;
		}
	}
	else if(Step == 107)
	{
		if(Player.ReloadPhase == EDepotReloadPhase::None)
		{
			if(Player.Ammo != 10 || Player.Reserve != 40)
			{
				Fail(TEXT("ReloadCancelReady"));
				return;
			}
			Step = 108;
		}
	}
	else if(Step == 108)
	{
		AfterMagOut = FMath::Min(ReserveCap, 50);
		Loaded = FMath::Min(Magazine, 50);
		Left = 50 - Loaded;
		Player.Ammo = 10;
		Player.Reserve = 40;
		if(!Player.ReloadWeapon())
		{
			Fail(TEXT("start stage two switch reload"));
			return;
		}
		Step = 109;
	}
	else if(Step == 109)
	{
		if(Player.ReloadPhase == EDepotReloadPhase::Stage2)
		{
			if(Player.Ammo != 0 || Player.Reserve != AfterMagOut)
			{
				Fail(TEXT("pre-switch MagOut"));
				return;
			}
			Player.BeginSwitch(1);
			Step = 110;
		}
	}
	else if(Step == 110)
	{
		if(!Player.IsSwitching())
		{
			if(Player.WeaponComp->Stats.Instance != Range->PlayerEquipment.Slots[1].Stats.Instance ||
			   Player.WeaponComp->Stats.Id != Range->PlayerEquipment.Slots[0].Stats.Id)
			{
				Fail(TEXT("switch to second weapon"));
				return;
			}
			Player.BeginSwitch(0);
			Step = 111;
		}
	}
	else if(Step == 111)
	{
		if(!Player.IsSwitching())
		{
			if(Player.ReloadPhase != EDepotReloadPhase::Stage2 || Player.Ammo != 0 || Player.Reserve != AfterMagOut)
			{
				Fail(TEXT("stage two resume"));
				return;
			}
			Step = 112;
		}
	}
	else if(Step == 112)
	{
		if(Player.ReloadPhase == EDepotReloadPhase::None)
		{
			if(Player.Ammo != Loaded || Player.Reserve != Left)
			{
				Fail(TEXT("stage two finish"));
				return;
			}
			Step = 113;
		}
	}
	else if(Step == 113)
	{
		Player.BeginSwitch(1);
		Step = 114;
	}
	else if(Step == 114)
	{
		if(!Player.IsSwitching())
		{
			if(Player.WeaponComp->Stats.Instance != Range->PlayerEquipment.Slots[1].Stats.Instance ||
			   Player.Ammo != Player.WeaponComp->Stats.Magazine || Player.Reserve != Player.WeaponComp->Stats.Reserve ||
			   !Player.WeaponComp->Stats.EquippedParts.Contains(TEXT("mag-ext")) || Player.WeaponComp->Stats.Parts.Contains(TEXT("Extended")))
			{
				Fail(TEXT("second same-model weapon fresh"));
				return;
			}
			Player.Ammo = 7;
			Player.Reserve = 3;
			Player.BeginSwitch(0);
			Step = 115;
		}
	}
	else if(Step == 115)
	{
		if(!Player.IsSwitching())
		{
			if(Player.WeaponComp->Stats.Instance != Range->PlayerEquipment.Slots[0].Stats.Instance || Player.Ammo != Loaded ||
			   Player.Reserve != Left)
			{
				Fail(TEXT("first same-model weapon state"));
				return;
			}
			Player.BeginSwitch(1);
			Step = 116;
		}
	}
	else if(Step == 116)
	{
		if(!Player.IsSwitching())
		{
			if(Player.WeaponComp->Stats.Instance != Range->PlayerEquipment.Slots[1].Stats.Instance || Player.Ammo != 7 || Player.Reserve != 3)
			{
				Fail(TEXT("second same-model weapon state"));
				return;
			}
			Step = 999;
			UE_LOG(LogTemp, Display, TEXT("RuntimeTest passed"));
		}
	}
}
#endif
