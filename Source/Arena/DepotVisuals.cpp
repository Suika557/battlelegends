#include "DepotCharacter.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

void ADepotCharacter::SetupMeshes(){
    if(GetMesh()->GetSkeletalMeshAsset()) return;
    GetMesh()->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    GetMesh()->SetSkeletalMesh(Team()?Loadout->RedBody:Loadout->BlueBody);
    auto Attach=[this](USkeletalMeshComponent* Gun, USkeletalMeshComponent* Body){
        Gun->SetSkeletalMesh(Loadout->Rifle);
        Gun->AttachToComponent(Body,FAttachmentTransformRules::SnapToTargetNotIncludingScale,Loadout->Grip);
        Gun->SetRelativeTransform(Loadout->GripOffset);
    };
    Attach(WorldGun,GetMesh());
    if(IsPlayerControlled()){
        Arms->SetSkeletalMesh(Loadout->FirstPerson);
        if(!Loadout->HideBone.IsNone()) Arms->HideBoneByName(Loadout->HideBone,PBO_None);
        Attach(FirstGun,Arms);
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
                Body->PlayAnimation(Selected,Pose!=3);
                Body->SetPlayRate(Pose==3?Selected->GetPlayLength()/Loadout->ReloadTime:1.f);
            }
        }
    }
    if(!IsPlayerControlled()) return;
    Zoom=FMath::FInterpTo(Zoom,Aim?1.f:0.f,Dt,14);
    Eyes->SetFieldOfView(94-28*Zoom);
    CameraDrop=FMath::FInterpTo(CameraDrop,bIsCrouched?30.f:0.f,Dt,16);
    Eyes->SetRelativeLocation({0,0,65.-CameraDrop});
    Stride+=Dt*Speed*.026f;
    float Bob=FMath::Min(Speed/400.f,1.f)*(1-Zoom);
    float Punch=FMath::Max(0.f,Cooldown)/Loadout->Interval;
    float Swap=Reload>0?FMath::Sin(PI*Reload/Loadout->ReloadTime):0;
    FVector Offset=FMath::Lerp(Loadout->HipOffset,Loadout->AimOffset,Zoom);
    Offset+=FVector(-Punch*3+Swap*12,-Swap*21+Bob*sin(Stride),Bob*cos(Stride*2));
    float Lower=FMath::Clamp((Speed-400.f)/250.f,0.f,1.f)*(1-Zoom);
    Offset.Z-=Lower*3;
    const FQuat Hold=FRotator(Punch*2,-90+Zoom*2,Bob*sin(Stride)*2+Lower*3).Quaternion();
    // Rotate both hands and their attached rifle around the camera, not the mesh root at the feet.
    const FQuat Drop=FRotator(-Loadout->ViewDropDegrees*LowReady,0,0).Quaternion();
    Arms->SetRelativeLocationAndRotation(Drop.RotateVector(Offset),Drop*Hold);
}
