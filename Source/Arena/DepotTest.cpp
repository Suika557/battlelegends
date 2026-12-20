#include "DepotCharacter.h"
#if WITH_EDITOR
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "InputKeyEventArgs.h"
#include "Engine/World.h"
#include "Yard.h"
#include "UnrealClient.h"

// Standalone editor smoke test. No synthetic input during normal play.
void TickDepotTest(ADepotCharacter& Player, APlayerController& PC, bool Finished){
    static int32 Frame=0;
    static bool Restart=false;
    auto Key=[&](FKey K,bool Down){
        PC.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
            Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    if(Restart) return;
    if(Finished){
        Key(EKeys::Enter,true);
        Restart=true;
        return;
    }
    ++Frame;
    if(Frame<220) Player.Shield=2;
    switch(Frame){
        case 24: FScreenshotRequest::RequestScreenshot(false); break;
        case 30: Key(EKeys::W,true);Key(EKeys::LeftShift,true);break;
        case 65: Key(EKeys::LeftControl,true);break;
        case 72:{
            int32 Moving=0;
            for(auto Bot:Player.GetWorld()->GetAuthGameMode<AYardMode>()->Fighters)
                if(!Bot->IsPlayerControlled() && Bot->GetVelocity().Size2D()>1) ++Moving;
            UE_LOG(LogTemp,Display,TEXT("DepotTest moving bots %d"),Moving);
            UE_LOG(LogTemp,Display,TEXT("DepotTest speed %.2f slide %.2f"),Player.GetVelocity().Size2D(),Player.Slide);
            FScreenshotRequest::RequestScreenshot(false);
            break;
        }
        case 74: Key(EKeys::LeftControl,false);Key(EKeys::LeftShift,false);Key(EKeys::W,false);break;
        case 96:{
            auto Ally=Player.GetWorld()->GetAuthGameMode<AYardMode>()->Fighters[1];
            Ally->SetActorLocation(Player.GetActorLocation()+FVector(200,-80,0));
            break;
        }
        case 102:FScreenshotRequest::RequestScreenshot(false);break;
        case 106:
            Player.SetActorLocation({-1990,320,96});
            PC.SetControlRotation(FRotator::ZeroRotator);
            Key(EKeys::RightMouseButton,true);
            break;
        case 135:
            UE_LOG(LogTemp,Display,TEXT("DepotTest ADS %d"),Player.Aim);
            FScreenshotRequest::RequestScreenshot(false);
            break;
        case 138:Key(EKeys::RightMouseButton,false);Key(EKeys::LeftMouseButton,true);break;
        case 144:Key(EKeys::LeftMouseButton,false);Key(EKeys::R,true);break;
        case 148:Key(EKeys::R,false);break;
        case 180:
            UE_LOG(LogTemp,Display,TEXT("DepotTest magazine %d reload %.2f"),Player.Ammo,Player.Reload);
            FScreenshotRequest::RequestScreenshot(false);
            break;
        case 240:
            UE_LOG(LogTemp,Display,TEXT("DepotTest reloaded %d"),Player.Ammo);
            Player.GetWorld()->GetWorldSettings()->SetTimeDilation(4);
            break;
    }
}
#endif
