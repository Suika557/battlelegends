#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
class ADepotCharacter;
class APlayerController;

void TickKitTest(ADepotCharacter& Player, APlayerController& PC);
void TickConfigTest(ADepotCharacter& Player, APlayerController& PC, const FString& Scenario);
void TickStudioTest(ADepotCharacter& Player, APlayerController& PC);
void TickRangeTest(ADepotCharacter& Player, APlayerController& PC);
void TickDepotTest(ADepotCharacter& Player, APlayerController& PC, bool IsFinished);
void TickRuntimeTest(ADepotCharacter& Player, APlayerController& PC);
#endif
