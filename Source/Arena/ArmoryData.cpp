#include "ArmoryData.h"
#include "Yard.h"

#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

bool FArmoryData::Load(const FString& BalancePath, const AYardMode* Mode)
{
	FArmoryData Next;
	if (!Next.Source.Read(BalancePath))
	{
		return false;
	}

	for (const auto& Value : Next.Source.Root->GetArrayField(TEXT("weapons")))
	{
		const TSharedPtr<FJsonObject>& Gun = Value->AsObject();
		const FString Id = Gun->GetStringField(TEXT("id"));
		if (!FDepotEquipment::SupportsWeapon(Id))
		{
			continue;
		}
		if (Mode)
		{
			const FDepotStats* Definition = Mode->Balance.Weapons.Find(Id);
			if (!Definition || Definition->Marksman != (Id == TEXT("sks")) || !Mode->ResolveLoadout(*Definition))
			{
				continue;
			}
		}
		Next.Guns.Add(Id);
		Next.Names.Add(Id, Gun->GetStringField(TEXT("name")));
	}
	if (Next.Guns.IsEmpty())
	{
		return false;
	}

	for (const auto& Value : Next.Source.Root->GetArrayField(TEXT("parts")))
	{
		const TSharedPtr<FJsonObject>& Part = Value->AsObject();
		Next.Parts.Add(FArmoryPart{Part->GetStringField(TEXT("id")), Part->GetStringField(TEXT("name")), Part->GetStringField(TEXT("slot"))});
	}

	if (!Next.SelectGun(Next.Guns[0]))
	{
		return false;
	}

	*this = MoveTemp(Next);
	return true;
}

bool FArmoryData::Import(const FDepotStats* Equipped)
{
	if (Guns.IsEmpty())
	{
		return false;
	}

	// Drafts follow the item instance. Two primary slots can carry the same model.
	Instance = Equipped && !Equipped->Instance.IsEmpty() ? Equipped->Instance : TEXT("armory-0");
	const bool bKnown = Equipped && Guns.Contains(Equipped->Id);
	if (!SelectGun(bKnown ? Equipped->Id : Guns[0]))
	{
		return false;
	}
	if (!bKnown)
	{
		return !Equipped;
	}

	TMap<FString, FString> Selection;
	for (const FArmoryPart& Part : Parts)
	{
		if (Equipped->EquippedParts.Contains(FName(*Part.Id)))
		{
			Selection.Add(Part.Slot, Part.Id);
		}
	}
	return Selection.Num() == Equipped->EquippedParts.Num() && Apply(Equipped->Id, Selection);
}

bool FArmoryData::Apply(const FString& Id, const TMap<FString, FString>& Selection)
{
	FDepotStats Next;
	if (!Source.Resolve(Id, Selection, Next))
	{
		return false;
	}

	Next.Instance = Instance;
	Selected = Selection;
	Drafts.Add(Instance + TEXT(":") + Id, Selection);
	Stats = MoveTemp(Next);
	return true;
}

bool FArmoryData::SelectGun(const FString& Id)
{
	FDepotStats Base;
	if (!Guns.Contains(Id) || !Source.Resolve(Id, {}, Base))
	{
		return false;
	}
	if (!Apply(Id, Drafts.FindRef(Instance + TEXT(":") + Id)))
	{
		return false;
	}

	Factory = MoveTemp(Base);
	return true;
}

bool FArmoryData::CanFit(const FArmoryPart& Part) const
{
	return Source.CanFit(Stats, Part.Slot, Part.Id);
}

TArray<FString> FArmoryData::OpenSlots() const
{
	TSet<FString> Available;
	for (const FArmoryPart& Part : Parts)
	{
		if (CanFit(Part))
		{
			Available.Add(Part.Slot);
		}
	}

	TArray<FString> Result;
	for (const FString& Slot : Source.Slots)
	{
		if (Available.Contains(Slot))
		{
			Result.Add(Slot);
		}
	}
	return Result;
}

