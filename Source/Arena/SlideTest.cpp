#if WITH_EDITOR
#include "DepotCharacter.h"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "DepotRange.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"

struct FDepotSlideTest
{
	bool At(double Seconds) const
	{
		return Previous < Seconds && Seconds <= Time;
	}

	void Input(APlayerController& PC, FKey Key, bool bDown) const
	{
		const auto Device = FInputDeviceId::CreateFromInternalId(0);
		PC.InputKey(FInputKeyEventArgs(nullptr, Device, Key, bDown ? IE_Pressed : IE_Released, bDown ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
	}

	void Hold(APlayerController& PC, FKey Key, double Start, double End) const
	{
		if (At(Start))
		{
			Input(PC, Key, true);
		}
		if (At(End))
		{
			Input(PC, Key, false);
		}
	}

	bool Check(const ADepotCharacter& Player, bool bCondition, const TCHAR* Name) const
	{
		const FVector Speed = Player.GetVelocity();
		UE_LOG(LogTemp, Display, TEXT("SlideTest %.2f %s %s speed=%.1f XY=(%.1f,%.1f) Z=%.1f slide=%.3f lock=%.3f sprint=%d crouch=%d"),
			Time, Name, bCondition ? TEXT("ok") : TEXT("failed"), Speed.Size2D(), Speed.X, Speed.Y, Speed.Z, Player.Slide, Player.SlideLock,
			Player.bSprinting, Player.bIsCrouched);
		return bCondition;
	}

	AActor* Block(UWorld& World, const FVector& Center, const FVector& Extent) const
	{
		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		AActor* Actor = World.SpawnActor<AActor>(AActor::StaticClass(), FTransform(Center), Params);
		if (Actor)
		{
			auto* BoxComp = NewObject<UBoxComponent>(Actor);
			Actor->SetRootComponent(BoxComp);
			BoxComp->SetBoxExtent(Extent);
			BoxComp->SetWorldLocation(Center);
			BoxComp->SetCollisionProfileName(TEXT("BlockAll"));
			BoxComp->RegisterComponent();
		}
		return Actor;
	}

	bool Setup(ADepotCharacter& Player, APlayerController& PC)
	{
		UWorld& World = *Player.GetWorld();
		auto* Range = World.GetAuthGameMode<ADepotRange>();
		if (!Range)
		{
			return false;
		}
		const FDepotStats* Standard = Range->Balance.Weapons.Find(TEXT("standard"));
		if (!Standard || !Block(World, {0., 0., FloorZ - 25.}, {20000., 2500., 25.}))
		{
			return false;
		}

		// Use a transient lane and a rifle in memory. No map or equipment files are written.
		Range->PlayerEquipment.Slots[0].Stats = *Standard;
		Range->PlayerEquipment.Slots[0].Stats.Instance = TEXT("slide-test");
		Player.WeaponComp->Slot = 0;
		Player.ConfigureWeapon();
		PC.SetControlRotation(FRotator::ZeroRotator);
		const float HalfHeight = Player.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		Player.SetActorLocationAndRotation({0., 0., FloorZ + HalfHeight + 2.}, FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
		UE_LOG(LogTemp, Display, TEXT("SlideTest JumpZ=%.1f ground=%.1f landing horizontal=%.1f down=%.1f"),
			Player.GetCharacterMovement()->JumpZVelocity, Player.SlideEntrySpeed, Player.SlideLandingSpeed, Player.SlideLandingFallSpeed);
		return Player.HasWeapon();
	}

	void Inputs(APlayerController& PC) const
	{
		Hold(PC, EKeys::W, .2, 2.65);
		Hold(PC, EKeys::LeftControl, .53, .72);
		Hold(PC, EKeys::LeftShift, 1., 1.1);
		Hold(PC, EKeys::D, 2.15, 3.15);
		Hold(PC, EKeys::S, 3.15, 3.65);
		Hold(PC, EKeys::LeftShift, 3.15, 3.25);

		Hold(PC, EKeys::W, 4., 5.4);
		Hold(PC, EKeys::LeftShift, 4., 4.1);
		Hold(PC, EKeys::LeftControl, 5.2, 5.28);
		Hold(PC, EKeys::SpaceBar, 5.34, 5.44);
		Hold(PC, EKeys::LeftShift, 5.66, 5.76);
		Hold(PC, EKeys::LeftControl, 5.9, 6.5);

		Hold(PC, EKeys::W, 6.6, EndTime);
		Hold(PC, EKeys::SpaceBar, 7.02, 7.12);
		Hold(PC, EKeys::LeftControl, 7.45, 8.7);
		Hold(PC, EKeys::SpaceBar, 9.15, 9.25);
		Hold(PC, EKeys::LeftControl, 9.43, 9.65);
		Hold(PC, EKeys::LeftShift, 10.3, 10.4);
		Hold(PC, EKeys::RightMouseButton, 11.5, 11.85);
		Hold(PC, EKeys::LeftShift, 12.35, 12.45);

		Hold(PC, EKeys::LeftControl, 13.58, 13.68);
		Hold(PC, EKeys::SpaceBar, 13.8, 13.9);
		Hold(PC, EKeys::LeftShift, 14.45, 14.55);
		Hold(PC, EKeys::LeftControl, 15.6, 15.7);
		Hold(PC, EKeys::LeftMouseButton, 16.75, 16.83);
		Hold(PC, EKeys::LeftShift, 17.15, 17.25);
		Hold(PC, EKeys::R, 18.38, 18.48);

		Hold(PC, EKeys::LeftControl, 22.1, 22.18);
		Hold(PC, EKeys::SpaceBar, 22.28, 22.36);
		Hold(PC, EKeys::LeftControl, 24.9, 24.98);
		Hold(PC, EKeys::SpaceBar, 25.06, 25.17);
		Hold(PC, EKeys::LeftControl, 27.4, 27.8);
		Hold(PC, EKeys::SpaceBar, 27.58, 27.68);
		Hold(PC, EKeys::RightMouseButton, 28.86, 29.15);
	}

	bool Run(ADepotCharacter& Player, APlayerController& PC)
	{
		Inputs(PC);
		const auto* MoveComp = Player.GetCharacterMovement();
		const FVector Speed = Player.GetVelocity();
		const double Walk = Player.WeaponComp->Stats.Speed;
		if (Player.LandingSlideSpeed > 0.f)
		{
			UE_LOG(LogTemp, Display, TEXT("SlideTest landing eligible at %.1f"), Player.LandingSlideSpeed);
		}
		if (At(.65))
		{
			return Check(Player, Player.Slide == 0.f && Player.bIsCrouched, TEXT("walk below threshold"));
		}
		if (At(1.35))
		{
			return Check(Player, Speed.X > Walk && Speed.X < Player.SprintSpeed, TEXT("sprint ramp"));
		}
		if (At(2.12))
		{
			return Check(Player, Speed.X >= Player.SprintSpeed - 1.f && Player.bSprinting, TEXT("toggle sprint"));
		}
		if (At(2.6))
		{
			return Check(Player, Speed.X > Walk && FMath::Abs(Speed.Y) <= Walk, TEXT("diagonal cap"));
		}
		if (At(3.1) || At(3.6))
		{
			return Check(Player, Speed.Size2D() <= Walk + 1. && !Player.bSprinting, TEXT("side or back"));
		}
		if (At(5.15))
		{
			Recovery = Player.SlideRecovery;
			Player.SlideRecovery = 1.f;
		}
		if (At(5.33))
		{
			Player.SlideRecovery = Recovery;
			return Check(Player, Player.Slide > 0.f && Speed.Size2D() > Player.SprintSpeed, TEXT("tap slide"));
		}
		if (At(5.55))
		{
			TakeoffSpeed = Speed.Size2D();
			return Check(Player, Speed.Z > 0. && TakeoffSpeed > Player.SprintSpeed && !Player.bIsCrouched, TEXT("slide jump"));
		}
		if (At(5.85))
		{
			return Check(Player, MoveComp->IsFalling() && !Player.bSprintRequested, TEXT("manual cancel during slide jump"));
		}
		if (At(5.95))
		{
			return Check(Player, !Player.bSprinting && FMath::Abs(Speed.Size2D() - TakeoffSpeed) <= 1., TEXT("air momentum"));
		}
		if (At(6.42))
		{
			return Check(Player, MoveComp->IsMovingOnGround() && Player.SlideLock > 0.f && Player.Slide == 0.f, TEXT("repeat boost blocked"));
		}
		if (At(8.06))
		{
			return Check(Player, Player.Slide > 0.f && Speed.Size2D() > Walk, TEXT("landing slide from walk"));
		}
		if (At(8.63))
		{
			return Check(Player, Player.Slide == 0.f && Player.bIsCrouched, TEXT("held slide ends crouched"));
		}
		if (At(10.22))
		{
			return Check(Player, MoveComp->IsMovingOnGround() && Player.Slide == 0.f, TEXT("release in air cancels"));
		}
		if (At(11.8))
		{
			return Check(Player, Player.Aim && !Player.bSprintRequested && !Player.bSprinting, TEXT("aim exits sprint"));
		}
		if (At(13.75))
		{
			const double Height = Player.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 2.;
			const FVector Center(Player.GetActorLocation().X + 100., Player.GetActorLocation().Y, FloorZ + Height + 25.);
			Obstacle = Block(*Player.GetWorld(), Center, {300., 150., 10.});
			return Check(Player, Obstacle.IsValid() && Player.bIsCrouched && Player.Slide > 0.f, TEXT("low ceiling"));
		}
		if (At(14.))
		{
			Obstacle->Destroy();
			return Check(Player, Player.bIsCrouched && MoveComp->IsMovingOnGround() && Player.Slide > 0.f, TEXT("blocked jump"));
		}
		if (At(15.76))
		{
			const FVector Center = Player.GetActorLocation() + FVector(110., 0., 0.);
			Obstacle = Block(*Player.GetWorld(), Center, {10., 180., 300.});
			return Check(Player, Obstacle.IsValid() && Player.Slide > 0.f, TEXT("wall approach"));
		}
		if (At(16.03))
		{
			const double Edge = Player.GetActorLocation().X + Player.GetCapsuleComponent()->GetScaledCapsuleRadius();
			const bool bOutside = Edge < Obstacle->GetActorLocation().X;
			Obstacle->Destroy();
			return Check(Player, bOutside && Speed.Size2D() < Walk, TEXT("wall stops slide"));
		}
		if (At(18.72))
		{
			return Check(Player, Player.Reload > 0.f && Player.bSprinting, TEXT("reload during sprint"));
		}
		if (At(22.))
		{
			JumpFraction = Player.SlideJumpFraction;
			Player.SlideJumpFraction = 1.f;
			const bool bFull = Player.Ammo == Player.WeaponComp->Stats.Magazine && Player.Reload == 0.f;
			return Check(Player, bFull && Player.bSprinting && Speed.X >= Player.SprintSpeed - 1., TEXT("sprint after reload"));
		}
		if (At(22.55) || At(25.39))
		{
			return Check(Player, Player.Slide > 0.f && Player.bSlideJumpRequested, TEXT("jump queued until final step"));
		}
		if (At(22.85))
		{
			Player.SlideJumpFraction = .9999f;
			const bool bPending = Player.bSprintRequested && !Player.bSprinting;
			return Check(Player, bPending && Speed.Z > 0. && MoveComp->IsFalling(), TEXT("slide jump queues ground sprint"));
		}
		if (At(23.8))
		{
			const bool bRunning = MoveComp->IsMovingOnGround() && Player.bSprintRequested && Player.bSprinting;
			return Check(Player, bRunning && Speed.X > Walk, TEXT("automatic sprint after slide jump"));
		}
		if (At(25.8))
		{
			Player.SlideJumpFraction = JumpFraction;
			return Check(Player, Speed.Z > 0. && MoveComp->IsFalling(), TEXT("jump at 0.9999"));
		}
		if (At(27.96))
		{
			const bool bAir = MoveComp->IsFalling() && !Player.bSprinting && Player.bSprintRequested;
			return Check(Player, bAir && Speed.X > Player.SprintSpeed, TEXT("held slide released after takeoff"));
		}
		if (At(28.78))
		{
			const bool bRunning = MoveComp->IsMovingOnGround() && Player.bSprinting && Speed.X > Walk;
			return Check(Player, bRunning, TEXT("default slide jump resumes sprint"));
		}
		if (At(EndTime))
		{
			return Check(Player, Player.Aim && !Player.bSprinting && !Player.bSprintRequested, TEXT("aim cancels resumed sprint"));
		}
		return true;
	}

	static constexpr double FloorZ = 5000.;
	static constexpr double EndTime = 29.06;
	double Time = 0.;
	double Previous = -1.;
	double TakeoffSpeed = 0.;
	float Recovery = 0.f;
	float JumpFraction = 0.f;
	TWeakObjectPtr<AActor> Obstacle;
};

void ADepotCharacter::TickSlideTest(APlayerController& PC, float Dt)
{
	bool bPassed = true;
	if (!SlideTest)
	{
		SlideTest = MakeShared<FDepotSlideTest>();
		bPassed = SlideTest->Setup(*this, PC);
	}
	else
	{
		SlideTest->Previous = SlideTest->Time;
		SlideTest->Time += Dt;
		bPassed = SlideTest->Run(*this, PC);
	}

	if (!bPassed || SlideTest->Time >= FDepotSlideTest::EndTime)
	{
		if (bPassed)
		{
			UE_LOG(LogTemp, Display, TEXT("SlideTest completed"));
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("SlideTest failed at %.3f"), SlideTest->Time);
		}
		FPlatformMisc::RequestExit(false);
	}
}
#endif
