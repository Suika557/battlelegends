#include "DepotMotion.h"
#include "DepotCharacter.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TwoBoneIK.h"

#include "DepotStandardMotion.inl"

bool FDepotMotion::Mount(ADepotCharacter& Player)
{
	const auto& Stats = Player.WeaponComp->Stats;
	bVertical = Stats.EquippedParts.Contains(TEXT("grip-vertical"));
	bRedDot = Stats.EquippedParts.Contains(TEXT("optic-redDot"));
	if(Stats.Id != TEXT("standard") || Stats.EquippedParts.Num() != int32(bRedDot) + int32(bVertical) || Stats.Parts.Num() != int32(bVertical) ||
	   Stats.Parts.Contains(TEXT("Vertical")) != bVertical)
	{
		return false;
	}
	auto* Gun = Player.FirstGunComp.Get();
	auto* Arms = Player.ArmsComp.Get();
	auto* Asset = LoadObject<USkeletalMesh>(nullptr, FDepotStandard::Model);
	if(!Asset || !Arms->GetSkeletalMeshAsset())
	{
		return false;
	}
	const TMap<EAction, FString> Names = {{EAction::Idle, TEXT("Inspect")},
										  {EAction::Fire, TEXT("Fire")},
										  {EAction::Tactical, TEXT("ReloadTactical")},
										  {EAction::Empty, TEXT("ReloadEmpty")}};
	for(const auto& Item : Names)
	{
		const FString GunPath = FString(FDepotStandard::WeaponBase) + Item.Value;
		const FString BodyPath = FString(FDepotStandard::ArmsBase) + Item.Value;
		auto& Pair = Pairs.Add(Item.Key);
		Pair.Weapon.Reset(LoadObject<UAnimSequence>(nullptr, *GunPath));
		Pair.Arms.Reset(LoadObject<UAnimSequence>(nullptr, *BodyPath));
		if(!Pair.Weapon.IsValid() || !Pair.Arms.IsValid() || Pair.Weapon->GetSkeleton() != Asset->GetSkeleton() ||
		   Pair.Arms->GetSkeleton() != Arms->GetSkeletalMeshAsset()->GetSkeleton() ||
		   !FMath::IsNearlyEqual(Pair.Arms->GetPlayLength(), Pair.Weapon->GetPlayLength(), .002f))
		{
			return false;
		}
	}
	auto& Idle = Pairs.FindChecked(EAction::Idle);
	Neutral = Sample(Idle.Arms.Get(), TEXT("ik_hand_gun"), 0) * FTransform(FRotator(0, -90, 0));
	WeaponRest = Sample(Idle.Weapon.Get(), TEXT("weapon"), 0);
	if(!LoadCarry(*Arms))
	{
		return false;
	}
	const FQuat Axes = FDepotStandard::Axes();
	Grip = FTransform(Axes, Axes.RotateVector(FDepotStandard::Front));
	TArray<const TCHAR*> Paths = {FDepotStandard::Stock, FDepotStandard::Rear, bRedDot ? FDepotStandard::Dot : FDepotStandard::Iron};
	if(bVertical)
	{
		Paths.Add(FDepotStandard::Handle);
	}
	TArray<UStaticMesh*> Parts;
	for(const TCHAR* Path : Paths)
	{
		auto* Piece = LoadObject<UStaticMesh>(nullptr, Path);
		if(!Piece)
		{
			return false;
		}
		Parts.Add(Piece);
	}

	// Evaluate both meshes in camera space. The weapon must finish before the wrists.
	Gun->AttachToComponent(Player.EyesComp, FAttachmentTransformRules::SnapToTargetIncludingScale);
	Player.EyesComp->bEnableFirstPersonScale = true;
	Gun->EmptyOverrideMaterials();
	Gun->SetSkeletalMesh(Asset);
	Gun->SetVisibility(true);
	Gun->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Gun->AddTickPrerequisiteActor(&Player);
	Arms->AddTickPrerequisiteComponent(Gun);
	for(auto* Mesh : {Gun, Arms})
	{
		Mesh->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
		Mesh->SetDisablePostProcessBlueprint(true);
		Mesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	}
	for(int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		auto* PartComp = NewObject<UStaticMeshComponent>(&Player);
		PartComp->SetupAttachment(Gun, TEXT("weapon"));
		PartComp->ComponentTags.Add(TEXT("Kit"));
		PartComp->SetForceDisableNanite(true);
		PartComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		PartComp->SetCanEverAffectNavigation(false);
		PartComp->SetCastShadow(false);
		PartComp->SetOnlyOwnerSee(true);
		PartComp->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
		PartComp->SetStaticMesh(Parts[Index]);
		const FVector Position = Index == 2 && bRedDot ? FDepotStandard::LensMount : FVector::ZeroVector;
		PartComp->SetRelativeTransform(Index == 3 ? Grip : FTransform(Axes, Axes.RotateVector(Position)));
		PartComp->RegisterComponent();
	}
	UE_LOG(LogTemp, Display, TEXT("Standard view active: %s, red dot %d, vertical %d"), *Asset->GetName(), bRedDot, bVertical);
	return true;
}

