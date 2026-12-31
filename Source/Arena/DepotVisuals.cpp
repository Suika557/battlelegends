#include "DepotCharacter.h"
#include "DepotMotion.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

FVector FDepotMuzzle::LegacySocket(const USkeletalMeshComponent& GunComp, const FDepotStats& Stats)
{
	if(GunComp.GetSkeletalMeshAsset() && GunComp.DoesSocketExist(TEXT("Muzzle")))
	{
		return GunComp.GetSocketTransform(TEXT("Muzzle"), RTS_Component).GetLocation();
	}

	// The original kit uses +Y along the barrel and mounts its SKS barrel as a static mesh.
	constexpr double Standard = 50.65, ShortBarrel = 55., LongBarrel = 62., BoreHeight = 9.94;
	const bool bSKS = Stats.Marksman && !GunComp.GetSkeletalMeshAsset();
	const double Barrel = Stats.Parts.Contains(TEXT("Long")) ? LongBarrel : ShortBarrel;
	return FVector(0., bSKS ? Barrel : Standard, BoreHeight);
}

FVector FDepotMuzzle::World(const ADepotCharacter& Player)
{
	const bool bFirstPerson = Player.IsPlayerControlled();
	const auto* GunComp = bFirstPerson ? Player.FirstGunComp.Get() : Player.WorldGunComp.Get();
	if(!IsValid(GunComp))
	{
		return Player.GetPawnViewLocation();
	}

	FVector Point;
	if(bFirstPerson && Player.MotionView && Player.MotionView->MuzzleWorld(*GunComp, Point))
	{
		return Point;
	}

	for(const USceneComponent* ChildComp : GunComp->GetAttachChildren())
	{
		const bool bAdapter = ChildComp->ComponentHasTag(TEXT("DepotMuzzle"));
		if(!bAdapter && !ChildComp->ComponentHasTag(TEXT("Flash")))
		{
			continue;
		}

		const auto* PartComp = Cast<UStaticMeshComponent>(ChildComp);
		if(PartComp && PartComp->GetStaticMesh())
		{
			const FVector Max = PartComp->GetStaticMesh()->GetBoundingBox().Max;
			const FVector End = bAdapter ? FVector(Max.X, 0., 0.) : FVector(0., Max.Y, 0.);
			return PartComp->GetComponentTransform().TransformPosition(End);
		}
	}
	return GunComp->GetComponentTransform().TransformPosition(LegacySocket(*GunComp, Player.WeaponComp->Stats));
}

FVector ADepotCharacter::SightPoint() const
{
	return WeaponComp->Stats.IsScoped() ? FVector(0, 4, 20.8) : Loadout->SightCenter;
}

