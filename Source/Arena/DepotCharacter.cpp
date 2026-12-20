#include "DepotCharacter.h"
#include "Yard.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "DrawDebugHelpers.h"

ADepotCharacter::ADepotCharacter(){
    PrimaryActorTick.bCanEverTick=true;
    AutoPossessAI=EAutoPossessAI::Disabled;
    bUseControllerRotationYaw=true;
    GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch=true;
    GetCharacterMovement()->MaxWalkSpeed=380;
    GetCharacterMovement()->MaxWalkSpeedCrouched=180;
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    Eyes=CreateDefaultSubobject<UCameraComponent>(TEXT("Eyes"));
    Eyes->SetupAttachment(GetRootComponent());
    Eyes->SetRelativeLocation({0,0,65});
    Eyes->bUsePawnControlRotation=true;
    Eyes->SetEnableFirstPersonScale(true);
    Eyes->SetFirstPersonScale(.23f);
    Eyes->SetEnableFirstPersonFieldOfView(true);
    Eyes->SetFirstPersonFieldOfView(90);
    Arms=CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Arms"));
    Arms->SetupAttachment(Eyes);
    FirstGun=CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstGun"));
    FirstGun->SetupAttachment(Arms);
    WorldGun=CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("WorldGun"));
    WorldGun->SetupAttachment(GetMesh());
    for(auto Part:{Arms.Get(),FirstGun.Get()}){
        Part->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
        Part->SetOnlyOwnerSee(true);
    }
    GetMesh()->SetOwnerNoSee(true);
    WorldGun->SetOwnerNoSee(true);
    GetMesh()->SetRelativeLocationAndRotation({0,0,-89},FRotator(0,-90,0));
    for(auto Part:{Arms.Get(),FirstGun.Get(),GetMesh(),WorldGun.Get()})
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

int32 ADepotCharacter::Team() const {
    auto Stats=GetPlayerState<ADepotScore>();
    return Stats?Stats->Team:0;
}

void ADepotCharacter::Deploy(const FTransform& Spawn){
    if(!Loadout) return;
    HP=100; Ammo=Loadout->Magazine;
    Wait=Reload=Slide=SlideLock=Kick=Cooldown=Hurt=Hit=Zoom=CameraDrop=0;
    Aim=false; Shield=1.2f; LastPose=-1;
    SetActorLocationAndRotation(Spawn.GetLocation(),Spawn.Rotator(),false,nullptr,ETeleportType::TeleportPhysics);
    Controller->SetControlRotation(Spawn.Rotator());
    SetActorEnableCollision(true);
    SetActorHiddenInGame(false);
    ResumeWalking();
    UnCrouch();
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    SetupMeshes();
    Visuals(0);
}

void ADepotCharacter::Fall(){
    ResumeWalking();
    Controller->StopMovement();
    GetCharacterMovement()->DisableMovement();
    SetActorHiddenInGame(true);
    SetActorEnableCollision(false);
    GetWorldTimerManager().SetTimer(RespawnTimer,FTimerDelegate::CreateWeakLambda(this,[this](){
        if(auto Mode=GetWorld()->GetAuthGameMode<AYardMode>()) Mode->Respawn(this);
    }),Wait,false);
}

void ADepotCharacter::ReloadWeapon(){
    if(Reload<=0 && Ammo<Loadout->Magazine) Reload=Loadout->ReloadTime;
}

void ADepotCharacter::FireAt(FVector Start,FVector Direction,float Spread){
    auto Mode=GetWorld()->GetAuthGameMode<AYardMode>();
    if(!Mode || !HP || Reload>0 || Cooldown>0 || Mode->GetGameState<ADepotMatch>()->Finished()) return;
    if(Ammo<=0){ReloadWeapon();return;}
    --Ammo;
    Shield=0;
    Cooldown=IsPlayerControlled()?Loadout->Interval:FMath::Max(.32f,Loadout->Interval);
    Kick=FMath::Min(3.f,Kick+.58f);
    if(IsPlayerControlled()){
        auto R=Controller->GetControlRotation();
        R.Pitch=FMath::Min(85.,FRotator::NormalizeAxis(R.Pitch)+(Aim?.21:.38));
        Controller->SetControlRotation(R);
    }
    FVector End=Start+FMath::VRandCone(Direction,FMath::DegreesToRadians(Spread))*9000;
    FHitResult H;
    if(GetWorld()->LineTraceSingleByChannel(H,Start,End,ECC_Visibility,FCollisionQueryParams(NAME_None,false,this))){
        End=H.ImpactPoint;
        auto Victim=Cast<ADepotCharacter>(H.GetActor());
        if(Victim && Victim->HP && Victim->Team()!=Team() && Victim->Shield<=0){
            // The capsule follows stairs and crouch. Use the target's local height, not world Z.
            float HalfHeight=Victim->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
            bool HeadHit=(End.Z-Victim->GetActorLocation().Z)>HalfHeight-29;
            Victim->HP=FMath::Max(0,Victim->HP-(HeadHit?Loadout->HeadDamage:Loadout->Damage));
            Hit=.15f;
            Victim->Hurt=.26f;
            if(!Victim->HP) Mode->Eliminate(Victim,this);
        }
    }
    DrawDebugLine(GetWorld(),Start+Direction*65+GetActorRightVector()*12-FVector(0,0,10),
        End,Team()?FColor::Orange:FColor::Cyan,false,.04f,0,1);
}

