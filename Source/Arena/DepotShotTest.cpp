#include "DepotShotTest.h"

#if WITH_EDITOR
#include "ArmoryData.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DepotCharacter.h"
#include "DepotMotion.h"
#include "DepotRange.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "InputAction.h"
#include "InputKeyEventArgs.h"
#include "InputMappingContext.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "UObject/Package.h"

struct FDepotShotScene
{
	const TCHAR* Name;
	const TCHAR* Gun;
	const TCHAR* Slot = nullptr;
	const TCHAR* Part = nullptr;
	bool bWall = false;
	bool bAddRedDot = false;
	bool bAdvanced = false;
};

struct FDepotShotTest
{
	inline static constexpr FDepotShotScene Cases[] = {
		{TEXT("standard"), TEXT("standard")},
		{TEXT("brake"), TEXT("standard"), TEXT("muzzle"), TEXT("muzzle-comp")},
		{TEXT("flash-hider"), TEXT("standard"), TEXT("muzzle"), TEXT("muzzle-flash")},
		{TEXT("suppressed"), TEXT("standard"), TEXT("muzzle"), TEXT("muzzle-suppressor")},
		{TEXT("red-dot"), TEXT("standard"), TEXT("optic"), TEXT("optic-redDot")},
		{TEXT("suppressed-aim"), TEXT("standard"), TEXT("muzzle"), TEXT("muzzle-suppressor"), false, true},
		{TEXT("wood"), TEXT("sks")},
		{TEXT("advanced"), TEXT("sks"), TEXT("body"), TEXT("body-advanced-sks")},
		{TEXT("heavy"), TEXT("heavy")},
		{TEXT("m249"), TEXT("m249"), TEXT("muzzle"), TEXT("muzzle-comp")},
		{TEXT("awm"), TEXT("awm")},
		{TEXT("wood-brake"), TEXT("sks"), TEXT("muzzle"), TEXT("muzzle-comp")},
		{TEXT("advanced-suppressed"), TEXT("sks"), TEXT("muzzle"), TEXT("muzzle-suppressor"), false, false, true},
		{TEXT("heavy-flash"), TEXT("heavy"), TEXT("muzzle"), TEXT("muzzle-flash")},
		{TEXT("m249-factory"), TEXT("m249")},
		{TEXT("awm-brake"), TEXT("awm"), TEXT("muzzle"), TEXT("muzzle-comp")},
		{TEXT("wall"), TEXT("standard"), nullptr, nullptr, true}
	};
	static constexpr int32 Warmup = 10;
	int32 FireFrame = 0, TrailFrame = 0, SmokeFrame = 0, FramesPerScene = 0;
	inline static const FVector Bullseye{3636., 0., 152.};
	static constexpr double LaneX = 720., WallOffset = 58., LongHit = 2500., CloseHit = 100.;
	static constexpr double DirectionMargin = .005, AttachmentTolerance = .05;

	void Check(bool bOK, const TCHAR* Description)
	{
		if(!bOK)
		{
			UE_LOG(LogTemp, Error, TEXT("ShotTest failed at frame %d: %s"), Frame, Description);
			bPassed = false;
		}
	}

	void Key(APlayerController& PC, FKey Button, bool bDown) const
	{
		const auto Device = FInputDeviceId::CreateFromInternalId(0);
		const FInputKeyEventArgs Input(nullptr, Device, Button, bDown ? IE_Pressed : IE_Released,
			bDown ? 1.f : 0.f, false, FPlatformTime::Cycles64());
		PC.InputKey(Input);
	}

	void Start(ADepotCharacter& Player, APlayerController& PC, ADepotRange& Range)
	{
		const double FrameSeconds = FApp::GetDeltaTime();
		FireFrame = FMath::Max(4, FMath::CeilToInt(.45 / FrameSeconds));
		TrailFrame = FireFrame + 1;
		SmokeFrame = FireFrame + FMath::Max(2, FMath::RoundToInt(.1 / FrameSeconds));
		FramesPerScene = SmokeFrame + FMath::Max(4, FMath::CeilToInt(.2 / FrameSeconds));
		bOriginalCursor = PC.bShowMouseCursor;
		Check(IFileManager::Get().MakeDirectory(*(FPaths::ProjectSavedDir() / TEXT("Review")), true), TEXT("capture directory"));
		Check(Data.Load(Range.LoadedBalancePath, nullptr), TEXT("factory catalogue"));
		if(Player.InputContext)
		{
			for(const auto& Mapping : Player.InputContext->GetMappings())
			{
				if(Mapping.Action && !Mapping.Key.IsGamepadKey())
				{
					if(Mapping.Action->GetFName() == TEXT("IA_Fire"))
					{
						FireKey = Mapping.Key;
					}
					else if(Mapping.Action->GetFName() == TEXT("IA_Aim"))
					{
						AimKey = Mapping.Key;
					}
				}
			}
		}
		Check(FireKey.IsValid() && AimKey.IsValid(), TEXT("fire and aim mappings"));
		PC.FlushPressedKeys();
		PC.bShowMouseCursor = false;
	}

