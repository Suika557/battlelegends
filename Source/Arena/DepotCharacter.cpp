#include "DepotCharacter.h"
#include "Yard.h"
#include "DepotRange.h"
#include "DepotBodyMesh.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "DrawDebugHelpers.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "Engine/LocalPlayer.h"
#include "DepotTests.h"

ADepotCharacter::ADepotCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UDepotBodyMesh>(ACharacter::MeshComponentName))
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::Disabled;
	bUseControllerRotationYaw = true;
	GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;
	GetCharacterMovement()->MaxWalkSpeed = 380;
	GetCharacterMovement()->MaxWalkSpeedCrouched = 180;
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	WeaponComp = CreateDefaultSubobject<UDepotWeapon>(TEXT("Weapon"));
	EyesComp = CreateDefaultSubobject<UCameraComponent>(TEXT("Eyes"));
	EyesComp->SetupAttachment(GetRootComponent());
	EyesComp->SetRelativeLocation({0, 0, 65});
	EyesComp->bUsePawnControlRotation = true;
	ArmsComp = CreateDefaultSubobject<UDepotBodyMesh>(TEXT("Arms"));
	ArmsComp->SetupAttachment(EyesComp);
	FirstGunComp = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstGun"));
	FirstGunComp->SetupAttachment(ArmsComp);
	WorldGunComp = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("WorldGun"));
	WorldGunComp->SetupAttachment(GetMesh());
	for(auto Part : {ArmsComp.Get(), FirstGunComp.Get()})
	{
		Part->SetCastShadow(false);
		Part->SetOnlyOwnerSee(true);
	}
	GetMesh()->SetOwnerNoSee(true);
	WorldGunComp->SetOwnerNoSee(true);
	GetMesh()->SetRelativeLocationAndRotation({0, 0, -89}, FRotator(0, -90, 0));
	for(auto Part : {ArmsComp.Get(), FirstGunComp.Get(), GetMesh(), WorldGunComp.Get()})
	{
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

int32 ADepotCharacter::Team() const
{
	auto Stats = GetPlayerState<ADepotScore>();
	return Stats ? Stats->Team : 0;
}

void ADepotCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	auto PC = Cast<APlayerController>(Controller);
	if(!PC || !InputContext)
	{
		return;
	}
	if(auto Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
	{
		if(!Subsystem->HasMappingContext(InputContext))
		{
			Subsystem->AddMappingContext(InputContext, 0);
		}
	}
}

const UInputAction* ADepotCharacter::FindInputAction(const TCHAR* Name) const
{
	if(!InputContext)
	{
		return nullptr;
	}
	for(const FEnhancedActionKeyMapping& Mapping : InputContext->GetMappings())
	{
		if(Mapping.Action && Mapping.Action->GetName() == Name)
		{
			return Mapping.Action;
		}
	}
	return nullptr;
}

bool ADepotCharacter::IsInputDown(APlayerController& PC, const TCHAR* Name) const
{
	auto Input = Cast<UEnhancedPlayerInput>(PC.PlayerInput);
	auto Action = FindInputAction(Name);
	return Input && Action && Input->GetActionValue(Action).Get<bool>();
}

FVector2D ADepotCharacter::InputAxis2D(APlayerController& PC, const TCHAR* Name) const
{
	auto Input = Cast<UEnhancedPlayerInput>(PC.PlayerInput);
	auto Action = FindInputAction(Name);
	return Input && Action ? Input->GetActionValue(Action).Get<FVector2D>() : FVector2D::ZeroVector;
}

float ADepotCharacter::InputAxis1D(APlayerController& PC, const TCHAR* Name) const
{
	auto Input = Cast<UEnhancedPlayerInput>(PC.PlayerInput);
	auto Action = FindInputAction(Name);
	return Input && Action ? Input->GetActionValue(Action).Get<float>() : 0.f;
}

void ADepotCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if(ArmsComp && ArmsBoneTransformHandle.IsValid())
	{
		ArmsComp->UnregisterOnBoneTransformsFinalizedDelegate(ArmsBoneTransformHandle);
		ArmsBoneTransformHandle.Reset();
	}
	Super::EndPlay(EndPlayReason);
}

