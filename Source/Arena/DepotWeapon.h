#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DepotAim.h"
#include "DepotWeapon.generated.h"

// Gameplay is per instance. No shared DataAsset is edited on equip or reload.
struct FDepotStats
{
public:
	bool IsAdvanced() const
	{
		return Marksman && EquippedParts.Contains(TEXT("body-advanced-sks"));
	}
	bool IsWood() const
	{
		return Marksman && !IsAdvanced();
	}
	bool IsBoxMagazine() const
	{
		return Id == TEXT("m249") && EquippedParts.Contains(TEXT("mag-m249"));
	}
	bool IsBolt() const
	{
		return Id == TEXT("awm");
	}
	bool IsSingleFire() const
	{
		return Marksman || IsBolt();
	}
	bool HasFixedScope() const
	{
		return EquippedParts.Contains(TEXT("optic-8x"));
	}
	bool IsScoped() const
	{
		return HasFixedScope() || EquippedParts.Contains(TEXT("optic-37"));
	}
	bool HasOptic() const
	{
		return IsScoped() || EquippedParts.Contains(TEXT("optic-redDot")) || EquippedParts.Contains(TEXT("optic-scope"));
	}
	int32 DamageAt(double Meters, bool Head) const;

public:
	FString Id;
	FString Name;
	FString Instance;
	bool Marksman = false;
	TSet<FName> EquippedParts;
	TSet<FName> Parts;
	int32 Damage = 0, HeadDamage = 0, Magazine = 0, Reserve = 0;
	double FalloffFirst = 0, FalloffSecond = 0;
	double RetentionNear = 0, RetentionMid = 0, RetentionFar = 0;
	double Interval = 0, ReloadTime = 0, AdsTime = 0;
	double RunToFireDelay = 0;
	double Kick = 0, AimKick = 0, Yaw = 0, Speed = 0, AimSpeed = 0;
	double AIInterval = 0, Spread = 0;
	double HipSpreadBase = 0, HipSpreadPerShot = 0, HipSpreadMax = 0;
	double HipSpreadRecoveryDelay = 0, HipSpreadRecoverySpeed = 0;
	double BreathTime = 20;
};

struct FDepotWeaponSource
{
public:
	bool Read(const FString& Path);
	bool Resolve(const FString& Id, const TMap<FString, FString>& Selection, FDepotStats& OutStats) const;
	bool CanFit(const FDepotStats& Stats, const FString& Slot, const FString& Id) const;

public:
	TSharedPtr<class FJsonObject> Root;
	TArray<FString> Slots;

private:
	TSharedPtr<class FDepotBalanceParser> Parser;
};

struct FDepotBalance
{
public:
	bool Read(const FString& Path);
	const FDepotStats* Find(int32 Slot, bool AI) const;

public:
	FDepotAimCatalog AimCatalog;
	TMap<FString, FDepotStats> Weapons;
	TArray<FString> Range;
	FString Match, Bot;
	int32 MaxHealth = 0;
	double HipSpreadStanding = 1, HipSpreadMoving = 1.25, HipSpreadCrouchStill = .8;
	double HipSpreadCrouchMoving = 1, HipSpreadSlide = 1.5, HipSpreadAir = 2;
};

struct FDepotEquipmentSlot
{
public:
	bool IsValid() const
	{
		return !Stats.Id.IsEmpty();
	}

public:
	FDepotStats Stats;
};

struct FDepotEquipment
{
public:
	static bool SupportsWeapon(const FString& Id);
	bool Read(const FString& Path);
	bool IsEmpty() const;
	int32 FirstSlot() const;
	const FDepotStats* Find(int32 Slot) const;
	const FDepotStats* FindByInstance(const FString& Instance) const;

public:
	FDepotEquipmentSlot Slots[2];
};

struct FDepotCadence
{
public:
	void Advance(double Dt)
	{
		// Preserve overrun for a held trigger only. Idle time never banks shots.
		Left = Left > 0 ? Left - Dt : 0;
	}
	bool IsReady() const
	{
		return Left <= 1.e-7;
	}
	void Fired(double Interval)
	{
		Left += Interval;
	}

public:
	double Left = 0;
};

UCLASS()
class UDepotWeapon : public UActorComponent
{
	GENERATED_BODY()
public:
	void Configure(const FDepotBalance& Balance, bool AI);
	void ConfigureStats(const FDepotStats* Entry);

public:
	int32 Slot = INDEX_NONE;
	FDepotStats Stats;
	FDepotCadence Clock;
};
