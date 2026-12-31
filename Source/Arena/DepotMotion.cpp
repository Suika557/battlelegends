#include "DepotMotion.h"
#include "DepotCharacter.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TwoBoneIK.h"

#include "DepotStandardMotion.inl"
#include "GameFramework/PlayerController.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"

// Hand keys and camera frames are authored together and distributed locally.
#if __has_include("DepotEyeTracks.inl") && __has_include("DepotContactTracks.inl")
#include "DepotEyeTracks.inl"
#include "DepotContactTracks.inl"
#else
static const TMap<FString, TConstArrayView<FRotator>> DepotEyeTracks;
static const TMap<FString, TConstArrayView<FDepotContact>> DepotContactTracks;
static const TMap<FString, TConstArrayView<float>> DepotHandFrames;
#endif

struct FDepotMount
{
	FString Stem;
	FVector Lens, Tip, Palm, Rail;
	double SightScale, TipScale, Iron, Depth;
	int32 Burst;
	float Spacing;
	FVector2D Tactical, Empty;
	double BodyRear;

	FString BareModel() const
	{
		return TEXT("/Game/MotionRange/ModuleArt/SK_Bare_") + Stem;
	}

	FString FactoryMuzzle() const
	{
		return TEXT("/Game/MotionRange/ModuleArt/SM_FactoryMuzzle_") + Stem;
	}

	float Release() const
	{
		return 1.f + Burst * Spacing;
	}
};

static const TMap<FString, FDepotMount> DepotMounts = {
	{TEXT("standard"), {TEXT("01_Standard"), {3.5,0,3.85}, {37.365,0,.16}, {14.35,0,-3.6}, {17.6,2.5,0},
		1,1,7.24,48,30,3,{15,57},{18,59},-22.4}},
	{TEXT("heavy"), {TEXT("02_Heavy"), {-8.8,0,5.26}, {39.285,0,1.2}, {13.6,0,-2.52}, {14.25,2.46,1.2},
		1,1,8.45,48,30,4,{17,64},{20,66},-49.8}},
	{TEXT("sks"), {TEXT("03_SKS_Walnut"), {13.8,0,2.62}, {49.52,0,.18}, {}, {},
		.74,.82,5.6,48,1,4,{0,0},{0,0},-50.4}},
	{TEXT("sksAdvanced"), {TEXT("04_SKS_Sand"), {13.1,0,5.26}, {49.55,0,1.3}, {12.7,0,-2.29}, {12.7,2.19,.8},
		.93,.96,7.55,48,20,3,{16,60},{19,61},-51.}},
	{TEXT("m249"), {TEXT("06_M249"), {5.6,0,6.2}, {61.8,0,0}, {}, {34.5,4.1,-2},
		1,1,9.2,34,30,4,{56,106},{56,106},-42.985}},
	{TEXT("m249Mag"), {TEXT("06_M249"), {5.6,0,6.2}, {61.8,0,0}, {}, {34.5,4.1,-2},
		1,1,9.2,34,30,4,{20,56},{20,56},-42.985}},
	{TEXT("awm"), {TEXT("07_AWM"), {7.4,0,3.1}, {76.4,0,0}, {}, {31.8,3.3,-2.8},
		1,1,7.4,37,1,42,{24,60},{24,60},-36.755}}
};

FString FDepotMuzzle::ModelPath(const FDepotStats& Stats)
{
	static const TMap<FName, FString> Models = {
		{TEXT("muzzle-flash"), TEXT("/Game/RifleKit24/SM_mz_a2")},
		{TEXT("muzzle-comp"), TEXT("/Game/RifleKit24/SM_mz_gamma")},
		{TEXT("muzzle-suppressor"), TEXT("/Game/RifleKit24/SM_mz_rc2")}
	};
	for(FName Id : Stats.EquippedParts)
	{
		if(const FString* Path = Models.Find(Id))
		{
			if(FPackageName::DoesPackageExist(*Path))
			{
				return *Path;
			}
		}
	}
	return FString();
}

bool FDepotMotion::MuzzleWorld(const USkeletalMeshComponent& GunComp, FVector& OutMuzzle) const
{
	if(!MountData || GunComp.GetBoneIndex(TEXT("weapon")) == INDEX_NONE)
	{
		return false;
	}

	// The caller applies the first-person camera transform once, after the weapon pose has been evaluated.
	OutMuzzle = GunComp.GetSocketTransform(TEXT("weapon")).TransformPosition(MuzzleInBone);
	return true;
}

bool FDepotMotion::HasLocalTracks()
{
	return !DepotEyeTracks.IsEmpty();
}

FString FDepotMotion::MountKey(const FDepotStats& Stats) const
{
	return Stats.IsBoxMagazine() ? TEXT("m249Mag") : Stats.IsAdvanced() ? TEXT("sksAdvanced") : Stats.Id;
}

USkeletalMesh* FDepotMotion::ResolveModel(const FDepotStats& Stats, FString& OutBase)
{
	bVertical = Stats.EquippedParts.Contains(TEXT("grip-vertical"));
	bRedDot = Stats.HasOptic();
	MountData = DepotMounts.Find(MountKey(Stats));
	if(!MountData || !HasLocalTracks())
	{
		return nullptr;
	}

	const FString& Stem = MountData->Stem;
	OutBase = FString::Printf(TEXT("/Game/RifleFirstPerson/FP_%s/SkeletalMeshes/FP_%s"), *Stem, *Stem);
	// Select the split body and factory part together. Original local kits still have an integral muzzle.
	if (Stats.Id != TEXT("m249") && !Stats.IsBolt() && FPackageName::DoesPackageExist(MountData->FactoryMuzzle()))
	{
		const FString Bare = MountData->BareModel();
		if (FPackageName::DoesPackageExist(Bare))
		{
			if (auto* Body = LoadObject<USkeletalMesh>(nullptr, *Bare))
			{
				return Body;
			}
		}
	}
	const FString Model = Stats.Id == TEXT("standard") ? FString(FDepotStandard::Model) : OutBase;
	if(!FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Model)))
	{
		return nullptr;
	}

	return LoadObject<USkeletalMesh>(nullptr, *Model);
}

