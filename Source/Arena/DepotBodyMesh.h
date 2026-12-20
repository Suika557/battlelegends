#pragma once
#include "CoreMinimal.h"
#include "Components/SkeletalMeshComponent.h"
#include "DepotBodyMesh.generated.h"

// Apply a shared shoulder rotation to the two arm chains of the world model.
UCLASS()
class UDepotBodyMesh : public USkeletalMeshComponent {
    GENERATED_BODY()
public:
    virtual void FinalizeBoneTransform() override;
};
