#include "DepotBodyMesh.h"
#include "DepotCharacter.h"
#include "DepotMotion.h"
#include "Engine/SkeletalMesh.h"

// Swivel the elbow about the shoulder-to-wrist line. The wrist and grip stay fixed.
void UDepotBodyMesh::SettleElbow(TArray<FTransform>& InOutPose, const FReferenceSkeleton& Skeleton, int32 Shoulder, int32 Elbow, int32 Wrist,
								 FVector Pole, float Weight)
{
	if(!InOutPose.IsValidIndex(Shoulder) || !InOutPose.IsValidIndex(Elbow) || !InOutPose.IsValidIndex(Wrist))
	{
		return;
	}
	const FVector Origin = InOutPose[Shoulder].GetLocation();
	const FVector Axis = (InOutPose[Wrist].GetLocation() - Origin).GetSafeNormal();
	const FVector Arm = FVector::VectorPlaneProject(InOutPose[Elbow].GetLocation() - Origin, Axis);
	const FVector Target = FVector::VectorPlaneProject(Pole, Axis);
	if(Axis.IsNearlyZero() || Arm.SizeSquared() < 1 || Target.SizeSquared() < .01)
	{
		return;
	}
	const double Angle = FMath::Atan2(Axis.Dot(Arm.Cross(Target)), Arm.Dot(Target));
	const FQuat Swivel(Axis, FMath::Clamp(Angle, -1.85, 1.85) * Weight);
	TBitArray<TInlineAllocator<16>> Chain(false, InOutPose.Num());
	for(int32 I = Shoulder; I < InOutPose.Num(); ++I)
	{
		if(I == Wrist)
		{
			continue;
		}
		const int32 Parent = Skeleton.GetParentIndex(I);
		if(I != Shoulder && (Parent == INDEX_NONE || !Chain[Parent]))
		{
			continue;
		}
		Chain[I] = true;
		FTransform& Bone = InOutPose[I];
		Bone.SetLocation(Origin + Swivel.RotateVector(Bone.GetLocation() - Origin));
		Bone.SetRotation((Swivel * Bone.GetRotation()).GetNormalized());
	}
}

// The view mesh contains only the arms. Pose from the grip towards the shoulder,
// preserving animated fingers, wrist positions and the hand socket used for ADS.
void UDepotBodyMesh::PositionSleeve(TArray<FTransform>& InOutPose, const FReferenceSkeleton& Skeleton, int32 Upper, int32 Elbow, int32 Wrist,
									FVector Back, FVector Down)
{
	if(!InOutPose.IsValidIndex(Upper) || !InOutPose.IsValidIndex(Elbow) || !InOutPose.IsValidIndex(Wrist))
	{
		return;
	}
	const FVector Hand = InOutPose[Wrist].GetLocation();
	const FVector OldElbow = InOutPose[Elbow].GetLocation();
	const FVector Forearm = OldElbow - Hand;
	const FVector Arm = InOutPose[Upper].GetLocation() - OldElbow;
	const FQuat Bend = FQuat::FindBetweenNormals(Forearm.GetSafeNormal(), Down.GetSafeNormal());
	const FQuat Fold = FQuat::FindBetweenNormals(Arm.GetSafeNormal(), Back.GetSafeNormal());
	const FVector NewElbow = Hand + Bend.RotateVector(Forearm);
	TArray<uint8, TInlineAllocator<256>> Segment;
	Segment.SetNumZeroed(InOutPose.Num());
	for(int32 I = Upper; I < InOutPose.Num(); ++I)
	{
		if(I == Wrist)
		{
			continue;
		}
		int Parent = Skeleton.GetParentIndex(I);
		Segment[I] = I == Upper ? 1 : I == Elbow ? 2 : Parent >= 0 ? Segment[Parent] : 0;
		if(!Segment[I])
		{
			continue;
		}
		bool Lower = Segment[I] == 2;
		auto& Bone = InOutPose[I];
		FQuat Turn = Lower ? Bend : Fold;
		Bone.SetLocation(Lower ? Hand + Turn.RotateVector(Bone.GetLocation() - Hand) : NewElbow + Turn.RotateVector(Bone.GetLocation() - OldElbow));
		Bone.SetRotation((Turn * Bone.GetRotation()).GetNormalized());
	}
}

