#include "Yard.h"
#include "DepotCharacter.h"
#include "DepotAI.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl,Arena,"Arena");

AYardMode::AYardMode(){
    DefaultPawnClass=ADepotCharacter::StaticClass();
    BotClass=ADepotCharacter::StaticClass();
    GameStateClass=ADepotMatch::StaticClass();
    PlayerStateClass=ADepotScore::StaticClass();
    HUDClass=AYardHUD::StaticClass();
}

UDepotLoadout* AYardMode::ResolveLoadout(const FDepotStats& Stats) const {
    if(!LoadoutCatalog) return nullptr;
    FName Key;
    if(Stats.Marksman){
        Key=Stats.EquippedParts.Contains(TEXT("body-advanced-sks"))?TEXT("sksAdvanced"):TEXT("sksWood");
    }else if(Stats.Id==TEXT("heavy")){
        Key=TEXT("heavyRifle");
    }else if(Stats.Id==TEXT("standard")){
        Key=TEXT("standardRifle");
    }else return nullptr;
    return LoadoutCatalog->Loadouts.FindRef(Key);
}

void AYardMode::InitGame(const FString& Map,const FString& Options,FString& Error){
    Super::InitGame(Map,Options,Error);
    LoadStartupBalance();
}

void AYardMode::LoadStartupBalance(){
    if(!Balance.Read(FactoryBalancePath())){
        bBalanceFatal=true;
        UE_LOG(LogTemp,Error,TEXT("Default weapon balance rejected, battle stopped"));
        return;
    }
    const TCHAR* Cmd=FCommandLine::Get();
    // Smoke tests use the factory balance; StudioTest applies its isolated fixture.
    if(FParse::Param(Cmd,TEXT("RangeTest")) || FParse::Param(Cmd,TEXT("DepotTest"))) return;
    const FString Path=PersonalBalancePath();
    if(!FPaths::FileExists(Path)) return;
    if(!Balance.Read(Path)){
        UE_LOG(LogTemp,Warning,TEXT("Personal balance rejected %s, using factory balance"),*Path);
        BalanceNotice=TEXT("个人配置无效，已使用原厂配置");
        BalanceNoticeUntil=GetWorld()->GetTimeSeconds()+12.;
        return;
    }
    UE_LOG(LogTemp,Display,TEXT("Balance loaded %d weapons"),Balance.Weapons.Num());
}

bool AYardMode::ReadBalance(){
    return ReadBalanceFile(PersonalBalancePath());
}

#if WITH_EDITOR
bool AYardMode::ReadBalanceFromPath(const FString& Path){
    return ReadBalanceFile(Path);
}
#endif

bool AYardMode::ReadBalanceFile(const FString& Path){
    if(bBalanceFatal) return false;
    if(!FPaths::FileExists(Path)) return false;
    if(!Balance.Read(Path)){
        UE_LOG(LogTemp,Warning,TEXT("Balance rejected %s, keeping current configuration"),*Path);
        return false;
    }
    UE_LOG(LogTemp,Display,TEXT("Balance loaded %d weapons"),Balance.Weapons.Num());
    return true;
}

FString AYardMode::FactoryBalancePath() const {
    FString Path=FPaths::ProjectDir()/TEXT("Studio/default.json");
#if WITH_EDITOR
    FString Override;
    if(FParse::Value(FCommandLine::Get(),TEXT("BalanceDefault="),Override)) Path=Override;
#endif
    return Path;
}

FString AYardMode::PersonalBalancePath() const {
    FString Path=FPaths::ProjectSavedDir()/TEXT("Balance/active.json");
#if WITH_EDITOR
    const TCHAR* Cmd=FCommandLine::Get();
    if(FParse::Param(Cmd,TEXT("StudioTest"))) Path=FPaths::ProjectSavedDir()/TEXT("StudioTest/active.json");
    FString Override;
    if(FParse::Value(Cmd,TEXT("BalanceActive="),Override)) Path=Override;
#endif
    return Path;
}

