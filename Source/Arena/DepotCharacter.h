#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Engine/DataAsset.h"
#include "DepotWeapon.h"
#include "DepotCharacter.generated.h"

class APlayerController;
class UAnimSequence;
class UCameraComponent;
class UInputAction;
class UInputComponent;
class UInputMappingContext;
class UMaterialInterface;
class UProceduralMeshComponent;
class USkeletalMesh;
class USkeletalMeshComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EDepotReloadPhase : uint8
{
	None,
	Stage1,
	Stage2,
	Stage3,
	CancelRecover
};

UENUM(BlueprintType)
enum class EDepotSwitchPhase : uint8
{
	None,
	Holster,
	Equip
};

UENUM(BlueprintType)
enum class EDepotHitZone : uint8
{
	Head,
	Chest,
	Abdomen,
	Limb
};

struct FDepotHitMarker
{
	static constexpr float Duration = .15f;
	float Remaining = 0.f;
	bool bHeadshot = false;
	bool bKill = false;
};

// Shared art library. Mesh pivots are in the hand socket's rifle space (+Y forward).
UCLASS(BlueprintType)
class UDepotArsenal : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") TObjectPtr<USkeletalMesh> Original;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") TObjectPtr<USkeletalMesh> WithoutStock;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") TMap<FName, TObjectPtr<UStaticMesh>> Parts;
};

UCLASS(BlueprintType)
class UDepotLoadout : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") TObjectPtr<USkeletalMesh> FirstPerson;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") TObjectPtr<USkeletalMesh> BlueBody;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") TObjectPtr<USkeletalMesh> RedBody;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") TObjectPtr<USkeletalMesh> Rifle;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") TObjectPtr<UMaterialInterface> RifleFinish;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") TObjectPtr<UDepotArsenal> Arsenal;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") FName Grip = "HandGrip_R";
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") FName HideBone = "neck_01";
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") FTransform GripOffset = FTransform(FRotator(-5, -6, 0));
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") FVector HipOffset = { 1, -4, -166 };
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") FVector AimOffset = { 1, -13, -162 };
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sight") FRotator SupportAdjustment = { 0, -7, 9 };
	// Position of the window in rifle space (+Y bore) and in camera space (+X forward).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sight") bool OpenSight = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sight") FVector SightCenter = { 0, 6, 20.8 };
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sight") FVector HipWindow = { 32, 9.6, .9 };
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sight") FRotator HipAngles = { -1, -6, -3 };
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sight", meta = (ClampMin = 12)) float SightDistance = 20.f;
	// Distances are measured along the unmodified centre of the camera view, in cm.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Low Ready", meta = (ClampMin = 1)) float LowerStart = 105.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Low Ready", meta = (ClampMin = 0)) float LowerFull = 52.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Low Ready", meta = (ClampMin = 0.02)) float LowerSeconds = .15f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Low Ready", meta = (ClampMin = 0.02)) float RaiseSeconds = .18f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Low Ready", meta = (ClampMin = 0, ClampMax = 75)) float ViewDropDegrees = 20.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Low Ready", meta = (ClampMin = 0, ClampMax = 90)) float BodyDropDegrees = 70.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation") TObjectPtr<UAnimSequence> Idle;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation") TObjectPtr<UAnimSequence> Walk;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation") TObjectPtr<UAnimSequence> Run;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation") TObjectPtr<UAnimSequence> ReloadClip;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation") TObjectPtr<UAnimSequence> CancelClip;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation") TObjectPtr<UAnimSequence> HolsterClip;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation") TObjectPtr<UAnimSequence> EquipClip;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation", meta = (ClampMin = 0.02)) float HolsterSeconds = .18f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation", meta = (ClampMin = 0.02)) float EquipSeconds = .32f;
};

UCLASS(BlueprintType)
class UDepotLoadoutCatalog : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model") TMap<FName, TObjectPtr<UDepotLoadout>> Loadouts;
};

