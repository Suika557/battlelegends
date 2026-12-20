#include "Yard.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "UnrealClient.h"
#include "Engine/Canvas.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/DirectionalLight.h"
#include "Components/StaticMeshComponent.h"
#include "Components/LightComponent.h"
#include "Camera/CameraComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl,Arena,"Arena");

static AActor* Block(UWorld* W,FVector P,FVector Size,FLinearColor Color,bool RoundMesh=false){
 auto A=W->SpawnActor<AStaticMeshActor>(P,FRotator::ZeroRotator);
 auto M=A->GetStaticMeshComponent();
 M->SetMobility(EComponentMobility::Movable);
 M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,RoundMesh?TEXT("/Engine/BasicShapes/Sphere.Sphere"):TEXT("/Engine/BasicShapes/Cube.Cube")));
 A->SetActorScale3D(Size/100.);
 auto Mat=M->CreateDynamicMaterialInstance(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")));
 if(Mat) Mat->SetVectorParameterValue(TEXT("Color"),Color);
 return A;
}
AYardMode::AYardMode(){
 DefaultPawnClass=AYardPlayer::StaticClass();
 HUDClass=AYardHUD::StaticClass();
}
void AYardMode::StartPlay(){
 auto W=GetWorld();

 const FLinearColor Sand(.72f,.48f,.28f),Steel(.12f,.19f,.23f),Cream(.94f,.83f,.62f);
 Block(W,{0,0,-51},{6400,4100,100},Sand);
 Block(W,{0,0,1400},{7200,4800,20},{.34f,.63f,.95f});
 for(int S:{-1,1}){
  FLinearColor Mark=S<0?FLinearColor(.02f,.42f,1):FLinearColor(1,.14f,.025f);
  Block(W,{3150.*S,0,400},{100,4100,800},Cream);
  Block(W,{3095.*S,0,240},{12,4000,70},Mark);
  Block(W,{0,2000.*S,400},{6400,100,800},Cream);
  for(int I=-5;I<=5;I++){
   Block(W,{550.*I,1930.*S,350},{66,60,700},Sand);
   Block(W,{550.*I+250,1940.*S,480},{225,30,220},Steel);
  }
  for(int T:{-1,1}){
   double Y=T*650.;
   Block(W,{S*1160.,Y,285},{1140,345,570},Cream);
   Block(W,{S*1160.,Y,550},{1170,375,45},Steel);
   Block(W,{S*1160.,Y,180},{1150,355,42},Mark);
   for(int I=0;I<3;I++){
    FVector P(S*(300.+I*770),T*(I==1?1620.:320.),90);
    Block(W,P,{215,210,180},Steel);
    Block(W,P+FVector(0,0,55),{220,214,16},Sand);
   }
   Block(W,{S*2450.,T*665.,145},{145,510,290},Steel);
   Block(W,{S*2450.,T*665.,285},{152,520,28},Mark);
  }
  Block(W,{0,S*740.,112},{380,535,224},Steel);
  Block(W,{0,S*740.,216},{390,545,20},Sand);
 }
 for(int I=0;I<4;I++){
  auto L=W->SpawnActor<ADirectionalLight>(FVector(0,0,900),FRotator(-24,I*90+25,0));
  auto Light=L->GetLightComponent();
  Light->SetMobility(EComponentMobility::Movable);
  Light->SetCastShadows(false);
  Light->SetIntensity(I?1.6f:3.f);
 }
 Super::StartPlay();
}
AYardPlayer::AYardPlayer(){
 PrimaryActorTick.bCanEverTick=true;
 bUseControllerRotationYaw=true;
 auto Cam=CreateDefaultSubobject<UCameraComponent>(TEXT("Eyes"));
 Cam->SetupAttachment(GetRootComponent());
 Cam->SetRelativeLocation({0,0,65});
 Cam->bUsePawnControlRotation=true;
 Cam->SetEnableFirstPersonScale(true);
 Cam->SetFirstPersonScale(.23f);
 Cam->SetEnableFirstPersonFieldOfView(true);
 Cam->SetFirstPersonFieldOfView(90);
 GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
}
void AYardPlayer::BeginPlay(){
 Super::BeginPlay();
 auto W=GetWorld();
 auto Cam=FindComponentByClass<UCameraComponent>();

 auto MeshAsset=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
 auto Gun=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Weapons/Rifle/Meshes/SKM_Rifle.SKM_Rifle"));
 for(auto Name:{TEXT("MF_Rifle_Idle_ADS"),TEXT("Walk/MF_Rifle_Walk_Fwd"),TEXT("Jog/MF_Rifle_Jog_Fwd"),TEXT("MM_Rifle_Reload")}){
  FString Path=FString(TEXT("/Game/Characters/Mannequins/Anims/Rifle/"))+Name+TEXT(".")+FPaths::GetCleanFilename(Name);
  Clips.Add(LoadObject<UAnimSequence>(nullptr,*Path));
 }
 Squad.SetNum(10);
 for(int I=0;I<10;I++){
  Unit& U=Squad[I];
  U.Team=I/5;
  auto Make=[&](USkeletalMesh* Asset,USceneComponent* Parent,FName Socket){
   auto M=NewObject<USkeletalMeshComponent>(this);
   M->SetupAttachment(Parent,Socket);
   M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
   M->SetSkeletalMesh(Asset);
   if(!I) M->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
   M->RegisterComponent();
   return M;
  };
  U.Model=Make(MeshAsset,I?GetRootComponent():Cam,NAME_None);
  auto Rifle=Make(Gun,U.Model,TEXT("HandGrip_R"));
  Rifle->SetRelativeRotation(FRotator(-5,-6,0));
  PoseUnit(U,0);
  if(I){
   U.Model->SetAbsolute(true,true,true);
   for(int J=0;J<U.Model->GetNumMaterials();J++){
    auto Dye=U.Model->CreateDynamicMaterialInstance(J);
    if(Dye)Dye->SetVectorParameterValue(TEXT("Paint Tint"),J%2?FLinearColor(.045f,.055f,.065f):
      U.Team?FLinearColor(.55f,.085f,.025f):FLinearColor(.035f,.21f,.52f));
   }
   auto Box=Block(W,{},FVector(51,61,184),FLinearColor::Black);
   Box->SetActorHiddenInGame(true);
   auto Comp=CastChecked<AStaticMeshActor>(Box)->GetStaticMeshComponent();
   Comp->SetCollisionResponseToAllChannels(ECR_Ignore);
   Comp->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
   U.Parts.Add(Box);
  }else{
   for(int J=0;J<U.Model->GetNumMaterials();J++){
    auto Sleeve=U.Model->CreateDynamicMaterialInstance(J);
    if(Sleeve)Sleeve->SetVectorParameterValue(TEXT("Paint Tint"),FLinearColor(.09f,.105f,.115f));
   }
   U.Model->HideBoneByName(TEXT("neck_01"),PBO_None);
   U.Model->SetRelativeLocationAndRotation({-12,10,-162},FRotator(0,-90,0));
  }
  SpawnUnit(I);
 }
 UE_LOG(LogTemp,Display,TEXT("Depot 5v5 ready"));
}
void AYardPlayer::SpawnUnit(int Id){
 Unit& U=Squad[Id];
 U.Model->SetVisibility(true,true); U.HP=100; U.Wait=0; U.Shield=1.2f; U.Target=-1; U.Think=0;
 int Slot=Id%5;
 U.Lane=(Slot+Points[1-U.Team])%3-1;
 if(!Id) U.Lane=0;
 U.Pos={(U.Team?1.:-1.)*(2680+Slot*65),U.Lane*1300.+(Id?(Slot>=3?125:-125):0),105};
 if(Id){
  for(auto A:U.Parts){A->SetActorEnableCollision(true);}
  U.Parts[0]->SetActorLocationAndRotation(U.Pos,FRotator(0,U.Team?180:0,0));
 }else{
  SetActorLocation(U.Pos);
  if(Controller) Controller->SetControlRotation(FRotator::ZeroRotator);
  GetCharacterMovement()->StopMovementImmediately();
  Ammo=30; Reload=Fire=Kick=0;
 }
}
void AYardPlayer::PoseUnit(Unit& U,int Pose){
 if(U.Pose==Pose)return;
 U.Pose=Pose;
 if(Clips[Pose]){
  U.Model->PlayAnimation(Clips[Pose],Pose!=3);
  U.Model->SetPlayRate(Pose==3?Clips[Pose]->GetPlayLength()/1.65f:1.f);
 }
}
static constexpr int Goal=100;
void AYardPlayer::Damage(int Id,int Source,int Amount){
 Unit& U=Squad[Id];
 int Team=Squad[Source].Team;
 if(U.HP<=0||U.Shield>0||U.Team==Team||Points[0]>=Goal||Points[1]>=Goal)return;
 if(!Id) Hurt=.26f;
 if(!Source) Hit=.15f;
 U.HP=FMath::Max(0,U.HP-Amount);
 if(U.HP)return;
 ++Points[Team];
 U.Wait=2.5f;
 if(!Source){++Kills;Frag=1.f;}
 U.Model->SetVisibility(false,true); if(!Id) ++Deaths;
 for(auto A:U.Parts){A->SetActorHiddenInGame(true);A->SetActorEnableCollision(false);}
 if(Points[Team]==Goal) UE_LOG(LogTemp,Display,TEXT("Final score %d : %d"),Points[0],Points[1]);
}
void AYardPlayer::RunBots(float Dt){
 auto W=GetWorld();
 FCollisionQueryParams Walls(NAME_None,false,this);
 for(auto& U:Squad) Walls.AddIgnoredActors(U.Parts);
 const FVector Up(0,0,27);
 for(int I=1;I<Squad.Num();I++){
  Unit& U=Squad[I];
  if(!U.HP)continue;
  U.Shot-=Dt; U.Think-=Dt;
  auto Visible=[&](const Unit& V){
   return V.HP>0&&V.Team!=U.Team&&V.Shield<=0&&
   !W->LineTraceTestByChannel(U.Pos+Up,V.Pos+Up,ECC_Visibility,Walls);
  };
  if(U.Think<=0){
   U.Think=FMath::FRandRange(.16f,.32f);
   U.Target=-1;
   double Best=4500;
   for(int J=0;J<Squad.Num();J++){
    double Dist=FVector::Dist(U.Pos,Squad[J].Pos);
    if(Dist<Best&&Visible(Squad[J])){Best=Dist;U.Target=J;}
   }
  }
  FVector Dir(U.Team?-1:1,0,0);
  if(U.Target>=0){
   Unit& V=Squad[U.Target];
   Dir=(V.Pos-U.Pos).GetSafeNormal2D();
   if(U.Shot<=0&&Visible(V)){
    U.Shot=FMath::FRandRange(.22f,.44f);
    bool Land=FMath::FRand()<.54f;
    FVector To=V.Pos+Up;
    if(!Land)To.Z+=115;
    DrawDebugLine(W,U.Pos+Up+Dir*58,To,U.Team?FColor::Orange:FColor::Cyan,false,.06f,0,1.6f);
    if(Land)Damage(U.Target,I,22);
   }
  }else{
   double Dest=(U.Team?-1.:1.)*2180;

   if(FMath::Abs(Dest-U.Pos.X)<15) Dir=FVector::ZeroVector;
   U.Pos+=Dir*Dt*(FMath::Abs(U.Pos.X)<950?165:365);
  }
  U.Model->SetVisibility(U.Team!=0||FVector::Dist2D(U.Pos,Squad[0].Pos)>115,true);
  PoseUnit(U,U.Target>=0?0:FMath::Abs(U.Pos.X)<950?1:2);
  U.Model->SetWorldLocationAndRotation(U.Pos-FVector(0,0,106),FRotator(0,Dir.Rotation().Yaw-90,0));
  U.Parts[0]->SetActorLocationAndRotation(U.Pos-FVector(0,0,14),Dir.Rotation());
 }
}
void AYardPlayer::Tick(float dt){
 Super::Tick(dt);
 auto PC=Cast<APlayerController>(Controller);
 if(!PC||!Squad.Num())return;
 if(Points[0]>=Goal||Points[1]>=Goal){
  if(PC->WasInputKeyJustPressed(EKeys::Enter))UGameplayStatics::OpenLevel(this,TEXT("/Engine/Maps/Entry"));
  return;
 }
 if(FParse::Param(FCommandLine::Get(),TEXT("DepotTest"))){
  static int Frame=0;
  ++Frame;
  if(Frame<220)Squad[0].Shield=1;
  if(Frame==230)GetWorld()->GetWorldSettings()->SetTimeDilation(5);
  if(Frame==95)SetActorLocation({-1990,320,96});
  if(Frame==155)Reload=1.65f;
  if(Frame==90||Frame==150||Frame==200)FScreenshotRequest::RequestScreenshot(false);
 }
 Unit& Me=Squad[0];
 Me.Pos=GetActorLocation();
 for(int I=0;I<Squad.Num();I++){
  Unit& U=Squad[I];
  U.Shield-=dt;
  if(!U.HP&&(U.Wait-=dt)<=0)SpawnUnit(I);
 }
 Fire-=dt; Hurt-=dt; Hit-=dt; Frag-=dt;
 RunBots(dt);
 if(!Me.HP||Points[0]>=Goal||Points[1]>=Goal)return;
 float X,Y;
 PC->GetInputMouseDelta(X,Y);
 Aim=PC->IsInputKeyDown(EKeys::RightMouseButton)||(FParse::Param(FCommandLine::Get(),TEXT("DepotTest"))&&GetActorLocation().Y>200&&Reload<=0);
 auto Cam=FindComponentByClass<UCameraComponent>();
 Cam->SetFieldOfView(FMath::FInterpTo(Cam->FieldOfView,Aim?66.f:94.f,dt,14));
 auto R=PC->GetControlRotation();
 float Sens=Aim?.105f:.16f;
 R.Pitch=FMath::Clamp(FRotator::NormalizeAxis(R.Pitch)+Y*Sens,-85.,85.);
 R.Yaw+=X*Sens;
 PC->SetControlRotation(R);
 bool Sprint=PC->IsInputKeyDown(EKeys::LeftShift)&&!Aim&&!PC->IsInputKeyDown(EKeys::LeftMouseButton);
 GetCharacterMovement()->MaxWalkSpeed=Sprint?550:Aim?180:315;
 float Speed=GetVelocity().Size2D();
 Zoom=FMath::FInterpTo(Zoom,Aim?1.f:0.f,dt,14);
 Stride+=dt*Speed*.026f;
 float Bob=FMath::Min(Speed/400.f,1.f)*(1-Zoom);
 float Punch=FMath::Max(0.f,Fire)*10;
 PoseUnit(Me,Reload>0?3:Speed<30?0:Sprint?2:1);
 float Swap=Reload>0?FMath::Sin(PI*Reload/1.65f):0;
 Me.Model->SetRelativeLocationAndRotation(
  {1.-Punch*3+Swap*12,-4.-Zoom*9-Swap*21+Bob*sin(Stride),-166.+Bob*cos(Stride*2)+Zoom*4},
  FRotator(Punch*2,-90+Zoom*2,Bob*sin(Stride)*2));
 AddMovementInput(GetActorForwardVector(),PC->IsInputKeyDown(EKeys::W)-PC->IsInputKeyDown(EKeys::S));
 AddMovementInput(GetActorRightVector(),PC->IsInputKeyDown(EKeys::D)-PC->IsInputKeyDown(EKeys::A));
 if(PC->WasInputKeyJustPressed(EKeys::SpaceBar))Jump();
 Kick=FMath::Max(0.f,Kick-dt*3);
 if(Reload>0){Reload-=dt;if(Reload<=0)Ammo=30;}
 else if(!Ammo||(Ammo<30&&PC->WasInputKeyJustPressed(EKeys::R)))Reload=1.65f;
 if(Fire<=0&&Reload<=0&&Ammo&&PC->IsInputKeyDown(EKeys::LeftMouseButton)){
  Me.Shield=0;
  Fire=.095f; --Ammo;
  FVector Eye=Cam->GetComponentLocation();
  float Spread=(Aim?.06f:.22f)+Kick*.36f+GetVelocity().Size2D()*.0018f;
  FVector End=Eye+FMath::VRandCone(R.Vector(),FMath::DegreesToRadians(Spread))*9000;
  Kick=FMath::Min(3.f,Kick+.58f);
  R.Pitch=FMath::Min(85.,R.Pitch+(Aim?.21:.38));
  PC->SetControlRotation(R);
  FHitResult H;
  auto W=GetWorld();
  if(W->LineTraceSingleByChannel(H,Eye,End,ECC_Visibility,FCollisionQueryParams(NAME_None,false,this))){
   End=H.ImpactPoint;
   for(int I=5;I<10;I++){
    int Part=Squad[I].Parts.IndexOfByKey(H.GetActor());
    if(Part>=0){Damage(I,0,End.Z>150?110:36);break;}
   }
  }
  DrawDebugLine(W,Eye+R.RotateVector({78,14,-11}),End,FColor::Yellow,false,.038f,0,1);
 }
}
void AYardHUD::DrawHUD(){
 Super::DrawHUD();
 auto A=Cast<AYardPlayer>(GetOwningPawn());
 if(!A||!A->Squad.Num())return;
 auto& Me=A->Squad[0];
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
  Label(FString::FromInt(A->Points[I]),Mid,44,2.4f,I?Red:Blue);
  DrawRect(I?Red:Blue,Mid-50,73,A->Points[I],4);
 }
 Label(TEXT("DEPOT"),X,33,1.2f,White);
 Label(TEXT("FIRST TO 100"),X,56,1,White);
 DrawRect(Dark,22,2*Y-84,240,60);
 Label(FString::Printf(TEXT("HP %03d    K %d   D %d"),Me.HP,A->Kills,A->Deaths),142,2*Y-61,1.24f,White);
 DrawRect(A->Hurt>0?Red:Blue,38,2*Y-42,2*Me.HP,7);
 DrawRect(Dark,2*X-202,2*Y-84,180,60);
 Label(A->Reload>0?FString(TEXT("RELOAD")):FString::Printf(TEXT("%02d / 30"),A->Ammo),2*X-112,2*Y-55,2,White);
 for(int S:{-1,1}){
  float Gap=4+A->Kick*3;
  DrawLine(X+Gap*S,Y,X+(Gap+8)*S,Y,A->Hit>0?Red:White,2);
  DrawLine(X,Y+Gap*S,X,Y+(Gap+8)*S,A->Hit>0?Red:White,2);
 }
 if(A->Frag>0)Label(TEXT("+1   ELIMINATION"),X,Y+65,1.3f,Blue);
 if(Me.Shield>0)Label(TEXT("SPAWN PROTECTION"),X,2*Y-60,1,Blue);
 if(A->Hurt>0){DrawRect(Red,0,0,8,Y*2);DrawRect(Red,X*2-8,0,8,Y*2);}
 bool End=A->Points[0]>=Goal||A->Points[1]>=Goal;
 if(End||!Me.HP){
  DrawRect(Dark,X-230,Y-64,460,128);
  bool Win=A->Points[0]>=Goal;
  Label(End?(Win?TEXT("VICTORY"):TEXT("DEFEAT")):TEXT("ELIMINATED"),X,Y-20,2.5f,Win?Blue:Red);
  Label(End?FString(TEXT("ENTER   /   NEW MATCH")):FString::Printf(TEXT("RESPAWN   %.1f"),Me.Wait),X,Y+28,1.35f,White);
 }
}
