#include "DepotRange.h"
#include "DepotCharacter.h"
#include "DepotAI.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

AActor* ADepotRange::ChoosePlayerStart_Implementation(AController* Player){
    for(TActorIterator<APlayerStart> It(GetWorld());It;++It)
        if(It->PlayerStartTag==TEXT("RangePlayer")) return *It;
    return Super::ChoosePlayerStart_Implementation(Player);
}

void ADepotRange::StartPlay(){
    // The range has no starting roster, kill limit or automatic AI respawn.
    AGameModeBase::StartPlay();
    if(IsBalanceFatal()) return;
    auto Human=Cast<ADepotCharacter>(UGameplayStatics::GetPlayerPawn(this,0));
    if(!ensure(Human && Human->Loadout)) return;
    for(TActorIterator<ARangeButton> It(GetWorld());It;++It)
        if(It->Team==0 || It->Team==1) Buttons.Add(*It);
    for(TActorIterator<ADepotStart> It(GetWorld());It;++It)
        if(It->Team==0 || It->Team==1)
            Stations.Add({It->GetActorTransform(),nullptr,It->Team});
    Fighters.Add(Human);
    Human->Weapon->Slot=0;
    if(auto Home=ChoosePlayerStart(Human->GetController())) SafeLine=Home->GetActorLocation().X+300;
    Respawn(Human);
    if(!Weapons.IsEmpty() && Weapons[0]!=Human->Loadout) Human->EquipRifle(Weapons[0]);
    UE_LOG(LogTemp,Display,TEXT("Range ready: %d buttons, %d stations, %d weapons"),Buttons.Num(),Stations.Num(),Weapons.Num());
}

bool ADepotRange::Safe(const ADepotCharacter& Player) const {
    return Player.IsPlayerControlled() && Player.GetActorLocation().X<SafeLine;
}

void ADepotRange::Respawn(ADepotCharacter* Fighter){
    if(!Fighter->IsPlayerControlled()) return;
    if(auto Home=ChoosePlayerStart(Fighter->GetController())) Fighter->Deploy(Home->GetActorTransform());
}

void ADepotRange::Eliminate(ADepotCharacter* Victim,ADepotCharacter* Killer){
    if(!IsValid(Victim) || !IsValid(Killer) || !Victim->GetPlayerState<ADepotScore>() ||
       !Killer->GetPlayerState<ADepotScore>() || Victim->Team()==Killer->Team()) return;
    ++Victim->GetPlayerState<ADepotScore>()->Deaths;
    ++Killer->GetPlayerState<ADepotScore>()->Kills;
    Killer->Frag=1;
    Victim->Wait=Victim->IsPlayerControlled()?RespawnSeconds:0;
    Victim->Fall();
    if(Victim->IsPlayerControlled()){
        Focus=nullptr;
        for(auto Button:Buttons) Button->UpdateCaption(FVector::ZeroVector,false,false,false);
    }
}

int32 ADepotRange::Alive(int32 Team) const {
    int32 Count=0;
    for(const auto& Slot:Stations)
        if(Slot.Team==Team && Slot.Bot.IsValid() && Slot.Bot->HP>0) ++Count;
    return Count;
}

void ADepotRange::SetMotion(ADepotCharacter& Bot,bool Active){
    if(Bot.GetController()) Bot.GetController()->StopMovement();
    Bot.ConsumeMovementInputVector();
    auto Movement=Bot.GetCharacterMovement();
    Movement->StopMovementImmediately();
    Movement->SetMovementMode(Active?MOVE_Walking:MOVE_None);
}

void ADepotRange::ResetTeam(int32 Team){
    for(auto& Slot:Stations){
        if(Slot.Team!=Team) continue;
        auto Bot=Slot.Bot.Get();
        if(!Bot){
            Bot=AddBot(Team,Slot.Home);
            if(!Bot) continue;
            Slot.Bot=Bot;
        }else Bot->Deploy(Slot.Home);
        auto Brain=Cast<ADepotAI>(Bot->GetController());
        if(!Brain) continue;
        Slot.Direction=Team?-1:1;
        Bot->Shield=Bot->Frag=0;
        Bot->GetCharacterMovement()->MaxWalkSpeed=170;
        Brain->ClearFocus(EAIFocusPriority::Gameplay);
        SetMotion(*Bot,Move[Team]);
    }
}

bool ADepotRange::Enabled(const ARangeButton& Button) const {
    return Button.Action==ERangeAction::Fire?Fire[Button.Team]:Move[Button.Team];
}

