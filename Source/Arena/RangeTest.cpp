#if WITH_EDITOR
#include "DepotTests.h"
#include "DepotRange.h"
#include "DepotCharacter.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"
#include "Engine/World.h"
#include "Components/WidgetComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"

void TickRangeTest(ADepotCharacter& Player, APlayerController& PC)
{
	auto Range = Player.GetWorld()->GetAuthGameMode<ADepotRange>();
	if(!Range || Range->Buttons.Num() != 7)
	{
		return;
	}
	static int32 Frame = 0;
	static FVector Start;
	static int32 Bullets = 0;
	static TWeakObjectPtr<ARangeButton> SupplyButton;
	static int32 SupplyAmmo = 0, SupplyHP = 0;
	static bool bReloadTest = false, bReloadStage2 = false, bReloadStage3 = false, bReloadDone = false, bReported = false;
	// This script counts input frames. Wait for gameplay timers before the next sample.
	static double WaitStarted = 0.;
	const double Now = Player.GetWorld()->GetTimeSeconds();
	const bool bEquipping = Frame == 335 && Player.IsSwitching();
	const bool bCooling = Frame == 403 && !Player.WeaponComp->Clock.IsReady();
	const bool bRespawning = Frame == 779 && !Player.HP;
	if(bEquipping || bCooling || bRespawning)
	{
		if(WaitStarted == 0.)
		{
			WaitStarted = Now;
		}

		const double SwitchDuration = Player.Loadout->HolsterSeconds + Player.Loadout->EquipSeconds;
		const double Limit = bEquipping ? SwitchDuration : bCooling ? Player.WeaponComp->Stats.Interval : Range->RespawnSeconds;
		if(Now - WaitStarted <= Limit)
		{
			return;
		}
		ensureAlwaysMsgf(false, TEXT("RangeTest timer expired after frame %d"), Frame);
	}
	WaitStarted = 0.;
	++Frame;
	auto Key = [&](FKey K, bool Down)
	{
		PC.InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0), K, Down ? IE_Pressed : IE_Released, Down ? 1.f : 0.f, false,
									   FPlatformTime::Cycles64()));
	};
	auto First = [&](int32 Team) -> ADepotCharacter*
	{
		for(auto F : Range->Fighters)
		{
			if(F != &Player && F->Team() == Team)
			{
				return F;
			}
		}
		return nullptr;
	};
	auto AimAt = [&](FVector Point)
	{
		FVector Eye;
		FRotator View;
		PC.GetPlayerViewPoint(Eye, View);
		PC.SetControlRotation((Point - Eye).Rotation());
	};
	struct FStep
	{
		int32 At;
		int32 Team;
		ERangeAction Action;
	};
	using Action = ERangeAction;
	const FStep Steps[] = {{30, 1, Action::Refresh},  {51, 0, Action::Refresh},	 {72, 1, Action::Move},		{116, 1, Action::Move},
						   {134, 1, Action::Refresh}, {155, 0, Action::Move},	 {180, 0, Action::Move},	{199, 0, Action::Fire},
						   {220, 0, Action::Fire},	  {230, 1, Action::Refresh}, {240, 1, Action::Fire},	{266, 1, Action::Fire},
						   {295, 0, Action::Refresh}, {318, 1, Action::Refresh}, {540, 1, Action::Refresh}, {570, 1, Action::Fire}};
	for(auto Step : Steps)
	{
		if(Frame == Step.At - 6)
		{
			for(auto B : Range->Buttons)
			{
				if(B->Team == Step.Team && B->Action == Step.Action)
				{
					AimAt(Step.At == 30 ? B->LabelPoint() : B->GetActorLocation());
				}
			}
		}
		if(Frame == Step.At)
		{
			ensureAlways(Range->Focus && Range->Focus->Action == Step.Action && Range->Focus->Team == Step.Team);
			Key(EKeys::E, true);
		}
		if(Frame == Step.At + 1)
		{
			Key(EKeys::E, false);
		}
	}
	auto CheckSigns = [&](bool Near)
	{
		FVector Eye;
		FRotator View;
		PC.GetPlayerViewPoint(Eye, View);
		int32 Visible = 0;
		for(auto Button : Range->Buttons)
		{
			auto Sign = Button->FindComponentByClass<UWidgetComponent>();
			if(!ensureAlways(Sign && Sign->GetWidgetSpace() == EWidgetSpace::World))
			{
				continue;
			}
			ensureAlways(!Sign->IsCollisionEnabled());
			if(!Sign->IsVisible())
			{
				continue;
			}
			++Visible;
			const FVector Toward = (Eye - Sign->GetComponentLocation()).GetSafeNormal();
			ensureAlways(Sign->GetForwardVector().Dot(Toward) > .999);
		}
		UE_LOG(LogTemp, Display, TEXT("RangeTest visible signs %d"), Visible);
		ensureAlways(Near ? Visible > 0 : Visible == 0);
	};
	if (Frame == 19)
	{
		for (ARangeButton* Button : Range->Buttons)
		{
			if (Button->Action == Action::Supply)
			{
				ensureAlways(!SupplyButton.IsValid());
				SupplyButton = Button;
			}
		}
		if (ensureAlways(SupplyButton.IsValid()))
		{
			auto* KeyComp = SupplyButton->GetStaticMeshComponent();
			ensureAlways(KeyComp->GetStaticMesh() && KeyComp->GetMaterial(0) && KeyComp->GetMaterial(0)->GetFName() == TEXT("MI_RangeGold"));
			TInlineComponentArray<UStaticMeshComponent*> Pieces(SupplyButton.Get());
			ensureAlways(Pieces.Num() == 5);

			const FVector Center = SupplyButton->GetActorLocation();
			const auto* CapsuleComp = Player.GetCapsuleComponent();
			const auto Shape = CapsuleComp->GetCollisionShape();
			const FVector Along = FVector::ForwardVector * (CapsuleComp->GetScaledCapsuleRadius() * 3.);
			const FCollisionQueryParams Query(NAME_None, false, &Player);
			FVector Point(Center.X, Center.Y, Player.GetActorLocation().Z);
			auto* World = Player.GetWorld();
			ensureAlways(World->SweepTestByChannel(Point - Along, Point + Along, FQuat::Identity, ECC_Pawn, Shape, Query));

			int32 Aisles = 0;
			for (const ARangeButton* Button : Range->Buttons)
			{
				if (Button->Action == Action::Refresh)
				{
					Point.Y = (Button->GetActorLocation().Y + Center.Y) * .5;
					ensureAlways(!World->SweepTestByChannel(Point - Along, Point + Along, FQuat::Identity, ECC_Pawn, Shape, Query));
					++Aisles;
				}
			}
			ensureAlways(Aisles == 2);
			UE_LOG(LogTemp, Display, TEXT("RangeTest console parts=%d aisles=%d capsule radius=%.1f"), Pieces.Num(), Aisles, Shape.GetCapsuleRadius());
		}
	}
	if(Frame == 19)
	{
		ensureAlways(Range->Fighters.Num() == 1);
		ensureAlways(Player.HasWeapon() && Range->PlayerEquipment.Slots[0].IsValid() && Range->PlayerEquipment.Slots[1].IsValid());
		CheckSigns(true);
	}
	if(Frame == 20 || Frame == 33 || Frame == 65 || Frame == 108 || Frame == 350 || Frame == 390 || Frame == 377)
	{
		FScreenshotRequest::RequestScreenshot(false);
	}
	if(Frame == 57 || Frame == 91 || Frame == 350 || Frame == 550)
	{
		PC.SetControlRotation(FRotator::ZeroRotator);
	}
	if(Frame < 56)
	{
		return;
	}
	auto Red = First(1), Blue = First(0);
	if(!Red || !Blue)
	{
		if(Frame == 57)
		{
			UE_LOG(LogTemp, Error, TEXT("RangeTest missing teams"));
		}
		return;
	}
	if(Frame == 60)
	{
		Start = Red->GetActorLocation();
		ensureAlways(Range->Alive(1) == 3 && Range->Alive(0) == 3 && Red->HP == 100 && Blue->HP == 100);
	}
	if(Frame == 110)
	{
		ensureAlways(FMath::Abs(Red->GetActorLocation().Y - Start.Y) > 45 && Blue->HP == 100);
	}
	if(Frame == 123)
	{
		ensureAlways(Red->GetVelocity().IsNearlyZero());
	}
	if(Frame == 142)
	{
		ensureAlways(Range->Fighters.Num() == 7 && FVector::Dist2D(Start, Red->GetActorLocation()) < 1);
	}
	if(Frame == 175)
	{
		ensureAlways(Blue->GetVelocity().Size2D() > 1 && Red->GetVelocity().IsNearlyZero());
	}
	if(Frame == 215)
	{
		ensureAlways(Blue->Ammo < Blue->WeaponComp->Stats.Magazine && Red->Ammo == Red->WeaponComp->Stats.Magazine);
	}
	if(Frame == 260)
	{
		ensureAlways(Red->Ammo < Red->WeaponComp->Stats.Magazine && Player.HP == 100);
	}
	if(Frame == 271)
	{
		Bullets = Red->Ammo;
	}
	if(Frame == 285)
	{
		ensureAlways(Red->Ammo == Bullets);
		Key(EKeys::RightMouseButton, true);
	}
	if(Frame == 297)
	{
		AimAt(Blue->GetActorLocation() + FVector(0, 0, 10));
	}
	if(Frame == 301)
	{
		Key(EKeys::LeftMouseButton, true);
	}
	if(Frame == 302)
	{
		Key(EKeys::LeftMouseButton, false);
		Key(EKeys::RightMouseButton, false);
	}
	if(Frame == 300)
	{
		AimAt(Blue->GetActorLocation() + FVector(0, 0, 10));
	}
	if(Frame == 308)
	{
		ensureAlways(Player.LastPlayerShot.GetActor() == Blue && Blue->HP == 100);
	}
	if(Frame == 310)
	{
		Key(EKeys::Two, true);
	}
	if(Frame == 311)
	{
		Key(EKeys::Two, false);
	}
	if(Frame == 336)
	{
		ensureAlways(!Player.IsSwitching() && Player.Ammo == 10 && Range->Selected == 1 && Player.WeaponComp->Stats.Marksman);
	}
	if(Frame == 361)
	{
		ensureAlways(Player.Ammo == 10 && Range->Selected == 1 && Range->Fighters.Num() == 7);
		AimAt(Red->GetActorLocation() + FVector(0, 0, 10));
	}
	if(Frame == 361)
	{
		Key(EKeys::RightMouseButton, true);
	}
	if(Frame == 405)
	{
		Key(EKeys::RightMouseButton, false);
	}
	if(Frame == 380 || Frame == 397)
	{
		Key(EKeys::LeftMouseButton, true);
	}
	if(Frame == 381 || Frame == 398)
	{
		Key(EKeys::LeftMouseButton, false);
	}
	if(Frame == 377)
	{
		CheckSigns(false);
	}
	if(Frame == 382)
	{
		ensureAlways(Red->HP == 52);
	}
	if(Frame == 400)
	{
		AimAt(Red->GetActorLocation() + FVector(0, 0, 10));
	}
	if(Frame == 404)
	{
		Key(EKeys::LeftMouseButton, true);
	}
	if(Frame == 405)
	{
		Key(EKeys::LeftMouseButton, false);
	}
	if(Frame == 406)
	{
		ensureAlways(Red->HP == 0);
	}
	if(Frame == 530)
	{
		ensureAlways(Range->Alive(1) == 2 && Red->HP == 0);
	}
	if(Frame == 555)
	{
		ensureAlways(Range->Fighters.Num() == 7 && Range->Alive(1) == 3 && Red->HP == 100);
	}
	if(Frame == 580)
	{
		ensureAlways(Range->IsSafe(Player) && Player.HP == 100);
		Player.SetActorLocation(Red->GetActorLocation() - FVector(235, 0, 0));
	}
	if(Frame == 590)
	{
		ensureAlways(!Range->IsSafe(Player));
	}
	if(Frame == 650)
	{
		ensureAlways(Player.HP == 0);
	}
	if(Frame == 780)
	{
		ensureAlways(Player.HP == 100 && Range->IsSafe(Player));
		// Move out of reach while looking at the console, then approach its other side.
		Player.SetActorLocation(FVector(-275, 0, 96));
		PC.SetControlRotation(FRotator::ZeroRotator);
	}
	if(Frame == 795)
	{
		CheckSigns(false);
		ensureAlways(!Range->Focus);
		FScreenshotRequest::RequestScreenshot(false);
	}
	if(Frame == 800)
	{
		Player.Shield = 5;
		Player.SetActorLocation(FVector(525, 105, 96));
		PC.SetControlRotation(FRotator(-9, 180, 0));
	}
	if(Frame == 818)
	{
		CheckSigns(true);
		FScreenshotRequest::RequestScreenshot(false);
	}
	if(Frame == 825)
	{
		Player.SetActorLocation(FVector(800, 400, 96));
		PC.SetControlRotation(FRotator(-9, 58, 0));
	}
	if(Frame == 839)
	{
		FScreenshotRequest::RequestScreenshot(false);
	}
	if(Frame == 844)
	{
		Player.SetActorLocation(FVector(833, 782, 96));
		PC.SetControlRotation(FRotator(-2, -28, 0));
	}
	if(Frame == 863)
	{
		FScreenshotRequest::RequestScreenshot(false);
	}
	if (Frame == 865 && SupplyButton.IsValid())
	{
		Player.SetActorLocation(FVector(0., 0., 96.));
		PC.SetControlRotation(FRotator::ZeroRotator);
	}
	if ((Frame == 867 || Frame == 879) && SupplyButton.IsValid())
	{
		AimAt(Frame == 867 ? SupplyButton->GetActorLocation() : SupplyButton->LabelPoint());
	}
	if (Frame == 873 || Frame == 885)
	{
		ensureAlways(SupplyButton.IsValid() && Range->Focus == SupplyButton.Get() && Range->IsEnabled(*SupplyButton));
		Player.Reserve = 0;
		SupplyAmmo = Player.Ammo;
		SupplyHP = Player.HP;
		Key(EKeys::E, true);
	}
	if (Frame == 874 || Frame == 886)
	{
		Key(EKeys::E, false);
	}
	if (Frame == 877 || Frame == 889)
	{
		ensureAlways(Player.Reserve == Player.WeaponComp->Stats.Reserve && Player.Ammo == SupplyAmmo && Player.HP == SupplyHP);
		UE_LOG(LogTemp, Display, TEXT("RangeTest supply via %s reserve=%d"), Frame == 877 ? TEXT("key") : TEXT("caption"), Player.Reserve);
	}
	if (Frame == 892)
	{
		ensureAlways(!Player.IsSwitching() && Player.ReloadPhase == EDepotReloadPhase::None);
		Player.Ammo = 10;
		Player.Reserve = 40;
		bReloadTest = Player.ReloadWeapon();
		ensureAlways(bReloadTest);
	}
	if(bReloadTest && !bReloadDone)
	{
		if(Player.ReloadPhase == EDepotReloadPhase::Stage2 && !bReloadStage2)
		{
			ensureAlways(Player.Ammo == 0 && Player.Reserve == 50);
			bReloadStage2 = true;
		}
		if(Player.ReloadPhase == EDepotReloadPhase::Stage3 && !bReloadStage3)
		{
			ensureAlways(Player.Ammo == 30 && Player.Reserve == 20);
			bReloadStage3 = true;
		}
		if(Player.ReloadPhase == EDepotReloadPhase::None && bReloadStage3)
		{
			ensureAlways(Player.Ammo == 30 && Player.Reserve == 20);
			bReloadDone = true;
			UE_LOG(LogTemp, Display, TEXT("RangeTest reserve reload passed"));
		}
	}
	if(bReloadDone && !bReported)
	{
		bReported = true;
		UE_LOG(LogTemp, Display, TEXT("RangeTest completed with %d fighters"), Range->Fighters.Num());
	}
}
#endif