void FDepotMotion::Unmount(ADepotCharacter& Player)
{
	auto* Gun = Player.FirstGunComp.Get();
	Player.ArmsComp->RemoveTickPrerequisiteComponent(Gun);
	Gun->RemoveTickPrerequisiteActor(&Player);
	Player.EyesComp->bEnableFirstPersonScale = false;
	Player.EyesComp->bEnableFirstPersonFieldOfView = false;
	Gun->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::None);
	Player.ArmsComp->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::None);
	Gun->SetAnimation(nullptr);
	Player.ArmsComp->SetDisablePostProcessBlueprint(false);
	Gun->SetDisablePostProcessBlueprint(false);
	Gun->AttachToComponent(Player.ArmsComp, FAttachmentTransformRules::SnapToTargetIncludingScale);
}

FTransform FDepotMotion::Sample(UAnimSequence* Clip, FName Bone, float At) const
{
	const auto& Ref = Clip->GetSkeleton()->GetReferenceSkeleton();
	FTransform Result = FTransform::Identity;
	for(int32 Index = Ref.FindBoneIndex(Bone); Index != INDEX_NONE; Index = Ref.GetParentIndex(Index))
	{
		FTransform Local;
		Clip->GetBoneTransform(Local, FSkeletonPoseBoneIndex(Index), FAnimExtractContext(double(At)), false);
		Result *= Local;
	}
	return Result;
}

void FDepotMotion::Fire()
{
	Shots = Shots % FDepotStandard::Burst + 1;
	Carry.Kick = FMath::Min(FDepotStandard::KickLimit, Carry.Kick + 1.f);
}

float FDepotMotion::ReloadFrame(float Alpha, bool bEmpty) const
{
	const FVector& Marks = bEmpty ? FDepotStandard::EmptyMarks : FDepotStandard::TacticalMarks;
	const FVector2D Out(ADepotCharacter::DepotReloadMagOutFraction, ADepotCharacter::DepotReloadMagInFraction);
	if(Alpha < Out.X)
	{
		return Marks.X * Alpha / Out.X;
	}
	if(Alpha < Out.Y)
	{
		return FMath::Lerp(Marks.X, Marks.Y, (Alpha - Out.X) / (Out.Y - Out.X));
	}
	return FMath::Lerp(Marks.Y, Marks.Z, (Alpha - Out.Y) / (1. - Out.Y));
}

bool FDepotMotion::LoadCarry(const USkeletalMeshComponent& ArmsComp)
{
	Carry.Still.Reset(LoadObject<UAnimSequence>(nullptr, FDepotStandard::Still));
	Carry.Jog.Reset(LoadObject<UAnimSequence>(nullptr, FDepotStandard::Jog));
	const auto* Mesh = ArmsComp.GetSkeletalMeshAsset();
	for(auto* Clip : {Carry.Still.Get(), Carry.Jog.Get()})
	{
		if(!Clip || Clip->GetSkeleton() != Mesh->GetSkeleton() || Clip->GetPlayLength() <= 0.f)
		{
			return false;
		}
	}

	const auto& Ref = Mesh->GetRefSkeleton();
	const auto& Skeleton = Mesh->GetSkeleton()->GetReferenceSkeleton();
	Carry.Tracks.Init(INDEX_NONE, Ref.GetNum());
	Carry.Local.Init(FTransform::Identity, Ref.GetNum());
	for(int32 Index = 1; Index < Ref.GetNum(); ++Index)
	{
		const FName Bone = Ref.GetBoneName(Index);
		const FString Name = Bone.ToString();
		const bool bUpper = Name.StartsWith(TEXT("spine_")) || Name.StartsWith(TEXT("clavicle_")) || Name.StartsWith(TEXT("ik_hand"));
		const bool bInherit = Carry.Tracks[Ref.GetParentIndex(Index)] != INDEX_NONE && !Name.StartsWith(TEXT("neck_"));
		if(bUpper || bInherit)
		{
			Carry.Tracks[Index] = Skeleton.FindBoneIndex(Bone);
		}
	}

	const int32 Gun = Ref.FindBoneIndex(TEXT("ik_hand_gun"));
	return Carry.Tracks.IsValidIndex(Gun) && Carry.Tracks[Gun] != INDEX_NONE;
}

void FDepotMotion::AddTurnInput(double Yaw)
{
	const float Turn = Carry.Turn + float(Yaw) * FDepotStandard::TurnGain;
	Carry.Turn = FMath::Clamp(Turn, -FDepotStandard::TurnLimit, FDepotStandard::TurnLimit);
}