ADepotStart* AYardMode::PickStart(int32 Team,bool Advance){
    TArray<ADepotStart*> Starts;
    for(TActorIterator<ADepotStart> It(GetWorld());It;++It)
        if(It->Team==Team) Starts.Add(*It);
    if(Starts.IsEmpty()) return nullptr;
    Starts.Sort([](const ADepotStart& A,const ADepotStart& B){
        return A.GetFName().LexicalLess(B.GetFName());
    });
    int32& Next=NextStart[Team];
    for(int32 I=0;I<Starts.Num();++I){
        int32 Index=(Next+I)%Starts.Num();
        auto Start=Starts[Index];
        bool Occupied=Fighters.ContainsByPredicate([Start](const auto& F){
            return IsValid(F) && F->HP && FVector::Dist2D(Start->GetActorLocation(),F->GetActorLocation())<120;
        });
        if(!Occupied){
            if(Advance) Next=Index+1;
            return Start;
        }
    }
    return Starts[Next%Starts.Num()];
}

AActor* AYardMode::ChoosePlayerStart_Implementation(AController* Player){
    if(auto Start=PickStart(0,false)) return Start;
    return Super::ChoosePlayerStart_Implementation(Player);
}

void AYardMode::StartPlay(){
    Super::StartPlay();
    auto Match=GetGameState<ADepotMatch>();
    if(!ensure(Match)) return;
    if(bBalanceFatal){
        UE_LOG(LogTemp,Error,TEXT("Depot stopped because the default weapon balance is invalid"));
        return;
    }
    Match->Goal=FMath::Max(1,KillLimit);
    auto Human=Cast<ADepotCharacter>(UGameplayStatics::GetPlayerPawn(this,0));
    if(!Human || !Human->Loadout || !PickStart(0,false) || !PickStart(1,false)){
        UE_LOG(LogTemp,Error,TEXT("Depot needs a configured player and both teams' DepotStart actors"));
        return;
    }
    Fighters.Add(Human);
    Respawn(Human);
    for(int32 I=1;I<TeamSize*2;I++){
        int32 Team=I/TeamSize;
        AddBot(Team,PickStart(Team,true)->GetActorTransform());
    }
    UE_LOG(LogTemp,Display,TEXT("Depot ready: %d fighters, target %d"),Fighters.Num(),Match->Goal);
}

void AYardMode::Respawn(ADepotCharacter* Fighter){
    auto State=GetGameState<ADepotMatch>();
    if(!State || !IsValid(Fighter) || State->Finished()) return;
    if(auto Spawn=PickStart(Fighter->Team(),true)){
        Fighter->Deploy(Spawn->GetActorTransform());
        UE_LOG(LogTemp,Verbose,TEXT("Spawned %s"),*Fighter->GetName());
    }
}

void AYardMode::Eliminate(ADepotCharacter* Victim,ADepotCharacter* Killer){
    auto Match=GetGameState<ADepotMatch>();
    if(!Match || Match->Finished() || !IsValid(Victim) || !IsValid(Killer) ||
       !Victim->GetPlayerState<ADepotScore>() || !Killer->GetPlayerState<ADepotScore>() ||
       Victim->Team()==Killer->Team()) return;
    ++Victim->GetPlayerState<ADepotScore>()->Deaths;
    ++Killer->GetPlayerState<ADepotScore>()->Kills;
    ++(Killer->Team()==0?Match->Blue:Match->Red);
    Killer->Frag=1;
    Victim->Wait=RespawnSeconds;
    Victim->Fall();
    if(Match->Finished()){
        for(auto F:Fighters) F->GetCharacterMovement()->DisableMovement();
        UE_LOG(LogTemp,Display,TEXT("Final score %d : %d"),Match->Blue,Match->Red);
    }
}

ADepotCharacter* AYardMode::AddBot(int32 Team,const FTransform& Spawn){
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto Bot=GetWorld()->SpawnActor<ADepotCharacter>(BotClass,Spawn,Params);
    if(!ensure(Bot)) return nullptr;
    auto Brain=GetWorld()->SpawnActor<ADepotAI>();
    if(!ensure(Brain && Bot->Loadout)){
        if(Brain) Brain->Destroy();
        Bot->Destroy();
        return nullptr;
    }
    Brain->Possess(Bot);
    auto Stats=Bot->GetPlayerState<ADepotScore>();
    if(!ensure(Stats)){Brain->Destroy(); Bot->Destroy(); return nullptr;}
    Stats->Team=Team;
    Fighters.Add(Bot);
    Bot->Deploy(Spawn);
    return Bot;
}