UStaticMeshComponent* ADepotCharacter::AddRiflePart(USkeletalMeshComponent* Gun, FName Key, FVector Offset, bool bLocal)
{
	const bool bAdapter = Key == TEXT("DepotMuzzle");
	UStaticMesh* Asset = nullptr;
	if(bAdapter)
	{
		const FString Path = FDepotMuzzle::ModelPath(WeaponComp->Stats);
		if(!Path.IsEmpty())
		{
			Asset = LoadObject<UStaticMesh>(nullptr, *Path);
		}
	}
	else if(Loadout->Arsenal)
	{
		Asset = Loadout->Arsenal->Parts.FindRef(Key);
	}

	if(!Asset)
	{
		return nullptr;
	}
	auto PartComp = NewObject<UStaticMeshComponent>(this);
	PartComp->ComponentTags.Add(TEXT("Kit"));
	PartComp->ComponentTags.Add(Key);
	PartComp->SetupAttachment(Gun);
	PartComp->SetRelativeLocation(Offset);
	if(bAdapter)
	{
		PartComp->SetRelativeRotation(FRotator(0., 90., 0.));
		PartComp->SetForceDisableNanite(true);
	}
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
		if(MotionView)
		{
			MotionView->Unmount(*this);
			MotionView.Reset();
		}
		auto Preview = MakeShared<FDepotMotion>();
		if(Preview->Mount(*this))
		{
			MotionView = Preview;
			return;
		}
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
	const FVector Mount = FDepotMuzzle::LegacySocket(*Gun, Stats);
	if(!AddRiflePart(Gun, TEXT("DepotMuzzle"), Mount, Local) && Parts.Contains(TEXT("Flash")))
	{
		AddRiflePart(Gun, TEXT("Flash"), Mount, Local);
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
		auto* OcularComp = AddRiflePart(Gun, TEXT("Ocular"), SightPoint(), Local);
		if(OcularComp && OcularFinish)
		{
			OcularComp->SetMaterial(0, OcularFinish);
		}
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
	if(Gun == FirstGunComp && MotionView)
	{
		MotionView->Unmount(*this);
		MotionView.Reset();
	}
	Gun->SetSkeletalMesh(nullptr);
	Gun->SetVisibility(false);
	if(Gun == FirstGunComp)
	{
		ScopeFrontComp.Reset();
	}
}

void ADepotCharacter::SetViewModelVisible(bool bVisible)
{
	if(ArmsComp)
	{
		ArmsComp->SetVisibility(bVisible, true);
	}
	if(FirstGunComp)
	{
		FirstGunComp->SetVisibility(bVisible, true);
	}
	if(WorldGunComp)
	{
		WorldGunComp->SetVisibility(bVisible, true);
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
	UAnimSequence* SwitchClip = nullptr;
	float PlayRate = 1.f;
	float StartPosition = 0.f;
	bool bLoop = true;
	int32 Pose = 0;
	if(bReloadPose)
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
			if(!Body->GetSkeletalMeshAsset() || (MotionView && Body == ArmsComp.Get()))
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
			if(StartPosition != 0.f)
			{
				Body->SetPosition(StartPosition, false);
			}
		}
	}
	if(!IsPlayerControlled())
	{
		return;
	}
	const bool Scoped = WeaponComp->Stats.IsScoped();
	// Apply magnification about the crosshair. The viewmodel compensates for
	// the FOV so the eyepiece diameter remains fixed while changing power.
	const float Focus = Zoom * (1 - LowReady);
	const float TargetFov = Scoped ? FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(47.f)) / ScopePower)) : 66.f;
	EyesComp->SetFieldOfView(FMath::Lerp(94.f, TargetFov, Scoped ? Focus : Zoom));
	if(ScopeFrontComp.IsValid())
	{
		ScopeFrontComp->SetVisibility(Focus < .91f && !bHolstered);
	}
	if(MotionView)
	{
		float Lower = 0.f;
		if(SwitchPhase != EDepotSwitchPhase::None)
		{
			const bool bLowering = SwitchPhase == EDepotSwitchPhase::Holster;
			const float Duration = bLowering ? Loadout->HolsterSeconds : Loadout->EquipSeconds;
			const float Alpha = FMath::SmoothStep(0.f, FMath::Max(.02f, Duration), SwitchRemaining);
			Lower = bLowering ? 1.f - Alpha : Alpha;
		}
		const double Scale = WeaponComp->Stats.HasOptic() ? AimTuning.FrameScale * .01 : 1.;
		MotionView->Update(*this, Dt, Lower, AimMotion.SightRotation(Scale));
		return;
	}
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
	const FQuat Drop = FRotator(-Loadout->ViewDropDegrees * LowReady, 0, 0).Quaternion();
	const FQuat Rotation = Drop * Tilt.Quaternion() * FRotator(0, -90, 0).Quaternion();
	SightPose = FTransform(Rotation, Drop.RotateVector(Window) - Rotation.RotateVector(SightPoint()));
	FQuat Sway = FQuat::Identity;
	if (HasWeapon() && !bHolstered)
	{
		const bool bRedDot = WeaponComp->Stats.HasOptic() && !Scoped;
		Sway = AimMotion.SightRotation(bRedDot ? AimTuning.FrameScale * .01 : 1.);
		SightPose = FTransform(Sway * SightPose.GetRotation(), Sway.RotateVector(SightPose.GetTranslation()));
	}

	// A reload must follow the hands freely rather than stabilizing the sight.
	FVector Offset = FMath::Lerp(Loadout->HipOffset, Loadout->AimOffset, Zoom);
	Offset += FVector(-Punch * 3 + Swap * 12, -Swap * 21 + Bob * sin(Stride), Bob * cos(Stride * 2) - Sprint * 3);
	ReloadPose = FTransform(Drop * FRotator(Punch * 2, -90 + Zoom * 2, Bob * sin(Stride) * 2 + Sprint * 3).Quaternion(), Drop.RotateVector(Offset));
	if (!Loadout->OpenSight && !bReloadPose)
	{
		ReloadPose = FTransform(Sway * ReloadPose.GetRotation(), Sway.RotateVector(ReloadPose.GetTranslation()));
	}
	ReloadBlend = FMath::Clamp(Swap * 4.f, 0.f, 1.f);
	AlignViewModel();
}

void ADepotCharacter::AlignViewModel()
{
	if(MotionView || !Loadout || !IsPlayerControlled() || !ArmsComp->GetSkeletalMeshAsset())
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
	if(SwitchPhase == EDepotSwitchPhase::Holster || SwitchPhase == EDepotSwitchPhase::Equip)
	{
		const bool bHolsterPhase = SwitchPhase == EDepotSwitchPhase::Holster;
		const float SwitchSeconds = FMath::Max(.02f, bHolsterPhase ? Loadout->HolsterSeconds : Loadout->EquipSeconds);
		const float Alpha = FMath::Clamp(1.f - SwitchRemaining / SwitchSeconds, 0.f, 1.f);
		const float Smooth = Alpha * Alpha * (3.f - 2.f * Alpha);
		const float Drop = bHolsterPhase ? Smooth : 1.f - Smooth;
		Pose.AddToTranslation(FVector(0.f, 0.f, -45.f * Drop));
	}
	ArmsComp->SetRelativeTransform(Pose);
}
