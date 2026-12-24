#include "DepotCharacter.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

FVector ADepotCharacter::SightPoint() const
{
	return WeaponComp->Stats.IsScoped() ? FVector(0, 4, 20.8) : Loadout->SightCenter;
}

UStaticMeshComponent* ADepotCharacter::AddRiflePart(USkeletalMeshComponent* Gun, FName Key, FVector Offset, bool bLocal)
{
	auto Asset = Loadout->Arsenal ? Loadout->Arsenal->Parts.FindRef(Key) : nullptr;
	if(!Asset)
	{
		return nullptr;
	}
	auto PartComp = NewObject<UStaticMeshComponent>(this);
	PartComp->ComponentTags.Add(TEXT("Kit"));
	PartComp->ComponentTags.Add(Key);
	PartComp->SetupAttachment(Gun);
	PartComp->SetRelativeLocation(Offset);
	PartComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PartComp->SetCanEverAffectNavigation(false);
	PartComp->SetStaticMesh(Asset);
	PartComp->SetOnlyOwnerSee(bLocal);
	PartComp->SetOwnerNoSee(!bLocal);
	PartComp->SetCastShadow(!bLocal);
	PartComp->RegisterComponent();
	return PartComp;
}

void ADepotCharacter::MountRifle(USkeletalMeshComponent* Gun, USkeletalMeshComponent* Body)
{
	TArray<USceneComponent*> Previous;
	Gun->GetChildrenComponents(false, Previous);
	for(auto Part : Previous)
	{
		if(Part->ComponentHasTag(TEXT("DepotOptic")) || Part->ComponentHasTag(TEXT("Kit")))
		{
			Part->DestroyComponent();
		}
	}
	Gun->SetVisibility(true);
	const auto& Stats = WeaponComp->Stats;
	const bool SKS = Stats.Marksman && Loadout->Arsenal;
	const bool Local = Gun == FirstGunComp;
	if(Local)
	{
		ScopeFrontComp.Reset();
	}
	// The hand socket remains the transform root for both families.
	const bool Tactical = Stats.Parts.Contains(TEXT("Tactical"));
	USkeletalMesh* Rifle = Loadout->Rifle;
	if(!SKS && Tactical && Loadout->Arsenal && Loadout->Arsenal->Original == Rifle && Loadout->Arsenal->WithoutStock)
	{
		Rifle = Loadout->Arsenal->WithoutStock;
	}
	Gun->SetSkeletalMesh(SKS ? nullptr : Rifle);
	Gun->SetMaterial(0, Loadout->RifleFinish);
	Gun->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Loadout->Grip);
	Gun->SetRelativeTransform(Loadout->GripOffset);
	if(Loadout->OpenSight)
	{
		Gun->SetRelativeRotation(Loadout->GripOffset.GetRotation() * Loadout->SupportAdjustment.Quaternion());
	}
	const auto& Parts = Stats.Parts;
	const bool Long = Parts.Contains(TEXT("Long"));
	if(SKS)
	{
		AddRiflePart(Gun, TEXT("Action"), FVector::ZeroVector, Local);
		AddRiflePart(Gun, Parts.Contains(TEXT("Advanced")) ? TEXT("Advanced") : TEXT("Basic"), FVector::ZeroVector, Local);
		AddRiflePart(Gun, Long ? TEXT("Long") : TEXT("Barrel"), FVector::ZeroVector, Local);
		if(!Tactical)
		{
			AddRiflePart(Gun, TEXT("Butt"), FVector::ZeroVector, Local);
		}
	}
	if(Tactical)
	{
		AddRiflePart(Gun, TEXT("Tactical"), FVector::ZeroVector, Local);
	}
	if(Parts.Contains(TEXT("Flash")))
	{
		AddRiflePart(Gun, TEXT("Flash"), {0, SKS ? (Long ? 62. : 55.) : 50.65, 9.94}, Local);
	}
	if(Parts.Contains(TEXT("Vertical")))
	{
		AddRiflePart(Gun, TEXT("Vertical"), {0, 30, SKS ? 4.81 : 3.02}, Local);
	}
	if(Stats.IsScoped())
	{
		auto HousingComp = AddRiflePart(Gun, TEXT("Zoom37"), SightPoint(), Local);
		if(Local)
		{
			ScopeFrontComp = HousingComp;
		}
		AddRiflePart(Gun, TEXT("Ocular"), SightPoint(), Local);
	}
	else if(Stats.HasOptic())
	{
		MountSight(Gun);
	}
}

