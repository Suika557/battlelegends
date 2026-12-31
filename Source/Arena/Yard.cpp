#include "Yard.h"
#include "DepotCharacter.h"
#include "DepotAI.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Components/DecalComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, Arena, "Arena");

AYardMode::AYardMode()
{
	ImpactStyles = {
		{ConcreteTag, {nullptr, FVector2D(9., 12.)}},
		{MetalTag, {nullptr, FVector2D(5., 7.)}},
		{WoodTag, {nullptr, FVector2D(6., 9.)}}
	};
	static const TMap<FName, FString> MaterialPaths = {
		{ConcreteTag, TEXT("/Game/FPS/Materials/M_ImpactConcrete")},
		{MetalTag, TEXT("/Game/FPS/Materials/M_ImpactMetal")},
		{WoodTag, TEXT("/Game/FPS/Materials/M_ImpactWood")}
	};
	for(const auto& Pair : MaterialPaths)
	{
		if(FPackageName::DoesPackageExist(Pair.Value))
		{
			ImpactStyles.FindChecked(Pair.Key).Material = LoadObject<UMaterialInterface>(nullptr, *Pair.Value);
		}
	}

	DefaultPawnClass = ADepotCharacter::StaticClass();
	BotClass = ADepotCharacter::StaticClass();
	GameStateClass = ADepotMatch::StaticClass();
	PlayerStateClass = ADepotScore::StaticClass();
	HUDClass = AYardHUD::StaticClass();
}

FName AYardMode::FindImpactSurface(const UPrimitiveComponent& HitComp) const
{
	for (const FName& Tag : HitComp.ComponentTags)
	{
		if (ImpactStyles.Contains(Tag))
		{
			return Tag;
		}
	}
	if (const AActor* HitActor = HitComp.GetOwner())
	{
		for (const FName& Tag : HitActor->Tags)
		{
			if (ImpactStyles.Contains(Tag))
			{
				return Tag;
			}
		}
	}

	const UMaterialInterface* Surface = HitComp.GetMaterial(0);
	const FName Name = Surface ? Surface->GetFName() : NAME_None;
	const FVector Size = HitComp.Bounds.BoxExtent * 2.;
	if (Size.Z <= FloorPaintThickness)
	{
		return ConcreteTag;
	}

	// The range reuses the same paints on target faces, stripes and structural steel.
	static const TSet<FName> PanelPaints = {TEXT("MI_RangeInk"), TEXT("MI_RangeGold"), TEXT("MI_RangeChalk")};
	if (PanelPaints.Contains(Name))
	{
		const double Width = FMath::Max(Size.X, Size.Y);
		const double Depth = FMath::Min(Size.X, Size.Y);
		if (Depth < Width * PanelDepthRatio && FMath::Max(Width, Size.Z) <= FMath::Min(Width, Size.Z) * PanelAspectLimit)
		{
			return WoodTag;
		}
		return MetalTag;
	}

	static const TSet<FName> Metals = {TEXT("MI_Steel"), TEXT("MI_Red"), TEXT("MI_Blue")};
	return Metals.Contains(Name) ? MetalTag : ConcreteTag;
}

void AYardMode::ShowBulletHole(const FHitResult& Hit)
{
	UPrimitiveComponent* HitComp = Hit.GetComponent();
	if (IsValid(HitComp) && !IsNetMode(NM_DedicatedServer))
	{
		const FName Surface = FindImpactSurface(*HitComp);
		const FDepotImpactStyle& Style = ImpactStyles.FindChecked(Surface);
		if (Style.Material)
		{
			// Keep cosmetic variation independent of weapon spread and AI randomness.
			FRandomStream Variation(GetTypeHash(Hit.ImpactPoint));
			const double Radius = Variation.FRandRange(Style.DiameterCm.X, Style.DiameterCm.Y) * .5;
			const FVector Extent(HoleDepth, Radius, Radius);
			FRotator Rotation = (-Hit.ImpactNormal).Rotation();
			Rotation.Roll = Surface == WoodTag ? Variation.FRandRange(-WoodRollVariation, WoodRollVariation) : Variation.FRand() * 360.;
			UDecalComponent* MarkComp = UGameplayStatics::SpawnDecalAttached(Style.Material, Extent, HitComp, NAME_None,
				Hit.ImpactPoint, Rotation, EAttachLocation::KeepWorldPosition);
			if (MarkComp)
			{
				MarkComp->SetDecalColor(FLinearColor(Variation.FRand(), 1.f, 1.f));
				MarkComp->SetAbsolute(false, false, true);
				MarkComp->SetWorldScale3D(FVector::OneVector);
				MarkComp->SetFadeOut(HoleLifetime, HoleFade, false);
				MarkComp->SetFadeScreenSize(0.f);

				if (BulletHoles.Num() < MaxBulletHoles)
				{
					BulletHoles.Add(MarkComp);
				}
				else
				{
					if (UDecalComponent* OldComp = BulletHoles[NextHole].Get())
					{
						OldComp->DestroyComponent();
					}
					BulletHoles[NextHole] = MarkComp;
					NextHole = (NextHole + 1) % MaxBulletHoles;
				}
			}
		}
	}
}