void FDepotMotion::UpdateCarry(ADepotCharacter& Player, float Dt, float Focus)
{
	auto* Move = Player.GetCharacterMovement();
	const bool bGround = Move->IsMovingOnGround();
	const bool bCrouch = Move->IsCrouching();
	const bool bIdle = Action == EAction::Idle;
	const bool bRun = bGround && Player.bSprinting && !bCrouch && !Player.Aim && bIdle;
	const FVector Velocity = Player.GetVelocity();
	const float Speed = Velocity.Size2D();
	if(!Carry.bGround && bGround)
	{
		Carry.Landing = FMath::Max(Carry.Landing, FMath::Clamp(-Carry.LastZ / FDepotStandard::LandingSpeed, 0.f, 1.f));
	}

	Carry.LastZ = Velocity.Z;
	Carry.bGround = bGround;
	Carry.Landing *= FMath::Exp(-FDepotStandard::LandingDecay * Dt);
	Carry.Turn *= FMath::Exp(-FDepotStandard::TurnDecay * Dt);
	Carry.Kick *= FMath::Exp(-FDepotStandard::KickDecay * Dt);
	const float Fast = bRun ? FMath::SmoothStep(FDepotStandard::RunStart, FDepotStandard::RunFull, Speed) : 0.f;
	const float Walk = bGround ? FMath::Min(Speed / FDepotStandard::WalkSpeed, 1.f) : 0.f;
	Carry.Run = FMath::FInterpConstantTo(Carry.Run, Fast, Dt, bRun ? FDepotStandard::RunIn : FDepotStandard::RunOut);
	Carry.Walk = FMath::FInterpTo(Carry.Walk, Walk, Dt, FDepotStandard::WalkResponse);
	Carry.Crouch = FMath::FInterpTo(Carry.Crouch, bCrouch ? 1.f : 0.f, Dt, FDepotStandard::CrouchResponse);
	Carry.Weight = FMath::FInterpConstantTo(Carry.Weight, bIdle ? 1.f : 0.f, Dt, bIdle ? FDepotStandard::CarryIn : FDepotStandard::CarryOut);

	const float Run = FMath::SmoothStep(0.f, 1.f, Carry.Run);
	const float Pace = FMath::Lerp(FDepotStandard::WalkRate, FDepotStandard::RunRate, Run);
	Carry.Step = FMath::Fmod(Carry.Step + Dt * Pace * FMath::Max(FDepotStandard::MinPace, Carry.Walk), 1.f);
	Carry.Breath = FMath::Fmod(Carry.Breath + Dt / FDepotStandard::BreathSeconds, 1.f);
	const float StillAt = Carry.Breath * Carry.Still->GetPlayLength();
	const float JogAt = Carry.Step * Carry.Jog->GetPlayLength();
	const FAnimExtractContext StillTime{double(StillAt)};
	const FAnimExtractContext JogTime{double(JogAt)};
	for(int32 Index = 1; Carry.Weight > 0.f && Index < Carry.Tracks.Num(); ++Index)
	{
		if(Carry.Tracks[Index] == INDEX_NONE)
		{
			continue;
		}

		const FSkeletonPoseBoneIndex Track(Carry.Tracks[Index]);
		FTransform& Local = Carry.Local[Index];
		Carry.Still->GetBoneTransform(Local, Track, StillTime, false);
		if(Run > KINDA_SMALL_NUMBER)
		{
			FTransform Jog;
			Carry.Jog->GetBoneTransform(Jog, Track, JogTime, false);
			Local.BlendWith(Jog, Run);
		}
	}

	const float Weight = FMath::SmoothStep(0.f, 1.f, Carry.Weight) * (1.f - Focus);
	Carry.Delta = FTransform::Identity;
	if(Weight > 0.f)
	{
		// Include the IK parent and root, as in the neutral reference.
		FTransform Anchor = Sample(Carry.Still.Get(), TEXT("ik_hand_gun"), StillAt);
		if(Run > KINDA_SMALL_NUMBER)
		{
			Anchor.BlendWith(Sample(Carry.Jog.Get(), TEXT("ik_hand_gun"), JogAt), Run);
		}
		Anchor *= FTransform(FRotator(0, -90, 0));
		Carry.Delta.BlendWith(Neutral.Inverse() * Anchor, Weight);
	}
}