UCLASS()
class ADepotCharacter : public ACharacter
{
	GENERATED_BODY()
public:
	ADepotCharacter(const FObjectInitializer& ObjectInitializer);
	virtual void Tick(float Dt) override;
	virtual FRotator GetViewRotation() const override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	void Deploy(const FTransform& Spawn);
	FVector ChestPoint() const;
	void FireAI(FVector Start, FVector Direction);
	void ConfigureWeapon();
	void Fall();
	void Visuals(float Dt);
	void InputFrame(float Dt);
	virtual void Landed(const FHitResult& Hit) override;
	void EquipRifle(UDepotLoadout* NewGun);
	bool BeginSwitch(int32 TargetSlot);
	void SupplyReserve();
	bool ReloadWeapon();
	void HandleReloadNotify(USkeletalMeshComponent* MeshComp, FName Event);
	bool IsSwitching() const
	{
		return SwitchPhase != EDepotSwitchPhase::None;
	}
	bool IsHolstered() const
	{
		return bHolstered;
	}
	int32 Team() const;
	FVector SightPoint() const;
	bool HasWeapon() const
	{
		return !WeaponComp->Stats.Id.IsEmpty();
	}
	EDepotHitZone HitZoneAt(const FVector& Point) const;
	float BreathSwayScale() const;
	float GetHipSpreadRadians() const;
	FQuat GetSightRotation() const
	{
		return AimMotion.SightRotation();
	}
	float BreathAlpha() const
	{
		return Breath / DepotBreathMax;
	}
	float SightBlend() const
	{
		return Zoom * (1 - LowReady);
	}

public:
	UPROPERTY(VisibleAnywhere, Category = "Depot") TObjectPtr<UDepotWeapon> WeaponComp;
	// Capsule-height bands are a placeholder until bone-based limb classification exists.
	UPROPERTY(EditDefaultsOnly, Category = "Depot", meta = (ClampMin = 1, ClampMax = 50)) float HeadZone = 29;
	UPROPERTY(EditDefaultsOnly, Category = "Depot", meta = (ClampMin = 0, ClampMax = 80)) float ChestZone = 30;
	UPROPERTY(EditDefaultsOnly, Category = "Depot", meta = (ClampMin = 0, ClampMax = 80)) float AbdomenZone = 30;
	// Retained for serialized loadouts. Studio now supplies player sway.
	UPROPERTY(EditDefaultsOnly, Category = "Depot", meta = (ClampMin = 0)) float BreathSwayDegrees = .55f;
	UPROPERTY(EditDefaultsOnly, Category = "Depot", meta = (ClampMin = 0)) float BreathSwayRate = 1.4f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Depot") TObjectPtr<UDepotLoadout> Loadout;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputMappingContext> InputContext;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Depot") TObjectPtr<UCameraComponent> EyesComp;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Depot") TObjectPtr<USkeletalMeshComponent> ArmsComp;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Depot") TObjectPtr<USkeletalMeshComponent> FirstGunComp;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Depot") TObjectPtr<USkeletalMeshComponent> WorldGunComp;
	UPROPERTY(EditDefaultsOnly, Category = "Movement", meta = (ClampMin = 100)) float SprintSpeed = 650;
	UPROPERTY(EditDefaultsOnly, Category = "Movement", meta = (ClampMin = 0.1)) float SlideDuration = .58f;
	UPROPERTY(EditDefaultsOnly, Category = "Movement", meta = (ClampMin = 100)) float SlideSpeed = 850;
	UPROPERTY(EditDefaultsOnly, Category = "Movement", meta = (ClampMin = 1)) float SprintAcceleration = 360.f;
	UPROPERTY(EditDefaultsOnly, Category = "Movement", meta = (ClampMin = 1)) float SlideEntrySpeed = 508.f;
	UPROPERTY(EditDefaultsOnly, Category = "Movement", meta = (ClampMin = 1)) float SlideLandingSpeed = 229.f;
	UPROPERTY(EditDefaultsOnly, Category = "Movement", meta = (ClampMin = 1)) float SlideLandingFallSpeed = 360.f;
	UPROPERTY(EditDefaultsOnly, Category = "Movement", meta = (ClampMin = 0)) float SlideExitSpeed = 325.f;
	UPROPERTY(EditDefaultsOnly, Category = "Movement", meta = (ClampMin = 0)) float SlideRecovery = .45f;
	UPROPERTY(EditDefaultsOnly, Category = "Movement", meta = (ClampMin = 0, ClampMax = 1)) float SlideJumpFraction = .18f;
	UPROPERTY(BlueprintReadOnly, Category = "Depot") int32 MaxHealth = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Depot") int32 HP = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Depot") int32 Ammo = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Depot") int32 Reserve = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Depot") float Reload = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Depot") EDepotReloadPhase ReloadPhase = EDepotReloadPhase::None;
	UPROPERTY(BlueprintReadOnly, Category = "Depot") EDepotSwitchPhase SwitchPhase = EDepotSwitchPhase::None;
	UPROPERTY(BlueprintReadOnly, Category = "Depot") float Slide = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Depot") bool Aim = false;
	UPROPERTY(BlueprintReadOnly, Category = "Depot") float LowReady = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Depot") float Breath = 100;
	UPROPERTY(BlueprintReadOnly, Category = "Depot") bool bBreathExhausted = false;
	UPROPERTY(BlueprintReadOnly, Category = "Depot") bool bHoldingBreath = false;
