#pragma once
#include "CoreMinimal.h"
#include "UObject/StrongObjectPtr.h"

class ADepotCharacter;
struct FDepotMount;
struct FDepotStats;
class UAnimSequence;
class USkeletalMesh;
class USkeletalMeshComponent;

struct FDepotMuzzle
{
	static FVector World(const ADepotCharacter& Player);
	static FVector LegacySocket(const USkeletalMeshComponent& GunComp, const FDepotStats& Stats);
	static FString ModelPath(const FDepotStats& Stats);
};

class FDepotMotion
{
public:
	static bool HasLocalTracks();
	bool Mount(ADepotCharacter& Player);
	bool MuzzleWorld(const USkeletalMeshComponent& GunComp, FVector& OutMuzzle) const;
	bool Preview(USkeletalMeshComponent& GunComp, const FDepotStats& Stats, FTransform& OutGunToAxis,
		double& OutLength, TMap<FString, FVector>& OutMounts);
	void Unmount(ADepotCharacter& Player);
	void Update(ADepotCharacter& Player, float Dt, float Lower, const FQuat& Sway);
	void ConstrainHands(ADepotCharacter& Player, TArray<FTransform>& InOutBones);
	void Fire();
	void AddTurnInput(double Yaw);
#if WITH_EDITOR
	FTransform MeasureSight(const ADepotCharacter& Player) const;
#endif

private:
	FString MountKey(const FDepotStats& Stats) const;
	USkeletalMesh* ResolveModel(const FDepotStats& Stats, FString& OutBase);
	void FitParts(USkeletalMeshComponent& GunComp, const FDepotStats& Stats, bool bPreview = false);
	void SetBoneVisible(USkeletalMeshComponent& GunComp, FName Bone, bool bShow);
	bool LoadCarry(const USkeletalMeshComponent& ArmsComp);
	void UpdateCarry(ADepotCharacter& Player, float Dt, float Focus);
	void BlendLocomotion(const USkeletalMeshComponent& ArmsComp, TArray<FTransform>& InOutBones) const;
	void CaptureExit(const USkeletalMeshComponent& ArmsComp, const USkeletalMeshComponent& GunComp, bool bQuick);
	void AdvanceAction(ADepotCharacter& Player, float Dt);
	void PlaceView(ADepotCharacter& Player, float Lower, float Focus, const FQuat& Sway);
	FTransform Sample(UAnimSequence* Clip, FName Bone, float At) const;
	void Solve(USkeletalMeshComponent& ArmsComp, TArray<FTransform>& InOutBones, bool bRight, const FTransform& Target, float Weight);
	void Curl(USkeletalMeshComponent& ArmsComp, TArray<FTransform>& InOutBones, bool bRight, float Weight) const;
	FVector Clearance(float Frame, float Weight) const;
	float LandingWeight() const;
	float ReloadFrame(float Alpha, bool bEmpty) const;

private:
	enum class EAction : uint8
	{
		None,
		Idle,
		Inspect,
		Fire,
		Tactical,
		Empty
	};
	struct FPair
	{
		TStrongObjectPtr<UAnimSequence> Arms;
		TStrongObjectPtr<UAnimSequence> Weapon;
	};
	struct FCarry
	{
		TStrongObjectPtr<UAnimSequence> Still;
		TStrongObjectPtr<UAnimSequence> Jog;
		TArray<int32> Tracks;
		TArray<FTransform> Local;
		FTransform Delta = FTransform::Identity;
		float Step = 0.f, Breath = 0.f, Run = 0.f, Walk = 0.f, Crouch = 0.f;
		float Weight = 1.f, Turn = 0.f, Kick = 0.f;
		float Vertical = 0.f, VerticalRate = 0.f, FallSpeed = 0.f;
		float LandingStart = 0.f, LandingStrength = 0.f, LandingTime = 0.f;
	};
	struct FExit
	{
		TArray<FTransform> Local;
		FTransform Hip = FTransform::Identity;
		FTransform Delta = FTransform::Identity;
		float Progress = 1.f, Left = 1.f;
		bool bQuick = false;
	};
	const FDepotMount* MountData = nullptr;
	FVector MuzzleInBone = FVector::ZeroVector;
	FRotator HipAngle = FRotator::ZeroRotator;
	double SightHeight = 0.;
	TMap<EAction, FPair> Pairs;
	FCarry Carry;
	FExit Exit;
	FTransform Hip = FTransform::Identity;
	float LeftWeight = 1.f;
	FTransform Neutral;
	FTransform WeaponRest;
	FTransform Grip;
	EAction Action = EAction::None;
	float Time = 0.f;
	float GripFrame = 1.f;
	int32 Shots = 0;
	bool bVertical = false;
	bool bRedDot = false;
};
