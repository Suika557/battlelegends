#if WITH_EDITOR
#include "DepotRange.h"

#include "Camera/CameraActor.h"
#include "DepotCharacter.h"
#include "DepotMotion.h"
#include "EngineUtils.h"
#include "HAL/PlatformMemory.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/Paths.h"
#include "SArmory.h"
#include "UnrealClient.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

struct FArmoryTestStep
{
	void Require(bool bCondition, const TCHAR* Description)
	{
		if (!bCondition)
		{
			UE_LOG(LogTemp, Error, TEXT("ArmoryTest failed at frame %d: %s"), Frame, Description);
			bPassed = false;
		}
	}

	void Capture(const TCHAR* Name, bool bPanel = true)
	{
		Require(Panel.IsOpen() == bPanel && PC.bShowMouseCursor == bPanel, TEXT("UI and mouse state"));
		Require(Player.IsHidden() == bPanel && Player.GetActorEnableCollision() != bPanel, TEXT("pawn visibility and collision"));
		Require((PC.GetViewTarget() == &Player) != bPanel, TEXT("camera target"));
		Require(Panel.HasModel() == (bPanel && FDepotMotion::HasLocalTracks()), TEXT("preview model lifetime"));

		const FString Path = FPaths::ProjectSavedDir() / TEXT("Review") / (FString(TEXT("Armory")) + Name + TEXT(".png"));
		FScreenshotRequest::RequestScreenshot(Path, true, false);
		UE_LOG(LogTemp, Display, TEXT("ArmoryTest [%d] %s, id=%s, parts=%d"), Frame, Name, *Panel.Data.Stats.Id, Panel.Data.Selected.Num());
	}

	void Click(float X, float Y)
	{
		const FGeometry Geometry = Panel.GetCachedGeometry();
		const FVector2D Size = Geometry.GetLocalSize();
		const float Scale = FMath::Min(Size.X / 1600., Size.Y / 900.);
		const FVector2D Point = Geometry.LocalToAbsolute(Size * .5 + FVector2D(X - 800, Y - 450) * Scale);
		const TSet<FKey> Keys{EKeys::LeftMouseButton};
		const FPointerEvent Event(0, Point, Point, Keys, EKeys::LeftMouseButton, 0, FModifierKeysState());
		Panel.OnMouseButtonDown(Geometry, Event);
		Panel.OnMouseButtonUp(Geometry, Event);
	}

	void Key(FKey Button, bool bDown)
	{
		const auto Device = FInputDeviceId::CreateFromInternalId(0);
		const FInputKeyEventArgs Input(nullptr, Device, Button, bDown ? IE_Pressed : IE_Released,
			bDown ? 1.f : 0.f, false, FPlatformTime::Cycles64());
		PC.InputKey(Input);
	}

	void CheckEquipment(const TCHAR* Id, int32 Slot = 0)
	{
		const auto& Actual = Player.WeaponComp->Stats;
		const auto& Draft = Panel.Data.Stats;
		Require(Actual.Id == Id && Actual.Instance == Draft.Instance && Player.WeaponComp->Slot == Slot, TEXT("range weapon identity"));
		Require(Actual.EquippedParts.Num() == Panel.Data.Selected.Num(), TEXT("range attachment count"));
		for (const auto& Pair : Panel.Data.Selected)
		{
			Require(Actual.EquippedParts.Contains(FName(*Pair.Value)), *Pair.Value);
		}
		Require(Actual.Magazine == Draft.Magazine && Player.Ammo == Actual.Magazine, TEXT("trial ammunition"));
		Require(Actual.Kick == Draft.Kick && Actual.AdsTime == Draft.AdsTime, TEXT("trial modifiers"));
	}

	void Fit(const TCHAR* Slot, const TCHAR* Part)
	{
		Panel.Activate(FString(TEXT("slot:")) + Slot);
		Panel.Activate(FString(TEXT("part:")) + Part);
		Require(Panel.Data.Selected.FindRef(Slot) == Part, Part);
		Panel.Activate(TEXT("apply"));
	}

	struct FTrial
	{
		const TCHAR* Gun;
		const TCHAR* Slot;
		const TCHAR* Part;
	};

	inline static constexpr FTrial Trials[] = {
		{TEXT("standard"), TEXT("muzzle"), TEXT("muzzle-comp")},
		{TEXT("sks"), nullptr, nullptr},
		{TEXT("sks"), TEXT("body"), TEXT("body-advanced-sks")},
		{TEXT("heavy"), TEXT("muzzle"), TEXT("muzzle-flash")},
		{TEXT("m249"), TEXT("mag"), TEXT("mag-m249")},
		{TEXT("awm"), TEXT("optic"), TEXT("optic-8x")},
		{TEXT("standard"), TEXT("muzzle"), TEXT("muzzle-suppressor")}
	};
	static constexpr int32 PassFrames = 90;

