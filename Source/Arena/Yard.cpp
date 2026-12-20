#include "Yard.h"
#include "DepotCharacter.h"
#include "DepotAI.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/CharacterMovementComponent.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl,Arena,"Arena");

AYardMode::AYardMode(){
    DefaultPawnClass=ADepotCharacter::StaticClass();
    BotClass=ADepotCharacter::StaticClass();
    GameStateClass=ADepotMatch::StaticClass();
    PlayerStateClass=ADepotScore::StaticClass();
    HUDClass=AYardHUD::StaticClass();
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
            return F && F->HP && FVector::Dist2D(Start->GetActorLocation(),F->GetActorLocation())<120;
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
    if(GetGameState<ADepotMatch>()->Finished()) return;
    if(auto Spawn=PickStart(Fighter->Team(),true)){
        Fighter->Deploy(Spawn->GetActorTransform());
        UE_LOG(LogTemp,Verbose,TEXT("Spawned %s"),*Fighter->GetName());
    }
}

void AYardMode::Eliminate(ADepotCharacter* Victim,ADepotCharacter* Killer){
    auto Match=GetGameState<ADepotMatch>();
    if(Match->Finished() || Victim->Team()==Killer->Team()) return;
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
    Brain->Possess(Bot);
    auto Stats=Bot->GetPlayerState<ADepotScore>();
    if(!ensure(Stats && Bot->Loadout)) return nullptr;
    Stats->Team=Team;
    Fighters.Add(Bot);
    Bot->Deploy(Spawn);
    return Bot;
}
