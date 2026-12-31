#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DepotGunfire.generated.h"

class ADepotCharacter;
class UProceduralMeshComponent;
struct FMinimalViewInfo;

struct FDepotShotBatch
{
	void AddQuad(const FVector& Center, const FVector& Across, const FVector& Up, double Mode, double Gain, double EndScale = 1.);
	void Upload(UProceduralMeshComponent& MeshComp, int32 Index);

	TArray<FVector> Positions;
	TArray<FVector2D> UVs;
	TArray<FVector2D> Controls;
	int32 Used = 0;
	int32 Allocated = 0;
	int32 Previous = 0;
};

UCLASS(Transient, NotBlueprintable)
class ADepotGunfire : public AActor
{
	GENERATED_BODY()

public:
	ADepotGunfire();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	void Queue(const ADepotCharacter& Shooter, const FHitResult& Shot);

private:
	struct FPending
	{
		TWeakObjectPtr<const ADepotCharacter> Actor;
		FVector Start;
		FVector Target;
		FName Weapon;
	};
	struct FStyle
	{
		double Flash, Vapor;
	};
	struct FPulse
	{
		TWeakObjectPtr<const ADepotCharacter> Shooter;
		FName Weapon;
		FVector Tip, Target, Direction;
		FStyle Strength;
		double Scale, Seed, Flight, Distance;
		double Age = 0.;
	};
	FVector VisibleMuzzle(const ADepotCharacter& Shooter, const FMinimalViewInfo& Camera) const;
	void Launch(const FPending& Pending, const FMinimalViewInfo& Camera);
	void DrawPulse(const FPulse& Pulse, const FMinimalViewInfo& Camera, double Step);

private:
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> MeshComp;
	TArray<FPending> PendingShots;
	TArray<FPulse> Pulses;
	FDepotShotBatch Light;
	FDepotShotBatch Vapor;
	uint32 Serial = 0;

	const TMap<FName, FStyle> Styles = {
		{TEXT("muzzle-comp"), {1.42, 1.28}},
		{TEXT("muzzle-flash"), {.28, .70}},
		{TEXT("muzzle-suppressor"), {0., 0.}}
	};
	static constexpr double StreakSpeed = 61000.;
	static constexpr double StreakLength = 590.;
	static constexpr double BeamWidth = .0036;
	static constexpr double MaxHalfWidth = 5.2;
	static constexpr double FlashTime = .038;
	static constexpr double VaporTime = .26;
	static constexpr double MinimumTravel = 45.;
	static constexpr double MinimumFlight = .048;
	static constexpr double TipGlow = 2.;
	static constexpr double Flame = 1.;
	static constexpr double Tracer = 0.;
};