#if WITH_EDITOR
	FHitResult LastPlayerShot;
	FVector LastAimPoint = FVector::ZeroVector;
#endif
	int32 ScopePower = 3;
	TSharedPtr<class FDepotMotion> MotionView;
	FDepotHitMarker HitMarker;
	float Wait = 0, Shield = 0, Hurt = 0, Frag = 0;
	float SprintToFire = 0, HipSpread = 0;

private:
	friend class FDepotMotion;
	struct FDepotSightHousing;
	FHitResult TraceSight(FVector Start, FVector Direction, float Range) const;
	FHitResult CrosshairTrace(APlayerController& PC) const;
	void UpdateLowReady(const FHitResult& Sight, float Dt);
	bool ResolveShot(const FHitResult& H);
	bool IsFullyAimed() const;
	float BreathDisorderWeight() const;
	FHitResult PlayerShotTrace(bool bFullyAimed);
	void AdvancePlayerAim(double Dt, FVector2D Look, bool bFiring);
	float SpreadPostureMultiplier() const;
	void UpdateSpreadPosture(float Dt);
	void UpdateSpread(float Dt);
	void ResetSpread();
	void ClearSprintShot();
	void SetupMeshes();
	void MountRifle(USkeletalMeshComponent* Gun, USkeletalMeshComponent* Body);
	UStaticMeshComponent* AddRiflePart(USkeletalMeshComponent* Gun, FName Key, FVector Offset, bool bLocal);
	void MountSight(USkeletalMeshComponent* Gun);
	void CreateSightSection(UProceduralMeshComponent* SightComp, int32 Index, const FDepotSightHousing& Housing, FLinearColor Tint,
							UMaterialInterface* Base);
	void AlignViewModel();
	void SetViewModelVisible(bool bVisible);
	const UInputAction* FindInputAction(const TCHAR* Name) const;
	bool IsInputDown(APlayerController& PC, const TCHAR* Name) const;
	FVector2D InputAxis2D(APlayerController& PC, const TCHAR* Name) const;
	float InputAxis1D(APlayerController& PC, const TCHAR* Name) const;
	void RespawnFromTimer();
	void UpdateMovement(float Dt, const FVector2D& Axis, bool bSprintPressed, bool bCrouchHeld, bool bCrouchPressed, bool bJumpPressed, bool bFire);
	void StartSlide();
	bool TrySlideJump();
	void ResumeWalking();
#if WITH_EDITOR
	friend struct FDepotSlideTest;
	void TickSlideTest(APlayerController& PC, float Dt);
#endif
	void ApplyWeaponDefinition();
	void SaveCurrentWeaponState();
	void RestoreCurrentWeaponState();
	void InitializeWeaponState();
	void AdvanceSwitch(float Dt);
	void AdvanceReload(float Dt);
	void AdvanceWoodReload(float Dt);
	void StartReload(EDepotReloadPhase FromPhase, bool bStartedEmpty);
	void UpdateBreath(float Dt);
	void ExhaustBreath();
	bool ReloadClipHasEvents() const;
	bool CancelClipHasEvents() const;
	void CompleteMagOut();
	void CompleteMagIn();
	void FinishReload();
	void FinishReloadCancel();
	void DismountRifle(USkeletalMeshComponent* Gun);