UDepotLoadout* AYardMode::ResolveLoadout(const FDepotStats& Stats) const
{
	if(!LoadoutCatalog)
	{
		return nullptr;
	}
	FName Key;
	if(Stats.Marksman)
	{
		Key = Stats.EquippedParts.Contains(TEXT("body-advanced-sks")) ? TEXT("sksAdvanced") : TEXT("sksWood");
	}
	else if(Stats.Id == TEXT("heavy"))
	{
		Key = TEXT("heavyRifle");
	}
	else if(Stats.Id == TEXT("standard") || Stats.Id == TEXT("m249") || Stats.IsBolt())
	{
		Key = TEXT("standardRifle");
	}
	else
	{
		return nullptr;
	}
	return LoadoutCatalog->Loadouts.FindRef(Key);
}

void AYardMode::InitGame(const FString& Map, const FString& Options, FString& Error)
{
	Super::InitGame(Map, Options, Error);
	LoadStartupBalance();
	LoadPlayerEquipment();
}

void AYardMode::LoadStartupBalance()
{
	LoadedBalancePath = FactoryBalancePath();
	if(!Balance.Read(LoadedBalancePath))
	{
		bBalanceFatal = true;
		UE_LOG(LogTemp, Error, TEXT("Default weapon balance rejected, battle stopped"));
		return;
	}
	const TCHAR* Cmd = FCommandLine::Get();
	// Smoke tests use the factory balance; StudioTest applies its isolated fixture.
	if(FParse::Param(Cmd, TEXT("RangeTest")) || FParse::Param(Cmd, TEXT("DepotTest")) || FParse::Param(Cmd, TEXT("RuntimeTest")))
	{
		return;
	}
	const FString Path = PersonalBalancePath();
	if(!FPaths::FileExists(Path))
	{
		return;
	}
	if(!Balance.Read(Path))
	{
		UE_LOG(LogTemp, Warning, TEXT("Personal balance rejected %s, using factory balance"), *Path);
		BalanceNotice = TEXT("个人配置无效，已使用原厂配置");
		BalanceNoticeUntil = GetWorld()->GetTimeSeconds() + 12.;
		return;
	}
	LoadedBalancePath = Path;
	UE_LOG(LogTemp, Display, TEXT("Balance loaded %d weapons"), Balance.Weapons.Num());
}

UDepotLoadout* AYardMode::ResolveUnarmedLoadout() const
{
	if(!LoadoutCatalog)
	{
		return nullptr;
	}
	if(auto Standard = LoadoutCatalog->Loadouts.FindRef(TEXT("standardRifle")))
	{
		return Standard;
	}
	for(auto& Pair : LoadoutCatalog->Loadouts)
	{
		if(Pair.Value)
		{
			return Pair.Value;
		}
	}
	return nullptr;
}

const FDepotStats* AYardMode::FindPlayerStats(int32 Slot) const
{
	return Slot >= 0 && Slot < 2 ? PlayerEquipment.Find(Slot) : nullptr;
}

const FDepotStats* AYardMode::FindPlayerStatsByInstance(const FString& Instance) const
{
	return PlayerEquipment.FindByInstance(Instance);
}