bool FDepotMotion::Preview(USkeletalMeshComponent& GunComp, const FDepotStats& Stats, FTransform& OutGunToAxis,
	double& OutLength, TMap<FString, FVector>& OutMounts)
{
	FString Base;
	USkeletalMesh* Asset = ResolveModel(Stats, Base);
	if(!Asset)
	{
		return false;
	}

	GunComp.SetDisablePostProcessBlueprint(true);
	GunComp.SetAnimationMode(EAnimationMode::AnimationSingleNode);
	GunComp.SetSkeletalMesh(Asset);
	GunComp.RefreshBoneTransforms();
	if(GunComp.GetBoneIndex(TEXT("weapon")) == INDEX_NONE)
	{
		return false;
	}

	auto* Idle = LoadObject<UAnimSequence>(nullptr, *(Base + TEXT("Inspect")));
	if(Idle && Idle->GetSkeleton() == Asset->GetSkeleton())
	{
		GunComp.PlayAnimation(Idle, false);
		GunComp.SetPosition(0.f, false);
		GunComp.Stop();
		GunComp.TickAnimation(0.f, false);
		GunComp.RefreshBoneTransforms();
	}

	FitParts(GunComp, Stats, true);
	SetBoneVisible(GunComp, TEXT("Mag_In"), false);
	SetBoneVisible(GunComp, TEXT("SpentCase"), false);
	if(Stats.IsWood())
	{
		SetBoneVisible(GunComp, TEXT("Clip"), false);
		TArray<FName> Bones;
		GunComp.GetBoneNames(Bones);
		for(FName Bone : Bones)
		{
			if(Bone.GetPlainNameString() == TEXT("Round"))
			{
				SetBoneVisible(GunComp, Bone, false);
			}
		}
	}
	GunComp.RefreshBoneTransforms();
	GunComp.SetComponentTickEnabled(false);

	// Imported mesh bounds include reload props. Frame the receiver and the visible attachments in weapon space.
	const FQuat Axes = Stats.Id == TEXT("m249") || Stats.IsBolt() ? FQuat::Identity : FDepotStandard::Axes();
	const double Front = Axes.UnrotateVector(MuzzleInBone).X;
	FBox Extent(FVector(MountData->BodyRear, 0., 0.), FVector(Front, 0., 0.));
	const FTransform Axis = FTransform(Axes) * GunComp.GetSocketTransform(TEXT("weapon"), RTS_Component);
	for(const USceneComponent* ChildComp : GunComp.GetAttachChildren())
	{
		if(const auto* PartComp = Cast<UStaticMeshComponent>(ChildComp))
		{
			const FTransform Socket = GunComp.GetSocketTransform(PartComp->GetAttachSocketName(), RTS_Component);
			const FTransform Part = PartComp->GetRelativeTransform() * Socket * Axis.Inverse();
			Extent += PartComp->GetStaticMesh()->GetBoundingBox().TransformBy(Part);
		}
	}

	OutLength = Extent.GetSize().X;
	OutGunToAxis = Axis.Inverse() * FTransform(FVector(-Extent.GetCenter().X, 0., 0.));

	// Use the same weapon-space positions as the first-person attachment meshes.
	const auto& Fit = *MountData;
	const double Center = Extent.GetCenter().X;
	const double SightHeightOffset = bRedDot ? 3.92 * Fit.SightScale : 0.;
	OutMounts = {
		{TEXT("muzzle"), FVector(Extent.Max.X - 2., 0, Fit.Tip.Z)},
		{TEXT("optic"), Fit.Lens + FVector(0, 0, SightHeightOffset)},
		{TEXT("stock"), FVector(Extent.Min.X + 8., 0, 0)},
		{TEXT("barrel"), FVector(Fit.Tip.X - 10., 0., Fit.Tip.Z)}
	};
	if(!Fit.Palm.IsZero())
	{
		OutMounts.Add(TEXT("grip"), Fit.Palm - FVector(0., 0., bVertical ? 4. : 0.));
	}
	if(!Fit.Rail.IsZero())
	{
		OutMounts.Add(TEXT("railLeft"), FVector(Fit.Rail.X + 8., -Fit.Rail.Y, Fit.Rail.Z));
		OutMounts.Add(TEXT("railRight"), FVector(Fit.Rail.X + 8., Fit.Rail.Y, Fit.Rail.Z));
		OutMounts.Add(TEXT("patchLeft"), FVector(Fit.Rail.X, -Fit.Rail.Y, Fit.Rail.Z));
		OutMounts.Add(TEXT("patchRight"), Fit.Rail);
		OutMounts.Add(TEXT("patchTop"), FVector(Fit.Rail.X, 0., Fit.Lens.Z));
	}
	if(Stats.Id == TEXT("m249"))
	{
		OutMounts.Add(TEXT("mag"), FVector(8., 0., Stats.IsBoxMagazine() ? -6. : -10.));
	}
	for(auto& Entry : OutMounts)
	{
		Entry.Value.X -= Center;
	}
	return OutLength > UE_SMALL_NUMBER;
}

bool FDepotMotion::Mount(ADepotCharacter& Player)
{
	const auto& Stats = Player.WeaponComp->Stats;
	FString Base;
	USkeletalMesh* Asset = ResolveModel(Stats, Base);
	auto* Gun = Player.FirstGunComp.Get();
	auto* Arms = Player.ArmsComp.Get();
	if(!Asset || !Arms->GetSkeletalMeshAsset())
	{
		return false;
	}

	const FString Hands = TEXT("/Game/MannyRifle/A_Manny_") + MountData->Stem + TEXT("_");
	const TMap<EAction, FString> Names = {
		{EAction::Idle, TEXT("Inspect")}, {EAction::Fire, TEXT("Fire")},
		{EAction::Tactical, Stats.IsBoxMagazine() ? TEXT("ReloadMag") : TEXT("ReloadTactical")},
		{EAction::Empty, Stats.IsBoxMagazine() ? TEXT("ReloadMag") : TEXT("ReloadEmpty")}};
	for(const auto& Item : Names)
	{
		const FString GunPath = Base + Item.Value;
		const FString BodyPath = Hands + Item.Value;
		auto& Pair = Pairs.Add(Item.Key);
		Pair.Weapon.Reset(LoadObject<UAnimSequence>(nullptr, *GunPath));
		Pair.Arms.Reset(LoadObject<UAnimSequence>(nullptr, *BodyPath));
		if(!Pair.Weapon.IsValid() || !Pair.Arms.IsValid() || Pair.Weapon->GetSkeleton() != Asset->GetSkeleton() ||
		   Pair.Arms->GetSkeleton() != Arms->GetSkeletalMeshAsset()->GetSkeleton() ||
		   !FMath::IsNearlyEqual(Pair.Arms->GetPlayLength(), Pair.Weapon->GetPlayLength(), .002f))
		{
			return false;
		}
	}
	auto& Idle = Pairs.FindChecked(EAction::Idle);
	Neutral = Sample(Idle.Arms.Get(), TEXT("ik_hand_gun"), 0) * FTransform(FRotator(0, -90, 0));
	WeaponRest = Sample(Idle.Weapon.Get(), TEXT("weapon"), 0);
	if(!LoadCarry(*Arms))
	{
		return false;
	}
	// Evaluate both meshes in camera space. The weapon must finish before the wrists.
	Gun->AttachToComponent(Player.EyesComp, FAttachmentTransformRules::SnapToTargetIncludingScale);
	Player.EyesComp->bEnableFirstPersonScale = true;
	Gun->EmptyOverrideMaterials();
	Gun->SetSkeletalMesh(Asset);
	Gun->SetVisibility(true);
	Gun->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Gun->AddTickPrerequisiteActor(&Player);
	Arms->AddTickPrerequisiteComponent(Gun);
	for(auto* Mesh : {Gun, Arms})
	{
		Mesh->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
		Mesh->SetDisablePostProcessBlueprint(true);
		Mesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	}
	FitParts(*Gun, Stats);

	// Use the resting outlet, never the live recoil pose. A long muzzle must leave the hip reticle unobstructed.
	const FTransform Rest = FTransform(FDepotStandard::RestView, FDepotStandard::Origin).Inverse() * FTransform(FDepotStandard::Hip);
	const FVector Tip = (WeaponRest * Rest).TransformPosition(MuzzleInBone);
	const FRotator Bearing = Tip.Rotation();
	HipAngle = FDepotStandard::Hip;
	HipAngle.Pitch += FMath::Min(0., FDepotStandard::HipTipPitch - Bearing.Pitch);
	HipAngle.Yaw += FMath::Max(0., FDepotStandard::HipTipYaw - Bearing.Yaw);
	UE_LOG(LogTemp, Display, TEXT("Motion active: %s, mesh %s, parts %d, sight %.2f"),
		   *MountKey(Stats), *Asset->GetName(), Stats.EquippedParts.Num(), SightHeight);
	return true;
}

void FDepotMotion::SetBoneVisible(USkeletalMeshComponent& GunComp, FName Bone, bool bShow)
{
	if(GunComp.GetBoneIndex(Bone) != INDEX_NONE)
	{
		if(bShow)
		{
			GunComp.UnHideBoneByName(Bone);
		}
		else
		{
			GunComp.HideBoneByName(Bone, PBO_None);
		}
	}
}

