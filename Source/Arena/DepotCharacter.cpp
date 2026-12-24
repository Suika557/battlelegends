#include "DepotCharacter.h"
#include "Yard.h"
#include "DepotRange.h"
#include "DepotBodyMesh.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "DrawDebugHelpers.h"

ADepotCharacter::ADepotCharacter(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer.SetDefaultSubobjectClass<UDepotBodyMesh>(ACharacter::MeshComponentName)){
    PrimaryActorTick.bCanEverTick=true;
    AutoPossessAI=EAutoPossessAI::Disabled;
    bUseControllerRotationYaw=true;
    GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch=true;
    GetCharacterMovement()->MaxWalkSpeed=380;
    GetCharacterMovement()->MaxWalkSpeedCrouched=180;
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    Weapon=CreateDefaultSubobject<UDepotWeapon>(TEXT("Weapon"));
    Eyes=CreateDefaultSubobject<UCameraComponent>(TEXT("Eyes"));
    Eyes->SetupAttachment(GetRootComponent());
    Eyes->SetRelativeLocation({0,0,65});
    Eyes->bUsePawnControlRotation=true;
    Arms=CreateDefaultSubobject<UDepotBodyMesh>(TEXT("Arms"));
    Arms->SetupAttachment(Eyes);
    FirstGun=CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstGun"));
    FirstGun->SetupAttachment(Arms);
    WorldGun=CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("WorldGun"));
    WorldGun->SetupAttachment(GetMesh());
    for(auto Part:{Arms.Get(),FirstGun.Get()}){
        Part->SetCastShadow(false);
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
    if(!Controller) return;
    GetWorldTimerManager().ClearTimer(RespawnTimer);
    ConfigureWeapon();
    if(!Loadout) return;
    HP=MaxHealth;
    LowReady=Wait=Reload=Slide=SlideLock=Kick=Hurt=Hit=AimTime=Zoom=CameraDrop=0;
    Aim=false; Shield=1.2f; LastPose=LastArmPose=-1;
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
    if(Controller) Controller->StopMovement();
    GetCharacterMovement()->DisableMovement();
    SetActorHiddenInGame(true);
    SetActorEnableCollision(false);
    if(Wait<=0) return;
    GetWorldTimerManager().SetTimer(RespawnTimer,FTimerDelegate::CreateWeakLambda(this,[this](){
        if(auto Mode=GetWorld()->GetAuthGameMode<AYardMode>()) Mode->Respawn(this);
    }),Wait,false);
}

void ADepotCharacter::ConfigureWeapon(){
    auto Mode=GetWorld()->GetAuthGameMode<AYardMode>();
    if(!Mode) return;
    if(MaxHealth!=Mode->Balance.MaxHealth){
        MaxHealth=Mode->Balance.MaxHealth;
        if(HP>0) HP=MaxHealth;
    }
    Weapon->Configure(Mode->Balance,!IsPlayerControlled());
    if(auto Mapped=Mode->ResolveLoadout(Weapon->Stats)) Loadout=Mapped;
    else UE_LOG(LogTemp,Warning,TEXT("No loadout mapping for weapon %s"),*Weapon->Stats.Id);
    if(!Loadout) return;
    ScopePower=3;
    if(GetMesh()->GetSkeletalMeshAsset()){
        MountRifle(WorldGun,GetMesh());
        if(IsPlayerControlled()) MountRifle(FirstGun,Arms);
    }
    Ammo=Weapon->Stats.Magazine;
    Reload=ReloadBlend=Kick=0;
    LastPose=LastArmPose=-1;
}

void ADepotCharacter::ReloadWeapon(){
    if(Reload<=0 && Ammo<Weapon->Stats.Magazine) Reload=Weapon->Stats.ReloadTime;
}

FHitResult ADepotCharacter::TraceSight(FVector Start,FVector Direction,float Range) const {
    FHitResult Result;
    GetWorld()->LineTraceSingleByChannel(Result,Start,Start+Direction*Range,ECC_Visibility,
        FCollisionQueryParams(SCENE_QUERY_STAT(DepotSight),false,this));
    return Result;
}

FHitResult ADepotCharacter::CrosshairTrace(APlayerController& PC) const {
    int32 Width=0,Height=0;
    PC.GetViewportSize(Width,Height);
    FVector Origin,NearPoint,Direction;
    FRotator View;
    PC.GetPlayerViewPoint(Origin,View);
    if(Width<=0 || Height<=0 ||
        !PC.DeprojectScreenPositionToWorld(Width*.5f,Height*.5f,NearPoint,Direction)){
        Direction=View.Vector();
    }
    // Start at the camera, even for surfaces closer than the projection near plane.
    return TraceSight(Origin,Direction,9000.f);
}

