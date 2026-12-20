#include "Yard.h"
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
 DrawRect(Dark,X-176,15,352,62);
 for(int I=0;I<2;I++){
  float Mid=X+(I?120:-120);
  Label(FString::FromInt(Points[I]),Mid,44,2.4f,I?Red:Blue);
  DrawRect(I?Red:Blue,Mid-50,73,100.f*Points[I]/Goal,4);
 }
 Label(TEXT("DEPOT"),X,33,1.2f,White);
 Label(FString::Printf(TEXT("FIRST TO %d"),Goal),X,56,1,White);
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
