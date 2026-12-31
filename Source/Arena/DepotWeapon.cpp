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
	};
	struct FSchema
	{
		TSharedPtr<FJsonObject> Source;
		TArray<FFieldRule> Fields;
		TMap<FString, FFieldRule> RulesById;
		TArray<FFieldRule> PostureFields;
		TMap<FString, FFieldRule> PostureRules;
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

	static bool ReadFieldRules(const FObject& Root, const TCHAR* Key, bool bRequireWhole, TArray<FFieldRule>& OutFields,
							   TMap<FString, FFieldRule>& OutRules)
	{
		const FObject* Fields = nullptr;
		if(!Root->TryGetObjectField(Key, Fields) || !Fields)
		{
			return false;
		}
		for(auto& Pair : (*Fields)->Values)
		{
			if(Pair.Value->Type != EJson::Object)
			{
				return false;
			}
			const FObject& RuleObj = Pair.Value->AsObject();
			FFieldRule Rule;
			bool Whole = false;
			Rule.Id = FString(Pair.Key);
			if(Rule.Id.IsEmpty() || !ReadNumber(RuleObj, TEXT("min"), Rule.Min) || !ReadNumber(RuleObj, TEXT("max"), Rule.Max) || Rule.Min > Rule.Max)
			{
				return false;
			}
			if(RuleObj->HasField(TEXT("whole")))
			{
				if(!RuleObj->TryGetBoolField(TEXT("whole"), Whole))
				{
					return false;
				}
			}
			else if(bRequireWhole)
			{
				return false;
			}
			Rule.Whole = Whole;
			if(OutRules.Contains(Rule.Id))
			{
				return false;
			}
			OutFields.Add(Rule);
			OutRules.Add(Rule.Id, Rule);
		}
		return !OutFields.IsEmpty();
	}

	static bool ReadSchema(FSchema& OutSchema)
	{
		FObject Root;
		if(!ReadFile(FPaths::ProjectDir() / TEXT("Studio/weapon_schema.generated.json"), Root))
		{
			return false;
		}
		OutSchema.Source = Root;
		double SchemaVersion;
		if(!ReadNumber(Root, TEXT("schemaVersion"), SchemaVersion) || SchemaVersion != 3)
		{
			return false;
		}
		if(!ReadFieldRules(Root, TEXT("fields"), true, OutSchema.Fields, OutSchema.RulesById) ||
		   !ReadFieldRules(Root, TEXT("hipSpreadPosture"), false, OutSchema.PostureFields, OutSchema.PostureRules))
		{
			return false;
		}
		const FObject *VisualsPtr = nullptr, *PreviewsPtr = nullptr, *LimitsPtr = nullptr;
		const TArray<TSharedPtr<FJsonValue>>* SlotValues = nullptr;
		if(!Root->TryGetArrayField(TEXT("slots"), SlotValues) || !Root->TryGetObjectField(TEXT("visuals"), VisualsPtr) ||
		   !Root->TryGetObjectField(TEXT("previews"), PreviewsPtr) || !Root->TryGetObjectField(TEXT("limits"), LimitsPtr))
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
		   !ReadFileBytes(LimitObj, TEXT("maxFileBytes"), Limits.MaxFileBytes))
		{
			return false;
		}
		if(Limits.MaxParts <= 0 || Limits.MaxWeapons <= 0 || Limits.MinWeapons <= 0 || Limits.RangeCount <= 0 || Limits.MaxIdLength <= 0 ||
		   Limits.MaxNameLength <= 0 || Limits.MinModPercent >= Limits.MaxModPercent || Limits.MinHealth <= 0 ||
		   Limits.MinHealth > Limits.MaxHealth || Limits.MaxFileBytes <= 0)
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

	static bool RequiresAdvancedBody(const FString& Slot)
	{
		return Slot != TEXT("body") && Slot != TEXT("muzzle") && Slot != TEXT("optic");
	}

	static bool SupportsPart(const FDepotStats& Stats, const FString& Key, const FPart& Part)
	{
		const bool bBelt = Stats.Id == TEXT("m249");
		const bool bBolt = Stats.Id == TEXT("awm");
		const bool bPanel = Part.Slot.StartsWith(TEXT("patch")) || Part.Slot.StartsWith(TEXT("rail"));
		const bool bUniversal = Part.Slot == TEXT("muzzle") || Part.Slot == TEXT("optic") || bPanel;
		if (((bBelt || bBolt) && !bUniversal && Key != TEXT("mag-m249")) ||
		   (Key == TEXT("mag-m249") && !bBelt) || (Key == TEXT("optic-8x") && !bBolt) ||
		   ((bBelt || bBolt) && Part.Slot == TEXT("patchTop")))
		{
			return false;
		}
		if (Stats.Marksman && Part.Slot == TEXT("mag"))
		{
			return false;
		}
		if (!Stats.Marksman && (Part.Slot == TEXT("body") || Part.Visual == TEXT("Long")))
		{
			return false;
		}
		return true;
	}

	static bool ParseGun(const FObject& Gun, const FSchema& Schema, const TMap<FString, FPart>& Catalog,
						 const TArray<TSharedPtr<FJsonValue>>* OverrideParts, FDepotStats& S)
	{
		const TArray<FFieldRule>& Fields = Schema.Fields;
		FString Id, Model;
		const FObject* Base = nullptr;
		const TArray<TSharedPtr<FJsonValue>>* Equipped = nullptr;
		if (!Identity(Gun, Schema, Id, S.Name) || !Gun->TryGetObjectField(TEXT("base"), Base) ||
		   !Gun->TryGetArrayField(TEXT("equipped"), Equipped))
		{
			return false;
		}
		S.Id = Id;
		if (OverrideParts)
		{
			Equipped = OverrideParts;
		}

		if (Gun->HasField(TEXT("model")) && (!Gun->TryGetStringField(TEXT("model"), Model) ||
		   (Model != TEXT("sks") && Model != TEXT("rifle") && Model != TEXT("lmg") && Model != TEXT("sniper"))))
		{
			return false;
		}
		S.Marksman = Model == TEXT("sks");
		if (((Id == TEXT("standard") || Id == TEXT("heavy")) && S.Marksman) || (Id == TEXT("sks") && !S.Marksman))
		{
			return false;
		}
		FObject EffectiveBase = MakeShared<FJsonObject>();
		EffectiveBase->Values = (*Base)->Values;
		if (EffectiveBase->Values.Num() != Fields.Num())
		{
			return false;
		}
		TSet<FString> Used;
		TArray<FObject> Mods;
		bool Advanced = false, LockedPart = false;
		for (auto& Item : *Equipped)
		{
			FString Key;
			if (!Item->TryGetString(Key))
			{
				return false;
			}
			const FPart* Part = Catalog.Find(Key);
			if (!Part || Used.Contains(Part->Slot))
			{
				return false;
			}
			S.EquippedParts.Add(FName(*Key));
			if (!SupportsPart(S, Key, *Part))
			{
				return false;
			}
			if (!Part->Visual.IsEmpty())
			{
				S.Parts.Add(FName(*Part->Visual));
			}
			if (Part->Slot == TEXT("body") && Part->Visual == TEXT("Advanced"))
			{
				Advanced = true;
			}
			if (RequiresAdvancedBody(Part->Slot))
			{
				LockedPart = true;
			}
			Used.Add(Part->Slot);
			Mods.Add(Part->Mods);
		}
		if (S.Marksman && !Advanced && LockedPart)
		{
			return false;
		}
		TMap<FString, double> Values;
		for (auto& Rule : Fields)
		{
			double Raw, Sum = 0;
			if (!EffectiveBase->HasTypedField<EJson::Number>(Rule.Id) || !ReadNumber(EffectiveBase, Rule.Id, Raw))
			{
				return false;
			}
			if (Raw < Rule.Min || Raw > Rule.Max || (Rule.Whole && FMath::RoundToDouble(Raw) != Raw))
			{
				return false;
			}
			for (auto& ModsEntry : Mods)
			{
				double Percent;
				if (ModsEntry->TryGetNumberField(Rule.Id, Percent))
				{
					Sum += Percent;
				}
			}
			double Result = Raw * (1. + Sum * .01);
			Result = FMath::FloorToDouble(Result * (Rule.Whole ? 1. : 1000.) + .500000001) / (Rule.Whole ? 1. : 1000.);
			if (Result < Rule.Min || Result > Rule.Max)
			{
				return false;
			}
			Values.Add(Rule.Id, Result);
		}
		S.Damage = int32(Values.FindChecked(TEXT("damage")));
		S.HeadDamage = int32(Values.FindChecked(TEXT("head")));
		S.Magazine = S.IsBoxMagazine() ? 30 : int32(Values.FindChecked(TEXT("mag")));
		S.Reserve = int32(Values.FindChecked(TEXT("reserve")));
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
		const double FalloffFirst = Values.FindChecked(TEXT("falloffFirst"));
		const double FalloffSecond = Values.FindChecked(TEXT("falloffSecond"));
		const double HipBase = Values.FindChecked(TEXT("hipSpreadBase"));
		const double HipMax = Values.FindChecked(TEXT("hipSpreadMax"));
		if (FalloffFirst >= FalloffSecond ||
		   EffectiveBase->GetNumberField(TEXT("falloffFirst")) >= EffectiveBase->GetNumberField(TEXT("falloffSecond")) || HipBase > HipMax ||
		   EffectiveBase->GetNumberField(TEXT("hipSpreadBase")) > EffectiveBase->GetNumberField(TEXT("hipSpreadMax")))
		{
			return false;
		}
		S.RunToFireDelay = Values.FindChecked(TEXT("runToFireDelay")) * .001;
		S.FalloffFirst = FalloffFirst;
		S.FalloffSecond = FalloffSecond;
		S.RetentionNear = Values.FindChecked(TEXT("retentionNear"));
		S.RetentionMid = Values.FindChecked(TEXT("retentionMid"));
		S.RetentionFar = Values.FindChecked(TEXT("retentionFar"));
		S.HipSpreadBase = HipBase;
		S.HipSpreadPerShot = Values.FindChecked(TEXT("hipSpreadPerShot"));
		S.HipSpreadMax = HipMax;
		S.HipSpreadRecoveryDelay = Values.FindChecked(TEXT("hipSpreadRecoveryDelay")) * .001;
		S.HipSpreadRecoverySpeed = Values.FindChecked(TEXT("hipSpreadRecoverySpeed"));
		return true;
	}

	static bool Parse(const FObject& Root, const FSchema& Schema, FDepotBalance& OutBalance, FDepotBalanceParser* OutSource)
	{
		double Version;
		const TArray<TSharedPtr<FJsonValue>>*Parts = nullptr, *Guns = nullptr, *Ranges = nullptr;
		if(!Root || !ReadNumber(Root, TEXT("version"), Version) || Version != 4 || !Root->TryGetArrayField(TEXT("parts"), Parts) ||
		   !Root->TryGetArrayField(TEXT("weapons"), Guns) || !Root->TryGetArrayField(TEXT("range"), Ranges) ||
		   !Root->TryGetStringField(TEXT("match"), OutBalance.Match) || !Root->TryGetStringField(TEXT("bot"), OutBalance.Bot))
		{
			return false;
		}
		if(Root->HasField(TEXT("studioParts")) || Root->HasField(TEXT("studioWeapons")))
		{
			return false;
		}
		if(Parts->Num() > Schema.Limits.MaxParts || Guns->Num() > Schema.Limits.MaxWeapons || Guns->Num() < Schema.Limits.MinWeapons ||
		   Ranges->Num() != Schema.Limits.RangeCount)
		{
			return false;
		}
		double HP = 0;
		if(!Root->HasTypedField<EJson::Number>(TEXT("maxHealth")) || !Root->TryGetNumberField(TEXT("maxHealth"), HP) || !FMath::IsFinite(HP) ||
		   HP < Schema.Limits.MinHealth || HP > Schema.Limits.MaxHealth || FMath::RoundToDouble(HP) != HP)
		{
			return false;
		}
		OutBalance.MaxHealth = int32(HP);
		const TArray<FFieldRule>& Fields = Schema.Fields;
		const TMap<FString, FFieldRule>& RulesById = Schema.RulesById;
		const TCHAR* const RequiredFields[] = {TEXT("damage"),
											   TEXT("head"),
											   TEXT("mag"),
											   TEXT("reserve"),
											   TEXT("interval"),
											   TEXT("reload"),
											   TEXT("ads"),
											   TEXT("runToFireDelay"),
											   TEXT("kick"),
											   TEXT("aimKick"),
											   TEXT("yaw"),
											   TEXT("speed"),
											   TEXT("aimSpeed"),
											   TEXT("aiInterval"),
											   TEXT("spread"),
											   TEXT("falloffFirst"),
											   TEXT("falloffSecond"),
											   TEXT("retentionNear"),
											   TEXT("retentionMid"),
											   TEXT("retentionFar"),
											   TEXT("hipSpreadBase"),
											   TEXT("hipSpreadPerShot"),
											   TEXT("hipSpreadMax"),
											   TEXT("hipSpreadRecoveryDelay"),
											   TEXT("hipSpreadRecoverySpeed")};
		const int32 RequiredCount = UE_ARRAY_COUNT(RequiredFields);
		if(Fields.Num() != RequiredCount)
		{
			return false;
		}
		for(int32 I = 0; I < RequiredCount; ++I)
		{
			if(!RulesById.Contains(RequiredFields[I]))
			{
				return false;
			}
		}
		{
			const TCHAR* const PostureFields[] = {TEXT("standing"),		TEXT("moving"), TEXT("crouchStill"),
												  TEXT("crouchMoving"), TEXT("slide"),	TEXT("air")};
			if(Schema.PostureRules.Num() != UE_ARRAY_COUNT(PostureFields))
			{
				return false;
			}
			for(auto Id : PostureFields)
			{
				if(!Schema.PostureRules.Contains(Id))
				{
					return false;
				}
			}
			const FObject* Posture = nullptr;
			if(!Root->TryGetObjectField(TEXT("hipSpreadPosture"), Posture) || !Posture || (*Posture)->Values.Num() != Schema.PostureRules.Num())
			{
				return false;
			}
			TMap<FString, double> PostureValues;
			for(auto& Pair : (*Posture)->Values)
			{
				const FFieldRule* Rule = Schema.PostureRules.Find(FString(Pair.Key));
				double Value;
				if(!Rule || Pair.Value->Type != EJson::Number || !ReadNumber(*Posture, FString(Pair.Key), Value) || Value < Rule->Min ||
				   Value > Rule->Max)
				{
					return false;
				}
				PostureValues.Add(FString(Pair.Key), Value);
			}
			OutBalance.HipSpreadStanding = PostureValues.FindChecked(TEXT("standing")) * .01;
			OutBalance.HipSpreadMoving = PostureValues.FindChecked(TEXT("moving")) * .01;
			OutBalance.HipSpreadCrouchStill = PostureValues.FindChecked(TEXT("crouchStill")) * .01;
			OutBalance.HipSpreadCrouchMoving = PostureValues.FindChecked(TEXT("crouchMoving")) * .01;
			OutBalance.HipSpreadSlide = PostureValues.FindChecked(TEXT("slide")) * .01;
			OutBalance.HipSpreadAir = PostureValues.FindChecked(TEXT("air")) * .01;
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
				const FFieldRule* Rule = RulesById.Find(FString(Pair.Key));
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
			FDepotStats Stats;
			if (!ParseGun(Gun, Schema, Catalog, nullptr, Stats) || OutBalance.Weapons.Contains(Stats.Id))
			{
				return false;
			}
			if (OutSource)
			{
				OutSource->CachedGuns.Add(Stats.Id, Gun);
			}

			OutBalance.Weapons.Add(Stats.Id, Stats);
		}
		if (OutSource)
		{
			OutSource->PartsById = MoveTemp(Catalog);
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

	static bool ReadStringArray(const FObject& Obj, const TCHAR* Key, TArray<FString>& OutValues)
	{
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if(!Obj->TryGetArrayField(Key, Values) || !Values)
		{
			return false;
		}
		OutValues.Reset();
		for(auto& Value : *Values)
		{
			FString Text;
			if(!Value->TryGetString(Text) || Text.IsEmpty() || OutValues.Contains(Text))
			{
				return false;
			}
			OutValues.Add(Text);
		}
		return true;
	}

	static bool IsSecondsField(const FString& Id)
	{
		return Id == TEXT("interval") || Id == TEXT("reload") || Id == TEXT("ads") || Id == TEXT("runToFireDelay") ||
			   Id == TEXT("aiInterval") || Id == TEXT("hipSpreadRecoveryDelay");
	}

	static bool ReadEquipmentStats(const FObject& Obj, const FSchema& Schema, FDepotStats& OutStats)
	{
		const TCHAR* const RequiredFields[] = {TEXT("damage"),
											   TEXT("head"),
											   TEXT("mag"),
											   TEXT("reserve"),
											   TEXT("interval"),
											   TEXT("reload"),
											   TEXT("ads"),
											   TEXT("runToFireDelay"),
											   TEXT("kick"),
											   TEXT("aimKick"),
											   TEXT("yaw"),
											   TEXT("speed"),
											   TEXT("aimSpeed"),
											   TEXT("aiInterval"),
											   TEXT("spread"),
											   TEXT("falloffFirst"),
											   TEXT("falloffSecond"),
											   TEXT("retentionNear"),
											   TEXT("retentionMid"),
											   TEXT("retentionFar"),
											   TEXT("hipSpreadBase"),
											   TEXT("hipSpreadPerShot"),
											   TEXT("hipSpreadMax"),
											   TEXT("hipSpreadRecoveryDelay"),
											   TEXT("hipSpreadRecoverySpeed")};
		if(Schema.Fields.Num() != UE_ARRAY_COUNT(RequiredFields))
		{
			return false;
		}
		TMap<FString, double> Values;
		for(auto Id : RequiredFields)
		{
			const FFieldRule* Rule = Schema.RulesById.Find(Id);
			double Raw;
			if(!Rule)
			{
				return false;
			}
			const double Scale = IsSecondsField(Id) ? .001 : 1.;
			if(!ReadNumber(Obj, Id, Raw) || Raw < Rule->Min * Scale || Raw > Rule->Max * Scale || (Rule->Whole && FMath::RoundToDouble(Raw) != Raw))
			{
				return false;
			}
			Values.Add(Id, Raw);
		}
		if(Values.FindChecked(TEXT("falloffFirst")) >= Values.FindChecked(TEXT("falloffSecond")) ||
		   Values.FindChecked(TEXT("hipSpreadBase")) > Values.FindChecked(TEXT("hipSpreadMax")))
		{
			return false;
		}
		OutStats.Damage = int32(Values.FindChecked(TEXT("damage")));
		OutStats.HeadDamage = int32(Values.FindChecked(TEXT("head")));
		OutStats.Magazine = int32(Values.FindChecked(TEXT("mag")));
		OutStats.Reserve = int32(Values.FindChecked(TEXT("reserve")));
		OutStats.Interval = Values.FindChecked(TEXT("interval"));
		OutStats.ReloadTime = Values.FindChecked(TEXT("reload"));
		OutStats.AdsTime = Values.FindChecked(TEXT("ads"));
		OutStats.RunToFireDelay = Values.FindChecked(TEXT("runToFireDelay"));
		OutStats.Kick = Values.FindChecked(TEXT("kick"));
		OutStats.AimKick = Values.FindChecked(TEXT("aimKick"));
		OutStats.Yaw = Values.FindChecked(TEXT("yaw"));
		OutStats.Speed = Values.FindChecked(TEXT("speed"));
		OutStats.AimSpeed = Values.FindChecked(TEXT("aimSpeed"));
		OutStats.AIInterval = Values.FindChecked(TEXT("aiInterval"));
		OutStats.Spread = Values.FindChecked(TEXT("spread"));
		OutStats.FalloffFirst = Values.FindChecked(TEXT("falloffFirst"));
		OutStats.FalloffSecond = Values.FindChecked(TEXT("falloffSecond"));
		OutStats.RetentionNear = Values.FindChecked(TEXT("retentionNear"));
		OutStats.RetentionMid = Values.FindChecked(TEXT("retentionMid"));
		OutStats.RetentionFar = Values.FindChecked(TEXT("retentionFar"));
		OutStats.HipSpreadBase = Values.FindChecked(TEXT("hipSpreadBase"));
		OutStats.HipSpreadPerShot = Values.FindChecked(TEXT("hipSpreadPerShot"));
		OutStats.HipSpreadMax = Values.FindChecked(TEXT("hipSpreadMax"));
		OutStats.HipSpreadRecoveryDelay = Values.FindChecked(TEXT("hipSpreadRecoveryDelay"));
		OutStats.HipSpreadRecoverySpeed = Values.FindChecked(TEXT("hipSpreadRecoverySpeed"));
		OutStats.BreathTime = 20;
		const TCHAR* BreathKey = Obj->HasField(TEXT("breath")) ? TEXT("breath")
								 : Obj->HasField(TEXT("breathDuration")) ? TEXT("breathDuration")
																		  : nullptr;
		if(BreathKey)
		{
			double Breath = 0;
			if(!ReadNumber(Obj, BreathKey, Breath) || Breath <= 0)
			{
				return false;
			}
			OutStats.BreathTime = Breath;
		}
		return true;
	}

	static bool ParseEquipment(const FObject& Root, const FSchema& Schema, FDepotEquipment& OutEquipment)
	{
		double Version;
		const TArray<TSharedPtr<FJsonValue>>* Primary = nullptr;
		if(!Root || !ReadNumber(Root, TEXT("version"), Version) || Version != 1 ||
		   !Root->TryGetArrayField(TEXT("primary"), Primary) || Primary->Num() != 2)
		{
			return false;
		}
		FDepotEquipment Next;
		TSet<FString> Instances;
		for(int32 I = 0; I < 2; ++I)
		{
			const TSharedPtr<FJsonValue>& Value = (*Primary)[I];
			if(!Value.IsValid())
			{
				return false;
			}
			if(Value->Type == EJson::Null)
			{
				continue;
			}
			if(Value->Type != EJson::Object)
			{
				return false;
			}
			const FObject& Entry = Value->AsObject();
			FString Instance, Weapon, Name;
			if(!Entry->TryGetStringField(TEXT("instance"), Instance) || Instance.IsEmpty() || Instance.Len() > Schema.Limits.MaxIdLength ||
			   Instances.Contains(Instance) || !Entry->TryGetStringField(TEXT("weapon"), Weapon) || !FDepotEquipment::SupportsWeapon(Weapon))
			{
				return false;
			}
			if(!Entry->TryGetStringField(TEXT("name"), Name))
			{
				Name = Weapon;
			}
			if(Name.TrimStartAndEnd().IsEmpty())
			{
				return false;
			}
			TArray<FString> Equipped, Visuals;
			const FObject* StatsObj = nullptr;
			if(!ReadStringArray(Entry, TEXT("equipped"), Equipped) || !ReadStringArray(Entry, TEXT("visuals"), Visuals) ||
			   !Entry->TryGetObjectField(TEXT("stats"), StatsObj) || !StatsObj)
			{
				return false;
			}
			FDepotStats Stats;
			Stats.Id = Weapon;
			Stats.Name = Name;
			Stats.Instance = Instance;
			Stats.Marksman = Weapon == TEXT("sks");
			if(!ReadEquipmentStats(*StatsObj, Schema, Stats))
			{
				return false;
			}
			for(auto& Id : Equipped)
			{
				Stats.EquippedParts.Add(FName(*Id));
			}
			if(Stats.IsBoxMagazine() && Stats.Magazine != 30)
			{
				return false;
			}
			for(auto& Id : Visuals)
			{
				Stats.Parts.Add(FName(*Id));
			}
			Instances.Add(Instance);
			Next.Slots[I].Stats = Stats;
		}
		OutEquipment = MoveTemp(Next);
		return true;
	}

public:
	bool CanFit(const FDepotStats& Stats, const FString& Slot, const FString& Id) const
	{
		const FPart* Part = PartsById.Find(Id);
		if (!Part || Part->Slot != Slot || !SupportsPart(Stats, Id, *Part))
		{
			return false;
		}
		return !Stats.IsWood() || !RequiresAdvancedBody(Slot);
	}

	bool Resolve(const FString& Id, const TMap<FString, FString>& Selection, FDepotStats& OutStats) const
	{
		const FObject* Gun = CachedGuns.Find(Id);
		if (!Gun)
		{
			return false;
		}

		TArray<TSharedPtr<FJsonValue>> Overrides;
		for (const FString& Slot : CachedSchema.Slots)
		{
			if (const FString* Key = Selection.Find(Slot))
			{
				const FPart* Part = PartsById.Find(*Key);
				if (!Part || Part->Slot != Slot)
				{
					return false;
				}
				Overrides.Add(MakeShared<FJsonValueString>(*Key));
			}
		}

		FDepotStats Next;
		if (Overrides.Num() != Selection.Num() || !ParseGun(*Gun, CachedSchema, PartsById, &Overrides, Next))
		{
			return false;
		}
		OutStats = MoveTemp(Next);
		return true;
	}

	static bool Read(const FString& Path, FDepotBalance& OutBalance, FDepotBalanceParser* OutSource = nullptr)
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
		if (!Parse(Root, Schema, Next, OutSource) || !Next.AimCatalog.Read(*Schema.Source, *Root, Schema.Limits.MinModPercent, Schema.Limits.MaxModPercent))
		{
			return false;
		}
		if (OutSource)
		{
			OutSource->CachedSchema = MoveTemp(Schema);
			OutSource->SourceRoot = MoveTemp(Root);
		}
		OutBalance = MoveTemp(Next);
		return true;
	}

	static bool ReadEquipment(const FString& Path, FDepotEquipment& OutEquipment)
	{
		FSchema Schema;
		if(!ReadSchema(Schema) || IFileManager::Get().FileSize(*Path) > Schema.Limits.MaxFileBytes)
		{
			return false;
		}
		FObject Root;
		if(!ReadFile(Path, Root))
		{
			return false;
		}
		FDepotEquipment Next;
		if(!ParseEquipment(Root, Schema, Next))
		{
			return false;
		}
		OutEquipment = MoveTemp(Next);
		return true;
	}

private:
	friend struct FDepotWeaponSource;

	FSchema CachedSchema;
	FObject SourceRoot;
	TMap<FString, FObject> CachedGuns;
	TMap<FString, FPart> PartsById;
};

bool FDepotWeaponSource::Read(const FString& Path)
{
	FDepotBalance Balance;
	TSharedPtr<FDepotBalanceParser> Next = MakeShared<FDepotBalanceParser>();
	if (!FDepotBalanceParser::Read(Path, Balance, Next.Get()))
	{
		return false;
	}

	Root = MoveTemp(Next->SourceRoot);
	Slots = Next->CachedSchema.Slots.Array();
	Parser = MoveTemp(Next);
	return true;
}

bool FDepotWeaponSource::Resolve(const FString& Id, const TMap<FString, FString>& Selection, FDepotStats& OutStats) const
{
	return Parser && Parser->Resolve(Id, Selection, OutStats);
}

bool FDepotWeaponSource::CanFit(const FDepotStats& Stats, const FString& Slot, const FString& Id) const
{
	return Parser && Parser->CanFit(Stats, Slot, Id);
}

int32 FDepotStats::DamageAt(double Meters, bool Head) const
{
	// Match the decimetres shown on the range HUD and selected in Studio.
	Meters = FMath::FloorToDouble(Meters * 10. + .500000001) * .1;
	const double Retain = Meters < FalloffFirst ? RetentionNear : Meters < FalloffSecond ? RetentionMid : RetentionFar;
	return FMath::Max(1, FMath::FloorToInt32((Head ? HeadDamage : Damage) * Retain * .01 + .500000001));
}

bool FDepotBalance::Read(const FString& Path)
{
	return FDepotBalanceParser::Read(Path, *this);
}

bool FDepotEquipment::SupportsWeapon(const FString& Id)
{
	return Id == TEXT("standard") || Id == TEXT("heavy") || Id == TEXT("sks") || Id == TEXT("m249") || Id == TEXT("awm");
}

bool FDepotEquipment::Read(const FString& Path)
{
	FDepotEquipment Next;
	if(!FDepotBalanceParser::ReadEquipment(Path, Next))
	{
		return false;
	}
	*this = MoveTemp(Next);
	return true;
}

bool FDepotEquipment::IsEmpty() const
{
	return !Slots[0].IsValid() && !Slots[1].IsValid();
}

int32 FDepotEquipment::FirstSlot() const
{
	if(Slots[0].IsValid())
	{
		return 0;
	}
	return Slots[1].IsValid() ? 1 : INDEX_NONE;
}

const FDepotStats* FDepotEquipment::Find(int32 Slot) const
{
	return Slots[Slot].IsValid() ? &Slots[Slot].Stats : nullptr;
}

const FDepotStats* FDepotEquipment::FindByInstance(const FString& Instance) const
{
	for(const auto& Entry : Slots)
	{
		if(Entry.IsValid() && Entry.Stats.Instance == Instance)
		{
			return &Entry.Stats;
		}
	}
	return nullptr;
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

void UDepotWeapon::ConfigureStats(const FDepotStats* Entry)
{
	Clock = {};
	Stats = Entry ? *Entry : FDepotStats();
}
