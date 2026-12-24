#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DepotWeapon.generated.h"

// Gameplay is per instance. No shared DataAsset is edited on equip or reload.
struct FDepotStats {
    FString Id;
    FString Name;
    bool Marksman=false;
    TSet<FName> EquippedParts;
    TSet<FName> Parts;
    bool Scoped() const { return EquippedParts.Contains(TEXT("optic-37")); }
    bool HasOptic() const { return Scoped() || EquippedParts.Contains(TEXT("optic-redDot")) || EquippedParts.Contains(TEXT("optic-scope")); }
    int32 Damage=0, HeadDamage=0, Magazine=0;
    double FalloffStart=0, FalloffEnd=0, Retention=0;
    int32 DamageAt(double Meters,bool Head) const;
    double Interval=0, ReloadTime=0, AdsTime=0;
    double Kick=0, AimKick=0, Yaw=0, Speed=0, AimSpeed=0;
    double AIInterval=0, Spread=0;
};

struct FDepotBalance {
    TMap<FString,FDepotStats> Weapons;
    TArray<FString> Range;
    FString Match, Bot;
    int32 MaxHealth=0;
    bool Read(const FString& Path);
    const FDepotStats* Find(int32 Slot,bool AI) const;
};

struct FDepotCadence {
    double Left=0;
    void Advance(double Dt){
        // Preserve overrun for a held trigger only. Idle time never banks shots.
        Left=Left>0 ? Left-Dt : 0;
    }
    bool Ready() const { return Left<=1.e-7; }
    void Fired(double Interval){ Left+=Interval; }
};

UCLASS()
class UDepotWeapon : public UActorComponent {
    GENERATED_BODY()
public:
    int32 Slot=INDEX_NONE;
    FDepotStats Stats;
    FDepotCadence Clock;
    void Configure(const FDepotBalance& Balance,bool AI);
};