// Convert the existing cupped fore-end pose to a grip around a vertical handle.
// Work in rifle space so the same correction follows the first and third person
// animation. During a reload the correction stays off while the hand handles the
// magazine and blends back in over the final 20% so it lands on the handle,
// instead of snapping when Reload reaches zero.
void UDepotBodyMesh::HoldVertical(ADepotCharacter& Owner, TArray<FTransform>& InOutPose, const FReferenceSkeleton& Skel)
{
	if(!Owner.WeaponComp || !Owner.WeaponComp->Stats.Parts.Contains(TEXT("Vertical")))
	{
		return;
	}
	float Weight = 1.f;
	if(Owner.Reload > 0.f && Owner.WeaponComp->Stats.ReloadTime > 0.f)
	{
		const float Progress = FMath::Clamp(1.f - Owner.Reload / Owner.WeaponComp->Stats.ReloadTime, 0.f, 1.f);
		const float Return = FMath::Clamp((Progress - .8f) / .2f, 0.f, 1.f);
		Weight = Return * Return * (3.f - 2.f * Return);
	}
	if(Weight <= 0.f)
	{
		return;
	}
	TArray<FTransform> OriginalPose;
	if(Weight < 1.f)
	{
		OriginalPose = InOutPose;
	}
	auto Gun = Owner.ArmsComp == this ? Owner.FirstGunComp.Get() : Owner.WorldGunComp.Get();
	const FName Socket = Owner.Loadout->Grip;
	const int32 Right = GetBoneIndex(GetSocketBoneName(Socket));
	const int32 Left = GetBoneIndex(TEXT("hand_l")), Elbow = GetBoneIndex(TEXT("lowerarm_l"));
	if(!Gun || !InOutPose.IsValidIndex(Right) || !InOutPose.IsValidIndex(Left) || !InOutPose.IsValidIndex(Elbow))
	{
		return;
	}
	const FTransform Rifle = Gun->GetRelativeTransform() * GetSocketTransform(Socket, RTS_ParentBoneSpace) * InOutPose[Right];
	const FVector Palm = Rifle.TransformPosition({0, 36, 2});
	const FVector Target = Rifle.TransformPosition({.45, 31.6, Owner.WeaponComp->Stats.Marksman ? -.7 : -2.49});
	const FQuat Rotate(Rifle.GetUnitAxis(EAxis::X), FMath::DegreesToRadians(38.));
	const FVector OldWrist = InOutPose[Left].GetLocation();
	const FVector NewWrist = Target + Rotate.RotateVector(OldWrist - Palm);
	const FVector Hinge = InOutPose[Elbow].GetLocation();
	const FQuat Bend = FQuat::FindBetweenVectors(OldWrist - Hinge, NewWrist - Hinge);
	const double Stretch = (NewWrist - Hinge).Size() / FMath::Max(1., (OldWrist - Hinge).Size());
	TArray<uint8, TInlineAllocator<256>> Branch;
	Branch.SetNumZeroed(InOutPose.Num());
	for(int32 I = Elbow; I < InOutPose.Num(); I++)
	{
		const int32 Parent = Skel.GetParentIndex(I);
		Branch[I] = I == Elbow ? 1 : I == Left ? 2 : Parent >= 0 ? Branch[Parent] : 0;
		if(!Branch[I])
		{
			continue;
		}
		auto& Bone = InOutPose[I];
		const bool Hand = Branch[I] == 2;
		Bone.SetLocation(Hand ? Target + Rotate.RotateVector(Bone.GetLocation() - Palm)
							  : Hinge + Stretch * Bend.RotateVector(Bone.GetLocation() - Hinge));
		Bone.SetRotation(((Hand ? Rotate : Bend) * Bone.GetRotation()).GetNormalized());
	}
	if(Weight < 1.f)
	{
		for(int32 I = 0; I < InOutPose.Num(); ++I)
		{
			const FTransform& From = OriginalPose[I];
			const FTransform& To = InOutPose[I];
			InOutPose[I].SetLocation(FMath::Lerp(From.GetLocation(), To.GetLocation(), Weight));
			InOutPose[I].SetRotation(FQuat::Slerp(From.GetRotation(), To.GetRotation(), Weight));
			InOutPose[I].SetScale3D(FMath::Lerp(From.GetScale3D(), To.GetScale3D(), Weight));
		}
	}
}