void ADepotCharacter::DismountRifle(USkeletalMeshComponent* Gun)
{
	if(!Gun)
	{
		return;
	}
	TArray<USceneComponent*> Previous;
	Gun->GetChildrenComponents(false, Previous);
	for(auto Part : Previous)
	{
		if(Part->ComponentHasTag(TEXT("DepotOptic")) || Part->ComponentHasTag(TEXT("Kit")))
		{
			Part->DestroyComponent();
		}
	}
	Gun->SetSkeletalMesh(nullptr);
	Gun->SetVisibility(false);
	if(Gun == FirstGunComp)
	{
		ScopeFrontComp.Reset();
	}
}

// Training loadouts share the player's arm skeleton. Keep the same pawn and health.
void ADepotCharacter::EquipRifle(UDepotLoadout* NewGun)
{
	if(!NewGun || !NewGun->Rifle || !IsPlayerControlled())
	{
		return;
	}
	Loadout = NewGun;
	ConfigureWeapon();
}

void ADepotCharacter::SetupMeshes()
{
	if(GetMesh()->GetSkeletalMeshAsset())
	{
		return;
	}
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	GetMesh()->SetSkeletalMesh(Team() ? Loadout->RedBody : Loadout->BlueBody);
	if(HasWeapon())
	{
		MountRifle(WorldGunComp, GetMesh());
	}
	else
	{
		DismountRifle(WorldGunComp);
	}
	if(IsPlayerControlled())
	{
		ArmsComp->SetSkeletalMesh(Loadout->FirstPerson);
		ArmsComp->SetForcedLOD(1);
		if(!Loadout->HideBone.IsNone())
		{
			ArmsComp->HideBoneByName(Loadout->HideBone, PBO_None);
		}
		for(int32 I = 0; I < ArmsComp->GetNumMaterials(); ++I)
		{
			if(auto Dye = ArmsComp->CreateDynamicMaterialInstance(I))
			{
				Dye->SetVectorParameterValue(TEXT("Paint Tint"), FLinearColor(.026f, .035f, .04f));
			}
		}

		if(HasWeapon())
		{
			MountRifle(FirstGunComp, ArmsComp);
		}
		else
		{
			DismountRifle(FirstGunComp);
		}
		ArmsComp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		ArmsBoneTransformHandle = ArmsComp->RegisterOnBoneTransformsFinalizedDelegate(
			FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &ADepotCharacter::AlignViewModel));
	}
	for(int32 I = 0; I < GetMesh()->GetNumMaterials(); I++)
	{
		if(auto Dye = GetMesh()->CreateDynamicMaterialInstance(I))
		{
			Dye->SetVectorParameterValue(TEXT("Paint Tint"), I % 2	  ? FLinearColor(.045f, .055f, .065f)
															 : Team() ? FLinearColor(.55f, .085f, .025f)
																	  : FLinearColor(.035f, .21f, .52f));
		}
	}
}