int32 AYardMode::ResolvePlayerSlot(int32 Requested) const
{
	if(Requested < 0 || Requested > 1)
	{
		return INDEX_NONE;
	}
	for(int32 Offset = 0; Offset < 2; ++Offset)
	{
		const int32 Slot = (Requested + Offset) % 2;
		if(FindPlayerStats(Slot))
		{
			return Slot;
		}
	}
	return INDEX_NONE;
}

FString AYardMode::FactoryBalancePath() const
{
	FString Path = FPaths::ProjectDir() / TEXT("Studio/default.json");
#if WITH_EDITOR
	FString Override;
	if(FParse::Value(FCommandLine::Get(), TEXT("BalanceDefault="), Override))
	{
		Path = Override;
	}
#endif
	return Path;
}

FString AYardMode::PersonalBalancePath() const
{
	FString Path = FPaths::ProjectSavedDir() / TEXT("Balance/active.json");
#if WITH_EDITOR
	const TCHAR* Cmd = FCommandLine::Get();
	if(FParse::Param(Cmd, TEXT("StudioTest")))
	{
		Path = FPaths::ProjectSavedDir() / TEXT("StudioTest/active.json");
	}
	FString Override;
	if(FParse::Value(Cmd, TEXT("BalanceActive="), Override))
	{
		Path = Override;
	}
#endif
	return Path;
}

FString AYardMode::PlayerEquipmentPath() const
{
	FString Path = FPaths::ProjectSavedDir() / TEXT("Player/equipment.json");
#if WITH_EDITOR
	const TCHAR* Cmd = FCommandLine::Get();
	if(FParse::Param(Cmd, TEXT("StudioTest")))
	{
		Path = FPaths::ProjectSavedDir() / TEXT("StudioTest/equipment.json");
	}
	for(auto Test : {TEXT("StudioTest"), TEXT("RangeTest"), TEXT("DepotTest"), TEXT("RuntimeTest")})
	{
		if(!FParse::Param(Cmd, Test))
		{
			continue;
		}
		const FString Fixture = FPaths::ProjectDir() / TEXT("Source/Arena/TestFixtures") / (FString(Test) + TEXT(".json"));
		if(FString(Test) == TEXT("StudioTest"))
		{
			if(!FPaths::FileExists(Path) && FPaths::FileExists(Fixture))
			{
				Path = Fixture;
			}
		}
		else if(FPaths::FileExists(Fixture))
		{
			Path = Fixture;
		}
		break;
	}
	FString Override;
	if(FParse::Value(Cmd, TEXT("PlayerEquipment="), Override))
	{
		Path = FPaths::ConvertRelativePathToFull(Override);
	}
#endif
	return Path;
}

void AYardMode::LoadPlayerEquipment()
{
	PlayerEquipment = {};
	const FString Path = PlayerEquipmentPath();
	if(!FPaths::FileExists(Path))
	{
		UE_LOG(LogTemp, Display, TEXT("Player equipment missing %s, using empty equipment"), *Path);
		return;
	}
	if(!PlayerEquipment.Read(Path))
	{
		PlayerEquipment = {};
		UE_LOG(LogTemp, Warning, TEXT("Player equipment rejected %s, using empty equipment"), *Path);
		return;
	}
	UE_LOG(LogTemp, Display, TEXT("Player equipment loaded %s: slot1=%s slot2=%s"), *Path, *PlayerEquipment.Slots[0].Stats.Instance,
		   *PlayerEquipment.Slots[1].Stats.Instance);
}

ADepotStart* AYardMode::PickStart(int32 Team, bool Advance)
{
	TArray<ADepotStart*> Starts;
	for(TActorIterator<ADepotStart> It(GetWorld()); It; ++It)
	{
		if(It->Team == Team)
		{
			Starts.Add(*It);
		}
	}
	if(Starts.IsEmpty())
	{
		return nullptr;
	}
	Starts.Sort([](const ADepotStart& A, const ADepotStart& B) { return A.GetFName().LexicalLess(B.GetFName()); });
	int32& Next = NextStart[Team];
	for(int32 I = 0; I < Starts.Num(); ++I)
	{
		int32 Index = (Next + I) % Starts.Num();
		auto Start = Starts[Index];
		bool Occupied = false;
		for(auto F : Fighters)
		{
			if(IsValid(F) && F->HP && FVector::Dist2D(Start->GetActorLocation(), F->GetActorLocation()) < 120)
			{
				Occupied = true;
				break;
			}
		}
		if(!Occupied)
		{
			if(Advance)
			{
				Next = Index + 1;
			}
			return Start;
		}
	}
	return Starts[Next % Starts.Num()];
}