void ADepotCharacter::Deploy(const FTransform& Spawn)
{
	if(!Controller)
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(RespawnTimer);
	ConfigureWeapon();
	if(!Loadout)
	{
		return;
	}
	HP = MaxHealth;
	LowReady = Wait = Reload = Slide = SlideLock = Kick = Hurt = Hit = AimTime = Zoom = CameraDrop = 0;
	Aim = false;
	Shield = 1.2f;
	LastPose = LastArmPose = -1;
	SetActorLocationAndRotation(Spawn.GetLocation(), Spawn.Rotator(), false, nullptr, ETeleportType::TeleportPhysics);
	Controller->SetControlRotation(Spawn.Rotator());
	SetActorEnableCollision(true);
	SetActorHiddenInGame(false);
	ResumeWalking();
	UnCrouch();
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	SetupMeshes();
	Visuals(0);
}

void ADepotCharacter::Fall()
{
	ResumeWalking();
	if(Controller)
	{
		Controller->StopMovement();
	}
	GetCharacterMovement()->DisableMovement();
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	if(Wait <= 0)
	{
		return;
	}
	GetWorldTimerManager().SetTimer(RespawnTimer, FTimerDelegate::CreateUObject(this, &ADepotCharacter::RespawnFromTimer), Wait, false);
}

void ADepotCharacter::RespawnFromTimer()
{
	if(auto Mode = GetWorld()->GetAuthGameMode<AYardMode>())
	{
		Mode->Respawn(this);
	}
}

void ADepotCharacter::ConfigureWeapon()
{
	ClearSprintShot();
	bSprinting = false;
	auto Mode = GetWorld()->GetAuthGameMode<AYardMode>();
	if(!Mode)
	{
		return;
	}
	if(MaxHealth != Mode->Balance.MaxHealth)
	{
		MaxHealth = Mode->Balance.MaxHealth;
		if(HP > 0)
		{
			HP = MaxHealth;
		}
	}
	WeaponComp->Configure(Mode->Balance, !IsPlayerControlled());
	ResetSpread();
	if(auto Mapped = Mode->ResolveLoadout(WeaponComp->Stats))
	{
		Loadout = Mapped;
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("No loadout mapping for weapon %s"), *WeaponComp->Stats.Id);
	}
	if(!Loadout)
	{
		return;
	}
	ScopePower = 3;
	if(GetMesh()->GetSkeletalMeshAsset())
	{
		MountRifle(WorldGunComp, GetMesh());
		if(IsPlayerControlled())
		{
			MountRifle(FirstGunComp, ArmsComp);
		}
	}
	Ammo = WeaponComp->Stats.Magazine;
	Reload = ReloadBlend = Kick = 0;
	LastPose = LastArmPose = -1;
}

bool ADepotCharacter::ReloadWeapon()
{
	if(Reload <= 0 && Ammo < WeaponComp->Stats.Magazine)
	{
		Reload = WeaponComp->Stats.ReloadTime;
		ClearSprintShot();
		return true;
	}
	return false;
}

FHitResult ADepotCharacter::TraceSight(FVector Start, FVector Direction, float Range) const
{
	FHitResult Result;
	GetWorld()->LineTraceSingleByChannel(Result, Start, Start + Direction * Range, ECC_Visibility,
										 FCollisionQueryParams(SCENE_QUERY_STAT(DepotSight), false, this));
	return Result;
}

FHitResult ADepotCharacter::CrosshairTrace(APlayerController& PC) const
{
	int32 Width = 0, Height = 0;
	PC.GetViewportSize(Width, Height);
	FVector Origin, NearPoint, Direction;
	FRotator View;
	PC.GetPlayerViewPoint(Origin, View);
	if(Width <= 0 || Height <= 0 || !PC.DeprojectScreenPositionToWorld(Width * .5f, Height * .5f, NearPoint, Direction))
	{
		Direction = View.Vector();
	}
	// Start at the camera, even for surfaces closer than the projection near plane.
	return TraceSight(Origin, Direction, 9000.f);
}

bool ADepotCharacter::IsFullyAimed() const
{
	return Aim && Reload <= 0.f && AimTime >= .999f;
}

float ADepotCharacter::SpreadPostureMultiplier() const
{
	auto Mode = GetWorld()->GetAuthGameMode<AYardMode>();
	if(!Mode)
	{
		return 1.f;
	}
	const FDepotBalance& Balance = Mode->Balance;
	if(Slide > 0.f)
	{
		return Balance.HipSpreadSlide;
	}
	if(!GetCharacterMovement()->IsMovingOnGround())
	{
		return Balance.HipSpreadAir;
	}
	const bool bMoving = GetVelocity().Size2D() > 30.f;
	if(bIsCrouched)
	{
		return bMoving ? Balance.HipSpreadCrouchMoving : Balance.HipSpreadCrouchStill;
	}
	return bMoving ? Balance.HipSpreadMoving : Balance.HipSpreadStanding;
}