	int32 CountCameras() const
	{
		int32 Count = 0;
		for (TActorIterator<ACameraActor> It(Player.GetWorld()); It; ++It)
		{
			++Count;
		}
		return Count;
	}

	void RunPass(int32 Pass, int32 Baseline)
	{
		const int32 Index = (Pass - 1) % UE_ARRAY_COUNT(Trials);
		const FTrial& Trial = Trials[Index];
		switch (Frame)
		{
		case 0:
			Require(Panel.IsOpen() && Panel.HasModel() == FDepotMotion::HasLocalTracks(), TEXT("live preview before trial"));
			Panel.Activate(TEXT("guns"));
			Panel.Activate(FString(TEXT("gun:")) + Trial.Gun);
			Panel.Activate(TEXT("build"));
			Panel.Activate(TEXT("clear"));
			if (Trial.Slot)
			{
				Fit(Trial.Slot, Trial.Part);
			}
			break;
		case 10:
			Require(Panel.Data.Stats.Id == Trial.Gun && Panel.HasModel() == FDepotMotion::HasLocalTracks(), TEXT("gun preview selected"));
			Panel.Activate(TEXT("trial"));
			break;
		case 25:
			CheckEquipment(Trial.Gun);
			Require(!Panel.IsOpen() && !Panel.HasModel() && PC.GetViewTarget() == &Player, TEXT("trial camera restored"));
			Require(CountCameras() == Baseline, TEXT("preview camera released"));
			Player.SetActorLocation({720., 0., Player.GetActorLocation().Z}, false, nullptr, ETeleportType::TeleportPhysics);
			PC.SetControlRotation(FRotator::ZeroRotator);
			Player.LastPlayerShot = {};
			break;
		case 44:
		case 45:
		{
			FKey Fire;
			if (Player.InputContext)
			{
				for (const auto& Mapping : Player.InputContext->GetMappings())
				{
					if (Mapping.Action && Mapping.Action->GetFName() == TEXT("IA_Fire") && !Mapping.Key.IsGamepadKey())
					{
						Fire = Mapping.Key;
						break;
					}
				}
			}
			Require(Fire.IsValid(), TEXT("fire binding"));
			if (Fire.IsValid())
			{
				Key(Fire, Frame == 44);
			}
			break;
		}
		case 62:
			Require(Player.Ammo == Player.WeaponComp->Stats.Magazine - 1, TEXT("one trial shot"));
			Require(Player.LastPlayerShot.bBlockingHit && !Player.LastPlayerShot.bStartPenetrating, TEXT("shot reached range"));
			Key(ADepotRange::ArmoryKey, true);
			break;
		case 63:
			Key(ADepotRange::ArmoryKey, false);
			break;
		case PassFrames - 1:
		{
			Require(Panel.IsOpen() && PC.bShowMouseCursor && Panel.HasModel() == FDepotMotion::HasLocalTracks(), TEXT("returned to preview"));
			Require(CountCameras() == Baseline + 1, TEXT("single preview camera"));
			Require(Panel.Data.Stats.Id == Trial.Gun && Panel.Data.Selected.Num() == (Trial.Part ? 1 : 0), TEXT("restored trial"));
			Require(!Trial.Part || Panel.Data.Selected.FindRef(Trial.Slot) == Trial.Part, TEXT("no stale attachment"));
			Require(Range.PlayerEquipment.Slots[1].Stats.IsScoped(), TEXT("second weapon preserved"));
			const double Memory = double(FPlatformMemory::GetStats().UsedPhysical) / (1024. * 1024.);
			UE_LOG(LogTemp, Display, TEXT("ArmoryPass %d %s cameras=%d components=%d resident=%.1f MiB"), Pass,
				Trial.Gun, CountCameras(), Player.GetComponents().Num(), Memory);
			break;
		}
		default:
			break;
		}
	}

