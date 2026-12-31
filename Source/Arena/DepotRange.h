#pragma once
#include "Yard.h"
#include "Engine/StaticMeshActor.h"
#include "DepotRange.generated.h"

class ADepotAI;
class SWidget;
class SArmory;
class UDepotLoadout;

UENUM(BlueprintType)
enum class ERangeAction : uint8
{
	Refresh,
	Fire,
	Move,
	Supply
};

UCLASS()
class ARangeButton : public AStaticMeshActor
{
	GENERATED_BODY()
public:
	FVector LabelPoint() const
	{
		return GetActorLocation() + FVector(0, 0, CaptionHeight);
	}
	void PlaceSupply(const TArray<TObjectPtr<ARangeButton>>& TeamButtons);
	bool IsNearby(FVector Eye) const;
	double CaptionHit(FVector Eye, FVector Forward) const;
	void UpdateCaption(FVector Eye, bool Visible, bool Active, bool Enabled);

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Range", meta = (ClampMin = 0, ClampMax = 1))
	int32 Team = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Range")
	ERangeAction Action = ERangeAction::Refresh;
	UPROPERTY(EditAnywhere, Category = "Range", meta = (ClampMin = 50))
	float UseDistance = 380.f;

private:
	static double CaptionScale(double Distance);
	static TSharedRef<SWidget> MakeCaption(const FString& Title, const FString& State, FLinearColor Team, bool Active);

private:
	static const FVector2D CaptionPixels;
	static constexpr double CaptionHeight = 29.;
	UPROPERTY(Transient) TObjectPtr<class UWidgetComponent> CaptionComp;
	int32 LastStyle = INDEX_NONE;
};

UCLASS()
class ADepotRange : public AYardMode
{
	GENERATED_BODY()
public:
	void Activate(ARangeButton* Button, ADepotCharacter* Player = nullptr);
	virtual bool AllowsUnarmed() const override
	{
		return true;
	}
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual void StartPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	bool UpdateArmory(ADepotCharacter& Player, APlayerController& PC);
	bool IsArmoryOpen() const;
	inline static const FKey ArmoryKey = EKeys::Tab;
	virtual void Eliminate(ADepotCharacter* Victim, ADepotCharacter* Killer) override;
	virtual void Respawn(ADepotCharacter* Fighter) override;
	void HandleInput(ADepotCharacter& Player, const FHitResult& Hit, bool bSelect1, bool bSelect2, bool bSelect3, bool bInteract);
	void ControlBot(ADepotAI& Brain, ADepotCharacter& Bot, ADepotCharacter* Target);
	bool IsEnabled(const ARangeButton& Button) const;
	int32 Alive(int32 Team) const;
	bool IsSafe(const ADepotCharacter& Player) const;

public:
	// Legacy blueprint data; the test range player uses AYardMode::PlayerEquipment.
	UPROPERTY(EditDefaultsOnly, Category = "Range") TArray<TObjectPtr<UDepotLoadout>> Weapons;
	int32 Selected = 0;
	FString Feedback;
	double FeedbackUntil = 0;
	FString HitSummary;
	double HitUntil = 0, InspectedMeters = 0;
	UPROPERTY() TArray<TObjectPtr<ARangeButton>> Buttons;
	UPROPERTY() TObjectPtr<ARangeButton> Focus;
	TWeakObjectPtr<ADepotCharacter> Inspected;

private:
	void OpenArmory(ADepotCharacter& Player, APlayerController& PC);
	void StartTrial(ADepotCharacter& Player, APlayerController& PC);
#if WITH_EDITOR
	void TickArmoryTest(ADepotCharacter& Player, APlayerController& PC);
#endif
	void ResetTeam(int32 Team);
	void SetMotion(ADepotCharacter& Bot, bool Active);
	void Equip(ADepotCharacter& Player, int32 Index);

private:
	TSharedPtr<SArmory> Armory;
	bool bOpenOnStart = false;
#if WITH_EDITOR
	int32 ArmoryTestFrame = INDEX_NONE;
	int32 TrialPass = 0;
	int32 SceneCameras = 0;
	double TestDeadline = 0.;
#endif
	double SafeLine = 300;
	struct FStation
	{
		FTransform Home;
		TWeakObjectPtr<ADepotCharacter> Bot;
		int32 Team;
		int32 Direction = 1;
	};
	TArray<FStation> Stations;
	bool Fire[2] = {};
	bool Move[2] = {};
};