void FDepotMotion::FitParts(USkeletalMeshComponent& GunComp, const FDepotStats& Stats, bool bPreview)
{
	const FDepotMount& Fit = *MountData;
	const bool bStandard = Stats.Id == TEXT("standard");
	const bool bBelt = Stats.Id == TEXT("m249");
	const bool bBolt = Stats.IsBolt();
	const FQuat Axes = bBelt || bBolt ? FQuat::Identity : FDepotStandard::Axes();
	const auto& Parts = Stats.EquippedParts;
	const bool bNativeMuzzle = GunComp.GetBoneIndex(TEXT("Muzzle")) != INDEX_NONE;
	const bool bSplitBody = GunComp.GetSkeletalMeshAsset()->GetOutermost()->GetName() == Fit.BareModel();
	const FString SelectedMuzzle = FDepotMuzzle::ModelPath(Stats);
	const bool bFactoryPart = bSplitBody && SelectedMuzzle.IsEmpty();
	const FString MuzzlePath = bFactoryPart ? Fit.FactoryMuzzle() : SelectedMuzzle;
	const bool bScope = Stats.IsScoped();

	struct FPiece
	{
		FString Path;
		FVector Point;
		double Size = 1.;
		double Roll = 0.;
		FName Bone = TEXT("weapon");
	};
	// Read the factory exit in bind pose. The animated Flash bone itself is hidden to avoid duplicate effects.
	const auto& Ref = GunComp.GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 FlashIndex = Ref.FindBoneIndex(TEXT("Flash"));
	MuzzleInBone = Axes.RotateVector(Fit.Tip);
	if(FlashIndex != INDEX_NONE && Ref.GetParentIndex(FlashIndex) == Ref.FindBoneIndex(TEXT("weapon")))
	{
		MuzzleInBone = Ref.GetRefBonePose()[FlashIndex].GetTranslation();
	}
	SetBoneVisible(GunComp, TEXT("Flash"), false);

	TArray<FPiece> Pieces;
	bool bReplacedMuzzle = false;
	if(bBelt || bBolt)
	{
		SetBoneVisible(GunComp, TEXT("BipodL"), false);
		SetBoneVisible(GunComp, TEXT("BipodR"), false);
	}
	if(bBelt)
	{
		SetBoneVisible(GunComp, TEXT("Box"), !Stats.IsBoxMagazine());
		SetBoneVisible(GunComp, TEXT("Mag"), Stats.IsBoxMagazine());
		SetBoneVisible(GunComp, TEXT("Drum"), false);
		SetBoneVisible(GunComp, TEXT("IronFront"), !bRedDot);
		SetBoneVisible(GunComp, TEXT("IronRear"), !bRedDot);
	}
	if(bBolt)
	{
		SetBoneVisible(GunComp, TEXT("Scope"), false);
	}
	SightHeight = Fit.Iron;
	if(bRedDot)
	{
		const FVector Offset = bBelt ? FVector(18.9, 0, 2.9) : FVector::ZeroVector;
		const TCHAR* Path = bScope ? TEXT("/Game/MotionRange/Glass/SM_Clear_sb_pmii") : FDepotStandard::Dot;
		Pieces.Add({Path, Fit.Lens - Offset, Fit.SightScale, 0., bBelt ? FName(TEXT("Cover")) : FName(TEXT("weapon"))});
		SightHeight = Fit.Lens.Z + (bScope ? 3.96 : 3.92) * Fit.SightScale;
	}
	else if(bBolt)
	{
		Pieces.Add({TEXT("/Game/FPS/Kit/SM_AWM_Irons"), FVector::ZeroVector});
	}
	else if(bStandard)
	{
		Pieces.Add({FDepotStandard::Iron, FVector::ZeroVector});
	}
	if(bStandard)
	{
		if(Parts.Contains(TEXT("stock-light")) || Parts.Contains(TEXT("stock-tactical")))
		{
			const bool bLight = Parts.Contains(TEXT("stock-light"));
			Pieces.Add({bLight ? TEXT("/Game/RifleKit24/SM_st_ctr") : TEXT("/Game/RifleKit24/SM_st_sopmod"), {-22.4, 0, .6}});
		}
		else
		{
			Pieces.Add({FDepotStandard::Stock, FVector::ZeroVector});
		}
		if(Parts.Contains(TEXT("rearGrip-rubber")))
		{
			Pieces.Add({TEXT("/Game/RifleKit24/SM_rg_hogue"), {-10, 0, -4.6}});
		}
		else
		{
			Pieces.Add({FDepotStandard::Rear, FVector::ZeroVector});
		}
	}
	if ((bNativeMuzzle || bSplitBody) && !MuzzlePath.IsEmpty())
	{
		Pieces.Add({MuzzlePath, Fit.Tip, bFactoryPart ? 1. : Fit.TipScale});
	}
	Grip = FTransform(Axes, Axes.RotateVector(Fit.Palm));
	if(bVertical && !Fit.Palm.IsZero())
	{
		Pieces.Add({FDepotStandard::Handle, Fit.Palm});
	}
	if(!Fit.Rail.IsZero())
	{
		const TMap<FString, FVector> Stations = {
			{TEXT("patchTop"), {0, 0, 1}}, {TEXT("patchLeft"), {0, -1, 0}}, {TEXT("patchRight"), {0, 1, 0}},
			{TEXT("railLeft"), {1, -1, 0}}, {TEXT("railRight"), {1, 1, 0}}};
		for(FName Id : Parts)
		{
			FString Slot, Pattern;
			if(Id.ToString().Split(TEXT("-"), &Slot, &Pattern) && Stations.Contains(Slot))
			{
				const FVector Station = Stations.FindChecked(Slot);
				const FVector P(Fit.Rail.X + Station.X * 8., Fit.Rail.Y * Station.Y, Station.Z ? Fit.Lens.Z : Fit.Rail.Z);
				const double Angle = Station.Z ? 90. : Station.Y < 0. ? 180. : 0.;
				Pieces.Add({TEXT("/Game/RifleKit24/SM_rp_") + Pattern, P, .65, Angle});
			}
		}
	}
	for(const FPiece& Piece : Pieces)
	{
		auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Piece.Path);
		if(!Mesh)
		{
			UE_LOG(LogTemp, Error, TEXT("Missing attachment %s"), *Piece.Path);
			continue;
		}
		auto* PartComp = NewObject<UStaticMeshComponent>(GunComp.GetOwner());
		PartComp->SetupAttachment(&GunComp, Piece.Bone);
		PartComp->ComponentTags.Add(TEXT("Kit"));
		PartComp->SetForceDisableNanite(true);
		PartComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		PartComp->SetCanEverAffectNavigation(false);
		PartComp->SetCastShadow(false);
		if(bPreview)
		{
			PartComp->SetLightingChannels(false, true, false);
		}
		else
		{
			PartComp->SetOnlyOwnerSee(true);
			PartComp->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
		}

		PartComp->SetStaticMesh(Mesh);
		const FQuat Roll(FVector::ForwardVector, FMath::DegreesToRadians(Piece.Roll));
		PartComp->SetRelativeTransform(FTransform(Axes * Roll, Axes.RotateVector(Piece.Point), FVector(Piece.Size)));
		PartComp->RegisterComponent();
		if(Piece.Path == MuzzlePath)
		{
			MuzzleInBone = PartComp->GetRelativeTransform().TransformPosition(FVector(Mesh->GetBoundingBox().Max.X, 0., 0.));
			bReplacedMuzzle = true;
		}
	}

	// The factory muzzle remains visible if the selected local mesh is unavailable.
	if (bNativeMuzzle)
	{
		SetBoneVisible(GunComp, TEXT("Muzzle"), !bReplacedMuzzle);
	}
}

void FDepotMotion::Unmount(ADepotCharacter& Player)
{
	auto* Gun = Player.FirstGunComp.Get();
	Player.ArmsComp->RemoveTickPrerequisiteComponent(Gun);
	Gun->RemoveTickPrerequisiteActor(&Player);
	Player.EyesComp->bEnableFirstPersonScale = false;
	Player.EyesComp->bEnableFirstPersonFieldOfView = false;
	Gun->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::None);
	Player.ArmsComp->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::None);
	Gun->SetAnimation(nullptr);
	Player.ArmsComp->SetDisablePostProcessBlueprint(false);
	Gun->SetDisablePostProcessBlueprint(false);
	Gun->AttachToComponent(Player.ArmsComp, FAttachmentTransformRules::SnapToTargetIncludingScale);
}

