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
	MountRifle(WorldGunComp, GetMesh());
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

		MountRifle(FirstGunComp, ArmsComp);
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
	int32 Pose = Reload > 0 ? 3 : Speed < 30 ? 0 : Speed > 410 ? 2 : 1;
	if(Pose != LastPose)
	{
		LastPose = Pose;
		UAnimSequence* Clip[] = {Loadout->Idle, Loadout->Walk, Loadout->Run, Loadout->ReloadClip};
		if(Clip[Pose])
		{
			for(auto Body : {GetMesh(), ArmsComp.Get()})
			{
				if(!Body->GetSkeletalMeshAsset())
				{
					continue;
				}
				// Full-body locomotion swings the rifle outside the first-person camera.
				auto Selected = (Body == ArmsComp.Get() && Pose != 3) ? Loadout->Idle.Get() : Clip[Pose];
				if(!Selected)
				{
					continue;
				}
				if(Body == ArmsComp.Get())
				{
					const int32 ArmPose = Pose == 3 ? 3 : 0;
					if(ArmPose == LastArmPose)
					{
						continue;
					}
					LastArmPose = ArmPose;
				}
				Body->PlayAnimation(Selected, Pose != 3);
				Body->SetPlayRate(Pose == 3 ? Selected->GetPlayLength() / WeaponComp->Stats.ReloadTime : 1.f);
			}
		}
	}
	if(!IsPlayerControlled())
	{
		return;
	}
	AimTime = FMath::FInterpConstantTo(AimTime, Aim && Reload <= 0 ? 1.f : 0.f, Dt, float(1. / WeaponComp->Stats.AdsTime));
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
	float Punch = FMath::Max(0., WeaponComp->Clock.Left) / WeaponComp->Stats.Interval;
	float Swap = Reload > 0 ? FMath::Sin(PI * Reload / WeaponComp->Stats.ReloadTime) : 0;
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