	void Equip(ADepotCharacter& Player, APlayerController& PC, ADepotRange& Range, const FDepotShotScene& Scene)
	{
		Check(Data.SelectGun(Scene.Gun) && Data.Reset(), TEXT("select factory weapon"));
		if (Scene.bAdvanced)
		{
			Check(Data.SetPart(TEXT("body"), TEXT("body-advanced-sks")), TEXT("advanced chassis"));
		}
		if(Scene.Part)
		{
			Check(Data.SetPart(Scene.Slot, Scene.Part), Scene.Part);
		}
		if(Scene.bAddRedDot)
		{
			Check(Data.SetPart(TEXT("optic"), TEXT("optic-redDot")), TEXT("red dot with suppressor"));
		}

		if(bPassed)
		{
			Range.PlayerEquipment = {};
			Range.PlayerEquipment.Slots[0].Stats = Data.Stats;
			Range.Respawn(&Player);
			const FVector Lane(Scene.bWall ? Bullseye.X - WallOffset : LaneX, Bullseye.Y, Player.GetActorLocation().Z);
			Player.SetActorLocation(Lane, false, nullptr, ETeleportType::TeleportPhysics);
			PC.SetControlRotation((Bullseye - Player.EyesComp->GetComponentLocation()).Rotation());
			const auto& Actual = Player.WeaponComp->Stats;
			Check(Actual.Id == Scene.Gun && Actual.EquippedParts.Num() == Data.Selected.Num(), TEXT("weapon identity"));
			Check(!Scene.Part || Actual.EquippedParts.Contains(FName(Scene.Part)), TEXT("equipped part"));
			Check(Player.MotionView.IsValid() == FDepotMotion::HasLocalTracks(), TEXT("expected first-person model"));
			Check(Player.Ammo == Actual.Magazine && Player.Ammo > 0, TEXT("equipped and loaded"));
			UE_LOG(LogTemp, Display, TEXT("ShotTest %s model=%s"), Scene.Name,
				Player.MotionView.IsValid() ? TEXT("motion") : Actual.Marksman ? TEXT("legacy-sks") : TEXT("legacy-rifle"));
			Check(!Range.IsSafe(Player) && PC.GetViewTarget() == &Player && !PC.bShowMouseCursor, TEXT("range gameplay focus"));
			Ammo = Player.Ammo;
			Player.LastPlayerShot = {};
			if(Actual.HasOptic())
			{
				Key(PC, AimKey, true);
			}
		}
	}

	void Capture(const FDepotShotScene& Scene, const TCHAR* Phase) const
	{
		const FString Name = FString::Printf(TEXT("Shot-%s-%s.png"), Scene.Name, Phase);
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Review") / Name, false, false);
		UE_LOG(LogTemp, Display, TEXT("ShotTest [%d] %s"), Frame, *Name);
	}