void FDepotMotion::BlendLocomotion(const USkeletalMeshComponent& ArmsComp, TArray<FTransform>& InOutBones) const
{
	const auto& Ref = ArmsComp.GetSkeletalMeshAsset()->GetRefSkeleton();
	const float Weight = FMath::SmoothStep(0.f, 1.f, Carry.Weight);
	const float Alpha = FMath::SmoothStep(0.f, 1.f, Exit.Progress);
	const bool bBlend = Exit.Progress < 1.f && Exit.Local.Num() == InOutBones.Num();
	if(InOutBones.Num() == Carry.Tracks.Num() && (Weight > 0.f || bBlend))
	{
		for(int32 Index = InOutBones.Num() - 1; Index > 0; --Index)
		{
			FTransform Local = InOutBones[Index].GetRelativeTransform(InOutBones[Ref.GetParentIndex(Index)]);
			if(Carry.Tracks[Index] != INDEX_NONE)
			{
				FTransform Upper = Carry.Local[Index];
				Upper.SetScale3D(Local.GetScale3D());
				Local.BlendWith(Upper, Weight);
				if(bBlend)
				{
					Local.BlendWith(Exit.Local[Index], 1.f - Alpha);
				}
			}
			InOutBones[Index] = Local;
		}

		for(int32 Index = 1; Index < InOutBones.Num(); ++Index)
		{
			InOutBones[Index] *= InOutBones[Ref.GetParentIndex(Index)];
		}
	}
}

void FDepotMotion::CaptureExit(const USkeletalMeshComponent& ArmsComp, const USkeletalMeshComponent& GunComp, bool bQuick)
{
	const auto& Bones = ArmsComp.GetComponentSpaceTransforms();
	const auto& Ref = ArmsComp.GetSkeletalMeshAsset()->GetRefSkeleton();
	Exit.Local.Reset();
	if(Bones.Num() == Ref.GetNum())
	{
		Exit.Local.Append(Bones.GetData(), Bones.Num());
		for(int32 Index = Bones.Num() - 1; Index > 0; --Index)
		{
			Exit.Local[Index] = Bones[Index].GetRelativeTransform(Bones[Ref.GetParentIndex(Index)]);
		}
	}

	const FTransform Root = FTransform(FRotator(0, 90, 0)) * ArmsComp.GetRelativeTransform();
	Exit.Delta = GunComp.GetRelativeTransform().GetRelativeTransform(Root);
	Exit.Hip = Hip;
	Exit.Left = LeftWeight;
	Exit.bQuick = bQuick;
	Exit.Progress = 0.f;
}

void FDepotMotion::AdvanceAction(ADepotCharacter& Player, float Dt)
{
	auto& ArmsComp = *Player.ArmsComp;
	auto& GunComp = *Player.FirstGunComp;
	const auto Phase = Player.ReloadPhase;
	const bool bReload = Phase == EDepotReloadPhase::Stage1 || Phase == EDepotReloadPhase::Stage2 || Phase == EDepotReloadPhase::Stage3;
	const auto& Stats = Player.WeaponComp->Stats;
	const float Pulse = FMath::Clamp(float(Player.WeaponComp->Clock.Left / Stats.Interval), 0.f, 1.f);
	const bool bFiring = Shots > 0 && Pulse > 0.f;
	const bool bTail = Action == EAction::Fire && Time * FDepotStandard::Rate >= FDepotStandard::Release - KINDA_SMALL_NUMBER;
	EAction Next = EAction::Idle;
	float Frame = 0.f;
	if(bReload)
	{
		Shots = 0;
		Next = Player.bReloadStartedEmpty ? EAction::Empty : EAction::Tactical;
		Frame = ReloadFrame(FMath::Clamp(1. - Player.Reload / Stats.ReloadTime, 0., 1.), Player.bReloadStartedEmpty);
	}
	else if(bFiring)
	{
		Next = EAction::Fire;
		Frame = 1.f + (Shots - Pulse) * FDepotStandard::ShotSpacing;
	}
	else if(Action == EAction::Fire || Shots > 0)
	{
		// All burst lengths share the release frames. Never advance gameplay time here.
		const float Length = Pairs.FindChecked(EAction::Fire).Arms->GetPlayLength();
		const float End = FMath::Min(float(UE_ARRAY_COUNT(DepotFireAngles)), Length * FDepotStandard::Rate);
		if(Shots > 0 || Time * FDepotStandard::Rate < End - KINDA_SMALL_NUMBER)
		{
			Next = EAction::Fire;
			Frame = FMath::Min(Shots > 0 ? FDepotStandard::Release : (Time + Dt) * FDepotStandard::Rate, End);
		}
		Shots = 0;
	}

	const bool bRestart = bFiring && bTail && !bReload;
	const bool bChanged = Action != Next || bRestart;
	const bool bFromIdle = Action == EAction::Idle && Next == EAction::Fire && Exit.Progress >= 1.f;
	if(bChanged && Action != EAction::None && !bFromIdle)
	{
		const bool bCancel = Phase == EDepotReloadPhase::CancelRecover || Player.SwitchPhase != EDepotSwitchPhase::None;
		CaptureExit(ArmsComp, GunComp, bCancel || Next != EAction::Idle);
	}
	else if(Exit.Progress < 1.f)
	{
		const float Duration = Exit.bQuick ? FDepotStandard::QuickSeconds : FDepotStandard::ExitSeconds;
		Exit.Progress = FMath::Min(1.f, Exit.Progress + Dt / Duration);
		if(Exit.Progress >= 1.f)
		{
			Exit.Local.Reset();
		}
	}

	auto& Pair = Pairs.FindChecked(Next);
	auto* BodyNode = ArmsComp.GetSingleNodeInstance();
	auto* GunNode = GunComp.GetSingleNodeInstance();
	if(Action != Next || !BodyNode || BodyNode->GetCurrentAsset() != Pair.Arms.Get() || !GunNode || GunNode->GetCurrentAsset() != Pair.Weapon.Get())
	{
		ArmsComp.SetAnimation(Pair.Arms.Get());
		GunComp.SetAnimation(Pair.Weapon.Get());
		ArmsComp.SetPlayRate(0.f);
		GunComp.SetPlayRate(0.f);
	}

	Action = Next;
	Time = FMath::Min(Frame / FDepotStandard::Rate, Pair.Arms->GetPlayLength());
	ArmsComp.SetPosition(Time, false);
	GunComp.SetPosition(Time, false);
}

