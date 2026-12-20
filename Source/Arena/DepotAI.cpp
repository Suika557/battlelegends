#include "DepotAI.h"
#include "DepotCharacter.h"
#include "Yard.h"
#include "DepotRange.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

ADepotAI::ADepotAI(){
    bWantsPlayerState=true;
    // Movement requests remain throttled. Shooting must follow the weapon clock.
    PrimaryActorTick.TickInterval=0;
}

void ADepotAI::Tick(float Dt){
    Super::Tick(Dt);
    auto Me=Cast<ADepotCharacter>(GetPawn());
    auto Mode=GetWorld()->GetAuthGameMode<AYardMode>();
    auto State=Mode?Mode->GetGameState<ADepotMatch>():nullptr;
    if(!Me || !Me->HP || !State || State->Finished()) return;
    auto Practice=Cast<ADepotRange>(Mode);
    const FVector Eye=Me->GetPawnViewLocation();
    FCollisionQueryParams Trace(NAME_None,false,Me);
    ADepotCharacter* Visible=nullptr;
    ADepotCharacter* Nearest=nullptr;
    double Best=DBL_MAX,Range=4200;
    for(auto Other:Mode->Fighters){
        if(!IsValid(Other) || !Other->HP || Other->Team()==Me->Team()) continue;
        double Distance=Me->GetDistanceTo(Other);
        if(Distance<Best){Best=Distance;Nearest=Other;}
        if(Practice && Practice->Safe(*Other)) continue;
        if(Other->Shield>0 || Distance>Range) continue;
        FHitResult H;
        FVector Body=Other->ChestPoint();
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
        FVector Dir=(Visible->ChestPoint()-Eye).GetSafeNormal();
        Me->FireAI(Eye,Dir);
    }else{
        ClearFocus(EAIFocusPriority::Gameplay);
        if(Nearest && MoveTimer<=0){
            MoveTimer=.65f;
            MoveToActor(Nearest,120,true,true,false);
        }
    }
}
