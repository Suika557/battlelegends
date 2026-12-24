#include "Yard.h"
#include "DepotRange.h"
#include "Engine/Engine.h"
#include "DepotCharacter.h"
#include "Engine/World.h"
#include "Engine/Canvas.h"

void AYardHUD::DrawHUD(){
 Super::DrawHUD();
 if(!Canvas)return;
 auto Mode=GetWorld()->GetAuthGameMode<AYardMode>();
 if(Mode && Mode->IsBalanceFatal()){
  const float W=Canvas->SizeX,H=Canvas->SizeY;
  DrawRect(FLinearColor(.012f,.03f,.055f,.97f),0,0,W,H);
  auto Line=[&](FString T,float CY,float Scale,FLinearColor C){
   float Width,Height;
   GetTextSize(T,Width,Height,nullptr,Scale);
   DrawText(T,C,W*.5f-Width*.5f,CY-Height*.5f,nullptr,Scale);
  };
  Line(TEXT("武器配置错误"),H*.42f,2.4f,FLinearColor(1,.2f,.06f));
  Line(TEXT("默认武器配置无法读取，战斗已停止"),H*.55f,1.3f,FLinearColor::White);
  Line(TEXT("请检查 Studio 默认配置后重新启动"),H*.63f,1.1f,FLinearColor(.6f,.8f,1));
  return;
 }
 auto A=Cast<ADepotCharacter>(GetOwningPawn());
 auto Match=GetWorld()->GetGameState<ADepotMatch>();
 if(!GEngine||!A||!Match||!A->Loadout)return;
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
 const bool Scope=A->Weapon->Stats.Scoped() && A->SightBlend()>.91f;
 if(Scope){
  const FLinearColor Ink(.002f,.003f,.005f,.95f);
  // Vignette the periphery of the full-camera zoom, leaving the physical
  // eyepiece and centre sight picture clear. Scale with the current aspect.
  TArray<FCanvasUVTri> Rim;
  constexpr int Segments=96;
  Rim.Reserve(Segments*2);
  const FVector2D Centre(X,Y);
  const float Fade=FMath::SmoothStep(.91f,.99f,A->SightBlend());
  const FLinearColor Inner(0,0,0,.48f*Fade),Outer(0,0,0,.98f*Fade);
  FVector2D Last(1,0);
  for(int I=1;I<=Segments;I++){
   const float Angle=2*PI*I/Segments;
   const FVector2D Next(FMath::Cos(Angle),FMath::Sin(Angle));
   FCanvasUVTri T;
   T.V0_Pos=Centre+Last*(X*.466); T.V0_Color=Inner;
   T.V1_Pos=Centre+Last*(X+Y); T.V1_Color=Outer;
   T.V2_Pos=Centre+Next*(X+Y); T.V2_Color=Outer;
   Rim.Add(T);
   T.V1_Pos=Centre+Next*(X*.466); T.V1_Color=Inner;
   Swap(T.V0_Pos,T.V1_Pos);
   Rim.Add(T);
   Last=Next;
  }
  Canvas->K2_DrawTriangle(nullptr,MoveTemp(Rim));
  const float R=X*.409f/(1.f+5.65f*FMath::Tan(FMath::DegreesToRadians(47.f))/(5.6f*A->ScopePower));
  for(int Sign:{-1,1}){
   DrawLine(X+Sign*6,Y,X+Sign*R,Y,Ink,1);
   DrawLine(X,Y+Sign*6,X,Y+Sign*R,Ink,1);
   DrawLine(X+Sign*R*.56f,Y,X+Sign*R,Y,Ink,4);
   for(int I=1;I<=6;I++){
    const float D=Sign*R*.078f*I, T=(I%2?.015f:.029f)*R;
    DrawLine(X+D,Y-T,X+D,Y+T,Ink,1);
    DrawLine(X-T,Y+D,X+T,Y+D,Ink,1);
   }
  }
  DrawLine(X,Y+R*.56f,X,Y+R,Ink,4);
  Label(FString::Printf(TEXT("%dX"),A->ScopePower),X+R*.47f,Y+R*.5f,1.24f,Ink);
 }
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
 DrawRect(A->Hurt>0?Red:Blue,38,2*Y-42,200.f*A->HP/A->MaxHealth,7);
 DrawRect(Dark,2*X-202,2*Y-84,180,60);
 Label(A->Reload>0?FString(TEXT("RELOAD")):FString::Printf(TEXT("%02d / %d"),A->Ammo,A->Weapon->Stats.Magazine),2*X-112,2*Y-55,2,White);
 if(Scope || (A->Weapon->Stats.HasOptic() && !A->Weapon->Stats.Scoped() && A->SightBlend()>.82f)){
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
  bool Win=Points[Stats->Team==1?1:0]>=Goal;
  Label(End?(Win?TEXT("VICTORY"):TEXT("DEFEAT")):TEXT("ELIMINATED"),X,Y-20,2.5f,Win?Blue:Red);
  Label(End?FString(TEXT("ENTER   /   NEW MATCH")):FString::Printf(TEXT("RESPAWN   %.1f"),A->Wait),X,Y+28,1.35f,White);
 }
 if(Mode && !Mode->BalanceNotice.IsEmpty() && GetWorld()->GetTimeSeconds()<Mode->BalanceNoticeUntil){
  float Width,Height;
  GetTextSize(Mode->BalanceNotice,Width,Height,nullptr,1.15f);
  DrawRect(Dark,X-Width*.5f-18,Y*.36f-Height*.5f-10,Width+36,Height+20);
  Label(Mode->BalanceNotice,X,Y*.36f,1.15f,FLinearColor::Yellow);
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
    const auto& Gun=Player.Weapon->Stats;
    Panel(226*S,55*S,404*S,66*S,Mint);
    Text(FString::Printf(TEXT("[1 / 2 / 3]   %s    F6 重载"),*Gun.Name.Left(12)),226*S,41*S,20*S,Paper);
    Text(FString::Printf(TEXT("%d 发每分    伤害 %d    弹量 %d    开镜 %d ms"),
        FMath::RoundToInt32(60./Gun.Interval),Gun.Damage,Gun.Magazine,FMath::RoundToInt32(1000.*Gun.AdsTime)),
        226*S,69*S,18*S,Mint);
    Panel(W-179*S,55*S,310*S,66*S,Range.Safe(Player)?Mint:Team[1]);
    Text(FString::Printf(TEXT("友军  %d      /      敌军  %d"),Range.Alive(0),Range.Alive(1)),W-179*S,41*S,22*S,Paper);
    Text(Range.Safe(Player)?TEXT("安全区    越过黄线可受伤"):TEXT("交战区    返回黄线后方进入安全区"),W-179*S,69*S,18*S,Range.Safe(Player)?Mint:Team[1]);
    if(!Player.HP) return;
    if(Range.HitUntil>GetWorld()->GetTimeSeconds()){
        Panel(226*S,114*S,404*S,36*S,Mint);
        Text(Range.HitSummary,226*S,114*S,18*S,Paper);
    }
    if(Range.FeedbackUntil>GetWorld()->GetTimeSeconds() && !Range.Inspected.IsValid()){
        Panel(W*.5f,58*S,270*S,40*S,Mint);
        Text(Range.Feedback,W*.5f,58*S,21*S,Paper);
    }
    if(auto Target=Range.Inspected.Get();Target && Target->HP){
        Panel(W*.5f,58*S,314*S,34*S,Team[Target->Team()]);
        Text(FString::Printf(TEXT("%s    HP %d / %d    %.1f m"),Target->Team()?TEXT("敌军"):TEXT("友军"),
            Target->HP,Target->MaxHealth,Range.InspectedMeters),W*.5f,58*S,20*S,Paper);
    }
}
