#include "DepotGunfire.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "DepotCharacter.h"
#include "DepotMotion.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "ProceduralMeshComponent.h"
#include "Yard.h"

void FDepotShotBatch::AddQuad(const FVector& Center, const FVector& Across, const FVector& Up, double Mode, double Gain, double EndScale)
{
	if (Used >= Positions.Num())
	{
		const int32 Count = FMath::Max(32, Positions.Num());
		Positions.AddZeroed(Count);
		Controls.AddZeroed(Count);
		for (int32 I = 0; I < Count; I += 4)
		{
			UVs.Append({FVector2D(0, 0), FVector2D(1, 0), FVector2D(1, 1), FVector2D(0, 1)});
		}
	}
	Positions[Used] = Center - Across - Up;
	Positions[Used + 1] = Center + Across - Up * EndScale;
	Positions[Used + 2] = Center + Across + Up * EndScale;
	Positions[Used + 3] = Center - Across + Up;
	for (int32 I = 0; I < 4; ++I)
	{
		Controls[Used + I] = FVector2D(Mode, Gain);
	}
	Used += 4;
}

void FDepotShotBatch::Upload(UProceduralMeshComponent& MeshComp, int32 Index)
{
	// Keep both sections allocated between bursts. Only rebuild topology when capacity grows.
	if (Used > 0)
	{
		for (int32 I = Used; I < Previous; ++I)
		{
			Positions[I] = Positions[0];
			Controls[I] = FVector2D::ZeroVector;
		}
		if (Allocated < Positions.Num())
		{
			Allocated = Positions.Num();
			TArray<int32> Indices;
			for (int32 I = 0; I < Allocated; I += 4)
			{
				Indices.Append({I, I + 1, I + 2, I, I + 2, I + 3});
			}
			MeshComp.CreateMeshSection(Index, Positions, Indices, {}, UVs, Controls, {}, {}, {}, {}, false);
		}
		else
		{
			MeshComp.UpdateMeshSection(Index, Positions, {}, UVs, Controls, {}, {}, {}, {});
		}
		if (Previous == 0)
		{
			MeshComp.SetMeshSectionVisible(Index, true);
		}
	}
	else if (Previous > 0)
	{
		MeshComp.SetMeshSectionVisible(Index, false);
	}
	if (Used == 0 && Previous > 0)
	{
		for (int32 I = 0; I < Previous; ++I)
		{
			Positions[I] = FVector::ZeroVector;
			Controls[I] = FVector2D::ZeroVector;
		}
	}
	Previous = Used;
	Used = 0;
}

ADepotGunfire::ADepotGunfire()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	MeshComp = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("ShotMesh"));
	SetRootComponent(MeshComp);
	MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MeshComp->SetCanEverAffectNavigation(false);
	MeshComp->SetCastShadow(false);
	MeshComp->SetReceivesDecals(false);
}

void ADepotGunfire::BeginPlay()
{
	Super::BeginPlay();
	const TCHAR* Paths[] = {TEXT("/Game/FPS/Materials/M_DepotShotLight"), TEXT("/Game/FPS/Materials/M_DepotShotVapor")};
	for (int32 I = 0; I < UE_ARRAY_COUNT(Paths); ++I)
	{
		if (FPackageName::DoesPackageExist(Paths[I]))
		{
			auto* Material = LoadObject<UMaterialInterface>(nullptr, Paths[I]);
			if (!Material)
			{
				continue;
			}
			Material->EnsureIsComplete();
			MeshComp->SetMaterial(I, Material);

			// Build hidden, degenerate sections before the first shot to avoid loading on the firing frame.
			auto& Batch = I == 0 ? Light : Vapor;
			Batch.AddQuad(FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector, 0., 0.);
			Batch.Upload(*MeshComp, I);
			Batch.Upload(*MeshComp, I);
		}
	}
}

void AYardMode::BeginPlay()
{
	Super::BeginPlay();
	if (FApp::CanEverRender() && !IsNetMode(NM_DedicatedServer))
	{
		Gunfire = GetWorld()->SpawnActor<ADepotGunfire>();
	}
}

void AYardMode::PlayGunfire(const ADepotCharacter& Shooter, const FHitResult& Shot)
{
	if (IsValid(Gunfire))
	{
		Gunfire->Queue(Shooter, Shot);
	}
}

