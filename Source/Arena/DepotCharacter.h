#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Engine/DataAsset.h"
#include "DepotCharacter.generated.h"

class UCameraComponent;
class UAnimSequence;
class USkeletalMesh;

UCLASS(BlueprintType)
class UDepotLoadout : public UDataAsset {
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Model") TObjectPtr<USkeletalMesh> FirstPerson;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Model") TObjectPtr<USkeletalMesh> BlueBody;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Model") TObjectPtr<USkeletalMesh> RedBody;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Model") TObjectPtr<USkeletalMesh> Rifle;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Model") FName Grip="HandGrip_R";
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Model") FName HideBone="neck_01";

    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Model") FTransform GripOffset=FTransform(FRotator(-5,-6,0));
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Model") FVector HipOffset={1,-4,-166};
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Model") FVector AimOffset={1,-13,-162};
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Animation") TObjectPtr<UAnimSequence> Idle;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Animation") TObjectPtr<UAnimSequence> Walk;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Animation") TObjectPtr<UAnimSequence> Run;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Animation") TObjectPtr<UAnimSequence> ReloadClip;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Weapon",meta=(ClampMin=1)) int32 Magazine=30;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Weapon",meta=(ClampMin=1)) int32 Damage=36;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Weapon",meta=(ClampMin=1)) int32 HeadDamage=110;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Weapon",meta=(ClampMin=0.03)) float Interval=.095f;
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Weapon",meta=(ClampMin=0.1)) float ReloadTime=1.65f;
};

UCLASS()
class ADepotCharacter : public ACharacter {
    GENERATED_BODY()
public:
    ADepotCharacter();
    virtual void Tick(float Dt) override;
    void Deploy(const FTransform& Spawn);
    void FireAt(FVector Start,FVector Direction,float Spread);
    void Fall();
    void Visuals(float Dt);
    void InputFrame(float Dt);
    void StartSlide();
    int32 Team() const;
    UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category="Depot") TObjectPtr<UDepotLoadout> Loadout;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Depot") TObjectPtr<UCameraComponent> Eyes;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Depot") TObjectPtr<USkeletalMeshComponent> Arms;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Depot") TObjectPtr<USkeletalMeshComponent> FirstGun;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Depot") TObjectPtr<USkeletalMeshComponent> WorldGun;
    UPROPERTY(EditDefaultsOnly,Category="Movement",meta=(ClampMin=100)) float SprintSpeed=650;
    UPROPERTY(EditDefaultsOnly,Category="Movement",meta=(ClampMin=0.1)) float SlideDuration=.58f;
    UPROPERTY(EditDefaultsOnly,Category="Movement",meta=(ClampMin=100)) float SlideSpeed=850;
    UPROPERTY(BlueprintReadOnly,Category="Depot") int32 HP=0;
    UPROPERTY(BlueprintReadOnly,Category="Depot") int32 Ammo=0;
    UPROPERTY(BlueprintReadOnly,Category="Depot") float Reload=0;
    UPROPERTY(BlueprintReadOnly,Category="Depot") float Slide=0;
    UPROPERTY(BlueprintReadOnly,Category="Depot") bool Aim=false;
    float Wait=0,Shield=0,Hurt=0,Hit=0,Frag=0,Kick=0;
private:
    FTimerHandle RespawnTimer;
    float Cooldown=0,Zoom=0,Stride=0,SlideLock=0,CameraDrop=0;
    FVector SlideDir=FVector::ZeroVector;
    int32 LastPose=-1;
    void SetupMeshes();
    void ReloadWeapon();
    void ResumeWalking();
};