void ADepotCharacter::Tick(float Dt){
    Super::Tick(Dt);
    auto Match=GetWorld()->GetGameState<ADepotMatch>();
    auto PC=Cast<APlayerController>(Controller);
    if(!Match || !Controller || !Loadout) return;
#if WITH_EDITOR
    if(PC && FParse::Param(FCommandLine::Get(),TEXT("DepotTest"))){
        extern void TickDepotTest(ADepotCharacter&,APlayerController&,bool);
        TickDepotTest(*this,*PC,Match->Finished());
    }
#endif
    if(Match->Finished()){
        if(PC && PC->WasInputKeyJustPressed(EKeys::Enter))
            UGameplayStatics::OpenLevel(this,FName(*UGameplayStatics::GetCurrentLevelName(this)));
        return;
    }
    if(!HP){Wait=FMath::Max(0.f,Wait-Dt);return;}
    Shield-=Dt; Cooldown-=Dt; Hurt-=Dt; Hit-=Dt; Frag-=Dt; SlideLock-=Dt;
    Kick=FMath::Max(0.f,Kick-Dt*3);
    if(Reload>0 && (Reload-=Dt)<=0){Ammo=Loadout->Magazine; Reload=0;}
    if(!Ammo && Cooldown<=0) ReloadWeapon();
    if(PC) InputFrame(Dt);
    Visuals(Dt);
}

void ADepotCharacter::StartSlide(){
    auto Move=GetCharacterMovement();
    if(SlideLock>0 || !Move->IsMovingOnGround() || GetVelocity().Size2D()<430) return;
    SlideDir=GetVelocity().GetSafeNormal2D();
    Slide=SlideDuration;
    SlideLock=SlideDuration+.45f;
    Crouch();
    Move->GroundFriction=0;
    Move->BrakingDecelerationWalking=0;
    Move->MaxWalkSpeedCrouched=SlideSpeed;
    Move->Velocity=SlideDir*SlideSpeed;
}

void ADepotCharacter::ResumeWalking(){
    auto Move=GetCharacterMovement();
    const auto Defaults=GetClass()->GetDefaultObject<ADepotCharacter>()->GetCharacterMovement();
    Move->GroundFriction=Defaults->GroundFriction;
    Move->BrakingDecelerationWalking=Defaults->BrakingDecelerationWalking;
    Move->MaxWalkSpeedCrouched=Defaults->MaxWalkSpeedCrouched;
    Slide=0;
}

void ADepotCharacter::InputFrame(float Dt){
    auto PC=CastChecked<APlayerController>(Controller);
    auto Move=GetCharacterMovement();
    float X,Y;
    PC->GetInputMouseDelta(X,Y);
    Aim=PC->IsInputKeyDown(EKeys::RightMouseButton) && Reload<=0;
    float Sens=Aim?.105f:.16f;
    auto R=PC->GetControlRotation();
    R.Pitch=FMath::Clamp(FRotator::NormalizeAxis(R.Pitch)+Y*Sens,-85.,85.);
    R.Yaw+=X*Sens;
    PC->SetControlRotation(R);
    bool Fire=PC->IsInputKeyDown(EKeys::LeftMouseButton);
    bool Sprint=PC->IsInputKeyDown(EKeys::LeftShift)&&!Aim&&!Fire;
    Move->MaxWalkSpeed=Sprint?SprintSpeed:Aim?225:380;
    if(PC->WasInputKeyJustPressed(EKeys::LeftControl)) StartSlide();
    if(Slide>0){
        Slide-=Dt;
        if(Slide<=0 || !Move->IsMovingOnGround()) ResumeWalking();
        else Move->Velocity=SlideDir*FMath::Lerp(325.f,SlideSpeed,Slide/SlideDuration);
    }
    if(Slide<=0){
        if(PC->IsInputKeyDown(EKeys::LeftControl)) Crouch(); else UnCrouch();
        AddMovementInput(GetActorForwardVector(),PC->IsInputKeyDown(EKeys::W)-PC->IsInputKeyDown(EKeys::S));
        AddMovementInput(GetActorRightVector(),PC->IsInputKeyDown(EKeys::D)-PC->IsInputKeyDown(EKeys::A));
        if(PC->WasInputKeyJustPressed(EKeys::SpaceBar)) Jump();
    }
    if(PC->WasInputKeyJustPressed(EKeys::R)) ReloadWeapon();
    if(Fire) FireAt(Eyes->GetComponentLocation(),R.Vector(),(Aim?.06f:.22f)+Kick*.36f+GetVelocity().Size2D()*.0018f);
}
