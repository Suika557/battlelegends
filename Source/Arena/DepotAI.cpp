#include "DepotAI.h"
#include "DepotCharacter.h"
#include "Yard.h"
#include "DepotRange.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

ADepotAI::ADepotAI(){
    bWantsPlayerState=true;
    PrimaryActorTick.TickInterval=.18f;
}

void ADepotAI::Tick(float Dt){
    Super::Tick(Dt);
    auto Me=Cast<ADepotCharacter>(GetPawn());
    auto Mode=GetWorld()->GetAuthGameMode<AYardMode>();
    if(!Me || !Me->HP || !Mode || Mode->GetGameState<ADepotMatch>()->Finished()) return;
    auto Practice=Cast<ADepotRange>(Mode);
    const FVector Eye=Me->GetPawnViewLocation();
    FCollisionQueryParams Trace(NAME_None,false,Me);
    ADepotCharacter* Visible=nullptr;
    ADepotCharacter* Nearest=nullptr;
    double Best=DBL_MAX,Range=4200;
    for(auto Other:Mode->Fighters){
        if(!Other->HP || Other->Team()==Me->Team()) continue;
        double Distance=Me->GetDistanceTo(Other);
        if(Distance<Best){Best=Distance;Nearest=Other;}
        if(Practice && Practice->Safe(*Other)) continue;
        if(Other->Shield>0 || Distance>Range) continue;
        FHitResult H;
        FVector Body=Other->GetActorLocation()+FVector(0,0,18);
        if(GetWorld()->LineTraceSingleByChannel(H,Eye,Body,ECC_Visibility,Trace) && H.GetActor()==Other){
            Visible=Other; Range=Distance;
        }
    }
    if(Practice){
        Practice->ControlBot(*this,*Me,Visible);
        return;
    }
    MoveTimer-=Dt;
    if(Visible){
        StopMovement();
        SetFocus(Visible);
        FVector Dir=(Visible->GetActorLocation()+FVector(0,0,18)-Eye).GetSafeNormal();
        Me->FireAI(Eye,Dir,2.2f);
    }else{
        ClearFocus(EAIFocusPriority::Gameplay);
        if(Nearest && MoveTimer<=0){
            MoveTimer=.65f;
            MoveToActor(Nearest,120,true,true,false);
        }
    }
}
