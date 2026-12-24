#pragma once
#include "Yard.h"
#include "Engine/StaticMeshActor.h"
#include "DepotRange.generated.h"

class UDepotLoadout;
class ADepotAI;

UENUM(BlueprintType)
enum class ERangeAction : uint8 { Refresh, Fire, Move };

UCLASS()
class ARangeButton : public AStaticMeshActor {
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Range",meta=(ClampMin=0,ClampMax=1))
    int32 Team=0;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Range")
    ERangeAction Action=ERangeAction::Refresh;
    UPROPERTY(EditAnywhere,Category="Range",meta=(ClampMin=50))
    float UseDistance=380.f;
    FVector LabelPoint() const { return GetActorLocation()+FVector(0,0,29); }
    bool Nearby(FVector Eye) const;
    double CaptionHit(FVector Eye,FVector Forward) const;
    void UpdateCaption(FVector Eye,bool Visible,bool Active,bool Enabled);
private:
    UPROPERTY(Transient) TObjectPtr<class UWidgetComponent> Caption;
    int32 LastStyle=INDEX_NONE;
};

UCLASS()
class ADepotRange : public AYardMode {
    GENERATED_BODY()
public:
    UPROPERTY(EditDefaultsOnly,Category="Range") TArray<TObjectPtr<UDepotLoadout>> Weapons;
    UFUNCTION(BlueprintCallable,Category="Range") void Activate(ARangeButton* Button);
    virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
    virtual void StartPlay() override;
    virtual void Eliminate(ADepotCharacter* Victim,ADepotCharacter* Killer) override;
    virtual void Respawn(ADepotCharacter* Fighter) override;
    void HandleInput(ADepotCharacter& Player,const FHitResult& Hit,bool bReloadConfig,bool bSelect1,bool bSelect2,bool bSelect3,bool bInteract);
    void ControlBot(ADepotAI& Brain,ADepotCharacter& Bot,ADepotCharacter* Target);
    bool Enabled(const ARangeButton& Button) const;
    int32 Alive(int32 Team) const;
    bool Safe(const ADepotCharacter& Player) const;
    int32 Selected=0;
    FString Feedback;
    double FeedbackUntil=0;
    FString HitSummary;
    double HitUntil=0, InspectedMeters=0;
    UPROPERTY() TArray<TObjectPtr<ARangeButton>> Buttons;
    UPROPERTY() TObjectPtr<ARangeButton> Focus;
    TWeakObjectPtr<ADepotCharacter> Inspected;
private:
    double SafeLine=300;
    struct FStation {
        FTransform Home;
        TWeakObjectPtr<ADepotCharacter> Bot;
        int32 Team;
        int32 Direction=1;
    };
    TArray<FStation> Stations;
    bool Fire[2]={};
    bool Move[2]={};
    void ResetTeam(int32 Team);
    void SetMotion(ADepotCharacter& Bot,bool Active);
    void Equip(ADepotCharacter& Player,int32 Index);
};