	void Run()
	{
		const auto& Data = Panel.Data;
		const auto& Stats = Data.Stats;
		switch (Frame)
		{
		case 0:
			Require(Range.PlayerEquipment.IsEmpty() && !Player.HasWeapon(), TEXT("unarmed can enter armory"));
			Require(IFileManager::Get().MakeDirectory(*(FPaths::ProjectSavedDir() / TEXT("Review")), true), TEXT("capture directory"));
			Require(Panel.IsOpen() && Stats.Id == TEXT("standard") && Data.Selected.IsEmpty(), TEXT("factory start"));
			break;
		case 15:
			Capture(TEXT("Initial"));
			break;
		case 20:
			Click(920, 222);
			break;
		case 24:
			Click(201, 492);
			break;
		case 27:
			Require(Stats.HasOptic() && Stats.EquippedParts.Contains(TEXT("optic-redDot")), TEXT("red dot preview"));
			Capture(TEXT("RedDot"));
			break;
		case 30:
			Panel.Activate(TEXT("back"));
			Require(Data.Selected.IsEmpty() && !Stats.HasOptic(), TEXT("cancel optic preview"));
			break;
		case 32:
			Fit(TEXT("optic"), TEXT("optic-redDot"));
			Panel.Activate(TEXT("slot:grip"));
			Panel.Activate(TEXT("part:grip-vertical"));
			break;
		case 39:
			Require(Stats.Kick < Data.Factory.Kick && Stats.EquippedParts.Contains(TEXT("grip-vertical")), TEXT("grip changes recoil"));
			Capture(TEXT("Grip"));
			break;
		case 42:
			Panel.Activate(TEXT("apply"));
			Panel.Activate(TEXT("stats"));
			break;
		case 48:
			Capture(TEXT("Stats"));
			break;
		case 51:
			Panel.Activate(TEXT("plans"));
			Panel.Activate(TEXT("save"));
			Require(Data.HasSaved(), TEXT("saved preset"));
			break;
#if PLATFORM_WINDOWS
		case 53:
		{
			// Block replacement of the isolated test preset without changing the live player's files.
			const FString Path = FPaths::ProjectSavedDir() / TEXT("ArmoryTest/preset-standard.json");
			const FString FullPath = IFileManager::Get().ConvertToAbsolutePathForExternalAppForRead(*Path);
			FArmoryData Probe = Data;
			Require(Probe.Reset(), TEXT("empty replacement draft"));
			auto File = ::CreateFileW(*FullPath, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
			Require(File != INVALID_HANDLE_VALUE, TEXT("block preset replacement"));
			if (File != INVALID_HANDLE_VALUE)
			{
				Require(!Probe.Save(), TEXT("occupied preset reports failure"));
				::CloseHandle(File);
				Require(Probe.Restore() && Probe.Selected.OrderIndependentCompareEqual(Data.Selected), TEXT("original preset survived"));
				Require(Probe.Reset() && Probe.Save() && Probe.Restore() && Probe.Selected.IsEmpty(), TEXT("replacement after unlock"));
				Require(Panel.Data.Save(), TEXT("restore two-part preset"));
			}
			break;
		}
#endif
		case 56:
			Capture(TEXT("Plans"));
			break;
		case 58:
			Panel.Activate(TEXT("clear"));
			Require(Data.Selected.IsEmpty() && Stats.Kick == Data.Factory.Kick, TEXT("reset factory stats"));
			Panel.Activate(TEXT("restore"));
			Require(Data.Selected.Num() == 2 && Stats.EquippedParts.Contains(TEXT("optic-redDot")), TEXT("restore red dot"));
			Require(Stats.EquippedParts.Contains(TEXT("grip-vertical")) && Stats.Kick < Data.Factory.Kick, TEXT("restore grip"));
			Panel.Activate(TEXT("build"));
			break;
		case 65:
		case 154:
			Click(143, 843);
			Require(Panel.bWantsTrial, TEXT("trial button hit test"));
			break;
		case 95:
			CheckEquipment(TEXT("standard"));
			Capture(TEXT("Range"), false);
			break;
		case 101:
		case 190:
		case 360:
		case 460:
			Key(ADepotRange::ArmoryKey, true);
			break;
		case 102:
		case 191:
		case 361:
		case 461:
			Key(ADepotRange::ArmoryKey, false);
			break;
		case 107:
			Require(Data.Selected.Num() == 2, TEXT("standard draft after range"));
			CheckEquipment(TEXT("standard"));
			Capture(TEXT("Return"));
			break;
		case 111:
			Panel.Activate(TEXT("guns"));
			break;
		case 117:
			Capture(TEXT("Guns"));
			break;
		case 120:
			Panel.Activate(TEXT("gun:sks"));
			Panel.Activate(TEXT("build"));
			break;
		case 127:
			Require(Stats.IsWood() && !Data.OpenSlots().Contains(TEXT("barrel")), TEXT("wood SKS locked barrel"));
			Capture(TEXT("Wood"));
			break;
		case 130:
			Fit(TEXT("body"), TEXT("body-advanced-sks"));
			Require(Stats.IsAdvanced() && Data.OpenSlots().Contains(TEXT("barrel")), TEXT("advanced SKS unlock"));
			Fit(TEXT("barrel"), TEXT("barrel-long-sks"));
			Fit(TEXT("optic"), TEXT("optic-37"));
			break;
		case 141:
			Capture(TEXT("Advanced"));
			break;
		case 145:
			Panel.Activate(TEXT("slot:body"));
			Panel.Activate(TEXT("part:"));
			Require(Stats.IsWood() && Stats.IsScoped() && !Data.Selected.Contains(TEXT("barrel")), TEXT("remove advanced body"));
			Panel.Activate(TEXT("back"));
			Require(Stats.IsAdvanced() && Data.Selected.Num() == 3 && Data.Selected.Contains(TEXT("barrel")), TEXT("cancel SKS body change"));
			break;
		case 184:
			CheckEquipment(TEXT("sks"));
			Require(Player.WeaponComp->Stats.IsAdvanced() && Player.WeaponComp->Stats.IsScoped(), TEXT("range SKS body and scope"));
			Capture(TEXT("RangeSKS"), false);
			break;
		case 196:
			CheckEquipment(TEXT("sks"));
			Capture(TEXT("ReturnSKS"));
			break;
		case 200:
			Panel.Activate(TEXT("guns"));
			Panel.Activate(TEXT("gun:heavy"));
			break;
		case 207:
			Require(Stats.Id == TEXT("heavy") && Data.Selected.IsEmpty(), TEXT("heavy factory"));
			Capture(TEXT("Heavy"));
			break;
		case 209:
			Panel.Activate(TEXT("gun:m249"));
			Panel.Activate(TEXT("build"));
			break;
		case 216:
			Require(Stats.Id == TEXT("m249") && !Stats.IsBoxMagazine(), TEXT("M249 factory"));
			Capture(TEXT("M249"));
			break;
		case 220:
			Fit(TEXT("mag"), TEXT("mag-m249"));
			break;
		case 226:
			Require(Stats.IsBoxMagazine() && Stats.Magazine < Data.Factory.Magazine, TEXT("M249 magazine"));
			Capture(TEXT("M249Mag"));
			break;
		case 230:
			Panel.Activate(TEXT("guns"));
			Panel.Activate(TEXT("gun:awm"));
			Panel.Activate(TEXT("build"));
			break;
		case 237:
			Require(Stats.IsBolt() && !Stats.HasOptic(), TEXT("AWM factory"));
			Capture(TEXT("AWM"));
			break;
		case 240:
			Fit(TEXT("optic"), TEXT("optic-8x"));
			break;
		case 247:
			Require(Stats.HasFixedScope(), TEXT("AWM fixed scope"));
			Capture(TEXT("AWM8x"));
			break;
		case 250:
			Panel.Activate(TEXT("guns"));
			Panel.Activate(TEXT("gun:standard"));
			Panel.Activate(TEXT("build"));
			Require(Stats.Id == TEXT("standard") && Data.Selected.Num() == 2, TEXT("restore standard draft"));
			Require(Stats.EquippedParts.Contains(TEXT("optic-redDot")) && Stats.EquippedParts.Contains(TEXT("grip-vertical")), TEXT("draft parts"));
			Require(Player.WeaponComp->Stats.IsAdvanced(), TEXT("preview must not change the range loadout"));
			break;
		case 258:
			Capture(TEXT("Draft"));
			break;
		case 259:
			Fit(TEXT("patchTop"), TEXT("patchTop-xtm"));
			Fit(TEXT("patchLeft"), TEXT("patchLeft-kac"));
			Fit(TEXT("patchRight"), TEXT("patchRight-bcm"));
			Fit(TEXT("railLeft"), TEXT("railLeft-railscales"));
			Fit(TEXT("railRight"), TEXT("railRight-xtm"));
			Require(Data.Selected.Num() == 7, TEXT("independent rails and panels"));
			break;
		case 263:
			Capture(TEXT("Panels"));
			break;
		case 265:
		{
			FArmoryData Second = Data;
			Require(Second.Reset() && Second.SetPart(TEXT("optic"), TEXT("optic-37")), TEXT("prepare second rifle"));
			Second.Stats.Instance = TEXT("second-rifle");
			Range.PlayerEquipment.Slots[1].Stats = Second.Stats;
			Panel.Activate(TEXT("trial"));
			break;
		}
		case 275:
			CheckEquipment(TEXT("standard"));
			Key(EKeys::Two, true);
			break;
		case 277:
			Key(EKeys::Two, false);
			break;
		case 366:
			Require(Panel.IsOpen() && Stats.Instance == TEXT("second-rifle"), TEXT("return to second instance"));
			Require(Stats.IsScoped() && Data.Selected.Num() == 1, TEXT("import second rifle loadout"));
			CheckEquipment(TEXT("standard"), 1);
			Panel.Activate(TEXT("guns"));
			Panel.Activate(TEXT("gun:sks"));
			Require(Stats.IsWood() && Data.Selected.IsEmpty(), TEXT("second rifle has its own SKS draft"));
			Panel.Activate(TEXT("gun:standard"));
			Panel.Activate(TEXT("build"));
			Require(Stats.IsScoped(), TEXT("second draft preserved on model switch"));
			Fit(TEXT("grip"), TEXT("grip-vertical"));
			Panel.Activate(TEXT("trial"));
			break;
		case 376:
			CheckEquipment(TEXT("standard"), 1);
			Require(Range.PlayerEquipment.Slots[0].Stats.EquippedParts.Num() == 7, TEXT("first loadout preserved"));
			Require(Range.PlayerEquipment.Slots[0].Stats.Instance != Stats.Instance, TEXT("distinct rifle instances"));
			Key(EKeys::One, true);
			break;
		case 378:
			Key(EKeys::One, false);
			break;
		case 466:
		{
			Require(Panel.IsOpen() && Data.Selected.Num() == 7 && !Stats.IsScoped(), TEXT("return to first draft"));
			CheckEquipment(TEXT("standard"));
			Panel.Activate(TEXT("guns"));
			Panel.Activate(TEXT("gun:sks"));
			Require(Stats.IsAdvanced() && Stats.IsScoped(), TEXT("first rifle SKS draft preserved"));
			Panel.Activate(TEXT("gun:standard"));
			Panel.Activate(TEXT("build"));
			FArmoryData Probe = Data;
			FDepotStats Invalid = Stats;
			Invalid.EquippedParts.Add(TEXT("unknown-part"));
			Require(!Probe.Import(&Invalid), TEXT("unknown attachment reported"));
			Require(!Probe.SelectGun(TEXT("unknown-gun")), TEXT("unmapped weapon rejected"));
			Require(!FDepotEquipment::SupportsWeapon(TEXT("sksAdvanced")), TEXT("variant is not a standalone weapon"));
			break;
		}
		default:
			break;
		}
	}

	ADepotRange& Range;
	ADepotCharacter& Player;
	APlayerController& PC;
	SArmory& Panel;
	int32 Frame;
	bool bPassed = true;
};

void ADepotRange::TickArmoryTest(ADepotCharacter& Player, APlayerController& PC)
{
	constexpr int32 LastFrame = 468;
	bool bFailed = !Armory;
	if (Armory)
	{
		FArmoryTestStep Step{*this, Player, PC, *Armory, ArmoryTestFrame};
		if (TrialPass > 0)
		{
			Step.RunPass(TrialPass, SceneCameras);
		}
		else
		{
			Step.Run();
			if (ArmoryTestFrame == 0)
			{
				SceneCameras = Step.CountCameras() - 1;
				UE_LOG(LogTemp, Display, TEXT("ArmoryTest preview: %s"), FDepotMotion::HasLocalTracks() ? TEXT("3D") : TEXT("schematic"));
			}
		}
		bFailed = !Step.bPassed;
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("ArmoryTest failed to open: %s"), *Feedback);
	}

