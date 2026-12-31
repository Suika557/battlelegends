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
class ADepotGunfire;
class UDecalComponent;
class UMaterialInterface;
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

USTRUCT()
struct FDepotImpactStyle
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<UMaterialInterface> Material;
	UPROPERTY() FVector2D DiameterCm = FVector2D::ZeroVector;
};

UCLASS()
class AYardMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AYardMode();
	virtual void BeginPlay() override;
	void ShowBulletHole(const FHitResult& Hit);
	void PlayGunfire(const ADepotCharacter& Shooter, const FHitResult& Shot);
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
	FString LoadedBalancePath;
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
	FName FindImpactSurface(const UPrimitiveComponent& HitComp) const;

private:
	static constexpr int32 MaxBulletHoles = 192;
	static constexpr float HoleLifetime = 45.f, HoleFade = 3.f;
	static constexpr double HoleDepth = .45;
	static constexpr double FloorPaintThickness = 3.;
	static constexpr double PanelDepthRatio = .3;
	static constexpr double PanelAspectLimit = 1.5;
	static constexpr float WoodRollVariation = 9.f;
	inline static const FName ConcreteTag{TEXT("Impact.Concrete")};
	inline static const FName MetalTag{TEXT("Impact.Metal")};
	inline static const FName WoodTag{TEXT("Impact.Wood")};
	UPROPERTY(Transient) TObjectPtr<ADepotGunfire> Gunfire;
	UPROPERTY() TMap<FName, FDepotImpactStyle> ImpactStyles;
	TArray<TWeakObjectPtr<UDecalComponent>> BulletHoles;
	int32 NextHole = 0;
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
