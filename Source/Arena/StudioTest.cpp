#if WITH_EDITOR
#include "DepotTests.h"
#include "DepotCharacter.h"
#include "DepotMotion.h"
#include "Engine/StaticMesh.h"
#include "DepotRange.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "Misc/FileHelper.h"
#include "GameFramework/PlayerController.h"

void TickStudioTest(ADepotCharacter& Player, APlayerController& PC)
{
	static int32 Frame = 0;
	auto Mode = Player.GetWorld()->GetAuthGameMode<ADepotRange>();
	if(!Mode)
	{
		return;
	}
	if(Player.IsSwitching())
	{
		return;
	}
	++Frame;
	auto Key = [&](FKey K, bool Down)
	{
		PC.InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0), K, Down ? IE_Pressed : IE_Released, Down ? 1.f : 0.f, false,
									   FPlatformTime::Cycles64()));
	};
	auto& Gun = Player.WeaponComp->Stats;
	if(Frame == 4)
	{
		FDepotAimTuning Settings = Mode->Balance.AimCatalog.Resolve(TEXT("standard"), {}, 20.);
		ensureAlways(Settings.ExtraDelay == 10. && !Settings.Pattern.IsEmpty());
		Settings.SpringRate = 50.;
		Settings.SpringDamping = 1.;
		Settings.SpringY = 40.;
		Settings.HalfLife = 50.;
		Settings.ReturnY = 100.;
		const FVector2D Still = FVector2D::ZeroVector;

		// One degree at the first peak, 60 percent left while firing, no pulse before the shot.
		FDepotAimMotion Spring;
		Spring.Fire(Settings, 1., 0., .1, true, false);
		ensureAlways(Spring.Angle.IsZero() && Spring.OriginCm.IsZero());
		const double Peak = Spring.Advance(Settings, .02, Still, 0., 1., true).Y;
		ensureAlways(FMath::IsNearlyEqual(Peak, 1., 1.e-6));
		const double Rest = Peak + Spring.Advance(Settings, .6, Still, 0., 1., true).Y;
		ensureAlways(FMath::IsNearlyEqual(Rest, .6, 1.e-6));
		ensureAlways(Spring.Angle.IsZero() && Spring.OriginCm.IsZero());

		// Check each shot after the previous sway has settled, without releasing the trigger.
		FDepotAimMotion Burst;
		FDepotAimTuning BurstSettings = Settings;
		BurstSettings.PeakMs = 20.;
		BurstSettings.AdsRecover = 100.;
		BurstSettings.AdsX = BurstSettings.AdsY = 1.;
		BurstSettings.AdsLimitX = BurstSettings.AdsLimitY = 1.;
		BurstSettings.AdsCmX = BurstSettings.AdsCmY = 1.;
		for (int32 ShotIndex = 1; ShotIndex <= 8; ++ShotIndex)
		{
			Burst.Fire(BurstSettings, 1., 0., .1, true, true);
			const double ShotPeak = Burst.Advance(BurstSettings, .02, Still, 1., 0., true).Y;
			const bool bExpectSway = ShotIndex == 3 || ShotIndex == 6;
			ensureAlways(FMath::IsNearlyEqual(ShotPeak, 1., 1.e-6));
			ensureAlways(Burst.Angle.IsZero() != bExpectSway && Burst.OriginCm.IsZero() != bExpectSway);
			ensureAlways(Burst.CameraSway.Equals(FRotator(Burst.Angle.Y, Burst.Angle.X, 0.).Quaternion(), 1.e-8));
			ensureAlways(Burst.SightRotation().IsIdentity());
			const double Settled = ShotPeak + Burst.Advance(BurstSettings, .58, Still, 1., 0., true).Y;
			ensureAlways(FMath::IsNearlyEqual(Settled, .6, 1.e-6));
		}
		Burst.Advance(BurstSettings, .01, Still, 0., 1., false);
		Burst.Fire(BurstSettings, 1., 0., .1, true, true);
		ensureAlways(FMath::IsNearlyEqual(Burst.Advance(BurstSettings, .02, Still, 1., 0., true).Y, 1., 1.e-6));
		ensureAlways(Burst.Angle.IsZero() && Burst.OriginCm.IsZero() && Burst.CameraSway.IsIdentity());

		// Isolate recentering from spring motion.
		Settings.SpringY = 0.;
		FDepotAimMotion Recovery;
		Recovery.Fire(Settings, 1., 0., .1, false, false);
		ensureAlways(FMath::IsNearlyEqual(Recovery.Advance(Settings, .11, Still, 0., 1., false).Y, 1., 1.e-6));
		ensureAlways(FMath::IsNearlyEqual(Recovery.Advance(Settings, .05, Still, 0., 1., false).Y, -.5, 1.e-6));
		Recovery.Fire(Settings, 1., 0., .1, false, false);
		Recovery.Advance(Settings, .11, Still, 0., 1., true);
		ensureAlways(FMath::IsNearlyEqual(Recovery.Advance(Settings, 1., Still, 0., 1., false).Y, -1.5, 1.e-5));

		FDepotAimMotion Control;
		Control.Fire(Settings, 1., 0., .1, false, false);
		Control.Advance(Settings, .11, Still, 0., 1., true);
		FDepotAimMotion Partial = Control;
		const FVector2D Pan((Settings.OuterDeg + Settings.InnerDeg) * .5, 0.);
		Partial.Advance(Settings, .01, Pan, 0., 1., true);
		Partial.Advance(Settings, .01, Still, 0., 1., true);
		ensureAlways(FMath::IsNearlyEqual(Partial.Advance(Settings, 1., Still, 0., 1., false).Y, -.5, 1.e-5));
		FDepotAimMotion Drag = Control;
		Drag.Advance(Settings, .01, FVector2D(0., -.7), 0., 1., true);
		ensureAlways(FMath::IsNearlyEqual(Drag.Advance(Settings, 1., Still, 0., 1., false).Y, -.3, 1.e-5));

		Control.Advance(Settings, .01, FVector2D(Settings.OuterDeg + 1., 0.), 0., 1., true);
		Control.Fire(Settings, 1., 0., .1, false, false);
		Control.Advance(Settings, .2, Still, 0., 1., true);
		ensureAlways(Control.Advance(Settings, .5, Still, 0., 1., false).IsNearlyZero());
		Control.Fire(Settings, 1., 0., .1, false, false);
		Control.Advance(Settings, .11, Still, 0., 1., true);
		ensureAlways(FMath::IsNearlyEqual(Control.Advance(Settings, 1., Still, 0., 1., false).Y, -1., 1.e-5));

		Settings.BreathCamera = 50.;
		FDepotAimMotion Breath;
		Breath.Advance(Settings, .05, Still, 0., 1., false);
		ensureAlways(Breath.Angle.IsZero() && Breath.OriginCm.IsZero());
		Breath.Advance(Settings, .05, Still, 1., 1., false);
		FDepotAimMotion Held = Breath;
		Breath.Advance(Settings, .05, Still, 1., 1., false);
		Held.Advance(Settings, .05, Still, 1., .4, false);
		ensureAlways(!Breath.Angle.IsNearlyZero() && Held.Angle.Equals(Breath.Angle * .4, 1.e-6));
		ensureAlways(!Breath.OriginCm.IsNearlyZero() && Held.OriginCm.Equals(Breath.OriginCm * .4, 1.e-6));
		const FQuat FullBreath = FRotator(Breath.Angle.Y, Breath.Angle.X, 0.).Quaternion();
		const FQuat HalfBreath = FRotator(Breath.Angle.Y * .5, Breath.Angle.X * .5, 0.).Quaternion();
		ensureAlways(Breath.CameraSway.Equals(HalfBreath, 1.e-8));
		const FQuat HeldCamera = FRotator(Breath.Angle.Y * .2, Breath.Angle.X * .2, 0.).Quaternion();
		ensureAlways(Held.CameraSway.Equals(HeldCamera, 1.e-8));
		ensureAlways((Breath.CameraSway * Breath.SightRotation()).Equals(FullBreath, 1.e-8));
		Breath.Advance(Settings, .05, Still, 0., 1., false);
		ensureAlways(Breath.CameraSway.IsIdentity() && Breath.SightRotation().IsIdentity());

		// Match phase after half the time in disorder, then verify continuous normal motion.
		FDepotAimMotion Disordered = Breath;
		Disordered.Advance(Settings, .05, Still, 1., 6., false, 1.);
		Breath.Advance(Settings, .1, Still, 1., 1., false);
		ensureAlways(Disordered.Angle.Equals(Breath.Angle * 6., 1.e-6));
		ensureAlways(Disordered.OriginCm.Equals(Breath.OriginCm * 6., 1.e-6));
		Disordered.Advance(Settings, .05, Still, 1., 3.5, false, .5);
		Breath.Advance(Settings, .075, Still, 1., 1., false);
		ensureAlways(Disordered.Angle.Equals(Breath.Angle * 3.5, 1.e-6));
		ensureAlways(Disordered.OriginCm.Equals(Breath.OriginCm * 3.5, 1.e-6));
		Disordered.Advance(Settings, .05, Still, 1., 1., false);
		Breath.Advance(Settings, .05, Still, 1., 1., false);
		ensureAlways(Disordered.Angle.Equals(Breath.Angle, 1.e-6) && Disordered.CameraSway.Equals(Breath.CameraSway, 1.e-8));

		for(int FPS : {30, 45, 60, 120, 144})
		{
			for(double Period : {.095, .063, .24, .035})
			{
				FDepotCadence Timer;
				int32 Count = 0;
				for(int I = 0; I < 60 * FPS; ++I)
				{
					Timer.Advance(1. / FPS);
					if(Timer.IsReady())
					{
						Timer.Fired(Period);
						++Count;
					}
				}
				// The first tick fires at t=0. The last sample is one frame short of 60s.
				const double Last = (60 * FPS - 1) / double(FPS);
				ensureAlways(Count == 1 + FMath::FloorToInt(Last / Period + 1.e-7));
				ensureAlways(FMath::Abs(Count - 60. / Period) < 1.);
				UE_LOG(LogTemp, Display, TEXT("StudioTest %d fps %.3f sec %d shots"), FPS, Period, Count);
			}
		}
		ensureAlways(Gun.Damage == 45 && Gun.Magazine == 35 && Gun.Reserve == 90 && FMath::IsNearlyEqual(Gun.Kick, .383, 1.e-6));
		ensureAlways(FMath::IsNearlyEqual(Gun.AdsTime, .21, 1.e-6));
		ensureAlways(Player.HP == 150 && Player.MaxHealth == 150);
		ensureAlways(Gun.FalloffFirst == 10 && Gun.FalloffSecond == 30 && Gun.RetentionNear == 100 && Gun.RetentionMid == 90 &&
					 Gun.RetentionFar == 50);
		ensureAlways(Gun.DamageAt(0, false) == 45 && Gun.DamageAt(10, false) == 41 && Gun.DamageAt(20, false) == 41 && Gun.DamageAt(20, true) == 54 &&
					 Gun.DamageAt(30, false) == 23 && Gun.DamageAt(90, false) == 23);
		ensureAlways(FMath::IsNearlyEqual(Gun.RunToFireDelay, .12, 1.e-6) && Gun.HipSpreadBase == 2. && Gun.HipSpreadMax == 5. &&
					 Gun.HipSpreadRecoveryDelay == .15 && Gun.HipSpreadRecoverySpeed == 12.);
		ensureAlways(Player.Ammo == 35 && Player.Reserve == 90);
		const FString Dir = FPaths::ProjectSavedDir() / TEXT("StudioTest");
		ensureAlways(!Mode->Balance.Read(Dir / TEXT("bad-range.json")) && !Mode->Balance.Read(Dir / TEXT("bad-hp.json")) &&
					 Mode->Balance.MaxHealth == 150);
		const TCHAR* BadTypes[] = {TEXT("bad-mod-string.json"),	 TEXT("bad-mod-bool.json"),		  TEXT("bad-mod-null.json"),
								   TEXT("bad-base-string.json"), TEXT("bad-version-string.json"), TEXT("bad-old-version.json"),
								   TEXT("bad-reserve.json"),	 TEXT("bad-sks-mag.json")};
		for(auto File : BadTypes)
		{
			ensureAlways(FPaths::FileExists(Dir / File) && !Mode->Balance.Read(Dir / File));
		}
		ensureAlways(Mode->Balance.MaxHealth == 150 && Mode->Balance.Find(0, false) && Mode->Balance.Find(0, false)->Damage == 45);
		const FString BadPath = FPaths::ProjectSavedDir() / TEXT("StudioTest/rejected.json");
		ensureAlways(FFileHelper::SaveStringToFile(TEXT("{\"version\":3}"), *BadPath));
		ensureAlways(!Mode->Balance.Read(BadPath) && Mode->Balance.Find(0, false) && Mode->Balance.Find(0, false)->Damage == 45);
		UE_LOG(LogTemp, Display, TEXT("StudioTest override damage %d mag %d reserve %d kick %.3f"), Gun.Damage, Gun.Magazine, Gun.Reserve, Gun.Kick);
		Key(EKeys::LeftControl, true);
	}
	if(Frame == 15)
	{
		double Half = Player.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		ensureAlways(Player.bIsCrouched && Player.ChestPoint().Z - Player.GetActorLocation().Z < Half - Player.HeadZone);
		Key(EKeys::LeftControl, false);
		Key(EKeys::RightMouseButton, true);
	}
	if(Frame == 32)
	{
		Key(EKeys::Two, true);
	}
	if(Frame == 35)
	{
		ensureAlways(Gun.Marksman && Gun.IsScoped());
		ensureAlways(Mode->Selected == 1);
		Key(EKeys::Two, false);
		Key(EKeys::RightMouseButton, false);
		Key(EKeys::One, true);
	}
	if(Frame == 40)
	{
		Key(EKeys::One, false);
		Key(EKeys::LeftMouseButton, true);
	}
	if(Frame == 43)
	{
		Key(EKeys::LeftMouseButton, false);
		ensureAlways(Player.Ammo == 34);
		Player.HP = 117;
	}
	if(Frame == 46)
	{
		ensureAlways(Player.Ammo == 34 && Player.HP == 117);
		ensureAlways(!Gun.Marksman && !Gun.IsScoped());
	}
	auto Capture = [](FString Name) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / Name + TEXT(".png"), true, false); };
	auto CheckParts = [](USkeletalMeshComponent* Root, int Expected)
	{
		int Count = 0;
		for(auto C : Root->GetAttachChildren())
		{
			if(C->ComponentHasTag(TEXT("Kit")))
			{
				++Count;
				auto Part = Cast<UStaticMeshComponent>(C);
				ensureAlways(Part && Part->GetStaticMesh() && !Part->IsCollisionEnabled());
			}
			else
			{
				ensureAlways(!C->ComponentHasTag(TEXT("DepotOptic")) || Expected == 4);
			}
		}
		ensureAlways(Count == Expected);
	};
	if(Frame == 48)
	{
		Key(EKeys::Two, true);
	}
	if(Frame == 49)
	{
		Key(EKeys::Two, false);
	}
	if(Frame == 54)
	{
		CheckParts(Player.FirstGunComp, Player.MotionView ? 3 : 8);
		CheckParts(Player.WorldGunComp, 8);
		ensureAlways(Player.Ammo == 20 && Player.Reserve == 60);
		ensureAlways(Gun.Marksman && Gun.IsScoped() && Gun.Magazine == 20 && Gun.Reserve == 60 && Gun.Damage == 48);
		ensureAlways(FMath::IsNearlyEqual(Gun.AdsTime, .3528, 1.e-6) && FMath::IsNearlyEqual(Gun.AimKick, .175, 1.e-6));
		ensureAlways(FMath::IsNearlyEqual(Gun.RunToFireDelay, .198, 1.e-6) && FMath::IsNearlyEqual(Gun.AimSpeed, 165.5, 1.e-6) &&
					 FMath::IsNearlyEqual(Gun.Kick, .88, 1.e-6) && Gun.FalloffFirst == 55 && Gun.FalloffSecond == 75);
		Mode->FeedbackUntil = 0;
		PC.SetControlRotation(FRotator::ZeroRotator);
	}
	if(Frame == 62 || Frame == 289)
	{
		for(auto Actor : Mode->Fighters)
		{
			if(Frame == 289 && Actor == &Player)
			{
				continue;
			}
			USkeletalMeshComponent* Body = Actor == &Player ? Actor->ArmsComp.Get() : Actor->GetMesh();
			auto Rifle = Actor == &Player ? Actor->FirstGunComp.Get() : Actor->WorldGunComp.Get();
			const FVector Finger = Body->GetSocketLocation(TEXT("index_01_l"));
			if(Actor == &Player && Player.MotionView)
			{
				TSet<FName> Mounted;
				for(USceneComponent* ChildComp : Rifle->GetAttachChildren())
				{
					auto* PartComp = Cast<UStaticMeshComponent>(ChildComp);
					if(!PartComp || !PartComp->ComponentHasTag(TEXT("Kit")) || !PartComp->GetStaticMesh())
					{
						continue;
					}

					const FName PartName = PartComp->GetStaticMesh()->GetFName();
					Mounted.Add(PartName);
					if(PartName == TEXT("SM_fg_rvg"))
					{
						const FVector Index = PartComp->GetComponentTransform().InverseTransformPosition(Finger);
						const FBox Bounds = PartComp->GetStaticMesh()->GetBoundingBox();
						UE_LOG(LogTemp, Display, TEXT("Studio grip index %s, bounds %s"), *Index.ToString(), *Bounds.ToString());
						ensureAlways(Bounds.ExpandBy(3.).IsInside(Index));
					}
				}

				ensureAlways(Mounted.Contains(TEXT("SM_Clear_sb_pmii")));
				ensureAlways(Mounted.Contains(TEXT("SM_fg_rvg")));
				ensureAlways(Mounted.Contains(TEXT("SM_mz_a2")));
			}
			else
			{
				const FVector Index = Rifle->GetComponentTransform().InverseTransformPosition(Finger);
				ensureAlways(FMath::Abs(Index.Y - 32.) < 2. && FMath::Abs(Index.Z - 2.) < 2.);
			}
			break;
		}
	}
	if(Frame == 62)
	{
		Capture(TEXT("SKS-Hip"));
	}
	if(Frame == 64)
	{
		Key(EKeys::RightMouseButton, true);
	}
	if(Frame == 89 || Frame == 109)
	{
		FVector SightError;
		if(Player.MotionView)
		{
			SightError = Player.MotionView->MeasureSight(Player).GetLocation();
		}
		else
		{
			const FVector Sight = Player.FirstGunComp->GetComponentTransform().TransformPosition(Player.SightPoint());
			const FVector Local = Player.EyesComp->GetComponentTransform().InverseTransformPosition(Sight);
			SightError = Player.GetSightRotation().UnrotateVector(Local);
		}

		UE_LOG(LogTemp, Display, TEXT("Studio sight %dx %s"), Player.ScopePower, *SightError.ToString());
		ensureAlways(FMath::Abs(SightError.Y) + FMath::Abs(SightError.Z) < .2f * Player.BreathSwayScale());
		ensureAlways(Player.ScopePower == (Frame == 89 ? 3 : 7));
		Capture(Frame == 89 ? TEXT("SKS-3x") : TEXT("SKS-7x"));
	}
	if(Frame >= 90 && Frame < 98)
	{
		Key(EKeys::MouseScrollUp, Frame % 2 == 0);
	}
	if(Frame == 111)
	{
		Key(EKeys::LeftMouseButton, true);
	}
	if(Frame == 129)
	{
		Key(EKeys::LeftMouseButton, false);
		Key(EKeys::RightMouseButton, false);
		ensureAlways(Player.Ammo == 19);
	}
	if(Frame == 130)
	{
		Key(EKeys::R, true);
	}
	if(Frame == 131)
	{
		Key(EKeys::R, false);
	}
	if(Frame == 193)
	{
		Capture(TEXT("SKS-Reload"));
	}
	if(Frame == 267)
	{
		ensureAlways(Player.Ammo == 20);
		// Bots keep the factory Studio weapon; the player is driven by PlayerEquipment.
		Mode->Balance.Bot = Mode->Balance.Range[1];
		for(auto Button : Mode->Buttons)
		{
			if(Button->Team == 0 && Button->Action == ERangeAction::Refresh)
			{
				Mode->Activate(Button);
			}
		}
	}
	if(Frame == 270)
	{
		for(auto Bot : Mode->Fighters)
		{
			if(Bot != &Player)
			{
				CheckParts(Bot->WorldGunComp, 8);
				const FVector Position = Player.GetActorLocation() + FVector(131, 0, 0);
				Bot->SetActorLocationAndRotation(Position, FRotator(0, 90, 0));
				Bot->GetController()->SetControlRotation(FRotator(0, 90, 0));
				break;
			}
		}
		Mode->FeedbackUntil = 0;
		PC.SetControlRotation(FRotator(-7, 17, 0));
		Key(EKeys::One, true);
	}
	if(Frame == 271)
	{
		Key(EKeys::One, false);
	}
	if(Frame == 289)
	{
		Capture(TEXT("SKS-Bot"));
	}
	if(Frame == 313)
	{
		Mode->Balance.Bot = Mode->Balance.Range[0];
		for(auto Bot : Mode->Fighters)
		{
			if(Bot != &Player)
			{
				Bot->ConfigureWeapon();
			}
		}
	}
	static TWeakObjectPtr<ADepotCharacter> Target;
	static int32 SprintAmmo = 0;
	static int32 SemiAmmo = 0;
	static int32 StandardAmmoBeforeSwitch = 0;
	static float SpreadBeforeAds = 0;
	static float SpreadAfterHip = 0;
	if(Frame == 344)
	{
		Key(EKeys::One, true);
		Key(EKeys::RightMouseButton, true);
		for(auto Button : Mode->Buttons)
		{
			if(Button->Team == 1 && Button->Action == ERangeAction::Refresh)
			{
				Mode->Activate(Button);
			}
		}
		Player.SetActorLocation(Player.GetActorLocation() + FVector(420, 0, 0));
		PC.SetControlRotation(FRotator(-1.5, 0, 0));
		for(auto Bot : Mode->Fighters)
		{
			if(Bot->Team() == 1)
			{
				Target = Bot;
				const double Radius = Bot->GetCapsuleComponent()->GetScaledCapsuleRadius();
				Bot->SetActorLocation(Player.GetActorLocation() + FVector(2000 + Radius, 0, 0));
				break;
			}
		}
		ensureAlways(Target.IsValid() && Target->HP == 150);
		if(Target.IsValid())
		{
			const float Half = Target->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			const FVector Base = Target->GetActorLocation();
			ensureAlways(Target->HitZoneAt(Base + FVector(0, 0, Half - Target->HeadZone * .5f)) == EDepotHitZone::Head);
			ensureAlways(Target->HitZoneAt(Base + FVector(0, 0, Half - Target->HeadZone - Target->ChestZone * .5f)) == EDepotHitZone::Chest);
			ensureAlways(Target->HitZoneAt(Base + FVector(0, 0, Half - Target->HeadZone - Target->ChestZone - Target->AbdomenZone * .5f)) ==
						 EDepotHitZone::Abdomen);
			ensureAlways(Target->HitZoneAt(Base + FVector(0, 0, -Half * .5f)) == EDepotHitZone::Limb);
		}
	}
	if(Frame == 345)
	{
		Key(EKeys::One, false);
	}
	if(Frame == 354)
	{
		Key(EKeys::LeftMouseButton, true);
	}
	if(Frame == 355)
	{
		Key(EKeys::LeftMouseButton, false);
	}
	if(Frame == 357)
	{
		const auto& Hit = Player.LastPlayerShot;
		ensureAlways(Target.IsValid() && Hit.GetActor() == Target.Get() && FMath::Abs(Hit.Distance - 2000) < 2 && Target->HP == 109);
		ensureAlways(Mode->HitSummary.StartsWith(TEXT("腹部")));
		UE_LOG(LogTemp, Display, TEXT("StudioTest shot %.2f m, %s"), Hit.Distance * .01, *Mode->HitSummary);
	}
	if(Frame == 359)
	{
		Capture(TEXT("Range-Damage"));
	}
	// A second press at the same range, this time above the capsule's head threshold.
	if(Frame == 358)
	{
		PC.SetControlRotation(FRotator(.14, 0, 0));
	}
	if(Frame == 379)
	{
		// Re-align after accumulated recoil so the third headshot lands.
		PC.SetControlRotation(FRotator(.14, 0, 0));
	}
	if(Frame == 362 || Frame == 374 || Frame == 380)
	{
		Key(EKeys::LeftMouseButton, true);
	}
	if(Frame == 363 || Frame == 375 || Frame == 381)
	{
		Key(EKeys::LeftMouseButton, false);
	}
	if(Frame == 366 || Frame == 378 || Frame == 390)
	{
		const auto& Hit = Player.LastPlayerShot;
		ensureAlways(Target.IsValid() && Hit.GetActor() == Target.Get() && Target->HP == (Frame == 366 ? 55 : Frame == 378 ? 1 : 0));
		ensureAlways(Mode->HitSummary.StartsWith(TEXT("头部")));
		UE_LOG(LogTemp, Display, TEXT("StudioTest shot %.2f m, %s"), Hit.Distance * .01, *Mode->HitSummary);
	}
	if(Frame == 400)
	{
		Key(EKeys::RightMouseButton, false);
	}
	if(Frame == 405)
	{
		Key(EKeys::W, true);
		Key(EKeys::LeftShift, true);
	}
	if(Frame == 425)
	{
		SprintAmmo = Player.Ammo;
		ensureAlways(Player.SprintToFire == 0.f && FMath::IsNearlyEqual(Player.HipSpread, Player.WeaponComp->Stats.HipSpreadBase, 1.e-4));
	}
	if(Frame == 426)
	{
		Key(EKeys::LeftMouseButton, true);
	}
	if(Frame == 428)
	{
		UE_LOG(LogTemp, Display, TEXT("StudioTest sprint delay %.3f ammo %d"), Player.SprintToFire, Player.Ammo);
		ensureAlways(Player.SprintToFire > 0.f && Player.Ammo == SprintAmmo);
	}
	if(Frame == 450)
	{
		UE_LOG(LogTemp, Display, TEXT("StudioTest sprint shot ammo %d/%d spread %.3f/%.3f"), Player.Ammo, SprintAmmo, Player.HipSpread,
			   Player.WeaponComp->Stats.HipSpreadBase);
		ensureAlways(Player.Ammo < SprintAmmo && Player.HipSpread > Player.WeaponComp->Stats.HipSpreadBase);
		SpreadAfterHip = Player.HipSpread;
	}
	if(Frame == 451)
	{
		Key(EKeys::LeftMouseButton, false);
	}
	if(Frame == 452)
	{
		Key(EKeys::W, false);
		Key(EKeys::LeftShift, false);
	}
	if(Frame == 460)
	{
		Key(EKeys::RightMouseButton, true);
	}
	if(Frame == 490)
	{
		ensureAlways(Player.Aim && Player.HipSpread < SpreadAfterHip && Player.HipSpread >= Player.WeaponComp->Stats.HipSpreadBase);
		SpreadBeforeAds = Player.HipSpread;
		Key(EKeys::LeftMouseButton, true);
	}
	if(Frame == 492)
	{
		Key(EKeys::LeftMouseButton, false);
		ensureAlways(Player.HipSpread <= SpreadBeforeAds + 1.e-4f);
		UE_LOG(LogTemp, Display, TEXT("StudioTest sprint-to-fire and hip spread passed"));
	}
	if(Frame == 494)
	{
		Key(EKeys::RightMouseButton, false);
	}
	if(Frame == 496)
	{
		StandardAmmoBeforeSwitch = Player.Ammo;
		Key(EKeys::Two, true);
	}
	if(Frame == 497)
	{
		Key(EKeys::Two, false);
	}
	if(Frame == 505)
	{
		Key(EKeys::W, true);
		Key(EKeys::LeftShift, true);
	}
	if(Frame == 531)
	{
		SemiAmmo = Player.Ammo;
		ensureAlways(Player.WeaponComp->Stats.Marksman && Player.SprintToFire == 0.f);
		Key(EKeys::LeftMouseButton, true);
	}
	if(Frame == 532)
	{
		Key(EKeys::LeftMouseButton, false);
	}
	if(Frame == 534)
	{
		ensureAlways(Player.SprintToFire > 0.f && Player.Ammo == SemiAmmo);
	}
	if(Frame == 575)
	{
		ensureAlways(Player.Ammo == SemiAmmo - 1);
		UE_LOG(LogTemp, Display, TEXT("StudioTest semi-auto sprint-to-fire passed"));
	}
	if(Frame == 580)
	{
		Key(EKeys::LeftMouseButton, true);
	}
	if(Frame == 583)
	{
		UE_LOG(LogTemp, Display, TEXT("StudioTest switch pending marksman %d delay %.3f ammo %d run %.2f slide %.2f reload %.2f"),
			   Player.WeaponComp->Stats.Marksman, Player.SprintToFire, Player.Ammo, Player.GetVelocity().Size2D(), Player.Slide, Player.Reload);
		ensureAlways(Player.WeaponComp->Stats.Marksman && Player.SprintToFire > 0.f && Player.Ammo == SemiAmmo - 1);
		Key(EKeys::LeftMouseButton, false);
	}
	if(Frame == 584)
	{
		Key(EKeys::One, true);
	}
	if(Frame == 585)
	{
		Key(EKeys::One, false);
	}
	if(Frame == 589)
	{
		ensureAlways(!Player.WeaponComp->Stats.Marksman && Player.Ammo == StandardAmmoBeforeSwitch && Player.SprintToFire == 0.f);
		Key(EKeys::W, false);
		Key(EKeys::LeftShift, false);
		UE_LOG(LogTemp, Display, TEXT("StudioTest sprint-to-fire clear on switch passed"));
	}
	if(Frame == 592)
	{
		PC.SetControlRotation(FRotator::ZeroRotator);
		Key(EKeys::RightMouseButton, true);
		Key(EKeys::LeftShift, true);
	}
	if(Frame == 596)
	{
		ensureAlways(Player.Aim && Player.bHoldingBreath && Player.Breath < 100.f);
	}
	if(Frame == 600)
	{
		Player.Breath = .05f;
	}
	if(Frame == 603)
	{
		ensureAlways(Player.bBreathExhausted && !Player.bHoldingBreath && Player.Breath == 0.f && Player.BreathSwayScale() == 6.f);
		Key(EKeys::LeftShift, false);
	}
	if(Frame == 682)
	{
		ensureAlways(Player.bBreathExhausted && Player.Breath == 0.f);
	}
	if (Frame == 758)
	{
		ensureAlways(Player.BreathSwayScale() > 3.f && Player.BreathSwayScale() < 4.f);
	}
	if(Frame == 782)
	{
		ensureAlways(Player.bBreathExhausted && Player.Breath > 15.f && Player.Breath < 25.f);
		ensureAlways(Player.BreathSwayScale() == 1.f);
	}
	if(Frame == 1152)
	{
		ensureAlways(!Player.bBreathExhausted && Player.Breath == 100.f);
	}
	if(Frame == 1154)
	{
		Key(EKeys::LeftShift, true);
	}
	if(Frame == 1157)
	{
		ensureAlways(Player.bHoldingBreath && Player.BreathSwayScale() == .4f);
		Player.Breath = 50.f;
	}
	if(Frame == 1159)
	{
		Key(EKeys::LeftShift, false);
		Key(EKeys::Two, true);
	}
	if(Frame == 1160)
	{
		Key(EKeys::Two, false);
	}
	if(Frame == 1190)
	{
		ensureAlways(Player.WeaponComp->Stats.Marksman && !Player.bHoldingBreath && !Player.bBreathExhausted && Player.Breath > 50.f &&
					 Player.Breath < 100.f);
	}
	if(Frame == 1192)
	{
		Key(EKeys::LeftShift, true);
	}
	if(Frame == 1195)
	{
		ensureAlways(Player.bHoldingBreath && Player.Breath < 100.f);
	}
	if(Frame == 1196)
	{
		Key(EKeys::LeftShift, false);
		Key(EKeys::RightMouseButton, false);
		UE_LOG(LogTemp, Display, TEXT("StudioTest breath passed"));
	}
	if(Frame == 1198)
	{
		UE_LOG(LogTemp, Display, TEXT("StudioTest passed"));
	}
}
#endif
