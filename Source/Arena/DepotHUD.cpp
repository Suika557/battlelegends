#include "Yard.h"
#include "DepotRange.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "DepotCharacter.h"
#include "Engine/World.h"
#include "Engine/Canvas.h"

void AYardHUD::DrawHUD(){
 Super::DrawHUD();
 auto A=Cast<ADepotCharacter>(GetOwningPawn());
 auto Match=GetWorld()->GetGameState<ADepotMatch>();
 if(!A||!Match||!A->Loadout)return;
 auto Stats=A->GetPlayerState<ADepotScore>();
 if(!Stats)return;
 int32 Points[]={Match->Blue,Match->Red};
 int32 Goal=Match->Goal;
 float X=Canvas->SizeX*.5f,Y=Canvas->SizeY*.5f;
 FLinearColor Blue(.09f,.64f,1),Dark(.012f,.03f,.055f,.92f),Red(1,.2f,.06f),White=FLinearColor::White;
 auto Label=[&](FString T,float CX,float CY,float Scale,FLinearColor C){
  float Width,Height;
  GetTextSize(T,Width,Height,nullptr,Scale);
  DrawText(T,C,CX-Width/2,CY-Height/2,nullptr,Scale);
 };
 if(auto Range=GetWorld()->GetAuthGameMode<ADepotRange>()) DrawRange(*Range,*A);
 else {
 DrawRect(Dark,X-176,15,352,62);
 for(int I=0;I<2;I++){
  float Mid=X+(I?120:-120);
  Label(FString::FromInt(Points[I]),Mid,44,2.4f,I?Red:Blue);
  DrawRect(I?Red:Blue,Mid-50,73,100.f*Points[I]/Goal,4);
 }
 Label(TEXT("DEPOT"),X,33,1.2f,White);
 Label(FString::Printf(TEXT("FIRST TO %d"),Goal),X,56,1,White);
 }
 DrawRect(Dark,22,2*Y-84,240,60);
 Label(FString::Printf(TEXT("HP %03d    K %d   D %d"),A->HP,Stats->Kills,Stats->Deaths),142,2*Y-61,1.24f,White);
 DrawRect(A->Hurt>0?Red:Blue,38,2*Y-42,2*A->HP,7);
 DrawRect(Dark,2*X-202,2*Y-84,180,60);
 Label(A->Reload>0?FString(TEXT("RELOAD")):FString::Printf(TEXT("%02d / %d"),A->Ammo,A->Loadout->Magazine),2*X-112,2*Y-55,2,White);
 if(A->Loadout->OpenSight && A->SightBlend()>.82f){
  float Radius=FMath::Max(1.05f,Canvas->SizeX*.0011f);
  DrawRect(FLinearColor(1,.015f,.001f,.28f),X-Radius-1,Y-Radius-1,Radius*2+2,Radius*2+2);
  DrawRect(A->Hit>0?White:FLinearColor(1,.03f,.008f),X-Radius,Y-Radius,Radius*2,Radius*2);
 }else for(int S:{-1,1}){
  float Gap=4+A->Kick*3;
  DrawLine(X+Gap*S,Y,X+(Gap+8)*S,Y,A->Hit>0?Red:White,2);
  DrawLine(X,Y+Gap*S,X,Y+(Gap+8)*S,A->Hit>0?Red:White,2);
 }
 if(A->Frag>0)Label(TEXT("+1   ELIMINATION"),X,Y+65,1.3f,Blue);
 if(A->Shield>0)Label(TEXT("SPAWN PROTECTION"),X,2*Y-60,1,Blue);
 if(A->Hurt>0){DrawRect(Red,0,0,8,Y*2);DrawRect(Red,X*2-8,0,8,Y*2);}
 bool End=Points[0]>=Goal||Points[1]>=Goal;
 if(End||!A->HP){
  DrawRect(Dark,X-230,Y-64,460,128);
  bool Win=Points[0]>=Goal;
  Label(End?(Win?TEXT("VICTORY"):TEXT("DEFEAT")):TEXT("ELIMINATED"),X,Y-20,2.5f,Win?Blue:Red);
  Label(End?FString(TEXT("ENTER   /   NEW MATCH")):FString::Printf(TEXT("RESPAWN   %.1f"),A->Wait),X,Y+28,1.35f,White);
 }
}

