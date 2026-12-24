#include "DepotReloadNotify.h"
#include "DepotCharacter.h"
#include "Components/SkeletalMeshComponent.h"

void UDepotReloadNotify::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	if(auto Character = MeshComp ? Cast<ADepotCharacter>(MeshComp->GetOwner()) : nullptr)
	{
		Character->HandleReloadNotify(MeshComp, Event);
	}
}