FTransform FDepotMotion::Sample(UAnimSequence* Clip, FName Bone, float At) const
{
	const auto& Ref = Clip->GetSkeleton()->GetReferenceSkeleton();
	FTransform Result = FTransform::Identity;
	for(int32 Index = Ref.FindBoneIndex(Bone); Index != INDEX_NONE; Index = Ref.GetParentIndex(Index))
	{
		FTransform Local;
		Clip->GetBoneTransform(Local, FSkeletonPoseBoneIndex(Index), FAnimExtractContext(double(At)), false);
		Result *= Local;
	}
	return Result;
}

void FDepotMotion::Fire()
{
	Shots = Shots % MountData->Burst + 1;
	Carry.Kick = FMath::Min(FDepotStandard::KickLimit, Carry.Kick + 1.f);
}

float FDepotMotion::ReloadFrame(float Alpha, bool bEmpty) const
{
	const FVector2D Marks = bEmpty ? MountData->Empty : MountData->Tactical;
	const float End = Pairs.FindChecked(bEmpty ? EAction::Empty : EAction::Tactical).Arms->GetPlayLength() * FDepotStandard::Rate;
	const FVector2D Out(ADepotCharacter::DepotReloadMagOutFraction, ADepotCharacter::DepotReloadMagInFraction);
	if(Alpha < Out.X)
	{
		return Marks.X * Alpha / Out.X;
	}
	if(Alpha < Out.Y)
	{
		return FMath::Lerp(Marks.X, Marks.Y, (Alpha - Out.X) / (Out.Y - Out.X));
	}
	return FMath::Lerp(Marks.Y, double(End), (Alpha - Out.Y) / (1. - Out.Y));
}

bool FDepotMotion::LoadCarry(const USkeletalMeshComponent& ArmsComp)
{
	Carry.Still.Reset(LoadObject<UAnimSequence>(nullptr, *(TEXT("/Game/MotionRange/Carry/A_Manny_") + MountData->Stem + TEXT("_TwoIdle"))));
	Carry.Jog.Reset(LoadObject<UAnimSequence>(nullptr, *(TEXT("/Game/MotionRange/Carry/A_Manny_") + MountData->Stem + TEXT("_TwoRun"))));
	const auto* Mesh = ArmsComp.GetSkeletalMeshAsset();
	for(auto* Clip : {Carry.Still.Get(), Carry.Jog.Get()})
	{
		if(!Clip || Clip->GetSkeleton() != Mesh->GetSkeleton() || Clip->GetPlayLength() <= 0.f)
		{
			return false;
		}
	}

	const auto& Ref = Mesh->GetRefSkeleton();
	const auto& Skeleton = Mesh->GetSkeleton()->GetReferenceSkeleton();
	Carry.Tracks.Init(INDEX_NONE, Ref.GetNum());
	Carry.Local.Init(FTransform::Identity, Ref.GetNum());
	for(int32 Index = 1; Index < Ref.GetNum(); ++Index)
	{
		const FName Bone = Ref.GetBoneName(Index);
		const FString Name = Bone.ToString();
		const bool bUpper = Name.StartsWith(TEXT("spine_")) || Name.StartsWith(TEXT("clavicle_")) || Name.StartsWith(TEXT("ik_hand"));
		const bool bInherit = Carry.Tracks[Ref.GetParentIndex(Index)] != INDEX_NONE && !Name.StartsWith(TEXT("neck_"));
		if(bUpper || bInherit)
		{
			Carry.Tracks[Index] = Skeleton.FindBoneIndex(Bone);
		}
	}

	const int32 Gun = Ref.FindBoneIndex(TEXT("ik_hand_gun"));
	return Carry.Tracks.IsValidIndex(Gun) && Carry.Tracks[Gun] != INDEX_NONE;
}

void FDepotMotion::AddTurnInput(double Yaw)
{
	const float Turn = Carry.Turn + float(Yaw) * FDepotStandard::TurnGain;
	Carry.Turn = FMath::Clamp(Turn, -FDepotStandard::TurnLimit, FDepotStandard::TurnLimit);
}

float FDepotMotion::LandingWeight() const
{
	if(Carry.LandingTime < FDepotStandard::LandingIn)
	{
		const float Alpha = FMath::SmoothStep(0.f, FDepotStandard::LandingIn, Carry.LandingTime);
		return FMath::Lerp(Carry.LandingStart, Carry.LandingStrength, Alpha);
	}

	const float Recovery = Carry.LandingTime - FDepotStandard::LandingIn;
	return Carry.LandingStrength * (1.f - FMath::SmoothStep(0.f, FDepotStandard::LandingOut, Recovery));
}

void FDepotMotion::UpdateCarry(ADepotCharacter& Player, float Dt, float Focus)
{
	auto* Move = Player.GetCharacterMovement();
	const bool bGround = Move->IsMovingOnGround();
	const bool bCrouch = Move->IsCrouching();
	const bool bIdle = Action == EAction::Idle;
	const bool bRun = bGround && Player.bSprinting && !bCrouch && !Player.Aim && bIdle;
	const FVector Velocity = Player.GetVelocity();
	const float Speed = Velocity.Size2D();

	// Smooth the view independently of the movement component's velocity changes.
	const float Target = bGround ? 0.f : FMath::Clamp(float(Velocity.Z) / FDepotStandard::VerticalSpeed, -1.f, 1.f);
	const float Smoothing = Target > 0.f ? FDepotStandard::RiseSmoothing : FDepotStandard::FallSmoothing;
	FMath::CriticallyDampedSmoothing(Carry.Vertical, Carry.VerticalRate, Target, 0.f, Dt, Smoothing);

	// A second impact starts at the current pose, even during recovery.
	if(bGround && Carry.FallSpeed > 0.f)
	{
		Carry.LandingStart = LandingWeight();
		Carry.LandingStrength = FMath::Min(Carry.FallSpeed / FDepotStandard::LandingSpeed, 1.f);
		Carry.LandingTime = 0.f;
	}
	else
	{
		Carry.LandingTime = FMath::Min(Carry.LandingTime + Dt, FDepotStandard::LandingIn + FDepotStandard::LandingOut);
	}
	Carry.FallSpeed = bGround ? 0.f : FMath::Max(0.f, -float(Velocity.Z));


	Carry.Turn *= FMath::Exp(-FDepotStandard::TurnDecay * Dt);
	Carry.Kick *= FMath::Exp(-FDepotStandard::KickDecay * Dt);
	const float Fast = bRun ? FMath::SmoothStep(FDepotStandard::RunStart, FDepotStandard::RunFull, Speed) : 0.f;
	const float Walk = bGround ? FMath::Min(Speed / FDepotStandard::WalkSpeed, 1.f) : 0.f;
	Carry.Run = FMath::FInterpConstantTo(Carry.Run, Fast, Dt, bRun ? FDepotStandard::RunIn : FDepotStandard::RunOut);
	Carry.Walk = FMath::FInterpTo(Carry.Walk, Walk, Dt, FDepotStandard::WalkResponse);
	Carry.Crouch = FMath::FInterpTo(Carry.Crouch, bCrouch ? 1.f : 0.f, Dt, FDepotStandard::CrouchResponse);
	Carry.Weight = FMath::FInterpConstantTo(Carry.Weight, bIdle ? 1.f : 0.f, Dt, bIdle ? FDepotStandard::CarryIn : FDepotStandard::CarryOut);

	const float Run = FMath::SmoothStep(0.f, 1.f, Carry.Run);
	const float Pace = FMath::Lerp(FDepotStandard::WalkRate, FDepotStandard::RunRate, Run);
	Carry.Step = FMath::Fmod(Carry.Step + Dt * Pace * FMath::Max(FDepotStandard::MinPace, Carry.Walk), 1.f);
	Carry.Breath = FMath::Fmod(Carry.Breath + Dt / FDepotStandard::BreathSeconds, 1.f);
	const float StillAt = Carry.Breath * Carry.Still->GetPlayLength();
	const float JogAt = Carry.Step * Carry.Jog->GetPlayLength();
	const FAnimExtractContext StillTime{double(StillAt)};
	const FAnimExtractContext JogTime{double(JogAt)};
	for(int32 Index = 1; Carry.Weight > 0.f && Index < Carry.Tracks.Num(); ++Index)
	{
		if(Carry.Tracks[Index] == INDEX_NONE)
		{
			continue;
		}

		const FSkeletonPoseBoneIndex Track(Carry.Tracks[Index]);
		FTransform& Local = Carry.Local[Index];
		Carry.Still->GetBoneTransform(Local, Track, StillTime, false);
		if(Run > KINDA_SMALL_NUMBER)
		{
			FTransform Jog;
			Carry.Jog->GetBoneTransform(Jog, Track, JogTime, false);
			Local.BlendWith(Jog, Run);
		}
	}

	const float Weight = FMath::SmoothStep(0.f, 1.f, Carry.Weight) * (1.f - Focus);
	Carry.Delta = FTransform::Identity;
	if(Weight > 0.f)
	{
		// Include the IK parent and root, as in the neutral reference.
		FTransform Anchor = Sample(Carry.Still.Get(), TEXT("ik_hand_gun"), StillAt);
		if(Run > KINDA_SMALL_NUMBER)
		{
			Anchor.BlendWith(Sample(Carry.Jog.Get(), TEXT("ik_hand_gun"), JogAt), Run);
		}
		Anchor *= FTransform(FRotator(0, -90, 0));
		Carry.Delta.BlendWith(Neutral.Inverse() * Anchor, Weight);
	}
}