void ADepotRange::Activate(ARangeButton* Button){
    if(!Button || !Buttons.Contains(Button)) return;
    const int32 Team=Button->Team;
    switch(Button->Action){
        case ERangeAction::Refresh: ResetTeam(Team); break;
        case ERangeAction::Fire: Fire[Team]=!Fire[Team]; break;
        case ERangeAction::Move:
            Move[Team]=!Move[Team];
            for(auto& Slot:Stations)
                if(Slot.Team==Team && Slot.Bot.IsValid() && Slot.Bot->HP)
                    SetMotion(*Slot.Bot,Move[Team]);
            break;
    }
    Feedback=Team?TEXT("敌军"):TEXT("友军");
    if(Button->Action==ERangeAction::Refresh) Feedback+=FString::Printf(TEXT("已刷新    %d 人"),Alive(Team));
    else {
        Feedback+=Button->Action==ERangeAction::Fire?TEXT("开火"):TEXT("移动");
        Feedback+=Enabled(*Button)?TEXT("已开启"):TEXT("已关闭");
    }
    FeedbackUntil=GetWorld()->GetTimeSeconds()+1.3;
    UE_LOG(LogTemp,Display,TEXT("Range team %d alive %d fire %d move %d"),Team,Alive(Team),Fire[Team],Move[Team]);
}

void ADepotRange::ControlBot(ADepotAI& Brain,ADepotCharacter& Bot,ADepotCharacter* Target){
    const int32 Team=Bot.Team();
    if(Fire[Team] && Target){
        Brain.SetFocus(Target);
        const FVector Eye=Bot.GetPawnViewLocation();
        Bot.FireAI(Eye,(Target->ChestPoint()-Eye).GetSafeNormal());
    }else Brain.ClearFocus(EAIFocusPriority::Gameplay);
    if(!Move[Team]) return;
    // Strafe within the marked lane independently of target visibility and firing.
    for(auto& Slot:Stations){
        if(Slot.Bot.Get()!=&Bot) continue;
        const double Offset=Bot.GetActorLocation().Y-Slot.Home.GetLocation().Y;
        if(FMath::Abs(Offset)>=145) Slot.Direction=Offset>0?-1:1;
        Bot.AddMovementInput(FVector::RightVector,Slot.Direction);
        break;
    }
}

void ADepotRange::Equip(ADepotCharacter& Player,int32 Index){
    if(Selected==Index || !Weapons.IsValidIndex(Index) || !Weapons[Index] || !Weapons[Index]->Rifle) return;
    Selected=Index;
    Player.Weapon->Slot=Index;
    HitUntil=0;
    Player.EquipRifle(Weapons[Index]);
}

void ADepotRange::HandleInput(APlayerController& PC,ADepotCharacter& Player,const FHitResult& Hit){
    if(PC.WasInputKeyJustPressed(EKeys::F6)){
        if(ReadBalance()){
            for(auto Fighter:Fighters) if(IsValid(Fighter)) Fighter->ConfigureWeapon();
            HitUntil=0;
            Feedback=TEXT("数值已更新 · 弹匣已补满");
        }else Feedback=TEXT("未读取到有效配置，保留原值");
        FeedbackUntil=GetWorld()->GetTimeSeconds()+2;
    }
    Inspected=Cast<ADepotCharacter>(Hit.GetActor());
    InspectedMeters=Hit.Distance*.01;
    const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three};
    for(int32 I=0;I<3;I++) if(PC.WasInputKeyJustPressed(Keys[I])) Equip(Player,I);
    Focus=nullptr;
    const FVector Eye=Hit.TraceStart;
    const FVector Forward=(Hit.TraceEnd-Eye).GetSafeNormal();
    double Best=Hit.bBlockingHit?Hit.Distance:DBL_MAX;
    for(auto Button:Buttons){
        if(!Button->Nearby(Eye)) continue;
        if(Hit.GetActor()==Button){ Focus=Button; break; }
        if(Player.Aim || Inspected.IsValid()) continue;
        const double Distance=Button->CaptionHit(Eye,Forward);
        if(Distance<Best){
            Best=Distance;
            Focus=Button;
        }
    }
    if(Focus && PC.WasInputKeyJustPressed(EKeys::E)) Activate(Focus);
    for(auto Button:Buttons){
        const bool Show=Button->Nearby(Eye) && !Player.Aim && !Inspected.IsValid();
        Button->UpdateCaption(Eye,Show,Button==Focus,Enabled(*Button));
    }
}
