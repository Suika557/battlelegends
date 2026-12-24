#include "DepotWeapon.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

class FDepotBalanceParser
{
	struct FFieldRule
	{
		FString Id;
		double Min = 0, Max = 0;
		bool Whole = false;
	};
	struct FLimits
	{
		int32 MaxParts = 0, MaxWeapons = 0, MinWeapons = 0, RangeCount = 0;
		int32 MaxIdLength = 0, MaxNameLength = 0, MinHealth = 0, MaxHealth = 0;
		double MinModPercent = 0, MaxModPercent = 0;
		int64 MaxFileBytes = 0;
		int32 LegacyHealth = 0;
		double LegacyFalloffStart = 0, LegacyFalloffEnd = 0, LegacyRetention = 0;
	};
	struct FSchema
	{
		TArray<FFieldRule> Fields;
		TMap<FString, FFieldRule> RulesById;
		TSet<FString> Slots;
		TMap<FString, FString> VisualSlots;
		TMap<FString, FString> PreviewSlots;
		FLimits Limits;
	};
	using FObject = TSharedPtr<FJsonObject>;
	struct FPart
	{
		FString Slot;
		FObject Mods;
		FString Visual;
	};

	static bool ReadNumber(const FObject& Obj, const TCHAR* Key, double& OutValue)
	{
		// UE's TryGetNumber coerces numeric strings; match Studio's strict JSON number type.
		return Obj && Obj->HasTypedField<EJson::Number>(Key) && Obj->TryGetNumberField(Key, OutValue) && FMath::IsFinite(OutValue);
	}

	static bool ReadNumber(const FObject& Obj, const FString& Key, double& OutValue)
	{
		return Obj && Obj->HasTypedField<EJson::Number>(Key) && Obj->TryGetNumberField(Key, OutValue) && FMath::IsFinite(OutValue);
	}

	static bool ReadInteger(const FObject& Obj, const TCHAR* Key, int32& OutValue)
	{
		double Raw;
		if(!ReadNumber(Obj, Key, Raw) || FMath::RoundToDouble(Raw) != Raw)
		{
			return false;
		}
		OutValue = int32(Raw);
		return true;
	}

	static bool ReadFileBytes(const FObject& Obj, const TCHAR* Key, int64& OutValue)
	{
		double Raw;
		if(!ReadNumber(Obj, Key, Raw) || FMath::RoundToDouble(Raw) != Raw)
		{
			return false;
		}
		OutValue = int64(Raw);
		return true;
	}

