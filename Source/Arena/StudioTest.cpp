#if WITH_EDITOR
#include "DepotTests.h"
#include "DepotCharacter.h"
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
	++Frame;
	auto Key = [&](FKey K, bool Down)
	{
		PC.InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0), K, Down ? IE_Pressed : IE_Released, Down ? 1.f : 0.f, false,
									   FPlatformTime::Cycles64()));
	};
	auto& Gun = Player.WeaponComp->Stats;
	if(Frame == 4)
	{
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
		ensureAlways(Gun.Damage == 45 && Gun.Magazine == 35 && FMath::IsNearlyEqual(Gun.Kick, .383, 1.e-6));
		ensureAlways(FMath::IsNearlyEqual(Gun.AdsTime, .21, 1.e-6));
		ensureAlways(Player.HP == 150 && Player.MaxHealth == 150);
		ensureAlways(Gun.bSteppedFalloff && Gun.FalloffFirst == 10 && Gun.FalloffSecond == 30 && Gun.RetentionNear == 100 && Gun.RetentionMid == 90 &&
					 Gun.RetentionFar == 50);
		ensureAlways(Gun.DamageAt(0, false) == 45 && Gun.DamageAt(10, false) == 41 && Gun.DamageAt(20, false) == 41 && Gun.DamageAt(20, true) == 54 &&
					 Gun.DamageAt(30, false) == 23 && Gun.DamageAt(90, false) == 23);
		ensureAlways(FMath::IsNearlyEqual(Gun.RunToFireDelay, .12, 1.e-6) && Gun.HipSpreadBase == 2. && Gun.HipSpreadMax == 5. &&
					 Gun.HipSpreadRecoveryDelay == .15 && Gun.HipSpreadRecoverySpeed == 12.);
		const FString Dir = FPaths::ProjectSavedDir() / TEXT("StudioTest");
		FDepotBalance Test;
		ensureAlways(Test.Read(Dir / TEXT("legacy.json")) && Test.MaxHealth == 100 && Test.Find(0, false) &&
					 Test.Find(0, false)->DamageAt(90, false) == 45);
		FDepotBalance LegacyV2;
		ensureAlways(LegacyV2.Read(Dir / TEXT("legacy-v2.json")) && LegacyV2.MaxHealth == 150 && LegacyV2.Find(0, false) &&
					 LegacyV2.Find(0, false)->DamageAt(90, false) == 23 && !LegacyV2.Find(0, false)->bSteppedFalloff);
		ensureAlways(!Mode->Balance.Read(Dir / TEXT("bad-range.json")) && !Mode->Balance.Read(Dir / TEXT("bad-hp.json")) &&
					 Mode->Balance.MaxHealth == 150);
		const TCHAR* BadTypes[] = {TEXT("bad-mod-string.json"),	 TEXT("bad-mod-bool.json"),		  TEXT("bad-mod-null.json"),
								   TEXT("bad-base-string.json"), TEXT("bad-version-string.json"), TEXT("bad-sks-mag.json")};
		for(auto File : BadTypes)
		{
			ensureAlways(FPaths::FileExists(Dir / File) && !Mode->Balance.Read(Dir / File));
		}
		ensureAlways(Mode->Balance.MaxHealth == 150 && Mode->Balance.Find(0, false) && Mode->Balance.Find(0, false)->Damage == 45);
		const FString BadPath = FPaths::ProjectSavedDir() / TEXT("StudioTest/rejected.json");
		ensureAlways(FFileHelper::SaveStringToFile(TEXT("{\"version\":2}"), *BadPath));
		ensureAlways(!Mode->Balance.Read(BadPath) && Mode->Balance.Find(0, false) && Mode->Balance.Find(0, false)->Damage == 45);
		FDepotBalance Rear, Flat;
		ensureAlways(Rear.Read(Dir / TEXT("legacy-rear.json")));
		ensureAlways(Flat.Read(Dir / TEXT("legacy-flat.json")));
		const auto* RearGun = Rear.Find(1, false);
		const auto* FlatGun = Flat.Find(1, false);
		ensureAlways(RearGun && FlatGun && RearGun->Marksman && FlatGun->Marksman && FMath::IsNearlyEqual(RearGun->Kick, FlatGun->Kick, 1.e-6) &&
					 FMath::IsNearlyEqual(RearGun->AdsTime, FlatGun->AdsTime, 1.e-6));
		UE_LOG(LogTemp, Display, TEXT("StudioTest override damage %d mag %d kick %.3f"), Gun.Damage, Gun.Magazine, Gun.Kick);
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
		ensureAlways(Player.SightBlend() > .99 && Mode->Selected == 1);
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
		Key(EKeys::F6, true);
	}
	if(Frame == 46)
	{
		Key(EKeys::F6, false);
		ensureAlways(Player.Ammo == 35 && Player.HP == 117);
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
		CheckParts(Player.FirstGunComp, 8);
		CheckParts(Player.WorldGunComp, 8);
		ensureAlways(Gun.Marksman && Gun.IsScoped() && Gun.Magazine == 20 && Gun.Damage == 48);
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
			const auto Index = Rifle->GetComponentTransform().InverseTransformPosition(Body->GetSocketLocation(TEXT("index_01_l")));
			ensureAlways(FMath::Abs(Index.Y - 32.) < 2. && FMath::Abs(Index.Z - 2.) < 2.);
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
		const auto Local = Player.EyesComp->GetComponentTransform().InverseTransformPosition(
			Player.FirstGunComp->GetComponentTransform().TransformPosition(Player.SightPoint()));
		ensureAlways(FMath::Abs(Local.Y) + FMath::Abs(Local.Z) < .01);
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
	if(Frame == 295)
	{
		auto& Preset = Mode->Balance.Weapons.FindChecked(Mode->Balance.Range[0]);
		Preset.Parts = {TEXT("Flash"), TEXT("Tactical"), TEXT("Zoom37"), TEXT("Vertical")};
		Preset.EquippedParts = {TEXT("optic-37")};
		Player.ConfigureWeapon();
		CheckParts(Player.FirstGunComp, 5);
		ensureAlways(Player.FirstGunComp->GetSkeletalMeshAsset() &&
					 Player.FirstGunComp->GetSkeletalMeshAsset() == Player.Loadout->Arsenal->WithoutStock);
		ensureAlways(!Gun.Marksman && Gun.IsScoped());
	}
	if(Frame == 299)
	{
		Capture(TEXT("Universal-Kit"));
	}
	if(Frame == 300)
	{
		auto& Preset = Mode->Balance.Weapons.FindChecked(Mode->Balance.Range[1]);
		Preset.Parts.Reset();
		Preset.EquippedParts.Reset();
		Key(EKeys::Two, true);
	}
	if(Frame == 301)
	{
		Key(EKeys::Two, false);
	}
	if(Frame == 303)
	{
		ensureAlways(Gun.Marksman && !Gun.IsScoped());
		CheckParts(Player.FirstGunComp, 4);
		int32 Sights = 0;
		for(auto Part : Player.FirstGunComp->GetAttachChildren())
		{
			Sights += Part->ComponentHasTag(TEXT("DepotOptic")) ? 1 : 0;
		}
		ensureAlways(Sights == 0);
		PC.SetControlRotation(FRotator::ZeroRotator);
	}
	if(Frame == 310)
	{
		Capture(TEXT("SKS-Base"));
	}
	if(Frame == 313)
	{
		Key(EKeys::F6, true);
	}
	if(Frame == 314)
	{
		Key(EKeys::F6, false);
	}
	if(Frame == 317)
	{
		CheckParts(Player.FirstGunComp, 8);
		ensureAlways(Gun.Marksman && Gun.IsScoped());
		auto& Base = Mode->Balance.Weapons.FindChecked(Mode->Balance.Range[0]);
		Base.Parts = {TEXT("Flash"), TEXT("Tactical"), TEXT("Zoom37"), TEXT("Vertical")};
		Base.EquippedParts = {TEXT("optic-37")};
		Mode->Balance.Bot = Mode->Balance.Range[0];
		for(auto Bot : Mode->Fighters)
		{
			if(Bot != &Player)
			{
				Bot->ConfigureWeapon();
				CheckParts(Bot->WorldGunComp, 5);
			}
		}
		PC.SetControlRotation(FRotator(-7, 17, 0));
		Mode->FeedbackUntil = 0;
	}
	if(Frame == 342)
	{
		Capture(TEXT("Universal-Bot"));
	}
	static TWeakObjectPtr<ADepotCharacter> Target;
	static int32 SprintAmmo = 0;
	static int32 SemiAmmo = 0;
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
		UE_LOG(LogTemp, Display, TEXT("StudioTest shot %.2f m, %s"), Hit.Distance * .01, *Mode->HitSummary);
	}
	if(Frame == 392)
	{
		// Simulate a different previous health cap and reload the verified fixture.
		Player.MaxHealth = 100;
		Player.HP = 50;
		Key(EKeys::F6, true);
	}
	if(Frame == 393)
	{
		Key(EKeys::F6, false);
	}
	if(Frame == 398)
	{
		ensureAlways(Player.MaxHealth == 150 && Player.HP == 150 && Target.IsValid() && Target->HP == 0);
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
		ensureAlways(!Player.WeaponComp->Stats.Marksman && Player.Ammo == Player.WeaponComp->Stats.Magazine && Player.SprintToFire == 0.f);
		Key(EKeys::W, false);
		Key(EKeys::LeftShift, false);
		UE_LOG(LogTemp, Display, TEXT("StudioTest sprint-to-fire clear on switch passed"));
		UE_LOG(LogTemp, Display, TEXT("StudioTest passed"));
	}
}
#endif
