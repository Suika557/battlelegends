#if WITH_EDITOR
#include "DepotRange.h"
#include "DepotCharacter.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"
#include "Engine/World.h"

void TickRangeTest(ADepotCharacter& Player,APlayerController& PC){
    auto Range=Player.GetWorld()->GetAuthGameMode<ADepotRange>();
    if(!Range || Range->Buttons.Num()!=6) return;
    static int32 Frame=0;
    static FVector Start;
    static int32 Bullets=0;
    ++Frame;
    auto Key=[&](FKey K,bool Down){
        PC.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
            Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    auto First=[&](int32 Team)->ADepotCharacter*{
        for(auto F:Range->Fighters) if(F!=&Player && F->Team()==Team) return F;
        return nullptr;
    };
    auto AimAt=[&](FVector Point){
        FVector Eye; FRotator View;
        PC.GetPlayerViewPoint(Eye,View);
        PC.SetControlRotation((Point-Eye).Rotation());
    };
    struct FStep {int32 At; int32 Team; ERangeAction Action;};
    using Action=ERangeAction;
    const FStep Steps[]={{30,1,Action::Refresh},{51,0,Action::Refresh},{72,1,Action::Move},
        {116,1,Action::Move},{134,1,Action::Refresh},{155,0,Action::Move},{180,0,Action::Move},
        {199,0,Action::Fire},{220,0,Action::Fire},{230,1,Action::Refresh},{240,1,Action::Fire},{266,1,Action::Fire},
        {295,0,Action::Refresh},{318,1,Action::Refresh},{540,1,Action::Refresh},{570,1,Action::Fire}};
    for(auto Step:Steps){
        if(Frame==Step.At-6)
            for(auto B:Range->Buttons)
                if(B->Team==Step.Team && B->Action==Step.Action) AimAt(Step.At==30?B->LabelPoint():B->GetActorLocation());
        if(Frame==Step.At){
            ensureAlways(Range->Focus && Range->Focus->Action==Step.Action && Range->Focus->Team==Step.Team);
            Key(EKeys::E,true);
        }
        if(Frame==Step.At+1) Key(EKeys::E,false);
    }
    if(Frame==19) ensureAlways(Range->Fighters.Num()==1);
    if(Frame==20 || Frame==33 || Frame==65 || Frame==108 || Frame==350 || Frame==390 || Frame==377)
        FScreenshotRequest::RequestScreenshot(false);
    if(Frame==57 || Frame==91 || Frame==350 || Frame==550) PC.SetControlRotation(FRotator::ZeroRotator);
    if(Frame<56) return;
    auto Red=First(1),Blue=First(0);
    if(!Red || !Blue){
        if(Frame==57) UE_LOG(LogTemp,Error,TEXT("RangeTest missing teams"));
        return;
    }
    if(Frame==60){
        Start=Red->GetActorLocation();
        ensureAlways(Range->Alive(1)==3 && Range->Alive(0)==3 && Red->HP==100 && Blue->HP==100);
    }
    if(Frame==110) ensureAlways(FMath::Abs(Red->GetActorLocation().Y-Start.Y)>45 && Blue->HP==100);
    if(Frame==123) ensureAlways(Red->GetVelocity().IsNearlyZero());
    if(Frame==142) ensureAlways(Range->Fighters.Num()==7 && FVector::Dist2D(Start,Red->GetActorLocation())<1);
    if(Frame==175) ensureAlways(Blue->GetVelocity().Size2D()>1 && Red->GetVelocity().IsNearlyZero());
    if(Frame==215) ensureAlways(Blue->Ammo<Blue->Loadout->Magazine && Red->Ammo==Red->Loadout->Magazine);
    if(Frame==260) ensureAlways(Red->Ammo<Red->Loadout->Magazine && Player.HP==100);
    if(Frame==271) Bullets=Red->Ammo;
    if(Frame==285) ensureAlways(Red->Ammo==Bullets);
    if(Frame==297) AimAt(Blue->GetActorLocation()+FVector(0,0,10));
    if(Frame==301) Key(EKeys::LeftMouseButton,true);
    if(Frame==302) Key(EKeys::LeftMouseButton,false);
    if(Frame==308) ensureAlways(Player.LastPlayerShot.GetActor()==Blue && Blue->HP==100);
    if(Frame==332) Key(EKeys::Two,true);
    if(Frame==333) Key(EKeys::Two,false);
    if(Frame==339) ensureAlways(Player.Ammo==40 && Range->Selected==1);
    if(Frame==342) Key(EKeys::Three,true);
    if(Frame==343) Key(EKeys::Three,false);
    if(Frame==360){
        ensureAlways(Player.Ammo==15 && Range->Selected==2 && Range->Fighters.Num()==7);
        AimAt(Red->GetActorLocation()+FVector(0,0,10));
    }
    if(Frame==361) Key(EKeys::RightMouseButton,true);
    if(Frame==380) Key(EKeys::RightMouseButton,false);
    if(Frame==366 || Frame==397) Key(EKeys::LeftMouseButton,true);
    if(Frame==367 || Frame==398) Key(EKeys::LeftMouseButton,false);
    if(Frame==382) ensureAlways(Red->HP==40);
    if(Frame==406) ensureAlways(Red->HP==0);
    if(Frame==530) ensureAlways(Range->Alive(1)==2 && Red->HP==0);
    if(Frame==555){
        ensureAlways(Range->Fighters.Num()==7 && Range->Alive(1)==3 && Red->HP==100);
    }
    if(Frame==580){
        ensureAlways(Range->Safe(Player) && Player.HP==100);
        Player.SetActorLocation(Red->GetActorLocation()-FVector(235,0,0));
    }
    if(Frame==590) ensureAlways(!Range->Safe(Player));
    if(Frame==650) ensureAlways(Player.HP==0);
    if(Frame==780){
        ensureAlways(Player.HP==100 && Range->Safe(Player));
        UE_LOG(LogTemp,Display,TEXT("RangeTest completed with %d fighters"),Range->Fighters.Num());
    }
}
#endif