void UDepotBodyMesh::FinalizeBoneTransform()
{
	auto Character = Cast<ADepotCharacter>(GetOwner());
	auto Asset = GetSkeletalMeshAsset();
	// Only touch freshly evaluated poses. Socket children update after the buffer swap.
	const bool View = Character && Character->ArmsComp == this;
	if(bNeedToFlipSpaceBaseBuffers && View && Asset && Character->MotionView)
	{
		Character->MotionView->ConstrainHands(*Character, GetEditableComponentSpaceTransforms());
	}
	else if(bNeedToFlipSpaceBaseBuffers && Character && Asset && Character->Loadout)
	{
		HoldVertical(*Character, GetEditableComponentSpaceTransforms(), Asset->GetRefSkeleton());
	}
	if(bNeedToFlipSpaceBaseBuffers && View && Asset && Character->Loadout && !Character->MotionView)
	{
		auto ToMesh = GetRelativeRotation().Quaternion().Inverse();
		auto& Pose = GetEditableComponentSpaceTransforms();
		const auto& Skel = Asset->GetRefSkeleton();
		const FVector Support = FMath::Lerp(FVector(-.68, -.37, -.64), FVector(-.62, -.04, -.82), Character->SightBlend());
		PositionSleeve(Pose, Skel, GetBoneIndex(TEXT("upperarm_l")), GetBoneIndex(TEXT("lowerarm_l")), GetBoneIndex(TEXT("hand_l")),
					   ToMesh.RotateVector({-1, -.1, -.45}), ToMesh.RotateVector(Support));
		PositionSleeve(Pose, Skel, GetBoneIndex(TEXT("upperarm_r")), GetBoneIndex(TEXT("lowerarm_r")), GetBoneIndex(TEXT("hand_r")),
					   ToMesh.RotateVector({-1, .25, -.5}), ToMesh.RotateVector({-.74, .37, -.55}));
	}
	if(!View && bNeedToFlipSpaceBaseBuffers && Character && Asset && Character->Loadout && Character->LowReady > 0)
	{
		const auto& Skeleton = Asset->GetRefSkeleton();
		const int32 Left = GetBoneIndex(TEXT("upperarm_l"));
		const int32 Right = GetBoneIndex(TEXT("upperarm_r"));
		auto& Pose = GetEditableComponentSpaceTransforms();
		if(Pose.IsValidIndex(Left) && Pose.IsValidIndex(Right))
		{
			const FVector Pivot = (Pose[Left].GetLocation() + Pose[Right].GetLocation()) * .5;
			const FVector Axis = GetComponentQuat().UnrotateVector(Character->GetActorRightVector());
			const float Degrees = Character->LowReady * Character->Loadout->BodyDropDegrees;
			const FQuat Drop(Axis, FMath::DegreesToRadians(Degrees));
			TBitArray<TInlineAllocator<16>> Arm(false, Pose.Num());
			for(int32 I = FMath::Min(Left, Right); I < Pose.Num(); ++I)
			{
				const int32 Parent = Skeleton.GetParentIndex(I);
				if(I != Left && I != Right && (Parent == INDEX_NONE || !Arm[Parent]))
				{
					continue;
				}
				Arm[I] = true;
				FTransform& Bone = Pose[I];
				Bone.SetLocation(Pivot + Drop.RotateVector(Bone.GetLocation() - Pivot));
				Bone.SetRotation((Drop * Bone.GetRotation()).GetNormalized());
			}
			const FVector Down = GetComponentQuat().UnrotateVector(FVector::DownVector);
			SettleElbow(Pose, Skeleton, Right, GetBoneIndex(TEXT("lowerarm_r")), GetBoneIndex(TEXT("hand_r")), Down + Axis * .65,
						Character->LowReady);
			SettleElbow(Pose, Skeleton, Left, GetBoneIndex(TEXT("lowerarm_l")), GetBoneIndex(TEXT("hand_l")), Down - Axis * .65, Character->LowReady);
		}
	}
	Super::FinalizeBoneTransform();
}