void FDepotMotion::BlendLocomotion(const USkeletalMeshComponent& ArmsComp, TArray<FTransform>& InOutBones) const
{
	const auto& Ref = ArmsComp.GetSkeletalMeshAsset()->GetRefSkeleton();
	const float Weight = FMath::SmoothStep(0.f, 1.f, Carry.Weight);
	const float Alpha = FMath::SmoothStep(0.f, 1.f, Exit.Progress);
	const bool bBlend = Exit.Progress < 1.f && Exit.Local.Num() == InOutBones.Num();
	if(InOutBones.Num() == Carry.Tracks.Num() && (Weight > 0.f || bBlend))
	{
		for(int32 Index = InOutBones.Num() - 1; Index > 0; --Index)
		{
			FTransform Local = InOutBones[Index].GetRelativeTransform(InOutBones[Ref.GetParentIndex(Index)]);
			if(Carry.Tracks[Index] != INDEX_NONE)
			{
				FTransform Upper = Carry.Local[Index];
				Upper.SetScale3D(Local.GetScale3D());
				Local.BlendWith(Upper, Weight);
				if(bBlend)
				{
					Local.BlendWith(Exit.Local[Index], 1.f - Alpha);
				}
			}
			InOutBones[Index] = Local;
		}

		for(int32 Index = 1; Index < InOutBones.Num(); ++Index)
		{
			InOutBones[Index] *= InOutBones[Ref.GetParentIndex(Index)];
		}
	}
}

void FDepotMotion::CaptureExit(const USkeletalMeshComponent& ArmsComp, const USkeletalMeshComponent& GunComp, bool bQuick)
{
	const auto& Bones = ArmsComp.GetComponentSpaceTransforms();
	const auto& Ref = ArmsComp.GetSkeletalMeshAsset()->GetRefSkeleton();
	Exit.Local.Reset();
	if(Bones.Num() == Ref.GetNum())
	{
		Exit.Local.Append(Bones.GetData(), Bones.Num());
		for(int32 Index = Bones.Num() - 1; Index > 0; --Index)
		{
			Exit.Local[Index] = Bones[Index].GetRelativeTransform(Bones[Ref.GetParentIndex(Index)]);
		}
	}

	const FTransform Root = FTransform(FRotator(0, 90, 0)) * ArmsComp.GetRelativeTransform();
	Exit.Delta = GunComp.GetRelativeTransform().GetRelativeTransform(Root);
	Exit.Hip = Hip;
	Exit.Left = LeftWeight;
	Exit.bQuick = bQuick;
	Exit.Progress = 0.f;
}

void FDepotMotion::AdvanceAction(ADepotCharacter& Player, float Dt)
{
	auto& ArmsComp = *Player.ArmsComp;
	auto& GunComp = *Player.FirstGunComp;
	const auto Phase = Player.ReloadPhase;
	const bool bReload = Phase == EDepotReloadPhase::Stage1 || Phase == EDepotReloadPhase::Stage2 || Phase == EDepotReloadPhase::Stage3;
	const auto& Stats = Player.WeaponComp->Stats;
	const float Pulse = FMath::Clamp(float(Player.WeaponComp->Clock.Left / Stats.Interval), 0.f, 1.f);
	const bool bFiring = Shots > 0 && Pulse > 0.f;
	const bool bTail = Action == EAction::Fire && Time * FDepotStandard::Rate >= MountData->Release() - KINDA_SMALL_NUMBER;
	EAction Next = EAction::Idle;
	float Frame = 0.f;
	if(bReload)
	{
		Shots = 0;
		Next = Player.bReloadStartedEmpty ? EAction::Empty : EAction::Tactical;
		const float Progress = FMath::Clamp(1. - Player.Reload / Stats.ReloadTime, 0., 1.);
		Frame = Stats.IsWood() ? Player.WoodFrame : ReloadFrame(Progress, Player.bReloadStartedEmpty);
	}
	else if(bFiring)
	{
		Next = EAction::Fire;
		Frame = 1.f + (Shots - Pulse) * MountData->Spacing;
	}
	else if(Action == EAction::Fire || Shots > 0)
	{
		// All burst lengths share the release frames. Never advance gameplay time here.
		const float Length = Pairs.FindChecked(EAction::Fire).Arms->GetPlayLength();
		const float End = Length * FDepotStandard::Rate;
		if(Shots > 0 || Time * FDepotStandard::Rate < End - KINDA_SMALL_NUMBER)
		{
			Next = EAction::Fire;
			Frame = FMath::Min(Shots > 0 ? MountData->Release() : (Time + Dt) * FDepotStandard::Rate, End);
		}
		Shots = 0;
	}

	else if(!Player.Aim && !Player.bSprinting && !Player.bHolstered && Player.Slide <= 0 && Player.SwitchPhase == EDepotSwitchPhase::None)
	{
		const auto* Controller = Cast<APlayerController>(Player.GetController());
		const float InspectLength = Pairs.FindChecked(EAction::Idle).Arms->GetPlayLength();
		if(Action == EAction::Inspect && Time + Dt < InspectLength)
		{
			Next = EAction::Inspect;
			Frame = (Time + Dt) * FDepotStandard::Rate;
		}
		else if(Action == EAction::Idle && Controller && Controller->WasInputKeyJustPressed(EKeys::I))
		{
			Next = EAction::Inspect;
		}
	}

	const bool bRestart = bFiring && bTail && !bReload;
	const bool bChanged = Action != Next || bRestart;
	const bool bFromIdle = Action == EAction::Idle && Next == EAction::Fire && Exit.Progress >= 1.f;
	if(bChanged && Action != EAction::None && !bFromIdle)
	{
		const bool bCancel = Phase == EDepotReloadPhase::CancelRecover || Player.SwitchPhase != EDepotSwitchPhase::None;
		CaptureExit(ArmsComp, GunComp, bCancel || Next != EAction::Idle);
	}
	else if(Exit.Progress < 1.f)
	{
		const float Duration = Exit.bQuick ? FDepotStandard::QuickSeconds : FDepotStandard::ExitSeconds;
		Exit.Progress = FMath::Min(1.f, Exit.Progress + Dt / Duration);
		if(Exit.Progress >= 1.f)
		{
			Exit.Local.Reset();
		}
	}

	auto& Pair = Pairs.FindChecked(Next == EAction::Inspect ? EAction::Idle : Next);
	auto* BodyNode = ArmsComp.GetSingleNodeInstance();
	auto* GunNode = GunComp.GetSingleNodeInstance();
	if(Action != Next || !BodyNode || BodyNode->GetCurrentAsset() != Pair.Arms.Get() || !GunNode || GunNode->GetCurrentAsset() != Pair.Weapon.Get())
	{
		ArmsComp.SetAnimation(Pair.Arms.Get());
		GunComp.SetAnimation(Pair.Weapon.Get());
		ArmsComp.SetPlayRate(0.f);
		GunComp.SetPlayRate(0.f);
	}

	Action = Next;
	Time = FMath::Min(Frame / FDepotStandard::Rate, Pair.Arms->GetPlayLength());
	ArmsComp.SetPosition(Time, false);
	GunComp.SetPosition(Time, false);
}