FHitResult ADepotCharacter::PlayerShotTrace(const FHitResult& Sight, bool bFullyAimed) const
{
	if(bFullyAimed)
	{
		return Sight;
	}
	const float Spread = FMath::DegreesToRadians(HipSpread * SpreadPostureMultiplier());
	if(Spread <= .001f)
	{
		return Sight;
	}
	const FVector Direction = (Sight.TraceEnd - Sight.TraceStart).GetSafeNormal();
	return TraceSight(Sight.TraceStart, FMath::VRandCone(Direction, Spread), 9000.f);
}

void ADepotCharacter::ResetSpread()
{
	HipSpread = WeaponComp->Stats.HipSpreadBase;
	HipSpreadDelay = 0.f;
}

void ADepotCharacter::UpdateSpread(float Dt)
{
	const float Base = WeaponComp->Stats.HipSpreadBase;
	const float Max = FMath::Max(Base, WeaponComp->Stats.HipSpreadMax);
	if(HipSpreadDelay > 0.f)
	{
		HipSpreadDelay = FMath::Max(0.f, HipSpreadDelay - Dt);
	}
	else if(HipSpread > Base)
	{
		HipSpread = FMath::Max(Base, HipSpread - WeaponComp->Stats.HipSpreadRecoverySpeed * Dt);
	}
	HipSpread = FMath::Clamp(HipSpread, Base, Max);
}

void ADepotCharacter::ClearSprintShot()
{
	SprintToFire = 0.f;
	bSprintShotPending = false;
}

void ADepotCharacter::UpdateLowReady(const FHitResult& Sight, float Dt)
{
	float Target = 0;
	if(Sight.bBlockingHit && !Cast<APawn>(Sight.GetActor()))
	{
		const float Near = FMath::Min(Loadout->LowerFull, Loadout->LowerStart - 1.f);
		Target = 1.f - FMath::SmoothStep(Near, Loadout->LowerStart, Sight.Distance);
	}
	float Duration = Target > LowReady ? Loadout->LowerSeconds : Loadout->RaiseSeconds;
	LowReady = FMath::FInterpConstantTo(LowReady, Target, Dt, 1.f / FMath::Max(Duration, .02f));
}

FVector ADepotCharacter::ChestPoint() const
{
	const double Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	return GetActorLocation() + FVector(0, 0, FMath::Min(Half * .2, Half - HeadZone - 8.));
}

void ADepotCharacter::FireAI(FVector Start, FVector Direction)
{
	if(IsPlayerControlled() || !WeaponComp->Clock.IsReady() || Reload > 0 || !Controller)
	{
		return;
	}
	const FVector Horizontal = Direction.GetSafeNormal2D();
	if(GetActorForwardVector().Dot(Horizontal) < .966)
	{
		return;
	}
	ResolveShot(TraceSight(Start, FMath::VRandCone(Direction, FMath::DegreesToRadians(WeaponComp->Stats.Spread)), 9000.f));
}

