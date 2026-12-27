#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/HUD.h"
#include "DepotWeapon.h"
#include "Yard.generated.h"

class ADepotCharacter;
class UDepotLoadout;
class UDepotLoadoutCatalog;

UCLASS()
class ADepotStart : public APlayerStart
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Depot", meta = (ClampMin = 0, ClampMax = 1))
	int32 Team = 0;
};

UCLASS()
class ADepotScore : public APlayerState
{
	GENERATED_BODY()
public:
	UPROPERTY(BlueprintReadOnly, Category = "Depot") int32 Team = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Depot") int32 Kills = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Depot") int32 Deaths = 0;
};

UCLASS()
class ADepotMatch : public AGameStateBase
{
	GENERATED_BODY()
public:
	bool IsFinished() const
	{
		return Blue >= Goal || Red >= Goal;
	}

public:
	UPROPERTY(BlueprintReadOnly, Category = "Depot") int32 Blue = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Depot") int32 Red = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Depot") int32 Goal = 100;
};

UCLASS()
class AYardMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AYardMode();
	bool IsBalanceFatal() const
	{
		return bBalanceFatal;
	}
	virtual void InitGame(const FString& Map, const FString& Options, FString& Error) override;
	UDepotLoadout* ResolveLoadout(const FDepotStats& Stats) const;
	UDepotLoadout* ResolveUnarmedLoadout() const;
	const FDepotStats* FindPlayerStats(int32 Slot) const;
	const FDepotStats* FindPlayerStatsByInstance(const FString& Instance) const;
	int32 ResolvePlayerSlot(int32 Requested) const;
	virtual bool AllowsUnarmed() const
	{
		return false;
	}
	bool IsMatchEntryBlocked() const
	{
		return !AllowsUnarmed() && PlayerEquipment.IsEmpty();
	}
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual void StartPlay() override;
	virtual void Eliminate(ADepotCharacter* Victim, ADepotCharacter* Killer);
	virtual void Respawn(ADepotCharacter* Fighter);
	ADepotCharacter* AddBot(int32 Team, const FTransform& Spawn);
	ADepotStart* PickStart(int32 Team, bool Advance);

public:
	// Studio balance drives AI bots and shared rules; player weapon stats come from PlayerEquipment.
	FDepotBalance Balance;
	FDepotEquipment PlayerEquipment;
	FString BalanceNotice;
	double BalanceNoticeUntil = 0;
	UPROPERTY(EditDefaultsOnly, Category = "Rules", meta = (ClampMin = 1, ClampMax = 16)) int32 TeamSize = 5;
	UPROPERTY(EditDefaultsOnly, Category = "Rules", meta = (ClampMin = 1)) int32 KillLimit = 100;
	UPROPERTY(EditDefaultsOnly, Category = "Rules", meta = (ClampMin = 0.1)) float RespawnSeconds = 2.5f;
	UPROPERTY(EditDefaultsOnly, Category = "Rules") TSubclassOf<ADepotCharacter> BotClass;
	UPROPERTY(EditDefaultsOnly, Category = "Depot") TObjectPtr<UDepotLoadoutCatalog> LoadoutCatalog;
	UPROPERTY() TArray<TObjectPtr<ADepotCharacter>> Fighters;

private:
	FString FactoryBalancePath() const;
	FString PersonalBalancePath() const;
	FString PlayerEquipmentPath() const;
	void LoadStartupBalance();
	void LoadPlayerEquipment();

private:
	bool bBalanceFatal = false;
	int32 NextStart[2] = {0, 0};
};

UCLASS()
class AYardHUD : public AHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;
	void DrawRange(class ADepotRange& Range, ADepotCharacter& Player);

private:
	void DrawHitMarker(const ADepotCharacter& Player, float AimX, float AimY);
	void DrawFatalLine(const FString& Text, float CenterY, float Scale, FLinearColor Color);
	void DrawCenteredText(const FString& Text, float CenterX, float CenterY, float Scale, FLinearColor Color);
	void DrawRangeText(const FString& Text, float CenterX, float CenterY, float Size, FLinearColor Color);
	void DrawRangePanel(float CenterX, float CenterY, float Width, float Height, FLinearColor Edge);
};