void FDepotMotion::Update(ADepotCharacter& Player, float Dt, float Lower, const FQuat& Sway)
{
	const float Focus = Player.SightBlend();
	AdvanceAction(Player, Dt);
	UpdateCarry(Player, Dt, Focus);
	PlaceView(Player, Lower, Focus, Sway);
}

void FDepotMotion::PlaceView(ADepotCharacter& Player, float Lower, float Focus, const FQuat& Sway)
{
	const bool bReload = Action == EAction::Empty || Action == EAction::Tactical;
	const float Frame = Time * FDepotStandard::Rate;
	GripFrame = 1.f;
	// Reconstruct the authored view without rotating the gameplay camera.
	FQuat Camera = FDepotStandard::RestView.Quaternion();
	const bool bStandard = Player.WeaponComp->Stats.Id == TEXT("standard");
	TConstArrayView<FRotator> Track;
	if(Action != EAction::Idle)
	{
		if(bStandard && Action != EAction::Inspect)
		{
			Track = Action == EAction::Fire ? MakeConstArrayView(DepotFireAngles) :
				Action == EAction::Empty ? MakeConstArrayView(DepotReloadEmptyAngles) : MakeConstArrayView(DepotReloadTacticalAngles);
		}
		else
		{
			const TCHAR* Clip = Action == EAction::Fire ? TEXT("Fire") : Action == EAction::Inspect ? TEXT("Inspect") :
				Action == EAction::Empty ? TEXT("ReloadEmpty") : TEXT("ReloadTactical");
			Track = DepotEyeTracks.FindRef(MountData->Stem + Clip);
		}
	}
	if(!Track.IsEmpty())
	{
		const float SampleFrame = FMath::Clamp(Frame - 1.f, 0.f, float(Track.Num() - 1));
		const int32 A = FMath::FloorToInt(SampleFrame);
		const int32 B = FMath::Min(A + 1, Track.Num() - 1);
		const float T = SampleFrame - A;
		Camera = FQuat::Slerp(Track[A].Quaternion(), Track[B].Quaternion(), T);
		if(bReload)
		{
			TConstArrayView<float> Frames;
			if(bStandard)
			{
				Frames = Action == EAction::Empty ? MakeConstArrayView(DepotReloadEmptyGrip) : MakeConstArrayView(DepotReloadTacticalGrip);
			}
			else
			{
				const TCHAR* Clip = Action == EAction::Empty ? TEXT("ReloadEmpty") : TEXT("ReloadTactical");
				Frames = DepotHandFrames.FindRef(MountData->Stem + Clip);
			}
			check(Frames.IsValidIndex(B));
			GripFrame = FMath::Abs(Frames[B] - Frames[A]) > FDepotStandard::GripJump ? Frames[A] : FMath::Lerp(Frames[A], Frames[B], T);
		}
	}
	const float Run = FMath::SmoothStep(0.f, 1.f, Carry.Run);
	const float Step = Carry.Step * 2.f * PI;
	const float Walk = Carry.Walk * FDepotStandard::StrideScale;
	const float Stride = Walk * (1.f - Focus * FDepotStandard::AimStride) * (1.f - Run * FDepotStandard::RunStride);
	const float Land = LandingWeight();
	const float Vertical = Carry.Vertical;
	const float Side = FVector::DotProduct(Player.GetVelocity(), Player.GetActorRightVector());
	const float Lean = FMath::Clamp(Side / FDepotStandard::SideSpeed, -1.f, 1.f);
	const float Pitch = -FDepotStandard::VerticalPitch * Vertical - FDepotStandard::LandingPitch * Land;
	const float Drop = -FDepotStandard::LandDrop * Land - FDepotStandard::VerticalDrop * Vertical - FDepotStandard::CrouchDrop * Carry.Crouch;
	const FRotator Drag(Pitch + Stride * FDepotStandard::BobPitch * FMath::Cos(Step * 2.f),
						-Carry.Turn - FDepotStandard::WaveYaw * Stride * FMath::Sin(Step),
						Lean * FDepotStandard::SideRoll + Carry.Crouch * FDepotStandard::CrouchRoll);
	const FVector Inertia(-FDepotStandard::LandBack * Land, -FDepotStandard::TurnSide * Carry.Turn, Drop);
	const FRotator Tilt = FMath::Lerp(HipAngle, FDepotStandard::Run, Run);
	const float Ready = 1.f - Lower;
	Hip = FTransform(Camera, FDepotStandard::Origin).Inverse() * FTransform(Drag * Ready, Inertia * Ready);
	Hip *= FTransform(Tilt * Ready, FVector(0., 0., FDepotStandard::RunRise * Run * Ready));
	FTransform Delta = Carry.Delta;
	if(Exit.Progress < 1.f)
	{
		const float Previous = 1.f - FMath::SmoothStep(0.f, 1.f, Exit.Progress);
		Hip.BlendWith(Exit.Hip, Previous);
		Delta.BlendWith(Exit.Delta, Previous);
	}

	const float Height = SightHeight;
	FTransform Aim = (FTransform(FVector(0, 0, Height)) * Neutral).Inverse() * FTransform(FVector(MountData->Depth, 0, 0));
	if(Action == EAction::Fire)
	{
		const auto Current = Sample(Pairs.FindChecked(Action).Weapon.Get(), TEXT("weapon"), Time);
		Aim = Current.Inverse() * WeaponRest * Aim;
	}
	Aim.AddToTranslation(FVector(-FDepotStandard::RecoilTravel * Carry.Kick, 0, 0));
	FTransform Root;
	if(!bRedDot && bStandard)
	{
		Aim *= FTransform(FRotator(FDepotStandard::SightPitch, 0, 0));
	}
	Root.Blend(Hip, Aim, Focus);
	Root *= FTransform(FRotator(-Player.Loadout->ViewDropDegrees * Player.LowReady, 0, 0));
	// Match the viewmodel lens using angular compensation, keeping the gameplay projection for sway.
	const float SightFov = Player.WeaponComp->Stats.IsScoped() ? 16.f : bRedDot ? FDepotStandard::RedFov : FDepotStandard::IronFov;
	const float Fov = FMath::Lerp(FDepotStandard::HipFov, SightFov, Focus);
	const float Ratio = FMath::Tan(FMath::DegreesToRadians(Fov * .5f)) / FMath::Tan(FMath::DegreesToRadians(Player.EyesComp->FieldOfView * .5f));
	Player.EyesComp->bEnableFirstPersonFieldOfView = true;
	Player.EyesComp->FirstPersonFieldOfView = Fov;
	Player.EyesComp->FirstPersonScale = FMath::Lerp(1.f, FDepotStandard::LowReadyScale, Player.LowReady);
	const FRotator Angles = Sway.Rotator();
	Root *= FTransform(FRotator(Angles.Pitch * Ratio, Angles.Yaw * Ratio, Angles.Roll));
	const float Arc = 4.f * Lower * (1.f - Lower);
	const FRotator Stow(-FDepotStandard::StowPitch * Lower, 0., -FDepotStandard::StowRoll * Arc);
	Root *= FTransform(Stow, FVector(0., FDepotStandard::StowSide * Arc, -FDepotStandard::Stow * Lower));
	Player.ArmsComp->SetRelativeTransform(FTransform(FRotator(0, -90, 0)) * Root);
	Player.FirstGunComp->SetRelativeTransform(Delta * Root);
}