bool ADepotCharacter::ResolveShot(const FHitResult& H)
{
	auto Mode = GetWorld()->GetAuthGameMode<AYardMode>();
	auto State = Mode ? Mode->GetGameState<ADepotMatch>() : nullptr;
	if(!State || State->IsFinished())
	{
		return false;
	}
	if(!Controller || !HP)
	{
		return false;
	}
	if(Reload > 0 || !WeaponComp->Clock.IsReady())
	{
		return false;
	}
	if(Ammo <= 0)
	{
		ReloadWeapon();
		return false;
	}
	--Ammo;
	Shield = 0;
	const auto& Stats = WeaponComp->Stats;
	WeaponComp->Clock.Fired(IsPlayerControlled() ? Stats.Interval : FMath::Max(Stats.AIInterval, Stats.Interval));
	Kick = FMath::Min(3.f, Kick + .58f);
	if(IsPlayerControlled())
	{
		auto R = Controller->GetControlRotation();
		R.Pitch = FMath::Min(85., FRotator::NormalizeAxis(R.Pitch) + (Aim ? Stats.AimKick : Stats.Kick));
		if(Stats.Yaw > 0)
		{
			R.Yaw += FMath::FRandRange(-Stats.Yaw, Stats.Yaw);
		}
		Controller->SetControlRotation(R);
	}
#if WITH_EDITOR
	if(IsPlayerControlled())
	{
		LastPlayerShot = H;
	}
#endif
	const FVector End = H.bBlockingHit ? H.ImpactPoint : H.TraceEnd;
	if(H.bBlockingHit)
	{
		auto Victim = Cast<ADepotCharacter>(H.GetActor());
		auto Practice = Cast<ADepotRange>(Mode);
		if(Victim && !(Practice && Practice->IsSafe(*Victim)) && Victim->HP && Victim->Team() != Team() && Victim->Shield <= 0)
		{
			// The capsule follows stairs and crouch. Use the target's local height, not world Z.
			float HalfHeight = Victim->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			bool HeadHit = (End.Z - Victim->GetActorLocation().Z) > HalfHeight - Victim->HeadZone;
			const int32 Damage = Stats.DamageAt(H.Distance * .01, HeadHit);
			const int32 Loss = FMath::Min(Victim->HP, Damage);
			Victim->HP -= Loss;
			if(Practice && IsPlayerControlled())
			{
				Practice->HitSummary =
					FString::Printf(TEXT("%s  %.1f m    伤害 %d    扣血 %d"), HeadHit ? TEXT("头部") : TEXT("身体"), H.Distance * .01, Damage, Loss);
				Practice->HitUntil = GetWorld()->GetTimeSeconds() + 2.5;
			}
			Hit = .15f;
			Victim->Hurt = .26f;
			if(!Victim->HP)
			{
				Mode->Eliminate(Victim, this);
			}
		}
	}
	// Cosmetic only. Don't start a tracer behind the wall on very close hits.
	const FVector Direction = (H.TraceEnd - H.TraceStart).GetSafeNormal();
	if(FVector::DistSquared(H.TraceStart, End) > FMath::Square(90.))
	{
		DrawDebugLine(GetWorld(), H.TraceStart + Direction * 65 + GetActorRightVector() * 12 - FVector(0, 0, 10), End,
					  Team() ? FColor::Orange : FColor::Cyan, false, .04f, 0, 1);
	}
	else if(H.bBlockingHit)
	{
		DrawDebugPoint(GetWorld(), End + H.ImpactNormal * .5f, 5.f, FColor::Orange, false, .09f);
	}
	return true;
}

void ADepotCharacter::Tick(float Dt)
{
	Super::Tick(Dt);
	auto Match = GetWorld()->GetGameState<ADepotMatch>();
	auto PC = Cast<APlayerController>(Controller);
	if(!Match || !Controller || !Loadout)
	{
		return;
	}
#if WITH_EDITOR
	static const bool bRangeTest = FParse::Param(FCommandLine::Get(), TEXT("RangeTest"));
	static const bool bDepotTest = FParse::Param(FCommandLine::Get(), TEXT("DepotTest"));
	static const bool bStudioTest = FParse::Param(FCommandLine::Get(), TEXT("StudioTest"));
	FString ConfigScenario;
	if(PC && FParse::Value(FCommandLine::Get(), TEXT("ConfigTest="), ConfigScenario))
	{
		TickConfigTest(*this, *PC, ConfigScenario);
	}
	if(PC && bStudioTest)
	{
		TickStudioTest(*this, *PC);
	}
	if(PC && bRangeTest)
	{
		TickRangeTest(*this, *PC);
	}
	if(PC && bDepotTest)
	{
		TickDepotTest(*this, *PC, Match->IsFinished());
	}
#endif
	const bool RestartInput = PC && IsInputDown(*PC, TEXT("IA_RestartMatch"));
	const bool RestartPressed = RestartInput && !bLastRestart;
	bLastRestart = RestartInput;
	if(Match->IsFinished())
	{
		if(RestartPressed)
		{
			UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
		}
		return;
	}
	if(!HP)
	{
		ClearSprintShot();
		bSprinting = false;
		Wait = FMath::Max(0.f, Wait - Dt);
		return;
	}
	Shield -= Dt;
	WeaponComp->Clock.Advance(Dt);
	Hurt -= Dt;
	Hit -= Dt;
	Frag -= Dt;
	SlideLock -= Dt;
	Kick = FMath::Max(0.f, Kick - Dt * 3);
	if(Reload > 0 && (Reload -= Dt) <= 0)
	{
		Ammo = WeaponComp->Stats.Magazine;
		Reload = 0;
	}
	if(!Ammo && WeaponComp->Clock.IsReady())
	{
		ReloadWeapon();
	}
	if(PC)
	{
		InputFrame(Dt);
	}
	else
	{
		UpdateLowReady(TraceSight(GetPawnViewLocation(), GetBaseAimRotation().Vector(), Loadout->LowerStart), Dt);
	}
	Visuals(Dt);
}

