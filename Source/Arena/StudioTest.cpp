#if WITH_EDITOR
#include "DepotCharacter.h"
#include "DepotRange.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "InputKeyEventArgs.h"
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
        UE_LOG(LogTemp,Display,TEXT("StudioTest passed"));
    }
}
#endif
