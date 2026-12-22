#include "DepotCharacter.h"
#if WITH_EDITOR
#include "Yard.h"
#include "DepotWeapon.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

void TickConfigTest(ADepotCharacter& Player,APlayerController& PC,const FString& Scenario){
    static int32 Frame=0;
    auto Mode=Player.GetWorld()->GetAuthGameMode<AYardMode>();
    if(!Mode) return;
    ++Frame;
    if(Frame!=20) return;
    if(Scenario==TEXT("BadDefault")){
        ensureAlways(Mode->IsBalanceFatal() && Mode->Fighters.IsEmpty());
        UE_LOG(LogTemp,Display,TEXT("ConfigTest bad default fatal=%d fighters=%d"),
            Mode->IsBalanceFatal()?1:0,Mode->Fighters.Num());
    }else if(Scenario==TEXT("BadPersonal")){
        const FDepotStats* Gun=Mode->Balance.Find(0,false);
        const bool bNotice=!Mode->BalanceNotice.IsEmpty() &&
            Player.GetWorld()->GetTimeSeconds()<Mode->BalanceNoticeUntil;
        ensureAlways(!Mode->IsBalanceFatal() && Gun && Mode->Balance.MaxHealth==100 &&
            Gun->Damage==36 && Gun->Magazine==30 && bNotice);
        UE_LOG(LogTemp,Display,TEXT("ConfigTest bad personal fatal=%d damage=%d notice=%d"),
            Mode->IsBalanceFatal()?1:0,Gun?Gun->Damage:0,bNotice?1:0);
    }else if(Scenario==TEXT("ReloadFailure")){
        FString Path,Original;
        bool bPath=FParse::Value(FCommandLine::Get(),TEXT("BalanceActive="),Path);
        bool bRead=false,bWrote=false,bRestored=false;
        const FDepotStats* Before=Mode->Balance.Find(0,false);
        const int32 BeforeDamage=Before?Before->Damage:INDEX_NONE;
        bool bReloaded=true;
        if(bPath){
            bRead=FFileHelper::LoadFileToString(Original,*Path);
            bWrote=FFileHelper::SaveStringToFile(TEXT("{\"version\":2}"),*Path);
            bReloaded=Mode->ReadBalance();
            const FDepotStats* After=Mode->Balance.Find(0,false);
            const int32 AfterDamage=After?After->Damage:INDEX_NONE;
            ensureAlways(!bReloaded && BeforeDamage==AfterDamage);
            if(bRead)bRestored=FFileHelper::SaveStringToFile(Original,*Path);
        }
        ensureAlways(bPath && bRead && bWrote && !bReloaded && bRestored);
        UE_LOG(LogTemp,Display,TEXT("ConfigTest reload failure path=%d read=%d write=%d reloaded=%d restored=%d damage=%d"),
            bPath?1:0,bRead?1:0,bWrote?1:0,bReloaded?1:0,bRestored?1:0,BeforeDamage);
    }else{
        ensureAlways(false);
    }
    FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("ConfigTest-")+Scenario+TEXT(".png"),true,false);
    UE_LOG(LogTemp,Display,TEXT("ConfigTest %s passed"),*Scenario);
}
#endif
