#include "DepotAim.h"
#include "Dom/JsonObject.h"

bool FDepotAimCatalog::ReadPattern(const FJsonObject& Object, const TCHAR* Key, TArray<double>& OutPattern) const
{
	const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
	if (!Object.TryGetArrayField(Key, Values) || Values->IsEmpty() || Values->Num() > 64)
	{
		return false;
	}
	OutPattern.Reset();
	for (const auto& Value : *Values)
	{
		double N = 0;
		if (Value->Type != EJson::Number || !Value->TryGetNumber(N) || !FMath::IsFinite(N) || FMath::Abs(N) > 1)
		{
			return false;
		}
		OutPattern.Add(N);
	}
	return true;
}

bool FDepotAimCatalog::ReadProfile(const FJsonObject& Object, FDepotAimTuning& InOutTuning) const
{
	if (Object.HasField(TEXT("yawPattern")) && !ReadPattern(Object, TEXT("yawPattern"), InOutTuning.Pattern))
	{
		return false;
	}
	if (Object.HasField(TEXT("aim")))
	{
		const TSharedPtr<FJsonObject>* Aim = nullptr;
		if (!Object.TryGetObjectField(TEXT("aim"), Aim))
		{
			return false;
		}
		for (const auto& Pair : (*Aim)->Values)
		{
			const FRule* Rule = Rules.Find(FString(Pair.Key));
			double Value = 0;
			if (!Rule || Pair.Value->Type != EJson::Number || !Pair.Value->TryGetNumber(Value) || !FMath::IsFinite(Value))
			{
				return false;
			}
			if (Value < Rule->Min || Value > Rule->Max)
			{
				return false;
			}
			InOutTuning.*(Rule->Member) = Value;
		}
	}
	return InOutTuning.InnerDeg < InOutTuning.OuterDeg;
}