void FDepotMotion::Update(ADepotCharacter& Player, float Dt, float Lower, const FQuat& Sway)
{
	const float Focus = Player.SightBlend();
	AdvanceAction(Player, Dt);
	UpdateCarry(Player, Dt, Focus);
	PlaceView(Player, Lower, Focus, Sway);
}

void FDepotMotion::PlaceView(ADepotCharacter& Player, float Lower, float Focus, const FQuat& Sway)
{
	const bool bReload = Action == EAction::Empty || Action == EAction::Tactical;
	const float Frame = Time * FDepotStandard::Rate;
	GripFrame = 1.f;
	// Reconstruct the authored view without rotating the gameplay camera.
	FQuat Camera = FDepotStandard::RestView.Quaternion();
	if(Action != EAction::Idle)
	{
		const TConstArrayView<FRotator> Angles = Action == EAction::Fire	  ? MakeConstArrayView(DepotFireAngles)
												 : Action == EAction::Empty ? MakeConstArrayView(DepotReloadEmptyAngles)
																		  : MakeConstArrayView(DepotReloadTacticalAngles);
		const float SampleFrame = FMath::Clamp(Frame - 1.f, 0.f, float(Angles.Num() - 1));
		const int32 A = FMath::FloorToInt(SampleFrame);
		const int32 B = FMath::Min(A + 1, Angles.Num() - 1);
		const float T = SampleFrame - A;
		Camera = FQuat::Slerp(Angles[A].Quaternion(), Angles[B].Quaternion(), T);
		if(bReload)
		{
			const TConstArrayView<float> Frames =
				Action == EAction::Empty ? MakeConstArrayView(DepotReloadEmptyGrip) : MakeConstArrayView(DepotReloadTacticalGrip);
			GripFrame = FMath::Abs(Frames[B] - Frames[A]) > FDepotStandard::GripJump ? Frames[A] : FMath::Lerp(Frames[A], Frames[B], T);
		}
	}
	const float Run = FMath::SmoothStep(0.f, 1.f, Carry.Run);
	const float Step = Carry.Step * 2.f * PI;
	const float Walk = Carry.Walk * FDepotStandard::StrideScale;
	const float Stride = Walk * (1.f - Focus * FDepotStandard::AimStride) * (1.f - Run * FDepotStandard::RunStride);
	const float Land = Carry.Landing * (1.f - Carry.Landing) * 4.f;
	const float Vertical = FMath::Clamp(Carry.LastZ / FDepotStandard::VerticalSpeed, -1.f, 1.f);
	const float Side = FVector::DotProduct(Player.GetVelocity(), Player.GetActorRightVector());
	const float Lean = FMath::Clamp(Side / FDepotStandard::SideSpeed, -1.f, 1.f);
	const float Pitch = -FDepotStandard::VerticalPitch * Vertical - FDepotStandard::LandingPitch * Land;
	const float Drop = -FDepotStandard::LandDrop * Land - FDepotStandard::VerticalDrop * Vertical - FDepotStandard::CrouchDrop * Carry.Crouch;
	const FRotator Drag(Pitch + Stride * FDepotStandard::BobPitch * FMath::Cos(Step * 2.f),
						-Carry.Turn - FDepotStandard::WaveYaw * Stride * FMath::Sin(Step),
						Lean * FDepotStandard::SideRoll + Carry.Crouch * FDepotStandard::CrouchRoll);
	const FVector Inertia(-FDepotStandard::LandBack * Land, -FDepotStandard::TurnSide * Carry.Turn, Drop);
	const FRotator Tilt = FMath::Lerp(FDepotStandard::Hip, FDepotStandard::Run, Run);
	const float Ready = 1.f - Lower;
	Hip = FTransform(Camera, FDepotStandard::Origin).Inverse() * FTransform(Drag * Ready, Inertia * Ready);
	Hip *= FTransform(Tilt * Ready, FVector(0., 0., FDepotStandard::RunRise * Run * Ready));
	FTransform Delta = Carry.Delta;
	if(Exit.Progress < 1.f)
	{
		const float Previous = 1.f - FMath::SmoothStep(0.f, 1.f, Exit.Progress);
		Hip.BlendWith(Exit.Hip, Previous);
		Delta.BlendWith(Exit.Delta, Previous);
	}

	const float Height = bRedDot ? FDepotStandard::DotHeight : FDepotStandard::IronHeight;
	FTransform Aim = (FTransform(FVector(0, 0, Height)) * Neutral).Inverse() * FTransform(FVector(FDepotStandard::EyeDepth, 0, 0));
	if(Action == EAction::Fire)
	{
		const auto Current = Sample(Pairs.FindChecked(Action).Weapon.Get(), TEXT("weapon"), Time);
		Aim = Current.Inverse() * WeaponRest * Aim;
	}
	Aim.AddToTranslation(FVector(-FDepotStandard::RecoilTravel * Carry.Kick, 0, 0));
	FTransform Root;
	if(!bRedDot)
	{
		Aim *= FTransform(FRotator(FDepotStandard::SightPitch, 0, 0));
	}
	Root.Blend(Hip, Aim, Focus);
	Root *= FTransform(FRotator(-Player.Loadout->ViewDropDegrees * Player.LowReady, 0, 0));
	// Match the viewmodel lens using angular compensation, keeping the gameplay projection for sway.
	const float Fov = FMath::Lerp(FDepotStandard::HipFov, bRedDot ? FDepotStandard::RedFov : FDepotStandard::IronFov, Focus);
	const float Ratio = FMath::Tan(FMath::DegreesToRadians(Fov * .5f)) / FMath::Tan(FMath::DegreesToRadians(Player.EyesComp->FieldOfView * .5f));
	Player.EyesComp->bEnableFirstPersonFieldOfView = true;
	Player.EyesComp->FirstPersonFieldOfView = Fov;
	Player.EyesComp->FirstPersonScale = FMath::Lerp(1.f, FDepotStandard::LowReadyScale, Player.LowReady);
	const FRotator Angles = Sway.Rotator();
	Root *= FTransform(FRotator(Angles.Pitch * Ratio, Angles.Yaw * Ratio, Angles.Roll));
	const float Arc = 4.f * Lower * (1.f - Lower);
	const FRotator Stow(-FDepotStandard::StowPitch * Lower, 0., -FDepotStandard::StowRoll * Arc);
	Root *= FTransform(Stow, FVector(0., FDepotStandard::StowSide * Arc, -FDepotStandard::Stow * Lower));
	Player.ArmsComp->SetRelativeTransform(FTransform(FRotator(0, -90, 0)) * Root);
	Player.FirstGunComp->SetRelativeTransform(Delta * Root);
}