	FVector VerifyLegacyExit(const USkeletalMeshComponent& GunComp, const FDepotStats& Stats)
	{
		const FVector Socket = FDepotMuzzle::LegacySocket(GunComp, Stats);
		const FString Adapter = FDepotMuzzle::ModelPath(Stats);
		const FName Barrel = Stats.Parts.Contains(TEXT("Long")) ? TEXT("Long") : TEXT("Barrel");
		const bool bFlash = Adapter.IsEmpty() && Stats.Parts.Contains(TEXT("Flash"));
		int32 Barrels = 0, Attachments = 0;
		FVector Exit = Socket;
		for(const USceneComponent* ChildComp : GunComp.GetAttachChildren())
		{
			const auto* PartComp = Cast<UStaticMeshComponent>(ChildComp);
			if(!PartComp || !PartComp->GetStaticMesh())
			{
				continue;
			}
			if(PartComp->ComponentHasTag(Barrel))
			{
				++Barrels;
			}
			const bool bAdapter = PartComp->ComponentHasTag(TEXT("DepotMuzzle"));
			if(!bAdapter && !PartComp->ComponentHasTag(TEXT("Flash")))
			{
				continue;
			}

			// Both legacy attachments extend along the gun's +Y axis after mounting.
			++Attachments;
			Check(PartComp->GetRelativeLocation().Equals(Socket, AttachmentTolerance), TEXT("legacy muzzle mount"));
			Check(bAdapter ? PartComp->GetStaticMesh()->GetOutermost()->GetName() == Adapter : bFlash, TEXT("legacy muzzle type"));
			const FVector End = PartComp->GetStaticMesh()->GetBoundingBox().Max;
			Exit.Y += bAdapter ? End.X : End.Y;
		}
		Check(Stats.Marksman ? !GunComp.GetSkeletalMeshAsset() && Barrels == 1 : GunComp.GetSkeletalMeshAsset() != nullptr, TEXT("legacy gun"));
		Check(Attachments == (!Adapter.IsEmpty() || bFlash ? 1 : 0), TEXT("legacy muzzle count"));
		return GunComp.GetComponentTransform().TransformPosition(Exit);
	}

	void Verify(ADepotCharacter& Player, APlayerController& PC, const FDepotShotScene& Scene)
	{
		Check(Player.Ammo == Ammo - 1, TEXT("one round fired"));
		const FHitResult& Hit = Player.LastPlayerShot;
		Check(Hit.bBlockingHit && !Hit.bStartPenetrating, TEXT("blocking shot"));
		// Wide hip cones can hit the lane floor before reaching the target boards.
		const bool bFloor = Hit.ImpactNormal.Z > .99 && FMath::Abs(Hit.ImpactPoint.Z) < 1.;
		Check(Scene.bWall ? Hit.Distance < CloseHit : Hit.Distance > LongHit || bFloor, TEXT("range to hit"));
		const FVector Ray = (Hit.ImpactPoint - Hit.TraceStart).GetSafeNormal();
		Check(Ray.Dot(Expected) >= FMath::Cos(AllowedAngle), TEXT("aim and shot direction"));

		auto* GunComp = Player.FirstGunComp.Get();
		const FVector Tip = FDepotMuzzle::World(Player);
		const auto& Camera = PC.PlayerCameraManager->GetCameraCacheView();
		const bool bLocalTracks = FDepotMotion::HasLocalTracks();
		const FVector Visible = bLocalTracks ? Camera.TransformWorldToFirstPerson(Tip, false) : Tip;
		const double Depth = (Visible - Camera.Location).Dot(Camera.Rotation.Vector());
		Check(!Visible.ContainsNaN() && Depth > 0., TEXT("visible muzzle in front of camera"));
		const auto& Stats = Player.WeaponComp->Stats;
		VerifyLegacyExit(*Player.WorldGunComp, Stats);
		if(!bLocalTracks)
		{
			Check(Tip.Equals(VerifyLegacyExit(*GunComp, Stats), AttachmentTolerance), TEXT("legacy muzzle exit"));
		}
		else
		{
			Check(GunComp->IsBoneHiddenByName(TEXT("Flash")), TEXT("authored flash hidden"));
			const bool bMuzzle = Scene.Slot && FCString::Strcmp(Scene.Slot, TEXT("muzzle")) == 0;
			const bool bNative = Stats.IsBolt() || Stats.Id == TEXT("m249");
			if (bNative)
			{
				Check(GunComp->IsBoneHiddenByName(TEXT("Muzzle")) == bMuzzle, TEXT("factory muzzle visibility"));
			}
			else
			{
				Check(GunComp->GetSkeletalMeshAsset()->GetName().StartsWith(TEXT("SK_Bare_")), TEXT("no integral muzzle"));
			}
			if (bMuzzle || !bNative)
			{
				const FString Package = FDepotMuzzle::ModelPath(Stats);
				int32 Matches = 0;
				for(const USceneComponent* ChildComp : GunComp->GetAttachChildren())
				{
					const auto* PartComp = Cast<UStaticMeshComponent>(ChildComp);
					if (!PartComp || !PartComp->GetStaticMesh())
					{
						continue;
					}
					const FString Name = PartComp->GetStaticMesh()->GetName();
					const bool bFactory = Name.StartsWith(TEXT("SM_FactoryMuzzle_"));
					if (bFactory || Name.StartsWith(TEXT("SM_mz_")))
					{
						++Matches;
						const bool bSelected = PartComp->GetStaticMesh()->GetOutermost()->GetName() == Package;
						Check(bMuzzle ? bSelected : bFactory, TEXT("factory and fitted muzzles are exclusive"));
						const FVector End(PartComp->GetStaticMesh()->GetBoundingBox().Max.X, 0., 0.);
						Check(Tip.Equals(PartComp->GetComponentTransform().TransformPosition(End), AttachmentTolerance), TEXT("attachment exit"));
					}
				}
				Check(Matches == 1, TEXT("single muzzle attachment"));
			}
		}
		if(!Scene.bWall)
		{
			Check((Hit.ImpactPoint - Visible).GetSafeNormal().Dot(Ray) > 1. - DirectionMargin, TEXT("tracer points downrange"));
		}
		UE_LOG(LogTemp, Display, TEXT("ShotTest %s: ammo=%d/%d visible=%s depth=%.2f hit=%s distance=%.1f"),
			Scene.Name, Player.Ammo, Ammo, *Visible.ToString(), Depth, *Hit.ImpactPoint.ToString(), Hit.Distance);
	}