FVector ADepotGunfire::VisibleMuzzle(const ADepotCharacter& Shooter, const FMinimalViewInfo& Camera) const
{
	const FVector World = FDepotMuzzle::World(Shooter);
	const bool bFirstPerson = Shooter.IsPlayerControlled() && Shooter.MotionView.IsValid();
	return bFirstPerson ? Camera.TransformWorldToFirstPerson(World, false) : World;
}

void ADepotGunfire::Queue(const ADepotCharacter& Shooter, const FHitResult& Shot)
{
	if (!Shot.bStartPenetrating && MeshComp->GetMaterial(0))
	{
		const FVector Target = Shot.bBlockingHit ? Shot.ImpactPoint : Shot.TraceEnd;
		PendingShots.Add(FPending{&Shooter, Shot.TraceStart, Target, FName(*Shooter.WeaponComp->Stats.Instance)});
		SetActorTickEnabled(true);
	}
}

void ADepotGunfire::Launch(const FPending& Pending, const FMinimalViewInfo& Camera)
{
	const auto* Shooter = Pending.Actor.Get();
	if (IsValid(Shooter) && !Shooter->IsHidden() && Pending.Weapon == FName(*Shooter->WeaponComp->Stats.Instance))
	{
		const bool bLocal = Shooter->IsPlayerControlled();
		const bool bFirstPerson = bLocal && Shooter->MotionView.IsValid();
		const FVector Tip = VisibleMuzzle(*Shooter, Camera);
		const FVector Remaining = Pending.Target - Tip;
		const double Distance = Remaining.Size();
		const FVector Ray = (Pending.Target - Pending.Start).GetSafeNormal();
		const bool bBehind = bLocal && FVector::DotProduct(Tip - Camera.Location, Camera.Rotation.Vector()) <= 0.;
		// A close obstruction between the eye and the weapon must not create a backwards tracer.
		if (!bBehind && FVector::DotProduct(Remaining, Ray) > 0. && Distance > UE_SMALL_NUMBER)
		{
			const auto& Parts = Shooter->WeaponComp->Stats.EquippedParts;
			FStyle Strength{1., 1.};
			for (const auto& Pair : Styles)
			{
				if (Parts.Contains(Pair.Key))
				{
					Strength = Pair.Value;
					break;
				}
			}
			// Legacy rigs scale the entire assembly about the eye. Keep the flame and vapor in that same scale.
			double Scale = 1.;
			if (bFirstPerson)
			{
				Scale = Camera.FirstPersonScale * Camera.CalculateFirstPersonFOVCorrectionFactor();
			}
			else if (bLocal)
			{
				Scale = Shooter->FirstGunComp->GetComponentScale().GetAbsMax();
			}
			const float Aim = bLocal ? Shooter->SightBlend() : 0.f;
			Strength.Flash *= FMath::Lerp(1., .38, Aim);
			Strength.Vapor *= FMath::Lerp(1., .28, Aim);
			const double Flight = FMath::Max(MinimumFlight, Distance / StreakSpeed);
			const double Seed = FMath::Frac(++Serial * .61803398875);
			Pulses.Add(FPulse{Shooter, Pending.Weapon, Tip, Pending.Target, Remaining / Distance, Strength, Scale, Seed, Flight, Distance});
#if WITH_EDITOR
			if (FParse::Param(FCommandLine::Get(), TEXT("ShotTest")))
			{
				UE_LOG(LogTemp, Display, TEXT("ShotFX %s tip=(%s) target=(%s) distance=%.1f flash=%.2f smoke=%.2f scale=%.2f"),
					*Shooter->WeaponComp->Stats.Id, *Tip.ToString(), *Pending.Target.ToString(), Distance, Strength.Flash, Strength.Vapor, Scale);
			}
#endif
		}
	}
}