void FDepotMotion::ConstrainHands(ADepotCharacter& Player, TArray<FTransform>& InOutBones)
{
	auto& Arms = *Player.ArmsComp;
	auto& Gun = *Player.FirstGunComp;
	BlendLocomotion(Arms, InOutBones);
	const FTransform ToBody = Gun.GetRelativeTransform().GetRelativeTransform(Arms.GetRelativeTransform());
	const FTransform Weapon = Gun.GetSocketTransform(TEXT("weapon"), RTS_Component) * ToBody;
	const FTransform Space = FTransform(FDepotStandard::Axes()) * Weapon;
	for(int32 Side = 0; Side < 2; ++Side)
	{
		const bool bRight = Side == 1;
		const FDepotContact* Left = nullptr;
		const FDepotContact* Right = nullptr;
		for(const auto& Key : DepotContacts)
		{
			if(Key.Side != Side)
			{
				continue;
			}
			if(Key.Frame <= GripFrame && (!Left || Key.Frame > Left->Frame))
			{
				Left = &Key;
			}
			if(Key.Frame >= GripFrame && (!Right || Key.Frame < Right->Frame))
			{
				Right = &Key;
			}
		}
		Left = Left ? Left : Right;
		Right = Right ? Right : Left;
		if(!Left || !Right)
		{
			continue;
		}
		const float Alpha = Left == Right ? 0.f : (GripFrame - Left->Frame) / (Right->Frame - Left->Frame);
		float Weight = FMath::Lerp(Left->Weight, Right->Weight, Alpha);
		if(!bRight)
		{
			const float Progress = FMath::SmoothStep(0.f, 1.f, Exit.Progress);
			Weight = FMath::Lerp(Exit.Left, Weight, Progress);
			LeftWeight = Weight;
		}
		if(Weight > KINDA_SMALL_NUMBER)
		{
			const auto& Start = Left->Weight > 0 ? *Left : *Right;
			const auto& End = Right->Weight > 0 ? *Right : *Left;
			FTransform Target;
			Target.Blend(Start.Anchor(Gun, ToBody), End.Anchor(Gun, ToBody), Alpha);
			const bool bHolding = Start.Bone == TEXT("weapon") && End.Bone == TEXT("weapon");
			if(bHolding && (bRight || bVertical))
			{
				const auto& Fit = bRight ? DepotRearFit : DepotFrontFit;
				const FTransform Mount = bRight ? Space : Grip * Weapon;
				if(!bRight)
				{
					Target = FTransform(DepotRVG.Rotation.GetNormalized(), DepotRVG.Wrist) * Mount;
					const float Peel = 4.f * Weight * (1.f - Weight);
					Target.AddToTranslation(Mount.TransformVectorNoScale(FDepotStandard::Around) *
											(Peel / FMath::Max(FDepotStandard::PeelLimit, Weight)));
				}
				const FQuat Basis = Mount.GetRotation();
				Target.AddToTranslation(Basis.RotateVector(Fit.Shift));
				Target.SetRotation((Basis * Fit.Wrist * Basis.Inverse() * Target.GetRotation()).GetNormalized());
			}
			Solve(Arms, InOutBones, bRight, Target, Weight);
			if(bHolding && (bRight || bVertical))
			{
				Curl(Arms, InOutBones, bRight, Weight);
			}
		}
		if(!bRight && (Action == EAction::Empty || Action == EAction::Tactical))
		{
			const float Frame = Time * FDepotStandard::Rate;
			const FVector Offset = Clearance(Frame, Weight);
			const int32 Wrist = Arms.GetBoneIndex(TEXT("hand_l"));
			if(!Offset.IsNearlyZero() && InOutBones.IsValidIndex(Wrist))
			{
				FTransform Cleared = InOutBones[Wrist];
				Cleared.AddToTranslation(Space.TransformVectorNoScale(Offset));
				Solve(Arms, InOutBones, false, Cleared, 1.f);
			}
		}
	}
}