AActor* AYardMode::ChoosePlayerStart_Implementation(AController* Player)
{
	if(auto Start = PickStart(0, false))
	{
		return Start;
	}
	return Super::ChoosePlayerStart_Implementation(Player);
}

void AYardMode::StartPlay()
{
	Super::StartPlay();
	auto Match = GetGameState<ADepotMatch>();
	if(!ensure(Match))
	{
		return;
	}
	if(bBalanceFatal)
	{
		UE_LOG(LogTemp, Error, TEXT("Depot stopped because the default weapon balance is invalid"));
		return;
	}
	if(IsMatchEntryBlocked())
	{
		UE_LOG(LogTemp, Warning, TEXT("Depot blocked because both player primary slots are empty"));
		return;
	}
	Match->Goal = FMath::Max(1, KillLimit);
	auto Human = Cast<ADepotCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if(!Human || !PickStart(0, false) || !PickStart(1, false))
	{
		UE_LOG(LogTemp, Error, TEXT("Depot needs a configured player and both teams' DepotStart actors"));
		return;
	}
	Fighters.Add(Human);
	Respawn(Human);
	for(int32 I = 1; I < TeamSize * 2; I++)
	{
		int32 Team = I / TeamSize;
		AddBot(Team, PickStart(Team, true)->GetActorTransform());
	}
	UE_LOG(LogTemp, Display, TEXT("Depot ready: %d fighters, target %d"), Fighters.Num(), Match->Goal);
}

void AYardMode::Respawn(ADepotCharacter* Fighter)
{
	auto State = GetGameState<ADepotMatch>();
	if(!State || !IsValid(Fighter) || State->IsFinished())
	{
		return;
	}
	if(auto Spawn = PickStart(Fighter->Team(), true))
	{
		Fighter->Deploy(Spawn->GetActorTransform());
		UE_LOG(LogTemp, Verbose, TEXT("Spawned %s"), *Fighter->GetName());
	}
}

void AYardMode::Eliminate(ADepotCharacter* Victim, ADepotCharacter* Killer)
{
	auto Match = GetGameState<ADepotMatch>();
	if(!Match || Match->IsFinished() || !IsValid(Victim) || !IsValid(Killer) || !Victim->GetPlayerState<ADepotScore>() ||
	   !Killer->GetPlayerState<ADepotScore>() || Victim->Team() == Killer->Team())
	{
		return;
	}
	++Victim->GetPlayerState<ADepotScore>()->Deaths;
	++Killer->GetPlayerState<ADepotScore>()->Kills;
	++(Killer->Team() == 0 ? Match->Blue : Match->Red);
	Killer->Frag = 1;
	Victim->Wait = RespawnSeconds;
	Victim->Fall();
	if(Match->IsFinished())
	{
		for(auto F : Fighters)
		{
			F->GetCharacterMovement()->DisableMovement();
		}
		UE_LOG(LogTemp, Display, TEXT("Final score %d : %d"), Match->Blue, Match->Red);
	}
}

ADepotCharacter* AYardMode::AddBot(int32 Team, const FTransform& Spawn)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto Bot = GetWorld()->SpawnActor<ADepotCharacter>(BotClass, Spawn, Params);
	if(!ensure(Bot))
	{
		return nullptr;
	}
	auto Brain = GetWorld()->SpawnActor<ADepotAI>();
	if(!ensure(Brain && Bot->Loadout))
	{
		if(Brain)
		{
			Brain->Destroy();
		}
		Bot->Destroy();
		return nullptr;
	}
	Brain->Possess(Bot);
	auto Stats = Bot->GetPlayerState<ADepotScore>();
	if(!ensure(Stats))
	{
		Brain->Destroy();
		Bot->Destroy();
		return nullptr;
	}
	Stats->Team = Team;
	Fighters.Add(Bot);
	Bot->Deploy(Spawn);
	return Bot;
}
