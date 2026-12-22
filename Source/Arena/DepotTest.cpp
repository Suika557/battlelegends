#include "DepotCharacter.h"
#if WITH_EDITOR
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "InputKeyEventArgs.h"
#include "Engine/World.h"
#include "Yard.h"
#include "UnrealClient.h"
#include "DepotBodyMesh.h"
#include "Camera/CameraComponent.h"

// Standalone editor smoke test. No synthetic input during normal play.
void TickDepotTest(ADepotCharacter& Player, APlayerController& PC, bool Finished){
    static int32 Frame=0;
    static bool Restart=false;
    static TWeakObjectPtr<ADepotCharacter> TestAlly;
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
    // Hold the same view for matching hip and sight screenshots.
    if(Frame==72){
        int32 Moving=0;
        for(auto Bot:Player.GetWorld()->GetAuthGameMode<AYardMode>()->Fighters)
            if(!Bot->IsPlayerControlled() && Bot->GetVelocity().Size2D()>1) ++Moving;
        UE_LOG(LogTemp,Display,TEXT("DepotTest moving bots %d"),Moving);
    }
    if(Frame==25) Key(EKeys::RightMouseButton,true);
    if(Frame==24 || Frame==40){
        auto InCamera=Player.FirstGun->GetComponentTransform().GetRelativeTransform(Player.Eyes->GetComponentTransform());
        FVector Center=InCamera.TransformPosition(Player.Loadout->SightCenter);
        UE_LOG(LogTemp,Display,TEXT("DepotTest %s window %s"),Frame==24?TEXT("hip"):TEXT("ADS"),*Center.ToString());
        if(Player.Loadout->OpenSight && Frame==40){
            const FVector Bore=InCamera.TransformVectorNoScale(FVector::RightVector);
            ensureAlways(Player.SightBlend()>.99f && Center.X>0 && FMath::Abs(Center.Y)<.05 && FMath::Abs(Center.Z)<.05);
            ensureAlways(Bore.X>.9999);
        }
        FScreenshotRequest::RequestScreenshot(false);
    }
    if(Frame==45) Key(EKeys::RightMouseButton,false);
    if(Frame>=25 && Frame<55) return;
    const int32 Step=Frame>=55?Frame-30:Frame;
    if(Step<330) Player.Shield=2;
    switch(Step){
        case 30: Key(EKeys::W,true);Key(EKeys::LeftShift,true);break;
        case 65: Key(EKeys::LeftControl,true);break;
        case 72:{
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
            UE_LOG(LogTemp,Display,TEXT("DepotTest ADS %d wall %.2f"),Player.Aim,Player.LowReady);
            ensureAlways(Player.Aim && Player.LowReady>.98f);
            FScreenshotRequest::RequestScreenshot(false);
            break;
        case 138:Key(EKeys::RightMouseButton,false);Key(EKeys::LeftMouseButton,true);break;
        case 144:{
            const auto& Impact=Player.LastPlayerShot;
            // A level aim at this fixture should hit the crate centre line.
            const FVector Ray=(Impact.TraceEnd-Impact.TraceStart).GetSafeNormal();
            double Lateral=FVector::CrossProduct(Impact.ImpactPoint-Impact.TraceStart,Ray).Size();
            UE_LOG(LogTemp,Display,TEXT("DepotTest wall hit %d distance %.2f off-axis %.4f ammo %d"),
                Impact.bBlockingHit,Impact.Distance,Lateral,Player.Ammo);
            ensureAlways(Impact.bBlockingHit && FMath::IsNearlyEqual(Impact.Distance,42.5f,.25f) && Ray.X>.9999 && Lateral<.1 && Player.Ammo<Player.Weapon->Stats.Magazine);
            Key(EKeys::LeftMouseButton,false);Key(EKeys::R,true);break;
        }
        case 148:Key(EKeys::R,false);break;
        case 180:
            UE_LOG(LogTemp,Display,TEXT("DepotTest magazine %d reload %.2f"),Player.Ammo,Player.Reload);
            FScreenshotRequest::RequestScreenshot(false);
            break;
        case 240:
            UE_LOG(LogTemp,Display,TEXT("DepotTest reloaded %d"),Player.Ammo);
            PC.SetControlRotation(FRotator(45,0,0));
            break;
        case 260:
            UE_LOG(LogTemp,Display,TEXT("DepotTest over cover %.2f"),Player.LowReady);
            ensureAlways(Player.LowReady<.01f);
            FScreenshotRequest::RequestScreenshot(false);
            Key(EKeys::LeftMouseButton,true);
            break;
        case 262:Key(EKeys::LeftMouseButton,false);break;
        case 265:{
            auto& Impact=Player.LastPlayerShot;
            const FVector Ray=(Impact.TraceEnd-Impact.TraceStart).GetSafeNormal();
            UE_LOG(LogTemp,Display,TEXT("DepotTest over cover ray %.3f blocked near %d"),Ray.Z,Impact.bBlockingHit && Impact.Distance<100);
            ensureAlways(Ray.Z>.65 && (!Impact.bBlockingHit || Impact.Distance>100));
            TestAlly=nullptr;
            for(auto Candidate:Player.GetWorld()->GetAuthGameMode<AYardMode>()->Fighters)
                if(Candidate && !Candidate->IsPlayerControlled() && Candidate->Team()==Player.Team() && Candidate->HP>0){
                    TestAlly=Candidate;
                    break;
                }
            auto TestBot=TestAlly.Get();
            ensureAlways(TestBot);
            if(!TestBot) break;
            TestBot->Shield=5;
            TestBot->GetController()->StopMovement();
            TestBot->GetController()->SetActorTickEnabled(false);
            TestBot->GetController()->SetControlRotation(FRotator::ZeroRotator);
            TestBot->SetActorLocationAndRotation({-1990,320,96},FRotator::ZeroRotator);
            Player.SetActorLocation({-1998,28,96});
            PC.SetControlRotation(FRotator(-10,90,0));
            break;
        }
        case 285:{
            auto TestBot=TestAlly.Get();
            ensureAlways(TestBot && TestBot->LowReady>.99f && TestBot->GetMesh()->IsA<UDepotBodyMesh>());
            UE_LOG(LogTemp,Display,TEXT("DepotTest third person %.2f mesh %d"),
                TestBot?TestBot->LowReady:0.f,TestBot&&TestBot->GetMesh()->IsA<UDepotBodyMesh>());
            FScreenshotRequest::RequestScreenshot(false);
            break;
        }
        case 290:
            Player.GetWorld()->GetAuthGameMode<AYardMode>()->Fighters[1]->GetController()->SetActorTickEnabled(true);
            Player.GetWorld()->GetWorldSettings()->SetTimeDilation(4);
            break;
    }
}
#endif