FVector FDepotMotion::Clearance(float Frame, float Weight) const
{
	FVector Offset = FVector::ZeroVector;
	for(const auto& Path : DepotPaths)
	{
		if(Path.bEmpty == (Action == EAction::Empty) && (Path.bOptic ? bRedDot : bVertical))
		{
			Offset += Path.Shift * Path.Weight(Frame);
		}
	}
	if(bVertical)
	{
		const bool bEmpty = Action == EAction::Empty;
		const auto& Approach = bEmpty ? FDepotStandard::EmptyApproach : FDepotStandard::TacticalApproach;
		const float Blend = FMath::SmoothStep(FDepotStandard::CurlBegin, FDepotStandard::CurlEnd, Weight);
		Offset += FMath::Lerp(FDepotStandard::Open, Approach.Shift, Blend) * Approach.Weight(Frame);
	}
	return Offset;
}

void FDepotMotion::Solve(USkeletalMeshComponent& ArmsComp, TArray<FTransform>& InOutBones, bool bRight, const FTransform& Target, float Weight)
{
	const int32 Upper = ArmsComp.GetBoneIndex(bRight ? TEXT("upperarm_r") : TEXT("upperarm_l"));
	const int32 Lower = ArmsComp.GetBoneIndex(bRight ? TEXT("lowerarm_r") : TEXT("lowerarm_l"));
	const int32 Wrist = ArmsComp.GetBoneIndex(bRight ? TEXT("hand_r") : TEXT("hand_l"));
	if(InOutBones.IsValidIndex(Upper) && InOutBones.IsValidIndex(Lower) && InOutBones.IsValidIndex(Wrist) && !Target.ContainsNaN())
	{
		const FTransform Shoulder = InOutBones[Upper], Elbow = InOutBones[Lower], Hand = InOutBones[Wrist];
		FTransform Goal;
		Goal.Blend(Hand, Target, Weight);
		FTransform A = Shoulder, B = Elbow, C = Hand;
		const FVector Pole = B.GetLocation() + (B.GetLocation() - (A.GetLocation() + C.GetLocation()) * .5) * 2.;
		const int32 Clavicle = ArmsComp.GetBoneIndex(TEXT("clavicle_l"));
		const double Reach =
			FVector::Dist(A.GetLocation(), B.GetLocation()) + FVector::Dist(B.GetLocation(), C.GetLocation()) - FDepotStandard::ReachMargin * Weight;
		if(!bRight && bVertical && InOutBones.IsValidIndex(Clavicle) && FVector::DistSquared(A.GetLocation(), Goal.GetLocation()) > Reach * Reach)
		{
			const FVector Pivot = InOutBones[Clavicle].GetLocation();
			const FVector Start = A.GetLocation() - Pivot, End = Goal.GetLocation() - Pivot;
			const double R = Start.Size(), D = End.Size();
			const FVector Axis = FVector::CrossProduct(Start, End).GetSafeNormal();
			if(R > UE_SMALL_NUMBER && D > UE_SMALL_NUMBER && !Axis.IsNearlyZero())
			{
				const double Angle = FMath::Acos((Start | End) / (R * D)) - FMath::Acos((R * R + D * D - Reach * Reach) / (2. * R * D));
				const FQuat Swing(Axis, FMath::Clamp(Angle, 0., FMath::DegreesToRadians(FDepotStandard::ShoulderLimit)));
				const FTransform Follow(Swing, Pivot - Swing.RotateVector(Pivot));
				InOutBones[Clavicle] *= Follow;
				A *= Follow;
				B *= Follow;
				C *= Follow;
			}
		}
		AnimationCore::SolveTwoBoneIK(A, B, C, Pole, Goal.GetLocation(), false, 1., 1.);
		C.SetRotation(Goal.GetRotation().GetNormalized());
		const auto& Ref = ArmsComp.GetSkeletalMeshAsset()->GetRefSkeleton();
		const int32 Count = FMath::Min(InOutBones.Num(), Ref.GetNum());
		// Move twist bones and fingers with the solved limb.
		for(int32 Index = Upper + 1; Index < Count; ++Index)
		{
			if(Index == Lower || Index == Wrist)
			{
				continue;
			}
			int32 Parent = Ref.GetParentIndex(Index);
			while(Parent > Upper && Parent != Wrist && Parent != Lower)
			{
				Parent = Ref.GetParentIndex(Parent);
			}
			auto& Bone = InOutBones[Index];
			if(Parent == Wrist)
			{
				Bone = Bone.GetRelativeTransform(Hand) * C;
			}
			else if(Parent == Lower)
			{
				Bone = Bone.GetRelativeTransform(Elbow) * B;
			}
			else if(Parent == Upper)
			{
				Bone = Bone.GetRelativeTransform(Shoulder) * A;
			}
		}
		InOutBones[Upper] = A;
		InOutBones[Lower] = B;
		InOutBones[Wrist] = C;
	}
}

