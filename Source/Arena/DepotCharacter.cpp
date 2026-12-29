#include "DepotCharacter.h"
#include "DepotMotion.h"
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
#include "InputCoreTypes.h"
#include "DepotTests.h"
#include "DepotReloadNotify.h"
#include "Animation/AnimSequence.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"

ADepotCharacter::ADepotCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UDepotBodyMesh>(ACharacter::MeshComponentName))
{
	const TCHAR* FinishPath = TEXT("/Game/FPS/Materials/M_OcularNeutral");
	if(FPackageName::DoesPackageExist(FinishPath))
	{
		OcularFinish = LoadObject<UMaterialInterface>(nullptr, FinishPath);
	}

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
		if(const UInputAction* ReloadConfig = FindInputAction(TEXT("IA_ReloadConfig")))
		{
			InputContext->UnmapAllKeysFromAction(ReloadConfig);
		}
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
	if(MotionView)
	{
		MotionView->Unmount(*this);
		MotionView.Reset();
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
	if(IsPlayerControlled())
	{
		if(auto Mode = GetWorld()->GetAuthGameMode<AYardMode>())
		{
			WeaponComp->Slot = Mode->PlayerEquipment.FirstSlot();
		}
	}
	ConfigureWeapon();
	if(!Loadout)
	{
		return;
	}
	Breath = DepotBreathMax;
	bBreathExhausted = false;
	bHoldingBreath = false;
	BreathExhaustedElapsed = 0;
	HP = MaxHealth;
	LowReady = Wait = Reload = Slide = SlideLock = Hurt = AimTime = Zoom = CameraDrop = 0;
	HitMarker = {};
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
	AimMotion = {};
	ClearSprintShot();
	bReloadQueued = false;
	bReloadUsesEvents = false;
	bCancelUsesEvents = false;
	bSprintRequested = false;
	bSprinting = false;
	bHoldingBreath = false;
	Aim = false;
	AimTime = 0;
	ReloadPhase = EDepotReloadPhase::None;
	Reload = 0;
	ReloadCancelRemaining = 0;
	SwitchPhase = EDepotSwitchPhase::None;
	SwitchRemaining = 0;
	SwitchTargetSlot = INDEX_NONE;
	SwitchTargetId.Reset();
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

void ADepotCharacter::ApplyWeaponDefinition()
{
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
	if(IsPlayerControlled())
	{
		WeaponComp->ConfigureStats(Mode->FindPlayerStats(WeaponComp->Slot));
		AimMotion = {};
		auto& Stats = WeaponComp->Stats;
		AimTuning = Mode->Balance.AimCatalog.Resolve(Stats.Id, Stats.EquippedParts, Stats.BreathTime);
		Stats.BreathTime = AimTuning.BreathSeconds;
	}
	else
	{
		WeaponComp->Configure(Mode->Balance, true);
	}
	ResetSpread();
	UDepotLoadout* Mapped = nullptr;
	if(HasWeapon())
	{
		Mapped = Mode->ResolveLoadout(WeaponComp->Stats);
		if(!Mapped && IsPlayerControlled())
		{
			UE_LOG(LogTemp, Warning, TEXT("No loadout mapping for player weapon %s"), *WeaponComp->Stats.Id);
			WeaponComp->Stats = {};
		}
		else if(!Mapped)
		{
			UE_LOG(LogTemp, Warning, TEXT("No loadout mapping for weapon %s"), *WeaponComp->Stats.Id);
		}
	}
	if(Mapped)
	{
		Loadout = Mapped;
	}
	else if(IsPlayerControlled())
	{
		Loadout = Mode->ResolveUnarmedLoadout();
	}
	if(!Loadout)
	{
		return;
	}
	ScopePower = WeaponComp->Stats.HasFixedScope() ? 8 : 3;
	if(GetMesh()->GetSkeletalMeshAsset())
	{
		if(HasWeapon())
		{
			MountRifle(WorldGunComp, GetMesh());
			if(IsPlayerControlled())
			{
				MountRifle(FirstGunComp, ArmsComp);
			}
		}
		else
		{
			DismountRifle(WorldGunComp);
			DismountRifle(FirstGunComp);
		}
	}
	LastPose = LastArmPose = -1;
}

void ADepotCharacter::InitializeWeaponState()
{
	ReloadPhase = EDepotReloadPhase::None;
	Reload = 0;
	ReloadCancelRemaining = 0;
	bReloadQueued = false;
	bReloadUsesEvents = false;
	bCancelUsesEvents = false;
	Ammo = WeaponComp->Stats.Magazine;
	Reserve = WeaponComp->Stats.Reserve;
	UnloadedAmmo = 0;
}

void ADepotCharacter::ConfigureWeapon()
{
	ClearSprintShot();
	bSprintRequested = false;
	bSprinting = false;
	bHolstered = false;
	SwitchPhase = EDepotSwitchPhase::None;
	SwitchRemaining = 0;
	SwitchTargetSlot = INDEX_NONE;
	SwitchTargetId.Reset();
	InactiveWeapons.Reset();
	bReloadQueued = false;
	bReloadUsesEvents = false;
	bCancelUsesEvents = false;
	ApplyWeaponDefinition();
	SetViewModelVisible(true);
	if(!Loadout)
	{
		return;
	}
	if(HasWeapon())
	{
		InitializeWeaponState();
	}
	else
	{
		ReloadPhase = EDepotReloadPhase::None;
		Reload = 0;
		ReloadCancelRemaining = 0;
		bReloadQueued = false;
		bReloadUsesEvents = false;
		bCancelUsesEvents = false;
		Ammo = 0;
		Reserve = 0;
		UnloadedAmmo = 0;
	}
	ReloadBlend = 0;
	LastPose = LastArmPose = -1;
}

bool ADepotCharacter::ReloadWeapon()
{
	if(!WeaponComp || !HasWeapon() || bHolstered)
	{
		return false;
	}
	const auto& Stats = WeaponComp->Stats;
	if(!IsPlayerControlled())
	{
		if(Reload > 0 || Reserve <= 0 || Ammo >= Stats.Magazine)
		{
			return false;
		}
		Reload = Stats.ReloadTime;
		ClearSprintShot();
		return true;
	}
	if(ReloadPhase != EDepotReloadPhase::None || SwitchPhase != EDepotSwitchPhase::None || Reserve <= 0 || Ammo >= Stats.Magazine)
	{
		return false;
	}
	if(Slide > 0 || (Stats.IsBolt() && !WeaponComp->Clock.IsReady()))
	{
		bReloadQueued = true;
		return true;
	}
	StartReload(EDepotReloadPhase::Stage1, Ammo == 0);
	return true;
}

void ADepotCharacter::StartReload(EDepotReloadPhase FromPhase, bool bStartedEmpty)
{
	if(FromPhase == EDepotReloadPhase::None)
	{
		ReloadPhase = EDepotReloadPhase::None;
		Reload = 0;
		return;
	}
	ReloadPhase = FromPhase;
	bReloadStartedEmpty = bStartedEmpty;
	WoodFrame = 0.f;
	WoodSection = bStartedEmpty ? 0 : 58;
	ReloadCancelRemaining = 0;
	bReloadQueued = false;
	bReloadUsesEvents = !MotionView && ReloadClipHasEvents();
	bCancelUsesEvents = false;
	if(FromPhase == EDepotReloadPhase::Stage2)
	{
		Reload = WeaponComp->Stats.ReloadTime * (1.f - DepotReloadMagOutFraction);
	}
	else if(FromPhase == EDepotReloadPhase::Stage3)
	{
		Reload = WeaponComp->Stats.ReloadTime * (1.f - DepotReloadMagInFraction);
	}
	else
	{
		Reload = WeaponComp->Stats.ReloadTime;
	}
	ClearSprintShot();
}

void ADepotCharacter::SaveCurrentWeaponState()
{
	if(!WeaponComp || !HasWeapon())
	{
		return;
	}
	FDepotWeaponState State;
	if(WeaponComp->Stats.IsBolt())
	{
		State.BoltReadyAt = GetWorld()->GetTimeSeconds() + WeaponComp->Clock.Left;
	}
	State.Ammo = Ammo;
	State.Reserve = Reserve;
	State.UnloadedAmmo = UnloadedAmmo;
	if(ReloadPhase == EDepotReloadPhase::Stage2)
	{
		State.Phase = EDepotReloadPhase::Stage2;
		State.bReloadStartedEmpty = bReloadStartedEmpty;
	}
	const FString Key = WeaponComp->Stats.Instance.IsEmpty() ? WeaponComp->Stats.Id : WeaponComp->Stats.Instance;
	InactiveWeapons.Add(Key, State);
}

void ADepotCharacter::RestoreCurrentWeaponState()
{
	if(const FDepotWeaponState* State = InactiveWeapons.Find(SwitchTargetId))
	{
		if(WeaponComp->Stats.IsBolt())
		{
			WeaponComp->Clock.Left = FMath::Max(0., State->BoltReadyAt - GetWorld()->GetTimeSeconds());
		}
		Ammo = State->Ammo;
		Reserve = State->Reserve;
		UnloadedAmmo = State->UnloadedAmmo;
		if(State->Phase == EDepotReloadPhase::Stage2)
		{
			StartReload(EDepotReloadPhase::Stage2, State->bReloadStartedEmpty);
		}
		else
		{
			ReloadPhase = EDepotReloadPhase::None;
			Reload = 0;
		}
		InactiveWeapons.Remove(SwitchTargetId);
	}
	else
	{
		InitializeWeaponState();
	}
	ReloadCancelRemaining = 0;
}

bool ADepotCharacter::BeginSwitch(int32 TargetSlot)
{
	if(SwitchPhase != EDepotSwitchPhase::None || !IsPlayerControlled())
	{
		return false;
	}
	auto Mode = GetWorld()->GetAuthGameMode<AYardMode>();
	if(!Mode)
	{
		return false;
	}
	TargetSlot = Mode->ResolvePlayerSlot(TargetSlot);
	const FDepotStats* Target = Mode->FindPlayerStats(TargetSlot);
	if(TargetSlot == INDEX_NONE || !Target)
	{
		return false;
	}
	if(TargetSlot == WeaponComp->Slot)
	{
		if(!bHolstered)
		{
			return false;
		}
		bHolstered = false;
		SwitchTargetSlot = WeaponComp->Slot;
		SwitchTargetId.Reset();
		SwitchPhase = EDepotSwitchPhase::Equip;
		SwitchRemaining = FMath::Max(.02f, Loadout ? Loadout->EquipSeconds : .32f);
		ReloadBlend = 0;
		LastPose = LastArmPose = -1;
		Aim = false;
		AimTime = 0;
		SetViewModelVisible(true);
		return true;
	}
	const FString TargetId = Target->Instance.IsEmpty() ? Target->Id : Target->Instance;
	if(bHolstered)
	{
		// Nothing is in hand: skip the holster phase and go straight to the new draw.
		SaveCurrentWeaponState();
		bReloadQueued = false;
		bReloadUsesEvents = false;
		bCancelUsesEvents = false;
		bHoldingBreath = false;
		ClearSprintShot();
		Aim = false;
		AimTime = 0;
		ReloadPhase = EDepotReloadPhase::None;
		Reload = 0;
		ReloadCancelRemaining = 0;
		SwitchTargetSlot = TargetSlot;
		SwitchTargetId = TargetId;
		WeaponComp->Slot = TargetSlot;
		ApplyWeaponDefinition();
		RestoreCurrentWeaponState();
		bHolstered = false;
		SetViewModelVisible(true);
		SwitchPhase = EDepotSwitchPhase::Equip;
		SwitchRemaining = FMath::Max(.02f, Loadout ? Loadout->EquipSeconds : .32f);
		ReloadBlend = 0;
		LastPose = LastArmPose = -1;
		return true;
	}
	SaveCurrentWeaponState();
	bReloadQueued = false;
	bReloadUsesEvents = false;
	bCancelUsesEvents = false;
	bHoldingBreath = false;
	ClearSprintShot();
	Aim = false;
	AimTime = 0;
	ReloadPhase = EDepotReloadPhase::None;
	Reload = 0;
	ReloadCancelRemaining = 0;
	SwitchTargetSlot = TargetSlot;
	SwitchTargetId = TargetId;
	AimMotion = {};
	SwitchPhase = EDepotSwitchPhase::Holster;
	SwitchRemaining = FMath::Max(.02f, Loadout ? Loadout->HolsterSeconds : .18f);
	return true;
}

void ADepotCharacter::AdvanceSwitch(float Dt)
{
	if(SwitchPhase == EDepotSwitchPhase::None)
	{
		return;
	}
	SwitchRemaining -= Dt;
	if(SwitchRemaining > 0)
	{
		return;
	}
	if(SwitchPhase == EDepotSwitchPhase::Holster)
	{
		SwitchRemaining = 0;
		if(SwitchTargetSlot == INDEX_NONE)
		{
			bHolstered = true;
			SetViewModelVisible(false);
			SwitchPhase = EDepotSwitchPhase::None;
			SwitchTargetId.Reset();
			return;
		}
		SetViewModelVisible(false);
		WeaponComp->Slot = SwitchTargetSlot;
		ApplyWeaponDefinition();
		RestoreCurrentWeaponState();
		bHolstered = false;
		SetViewModelVisible(true);
		SwitchPhase = EDepotSwitchPhase::Equip;
		SwitchRemaining = FMath::Max(.02f, Loadout ? Loadout->EquipSeconds : .32f);
		ReloadBlend = 0;
		LastPose = LastArmPose = -1;
		return;
	}
	SwitchPhase = EDepotSwitchPhase::None;
	SwitchRemaining = 0;
	SwitchTargetSlot = INDEX_NONE;
	SwitchTargetId.Reset();
}

void ADepotCharacter::AdvanceReload(float Dt)
{
	if(!IsPlayerControlled())
	{
		if(Reload <= 0)
		{
			return;
		}
		Reload = FMath::Max(0.f, Reload - Dt);
		if(Reload > 0)
		{
			return;
		}
		const int32 Load = FMath::Min(WeaponComp->Stats.Magazine - Ammo, Reserve);
		Ammo += Load;
		Reserve -= Load;
		return;
	}
	if(ReloadPhase == EDepotReloadPhase::None)
	{
		return;
	}
	if(ReloadPhase == EDepotReloadPhase::CancelRecover)
	{
		if(!bCancelUsesEvents)
		{
			ReloadCancelRemaining = FMath::Max(0.f, ReloadCancelRemaining - Dt);
			if(ReloadCancelRemaining <= 0)
			{
				FinishReloadCancel();
			}
		}
		return;
	}
	if(SwitchPhase != EDepotSwitchPhase::None || Slide > 0)
	{
		return;
	}
	if(MotionView && WeaponComp->Stats.IsWood())
	{
		AdvanceWoodReload(Dt);
		return;
	}
	const float MagOut = WeaponComp->Stats.ReloadTime * (1.f - DepotReloadMagOutFraction);
	const float MagIn = WeaponComp->Stats.ReloadTime * (1.f - DepotReloadMagInFraction);
	float Step = Dt;
	if(MotionView && bReloadStartedEmpty && !WeaponComp->Stats.IsBoxMagazine() && WeaponComp->Stats.Id != TEXT("m249"))
	{
		// Stretch only the time after magazine insertion, including the crossing frame.
		const float BeforeInsert = FMath::Clamp(Reload - MagIn, 0.f, Dt);
		Step = BeforeInsert + (Dt - BeforeInsert) / DepotEmptyReloadTailScale;
	}
	Reload = FMath::Max(0.f, Reload - Step);
	if(bReloadUsesEvents)
	{
		return;
	}
	if(ReloadPhase == EDepotReloadPhase::Stage1 && Reload <= MagOut)
	{
		CompleteMagOut();
	}
	if(ReloadPhase == EDepotReloadPhase::Stage2 && Reload <= MagIn)
	{
		CompleteMagIn();
	}
	if(ReloadPhase == EDepotReloadPhase::Stage3 && Reload <= 0)
	{
		FinishReload();
	}
}

void ADepotCharacter::AdvanceWoodReload(float Dt)
{
	// Both clips use neutral hand poses between groups. Commit one round per crossed contact.
	static constexpr int32 Contacts[] = {86, 115, 137, 163, 211, 237, 263, 315, 342, 367};
	static constexpr int32 Partial[] = {87, 114, 139, 189, 216, 268};
	static constexpr int32 Starts[] = {291, 239, 160, 58};
	static constexpr int32 Ends[] = {0, 291, 239, 160};
	const auto& Stats = WeaponComp->Stats;
	const bool bEmpty = bReloadStartedEmpty;
	const float EndFrame = bEmpty ? 431.f : 334.f;
	const float CloseFrame = bEmpty ? 388.f : 291.f;
	const TConstArrayView<int32> Rounds = bEmpty ? MakeConstArrayView(Contacts) : MakeConstArrayView(Partial);
	float Advance = Dt * 431.f / Stats.ReloadTime;
	while(Advance > 0.f && WoodFrame < EndFrame)
	{
		if(bEmpty && WoodFrame < Contacts[UE_ARRAY_COUNT(Contacts) - 1] && (Reserve == 0 || Ammo >= Stats.Magazine))
		{
			WoodFrame = CloseFrame;
			WoodSection = 0;
		}
		if(WoodSection && WoodFrame >= WoodSection)
		{
			const int32 Count = FMath::Min3(Stats.Magazine - Ammo, Reserve, 3);
			WoodFrame = Starts[Count];
			WoodSection = Ends[Count];
		}
		float Target = WoodSection ? float(WoodSection) : EndFrame;
		for(int32 Contact : Rounds)
		{
			if(Contact > WoodFrame && Contact < Target)
			{
				Target = Contact;
				break;
			}
		}
		if(Advance + WoodFrame >= Target)
		{
			Advance = FMath::Max(0.f, Advance - (Target - WoodFrame));
			WoodFrame = Target;
		}
		else
		{
			WoodFrame += Advance;
			Advance = 0.f;
		}
		if(WoodFrame == Target && Rounds.Contains(int32(Target)) && Reserve > 0 && Ammo < Stats.Magazine)
		{
			++Ammo;
			--Reserve;
		}
	}
	Reload = Stats.ReloadTime * (EndFrame - WoodFrame) / 431.f;
	if(WoodFrame >= EndFrame)
	{
		FinishReload();
	}
}

bool ADepotCharacter::ReloadClipHasEvents() const
{
	if(!IsPlayerControlled() || !Loadout || !Loadout->ReloadClip)
	{
		return false;
	}
	for(const FAnimNotifyEvent& Event : Loadout->ReloadClip->Notifies)
	{
		if(Cast<UDepotReloadNotify>(Event.Notify.Get()))
		{
			return true;
		}
	}
	return false;
}

bool ADepotCharacter::CancelClipHasEvents() const
{
	if(!IsPlayerControlled() || !Loadout || !Loadout->CancelClip)
	{
		return false;
	}
	for(const FAnimNotifyEvent& Event : Loadout->CancelClip->Notifies)
	{
		if(Cast<UDepotReloadNotify>(Event.Notify.Get()))
		{
			return true;
		}
	}
	return false;
}

void ADepotCharacter::CompleteMagOut()
{
	if(ReloadPhase != EDepotReloadPhase::Stage1)
	{
		return;
	}
	// Keep rounds that do not fit in reserve with the weapon until insertion.
	const int32 Returned = FMath::Min(WeaponComp->Stats.Reserve - Reserve, Ammo);
	Reserve += Returned;
	UnloadedAmmo += Ammo - Returned;
	Ammo = 0;
	ReloadPhase = EDepotReloadPhase::Stage2;
}

void ADepotCharacter::CompleteMagIn()
{
	if(ReloadPhase != EDepotReloadPhase::Stage2)
	{
		return;
	}
	const int32 Load = FMath::Min(WeaponComp->Stats.Magazine - UnloadedAmmo, Reserve);
	Ammo = UnloadedAmmo + Load;
	UnloadedAmmo = 0;
	Reserve -= Load;
	ReloadPhase = EDepotReloadPhase::Stage3;
}

void ADepotCharacter::FinishReload()
{
	ReloadPhase = EDepotReloadPhase::None;
	bReloadUsesEvents = false;
	Reload = 0;
}

void ADepotCharacter::FinishReloadCancel()
{
	ReloadPhase = EDepotReloadPhase::None;
	bCancelUsesEvents = false;
	ReloadCancelRemaining = 0;
	Reload = 0;
}

void ADepotCharacter::UpdateBreath(float Dt)
{
	if(bHoldingBreath)
	{
		if(!HasWeapon() || bBreathExhausted || WeaponComp->Stats.BreathTime <= 0)
		{
			bHoldingBreath = false;
		}
		else
		{
			Breath = FMath::Max(0.f, Breath - float(DepotBreathMax * Dt / WeaponComp->Stats.BreathTime));
			if(Breath <= 0.f)
			{
				ExhaustBreath();
			}
		}
	}
	if(bBreathExhausted)
	{
		BreathExhaustedElapsed += Dt;
		if(BreathExhaustedElapsed < DepotBreathRecoveryDelay)
		{
			Breath = 0.f;
		}
		else
		{
			Breath = FMath::Min(DepotBreathMax, (BreathExhaustedElapsed - DepotBreathRecoveryDelay) * DepotBreathRecovery);
		}
		if(BreathExhaustedElapsed >= DepotBreathFullSeconds)
		{
			Breath = DepotBreathMax;
			bBreathExhausted = false;
		}
		return;
	}
	if(!bHoldingBreath)
	{
		Breath = FMath::Min(DepotBreathMax, Breath + DepotBreathRecovery * Dt);
	}
}

void ADepotCharacter::ExhaustBreath()
{
	Breath = 0.f;
	bBreathExhausted = true;
	bHoldingBreath = false;
	BreathExhaustedElapsed = 0;
}

void ADepotCharacter::HandleReloadNotify(USkeletalMeshComponent* MeshComp, FName Event)
{
	if(!IsPlayerControlled() || MeshComp != ArmsComp)
	{
		return;
	}
	if(ReloadPhase == EDepotReloadPhase::Stage1 && Event == TEXT("MagOut") && bReloadUsesEvents)
	{
		CompleteMagOut();
		return;
	}
	if(ReloadPhase == EDepotReloadPhase::Stage2 && Event == TEXT("MagIn") && bReloadUsesEvents)
	{
		CompleteMagIn();
		return;
	}
	if(ReloadPhase == EDepotReloadPhase::Stage3 && Event == TEXT("ReloadReady") && bReloadUsesEvents)
	{
		FinishReload();
		return;
	}
	if(ReloadPhase == EDepotReloadPhase::CancelRecover && Event == TEXT("ReloadCancelReady") && bCancelUsesEvents)
	{
		FinishReloadCancel();
		return;
	}
	UE_LOG(LogTemp, Display, TEXT("Ignored reload notify %s on %s at phase %d"), *Event.ToString(), *WeaponComp->Stats.Id, int32(ReloadPhase));
}

void ADepotCharacter::SupplyReserve()
{
	auto Mode = GetWorld()->GetAuthGameMode<AYardMode>();
	if(!Mode)
	{
		return;
	}
	if(IsPlayerControlled())
	{
		if(HasWeapon())
		{
			Reserve = WeaponComp->Stats.Reserve;
		}
		for(auto& Pair : InactiveWeapons)
		{
			if(const FDepotStats* Gun = Mode->FindPlayerStatsByInstance(Pair.Key))
			{
				Pair.Value.Reserve = Gun->Reserve;
			}
		}
		return;
	}
	if(const FDepotStats* Active = Mode->Balance.Weapons.Find(WeaponComp->Stats.Id))
	{
		Reserve = Active->Reserve;
	}
	for(auto& Pair : InactiveWeapons)
	{
		if(const FDepotStats* Gun = Mode->Balance.Weapons.Find(Pair.Key))
		{
			Pair.Value.Reserve = Gun->Reserve;
		}
	}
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
	return TraceSight(Origin, Direction, DepotShotRange);
}

bool ADepotCharacter::IsFullyAimed() const
{
	return Aim && ReloadPhase == EDepotReloadPhase::None && SwitchPhase == EDepotSwitchPhase::None && AimTime >= .999f;
}

float ADepotCharacter::GetHipSpreadRadians() const
{
	constexpr float MinSpreadRadians = .001f;
	const float Spread = FMath::DegreesToRadians(HipSpread * SpreadPostureMultiplier());
	return Spread > MinSpreadRadians ? Spread : 0.f;
}

float ADepotCharacter::SpreadPostureMultiplier() const
{
	const FSpreadTransition& Blend = SpreadTransition;
	if(Blend.Elapsed >= Blend.Duration)
	{
		return Blend.Target;
	}

	const float Alpha = FMath::SmoothStep(0.f, Blend.Duration, Blend.Elapsed);
	return FMath::Lerp(Blend.Start, Blend.Target, Alpha);
}

void ADepotCharacter::UpdateSpreadPosture(float Dt)
{
	const auto* Mode = GetWorld()->GetAuthGameMode<AYardMode>();
	if(!Mode)
	{
		SpreadTransition = {};
	}
	else
	{
		const FDepotBalance& Balance = Mode->Balance;
		const bool bMoving = GetVelocity().Size2D() > FSpreadTransition::MovingSpeed;
		ESpreadPosture Next;
		float Target;
		if(Slide > 0.f)
		{
			Next = ESpreadPosture::Slide;
			Target = Balance.HipSpreadSlide;
		}
		else if(!GetCharacterMovement()->IsMovingOnGround())
		{
			Next = ESpreadPosture::Air;
			Target = Balance.HipSpreadAir;
		}
		else if(bIsCrouched)
		{
			Next = bMoving ? ESpreadPosture::CrouchMoving : ESpreadPosture::CrouchStill;
			Target = bMoving ? Balance.HipSpreadCrouchMoving : Balance.HipSpreadCrouchStill;
		}
		else
		{
			Next = bMoving ? ESpreadPosture::Moving : ESpreadPosture::Standing;
			Target = bMoving ? Balance.HipSpreadMoving : Balance.HipSpreadStanding;
		}

		FSpreadTransition& Blend = SpreadTransition;
		const ESpreadPosture Previous = Blend.Posture;
		if(Previous == ESpreadPosture::None || Previous == Next)
		{
			Blend.Target = Target;
		}
		else
		{
			// Retarget from the current value, including reversals during a transition.
			Blend.Start = SpreadPostureMultiplier();
			Blend.Target = Target;
			Blend.Elapsed = 0.f;
			if(Next == ESpreadPosture::Air)
			{
				Blend.Duration = FSpreadTransition::AirIn;
			}
			else if(Next == ESpreadPosture::Slide)
			{
				Blend.Duration = FSpreadTransition::SlideIn;
			}
			else if(Previous == ESpreadPosture::Air)
			{
				Blend.Duration = FSpreadTransition::AirOut;
			}
			else if(Previous == ESpreadPosture::Slide)
			{
				Blend.Duration = FSpreadTransition::SlideOut;
			}
			else
			{
				const bool bWasCrouched = Previous == ESpreadPosture::CrouchStill || Previous == ESpreadPosture::CrouchMoving;
				if(bWasCrouched != bIsCrouched)
				{
					Blend.Duration = bIsCrouched ? FSpreadTransition::CrouchIn : FSpreadTransition::CrouchOut;
				}
				else
				{
					Blend.Duration = bMoving ? FSpreadTransition::MoveIn : FSpreadTransition::MoveOut;
				}
			}
		}

		Blend.Posture = Next;
		Blend.Elapsed = FMath::Min(Blend.Elapsed + Dt, Blend.Duration);
	}
}

FRotator ADepotCharacter::GetViewRotation() const
{
	const FRotator Base = Super::GetViewRotation();
	if (AimMotion.CameraSway.IsIdentity())
	{
		return Base;
	}

	return (Base.Quaternion() * AimMotion.CameraSway).Rotator();
}

FHitResult ADepotCharacter::PlayerShotTrace(bool bFullyAimed)
{
	const FVector Eye = EyesComp->GetComponentLocation();
	const FQuat View = GetViewRotation().Quaternion();
	const FVector Forward = (View * AimMotion.SightRotation()).GetForwardVector();
	const FHitResult Target = TraceSight(Eye, Forward, DepotShotRange);
	const FVector Point = Target.bBlockingHit ? Target.ImpactPoint : Target.TraceEnd;
#if WITH_EDITOR
	LastAimPoint = Point;
#endif

	// An offset may not move the shot through the side of cover.
	const FVector Shift = View.RotateVector(FVector(0., AimMotion.OriginCm.X, AimMotion.OriginCm.Y));
	FVector Start = Eye;
	if (!Shift.IsNearlyZero() && !TraceSight(Eye, Shift.GetSafeNormal(), Shift.Size()).bBlockingHit)
	{
		Start += Shift;
	}
	if (Target.bStartPenetrating || (Point - Eye).IsNearlyZero())
	{
		return Target;
	}

	FVector Direction = (Point - Start).GetSafeNormal();
	const float Spread = bFullyAimed ? 0.f : GetHipSpreadRadians();
	if(Spread > 0.f)
	{
		Direction = FMath::VRandCone(Direction, Spread);
	}
	return TraceSight(Start, Direction, DepotShotRange);
}

void ADepotCharacter::AdvancePlayerAim(double Dt, FVector2D Look, bool bFiring)
{
	FRotator View = Controller->GetControlRotation();
	const double Before = FRotator::NormalizeAxis(View.Pitch);
	const double Manual = FMath::Clamp(Before + Look.Y, -DepotPitchLimit, DepotPitchLimit);
	Look.Y = Manual - Before;
	FVector2D Motion = FVector2D::ZeroVector;
	if (HasWeapon() && !bHolstered && SwitchPhase == EDepotSwitchPhase::None)
	{
		if(MotionView)
		{
			MotionView->AddTurnInput(Look.X);
		}

		Motion = AimMotion.Advance(AimTuning, Dt, Look, Zoom, BreathSwayScale(), bFiring, BreathDisorderWeight());
	}
	View.Pitch = FMath::Clamp(Manual + Motion.Y, -DepotPitchLimit, DepotPitchLimit);
	AimMotion.LimitPitch(Manual + Motion.Y - View.Pitch);
	View.Yaw += Look.X + Motion.X;
	Controller->SetControlRotation(View);
}

void ADepotCharacter::ResetSpread()
{
	HipSpread = WeaponComp->Stats.HipSpreadBase;
	HipSpreadDelay = 0.f;
	SpreadTransition = {};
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

EDepotHitZone ADepotCharacter::HitZoneAt(const FVector& Point) const
{
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float FromTop = HalfHeight - float(Point.Z - GetActorLocation().Z);
	if(FromTop <= HeadZone)
	{
		return EDepotHitZone::Head;
	}
	if(FromTop <= HeadZone + ChestZone)
	{
		return EDepotHitZone::Chest;
	}
	if(FromTop <= HeadZone + ChestZone + AbdomenZone)
	{
		return EDepotHitZone::Abdomen;
	}
	return EDepotHitZone::Limb;
}

float ADepotCharacter::BreathDisorderWeight() const
{
	if (!bBreathExhausted)
	{
		return 0.f;
	}

	const float FadeStart = DepotBreathDisorderSeconds - DepotBreathFadeSeconds;
	return 1.f - FMath::SmoothStep(FadeStart, DepotBreathDisorderSeconds, BreathExhaustedElapsed);
}

float ADepotCharacter::BreathSwayScale() const
{
	if (bHoldingBreath)
	{
		return AimTuning.HeldScale * .01;
	}

	return FMath::Lerp(1., AimTuning.ExhaustedScale * .01, BreathDisorderWeight());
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
	const bool bReloading = IsPlayerControlled() ? ReloadPhase != EDepotReloadPhase::None : Reload > 0;
	const bool bSwitching = IsPlayerControlled() && SwitchPhase != EDepotSwitchPhase::None;
	if(bReloading || bSwitching || !WeaponComp->Clock.IsReady())
	{
		return false;
	}
	if(Ammo <= 0)
	{
		ReloadWeapon();
		return false;
	}
	--Ammo;
	if(IsPlayerControlled() && bHoldingBreath)
	{
		const double BreathTime = FMath::Max(WeaponComp->Stats.BreathTime, .01);
		Breath = FMath::Max(0.f, Breath - float(DepotBreathMax / BreathTime));
		if(Breath <= 0.f)
		{
			ExhaustBreath();
		}
	}
	Shield = 0;
	const auto& Stats = WeaponComp->Stats;
	WeaponComp->Clock.Fired(IsPlayerControlled() ? Stats.Interval : FMath::Max(Stats.AIInterval, Stats.Interval));
	if(IsPlayerControlled())
	{
		if(MotionView)
		{
			MotionView->Fire();
		}
		const bool bADS = IsFullyAimed();
		AimMotion.Fire(AimTuning, bADS ? Stats.AimKick : Stats.Kick, Stats.Yaw, Stats.Interval, bADS, !Stats.IsSingleFire());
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
		if(!H.bStartPenetrating && H.GetComponent() && !Cast<APawn>(H.GetActor()))
		{
			Mode->ShowBulletHole(H);
		}
		if(Victim && !(Practice && Practice->IsSafe(*Victim)) && Victim->HP && Victim->Team() != Team() && Victim->Shield <= 0)
		{
			// The capsule follows stairs and crouch. Use the target's local height, not world Z.
			const EDepotHitZone Zone = Victim->HitZoneAt(End);
			const bool HeadHit = Zone == EDepotHitZone::Head;
			const int32 Damage = Stats.DamageAt(H.Distance * .01, HeadHit);
			const int32 Loss = FMath::Min(Victim->HP, Damage);
			Victim->HP -= Loss;
			if(Practice && IsPlayerControlled())
			{
				const TCHAR* ZoneName = Zone == EDepotHitZone::Head		? TEXT("头部")
									   : Zone == EDepotHitZone::Chest	? TEXT("胸部")
									   : Zone == EDepotHitZone::Abdomen ? TEXT("腹部")
																		: TEXT("四肢");
				Practice->HitSummary =
					FString::Printf(TEXT("%s  %.1f m    伤害 %d    扣血 %d"), ZoneName, H.Distance * .01, Damage, Loss);
				Practice->HitUntil = GetWorld()->GetTimeSeconds() + 2.5;
			}
			// Keep a kill visible through the next nonlethal hit in a burst.
			const bool bKilled = Victim->HP == 0;
			if(IsPlayerControlled() && Loss > 0 && (HitMarker.Remaining <= 0.f || !HitMarker.bKill || bKilled))
			{
				HitMarker = {FDepotHitMarker::Duration, HeadHit, bKilled};
			}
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
	return true;
}

void ADepotCharacter::Tick(float Dt)
{
	Super::Tick(Dt);
	auto Match = GetWorld()->GetGameState<ADepotMatch>();
	auto PC = Cast<APlayerController>(Controller);
	if(!Match || !Controller)
	{
		return;
	}
#if WITH_EDITOR
	static const bool bRangeTest = FParse::Param(FCommandLine::Get(), TEXT("RangeTest"));
	static const bool bDepotTest = FParse::Param(FCommandLine::Get(), TEXT("DepotTest"));
	static const bool bStudioTest = FParse::Param(FCommandLine::Get(), TEXT("StudioTest"));
	static const bool bRuntimeTest = FParse::Param(FCommandLine::Get(), TEXT("RuntimeTest"));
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
	if(PC && FParse::Param(FCommandLine::Get(), TEXT("KitTest")))
	{
		TickKitTest(*this, *PC);
	}
	if(PC && bRuntimeTest)
	{
		TickRuntimeTest(*this, *PC);
	}
#endif
	if(!Loadout)
	{
		return;
	}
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
		bSprintRequested = false;
		bSprinting = false;
		Wait = FMath::Max(0.f, Wait - Dt);
		return;
	}
	Shield -= Dt;
	WeaponComp->Clock.Advance(Dt);
	Hurt -= Dt;
	HitMarker.Remaining = FMath::Max(0.f, HitMarker.Remaining - Dt);
	Frag -= Dt;
	SlideLock -= Dt;
	AdvanceSwitch(Dt);
	AdvanceReload(Dt);
	if(Ammo == 0 && Reserve > 0 && WeaponComp->Clock.IsReady() &&
	   (IsPlayerControlled() ? SwitchPhase == EDepotSwitchPhase::None && ReloadPhase == EDepotReloadPhase::None && Slide <= 0 : Reload <= 0))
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
	if(SlideLock > 0 || !Move->IsMovingOnGround() || GetVelocity().Size2D() < 430 ||
	   (SwitchPhase == EDepotSwitchPhase::None && ReloadPhase != EDepotReloadPhase::None))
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
	const bool bHolsterKey = PC->IsInputKeyDown(EKeys::X);
	const bool bHolsterPressed = bHolsterKey && !bLastHolster;
	bLastHolster = bHolsterKey;
	if(bHolsterPressed && IsPlayerControlled() && !bHolstered && SwitchPhase == EDepotSwitchPhase::None && HasWeapon())
	{
		bReloadQueued = false;
		bReloadUsesEvents = false;
		bCancelUsesEvents = false;
		Aim = false;
		AimTime = 0;
		bHoldingBreath = false;
		ReloadPhase = EDepotReloadPhase::None;
		Reload = 0;
		ReloadCancelRemaining = 0;
		ClearSprintShot();
		SwitchTargetSlot = INDEX_NONE;
		SwitchTargetId.Reset();
		AimMotion = {};
		SwitchPhase = EDepotSwitchPhase::Holster;
		SwitchRemaining = FMath::Max(.02f, Loadout ? Loadout->HolsterSeconds : .18f);
	}
	const FVector2D Look = InputAxis2D(*PC, TEXT("IA_Look"));
	const FVector2D MoveAxis = InputAxis2D(*PC, TEXT("IA_Move"));
	const bool bFire = IsInputDown(*PC, TEXT("IA_Fire")) && !bHolstered;
	const bool bAimKey = IsInputDown(*PC, TEXT("IA_Aim"));
	const bool bSprintKey = IsInputDown(*PC, TEXT("IA_Sprint"));
	const bool bCrouchSlideKey = IsInputDown(*PC, TEXT("IA_CrouchSlide"));
	const bool bJumpKey = IsInputDown(*PC, TEXT("IA_Jump"));
	const bool bReloadKey = IsInputDown(*PC, TEXT("IA_Reload"));
	const bool bFirePressed = bFire && !bLastFire;
	const bool bSprintPressed = bSprintKey && !bLastSprint;
	const bool bCrouchPressed = bCrouchSlideKey && !bLastCrouchSlide;
	const bool bJumpPressed = bJumpKey && !bLastJump;
	const bool bReloadPressed = bReloadKey && !bLastReload;
	bLastFire = bFire;
	bLastSprint = bSprintKey;
	bLastCrouchSlide = bCrouchSlideKey;
	bLastJump = bJumpKey;
	bLastReload = bReloadKey;
	if(bFirePressed && SwitchPhase == EDepotSwitchPhase::None && ReloadPhase == EDepotReloadPhase::Stage1 && Ammo > 0)
	{
		if(MotionView && WeaponComp->Stats.IsWood())
		{
			WoodFrame = FMath::Max(WoodFrame, bReloadStartedEmpty ? 388.f : 291.f);
			WoodSection = 0;
			bSprintShotPending = true;
		}
		else
		{
			ReloadPhase = EDepotReloadPhase::CancelRecover;
			Reload = 0;
			bReloadUsesEvents = false;
			bCancelUsesEvents = !MotionView && CancelClipHasEvents();
			ReloadCancelRemaining = Loadout && Loadout->CancelClip ?
				FMath::Max(.02f, Loadout->CancelClip->GetPlayLength()) : DepotReloadCancelSeconds;
			if(WeaponComp->Stats.IsSingleFire())
			{
				bSprintShotPending = true;
			}
		}
	}
	if(bFirePressed && bSprinting && ReloadPhase == EDepotReloadPhase::None && SwitchPhase == EDepotSwitchPhase::None &&
	   WeaponComp->Stats.RunToFireDelay > 0.f && SprintToFire <= 0.f)
	{
		SprintToFire = WeaponComp->Stats.RunToFireDelay;
		if(WeaponComp->Stats.IsSingleFire())
		{
			bSprintShotPending = true;
		}
	}
	if(SprintToFire > 0.f)
	{
		SprintToFire = FMath::Max(0.f, SprintToFire - Dt);
	}
	UpdateSpread(Dt);
	Aim = bAimKey && HasWeapon() && !bHolstered && ReloadPhase == EDepotReloadPhase::None && SwitchPhase == EDepotSwitchPhase::None;
	bHoldingBreath = bSprintKey && Aim && HasWeapon() && !bBreathExhausted && Breath > 0;
	UpdateBreath(Dt);
	const bool Scoped = Aim && WeaponComp->Stats.IsScoped();
	if(Scoped)
	{
		const float ZoomAxis = InputAxis1D(*PC, TEXT("IA_ScopeZoom"));
		const bool bZoomKey = FMath::Abs(ZoomAxis) > .5f;
		const int Steps = !bLastScopeZoom && bZoomKey ? (ZoomAxis > 0.f ? 1 : -1) : 0;
		bLastScopeZoom = bZoomKey;
		ScopePower = WeaponComp->Stats.HasFixedScope() ? 8 : FMath::Clamp(ScopePower + Steps, 3, 7);
	}
	else
	{
		bLastScopeZoom = false;
	}
	float Sens = Scoped ? .16f / ScopePower : Aim ? .105f : .16f;

	// Keep the sprint request through reload and temporary firing restrictions.
	const bool bGround = Move->IsMovingOnGround();
	const double ForwardSpeed = FVector::DotProduct(GetVelocity(), GetActorForwardVector());
	if(Aim || MoveAxis.Y <= 0.0 || bCrouchSlideKey || bIsCrouched || Slide > 0.f)
	{
		bSprintRequested = false;
	}
	else if(bSprintPressed)
	{
		bSprintRequested = !bSprintRequested;
	}
	else if(bGround && ForwardSpeed <= 0.0)
	{
		bSprintRequested = false;
	}

	bSprinting = bSprintRequested && bGround && ForwardSpeed > 0.0 && !bFire && SprintToFire <= 0.f && !bSprintShotPending;
	const float DefaultSpeed = GetClass()->GetDefaultObject<ADepotCharacter>()->GetCharacterMovement()->MaxWalkSpeed;
	const float WalkSpeed = HasWeapon() ? WeaponComp->Stats.Speed : DefaultSpeed;
	Move->MaxWalkSpeed = bSprinting ? SprintSpeed : Aim ? (HasWeapon() ? WeaponComp->Stats.AimSpeed : WalkSpeed) : WalkSpeed;

	// A tap starts the timed slide. Holding the input also keeps the player crouched after it ends.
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
	if(bReloadQueued && Slide <= 0 && SwitchPhase == EDepotSwitchPhase::None)
	{
		bReloadQueued = false;
		ReloadWeapon();
	}
	if(bReloadPressed && SwitchPhase == EDepotSwitchPhase::None)
	{
		ReloadWeapon();
	}
	AimTime = FMath::FInterpConstantTo(AimTime, Aim && ReloadPhase == EDepotReloadPhase::None && SwitchPhase == EDepotSwitchPhase::None ? 1.f : 0.f,
									   Dt, float(1. / FMath::Max(.001, WeaponComp->Stats.AdsTime)));
	Zoom = FMath::SmoothStep(0.f, 1.f, AimTime);
	CameraDrop = FMath::FInterpTo(CameraDrop, bIsCrouched ? 30.f : 0.f, Dt, 16);
	EyesComp->SetRelativeLocation({0, 0, 65. - CameraDrop});

	const bool bInteractKey = IsInputDown(*PC, TEXT("IA_Interact"));
	const bool bSelect1Key = IsInputDown(*PC, TEXT("IA_SelectWeapon1"));
	const bool bSelect2Key = IsInputDown(*PC, TEXT("IA_SelectWeapon2"));
	const bool bSelect3Key = IsInputDown(*PC, TEXT("IA_SelectWeapon3"));
	const bool bInteractPressed = bInteractKey && !bLastInteract;
	const bool bSelect1Pressed = bSelect1Key && !bLastSelect1;
	const bool bSelect2Pressed = bSelect2Key && !bLastSelect2;
	const bool bSelect3Pressed = bSelect3Key && !bLastSelect3;
	bLastInteract = bInteractKey;
	bLastSelect1 = bSelect1Key;
	bLastSelect2 = bSelect2Key;
	bLastSelect3 = bSelect3Key;
	if(auto Practice = GetWorld()->GetAuthGameMode<ADepotRange>())
	{
		Practice->HandleInput(*this, CrosshairTrace(*PC), bSelect1Pressed, bSelect2Pressed, bSelect3Pressed, bInteractPressed);
	}
	else
	{
		if(bSelect1Pressed)
		{
			BeginSwitch(0);
		}
		if(bSelect2Pressed)
		{
			BeginSwitch(1);
		}
	}

	UpdateSpreadPosture(Dt);
	const bool bFullyAimed = IsFullyAimed();
	const bool bSprintReady = SprintToFire <= 0.f;
	bool Trigger = HasWeapon() && !bHolstered && (WeaponComp->Stats.IsSingleFire() ? bFirePressed : bFire);
	if(bHolstered || !bSprintReady || ReloadPhase != EDepotReloadPhase::None || SwitchPhase != EDepotSwitchPhase::None)
	{
		Trigger = false;
	}
	else if(bSprintShotPending)
	{
		Trigger = true;
		bSprintShotPending = false;
	}
	const bool bAutomatic = Trigger && !WeaponComp->Stats.IsSingleFire() && Ammo > 0;
	// Advance to each due round separately when several shots fall inside the same frame.
	double TimeLeft = Dt;
	FVector2D ManualLook = Look * Sens;
	if (Trigger)
	{
		for (int32 I = 0; I < (WeaponComp->Stats.IsSingleFire() ? 1 : 4) && WeaponComp->Clock.IsReady() && Ammo > 0; ++I)
		{
			const double Overrun = bAutomatic && !bFirePressed ? FMath::Clamp(-WeaponComp->Clock.Left, 0., TimeLeft) : 0.;
			AdvancePlayerAim(TimeLeft - Overrun, ManualLook, bAutomatic);
			ManualLook = FVector2D::ZeroVector;
			TimeLeft = Overrun;
			const FHitResult Shot = PlayerShotTrace(bFullyAimed);
			if (!ResolveShot(Shot))
			{
				break;
			}
			if (!bFullyAimed)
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
	if (TimeLeft > 0. || !ManualLook.IsZero())
	{
		AdvancePlayerAim(TimeLeft, ManualLook, bAutomatic);
	}

	// Interaction and low ready follow the camera centre, independently of weapon sway.
	const FHitResult Sight = TraceSight(EyesComp->GetComponentLocation(), GetViewRotation().Vector(), DepotShotRange);
	UpdateLowReady(Sight, Dt);
}
