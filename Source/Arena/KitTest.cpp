#if WITH_EDITOR
#include "DepotTests.h"
#include "DepotCharacter.h"
#include "DepotMotion.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Engine/World.h"
#include "UnrealClient.h"

struct FDepotKitTest
{
	void Input(APlayerController& PC, FKey Key, bool bDown) const
	{
		const auto Device = FInputDeviceId::CreateFromInternalId(0);
		PC.InputKey(FInputKeyEventArgs(nullptr, Device, Key, bDown ? IE_Pressed : IE_Released, bDown ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
	}
	void Capture(const FDepotStats& Stats, const TCHAR* Pose) const
	{
		const FString File = FPaths::ProjectSavedDir() / TEXT("Review") / (Stats.Instance + TEXT("_") + Pose + TEXT(".png"));
		FScreenshotRequest::RequestScreenshot(File, true, false);
	}
	void Next(double Now)
	{
		Start = Now;
		++Step;
	}
	void Update(ADepotCharacter& Player, APlayerController& PC)
	{
		const double Now = Player.GetWorld()->GetTimeSeconds();
		const double Time = Now - Start;
		const auto& Stats = Player.WeaponComp->Stats;
		if(Time > 15.)
		{
			UE_LOG(LogTemp, Error, TEXT("KitTest timeout %d"), Step);
			FPlatformMisc::RequestExit(false);
		}
		else if(Step == 0 && Time > 1. && !Player.IsSwitching())
		{
			ensureAlways(Player.MotionView.IsValid());
			Capture(Stats, TEXT("hip"));
			Next(Now);
		}
		else if(Step == 1 && Time > .25 && !bInspecting)
		{
			Input(PC, EKeys::I, true);
			bInspecting = true;
			Start = Now;
		}
		else if(Step == 1 && bInspecting)
		{
			if(Time < .2)
			{
				Input(PC, EKeys::I, false);
			}
			if(Time > .9)
			{
				Capture(Stats, TEXT("inspect"));
				Input(PC, EKeys::RightMouseButton, true);
				bInspecting = false;
				Next(Now);
			}
		}
		else if(Step == 2 && Time > .75)
		{
			ensureAlways(Player.SightBlend() > .95f);
			Capture(Stats, TEXT("aim"));
			Next(Now);
		}
		else if(Step == 3 && Time > .25)
		{
			Input(PC, EKeys::RightMouseButton, false);
			Input(PC, EKeys::LeftMouseButton, true);
			Next(Now);
		}
		else if(Step == 4)
		{
			Input(PC, EKeys::LeftMouseButton, false);
			Next(Now);
		}
		else if(Step == 5 && Time > Stats.Interval + .25)
		{
			ensureAlways(Player.Ammo < Stats.Magazine);
			Total = Player.Ammo + Player.Reserve;
			ensureAlways(Player.ReloadWeapon());
			Next(Now);
		}
		else if(Step == 6 && Time > .2 && Player.Reload <= 0)
		{
			ensureAlways(Player.Ammo == Stats.Magazine && Player.Reserve + Player.Ammo == Total);
			Player.Ammo = 0;
			Total = Player.Reserve;
			ensureAlways(Player.ReloadWeapon());
			Next(Now);
		}
		else if(Step == 7 && Time > Stats.ReloadTime * .51)
		{
			Capture(Stats, TEXT("empty"));
			if(Stats.IsWood())
			{
				ensureAlways(Player.Ammo > 0 && Player.Ammo < Stats.Magazine);
			}
			Next(Now);
		}
		else if(Step == 8 && Player.Reload <= 0 && Time > .25 && Stats.IsWood() && !bPartial)
		{
			ensureAlways(Player.Ammo == Stats.Magazine && Player.Reserve + Player.Ammo == Total);
			Player.Ammo = 2;
			Player.Reserve = 5;
			Total = Player.Ammo + Player.Reserve;
			bPartial = true;
			ensureAlways(Player.ReloadWeapon());
			Start = Now;
		}
		else if(Step == 8 && Player.Reload <= 0 && Time > .25)
		{
			ensureAlways(Player.Ammo == FMath::Min(Stats.Magazine, Total) && Player.Reserve + Player.Ammo == Total);
			UE_LOG(LogTemp, Display, TEXT("KitTest checked %s: %d / %d"), *Stats.Instance, Player.Ammo, Player.Reserve);
			if(bSecond)
			{
				UE_LOG(LogTemp, Display, TEXT("KitTest complete"));
				FPlatformMisc::RequestExit(false);
				++Step;
			}
			else
			{
				ensureAlways(Player.BeginSwitch(1));
				bSecond = true;
				Step = 0;
				Start = Now;
			}
		}
	}

	int32 Step = 0, Total = 0;
	double Start = 0.;
	bool bSecond = false, bInspecting = false, bPartial = false;
};

void TickKitTest(ADepotCharacter& Player, APlayerController& PC)
{
	static FDepotKitTest State;
	State.Update(Player, PC);
}
#endif