void FDepotMotion::Curl(USkeletalMeshComponent& ArmsComp, TArray<FTransform>& InOutBones, bool bRight, float Weight) const
{
	static const FName Digits[2][15] = {{TEXT("index_01_l"), TEXT("index_02_l"), TEXT("index_03_l"), TEXT("middle_01_l"), TEXT("middle_02_l"),
										 TEXT("middle_03_l"), TEXT("ring_01_l"), TEXT("ring_02_l"), TEXT("ring_03_l"), TEXT("pinky_01_l"),
										 TEXT("pinky_02_l"), TEXT("pinky_03_l"), TEXT("thumb_01_l"), TEXT("thumb_02_l"), TEXT("thumb_03_l")},
										{TEXT("index_01_r"), TEXT("index_02_r"), TEXT("index_03_r"), TEXT("middle_01_r"), TEXT("middle_02_r"),
										 TEXT("middle_03_r"), TEXT("ring_01_r"), TEXT("ring_02_r"), TEXT("ring_03_r"), TEXT("pinky_01_r"),
										 TEXT("pinky_02_r"), TEXT("pinky_03_r"), TEXT("thumb_01_r"), TEXT("thumb_02_r"), TEXT("thumb_03_r")}};
	const auto& Ref = ArmsComp.GetSkeletalMeshAsset()->GetRefSkeleton();
	const auto& Fit = bRight ? DepotRearFit : DepotFrontFit;
	for(int32 Finger = 0; Finger < 5; ++Finger)
	{
		FTransform Before = FTransform::Identity;
		for(int32 Joint = 0; Joint < 3; ++Joint)
		{
			const int32 Index = 3 * Finger + Joint;
			const int32 Bone = ArmsComp.GetBoneIndex(Digits[bRight ? 1 : 0][Index]);
			if(!InOutBones.IsValidIndex(Bone))
			{
				break;
			}
			const int32 Parent = Ref.GetParentIndex(Bone);
			if(!InOutBones.IsValidIndex(Parent))
			{
				break;
			}
			FTransform Local = InOutBones[Bone].GetRelativeTransform(Joint == 0 ? InOutBones[Parent] : Before);
			Before = InOutBones[Bone];
			const float Blend = bRight && Finger == 0 ? FDepotStandard::TriggerWeight * Weight : Weight;
			const auto& Desired = bRight ? DepotFactoryFingers[Index] : DepotRVG.Fingers[Index];
			FQuat Rotation = FQuat::Slerp(Local.GetRotation(), Desired.GetNormalized(), Blend);
			if(Joint < 2)
			{
				Rotation *= FQuat::Slerp(FQuat::Identity, Fit.Joints[2 * Finger + Joint].GetNormalized(), Weight);
			}
			Local.SetRotation(Rotation.GetNormalized());
			InOutBones[Bone] = Local * InOutBones[Parent];
		}
	}
}