#if WITH_EDITOR
FTransform FDepotMotion::MeasureSight(const ADepotCharacter& Player) const
{
	// Measure the weapon bone in camera space, removing authored sight pitch and the current frame sway.
	const auto& EyesComp = *Player.EyesComp;
	const double Height = SightHeight;
	const FTransform LocalSight = FTransform(FVector(0, 0, Height)) * Neutral * WeaponRest.Inverse();
	const FTransform Weapon = Player.FirstGunComp->GetSocketTransform(TEXT("weapon")).GetRelativeTransform(EyesComp.GetComponentTransform());
	const double Ratio = FMath::Tan(FMath::DegreesToRadians(EyesComp.FirstPersonFieldOfView * .5)) /
						 FMath::Tan(FMath::DegreesToRadians(EyesComp.FieldOfView * .5));
	const FRotator Angles = Player.AimMotion.SightRotation(bRedDot ? Player.AimTuning.FrameScale * .01 : 1.).Rotator();
	const FTransform Sway(FRotator(Angles.Pitch * Ratio, Angles.Yaw * Ratio, Angles.Roll));
	const FTransform Pitch(FRotator(bRedDot || Player.WeaponComp->Stats.Id != TEXT("standard") ? 0. : FDepotStandard::SightPitch, 0, 0));
	return (LocalSight * Weapon).GetRelativeTransform(Pitch * Sway);
}
#endif

void FDepotMotion::ConstrainHands(ADepotCharacter& Player, TArray<FTransform>& InOutBones)
{
	auto& Arms = *Player.ArmsComp;
	auto& Gun = *Player.FirstGunComp;
	BlendLocomotion(Arms, InOutBones);
	const bool bStandard = Player.WeaponComp->Stats.Id == TEXT("standard");
	const auto Contacts = bStandard ? MakeConstArrayView(DepotContacts) : DepotContactTracks.FindRef(MountData->Stem);
	if(Contacts.IsEmpty() || Action == EAction::Inspect)
	{
		return;
	}
	const FTransform ToBody = Gun.GetRelativeTransform().GetRelativeTransform(Arms.GetRelativeTransform());
	const FTransform Weapon = Gun.GetSocketTransform(TEXT("weapon"), RTS_Component) * ToBody;
	const FTransform Space = FTransform(FDepotStandard::Axes()) * Weapon;
	for(int32 Side = 0; Side < 2; ++Side)
	{
		const bool bRight = Side == 1;
		const FDepotContact* Left = nullptr;
		const FDepotContact* Right = nullptr;
		for(const auto& Key : Contacts)
		{
			if(Key.Side != Side)
			{
				continue;
			}
			if(Key.Frame <= GripFrame && (!Left || Key.Frame > Left->Frame))
			{
				Left = &Key;
			}
			if(Key.Frame >= GripFrame && (!Right || Key.Frame < Right->Frame))
			{
				Right = &Key;
			}
		}
		Left = Left ? Left : Right;
		Right = Right ? Right : Left;
		if(!Left || !Right)
		{
			continue;
		}
		const float Alpha = Left == Right ? 0.f : (GripFrame - Left->Frame) / (Right->Frame - Left->Frame);
		float Weight = FMath::Lerp(Left->Weight, Right->Weight, Alpha);
		if(!bRight)
		{
			const float Progress = FMath::SmoothStep(0.f, 1.f, Exit.Progress);
			Weight = FMath::Lerp(Exit.Left, Weight, Progress);
			LeftWeight = Weight;
		}
		if(Weight > KINDA_SMALL_NUMBER)
		{
			const auto& Start = Left->Weight > 0 ? *Left : *Right;
			const auto& End = Right->Weight > 0 ? *Right : *Left;
			FTransform Target;
			Target.Blend(Start.Anchor(Gun, ToBody), End.Anchor(Gun, ToBody), Alpha);
			const bool bHolding = Start.Bone == TEXT("weapon") && End.Bone == TEXT("weapon");
			if(bHolding && (bRight ? bStandard : bVertical))
			{
				const auto& Fit = bRight ? DepotRearFit : DepotFrontFit;
				const FTransform Mount = bRight ? Space : Grip * Weapon;
				if(!bRight)
				{
					Target = FTransform(DepotRVG.Rotation.GetNormalized(), DepotRVG.Wrist) * Mount;
					const float Peel = 4.f * Weight * (1.f - Weight);
					Target.AddToTranslation(Mount.TransformVectorNoScale(FDepotStandard::Around) *
											(Peel / FMath::Max(FDepotStandard::PeelLimit, Weight)));
				}
				const FQuat Basis = Mount.GetRotation();
				Target.AddToTranslation(Basis.RotateVector(Fit.Shift));
				Target.SetRotation((Basis * Fit.Wrist * Basis.Inverse() * Target.GetRotation()).GetNormalized());
			}
			Solve(Arms, InOutBones, bRight, Target, Weight);
			if(bHolding && (bRight ? bStandard : bVertical))
			{
				Curl(Arms, InOutBones, bRight, Weight);
			}
		}
		if(!bRight && (Action == EAction::Empty || Action == EAction::Tactical))
		{
			const float Frame = Time * FDepotStandard::Rate;
			const FVector Offset = Clearance(Frame, Weight);
			const int32 Wrist = Arms.GetBoneIndex(TEXT("hand_l"));
			if(!Offset.IsNearlyZero() && InOutBones.IsValidIndex(Wrist))
			{
				FTransform Cleared = InOutBones[Wrist];
				Cleared.AddToTranslation(Space.TransformVectorNoScale(Offset));
				Solve(Arms, InOutBones, false, Cleared, 1.f);
			}
		}
	}
}

FVector FDepotMotion::Clearance(float Frame, float Weight) const
{
	FVector Offset = FVector::ZeroVector;
	const bool bHeavy = MountData->Stem == TEXT("02_Heavy");
	const bool bSand = MountData->Stem == TEXT("04_SKS_Sand");
	const bool bWood = MountData->Stem == TEXT("03_SKS_Walnut");
	const bool bEmpty = Action == EAction::Empty;
	if(bWood)
	{
		if(bRedDot)
		{
			Offset = FVector(0,-5.5,0) * FDepotPath{false,true,{},6,10,15,18}.Weight(Frame);
			Offset += FVector(0,0,-2.5) * FDepotPath{false,true,{},4,7,9,12}.Weight(Frame);
			Offset += FVector(-2.2,0,0) * FDepotPath{false,true,{},12,15,16,18}.Weight(Frame);
		}
		return Offset;
	}
	if(bHeavy || bSand)
	{
		static const FDepotPath HeavyPaths[] = {
			{false, false, {0,-9,0},4,5.55f,9,15}, {false,false,{-5.5,0,0},8,11.5f,14,16},
			{false, false, {-.8,-5,0},67,69.5f,71,73}, {false,false,{0,-10.75,0},70,73,74.5f,78},
			{true, false, {0,-9,0},5,6.55f,10.5f,17}, {true,false,{-5.5,0,0},9.5f,13,16,18},
			{true, false, {-.8,-4.6,0},69,72,74,77}, {true,false,{-1,-7,-1.5},100,103,105,108}};
		static const FDepotPath SandPaths[] = {
			{false, false, {0,-9,0},4,5.55f,8.5f,14}, {false,false,{-5.5,0,0},7.5f,11,13,15},
			{false, false, {-1.4,-5,0},62,64.5f,66,68}, {false,false,{0,-10.75,0},64,67,69,72.5f},
			{true, false, {0,-9,0},5,6.55f,10,16}, {true,false,{-5.5,0,0},9,12.5f,15,17},
			{true, false, {-1.7,-5.5,0},64,66.5f,68.5f,71}, {true,false,{-1,-7,-1.5},93,96,97,100}};
		if(bVertical)
		{
			for(const auto& Path : bHeavy ? MakeConstArrayView(HeavyPaths) : MakeConstArrayView(SandPaths))
			{
				if(Path.bEmpty == bEmpty)
				{
					Offset += Path.Shift * Path.Weight(Frame);
				}
			}
		}
		return Offset;
	}
	for(const auto& Path : DepotPaths)
	{
		if(Path.bEmpty == (Action == EAction::Empty) && (Path.bOptic ? bRedDot : bVertical))
		{
			Offset += Path.Shift * Path.Weight(Frame);
		}
	}
	if(bVertical)
	{
		const auto& Approach = bEmpty ? FDepotStandard::EmptyApproach : FDepotStandard::TacticalApproach;
		const float Blend = FMath::SmoothStep(FDepotStandard::CurlBegin, FDepotStandard::CurlEnd, Weight);
		Offset += FMath::Lerp(FDepotStandard::Open, Approach.Shift, Blend) * Approach.Weight(Frame);
	}
	return Offset;
}

