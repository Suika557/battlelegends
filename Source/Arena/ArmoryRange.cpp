#include "DepotRange.h"

#include "DepotCharacter.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "SArmory.h"

bool ADepotRange::IsArmoryOpen() const
{
	return Armory && Armory->IsOpen();
}

bool ADepotRange::UpdateArmory(ADepotCharacter& Player, APlayerController& PC)
{
#if WITH_EDITOR
	if (ArmoryTestFrame == 0 && TrialPass == 0 && !PlayerEquipment.IsEmpty())
	{
		// Keep the empty-slot exercise independent of the player's saved equipment.
		PlayerEquipment = {};
		Respawn(&Player);
	}
#endif
	if (IsArmoryOpen())
	{
		if (Armory->bWantsTrial)
		{
			StartTrial(Player, PC);
		}
	}
	else if (Player.HP > 0 && !IsBalanceFatal() && (bOpenOnStart || PC.WasInputKeyJustPressed(ArmoryKey)))
	{
		bOpenOnStart = false;
		OpenArmory(Player, PC);
	}
#if WITH_EDITOR
	if (ArmoryTestFrame != INDEX_NONE)
	{
		TickArmoryTest(Player, PC);
	}
#endif
	return IsArmoryOpen();
}

void ADepotRange::OpenArmory(ADepotCharacter& Player, APlayerController& PC)
{
	if (!Armory)
	{
		auto* Viewport = GetWorld()->GetGameViewport();
		auto Panel = SNew(SArmory);
		if (Viewport && Panel->Data.Load(LoadedBalancePath, this))
		{
			Armory = Panel;
			Viewport->AddViewportWidgetContent(Panel, 100);
		}
		else
		{
			Feedback = TEXT("改枪台无法加载武器配置");
			FeedbackUntil = GetWorld()->GetTimeSeconds() + 4.;
		}
	}

	if (Armory)
	{
		const bool bImported = Armory->Data.Import(FindPlayerStats(Player.WeaponComp->Slot));
		// Suspend the living pawn without recording a kill or scheduling a respawn.
		Player.Fall();
		for (ARangeButton* Button : Buttons)
		{
			if (IsValid(Button))
			{
				Button->UpdateCaption(FVector::ZeroVector, false, false, false);
			}
		}
		Armory->Enter(PC);
		if (!bImported)
		{
			Armory->Message(TEXT("当前装备与配置不兼容，请重新选择武器或配件"));
		}
		PC.FlushPressedKeys();
		PC.bShowMouseCursor = true;
		PC.SetInputMode(FInputModeUIOnly().SetWidgetToFocus(Armory).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
	}
}

void ADepotRange::StartTrial(ADepotCharacter& Player, APlayerController& PC)
{
	if (!ResolveLoadout(Armory->Data.Stats))
	{
		Armory->bWantsTrial = false;
		Armory->Message(TEXT("这把武器缺少可用模型，请重新选择"));
	}
	else
	{
		// Deploy while the panel is open so only this respawn uses the edited slot.
		Selected = FindPlayerStats(Player.WeaponComp->Slot) ? Player.WeaponComp->Slot : 0;
		PlayerEquipment.Slots[Selected].Stats = Armory->Data.Stats;
		Respawn(&Player);
		Armory->Exit();
		PC.bShowMouseCursor = false;
		PC.SetInputMode(FInputModeGameOnly());
		PC.FlushPressedKeys();
	}
}

void ADepotRange::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Armory)
	{
		if (IsArmoryOpen())
		{
			Armory->Exit();
			if (auto* PC = GetWorld()->GetFirstPlayerController())
			{
				PC->SetInputMode(FInputModeGameOnly());
				PC->bShowMouseCursor = false;
			}
		}
		if (auto* Viewport = GetWorld()->GetGameViewport())
		{
			Viewport->RemoveViewportWidgetContent(Armory.ToSharedRef());
		}
		Armory.Reset();
	}
	Super::EndPlay(EndPlayReason);
}