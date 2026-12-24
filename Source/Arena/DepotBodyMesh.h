#pragma once
#include "CoreMinimal.h"
#include "Components/SkeletalMeshComponent.h"
#include "DepotBodyMesh.generated.h"

class ADepotCharacter;

// Apply a shared shoulder rotation to the two arm chains of the world model.
UCLASS()
class UDepotBodyMesh : public USkeletalMeshComponent
{
	GENERATED_BODY()
public:
	virtual void FinalizeBoneTransform() override;

private:
	void SettleElbow(TArray<FTransform>& InOutPose, const FReferenceSkeleton& Skeleton, int32 Shoulder, int32 Elbow, int32 Wrist, FVector Pole,
					 float Weight);
	void PositionSleeve(TArray<FTransform>& InOutPose, const FReferenceSkeleton& Skeleton, int32 Upper, int32 Elbow, int32 Wrist, FVector Back,
						FVector Down);
	void HoldVertical(ADepotCharacter& Owner, TArray<FTransform>& InOutPose, const FReferenceSkeleton& Skel);
};