bool FArmoryData::SetPart(const FString& Slot, const FString& Id)
{
	TMap<FString, FString> Selection = Selected;
	if (Id.IsEmpty())
	{
		if (!Selection.Remove(Slot))
		{
			return false;
		}
		if (Slot == TEXT("body"))
		{
			for (auto It = Selection.CreateIterator(); It; ++It)
			{
				if (!Source.CanFit(Factory, It.Key(), It.Value()))
				{
					It.RemoveCurrent();
				}
			}
		}
	}
	else
	{
		if (!Source.CanFit(Stats, Slot, Id))
		{
			return false;
		}
		Selection.Add(Slot, Id);
	}

	return Apply(Stats.Id, Selection);
}

bool FArmoryData::Reset()
{
	return Apply(Stats.Id, {});
}

FString FArmoryData::PresetPath() const
{
	const bool bTest = FParse::Param(FCommandLine::Get(), TEXT("ArmoryTest"));
	return FPaths::ProjectSavedDir() / (bTest ? TEXT("ArmoryTest") : TEXT("Armory")) / (TEXT("preset-") + Stats.Id + TEXT(".json"));
}

bool FArmoryData::HasSaved() const
{
	return Guns.Contains(Stats.Id) && IFileManager::Get().FileExists(*PresetPath());
}

bool FArmoryData::Save()
{
	if (!Guns.Contains(Stats.Id))
	{
		return false;
	}

	TSharedRef<FJsonObject> Preset = MakeShared<FJsonObject>();
	Preset->SetStringField(TEXT("weapon"), Stats.Id);
	TSharedRef<FJsonObject> Slots = MakeShared<FJsonObject>();
	for (const auto& Pair : Selected)
	{
		Slots->SetStringField(Pair.Key, Pair.Value);
	}
	Preset->SetObjectField(TEXT("slots"), Slots);
	FString Json;
	if (!FJsonSerializer::Serialize(Preset, TJsonWriterFactory<>::Create(&Json)))
	{
		return false;
	}

	const FString Path = PresetPath();
	IFileManager& Files = IFileManager::Get();
	if (!Files.MakeDirectory(*FPaths::GetPath(Path), true))
	{
		return false;
	}

	// Keep the last working preset in place until a complete replacement is ready in the same directory.
	const FString TempPath = FPaths::CreateTempFilename(*FPaths::GetPath(Path), TEXT("preset-"));
	bool bSaved = false;
	if (FFileHelper::SaveStringToFile(Json, *TempPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &Files, FILEWRITE_NoReplaceExisting))
	{
#if PLATFORM_WINDOWS
		// IFileManager::Move with Replace deletes the old file before attempting to rename.
		const FString From = Files.ConvertToAbsolutePathForExternalAppForWrite(*TempPath);
		const FString To = Files.ConvertToAbsolutePathForExternalAppForWrite(*Path);
		bSaved = ::MoveFileExW(*From, *To, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
		bSaved = Files.Move(*Path, *TempPath, false, false, false, true);
#endif
	}
	if (!bSaved)
	{
		Files.Delete(*TempPath);
	}
	return bSaved;
}

bool FArmoryData::Restore()
{
	FString Json;
	if (!HasSaved() || !FFileHelper::LoadFileToString(Json, *PresetPath()))
	{
		return false;
	}

	TSharedPtr<FJsonObject> Preset;
	FString Weapon;
	const TSharedPtr<FJsonObject>* Slots = nullptr;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Preset) || !Preset ||
		!Preset->TryGetStringField(TEXT("weapon"), Weapon) || Weapon != Stats.Id || !Preset->TryGetObjectField(TEXT("slots"), Slots))
	{
		return false;
	}

	TMap<FString, FString> Selection;
	for (const auto& Pair : (*Slots)->Values)
	{
		if (Pair.Value->Type != EJson::String)
		{
			return false;
		}
		Selection.Add(FString(Pair.Key), Pair.Value->AsString());
	}
	return Apply(Stats.Id, Selection);
}
