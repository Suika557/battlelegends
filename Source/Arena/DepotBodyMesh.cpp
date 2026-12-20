#include "DepotBodyMesh.h"
#include "DepotCharacter.h"
#include "Engine/SkeletalMesh.h"

namespace {
    // Swivel the elbow about the shoulder-to-wrist line. The wrist and grip stay fixed.
    void SettleElbow(TArray<FTransform>& Pose,const FReferenceSkeleton& Skeleton,
                     int32 Shoulder,int32 Elbow,int32 Wrist,FVector Pole,float Weight){
        if(!Pose.IsValidIndex(Shoulder) || !Pose.IsValidIndex(Elbow) || !Pose.IsValidIndex(Wrist)) return;
        const FVector Origin=Pose[Shoulder].GetLocation();
        const FVector Axis=(Pose[Wrist].GetLocation()-Origin).GetSafeNormal();
        const FVector Arm=FVector::VectorPlaneProject(Pose[Elbow].GetLocation()-Origin,Axis);
        const FVector Target=FVector::VectorPlaneProject(Pole,Axis);
        if(Axis.IsNearlyZero() || Arm.SizeSquared()<1 || Target.SizeSquared()<.01) return;
        const double Angle=FMath::Atan2(Axis.Dot(Arm.Cross(Target)),Arm.Dot(Target));
        const FQuat Swivel(Axis,FMath::Clamp(Angle,-1.85,1.85)*Weight);
        TBitArray<TInlineAllocator<16>> Chain(false,Pose.Num());
        for(int32 I=Shoulder;I<Pose.Num();++I){
            if(I==Wrist) continue;
            const int32 Parent=Skeleton.GetParentIndex(I);
            if(I!=Shoulder && (Parent==INDEX_NONE || !Chain[Parent])) continue;
            Chain[I]=true;
            FTransform& Bone=Pose[I];
            Bone.SetLocation(Origin+Swivel.RotateVector(Bone.GetLocation()-Origin));
            Bone.SetRotation((Swivel*Bone.GetRotation()).GetNormalized());
        }
    }
}

// The view mesh contains only the arms. Pose from the grip towards the shoulder,
// preserving animated fingers, wrist positions and the hand socket used for ADS.
static void PositionSleeve(TArray<FTransform>& Pose,const FReferenceSkeleton& Skeleton,
                           int32 Upper,int32 Elbow,int32 Wrist,FVector Back,FVector Down){
    if(!Pose.IsValidIndex(Upper) || !Pose.IsValidIndex(Elbow) || !Pose.IsValidIndex(Wrist)) return;
    const FVector Hand=Pose[Wrist].GetLocation();
    const FVector OldElbow=Pose[Elbow].GetLocation();
    const FVector Forearm=OldElbow-Hand;
    const FVector Arm=Pose[Upper].GetLocation()-OldElbow;
    const FQuat Bend=FQuat::FindBetweenNormals(Forearm.GetSafeNormal(),Down.GetSafeNormal());
    const FQuat Fold=FQuat::FindBetweenNormals(Arm.GetSafeNormal(),Back.GetSafeNormal());
    const FVector NewElbow=Hand+Bend.RotateVector(Forearm);
    TArray<uint8,TInlineAllocator<256>> Segment;
    Segment.SetNumZeroed(Pose.Num());
    for(int32 I=Upper;I<Pose.Num();++I){
        if(I==Wrist) continue;
        int Parent=Skeleton.GetParentIndex(I);
        Segment[I]=I==Upper?1:I==Elbow?2:Parent>=0?Segment[Parent]:0;
        if(!Segment[I]) continue;
        bool Lower=Segment[I]==2;
        auto& Bone=Pose[I];
        FQuat Turn=Lower?Bend:Fold;
        Bone.SetLocation(Lower?Hand+Turn.RotateVector(Bone.GetLocation()-Hand):
                               NewElbow+Turn.RotateVector(Bone.GetLocation()-OldElbow));
        Bone.SetRotation((Turn*Bone.GetRotation()).GetNormalized());
    }
}