void FDepotMotion::Solve(USkeletalMeshComponent& ArmsComp, TArray<FTransform>& InOutBones, bool bRight, const FTransform& Target, float Weight)
{
	const int32 Upper = ArmsComp.GetBoneIndex(bRight ? TEXT("upperarm_r") : TEXT("upperarm_l"));
	const int32 Lower = ArmsComp.GetBoneIndex(bRight ? TEXT("lowerarm_r") : TEXT("lowerarm_l"));
	const int32 Wrist = ArmsComp.GetBoneIndex(bRight ? TEXT("hand_r") : TEXT("hand_l"));
	if(InOutBones.IsValidIndex(Upper) && InOutBones.IsValidIndex(Lower) && InOutBones.IsValidIndex(Wrist) && !Target.ContainsNaN())
	{
		const FTransform Shoulder = InOutBones[Upper], Elbow = InOutBones[Lower], Hand = InOutBones[Wrist];
		FTransform Goal;
		Goal.Blend(Hand, Target, Weight);
		FTransform A = Shoulder, B = Elbow, C = Hand;
		const FVector Pole = B.GetLocation() + (B.GetLocation() - (A.GetLocation() + C.GetLocation()) * .5) * 2.;
		const int32 Clavicle = ArmsComp.GetBoneIndex(TEXT("clavicle_l"));
		const double Reach =
			FVector::Dist(A.GetLocation(), B.GetLocation()) + FVector::Dist(B.GetLocation(), C.GetLocation()) - FDepotStandard::ReachMargin * Weight;
		if(!bRight && bVertical && InOutBones.IsValidIndex(Clavicle) && FVector::DistSquared(A.GetLocation(), Goal.GetLocation()) > Reach * Reach)
		{
			const FVector Pivot = InOutBones[Clavicle].GetLocation();
			const FVector Start = A.GetLocation() - Pivot, End = Goal.GetLocation() - Pivot;
			const double R = Start.Size(), D = End.Size();
			const FVector Axis = FVector::CrossProduct(Start, End).GetSafeNormal();
			if(R > UE_SMALL_NUMBER && D > UE_SMALL_NUMBER && !Axis.IsNearlyZero())
			{
				const double Angle = FMath::Acos((Start | End) / (R * D)) - FMath::Acos((R * R + D * D - Reach * Reach) / (2. * R * D));
				const FQuat Swing(Axis, FMath::Clamp(Angle, 0., FMath::DegreesToRadians(FDepotStandard::ShoulderLimit)));
				const FTransform Follow(Swing, Pivot - Swing.RotateVector(Pivot));
				InOutBones[Clavicle] *= Follow;
				A *= Follow;
				B *= Follow;
				C *= Follow;
			}
		}
		AnimationCore::SolveTwoBoneIK(A, B, C, Pole, Goal.GetLocation(), false, 1., 1.);
		C.SetRotation(Goal.GetRotation().GetNormalized());
		const auto& Ref = ArmsComp.GetSkeletalMeshAsset()->GetRefSkeleton();
		const int32 Count = FMath::Min(InOutBones.Num(), Ref.GetNum());
		// Move twist bones and fingers with the solved limb.
		for(int32 Index = Upper + 1; Index < Count; ++Index)
		{
			if(Index == Lower || Index == Wrist)
			{
				continue;
			}
			int32 Parent = Ref.GetParentIndex(Index);
			while(Parent > Upper && Parent != Wrist && Parent != Lower)
			{
				Parent = Ref.GetParentIndex(Parent);
			}
			auto& Bone = InOutBones[Index];
			if(Parent == Wrist)
			{
				Bone = Bone.GetRelativeTransform(Hand) * C;
			}
			else if(Parent == Lower)
			{
				Bone = Bone.GetRelativeTransform(Elbow) * B;
			}
			else if(Parent == Upper)
			{
				Bone = Bone.GetRelativeTransform(Shoulder) * A;
			}
		}
		InOutBones[Upper] = A;
		InOutBones[Lower] = B;
		InOutBones[Wrist] = C;
	}
}

void FDepotMotion::Curl(USkeletalMeshComponent& ArmsComp, TArray<FTransform>& InOutBones, bool bRight, float Weight) const
{
	static const FName Digits[2][15] = {{TEXT("index_01_l"), TEXT("index_02_l"), TEXT("index_03_l"), TEXT("middle_01_l"), TEXT("middle_02_l"),
										 TEXT("middle_03_l"), TEXT("ring_01_l"), TEXT("ring_02_l"), TEXT("ring_03_l"), TEXT("pinky_01_l"),
										 TEXT("pinky_02_l"), TEXT("pinky_03_l"), TEXT("thumb_01_l"), TEXT("thumb_02_l"), TEXT("thumb_03_l")},
										{TEXT("index_01_r"), TEXT("index_02_r"), TEXT("index_03_r"), TEXT("middle_01_r"), TEXT("middle_02_r"),
										 TEXT("middle_03_r"), TEXT("ring_01_r"), TEXT("ring_02_r"), TEXT("ring_03_r"), TEXT("pinky_01_r"),
										 TEXT("pinky_02_r"), TEXT("pinky_03_r"), TEXT("thumb_01_r"), TEXT("thumb_02_r"), TEXT("thumb_03_r")}};
	const auto& Ref = ArmsComp.GetSkeletalMeshAsset()->GetRefSkeleton();
	const auto& Fit = bRight ? DepotRearFit : DepotFrontFit;
	for(int32 Finger = 0; Finger < 5; ++Finger)
	{
		FTransform Before = FTransform::Identity;
		for(int32 Joint = 0; Joint < 3; ++Joint)
		{
			const int32 Index = 3 * Finger + Joint;
			const int32 Bone = ArmsComp.GetBoneIndex(Digits[bRight ? 1 : 0][Index]);
			if(!InOutBones.IsValidIndex(Bone))
			{
				break;
			}
			const int32 Parent = Ref.GetParentIndex(Bone);
			if(!InOutBones.IsValidIndex(Parent))
			{
				break;
			}
			FTransform Local = InOutBones[Bone].GetRelativeTransform(Joint == 0 ? InOutBones[Parent] : Before);
			Before = InOutBones[Bone];
			const float Blend = bRight && Finger == 0 ? FDepotStandard::TriggerWeight * Weight : Weight;
			const auto& Desired = bRight ? DepotFactoryFingers[Index] : DepotRVG.Fingers[Index];
			FQuat Rotation = FQuat::Slerp(Local.GetRotation(), Desired.GetNormalized(), Blend);
			if(Joint < 2)
			{
				Rotation *= FQuat::Slerp(FQuat::Identity, Fit.Joints[2 * Finger + Joint].GetNormalized(), Weight);
			}
			Local.SetRotation(Rotation.GetNormalized());
			InOutBones[Bone] = Local * InOutBones[Parent];
		}
	}
}