void AYardHUD::DrawRange(ADepotRange& Range,ADepotCharacter& Player){
    const float W=Canvas->SizeX,H=Canvas->SizeY,S=FMath::Min(W/1440.f,H/810.f);
    const FLinearColor Paper(.95f,.98f,1),Ink(.006f,.016f,.03f,.92f),Mint(.22f,1,.7f);
    const FLinearColor Team[]={FLinearColor(.08f,.65f,1),FLinearColor(1,.27f,.1f)};
    auto Font=GEngine->GetLargeFont();
    auto Text=[&](FString Str,float X,float Y,float Size,FLinearColor Color){
        float Width,Height;
        GetTextSize(Str,Width,Height,Font);
        float Scale=Size/FMath::Max(1.f,Height);
        DrawText(Str,Color,X-Width*Scale*.5f,Y-Height*Scale*.5f,Font,Scale);
    };
    auto Panel=[&](float X,float Y,float Width,float Height,FLinearColor Edge){
        DrawRect(Ink,X-Width/2,Y-Height/2,Width,Height);
        DrawRect(Edge,X-Width/2,Y-Height/2,Width,2*S);
    };
    Panel(213*S,55*S,378*S,66*S,Mint);
    Text(TEXT("武器测试    [1] 标准    [2] 速射    [3] 重型"),213*S,41*S,21*S,Paper);
    const TCHAR* Names[]={TEXT("标准"),TEXT("速射"),TEXT("重型")};
    Text(FString::Printf(TEXT("%s   /   %d 发每分     伤害 %d     弹量 %d"),Names[Range.Selected],
        FMath::RoundToInt(60.f/Player.Loadout->Interval),Player.Loadout->Damage,Player.Loadout->Magazine),
        213*S,69*S,20*S,Mint);
    Panel(W-179*S,55*S,310*S,66*S,Range.Safe(Player)?Mint:Team[1]);
    Text(FString::Printf(TEXT("友军  %d      /      敌军  %d"),Range.Alive(0),Range.Alive(1)),W-179*S,41*S,22*S,Paper);
    Text(Range.Safe(Player)?TEXT("安全区    越过黄线可受伤"):TEXT("交战区    返回黄线后方进入安全区"),W-179*S,69*S,18*S,Range.Safe(Player)?Mint:Team[1]);
    if(!Player.HP) return;
    auto PC=GetOwningPlayerController();
    FVector Eye;
    FRotator View;
    PC->GetPlayerViewPoint(Eye,View);
    TArray<FBox2D> Occupied;
    bool Near=false;
    auto Caption=[&](ARangeButton* Button){
        const FVector Anchor=Button->LabelPoint();
        const double Dist=(Anchor-Eye).Size();
        FVector2D Pos;
        if(Dist>460 || !PC->ProjectWorldLocationToScreen(Anchor,Pos,true)) return;
        bool Active=Button==Range.Focus;
        const float X=Pos.X,Y=Pos.Y;
        const float Size=S*FMath::Clamp(255./Dist,.8,1.18);
        const FVector2D Extent(69*Size,32*Size);
        FBox2D Box(Pos-Extent,Pos+Extent);
        if(!Active && (X<0 || X>W || Y<0 || Y>H ||
            Occupied.ContainsByPredicate([&](const FBox2D& Other){return Other.Intersect(Box);}))) return;
        Occupied.Add(Box);
        Near=true;
        const int32 T=Button->Team;
        const bool Refresh=Button->Action==ERangeAction::Refresh;
        FString Name=T?TEXT("敌军"):TEXT("友军");
        FString Title=Refresh?TEXT("刷新")+Name:Name+(Button->Action==ERangeAction::Fire?TEXT("开火"):TEXT("移动"));
        FString State=Refresh?TEXT("全员归位"):Range.Enabled(*Button)?TEXT("已开启"):TEXT("已关闭");
        Panel(X,Y,134*Size,59*Size,Active?Mint:Team[T]);
        Text(Title,X,Y-11*Size,24*Size,Team[T]);
        if(Active && !Refresh) State=Range.Enabled(*Button)?TEXT("关闭"):TEXT("开启");
        Text((Active?FString(TEXT("[E] ")):FString())+State,X,Y+14*Size,18*Size,Active?Mint:Paper);
        FVector2D Key;
        if(PC->ProjectWorldLocationToScreen(Button->GetActorLocation(),Key,true))
            DrawLine(X,Y+29*Size,Key.X,Key.Y,Active?Mint:Team[T],2*S);
    };
    if(Range.Focus) Caption(Range.Focus);
    if(!Player.Aim && !Range.Inspected.IsValid())
        for(auto Button:Range.Buttons) if(Button!=Range.Focus) Caption(Button);
    if(Near){
        Panel(W*.5f,H-119*S,360*S,38*S,Mint);
        Text(TEXT("对准按钮或浮标    按 E 操作"),W*.5f,H-119*S,21*S,Paper);
    }
    if(Range.FeedbackUntil>GetWorld()->GetTimeSeconds() && !Range.Inspected.IsValid()){
        Panel(W*.5f,58*S,270*S,40*S,Mint);
        Text(Range.Feedback,W*.5f,58*S,21*S,Paper);
    }
    if(auto Target=Range.Inspected.Get();Target && Target->HP){
        Panel(W*.5f,58*S,226*S,34*S,Team[Target->Team()]);
        Text(FString::Printf(TEXT("%s    HP %d    %.1f m"),Target->Team()?TEXT("敌军"):TEXT("友军"),
            Target->HP,Player.GetDistanceTo(Target)*.01),W*.5f,58*S,20*S,Paper);
    }
}