	static bool ReadFile(const FString& Path, FObject& OutJson)
	{
		FString Json;
		return FFileHelper::LoadFileToString(Json, *Path) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), OutJson) &&
			   OutJson.IsValid();
	}

	static bool ReadSchema(FSchema& OutSchema)
	{
		FObject Root;
		if(!ReadFile(FPaths::ProjectDir() / TEXT("Studio/weapon_schema.generated.json"), Root))
		{
			return false;
		}
		double SchemaVersion;
		if(!ReadNumber(Root, TEXT("schemaVersion"), SchemaVersion) || SchemaVersion != 1)
		{
			return false;
		}
		const FObject *FieldsPtr = nullptr, *VisualsPtr = nullptr, *PreviewsPtr = nullptr, *LimitsPtr = nullptr;
		const TArray<TSharedPtr<FJsonValue>>* SlotValues = nullptr;
		if(!Root->TryGetObjectField(TEXT("fields"), FieldsPtr) || !Root->TryGetArrayField(TEXT("slots"), SlotValues) ||
		   !Root->TryGetObjectField(TEXT("visuals"), VisualsPtr) || !Root->TryGetObjectField(TEXT("previews"), PreviewsPtr) ||
		   !Root->TryGetObjectField(TEXT("limits"), LimitsPtr))
		{
			return false;
		}
		const FObject& Fields = *FieldsPtr;
		for(auto& Pair : Fields->Values)
		{
			if(Pair.Value->Type != EJson::Object)
			{
				return false;
			}
			const FObject& RuleObj = Pair.Value->AsObject();
			FFieldRule Rule;
			bool Whole;
			Rule.Id = FString(Pair.Key);
			if(Rule.Id.IsEmpty() || !ReadNumber(RuleObj, TEXT("min"), Rule.Min) || !ReadNumber(RuleObj, TEXT("max"), Rule.Max) ||
			   Rule.Min > Rule.Max || !RuleObj->TryGetBoolField(TEXT("whole"), Whole) || OutSchema.RulesById.Contains(Rule.Id))
			{
				return false;
			}
			Rule.Whole = Whole;
			OutSchema.Fields.Add(Rule);
			OutSchema.RulesById.Add(Rule.Id, Rule);
		}
		if(OutSchema.Fields.IsEmpty())
		{
			return false;
		}
		for(auto& Value : *SlotValues)
		{
			FString Slot;
			if(!Value->TryGetString(Slot) || Slot.IsEmpty() || OutSchema.Slots.Contains(Slot))
			{
				return false;
			}
			OutSchema.Slots.Add(Slot);
		}
		if(OutSchema.Slots.IsEmpty())
		{
			return false;
		}
		const FObject& Visuals = *VisualsPtr;
		for(auto& Pair : Visuals->Values)
		{
			FString Slot;
			if(!Pair.Value->TryGetString(Slot) || !OutSchema.Slots.Contains(Slot))
			{
				return false;
			}
			OutSchema.VisualSlots.Add(FString(Pair.Key), Slot);
		}
		const FObject& Previews = *PreviewsPtr;
		for(auto& Pair : Previews->Values)
		{
			FString Slot;
			if(!Pair.Value->TryGetString(Slot) || !OutSchema.Slots.Contains(Slot))
			{
				return false;
			}
			OutSchema.PreviewSlots.Add(FString(Pair.Key), Slot);
		}
		const FObject& LimitObj = *LimitsPtr;
		FLimits& Limits = OutSchema.Limits;
		if(!ReadInteger(LimitObj, TEXT("maxParts"), Limits.MaxParts) || !ReadInteger(LimitObj, TEXT("maxWeapons"), Limits.MaxWeapons) ||
		   !ReadInteger(LimitObj, TEXT("minWeapons"), Limits.MinWeapons) || !ReadInteger(LimitObj, TEXT("rangeCount"), Limits.RangeCount) ||
		   !ReadInteger(LimitObj, TEXT("maxIdLength"), Limits.MaxIdLength) || !ReadInteger(LimitObj, TEXT("maxNameLength"), Limits.MaxNameLength) ||
		   !ReadNumber(LimitObj, TEXT("minModPercent"), Limits.MinModPercent) || !ReadNumber(LimitObj, TEXT("maxModPercent"), Limits.MaxModPercent) ||
		   !ReadInteger(LimitObj, TEXT("minHealth"), Limits.MinHealth) || !ReadInteger(LimitObj, TEXT("maxHealth"), Limits.MaxHealth) ||
		   !ReadFileBytes(LimitObj, TEXT("maxFileBytes"), Limits.MaxFileBytes) || !ReadInteger(LimitObj, TEXT("legacyHealth"), Limits.LegacyHealth) ||
		   !ReadNumber(LimitObj, TEXT("legacyFalloffStart"), Limits.LegacyFalloffStart) ||
		   !ReadNumber(LimitObj, TEXT("legacyFalloffEnd"), Limits.LegacyFalloffEnd) ||
		   !ReadNumber(LimitObj, TEXT("legacyRetention"), Limits.LegacyRetention))
		{
			return false;
		}
		if(Limits.MaxParts <= 0 || Limits.MaxWeapons <= 0 || Limits.MinWeapons <= 0 || Limits.RangeCount <= 0 || Limits.MaxIdLength <= 0 ||
		   Limits.MaxNameLength <= 0 || Limits.MinModPercent >= Limits.MaxModPercent || Limits.MinHealth <= 0 ||
		   Limits.MinHealth > Limits.MaxHealth || Limits.MaxFileBytes <= 0 || Limits.LegacyHealth <= 0 ||
		   Limits.LegacyFalloffStart >= Limits.LegacyFalloffEnd)
		{
			return false;
		}
		return true;
	}

	static bool Identity(const FObject& Obj, const FSchema& Schema, FString& OutId, FString& OutName)
	{
		if(!Obj || !Obj->TryGetStringField(TEXT("id"), OutId) || OutId.IsEmpty() || OutId.Len() > Schema.Limits.MaxIdLength ||
		   !Obj->TryGetStringField(TEXT("name"), OutName) || OutName.TrimStartAndEnd().IsEmpty() || OutName.Len() > Schema.Limits.MaxNameLength)
		{
			return false;
		}
		for(auto C : OutId)
		{
			if(!(FChar::IsAlnum(C) || C == '_' || C == '-') || C > 127)
			{
				return false;
			}
		}
		return true;
	}

	static bool Parse(const FObject& Root, const FSchema& Schema, FDepotBalance& OutBalance)
	{
		double Version;
		const TArray<TSharedPtr<FJsonValue>>*Parts = nullptr, *Guns = nullptr, *Ranges = nullptr;
		if(!Root || !ReadNumber(Root, TEXT("version"), Version) || (Version != 1 && Version != 2) || !Root->TryGetArrayField(TEXT("parts"), Parts) ||
		   !Root->TryGetArrayField(TEXT("weapons"), Guns) || !Root->TryGetArrayField(TEXT("range"), Ranges) ||
		   !Root->TryGetStringField(TEXT("match"), OutBalance.Match) || !Root->TryGetStringField(TEXT("bot"), OutBalance.Bot))
		{
			return false;
		}
		if(Version == 1)
		{
			const bool HasStudioParts = Root->HasField(TEXT("studioParts"));
			const bool HasStudioWeapons = Root->HasField(TEXT("studioWeapons"));
			if(HasStudioWeapons && !HasStudioParts)
			{
				return false;
			}
			if(HasStudioParts)
			{
				const TArray<TSharedPtr<FJsonValue>>* StudioParts = nullptr;
				if(!Root->TryGetArrayField(TEXT("studioParts"), StudioParts))
				{
					return false;
				}
				Parts = StudioParts;
				if(HasStudioWeapons)
				{
					const TArray<TSharedPtr<FJsonValue>>* StudioWeapons = nullptr;
					if(!Root->TryGetArrayField(TEXT("studioWeapons"), StudioWeapons))
					{
						return false;
					}
					Guns = StudioWeapons;
				}
			}
		}
		else if(Root->HasField(TEXT("studioParts")) || Root->HasField(TEXT("studioWeapons")))
		{
			return false;
		}
		if(Parts->Num() > Schema.Limits.MaxParts || Guns->Num() > Schema.Limits.MaxWeapons || Guns->Num() < Schema.Limits.MinWeapons ||
		   Ranges->Num() != Schema.Limits.RangeCount)
		{
			return false;
		}
		if(Root->HasField(TEXT("maxHealth")))
		{
			double HP;
			if(!Root->HasTypedField<EJson::Number>(TEXT("maxHealth")) || !Root->TryGetNumberField(TEXT("maxHealth"), HP) || !FMath::IsFinite(HP) ||
			   HP < Schema.Limits.MinHealth || HP > Schema.Limits.MaxHealth || FMath::RoundToDouble(HP) != HP)
			{
				return false;
			}
			OutBalance.MaxHealth = int32(HP);
		}
		else if(Version == 1)
		{
			OutBalance.MaxHealth = Schema.Limits.LegacyHealth;
		}
		else
		{
			return false;
		}
		const TCHAR* RequiredFields[] = {TEXT("damage"), TEXT("head"),		   TEXT("mag"),		   TEXT("interval"),
										 TEXT("reload"), TEXT("ads"),		   TEXT("kick"),	   TEXT("aimKick"),
										 TEXT("yaw"),	 TEXT("speed"),		   TEXT("aimSpeed"),   TEXT("aiInterval"),
										 TEXT("spread"), TEXT("falloffStart"), TEXT("falloffEnd"), TEXT("retention")};
		if(Schema.Fields.Num() != UE_ARRAY_COUNT(RequiredFields))
		{
			return false;
		}
		for(auto Id : RequiredFields)
		{
			if(!Schema.RulesById.Contains(Id))
			{
				return false;
			}
		}
		TMap<FString, FPart> Catalog;
		for(auto& Value : *Parts)
		{
			if(Value->Type != EJson::Object)
			{
				return false;
			}
			const FObject& Part = Value->AsObject();
			FString Id, Name, Slot, Visual, Preview;
			const FObject* Mods = nullptr;
			if(!Identity(Part, Schema, Id, Name) || Catalog.Contains(Id) || !Part->TryGetStringField(TEXT("slot"), Slot) ||
			   !Schema.Slots.Contains(Slot) || !Part->TryGetObjectField(TEXT("mods"), Mods))
			{
				return false;
			}
			for(auto& Pair : (*Mods)->Values)
			{
				const FFieldRule* Rule = Schema.RulesById.Find(FString(Pair.Key));
				double Percent;
				if(!Rule || Pair.Value->Type != EJson::Number || !ReadNumber(*Mods, FString(Pair.Key), Percent) ||
				   Percent < Schema.Limits.MinModPercent || Percent > Schema.Limits.MaxModPercent)
				{
					return false;
				}
			}
			if(Part->HasField(TEXT("visual")) && !Part->TryGetStringField(TEXT("visual"), Visual))
			{
				return false;
			}
			if(Part->HasField(TEXT("preview")) && !Part->TryGetStringField(TEXT("preview"), Preview))
			{
				return false;
			}
			if(!Visual.IsEmpty() && Schema.VisualSlots.FindRef(Visual) != Slot)
			{
				return false;
			}
			if(Part->HasField(TEXT("preview")))
			{
				if(Preview.IsEmpty() || !Visual.IsEmpty() || Schema.PreviewSlots.FindRef(Preview) != Slot)
				{
					return false;
				}
			}
			if(Slot == TEXT("body") && Visual != TEXT("Advanced"))
			{
				return false;
			}
			Catalog.Add(Id, FPart{Slot, *Mods, Visual});
		}
		for(auto& Value : *Guns)
		{
			if(Value->Type != EJson::Object)
			{
				return false;
			}
			const FObject& Gun = Value->AsObject();
			FString Id, Model;
			const FObject* Base = nullptr;
			const TArray<TSharedPtr<FJsonValue>>* Equipped = nullptr;
			FDepotStats S;
			if(!Identity(Gun, Schema, Id, S.Name) || OutBalance.Weapons.Contains(Id) || !Gun->TryGetObjectField(TEXT("base"), Base) ||
			   !Gun->TryGetArrayField(TEXT("equipped"), Equipped))
			{
				return false;
			}
			S.Id = Id;
			if(Gun->HasField(TEXT("model")) && (!Gun->TryGetStringField(TEXT("model"), Model) || (Model != TEXT("sks") && Model != TEXT("rifle"))))
			{
				return false;
			}
			S.Marksman = Model == TEXT("sks");
			if(((Id == TEXT("standard") || Id == TEXT("heavy")) && S.Marksman) || (Id == TEXT("sks") && !S.Marksman))
			{
				return false;
			}
			FObject EffectiveBase = MakeShared<FJsonObject>();
			EffectiveBase->Values = (*Base)->Values;
			if(Version == 1 && EffectiveBase->Values.Num() == Schema.Fields.Num() - 3 && !EffectiveBase->HasField(TEXT("falloffStart")) &&
			   !EffectiveBase->HasField(TEXT("falloffEnd")) && !EffectiveBase->HasField(TEXT("retention")))
			{
				EffectiveBase->SetNumberField(TEXT("falloffStart"), Schema.Limits.LegacyFalloffStart);
				EffectiveBase->SetNumberField(TEXT("falloffEnd"), Schema.Limits.LegacyFalloffEnd);
				EffectiveBase->SetNumberField(TEXT("retention"), Schema.Limits.LegacyRetention);
			}
			if(EffectiveBase->Values.Num() != Schema.Fields.Num())
			{
				return false;
			}
			TSet<FString> Used;
			TArray<FObject> Mods;
			bool Advanced = false, LockedPart = false;
			for(auto& Item : *Equipped)
			{
				FString Key;
				if(!Item->TryGetString(Key))
				{
					return false;
				}
				const FPart* Part = Catalog.Find(Key);
				if(!Part || Used.Contains(Part->Slot))
				{
					return false;
				}
				S.EquippedParts.Add(FName(*Key));
				if(!S.Marksman && (Part->Slot == TEXT("body") || Part->Visual == TEXT("Long")))
				{
					return false;
				}
				if(!Part->Visual.IsEmpty())
				{
					S.Parts.Add(FName(*Part->Visual));
				}
				if(Part->Slot == TEXT("body") && Part->Visual == TEXT("Advanced"))
				{
					Advanced = true;
				}
				if(Part->Slot != TEXT("body") && Part->Slot != TEXT("muzzle") && Part->Slot != TEXT("optic"))
				{
					LockedPart = true;
				}
				Used.Add(Part->Slot);
				Mods.Add(Part->Mods);
			}
			if(S.Marksman && !Advanced && LockedPart)
			{
				return false;
			}
			TMap<FString, double> Values;
			for(auto& Rule : Schema.Fields)
			{
				double Raw, Sum = 0;
				if(!EffectiveBase->HasTypedField<EJson::Number>(Rule.Id) || !ReadNumber(EffectiveBase, Rule.Id, Raw))
				{
					return false;
				}
				if(Raw < Rule.Min || Raw > Rule.Max || (Rule.Whole && FMath::RoundToDouble(Raw) != Raw))
				{
					return false;
				}
				for(auto& ModsEntry : Mods)
				{
					double Percent;
					if(ModsEntry->TryGetNumberField(Rule.Id, Percent))
					{
						Sum += Percent;
					}
				}
				double Result = Raw * (1. + Sum * .01);
				Result = FMath::FloorToDouble(Result * (Rule.Whole ? 1. : 1000.) + .500000001) / (Rule.Whole ? 1. : 1000.);
				if(Result < Rule.Min || Result > Rule.Max)
				{
					return false;
				}
				Values.Add(Rule.Id, Result);
			}
			const double FalloffStart = Values.FindChecked(TEXT("falloffStart"));
			const double FalloffEnd = Values.FindChecked(TEXT("falloffEnd"));
			if(FalloffStart >= FalloffEnd || EffectiveBase->GetNumberField(TEXT("falloffStart")) >= EffectiveBase->GetNumberField(TEXT("falloffEnd")))
			{
				return false;
			}
			S.Damage = int32(Values.FindChecked(TEXT("damage")));
			S.HeadDamage = int32(Values.FindChecked(TEXT("head")));
			S.Magazine = int32(Values.FindChecked(TEXT("mag")));
			S.Interval = Values.FindChecked(TEXT("interval")) * .001;
			S.ReloadTime = Values.FindChecked(TEXT("reload")) * .001;
			S.AdsTime = Values.FindChecked(TEXT("ads")) * .001;
			S.Kick = Values.FindChecked(TEXT("kick"));
			S.AimKick = Values.FindChecked(TEXT("aimKick"));
			S.Yaw = Values.FindChecked(TEXT("yaw"));
			S.Speed = Values.FindChecked(TEXT("speed"));
			S.AimSpeed = Values.FindChecked(TEXT("aimSpeed"));
			S.AIInterval = Values.FindChecked(TEXT("aiInterval")) * .001;
			S.Spread = Values.FindChecked(TEXT("spread"));
			S.FalloffStart = FalloffStart;
			S.FalloffEnd = FalloffEnd;
			S.Retention = Values.FindChecked(TEXT("retention"));
			OutBalance.Weapons.Add(Id, S);
		}
		for(auto& Value : *Ranges)
		{
			FString Id;
			if(!Value->TryGetString(Id) || !OutBalance.Weapons.Contains(Id))
			{
				return false;
			}
			OutBalance.Range.Add(Id);
		}
		return OutBalance.Weapons.Contains(OutBalance.Match) && OutBalance.Weapons.Contains(OutBalance.Bot);
	}

