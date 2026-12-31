#include "DepotCharacter.h"

#include "GameFramework/CharacterMovementComponent.h"

void ADepotCharacter::Landed(const FHitResult& Hit)
{
	// UE clears the vertical speed before the next input frame.
	const FVector Velocity = GetVelocity();
	const bool bHeld = IsPlayerControlled() && bLastCrouchSlide;
	LandingSlideSpeed = bHeld && -Velocity.Z >= SlideLandingFallSpeed && Velocity.Size2D() >= SlideLandingSpeed ? float(Velocity.Size2D()) : 0.f;
	Super::Landed(Hit);
}

void ADepotCharacter::StartSlide()
{
	auto* MoveComp = GetCharacterMovement();
	const float Speed = float(GetVelocity().Size2D());
	const bool bFromAir = LandingSlideSpeed > 0.f;
	const bool bReady = Slide <= 0.f && SlideLock <= 0.f && MoveComp->IsMovingOnGround() && Speed > UE_KINDA_SMALL_NUMBER;
	const bool bFree = SwitchPhase != EDepotSwitchPhase::None || ReloadPhase == EDepotReloadPhase::None;
	if (bReady && bFree && (bFromAir || Speed >= SlideEntrySpeed))
	{
		// Scale the impulse with the approach and cap it at the configured peak.
		const float Entry = bFromAir ? FMath::Min(Speed, LandingSlideSpeed) : Speed;
		SlideStartSpeed = FMath::Min(SlideSpeed, Entry + FMath::Max(0.f, SlideSpeed - SprintSpeed));
		Slide = SlideDuration;
		SlideLock = SlideDuration + SlideRecovery;
		Crouch();
		MoveComp->GroundFriction = 0.f;
		MoveComp->BrakingDecelerationWalking = 0.f;
		MoveComp->bCanWalkOffLedgesWhenCrouching = true;
		MoveComp->MaxWalkSpeedCrouched = SlideSpeed;
		MoveComp->Velocity = MoveComp->Velocity.GetSafeNormal2D() * SlideStartSpeed;
	}
}

bool ADepotCharacter::TrySlideJump()
{
	// CheckJumpInput precedes the deferred crouch update. Resolve clearance first.
	UnCrouch();
	GetCharacterMovement()->UnCrouch();
	if (!CanJump())
	{
		Crouch();
		return false;
	}

	ResumeWalking();
	Jump();
	return true;
}

void ADepotCharacter::ResumeWalking()
{
	auto* MoveComp = GetCharacterMovement();
	const auto* Defaults = GetClass()->GetDefaultObject<ADepotCharacter>()->GetCharacterMovement();
	MoveComp->GroundFriction = Defaults->GroundFriction;
	MoveComp->BrakingDecelerationWalking = Defaults->BrakingDecelerationWalking;
	MoveComp->bCanWalkOffLedgesWhenCrouching = Defaults->bCanWalkOffLedgesWhenCrouching;
	MoveComp->MaxWalkSpeedCrouched = Defaults->MaxWalkSpeedCrouched;
	Slide = 0.f;
	SlideStartSpeed = 0.f;
	LandingSlideSpeed = 0.f;
	bSlideJumpRequested = false;
}

void ADepotCharacter::UpdateMovement(float Dt, const FVector2D& Axis, bool bSprintPressed, bool bCrouchHeld, bool bCrouchPressed,
									 bool bJumpPressed, bool bFire)
{
	auto* MoveComp = GetCharacterMovement();
	const bool bGround = MoveComp->IsMovingOnGround();
	const float ForwardSpeed = float(FVector::DotProduct(GetVelocity(), GetActorForwardVector()));
	// A held slide input can overlap takeoff. A fresh crouch or landing while held still cancels sprint.
	const bool bCrouch = bCrouchPressed || (bGround && bCrouchHeld) || bIsCrouched;
	if (Aim || bCrouch || Slide > 0.f || Axis.Y < 0.)
	{
		bSprintRequested = false;
	}
	else if (bSprintPressed && (Axis.Y > 0. || ForwardSpeed > 0.f))
	{
		bSprintRequested = !bSprintRequested;
	}
	else if (bGround && ForwardSpeed <= UE_KINDA_SMALL_NUMBER)
	{
		bSprintRequested = false;
	}

	// A reload keeps the request alive. Air control never receives the sprint bonus.
	const bool bForward = bGround && Axis.Y > 0. && ForwardSpeed > 0.f && !bJumpPressed;
	bSprinting = bSprintRequested && bForward && !bFire && SprintToFire <= 0.f && !bSprintShotPending;
	const float DefaultSpeed = GetClass()->GetDefaultObject<ADepotCharacter>()->GetCharacterMovement()->MaxWalkSpeed;
	const float WalkSpeed = HasWeapon() ? float(WeaponComp->Stats.Speed) : DefaultSpeed;
	MoveComp->MaxWalkSpeed = Aim && HasWeapon() ? float(WeaponComp->Stats.AimSpeed) : WalkSpeed;
	FVector2D Input = Axis;
	if (bSprinting)
	{
		// Scale only the forward component of the normalized movement input.
		const FVector2D Direction = Axis.GetSafeNormal();
		const double ForwardLimit = FMath::Max(WalkSpeed * Direction.Y, double(ForwardSpeed + SprintAcceleration * Dt));
		const FVector2D Target(WalkSpeed * Direction.X, FMath::Min(ForwardLimit, SprintSpeed * Direction.Y));
		MoveComp->MaxWalkSpeed = float(Target.Size());
		Input = Target.GetSafeNormal() * FMath::Min(1., Axis.Size());
	}

	if (bCrouchPressed || (bCrouchHeld && LandingSlideSpeed > 0.f))
	{
		StartSlide();
	}
	LandingSlideSpeed = 0.f;

	bool bJumped = false;
	if (Slide > 0.f)
	{
		bSlideJumpRequested = bSlideJumpRequested || bJumpPressed;
		// The last simulation step can cross the requested fraction and end the slide together.
		const bool bCanLaunch = Slide <= SlideDuration * (1.f - SlideJumpFraction) || Slide <= Dt;
		if (!bGround)
		{
			ResumeWalking();
		}
		else if (bSlideJumpRequested && bCanLaunch)
		{
			bSlideJumpRequested = false;
			bJumped = TrySlideJump();

			// Restore the request only. Ground contact and forward motion still govern sprint speed.
			bSprintRequested = bJumped && !Aim && Axis.Y >= 0. && ForwardSpeed > UE_KINDA_SMALL_NUMBER;
		}

		if (Slide > 0.f)
		{
			Slide = FMath::Max(0.f, Slide - Dt);
			// A collision may already have removed speed or changed the direction.
			const float Weight = FMath::SmoothStep(0.f, SlideDuration, Slide);
			const float Limit = FMath::Lerp(SlideExitSpeed, SlideStartSpeed, Weight);
			MoveComp->Velocity = MoveComp->Velocity.GetClampedToMaxSize2D(Limit);
			if (Slide <= 0.f || MoveComp->Velocity.IsNearlyZero())
			{
				ResumeWalking();
			}
		}
	}

	if (Slide <= 0.f && !bJumped)
	{
		if (bCrouchHeld && bGround)
		{
			Crouch();
		}
		else
		{
			UnCrouch();
		}
		AddMovementInput(GetActorForwardVector(), Input.Y);
		AddMovementInput(GetActorRightVector(), Input.X);
		if (bJumpPressed)
		{
			Jump();
		}
	}
}
