#include "DepotCharacter.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

void ADepotCharacter::MountRifle(USkeletalMeshComponent* Gun,USkeletalMeshComponent* Body){
    TArray<USceneComponent*> Parts;
    Gun->GetChildrenComponents(false,Parts);
    for(auto Part:Parts)
        if(Part->ComponentHasTag(TEXT("DepotOptic"))) Part->DestroyComponent();
    Gun->SetSkeletalMesh(Loadout->Rifle);
    Gun->SetMaterial(0,Loadout->RifleFinish);
    Gun->AttachToComponent(Body,FAttachmentTransformRules::SnapToTargetNotIncludingScale,Loadout->Grip);
    Gun->SetRelativeTransform(Loadout->GripOffset);
    if(Loadout->OpenSight)
        Gun->SetRelativeRotation(Loadout->GripOffset.GetRotation()*Loadout->SupportAdjustment.Quaternion());
    MountSight(Gun);
}

// Training loadouts share the player's arm skeleton. Keep the same pawn and health.
void ADepotCharacter::EquipRifle(UDepotLoadout* NewGun){
    if(!NewGun || !NewGun->Rifle || !IsPlayerControlled()) return;
    Loadout=NewGun;
    MountRifle(FirstGun,Arms);
    MountRifle(WorldGun,GetMesh());
    ConfigureWeapon();
}

void ADepotCharacter::SetupMeshes(){
    if(GetMesh()->GetSkeletalMeshAsset()) return;
    GetMesh()->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    GetMesh()->SetSkeletalMesh(Team()?Loadout->RedBody:Loadout->BlueBody);
    MountRifle(WorldGun,GetMesh());
    if(IsPlayerControlled()){
        Arms->SetSkeletalMesh(Loadout->FirstPerson);
        Arms->SetForcedLOD(1);
        if(!Loadout->HideBone.IsNone()) Arms->HideBoneByName(Loadout->HideBone,PBO_None);
        for(int32 I=0;I<Arms->GetNumMaterials();++I)
            if(auto Dye=Arms->CreateDynamicMaterialInstance(I))
                Dye->SetVectorParameterValue(TEXT("Paint Tint"),FLinearColor(.026f,.035f,.04f));

        MountRifle(FirstGun,Arms);
        Arms->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
        Arms->RegisterOnBoneTransformsFinalizedDelegate(
            FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this,&ADepotCharacter::AlignViewModel));
    }
    for(int32 I=0;I<GetMesh()->GetNumMaterials();I++){
        if(auto Dye=GetMesh()->CreateDynamicMaterialInstance(I)){
            Dye->SetVectorParameterValue(TEXT("Paint Tint"),I%2?FLinearColor(.045f,.055f,.065f):
                Team()?FLinearColor(.55f,.085f,.025f):FLinearColor(.035f,.21f,.52f));
        }
    }
}

void ADepotCharacter::Visuals(float Dt){
    float Speed=GetVelocity().Size2D();
    int32 Pose=Reload>0?3:Speed<30?0:Speed>410?2:1;
    if(Pose!=LastPose){
        LastPose=Pose;
        UAnimSequence* Clip[]={Loadout->Idle,Loadout->Walk,Loadout->Run,Loadout->ReloadClip};
        if(Clip[Pose]){
            for(auto Body:{GetMesh(),Arms.Get()}){
                if(!Body->GetSkeletalMeshAsset()) continue;
                // Full-body locomotion swings the rifle outside the first-person camera.
                auto Selected=(Body==Arms.Get() && Pose!=3)?Loadout->Idle.Get():Clip[Pose];
                if(!Selected) continue;
                if(Body==Arms.Get()){
                    const int32 ArmPose=Pose==3?3:0;
                    if(ArmPose==LastArmPose) continue;
                    LastArmPose=ArmPose;
                }
                Body->PlayAnimation(Selected,Pose!=3);
                Body->SetPlayRate(Pose==3?Selected->GetPlayLength()/Weapon->Stats.ReloadTime:1.f);
            }
        }
    }
    if(!IsPlayerControlled()) return;
    AimTime=FMath::FInterpConstantTo(AimTime,Aim && Reload<=0?1.f:0.f,Dt,float(1./Weapon->Stats.AdsTime));
    Zoom=FMath::SmoothStep(0.f,1.f,AimTime);
    Eyes->SetFieldOfView(94-28*Zoom);
    CameraDrop=FMath::FInterpTo(CameraDrop,bIsCrouched?30.f:0.f,Dt,16);
    Eyes->SetRelativeLocation({0,0,65.-CameraDrop});
    Stride+=Dt*Speed*.026f;
    float Bob=FMath::Min(Speed/400.f,1.f)*(1-Zoom);
    float Punch=FMath::Max(0.,Weapon->Clock.Left)/Weapon->Stats.Interval;
    float Swap=Reload>0?FMath::Sin(PI*Reload/Weapon->Stats.ReloadTime):0;
    float Sprint=FMath::Clamp((Speed-400.f)/250.f,0.f,1.f)*(1-Zoom);
    FVector Window=FMath::Lerp(Loadout->HipWindow,FVector(Loadout->SightDistance,0,0),Zoom);
    Window.X/=FMath::Tan(FMath::DegreesToRadians(Eyes->FieldOfView*.5));
    Window+=FVector(-Punch*1.5,.55*Bob*sin(Stride),.44*Bob*cos(Stride*2)-Sprint*3);
    FRotator Tilt=Loadout->HipAngles*(1-Zoom);
    Tilt.Roll+=Bob*sin(Stride)*1.25+Sprint*3;
    Tilt.Pitch+=Punch*(1-Zoom);
    const FQuat Drop=FRotator(-Loadout->ViewDropDegrees*LowReady,0,0).Quaternion();
    const FQuat Rotation=Drop*Tilt.Quaternion()*FRotator(0,-90,0).Quaternion();
    SightPose=FTransform(Rotation,Drop.RotateVector(Window)-Rotation.RotateVector(Loadout->SightCenter));

    // A reload must follow the hands freely rather than stabilizing the sight.
    FVector Offset=FMath::Lerp(Loadout->HipOffset,Loadout->AimOffset,Zoom);
    Offset+=FVector(-Punch*3+Swap*12,-Swap*21+Bob*sin(Stride),Bob*cos(Stride*2)-Sprint*3);
    ReloadPose=FTransform(Drop*FRotator(Punch*2,-90+Zoom*2,Bob*sin(Stride)*2+Sprint*3).Quaternion(),
                          Drop.RotateVector(Offset));
    ReloadBlend=FMath::Clamp(Swap*4.f,0.f,1.f);
    AlignViewModel();
}

void ADepotCharacter::AlignViewModel(){
    if(!Loadout || !IsPlayerControlled() || !Arms->GetSkeletalMeshAsset()) return;

    // Solve the camera-relative arm transform from the evaluated hand grip, keeping the
    // weapon attached throughout the transition. No change to the camera or shot ray.
    const FTransform Grip=FirstGun->GetRelativeTransform()*Arms->GetSocketTransform(Loadout->Grip,RTS_Component);
    FTransform Target=SightPose;
    if(ReloadBlend>0) Target.Blend(SightPose,Grip*ReloadPose,ReloadBlend);
    FTransform Pose=Loadout->OpenSight && ReloadBlend<1.f?Grip.Inverse()*Target:ReloadPose;
    // Scale the complete assembly around the camera so sleeves, rifle and sight share depth.
    constexpr double K=.24;
    Pose.SetTranslation(Pose.GetTranslation()*K);
    Pose.SetScale3D(FVector(K));
    Arms->SetRelativeTransform(Pose);
}
