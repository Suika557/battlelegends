#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DepotWeapon.generated.h"

class UDepotLoadout;

// Gameplay is per instance. No shared DataAsset is edited on equip or reload.
struct FDepotStats {
    FString Name;
    bool Marksman=false;
    TSet<FName> Parts;
    bool Scoped() const { return Parts.Contains(TEXT("Zoom37")); }
    int32 Damage=36, HeadDamage=110, Magazine=30;
    double FalloffStart=15, FalloffEnd=45, Retention=100;
    int32 DamageAt(double Meters,bool Head) const;
    double Interval=.095, ReloadTime=1.65, AdsTime=.205;
    double Kick=.38, AimKick=.21, Yaw=0, Speed=380, AimSpeed=225;
    double AIInterval=.32, Spread=2.2;
};

struct FDepotBalance {
    TMap<FString,FDepotStats> Weapons;
    TArray<FString> Range;
    FString Match, Bot;
    int32 MaxHealth=100;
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
    void Configure(const UDepotLoadout& Data,const FDepotBalance& Balance,bool AI);
};