	void Run(ADepotCharacter& Player, APlayerController& PC, ADepotRange& Range, const FDepotShotScene& Scene, int32 At)
	{
		if(At == 0)
		{
			Equip(Player, PC, Range, Scene);
		}
		else if(At == FireFrame - 1)
		{
			PC.SetControlRotation((Bullseye - Player.EyesComp->GetComponentLocation()).Rotation());
			Key(PC, FireKey, true);
		}
		else if(At == FireFrame)
		{
			// PC has processed the key event. InputFrame will resolve the shot later in this tick.
			Key(PC, FireKey, false);
			const bool bAiming = Player.WeaponComp->Stats.HasOptic();
			Check(!bAiming || (Player.Aim && Player.SightBlend() > .99f), TEXT("full red dot aim"));
			Check(!Scene.bWall || Player.LowReady > 0.f, TEXT("near-wall pose"));
			Expected = (Player.GetViewRotation().Quaternion() * Player.GetSightRotation()).GetForwardVector();
			AllowedAngle = (bAiming ? 0. : Player.GetHipSpreadRadians()) + DirectionMargin;
			Capture(Scene, TEXT("flash"));
		}
		else if(At == TrailFrame)
		{
			Verify(Player, PC, Scene);
			Capture(Scene, TEXT("trail"));
		}
		else if(At == SmokeFrame)
		{
			Check(Player.Ammo == Ammo - 1, TEXT("trigger released"));
			Capture(Scene, TEXT("smoke"));
			if(Player.WeaponComp->Stats.HasOptic())
			{
				Key(PC, AimKey, false);
			}
		}
	}

	void Tick(ADepotCharacter& Player, APlayerController& PC)
	{
		auto* Range = Player.GetWorld()->GetAuthGameMode<ADepotRange>();
		Check(Range != nullptr, TEXT("training range required"));
		if(Range && Frame == 0)
		{
			Start(Player, PC, *Range);
		}
		const int32 Elapsed = Frame - Warmup;
		const int32 Total = FramesPerScene * UE_ARRAY_COUNT(Cases);
		if(Range && bPassed && Elapsed >= 0 && Elapsed < Total)
		{
			Run(Player, PC, *Range, Cases[Elapsed / FramesPerScene], Elapsed % FramesPerScene);
		}

		if(!bPassed || Elapsed >= Total)
		{
			if(FireKey.IsValid())
			{
				Key(PC, FireKey, false);
			}
			if(AimKey.IsValid())
			{
				Key(PC, AimKey, false);
			}
			PC.FlushPressedKeys();
			PC.bShowMouseCursor = bOriginalCursor;
			if(bPassed)
			{
				constexpr int32 Count = UE_ARRAY_COUNT(Cases);
				UE_LOG(LogTemp, Display, TEXT("ShotTest complete: %d shots, %d captures, frame %d"), Count, 3 * Count, Frame);
			}
			FPlatformMisc::RequestExit(false);
		}
		++Frame;
	}

	FArmoryData Data;
	FKey FireKey, AimKey;
	FVector Expected = FVector::ZeroVector;
	double AllowedAngle = 0.;
	int32 Frame = 0, Ammo = 0;
	bool bPassed = true;
	bool bOriginalCursor = false;
};

void TickShotTest(ADepotCharacter& Player, APlayerController& PC)
{
	static FDepotShotTest Test;
	Test.Tick(Player, PC);
}
#endif
