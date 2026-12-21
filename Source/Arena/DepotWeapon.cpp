#include "DepotWeapon.h"
#include "DepotCharacter.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"

namespace {
struct FField { const TCHAR* Id; double Min,Max; bool Whole=false; };
// Same wire units as Studio. Percentages are additive. Round once, after stacking.
constexpr FField Fields[]={
    {TEXT("damage"),1,500,true},{TEXT("head"),1,1000,true},{TEXT("mag"),1,300,true},
    {TEXT("interval"),35,2000},{TEXT("reload"),100,10000},{TEXT("ads"),50,2000},
    {TEXT("kick"),0,10},{TEXT("aimKick"),0,10},{TEXT("yaw"),0,5},
    {TEXT("speed"),100,650},{TEXT("aimSpeed"),50,500},
    {TEXT("aiInterval"),50,3000},{TEXT("spread"),0,20},
    {TEXT("falloffStart"),0,89.9},{TEXT("falloffEnd"),.1,90},{TEXT("retention"),1,100}
};
using FObject=TSharedPtr<FJsonObject>;
struct FPart { FString Slot; FObject Mods; FString Visual; };
const TMap<FString,FString> Fit={
    {TEXT("Advanced"),TEXT("body")},{TEXT("Long"),TEXT("barrel")},
    {TEXT("Vertical"),TEXT("grip")},{TEXT("Flash"),TEXT("muzzle")},
    {TEXT("Tactical"),TEXT("stock")},{TEXT("Zoom37"),TEXT("optic")}
};

bool Identity(const FObject& Obj,FString& Id,FString& Name){
    if(!Obj || !Obj->TryGetStringField(TEXT("id"),Id) || Id.IsEmpty() || Id.Len()>48 ||
       !Obj->TryGetStringField(TEXT("name"),Name) || Name.TrimStartAndEnd().IsEmpty() || Name.Len()>24) return false;
    for(auto C:Id) if(!(FChar::IsAlnum(C) || C=='_' || C=='-') || C>127) return false;
    return true;
}

bool Parse(const FObject& Root,FDepotBalance& Out){
    const TArray<TSharedPtr<FJsonValue>> *Parts,*Guns,*Slots;
    double Version;
    if(!Root || !Root->TryGetNumberField(TEXT("version"),Version) || Version!=1 ||
       !Root->TryGetArrayField(TEXT("parts"),Parts) || Parts->Num()>256 ||
       !Root->TryGetArrayField(TEXT("weapons"),Guns) || Guns->Num()>128 ||
       !Root->TryGetArrayField(TEXT("range"),Slots) || Slots->Num()!=3 ||
       !Root->TryGetStringField(TEXT("match"),Out.Match) || !Root->TryGetStringField(TEXT("bot"),Out.Bot)) return false;
    if(Root->HasField(TEXT("maxHealth"))){
        double HP;
        if(!Root->HasTypedField<EJson::Number>(TEXT("maxHealth")) ||
           !Root->TryGetNumberField(TEXT("maxHealth"),HP) || !FMath::IsFinite(HP) ||
           HP<1 || HP>1000 || FMath::RoundToDouble(HP)!=HP) return false;
        Out.MaxHealth=int32(HP);
    }
    TMap<FString,FPart> Catalog;
    for(auto& Value:*Parts){
        if(Value->Type!=EJson::Object) return false;
        auto Part=Value->AsObject();
        FString Id,Name,Slot;
        const FObject* Mods;
        if(!Identity(Part,Id,Name) || Catalog.Contains(Id) || !Part->TryGetStringField(TEXT("slot"),Slot) ||
           !(Slot=="body" || Slot=="muzzle" || Slot=="barrel" || Slot=="grip" || Slot=="stock" || Slot=="mag" || Slot=="optic") ||
           !Part->TryGetObjectField(TEXT("mods"),Mods)) return false;
        for(auto& Pair:(*Mods)->Values){
            bool Known=false;
            for(auto& Field:Fields) if(Pair.Key==Field.Id) Known=true;
            if(!Known || Pair.Value->Type!=EJson::Number) return false;
            const double P=Pair.Value->AsNumber();
            if(!FMath::IsFinite(P) || P< -95 || P>300) return false;
        }
        FString Visual;
        if(Part->HasField(TEXT("visual")) && !Part->TryGetStringField(TEXT("visual"),Visual)) return false;
        if(!Visual.IsEmpty() && Fit.FindRef(Visual)!=Slot) return false;
        Catalog.Add(Id,FPart{Slot,*Mods,Visual});
    }
    for(auto& Value:*Guns){
        if(Value->Type!=EJson::Object) return false;
        auto Gun=Value->AsObject();
        FDepotStats S;
        FString Id;
        const FObject* Base;
        const TArray<TSharedPtr<FJsonValue>>* Equipped;
        if(!Identity(Gun,Id,S.Name) || Out.Weapons.Contains(Id) || !Gun->TryGetObjectField(TEXT("base"),Base) ||
           !Gun->TryGetArrayField(TEXT("equipped"),Equipped)) return false;
        // Version 1 profiles predating distance tuning omit the entire trio.
        if((*Base)->Values.Num()==UE_ARRAY_COUNT(Fields)-3 && !(*Base)->HasField(TEXT("falloffStart")) &&
           !(*Base)->HasField(TEXT("falloffEnd")) && !(*Base)->HasField(TEXT("retention"))){
            (*Base)->SetNumberField(TEXT("falloffStart"),S.FalloffStart);
            (*Base)->SetNumberField(TEXT("falloffEnd"),S.FalloffEnd);
            (*Base)->SetNumberField(TEXT("retention"),S.Retention);
        }
        if((*Base)->Values.Num()!=UE_ARRAY_COUNT(Fields)) return false;
        FString Model;
        if(Gun->HasField(TEXT("model")) && (!Gun->TryGetStringField(TEXT("model"),Model) ||
           (Model!="sks" && Model!="rifle"))) return false;
        S.Marksman=Model=="sks";
        TSet<FString> Used;
        TArray<FObject> Mods;
        for(auto& Item:*Equipped){
            FString Key;
            if(!Item->TryGetString(Key)) return false;
            const auto Part=Catalog.Find(Key);
            if(!Part || Used.Contains(Part->Slot)) return false;
            if(!S.Marksman && (Part->Slot=="body" || Part->Visual=="Long")) return false;
            if(!Part->Visual.IsEmpty()) S.Parts.Add(FName(*Part->Visual));
            Used.Add(Part->Slot);
            Mods.Add(Part->Mods);
        }
        double V[UE_ARRAY_COUNT(Fields)];
        int32 I=0;
        for(auto& Field:Fields){
            double Raw,Sum=0;
            if(!(*Base)->HasTypedField<EJson::Number>(Field.Id) || !(*Base)->TryGetNumberField(Field.Id,Raw) ||
               !FMath::IsFinite(Raw) || Raw<Field.Min || Raw>Field.Max ||
               (Field.Whole && FMath::RoundToDouble(Raw)!=Raw)) return false;
            for(auto& M:Mods){
                double Percent;
                if(M->TryGetNumberField(Field.Id,Percent)) Sum+=Percent;
            }
            double Result=Raw*(1.+Sum*.01);
            Result=FMath::FloorToDouble(Result*(Field.Whole?1.:1000.)+.500000001)/(Field.Whole?1.:1000.);
            if(Result<Field.Min || Result>Field.Max) return false;
            V[I++]=Result;
        }
        S.Damage=int32(V[0]); S.HeadDamage=int32(V[1]); S.Magazine=int32(V[2]);
        S.Interval=V[3]*.001; S.ReloadTime=V[4]*.001; S.AdsTime=V[5]*.001;
        S.Kick=V[6]; S.AimKick=V[7]; S.Yaw=V[8]; S.Speed=V[9]; S.AimSpeed=V[10];
        S.AIInterval=V[11]*.001; S.Spread=V[12];
        S.FalloffStart=V[13]; S.FalloffEnd=V[14]; S.Retention=V[15];
        if(S.FalloffStart>=S.FalloffEnd ||
           (*Base)->GetNumberField(TEXT("falloffStart"))>=(*Base)->GetNumberField(TEXT("falloffEnd"))) return false;
        Out.Weapons.Add(Id,S);
    }
    for(auto& V:*Slots){
        FString Id;
        if(!V->TryGetString(Id) || !Out.Weapons.Contains(Id)) return false;
        Out.Range.Add(Id);
    }
    return Out.Weapons.Contains(Out.Match) && Out.Weapons.Contains(Out.Bot);
}
}

