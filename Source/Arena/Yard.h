 #pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Character.h"
#include "GameFramework/HUD.h"
#include "Yard.generated.h"

UCLASS()
class AYardMode : public AGameModeBase {
 GENERATED_BODY()
public:
 AYardMode();
 virtual void StartPlay() override;
};
UCLASS()
class AYardPlayer : public ACharacter {
 GENERATED_BODY()
public:
 AYardPlayer();
 virtual void Tick(float dt) override;
 struct Unit {
  int Team=0,HP=100,Lane=0;
  FVector Pos=FVector::ZeroVector;
  float Wait=0,Shield=0,Shot=0,Think=0;
  int Target=-1,Pose=-1;
  USkeletalMeshComponent* Model=nullptr;
  float Turn=0;
  TArray<AActor*> Parts;
 };
 TArray<Unit> Squad;
 int Points[2]={0,0};
 int Kills=0,Deaths=0,Ammo=30;
 float Fire=0,Reload=0,Hurt=0,Hit=0,Frag=0,Kick=0;
 bool Aim=false;
 float Zoom=0,Stride=0;
 UPROPERTY() TArray<TObjectPtr<class UAnimSequence>> Clips;
 void PoseUnit(Unit& U,int Pose);
 void SpawnUnit(int Id);
 void Damage(int Id,int Source,int Amount);
 void RunBots(float Dt);
 virtual void BeginPlay() override;
};
UCLASS()
class AYardHUD : public AHUD {
 GENERATED_BODY()
public:
 virtual void DrawHUD() override;
};