void ADepotCharacter::Visuals(float Dt)
{
	float Speed = GetVelocity().Size2D();
	const bool bReloadPose = IsPlayerControlled() ? ReloadPhase == EDepotReloadPhase::Stage1 || ReloadPhase == EDepotReloadPhase::Stage2 ||
														ReloadPhase == EDepotReloadPhase::Stage3
												  : Reload > 0;
	UAnimSequence* EquipClip = Loadout->EquipClip;
	if(!EquipClip)
	{
		if(!FallbackEquipClip)
		{
			FallbackEquipClip = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Rifle/MM_Rifle_Equip.MM_Rifle_Equip"));
		}
		EquipClip = FallbackEquipClip;
	}
	UAnimSequence* SwitchClip = nullptr;
	float PlayRate = 1.f;
	float StartPosition = 0.f;
	bool bLoop = true;
	bool bReverse = false;
	int32 Pose = 0;
	if(SwitchPhase == EDepotSwitchPhase::Holster)
	{
		Pose = 4;
		SwitchClip = Loadout->HolsterClip;
		if(SwitchClip)
		{
			bLoop = false;
			PlayRate = SwitchClip->GetPlayLength() / FMath::Max(.02f, Loadout->HolsterSeconds);
		}
		else
		{
			SwitchClip = EquipClip;
			bLoop = false;
			bReverse = true;
			StartPosition = SwitchClip ? SwitchClip->GetPlayLength() : 0.f;
			PlayRate = SwitchClip ? -SwitchClip->GetPlayLength() / FMath::Max(.02f, Loadout->HolsterSeconds) : 1.f;
		}
	}
	else if(SwitchPhase == EDepotSwitchPhase::Equip)
	{
		Pose = 5;
		SwitchClip = EquipClip;
		bLoop = false;
		PlayRate = SwitchClip ? SwitchClip->GetPlayLength() / FMath::Max(.02f, Loadout->EquipSeconds) : 1.f;
	}
	else if(bReloadPose)
	{
		Pose = 3;
		SwitchClip = Loadout->ReloadClip;
		bLoop = false;
		PlayRate = SwitchClip ? SwitchClip->GetPlayLength() / FMath::Max(.001f, WeaponComp->Stats.ReloadTime) : 1.f;
		if(IsPlayerControlled())
		{
			if(ReloadPhase == EDepotReloadPhase::Stage2)
			{
				StartPosition = SwitchClip ? SwitchClip->GetPlayLength() * DepotReloadMagOutFraction : 0.f;
			}
			else if(ReloadPhase == EDepotReloadPhase::Stage3)
			{
				StartPosition = SwitchClip ? SwitchClip->GetPlayLength() * DepotReloadMagInFraction : 0.f;
			}
		}
	}
	else if(ReloadPhase == EDepotReloadPhase::CancelRecover && Loadout->CancelClip)
	{
		Pose = 6;
		SwitchClip = Loadout->CancelClip;
		bLoop = false;
		PlayRate = 1.f;
	}
	else
	{
		Pose = Speed < 30 ? 0 : Speed > 410 ? 2 : 1;
	}
	if(Pose != LastPose)
	{
		LastPose = Pose;
		for(auto Body : {GetMesh(), ArmsComp.Get()})
		{
			if(!Body->GetSkeletalMeshAsset())
			{
				continue;
			}
			const int32 ArmPose = Pose < 3 ? 0 : Pose;
			if(Body == ArmsComp.Get())
			{
				if(ArmPose == LastArmPose)
				{
					continue;
				}
				LastArmPose = ArmPose;
			}
			// Full-body locomotion swings the rifle outside the first-person camera.
			UAnimSequence* Selected = nullptr;
			if(Pose >= 3)
			{
				Selected = SwitchClip;
			}
			else if(Body == ArmsComp.Get() || Speed < 30)
			{
				Selected = Loadout->Idle;
			}
			else
			{
				Selected = Speed > 410 ? Loadout->Run.Get() : Loadout->Walk.Get();
			}
			if(!Selected)
			{
				continue;
			}
			Body->PlayAnimation(Selected, bLoop);
			Body->SetPlayRate(PlayRate);
			if(StartPosition != 0.f || bReverse)
			{
				Body->SetPosition(StartPosition, false);
			}
		}
	}
	if(!IsPlayerControlled())
	{
		return;
	}
	AimTime = FMath::FInterpConstantTo(AimTime, Aim && ReloadPhase == EDepotReloadPhase::None && SwitchPhase == EDepotSwitchPhase::None ? 1.f : 0.f,
									   Dt, float(1. / FMath::Max(.001, WeaponComp->Stats.AdsTime)));
	Zoom = FMath::SmoothStep(0.f, 1.f, AimTime);
	const bool Scoped = WeaponComp->Stats.IsScoped();
	// Apply magnification about the crosshair. The viewmodel compensates for
	// the FOV so the eyepiece diameter remains fixed while changing power.
	const float Focus = Zoom * (1 - LowReady);
	const float TargetFov = Scoped ? FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(47.f)) / ScopePower)) : 66.f;
	EyesComp->SetFieldOfView(FMath::Lerp(94.f, TargetFov, Scoped ? Focus : Zoom));
	if(ScopeFrontComp.IsValid())
	{
		ScopeFrontComp->SetVisibility(Focus < .91f);
	}
	CameraDrop = FMath::FInterpTo(CameraDrop, bIsCrouched ? 30.f : 0.f, Dt, 16);
	EyesComp->SetRelativeLocation({0, 0, 65. - CameraDrop});
	Stride += Dt * Speed * .026f;
	float Bob = FMath::Min(Speed / 400.f, 1.f) * (1 - Zoom);
	float Punch = WeaponComp->Stats.Interval > 0 ? FMath::Max(0., WeaponComp->Clock.Left) / WeaponComp->Stats.Interval : 0.f;
	float Swap = bReloadPose && SwitchPhase == EDepotSwitchPhase::None ? FMath::Sin(PI * Reload / WeaponComp->Stats.ReloadTime) : 0;
	float Sprint = FMath::Clamp((Speed - 400.f) / 250.f, 0.f, 1.f) * (1 - Zoom);
	FVector Window = FMath::Lerp(Loadout->HipWindow, FVector(Loadout->SightDistance, 0, 0), Zoom);
	const float HalfTan = FMath::Tan(FMath::DegreesToRadians(EyesComp->FieldOfView * .5f));
	if(Scoped)
	{
		const float EyeDepth = FMath::Lerp(30.f, 5.6f, Focus) / HalfTan;
		Window = FVector(EyeDepth + 11.55, 12.8 * (1 - Zoom), -2.85 * (1 - Zoom));
	}
	else
	{
		Window.X /= HalfTan;
	}
	Window += FVector(-Punch * (Scoped ? .35 : 1.5), .55 * Bob * sin(Stride), .44 * Bob * cos(Stride * 2) - Sprint * 3);
	FRotator Tilt = Loadout->HipAngles * (1 - Zoom);
	Tilt.Roll += Bob * sin(Stride) * 1.25 + Sprint * 3;
	Tilt.Pitch += Punch * (1 - Zoom);
	const FQuat Drop = FRotator(-Loadout->ViewDropDegrees * LowReady, 0, 0).Quaternion();
	const FQuat Rotation = Drop * Tilt.Quaternion() * FRotator(0, -90, 0).Quaternion();
	SightPose = FTransform(Rotation, Drop.RotateVector(Window) - Rotation.RotateVector(SightPoint()));
	if(HasWeapon() && Zoom > 0)
	{
		BreathPhase += Dt * BreathSwayRate;
		const float Sway = BreathSwayScale() * Zoom;
		const FRotator SwayRot(FMath::Sin(BreathPhase) * BreathSwayDegrees * Sway,
							   FMath::Sin(BreathPhase * .63f + 1.3f) * BreathSwayDegrees * .75f * Sway,
							   FMath::Sin(BreathPhase * .47f + .6f) * BreathSwayDegrees * .5f * Sway);
		const FVector Pivot = SightPose.TransformPosition(SightPoint());
		SightPose = FTransform(SwayRot.Quaternion(), Pivot - SwayRot.RotateVector(Pivot)) * SightPose;
	}

	// A reload must follow the hands freely rather than stabilizing the sight.
	FVector Offset = FMath::Lerp(Loadout->HipOffset, Loadout->AimOffset, Zoom);
	Offset += FVector(-Punch * 3 + Swap * 12, -Swap * 21 + Bob * sin(Stride), Bob * cos(Stride * 2) - Sprint * 3);
	ReloadPose = FTransform(Drop * FRotator(Punch * 2, -90 + Zoom * 2, Bob * sin(Stride) * 2 + Sprint * 3).Quaternion(), Drop.RotateVector(Offset));
	ReloadBlend = FMath::Clamp(Swap * 4.f, 0.f, 1.f);
	AlignViewModel();
}

void ADepotCharacter::AlignViewModel()
{
	if(!Loadout || !IsPlayerControlled() || !ArmsComp->GetSkeletalMeshAsset())
	{
		return;
	}

	// Solve the camera-relative arm transform from the evaluated hand grip, keeping the
	// weapon attached throughout the transition. No change to the camera or shot ray.
	const FTransform Grip = FirstGunComp->GetRelativeTransform() * ArmsComp->GetSocketTransform(Loadout->Grip, RTS_Component);
	FTransform Target = SightPose;
	if(ReloadBlend > 0)
	{
		Target.Blend(SightPose, Grip * ReloadPose, ReloadBlend);
	}
	FTransform Pose = Loadout->OpenSight && ReloadBlend < 1.f ? Grip.Inverse() * Target : ReloadPose;
	// Scale the complete assembly around the camera so sleeves, rifle and sight share depth.
	constexpr double K = .24;
	Pose.SetTranslation(Pose.GetTranslation() * K);
	Pose.SetScale3D(FVector(K));
	ArmsComp->SetRelativeTransform(Pose);
}