	const bool bPassEnded = TrialPass > 0 && ArmoryTestFrame >= FArmoryTestStep::PassFrames - 1;
	const bool bSuiteEnded = TrialPass == 0 && ArmoryTestFrame >= LastFrame;
	if (bSuiteEnded && !bFailed)
	{
		UE_LOG(LogTemp, Display, TEXT("ArmoryTest complete: unarmed start, dual rifle slots, independent drafts and five weapons"));
		int32 Seconds = 0;
		if (FParse::Value(FCommandLine::Get(), TEXT("ArmorySoakSeconds="), Seconds) && Seconds > 0)
		{
			TestDeadline = FPlatformTime::Seconds() + Seconds;
		}
	}

	if (bFailed || ((bPassEnded || bSuiteEnded) && FPlatformTime::Seconds() >= TestDeadline))
	{
		if (!bFailed && TrialPass > 0)
		{
			UE_LOG(LogTemp, Display, TEXT("ArmorySoak complete: %d trials"), TrialPass);
		}
		ArmoryTestFrame = INDEX_NONE;
		FPlatformMisc::RequestExit(false);
	}
	else if (bSuiteEnded || bPassEnded)
	{
		++TrialPass;
		ArmoryTestFrame = 0;
	}
	else
	{
		++ArmoryTestFrame;
	}
}
#endif
