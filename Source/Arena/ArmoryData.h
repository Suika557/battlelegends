#pragma once

#include "CoreMinimal.h"
#include "DepotWeapon.h"

class AYardMode;

struct FArmoryPart
{
	FString Id;
	FString Name;
	FString Slot;
};

class FArmoryData
{
public:
	bool Load(const FString& BalancePath, const AYardMode* Mode);
	bool Import(const FDepotStats* Equipped);
	bool SelectGun(const FString& Id);
	bool SetPart(const FString& Slot, const FString& Id);
	TArray<FString> OpenSlots() const;
	bool CanFit(const FArmoryPart& Part) const;
	bool Reset();
	bool Save();
	bool Restore();
	bool HasSaved() const;

public:
	TArray<FString> Guns;
	TMap<FString, FString> Names;
	TArray<FArmoryPart> Parts;
	TMap<FString, FString> Selected;
	FDepotStats Stats;
	FDepotStats Factory;

private:
	bool Apply(const FString& Id, const TMap<FString, FString>& Selection);
	FString PresetPath() const;

private:
	FDepotWeaponSource Source;
	FString Instance = TEXT("armory-0");
	TMap<FString, TMap<FString, FString>> Drafts;
};