bool FDepotAimCatalog::Read(const FJsonObject& Schema, const FJsonObject& Root, double MinMod, double MaxMod)
{
	const TSharedPtr<FJsonObject>* Fields = nullptr;
	const TArray<TSharedPtr<FJsonValue>>* Special = nullptr;
	if (!Schema.TryGetObjectField(TEXT("aimFields"), Fields) || !Schema.TryGetArrayField(TEXT("springParts"), Special))
	{
		return false;
	}
	if (!ReadPattern(Schema, TEXT("defaultPattern"), Defaults.Pattern))
	{
		return false;
	}
	Rules.Add(TEXT("breathX")).Member = &FDepotAimTuning::BreathX;
	Rules.Add(TEXT("breathY")).Member = &FDepotAimTuning::BreathY;
	Rules.Add(TEXT("hipX")).Member = &FDepotAimTuning::HipX;
	Rules.Add(TEXT("hipY")).Member = &FDepotAimTuning::HipY;
	Rules.Add(TEXT("adsX")).Member = &FDepotAimTuning::AdsX;
	Rules.Add(TEXT("adsY")).Member = &FDepotAimTuning::AdsY;
	Rules.Add(TEXT("hipRecover")).Member = &FDepotAimTuning::HipRecover;
	Rules.Add(TEXT("adsRecover")).Member = &FDepotAimTuning::AdsRecover;
	Rules.Add(TEXT("breathSeconds")).Member = &FDepotAimTuning::BreathSeconds;
	Rules.Add(TEXT("springX")).Member = &FDepotAimTuning::SpringX;
	Rules.Add(TEXT("springY")).Member = &FDepotAimTuning::SpringY;
	Rules.Add(TEXT("springRate")).Member = &FDepotAimTuning::SpringRate;
	Rules.Add(TEXT("springDamping")).Member = &FDepotAimTuning::SpringDamping;
	Rules.Add(TEXT("returnX")).Member = &FDepotAimTuning::ReturnX;
	Rules.Add(TEXT("returnY")).Member = &FDepotAimTuning::ReturnY;
	Rules.Add(TEXT("halfLife")).Member = &FDepotAimTuning::HalfLife;
	Rules.Add(TEXT("extraDelay")).Member = &FDepotAimTuning::ExtraDelay;
	Rules.Add(TEXT("yawNoise")).Member = &FDepotAimTuning::YawNoise;
	Rules.Add(TEXT("breathCmX")).Member = &FDepotAimTuning::BreathCmX;
	Rules.Add(TEXT("breathCmY")).Member = &FDepotAimTuning::BreathCmY;
	Rules.Add(TEXT("hipCmX")).Member = &FDepotAimTuning::HipCmX;
	Rules.Add(TEXT("hipCmY")).Member = &FDepotAimTuning::HipCmY;
	Rules.Add(TEXT("adsCmX")).Member = &FDepotAimTuning::AdsCmX;
	Rules.Add(TEXT("adsCmY")).Member = &FDepotAimTuning::AdsCmY;
	Rules.Add(TEXT("hipLimitX")).Member = &FDepotAimTuning::HipLimitX;
	Rules.Add(TEXT("hipLimitY")).Member = &FDepotAimTuning::HipLimitY;
	Rules.Add(TEXT("adsLimitX")).Member = &FDepotAimTuning::AdsLimitX;
	Rules.Add(TEXT("adsLimitY")).Member = &FDepotAimTuning::AdsLimitY;
	Rules.Add(TEXT("peakMs")).Member = &FDepotAimTuning::PeakMs;
	Rules.Add(TEXT("breathRate")).Member = &FDepotAimTuning::BreathRate;
	Rules.Add(TEXT("heldScale")).Member = &FDepotAimTuning::HeldScale;
	Rules.Add(TEXT("exhaustedScale")).Member = &FDepotAimTuning::ExhaustedScale;
	Rules.Add(TEXT("breathCamera")).Member = &FDepotAimTuning::BreathCamera;
	Rules.Add(TEXT("windowMs")).Member = &FDepotAimTuning::WindowMs;
	Rules.Add(TEXT("innerDeg")).Member = &FDepotAimTuning::InnerDeg;
	Rules.Add(TEXT("outerDeg")).Member = &FDepotAimTuning::OuterDeg;
	Rules.Add(TEXT("frameScale")).Member = &FDepotAimTuning::FrameScale;
	if (Rules.Num() != (*Fields)->Values.Num())
	{
		return false;
	}
	for (auto& Pair : Rules)
	{
		const TSharedPtr<FJsonObject>* Field = nullptr;
		FRule& Rule = Pair.Value;
		double& Value = Defaults.*(Rule.Member);
		if (!(*Fields)->TryGetObjectField(Pair.Key, Field) || !(*Field)->TryGetStringField(TEXT("kind"), Rule.Kind) ||
			!(*Field)->TryGetNumberField(TEXT("min"), Rule.Min) || !(*Field)->TryGetNumberField(TEXT("max"), Rule.Max) ||
			!(*Field)->TryGetNumberField(TEXT("value"), Value) || !FMath::IsFinite(Value) || Value < Rule.Min || Value > Rule.Max)
		{
			return false;
		}
	}
	if (Rules.FindChecked(TEXT("springRate")).Min <= 0. || Rules.FindChecked(TEXT("springDamping")).Min <= 0. ||
		Rules.FindChecked(TEXT("halfLife")).Min <= 0. || Rules.FindChecked(TEXT("peakMs")).Min <= 0.)
	{
		return false;
	}
	if (!ReadProfile(Root, Defaults))
	{
		return false;
	}

	// Weapon and part identities have already passed the balance parser.
	TSet<FString> Allowed;
	for (const auto& Item : *Special)
	{
		FString Id;
		if (!Item->TryGetString(Id))
		{
			return false;
		}
		Allowed.Add(Id);
	}
	const TSharedPtr<FJsonObject>* Global = nullptr;
	const bool bGlobalBreath = Root.TryGetObjectField(TEXT("aim"), Global) && (*Global)->HasField(TEXT("breathSeconds"));
	for (const auto& Entry : Root.GetArrayField(TEXT("weapons")))
	{
		const auto& Gun = Entry->AsObject();
		const FString Id = Gun->GetStringField(TEXT("id"));
		FDepotAimTuning& Tuning = Profiles.Add(Id, Defaults);
		if (!ReadProfile(*Gun, Tuning))
		{
			return false;
		}
		const TSharedPtr<FJsonObject>* Aim = nullptr;
		if (bGlobalBreath || (Gun->TryGetObjectField(TEXT("aim"), Aim) && (*Aim)->HasField(TEXT("breathSeconds"))))
		{
			BreathOverrides.Add(Id);
		}
	}
	for (const auto& Entry : Root.GetArrayField(TEXT("parts")))
	{
		const auto& Part = Entry->AsObject();
		if (!Part->HasField(TEXT("aimMods")))
		{
			continue;
		}
		const TSharedPtr<FJsonObject>* Mods = nullptr;
		if (!Part->TryGetObjectField(TEXT("aimMods"), Mods))
		{
			return false;
		}
		const FString Id = Part->GetStringField(TEXT("id"));
		auto& Changes = Modifiers.Add(FName(*Id));
		for (const auto& Pair : (*Mods)->Values)
		{
			const FString Key(Pair.Key);
			const FRule* Rule = Rules.Find(Key);
			double Percent = 0;
			if (!Rule || Rule->Kind == TEXT("rule") || (Rule->Kind == TEXT("spring") && !Allowed.Contains(Id)))
			{
				return false;
			}
			if (Pair.Value->Type != EJson::Number || !Pair.Value->TryGetNumber(Percent) || !FMath::IsFinite(Percent) ||
				Percent < MinMod || Percent > MaxMod)
			{
				return false;
			}
			Changes.Add(Key, Percent);
		}
	}
	return true;
}

FDepotAimTuning FDepotAimCatalog::Resolve(const FString& Id, const TSet<FName>& Installed, double LegacyBreath) const
{
	const FDepotAimTuning* Profile = Profiles.Find(Id);
	FDepotAimTuning Result = Profile ? *Profile : Defaults;
	if (!BreathOverrides.Contains(Id) && LegacyBreath > 0)
	{
		Result.BreathSeconds = LegacyBreath;
	}
	for (const auto& Pair : Rules)
	{
		if (Pair.Value.Kind == TEXT("rule"))
		{
			continue;
		}
		double Sum = 0;
		for (const FName& Part : Installed)
		{
			if (const auto* Changes = Modifiers.Find(Part))
			{
				Sum += Changes->FindRef(Pair.Key);
			}
		}
		const FRule& Rule = Pair.Value;
		double& Value = Result.*(Rule.Member);
		Value = FMath::Clamp(FMath::FloorToDouble(Value * (1. + Sum * .01) * 1000. + .500000001) / 1000., Rule.Min, Rule.Max);
	}
	return Result;
}