void ADepotGunfire::DrawPulse(const FPulse& Pulse, const FMinimalViewInfo& Camera, double Step)
{
	const FVector Right = Camera.Rotation.Quaternion().GetRightVector();
	const FVector Up = Camera.Rotation.Quaternion().GetUpVector();
	const FVector EyeRay = (Pulse.Tip - Camera.Location).GetSafeNormal();
	const FVector Side = FVector::CrossProduct(EyeRay, Pulse.Direction).GetSafeNormal(UE_SMALL_NUMBER, Right);
	const double Size = Pulse.Scale;
	const double Age = Pulse.Age;
	const double Strength = Pulse.Strength.Flash;

	// The leading edge reaches the exact impact. The tail follows along the same finite segment.
	if (Pulse.Distance > MinimumTravel && Age < Pulse.Flight)
	{
		const double Head = FMath::Min((Age + Step) / Pulse.Flight, 1.) * Pulse.Distance;
		const double Length = FMath::Min(StreakLength, Pulse.Distance * .52);
		const double Tail = Age > 0. ? FMath::Max(0., Head - Length) : 0.;
		const FVector Start = Pulse.Tip + Pulse.Direction * Tail;
		const FVector End = Pulse.Tip + Pulse.Direction * Head;
		const double NearWidth = FMath::Clamp(FVector::Distance(Camera.Location, Start) * BeamWidth, .22 * Size, MaxHalfWidth);
		const double FarWidth = FMath::Clamp(FVector::Distance(Camera.Location, End) * BeamWidth, .22 * Size, MaxHalfWidth);
		Light.AddQuad((Start + End) * .5, (End - Start) * .5, Side * NearWidth, Tracer, .92, FarWidth / NearWidth);
	}

	const auto* Shooter = Pulse.Shooter.Get();
	if (Strength > 0. && Age < FlashTime && IsValid(Shooter) && !Shooter->IsHidden() && Pulse.Weapon == FName(*Shooter->WeaponComp->Stats.Instance))
	{
		// Only the burning gas moves with the recoiling weapon. The projectile and smoke have left the barrel.
		const FVector Outlet = Age > 0. ? VisibleMuzzle(*Shooter, Camera) : Pulse.Tip;
		const FVector Remaining = Pulse.Target - Outlet;
		const double Power = Strength * FMath::Square(1. - Age / FlashTime);
		const double Reach = FMath::Min(Remaining.Size(), (12. + Pulse.Seed * 7.) * Size * Strength);
		const FVector Jet = Remaining.GetSafeNormal() * Reach;
		const double Radius = FMath::Min(Reach, 5.5 * Size * Strength);
		const FVector Bloom = Outlet + Jet * .075;
		Light.AddQuad(Bloom, Right * Radius, Up * Radius, TipGlow, Power);
		Light.AddQuad(Outlet + Jet * .5, Jet * .5, Side * Radius * .79, Flame, Power);
		for (int32 Sign : {-1, 1})
		{
			const FVector Petal = Jet * .31 + Side * (Sign * Radius * .60) + Up * (Radius * (.64 - Pulse.Seed));
			Light.AddQuad(Outlet + Petal * .5, Petal * .5, Up * Radius * .40, Flame, Power * .53);
		}
	}

	if (Pulse.Strength.Vapor > 0. && Age < VaporTime && MeshComp->GetMaterial(1))
	{
		const double Life = Age / VaporTime;
		const double Radius = (3. + Life * 9.) * Size;
		const double Fade = FMath::SmoothStep(0., .16, Life) * FMath::Square(1. - Life);
		const FVector Rise = FVector::UpVector * (Life * 14.) + Right * ((Pulse.Seed - .5) * Life * 9.);
		const FVector Cloud = Pulse.Tip + Pulse.Direction * FMath::Min((4. + Life * 19.) * Size, Pulse.Distance) + Rise * Size;
		Vapor.AddQuad(Cloud, Right * Radius, Up * Radius * .91, Pulse.Seed * 12. - Life, Pulse.Strength.Vapor * .50 * Fade);
	}
}

void ADepotGunfire::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const auto* PC = GetWorld()->GetFirstPlayerController();
	if (PC && PC->PlayerCameraManager)
	{
		const auto& Camera = PC->PlayerCameraManager->GetCameraCacheView();
		for (const FPending& Shot : PendingShots)
		{
			Launch(Shot, Camera);
		}

		for (int32 I = Pulses.Num() - 1; I >= 0; --I)
		{
			auto& Pulse = Pulses[I];
			DrawPulse(Pulse, Camera, DeltaSeconds);
			Pulse.Age += DeltaSeconds;
			const double Duration = Pulse.Strength.Vapor > 0. ? FMath::Max(Pulse.Flight, VaporTime) : Pulse.Flight;
			if (Pulse.Age >= Duration)
			{
				Pulses.RemoveAtSwap(I);
			}
		}
	}
	else
	{
		Pulses.Reset();
	}

	PendingShots.Reset();
	Light.Upload(*MeshComp, 0);
	Vapor.Upload(*MeshComp, 1);
	if (Pulses.IsEmpty() && !Light.Previous && !Vapor.Previous)
	{
		SetActorTickEnabled(false);
	}
}