void ADepotCharacter::StartSlide()
{
	auto Move = GetCharacterMovement();
	if(SlideLock > 0 || !Move->IsMovingOnGround() || GetVelocity().Size2D() < 430)
	{
		return;
	}
	SlideDir = GetVelocity().GetSafeNormal2D();
	Slide = SlideDuration;
	SlideLock = SlideDuration + .45f;
	Crouch();
	Move->GroundFriction = 0;
	Move->BrakingDecelerationWalking = 0;
	Move->MaxWalkSpeedCrouched = SlideSpeed;
	Move->Velocity = SlideDir * SlideSpeed;
}

void ADepotCharacter::ResumeWalking()
{
	auto Move = GetCharacterMovement();
	const auto Defaults = GetClass()->GetDefaultObject<ADepotCharacter>()->GetCharacterMovement();
	Move->GroundFriction = Defaults->GroundFriction;
	Move->BrakingDecelerationWalking = Defaults->BrakingDecelerationWalking;
	Move->MaxWalkSpeedCrouched = Defaults->MaxWalkSpeedCrouched;
	Slide = 0;
}

void ADepotCharacter::InputFrame(float Dt)
{
	auto PC = CastChecked<APlayerController>(Controller);
	auto Move = GetCharacterMovement();
	const FVector2D Look = InputAxis2D(*PC, TEXT("IA_Look"));
	const FVector2D MoveAxis = InputAxis2D(*PC, TEXT("IA_Move"));
	const bool bFire = IsInputDown(*PC, TEXT("IA_Fire"));
	const bool bAimKey = IsInputDown(*PC, TEXT("IA_Aim"));
	const bool bSprintKey = IsInputDown(*PC, TEXT("IA_Sprint"));
	const bool bCrouchSlideKey = IsInputDown(*PC, TEXT("IA_CrouchSlide"));
	const bool bJumpKey = IsInputDown(*PC, TEXT("IA_Jump"));
	const bool bReloadKey = IsInputDown(*PC, TEXT("IA_Reload"));
	const bool bFirePressed = bFire && !bLastFire;
	const bool bCrouchPressed = bCrouchSlideKey && !bLastCrouchSlide;
	const bool bJumpPressed = bJumpKey && !bLastJump;
	const bool bReloadPressed = bReloadKey && !bLastReload;
	bLastFire = bFire;
	bLastCrouchSlide = bCrouchSlideKey;
	bLastJump = bJumpKey;
	bLastReload = bReloadKey;
	if(bFirePressed && bSprinting && Reload <= 0.f && WeaponComp->Stats.RunToFireDelay > 0.f && SprintToFire <= 0.f)
	{
		SprintToFire = WeaponComp->Stats.RunToFireDelay;
		if(WeaponComp->Stats.Marksman)
		{
			bSprintShotPending = true;
		}
	}
	if(SprintToFire > 0.f)
	{
		SprintToFire = FMath::Max(0.f, SprintToFire - Dt);
	}
	UpdateSpread(Dt);
	Aim = bAimKey && Reload <= 0;
	const bool Scoped = Aim && WeaponComp->Stats.IsScoped();
	if(Scoped)
	{
		const float ZoomAxis = InputAxis1D(*PC, TEXT("IA_ScopeZoom"));
		const bool bZoomKey = FMath::Abs(ZoomAxis) > .5f;
		const int Steps = !bLastScopeZoom && bZoomKey ? (ZoomAxis > 0.f ? 1 : -1) : 0;
		bLastScopeZoom = bZoomKey;
		ScopePower = FMath::Clamp(ScopePower + Steps, 3, 7);
	}
	else
	{
		bLastScopeZoom = false;
	}
	float Sens = Scoped ? .16f / ScopePower : Aim ? .105f : .16f;
	auto R = PC->GetControlRotation();
	R.Pitch = FMath::Clamp(FRotator::NormalizeAxis(R.Pitch) + Look.Y * Sens, -85., 85.);
	R.Yaw += Look.X * Sens;
	PC->SetControlRotation(R);
	bool Fire = bFire;
	bool Sprint = bSprintKey && !Aim && !Fire && SprintToFire <= 0.f && !bSprintShotPending;
	Move->MaxWalkSpeed = Sprint ? SprintSpeed : Aim ? WeaponComp->Stats.AimSpeed : WeaponComp->Stats.Speed;
	if(bCrouchPressed)
	{
		StartSlide();
	}
	if(Slide > 0)
	{
		Slide -= Dt;
		if(Slide <= 0 || !Move->IsMovingOnGround())
		{
			ResumeWalking();
		}
		else
		{
			Move->Velocity = SlideDir * FMath::Lerp(325.f, SlideSpeed, Slide / SlideDuration);
		}
	}
	if(Slide <= 0)
	{
		if(bCrouchSlideKey)
		{
			Crouch();
		}
		else
		{
			UnCrouch();
		}
		AddMovementInput(GetActorForwardVector(), MoveAxis.Y);
		AddMovementInput(GetActorRightVector(), MoveAxis.X);
		if(bJumpPressed)
		{
			Jump();
		}
	}
	bSprinting = Sprint && !bIsCrouched && Move->IsMovingOnGround() && GetVelocity().Size2D() > 30.f;
	if(bReloadPressed)
	{
		ReloadWeapon();
	}
	// The visible reticle still drives low-ready and test-range interaction. Every bullet traces its own shot.
	const FHitResult Sight = CrosshairTrace(*PC);
	const bool bReloadConfigKey = IsInputDown(*PC, TEXT("IA_ReloadConfig"));
	const bool bInteractKey = IsInputDown(*PC, TEXT("IA_Interact"));
	const bool bSelect1Key = IsInputDown(*PC, TEXT("IA_SelectWeapon1"));
	const bool bSelect2Key = IsInputDown(*PC, TEXT("IA_SelectWeapon2"));
	const bool bSelect3Key = IsInputDown(*PC, TEXT("IA_SelectWeapon3"));
	const bool bReloadConfigPressed = bReloadConfigKey && !bLastReloadConfig;
	const bool bInteractPressed = bInteractKey && !bLastInteract;
	const bool bSelect1Pressed = bSelect1Key && !bLastSelect1;
	const bool bSelect2Pressed = bSelect2Key && !bLastSelect2;
	const bool bSelect3Pressed = bSelect3Key && !bLastSelect3;
	bLastReloadConfig = bReloadConfigKey;
	bLastInteract = bInteractKey;
	bLastSelect1 = bSelect1Key;
	bLastSelect2 = bSelect2Key;
	bLastSelect3 = bSelect3Key;
	if(auto Practice = GetWorld()->GetAuthGameMode<ADepotRange>())
	{
		Practice->HandleInput(*this, Sight, bReloadConfigPressed, bSelect1Pressed, bSelect2Pressed, bSelect3Pressed, bInteractPressed);
	}
	UpdateLowReady(Sight, Dt);
	const bool bFullyAimed = IsFullyAimed();
	const bool bSprintReady = SprintToFire <= 0.f;
	bool Trigger = WeaponComp->Stats.Marksman ? bFirePressed : Fire;
	if(bSprintShotPending && bSprintReady)
	{
		Trigger = true;
		bSprintShotPending = false;
	}
	if(!bSprintReady)
	{
		Trigger = false;
	}
	if(Trigger && Reload <= 0)
	{
		// Bound catch-up after hitches. Never accumulate credit while the trigger is up.
		for(int32 I = 0; I < (WeaponComp->Stats.Marksman ? 1 : 4) && WeaponComp->Clock.IsReady() && Ammo > 0; ++I)
		{
			const FHitResult Shot = PlayerShotTrace(Sight, bFullyAimed);
			if(ResolveShot(Shot) && !bFullyAimed)
			{
				HipSpread = FMath::Min(WeaponComp->Stats.HipSpreadMax, HipSpread + WeaponComp->Stats.HipSpreadPerShot);
				HipSpreadDelay = WeaponComp->Stats.HipSpreadRecoveryDelay;
			}
		}
	}
	else
	{
		WeaponComp->Clock.Left = FMath::Max(0., WeaponComp->Clock.Left);
	}
}