private:
	static constexpr float DepotReloadMagOutFraction = .35f;
	static constexpr float DepotReloadMagInFraction = .75f;
	static constexpr float DepotEmptyReloadTailScale = 1.5f;
	static constexpr float DepotReloadCancelSeconds = .18f;
	static constexpr float DepotBreathMax = 100.f;
	static constexpr float DepotBreathRecovery = 10.f;
	static constexpr float DepotBreathRecoveryDelay = 2.f;
	static constexpr float DepotBreathDisorderSeconds = DepotBreathRecoveryDelay * 2.f;
	static constexpr float DepotBreathFadeSeconds = 1.f;
	static constexpr float DepotBreathFullSeconds = DepotBreathRecoveryDelay + DepotBreathMax / DepotBreathRecovery;
	static constexpr double DepotPitchLimit = 85.;
	static constexpr float DepotShotRange = 9000.f;
	enum class ESpreadPosture : uint8
	{
		None,
		Standing,
		Moving,
		CrouchStill,
		CrouchMoving,
		Air,
		Slide
	};
	struct FSpreadTransition
	{
		static constexpr float MovingSpeed = 30.f;
		static constexpr float CrouchIn = .20f, CrouchOut = .15f;
		static constexpr float MoveIn = .12f, MoveOut = .20f;
		static constexpr float AirIn = .08f, AirOut = .25f;
		static constexpr float SlideIn = .10f, SlideOut = .20f;
		ESpreadPosture Posture = ESpreadPosture::None;
		float Start = 1.f, Target = 1.f;
		float Elapsed = 0.f, Duration = 0.f;
	};
	float WoodFrame = 0.f;
	int32 WoodSection = 0;
	struct FDepotWeaponState
	{
		double BoltReadyAt = 0.;
		int32 Ammo = 0;
		int32 Reserve = 0;
		int32 UnloadedAmmo = 0;
		EDepotReloadPhase Phase = EDepotReloadPhase::None;
		bool bReloadStartedEmpty = false;
	};
	FTimerHandle RespawnTimer;
	int32 UnloadedAmmo = 0;
	UPROPERTY() TObjectPtr<UMaterialInterface> OcularFinish;
	float Zoom = 0, Stride = 0, SlideLock = 0, CameraDrop = 0;
	float SlideStartSpeed = 0.f;
	float LandingSlideSpeed = 0.f;
	bool bSlideJumpRequested = false;
#if WITH_EDITOR
	TSharedPtr<struct FDepotSlideTest> SlideTest;
#endif
	int32 LastPose = -1, LastArmPose = -1;
	TWeakObjectPtr<UStaticMeshComponent> ScopeFrontComp;
	FTransform SightPose = FTransform::Identity;
	FTransform ReloadPose = FTransform::Identity;
	float AimTime = 0, ReloadBlend = 0;
	float HipSpreadDelay = 0;
	FSpreadTransition SpreadTransition;
	float BreathExhaustedElapsed = 0;
	FDepotAimTuning AimTuning;
	FDepotAimMotion AimMotion;
	float SwitchRemaining = 0, ReloadCancelRemaining = 0;
	int32 SwitchTargetSlot = INDEX_NONE;
	FString SwitchTargetId;
	TMap<FString, FDepotWeaponState> InactiveWeapons;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> FallbackEquipClip;
	FDelegateHandle ArmsBoneTransformHandle;
	bool bSprintRequested = false;
	bool bSprinting = false;
	bool bHolstered = false;
	bool bSprintShotPending = false;
	bool bReloadQueued = false;
	bool bReloadStartedEmpty = false;
	bool bReloadUsesEvents = false;
	bool bCancelUsesEvents = false;
	bool bLastFire = false;
	bool bLastSprint = false;
	bool bLastCrouchSlide = false;
	bool bLastJump = false;
	bool bLastReload = false;
	bool bLastRestart = false;
	bool bLastHolster = false;
	bool bLastInteract = false;
	bool bLastSelect1 = false;
	bool bLastSelect2 = false;
	bool bLastSelect3 = false;
	bool bLastScopeZoom = false;
};
