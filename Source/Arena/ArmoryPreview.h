#pragma once

#include "CoreMinimal.h"

class AActor;
class ACameraActor;
class APlayerController;
class UGameViewportClient;
class USkeletalMeshComponent;
struct FDepotStats;

class FArmoryPreview
{
public:
	void Show(APlayerController& PC, const FDepotStats& Stats);
	void Hide();
	void Pose(float Yaw, float Pitch, float Scale, float CenterX, float CenterY);
	FVector2D Project(const FString& Key, const FVector2D& Point) const;
	double Along(const FString& Key, double Default) const;
	bool IsVisible() const;

private:
	void BuildStage(ACameraActor& Stage);
	void ClearModel();

private:
	TWeakObjectPtr<ACameraActor> Camera;
	TWeakObjectPtr<UGameViewportClient> TemporalViewport;
	TWeakObjectPtr<APlayerController> Controller;
	TWeakObjectPtr<AActor> PreviousTarget;
	TWeakObjectPtr<USkeletalMeshComponent> GunComp;
	FTransform GunToAxis = FTransform::Identity;
	FTransform AxisToView = FTransform::Identity;
	FVector2D Center = FVector2D(.5, .5);
	TMap<FString, FVector> Mounts;
	double Length = 1.;
	double Aspect = 16. / 9.;
};
