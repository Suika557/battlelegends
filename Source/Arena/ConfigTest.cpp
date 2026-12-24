#include "DepotCharacter.h"
#if WITH_EDITOR
#include "DepotTests.h"
#include "Yard.h"
#include "DepotWeapon.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"
#include "Components/SkeletalMeshComponent.h"

void TickConfigTest(ADepotCharacter& Player, APlayerController& PC, const FString& Scenario)
{
	static int32 Frame = 0;
	auto Mode = Player.GetWorld()->GetAuthGameMode<AYardMode>();
	if(!Mode)
	{
		return;
	}
	++Frame;
	bool bPassed = true;
	auto Check = [&](bool bCondition)
	{
		if(!bCondition)
		{
			bPassed = false;
		}
		ensureAlways(bCondition);
	};
	auto Key = [&](FKey K, bool Down)
	{
		PC.InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0), K, Down ? IE_Pressed : IE_Released, Down ? 1.f : 0.f, false,
									   FPlatformTime::Cycles64()));
	};
	if(Scenario == TEXT("EmptyRangeMove"))
	{
		if(Frame == 20)
		{
			Check(!Player.HasWeapon() && Player.Ammo == 0 && Player.Reserve == 0 && Player.Loadout != nullptr);
			Key(EKeys::W, true);
			Key(EKeys::LeftShift, true);
		}
		else if(Frame == 60)
		{
			Check(Player.GetVelocity().Size2D() > 500.f);
			Key(EKeys::W, false);
			Key(EKeys::LeftShift, false);
			Key(EKeys::LeftControl, true);
		}
		else if(Frame == 90)
		{
			Check(Player.bIsCrouched);
			Key(EKeys::LeftControl, false);
		}
		else if(Frame == 110)
		{
			Check(!Player.bIsCrouched);
			Key(EKeys::SpaceBar, true);
		}
		else if(Frame == 112)
		{
			Key(EKeys::SpaceBar, false);
		}
		else if(Frame == 118)
		{
			Check(Player.GetVelocity().Z > 0.f);
		}
		else if(Frame == 120)
		{
			if(bPassed)
			{
				UE_LOG(LogTemp, Display, TEXT("ConfigTest %s passed"), *Scenario);
			}
			else
			{
				UE_LOG(LogTemp, Error, TEXT("ConfigTest %s failed"), *Scenario);
			}
		}
		return;
	}
	if(Scenario == TEXT("BreathTime"))
	{
		if(Frame == 20)
		{
			Check(FMath::IsNearlyEqual(Player.WeaponComp->Stats.BreathTime, 26., 1.e-6) && Player.Breath == 100.f);
			Key(EKeys::RightMouseButton, true);
			Key(EKeys::LeftShift, true);
		}
		else if(Frame == 30)
		{
			Key(EKeys::LeftMouseButton, true);
		}
		else if(Frame == 31)
		{
			Key(EKeys::LeftMouseButton, false);
		}
		else if(Frame == 65)
		{
			Check(Player.Breath > 91.8f && Player.Breath < 92.8f && Player.Ammo == Player.WeaponComp->Stats.Magazine - 1);
			Key(EKeys::RightMouseButton, false);
			Key(EKeys::LeftShift, false);
		}
		else if(Frame == 70)
		{
			if(bPassed)
			{
				UE_LOG(LogTemp, Display, TEXT("ConfigTest %s passed"), *Scenario);
			}
			else
			{
				UE_LOG(LogTemp, Error, TEXT("ConfigTest %s failed"), *Scenario);
			}
		}
		return;
	}
	if(Scenario == TEXT("MatchRespawn"))
	{
		if(Frame == 20)
		{
			ADepotCharacter* Killer = nullptr;
			for(auto Fighter : Mode->Fighters)
			{
				if(Fighter && Fighter != &Player && Fighter->Team() != Player.Team())
				{
					Killer = Fighter;
					break;
				}
			}
			Check(Killer != nullptr);
			if(Killer)
			{
				Mode->Eliminate(&Player, Killer);
			}
		}
		else if(Frame == 160)
		{
			Check(Player.HP > 0 && Player.Ammo == Player.WeaponComp->Stats.Magazine && Player.Reserve == Player.WeaponComp->Stats.Reserve &&
				  Player.WeaponComp->Slot == 0 && Mode->PlayerEquipment.Slots[0].IsValid());
			if(bPassed)
			{
				UE_LOG(LogTemp, Display, TEXT("ConfigTest %s passed"), *Scenario);
			}
			else
			{
				UE_LOG(LogTemp, Error, TEXT("ConfigTest %s failed"), *Scenario);
			}
		}
		return;
	}
	if(Frame != 20)
	{
		return;
	}
	if(Scenario == TEXT("BadDefault"))
	{
		Check(Mode->IsBalanceFatal() && Mode->Fighters.IsEmpty());
		UE_LOG(LogTemp, Display, TEXT("ConfigTest bad default fatal=%d fighters=%d"), Mode->IsBalanceFatal() ? 1 : 0, Mode->Fighters.Num());
	}
	else if(Scenario == TEXT("BadPersonal"))
	{
		const FDepotStats* Gun = Mode->Balance.Find(0, false);
		const bool bNotice = !Mode->BalanceNotice.IsEmpty() && Player.GetWorld()->GetTimeSeconds() < Mode->BalanceNoticeUntil;
		Check(!Mode->IsBalanceFatal() && Gun && Mode->Balance.MaxHealth == 100 && Gun->Damage == 32 && Gun->Magazine == 30 && Gun->Reserve == 90 &&
			  bNotice);
		UE_LOG(LogTemp, Display, TEXT("ConfigTest bad personal fatal=%d damage=%d notice=%d"), Mode->IsBalanceFatal() ? 1 : 0, Gun ? Gun->Damage : 0,
			   bNotice ? 1 : 0);
	}
	else if(Scenario == TEXT("EmptyMatch"))
	{
		Check(Mode->IsMatchEntryBlocked() && Mode->Fighters.IsEmpty() && Mode->ResolvePlayerSlot(0) == INDEX_NONE &&
			  Mode->ResolvePlayerSlot(1) == INDEX_NONE);
		Player.ConfigureWeapon();
		Check(!Player.HasWeapon() && Player.Ammo == 0 && Player.Reserve == 0 && Player.Loadout != nullptr);
		UE_LOG(LogTemp, Display, TEXT("ConfigTest empty match blocked=%d weapons=%d loadout=%d"), Mode->IsMatchEntryBlocked() ? 1 : 0,
			   Player.HasWeapon() ? 1 : 0, Player.Loadout ? 1 : 0);
	}
	else if(Scenario == TEXT("EmptyRange"))
	{
		Check(Mode->AllowsUnarmed() && !Mode->IsMatchEntryBlocked() && !Player.HasWeapon() && Player.Ammo == 0 && Player.Reserve == 0 &&
			  Player.Loadout != nullptr && Player.HP > 0 && Mode->ResolvePlayerSlot(0) == INDEX_NONE && Mode->ResolvePlayerSlot(1) == INDEX_NONE &&
			  !Player.BeginSwitch(0));
		UE_LOG(LogTemp, Display, TEXT("ConfigTest empty range hp=%d loadout=%d weapon=%d"), Player.HP, Player.Loadout ? 1 : 0, Player.HasWeapon() ? 1 : 0);
	}
	else if(Scenario == TEXT("OneSlot"))
	{
		Check(Player.WeaponComp->Slot == 0 && Player.WeaponComp->Stats.Instance == TEXT("oneslot-a") && Player.Ammo == Player.WeaponComp->Stats.Magazine &&
			  Player.Reserve == Player.WeaponComp->Stats.Reserve && Mode->ResolvePlayerSlot(1) == 0 && !Player.BeginSwitch(1));
		UE_LOG(LogTemp, Display, TEXT("ConfigTest one slot weapon=%s ammo=%d reserve=%d"), *Player.WeaponComp->Stats.Instance, Player.Ammo, Player.Reserve);
	}
	else if(Scenario == TEXT("SecondSlot"))
	{
		Check(Player.WeaponComp->Slot == 1 && Player.WeaponComp->Stats.Instance == TEXT("secondslot-b") &&
			  Player.Ammo == Player.WeaponComp->Stats.Magazine && Player.Reserve == Player.WeaponComp->Stats.Reserve &&
			  Mode->ResolvePlayerSlot(0) == 1 && !Player.BeginSwitch(0));
		UE_LOG(LogTemp, Display, TEXT("ConfigTest second slot weapon=%s ammo=%d reserve=%d"), *Player.WeaponComp->Stats.Instance, Player.Ammo,
			   Player.Reserve);
	}
	else if(Scenario == TEXT("EquipmentReread"))
	{
		const FString Path = FPaths::ProjectSavedDir() / TEXT("ConfigTest/equipment-live.json");
		FString Before, Changed;
		const bool bRead = FFileHelper::LoadFileToString(Before, *Path);
		const int32 Damage = Player.WeaponComp->Stats.Damage;
		Changed = Before.Replace(TEXT("\"damage\": 32"), TEXT("\"damage\": 1"));
		const bool bChanged = bRead && Changed != Before;
		const bool bWrote = bChanged && FFileHelper::SaveStringToFile(Changed, *Path);
		Player.ConfigureWeapon();
		const bool bKept = Player.WeaponComp->Stats.Damage == Damage && Mode->PlayerEquipment.Slots[0].Stats.Damage == Damage;
		const bool bRestored = Before.IsEmpty() || FFileHelper::SaveStringToFile(Before, *Path);
		Check(bRead && bChanged && bWrote && Damage == 32 && bKept && bRestored);
		UE_LOG(LogTemp, Display, TEXT("ConfigTest equipment reread read=%d changed=%d wrote=%d damage=%d kept=%d restored=%d"), bRead ? 1 : 0,
			   bChanged ? 1 : 0, bWrote ? 1 : 0, Damage, bKept ? 1 : 0, bRestored ? 1 : 0);
	}
	else if(Scenario == TEXT("VisualKit"))
	{
		int32 Kits = 0;
		for(auto Part : Player.FirstGunComp->GetAttachChildren())
		{
			Kits += Part->ComponentHasTag(TEXT("Kit")) ? 1 : 0;
		}
		const auto& Stats = Player.WeaponComp->Stats;
		const bool bStockless = Player.Loadout && Player.Loadout->Arsenal && Player.FirstGunComp->GetSkeletalMeshAsset() &&
								Player.FirstGunComp->GetSkeletalMeshAsset() == Player.Loadout->Arsenal->WithoutStock;
		Check(Stats.IsScoped() && Stats.Parts.Contains(TEXT("Tactical")) && Stats.Parts.Contains(TEXT("Flash")) &&
			  Stats.Parts.Contains(TEXT("Zoom37")) && Stats.Parts.Contains(TEXT("Vertical")) && Kits == 5 && bStockless);
		UE_LOG(LogTemp, Display, TEXT("ConfigTest visual kit parts=%d stockless=%d scoped=%d"), Kits, bStockless ? 1 : 0, Stats.IsScoped() ? 1 : 0);
	}
	else
	{
		Check(false);
	}
	FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("ConfigTest-") + Scenario + TEXT(".png"), true, false);
	if(bPassed)
	{
		UE_LOG(LogTemp, Display, TEXT("ConfigTest %s passed"), *Scenario);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("ConfigTest %s failed"), *Scenario);
	}
}
#endif
