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
    bool bPassed=true;
    auto Check=[&](bool bCondition){
        if(!bCondition)bPassed=false;
        ensureAlways(bCondition);
    };
    if(Scenario==TEXT("BadDefault")){
        Check(Mode->IsBalanceFatal() && Mode->Fighters.IsEmpty());
        UE_LOG(LogTemp,Display,TEXT("ConfigTest bad default fatal=%d fighters=%d"),
            Mode->IsBalanceFatal()?1:0,Mode->Fighters.Num());
    }else if(Scenario==TEXT("BadPersonal")){
        const FDepotStats* Gun=Mode->Balance.Find(0,false);
        const bool bNotice=!Mode->BalanceNotice.IsEmpty() &&
            Player.GetWorld()->GetTimeSeconds()<Mode->BalanceNoticeUntil;
        Check(!Mode->IsBalanceFatal() && Gun && Mode->Balance.MaxHealth==100 &&
            Gun->Damage==36 && Gun->Magazine==30 && bNotice);
        UE_LOG(LogTemp,Display,TEXT("ConfigTest bad personal fatal=%d damage=%d notice=%d"),
            Mode->IsBalanceFatal()?1:0,Gun?Gun->Damage:0,bNotice?1:0);
    }else if(Scenario==TEXT("ReloadFailure")){
        FString SourcePath,SourceBefore,SourceAfter,CopyBefore;
        const bool bSourcePath=FParse::Value(FCommandLine::Get(),TEXT("BalanceActive="),SourcePath);
        const FString CopyPath=FPaths::ProjectSavedDir()/TEXT("ConfigTest/ReloadFailure-copy.json");
        const bool bSeparate=bSourcePath &&
            FPaths::ConvertRelativePathToFull(SourcePath)!=FPaths::ConvertRelativePathToFull(CopyPath);
        const bool bSourceRead=bSourcePath && FFileHelper::LoadFileToString(SourceBefore,*SourcePath);
        const bool bCopyRead=FFileHelper::LoadFileToString(CopyBefore,*CopyPath);
        const FDepotStats* Before=Mode->Balance.Find(0,false);
        const int32 BeforeDamage=Before?Before->Damage:INDEX_NONE;
        const int32 BeforeHP=Mode->Balance.MaxHealth;
        bool bWrote=false,bReloaded=true,bRestored=false;
        if(bCopyRead){
            bWrote=FFileHelper::SaveStringToFile(TEXT("{\"version\":2}"),*CopyPath);
            bReloaded=Mode->ReadBalanceFromPath(CopyPath);
            bRestored=FFileHelper::SaveStringToFile(CopyBefore,*CopyPath);
        }
        const bool bSourceAfter=bSourcePath && FFileHelper::LoadFileToString(SourceAfter,*SourcePath);
        const bool bSourceUnchanged=bSourceAfter && SourceBefore==SourceAfter;
        if(bSourcePath){
            const FDepotStats* After=Mode->Balance.Find(0,false);
            const int32 AfterDamage=After?After->Damage:INDEX_NONE;
            Check(bSeparate && bSourceRead && bSourceUnchanged && bCopyRead && bWrote &&
                !bReloaded && bRestored && After && BeforeDamage==AfterDamage &&
                Mode->Balance.MaxHealth==BeforeHP);
            UE_LOG(LogTemp,Display,
                TEXT("ConfigTest reload failure copy=%s source=%d separate=%d sourceUnchanged=%d read=%d write=%d ")
                TEXT("reloaded=%d restored=%d damage=%d"),
                *CopyPath,bSourcePath?1:0,bSeparate?1:0,bSourceUnchanged?1:0,bCopyRead?1:0,bWrote?1:0,bReloaded?1:0,bRestored?1:0,AfterDamage);
        }else{
            Check(false);
        }
    }else{
        Check(false);
    }
    FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("ConfigTest-")+Scenario+TEXT(".png"),true,false);
    if(bPassed){
        UE_LOG(LogTemp,Display,TEXT("ConfigTest %s passed"),*Scenario);
    }else{
        UE_LOG(LogTemp,Error,TEXT("ConfigTest %s failed"),*Scenario);
    }
}
#endif