void ADepotCharacter::UpdateLowReady(const FHitResult& Sight,float Dt){
    float Target=0;
    if(Sight.bBlockingHit && !Cast<APawn>(Sight.GetActor())){
        const float Near=FMath::Min(Loadout->LowerFull,Loadout->LowerStart-1.f);
        Target=1.f-FMath::SmoothStep(Near,Loadout->LowerStart,Sight.Distance);
    }
    float Duration=Target>LowReady?Loadout->LowerSeconds:Loadout->RaiseSeconds;
    LowReady=FMath::FInterpConstantTo(LowReady,Target,Dt,1.f/FMath::Max(Duration,.02f));
}

FVector ADepotCharacter::ChestPoint() const {
    const double Half=GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    return GetActorLocation()+FVector(0,0,FMath::Min(Half*.2,Half-HeadZone-8.));
}

void ADepotCharacter::FireAI(FVector Start,FVector Direction){
    if(IsPlayerControlled() || !Weapon->Clock.Ready() || Reload>0 || !Controller) return;
    const FVector Horizontal=Direction.GetSafeNormal2D();
    if(GetActorForwardVector().Dot(Horizontal)<.966) return;
    ResolveShot(TraceSight(Start,FMath::VRandCone(Direction,FMath::DegreesToRadians(Weapon->Stats.Spread)),9000.f));
}

void ADepotCharacter::ResolveShot(const FHitResult& H){
    auto Mode=GetWorld()->GetAuthGameMode<AYardMode>();
    auto State=Mode?Mode->GetGameState<ADepotMatch>():nullptr;
    if(!State || State->Finished() || !Controller || !HP || Reload>0 || !Weapon->Clock.Ready()) return;
    if(Ammo<=0){ReloadWeapon();return;}
    --Ammo;
    Shield=0;
    const auto& Stats=Weapon->Stats;
    Weapon->Clock.Fired(IsPlayerControlled()?Stats.Interval:FMath::Max(Stats.AIInterval,Stats.Interval));
    Kick=FMath::Min(3.f,Kick+.58f);
    if(IsPlayerControlled()){
        auto R=Controller->GetControlRotation();
        R.Pitch=FMath::Min(85.,FRotator::NormalizeAxis(R.Pitch)+(Aim?Stats.AimKick:Stats.Kick));
        if(Stats.Yaw>0) R.Yaw+=FMath::FRandRange(-Stats.Yaw,Stats.Yaw);
        Controller->SetControlRotation(R);
    }
#if WITH_EDITOR
    if(IsPlayerControlled()) LastPlayerShot=H;
#endif
    const FVector End=H.bBlockingHit?H.ImpactPoint:H.TraceEnd;
    if(H.bBlockingHit){
        auto Victim=Cast<ADepotCharacter>(H.GetActor());
        auto Practice=Cast<ADepotRange>(Mode);
        if(Victim && !(Practice && Practice->Safe(*Victim)) && Victim->HP && Victim->Team()!=Team() && Victim->Shield<=0){
            // The capsule follows stairs and crouch. Use the target's local height, not world Z.
            float HalfHeight=Victim->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
            bool HeadHit=(End.Z-Victim->GetActorLocation().Z)>HalfHeight-Victim->HeadZone;
            const int32 Damage=Stats.DamageAt(H.Distance*.01,HeadHit);
            const int32 Loss=FMath::Min(Victim->HP,Damage);
            Victim->HP-=Loss;
            if(Practice && IsPlayerControlled()){
                Practice->HitSummary=FString::Printf(TEXT("%s  %.1f m    伤害 %d    扣血 %d"),
                    HeadHit?TEXT("头部"):TEXT("身体"),H.Distance*.01,Damage,Loss);
                Practice->HitUntil=GetWorld()->GetTimeSeconds()+2.5;
            }
            Hit=.15f;
            Victim->Hurt=.26f;
            if(!Victim->HP) Mode->Eliminate(Victim,this);
        }
    }
    // Cosmetic only. Don't start a tracer behind the wall on very close hits.
    const FVector Direction=(H.TraceEnd-H.TraceStart).GetSafeNormal();
    if(FVector::DistSquared(H.TraceStart,End)>FMath::Square(90.)){
        DrawDebugLine(GetWorld(),H.TraceStart+Direction*65+GetActorRightVector()*12-FVector(0,0,10),
            End,Team()?FColor::Orange:FColor::Cyan,false,.04f,0,1);
    }else if(H.bBlockingHit){
        DrawDebugPoint(GetWorld(),End+H.ImpactNormal*.5f,5.f,FColor::Orange,false,.09f);
    }
}

