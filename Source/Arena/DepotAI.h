#pragma once
#include "CoreMinimal.h"
#include "AIController.h"
#include "DepotAI.generated.h"
UCLASS()
class ADepotAI : public AAIController {
    GENERATED_BODY()
public:
    ADepotAI();
    virtual void Tick(float Dt) override;
private:
    float MoveTimer=0;
};