int32 FDepotStats::DamageAt(double Meters,bool Head) const {
    // Match the decimetres shown on the range HUD and selected in Studio.
    Meters=FMath::FloorToDouble(Meters*10.+.500000001)*.1;
    const double T=FMath::Clamp((Meters-FalloffStart)/(FalloffEnd-FalloffStart),0.,1.);
    const double Scale=1.-T*(1.-Retention*.01);
    return FMath::Max(1,FMath::FloorToInt32((Head?HeadDamage:Damage)*Scale+.500000001));
}

bool FDepotBalance::Read(const FString& Path){
    FString Json;
    FObject Root;
    FDepotBalance Next;
    if(IFileManager::Get().FileSize(*Path)>1024*1024 ||
       !FFileHelper::LoadFileToString(Json,*Path) ||
       !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),Root) || !Parse(Root,Next)) return false;
    *this=MoveTemp(Next);
    return true;
}

const FDepotStats* FDepotBalance::Find(int32 Slot,bool AI) const {
    return Weapons.Find(AI?Bot:Range.IsValidIndex(Slot)?Range[Slot]:Match);
}

void UDepotWeapon::Configure(const UDepotLoadout& Data,const FDepotBalance& Balance,bool AI){
    Clock={};
    if(auto Entry=Balance.Find(Slot,AI)){
        Stats=*Entry;
        return;
    }
    Stats={};
    Stats.Marksman=Data.Marksman;
    Stats.Name=Data.Marksman?TEXT("SKS 射手步枪"):Slot==2?TEXT("重型"):TEXT("标准");
    if(Data.Marksman){
        Stats.Parts={TEXT("Advanced"),TEXT("Long"),TEXT("Vertical"),TEXT("Tactical"),TEXT("Flash"),TEXT("Zoom37")};
        Stats.Kick=.86; Stats.AimKick=.48; Stats.Yaw=.14;
        Stats.Speed=360; Stats.AimSpeed=190; Stats.AIInterval=.4; Stats.Spread=1.421;
    }
    Stats.Damage=Data.Damage;
    Stats.HeadDamage=Data.HeadDamage;
    Stats.Magazine=Data.Magazine;
    Stats.Interval=Data.Interval;
    Stats.ReloadTime=Data.ReloadTime;
    Stats.AdsTime=Data.RaiseToAimSeconds;
}