void ADepotCharacter::Tick(float Dt){
    Super::Tick(Dt);
    auto Match=GetWorld()->GetGameState<ADepotMatch>();
    auto PC=Cast<APlayerController>(Controller);
    if(!Match || !Controller || !Loadout) return;
#if WITH_EDITOR
    static const bool bRangeTest=FParse::Param(FCommandLine::Get(),TEXT("RangeTest"));
    static const bool bDepotTest=FParse::Param(FCommandLine::Get(),TEXT("DepotTest"));
    static const bool bStudioTest=FParse::Param(FCommandLine::Get(),TEXT("StudioTest"));
    FString ConfigScenario;
    if(PC && FParse::Value(FCommandLine::Get(),TEXT("ConfigTest="),ConfigScenario)){
        extern void TickConfigTest(ADepotCharacter&,APlayerController&,const FString&);
        TickConfigTest(*this,*PC,ConfigScenario);
    }
    if(PC && bStudioTest){
        extern void TickStudioTest(ADepotCharacter&,APlayerController&);
        TickStudioTest(*this,*PC);
    }
    if(PC && bRangeTest){
        extern void TickRangeTest(ADepotCharacter&,APlayerController&);
        TickRangeTest(*this,*PC);
    }
    if(PC && bDepotTest){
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
    Shield-=Dt; Weapon->Clock.Advance(Dt); Hurt-=Dt; Hit-=Dt; Frag-=Dt; SlideLock-=Dt;
    Kick=FMath::Max(0.f,Kick-Dt*3);
    if(Reload>0 && (Reload-=Dt)<=0){Ammo=Weapon->Stats.Magazine; Reload=0;}
    if(!Ammo && Weapon->Clock.Ready()) ReloadWeapon();
    if(PC) InputFrame(Dt);
    else UpdateLowReady(TraceSight(GetPawnViewLocation(),GetBaseAimRotation().Vector(),Loadout->LowerStart),Dt);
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
    const bool Scoped=Aim && Weapon->Stats.Scoped();
    if(Scoped){
        const int Steps=int(PC->WasInputKeyJustPressed(EKeys::MouseScrollUp))-int(PC->WasInputKeyJustPressed(EKeys::MouseScrollDown));
        ScopePower=FMath::Clamp(ScopePower+Steps,3,7);
    }
    float Sens=Scoped?.16f/ScopePower:Aim?.105f:.16f;
    auto R=PC->GetControlRotation();
    R.Pitch=FMath::Clamp(FRotator::NormalizeAxis(R.Pitch)+Y*Sens,-85.,85.);
    R.Yaw+=X*Sens;
    PC->SetControlRotation(R);
    bool Fire=PC->IsInputKeyDown(EKeys::LeftMouseButton);
    bool Sprint=PC->IsInputKeyDown(EKeys::LeftShift)&&!Aim&&!Fire;
    Move->MaxWalkSpeed=Sprint?SprintSpeed:Aim?Weapon->Stats.AimSpeed:Weapon->Stats.Speed;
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
    // The visible reticle selects a single hit before recoil. Pose never feeds back into aiming.
    const FHitResult Sight=CrosshairTrace(*PC);
    if(auto Practice=GetWorld()->GetAuthGameMode<ADepotRange>())
        Practice->HandleInput(*PC,*this,Sight);
    UpdateLowReady(Sight,Dt);
    // The marksman action requires a fresh press, including after a reload.
    const bool Trigger=Weapon->Stats.Marksman?PC->WasInputKeyJustPressed(EKeys::LeftMouseButton):Fire;
    if(!Trigger || Reload>0){
        Weapon->Clock.Left=FMath::Max(0.,Weapon->Clock.Left);
        return;
    }
    // Bound catch-up after hitches. Never accumulate credit while the trigger is up.
    for(int32 I=0;I<(Weapon->Stats.Marksman?1:4) && Weapon->Clock.Ready() && Ammo>0;++I) ResolveShot(Sight);
}