// Convert the existing cupped fore-end pose to a grip around a vertical handle.
// Work in rifle space so the same correction follows the first and third person
// animation. The reload clip must be free to reach for the magazine.
static void HoldVertical(UDepotBodyMesh& Body,ADepotCharacter& Owner,TArray<FTransform>& Pose,const FReferenceSkeleton& Skel){
    if(!Owner.Weapon || Owner.Reload>0 || !Owner.Weapon->Stats.Parts.Contains(TEXT("Vertical"))) return;
    auto Gun=Owner.Arms==&Body?Owner.FirstGun.Get():Owner.WorldGun.Get();
    const FName Socket=Owner.Loadout->Grip;
    const int32 Right=Body.GetBoneIndex(Body.GetSocketBoneName(Socket));
    const int32 Left=Body.GetBoneIndex(TEXT("hand_l")),Elbow=Body.GetBoneIndex(TEXT("lowerarm_l"));
    if(!Gun || !Pose.IsValidIndex(Right) || !Pose.IsValidIndex(Left) || !Pose.IsValidIndex(Elbow)) return;
    const FTransform Rifle=Gun->GetRelativeTransform()*Body.GetSocketTransform(Socket,RTS_ParentBoneSpace)*Pose[Right];
    const FVector Palm=Rifle.TransformPosition({0,36,2});
    const FVector Target=Rifle.TransformPosition({.45,31.6,Owner.Weapon->Stats.Marksman?-.7:-2.49});
    const FQuat Rotate(Rifle.GetUnitAxis(EAxis::X),FMath::DegreesToRadians(38.));
    const FVector OldWrist=Pose[Left].GetLocation();
    const FVector NewWrist=Target+Rotate.RotateVector(OldWrist-Palm);
    const FVector Hinge=Pose[Elbow].GetLocation();
    const FQuat Bend=FQuat::FindBetweenVectors(OldWrist-Hinge,NewWrist-Hinge);
    const double Stretch=(NewWrist-Hinge).Size()/FMath::Max(1.,(OldWrist-Hinge).Size());
    TArray<uint8,TInlineAllocator<256>> Branch;
    Branch.SetNumZeroed(Pose.Num());
    for(int32 I=Elbow;I<Pose.Num();I++){
        const int32 Parent=Skel.GetParentIndex(I);
        Branch[I]=I==Elbow?1:I==Left?2:Parent>=0?Branch[Parent]:0;
        if(!Branch[I]) continue;
        auto& Bone=Pose[I];
        const bool Hand=Branch[I]==2;
        Bone.SetLocation(Hand?Target+Rotate.RotateVector(Bone.GetLocation()-Palm):
                              Hinge+Stretch*Bend.RotateVector(Bone.GetLocation()-Hinge));
        Bone.SetRotation(((Hand?Rotate:Bend)*Bone.GetRotation()).GetNormalized());
    }
}

void UDepotBodyMesh::FinalizeBoneTransform(){
    auto Character=Cast<ADepotCharacter>(GetOwner());
    auto Asset=GetSkeletalMeshAsset();
    // Only touch freshly evaluated poses. Socket children update after the buffer swap.
    const bool View=Character && Character->Arms==this;
    if(bNeedToFlipSpaceBaseBuffers && Character && Asset && Character->Loadout)
        HoldVertical(*this,*Character,GetEditableComponentSpaceTransforms(),Asset->GetRefSkeleton());
    if(bNeedToFlipSpaceBaseBuffers && View && Asset && Character->Loadout){
        auto ToMesh=GetRelativeRotation().Quaternion().Inverse();
        auto& Pose=GetEditableComponentSpaceTransforms();
        const auto& Skel=Asset->GetRefSkeleton();
        const FVector Support=FMath::Lerp(FVector(-.68,-.37,-.64),FVector(-.62,-.04,-.82),Character->SightBlend());
        PositionSleeve(Pose,Skel,GetBoneIndex(TEXT("upperarm_l")),GetBoneIndex(TEXT("lowerarm_l")),
            GetBoneIndex(TEXT("hand_l")),ToMesh.RotateVector({-1,-.1,-.45}),ToMesh.RotateVector(Support));
        PositionSleeve(Pose,Skel,GetBoneIndex(TEXT("upperarm_r")),GetBoneIndex(TEXT("lowerarm_r")),
            GetBoneIndex(TEXT("hand_r")),ToMesh.RotateVector({-1,.25,-.5}),ToMesh.RotateVector({-.74,.37,-.55}));
    }
    if(!View && bNeedToFlipSpaceBaseBuffers && Character && Asset && Character->Loadout && Character->LowReady>0){
        const auto& Skeleton=Asset->GetRefSkeleton();
        const int32 Left=GetBoneIndex(TEXT("upperarm_l"));
        const int32 Right=GetBoneIndex(TEXT("upperarm_r"));
        auto& Pose=GetEditableComponentSpaceTransforms();
        if(Pose.IsValidIndex(Left) && Pose.IsValidIndex(Right)){
            const FVector Pivot=(Pose[Left].GetLocation()+Pose[Right].GetLocation())*.5;
            const FVector Axis=GetComponentQuat().UnrotateVector(Character->GetActorRightVector());
            const float Degrees=Character->LowReady*Character->Loadout->BodyDropDegrees;
            const FQuat Drop(Axis,FMath::DegreesToRadians(Degrees));
            TBitArray<TInlineAllocator<16>> Arm(false,Pose.Num());
            for(int32 I=FMath::Min(Left,Right);I<Pose.Num();++I){
                const int32 Parent=Skeleton.GetParentIndex(I);
                if(I!=Left && I!=Right && (Parent==INDEX_NONE || !Arm[Parent])) continue;
                Arm[I]=true;
                FTransform& Bone=Pose[I];
                Bone.SetLocation(Pivot+Drop.RotateVector(Bone.GetLocation()-Pivot));
                Bone.SetRotation((Drop*Bone.GetRotation()).GetNormalized());
            }
            const FVector Down=GetComponentQuat().UnrotateVector(FVector::DownVector);
            SettleElbow(Pose,Skeleton,Right,GetBoneIndex(TEXT("lowerarm_r")),GetBoneIndex(TEXT("hand_r")),
                        Down+Axis*.65,Character->LowReady);
            SettleElbow(Pose,Skeleton,Left,GetBoneIndex(TEXT("lowerarm_l")),GetBoneIndex(TEXT("hand_l")),
                        Down-Axis*.65,Character->LowReady);
        }
    }
    Super::FinalizeBoneTransform();
}