public:
	static bool Read(const FString& Path, FDepotBalance& OutBalance)
	{
		FSchema Schema;
		if(!ReadSchema(Schema))
		{
			return false;
		}
		if(IFileManager::Get().FileSize(*Path) > Schema.Limits.MaxFileBytes)
		{
			return false;
		}
		FObject Root;
		if(!ReadFile(Path, Root))
		{
			return false;
		}
		FDepotBalance Next;
		if(!Parse(Root, Schema, Next))
		{
			return false;
		}
		OutBalance = MoveTemp(Next);
		return true;
	}
};

int32 FDepotStats::DamageAt(double Meters, bool Head) const
{
	// Match the decimetres shown on the range HUD and selected in Studio.
	Meters = FMath::FloorToDouble(Meters * 10. + .500000001) * .1;
	const double T = FMath::Clamp((Meters - FalloffStart) / (FalloffEnd - FalloffStart), 0., 1.);
	const double Scale = 1. - T * (1. - Retention * .01);
	return FMath::Max(1, FMath::FloorToInt32((Head ? HeadDamage : Damage) * Scale + .500000001));
}

bool FDepotBalance::Read(const FString& Path)
{
	return FDepotBalanceParser::Read(Path, *this);
}

const FDepotStats* FDepotBalance::Find(int32 Slot, bool AI) const
{
	return Weapons.Find(AI ? Bot : Range.IsValidIndex(Slot) ? Range[Slot] : Match);
}

void UDepotWeapon::Configure(const FDepotBalance& Balance, bool AI)
{
	Clock = {};
	if(auto Entry = Balance.Find(Slot, AI))
	{
		Stats = *Entry;
		return;
	}
	Stats = {};
	UE_LOG(LogTemp, Error, TEXT("Depot weapon config missing for slot %d"), Slot);
}
