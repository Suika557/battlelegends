#if WITH_EDITOR
#include "DepotCharacter.h"
#include "DepotRange.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "Misc/FileHelper.h"
#include "GameFramework/PlayerController.h"

void TickStudioTest(ADepotCharacter& Player,APlayerController& PC){
    static int32 Frame=0;
    auto Mode=Player.GetWorld()->GetAuthGameMode<ADepotRange>();
    if(!Mode) return;
    ++Frame;
    auto Key=[&](FKey K,bool Down){
        PC.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
            Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    auto& Gun=Player.Weapon->Stats;
    if(Frame==4){
        for(int FPS:{30,45,60,120,144}){
            for(double Period:{.095,.063,.24,.035}){
                FDepotCadence Timer;
                int32 Count=0;
                for(int I=0;I<60*FPS;++I){
                    Timer.Advance(1./FPS);
                    if(Timer.Ready()){ Timer.Fired(Period); ++Count; }
                }
                // The first tick fires at t=0. The last sample is one frame short of 60s.
                const double Last=(60*FPS-1)/double(FPS);
                ensureAlways(Count==1+FMath::FloorToInt(Last/Period+1.e-7));
                ensureAlways(FMath::Abs(Count-60./Period)<1.);
                UE_LOG(LogTemp,Display,TEXT("StudioTest %d fps %.3f sec %d shots"),FPS,Period,Count);
            }
        }
        ensureAlways(Gun.Damage==45 && Gun.Magazine==35 && FMath::IsNearlyEqual(Gun.Kick,.323,1.e-6));
        ensureAlways(FMath::IsNearlyEqual(Gun.AdsTime,.21525,1.e-6));
        const FString BadPath=FPaths::ProjectSavedDir()/TEXT("StudioTest/rejected.json");
        ensureAlways(FFileHelper::SaveStringToFile(TEXT("{\"version\":2}"),*BadPath));
        ensureAlways(!Mode->Balance.Read(BadPath) && Mode->Balance.Find(0,false) &&
            Mode->Balance.Find(0,false)->Damage==45);
        UE_LOG(LogTemp,Display,TEXT("StudioTest override damage %d mag %d kick %.3f"),Gun.Damage,Gun.Magazine,Gun.Kick);
        Key(EKeys::LeftControl,true);
    }
    if(Frame==15){
        double Half=Player.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        ensureAlways(Player.bIsCrouched && Player.ChestPoint().Z-Player.GetActorLocation().Z<Half-Player.HeadZone);
        Key(EKeys::LeftControl,false);
        Key(EKeys::RightMouseButton,true);
    }
    if(Frame==32) Key(EKeys::Two,true);
    if(Frame==35){
        ensureAlways(Gun.Marksman && Gun.Scoped());
        ensureAlways(Player.SightBlend()>.99 && Mode->Selected==1);
        Key(EKeys::Two,false);
        Key(EKeys::RightMouseButton,false);
        Key(EKeys::One,true);
    }
    if(Frame==40){
        Key(EKeys::One,false);
        Key(EKeys::LeftMouseButton,true);
    }
    if(Frame==43){
        Key(EKeys::LeftMouseButton,false);
        ensureAlways(Player.Ammo==34);
        Key(EKeys::F6,true);
    }
    if(Frame==46){
        Key(EKeys::F6,false);
        ensureAlways(Player.Ammo==35);
        ensureAlways(!Gun.Marksman && !Gun.Scoped());
    }
    auto Capture=[](FString Name){
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/Name+TEXT(".png"),true,false);
    };
    auto CheckParts=[](USkeletalMeshComponent* Root,int Expected){
        int Count=0;
        for(auto C:Root->GetAttachChildren()){
            if(C->ComponentHasTag(TEXT("Kit"))){
                ++Count;
                auto Part=Cast<UStaticMeshComponent>(C);
                ensureAlways(Part && Part->GetStaticMesh() && !Part->IsCollisionEnabled());
            }else ensureAlways(!C->ComponentHasTag(TEXT("DepotOptic")) || Expected==4);
        }
        ensureAlways(Count==Expected);
    };
    if(Frame==48) Key(EKeys::Two,true);
    if(Frame==49) Key(EKeys::Two,false);
    if(Frame==54){
        CheckParts(Player.FirstGun,8);
        CheckParts(Player.WorldGun,8);
        ensureAlways(Gun.Marksman && Gun.Scoped() && Gun.Magazine==20 && Gun.Damage==54);
        ensureAlways(FMath::IsNearlyEqual(Gun.AdsTime,.3465,1.e-6));
        ensureAlways(FMath::IsNearlyEqual(Gun.AimKick,.48,1.e-6));
        Mode->FeedbackUntil=0;
        PC.SetControlRotation(FRotator::ZeroRotator);
    }
    if(Frame==62 || Frame==289){
        for(auto Actor:Mode->Fighters){
            if(Frame==289 && Actor==&Player) continue;
            USkeletalMeshComponent* Body=Actor==&Player?Actor->Arms.Get():Actor->GetMesh();
            auto Rifle=Actor==&Player?Actor->FirstGun.Get():Actor->WorldGun.Get();
            const auto Index=Rifle->GetComponentTransform().InverseTransformPosition(Body->GetSocketLocation(TEXT("index_01_l")));
            ensureAlways(FMath::Abs(Index.Y-32.)<2. && FMath::Abs(Index.Z-2.)<2.);
            break;
        }
    }
    if(Frame==62) Capture(TEXT("SKS-Hip"));
    if(Frame==64) Key(EKeys::RightMouseButton,true);
    if(Frame==89 || Frame==109){
        const auto Local=Player.Eyes->GetComponentTransform().InverseTransformPosition(
            Player.FirstGun->GetComponentTransform().TransformPosition(Player.SightPoint()));
        ensureAlways(FMath::Abs(Local.Y)+FMath::Abs(Local.Z)<.01);
        ensureAlways(Player.ScopePower==(Frame==89?3:7));
        Capture(Frame==89?TEXT("SKS-3x"):TEXT("SKS-7x"));
    }
    if(Frame>=90 && Frame<98) Key(EKeys::MouseScrollUp,Frame%2==0);
    if(Frame==111) Key(EKeys::LeftMouseButton,true);
    if(Frame==129){
        Key(EKeys::LeftMouseButton,false);
        Key(EKeys::RightMouseButton,false);
        ensureAlways(Player.Ammo==19);
    }
    if(Frame==150) Key(EKeys::R,true);
    if(Frame==151) Key(EKeys::R,false);
    if(Frame==193) Capture(TEXT("SKS-Reload"));
    if(Frame==267){
        ensureAlways(Player.Ammo==20);
        Mode->Balance.Bot=Mode->Balance.Range[1];
        for(auto Button:Mode->Buttons)
            if(Button->Team==0 && Button->Action==ERangeAction::Refresh) Mode->Activate(Button);
    }
    if(Frame==270){
        for(auto Bot:Mode->Fighters) if(Bot!=&Player){
            CheckParts(Bot->WorldGun,8);
            const FVector Position=Player.GetActorLocation()+FVector(131,0,0);
            Bot->SetActorLocationAndRotation(Position,FRotator(0,90,0));
            Bot->GetController()->SetControlRotation(FRotator(0,90,0));
            break;
        }
        Mode->FeedbackUntil=0;
        PC.SetControlRotation(FRotator(-7,17,0));
        Key(EKeys::One,true);
    }
    if(Frame==271) Key(EKeys::One,false);
    if(Frame==289) Capture(TEXT("SKS-Bot"));
    if(Frame==295){
        auto& Preset=Mode->Balance.Weapons.FindChecked(Mode->Balance.Range[0]);
        Preset.Parts={TEXT("Flash"),TEXT("Tactical"),TEXT("Zoom37"),TEXT("Vertical")};
        Player.ConfigureWeapon();
        CheckParts(Player.FirstGun,5);
        ensureAlways(Player.FirstGun->GetSkeletalMeshAsset() && Player.FirstGun->GetSkeletalMeshAsset()==Player.Loadout->Arsenal->WithoutStock);
        ensureAlways(!Gun.Marksman && Gun.Scoped());
    }
    if(Frame==299) Capture(TEXT("Universal-Kit"));
    if(Frame==300){
        auto& Preset=Mode->Balance.Weapons.FindChecked(Mode->Balance.Range[1]);
        Preset.Parts.Reset();
        Key(EKeys::Two,true);
    }
    if(Frame==301) Key(EKeys::Two,false);
    if(Frame==303){
        ensureAlways(Gun.Marksman && !Gun.Scoped());
        CheckParts(Player.FirstGun,4);
        int32 Sights=0;
        for(auto Part:Player.FirstGun->GetAttachChildren()) Sights+=Part->ComponentHasTag(TEXT("DepotOptic"))?1:0;
        ensureAlways(Sights==1);
        PC.SetControlRotation(FRotator::ZeroRotator);
    }
    if(Frame==310) Capture(TEXT("SKS-Base"));
    if(Frame==313) Key(EKeys::F6,true);
    if(Frame==314) Key(EKeys::F6,false);
    if(Frame==317){
        CheckParts(Player.FirstGun,8);
        ensureAlways(Gun.Marksman && Gun.Scoped());
        auto& Base=Mode->Balance.Weapons.FindChecked(Mode->Balance.Range[0]);
        Base.Parts={TEXT("Flash"),TEXT("Tactical"),TEXT("Zoom37"),TEXT("Vertical")};
        Mode->Balance.Bot=Mode->Balance.Range[0];
        for(auto Bot:Mode->Fighters) if(Bot!=&Player){
            Bot->ConfigureWeapon();
            CheckParts(Bot->WorldGun,5);
        }
        PC.SetControlRotation(FRotator(-7,17,0));
        Mode->FeedbackUntil=0;
    }
    if(Frame==342){
        Capture(TEXT("Universal-Bot"));
        UE_LOG(LogTemp,Display,TEXT("StudioTest passed"));
    }
}
#endif
