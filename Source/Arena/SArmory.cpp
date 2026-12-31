#include "SArmory.h"

#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"

void SArmory::Construct(const FArguments& InArgs)
{
	Page = TEXT("build");
	// Attachment points use fractions of the rifle's length. Cards are in 1600 x 900 design space.
	Mounts = {
		{TEXT("muzzle"), {TEXT("枪口"), {.045, .02}, {252, 300}}},
		{TEXT("barrel"), {TEXT("枪管"), {.19, .025}, {400, 222}}},
		{TEXT("patchTop"), {TEXT("上贴片"), {.32, .052}, {726, 222}}},
		{TEXT("railRight"), {TEXT("右导轨"), {.40, .01}, {563, 222}}},
		{TEXT("optic"), {TEXT("瞄具"), {.56, .065}, {920, 222}}},
		{TEXT("body"), {TEXT("枪身"), {.67, .015}, {1113, 222}}},
		{TEXT("stock"), {TEXT("枪托"), {.90, -.008}, {1376, 297}}},
		{TEXT("railLeft"), {TEXT("左导轨"), {.235, -.005}, {352, 631}}},
		{TEXT("patchLeft"), {TEXT("左贴片"), {.29, -.008}, {515, 686}}},
		{TEXT("grip"), {TEXT("前握把"), {.365, -.046}, {678, 686}}},
		{TEXT("patchRight"), {TEXT("右贴片"), {.45, -.008}, {841, 686}}},
		{TEXT("mag"), {TEXT("弹匣"), {.47, -.106}, {1004, 686}}},
		{TEXT("rearGrip"), {TEXT("后握把"), {.63, -.105}, {1170, 686}}}
	};
	SetVisibility(EVisibility::Collapsed);
}

bool SArmory::IsOpen() const
{
	return GetVisibility().IsVisible();
}

bool SArmory::HasModel() const
{
	return Preview.IsVisible();
}

void SArmory::Enter(APlayerController& PC)
{
	Controller = &PC;
	NoticeUntil = 0;
	bWantsTrial = false;
	SetVisibility(EVisibility::Visible);
	Refresh();
}

void SArmory::Exit()
{
	SetVisibility(EVisibility::Collapsed);
	Preview.Hide();
	Controller.Reset();
	Hover.Reset();
	Pressed.Reset();
	bDragging = false;
	bWantsTrial = false;
}

void SArmory::Refresh()
{
	Available = Data.OpenSlots();
	if (Controller.IsValid())
	{
		Preview.Show(*Controller.Get(), Data.Stats);
		UpdatePose();
	}
}

void SArmory::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	if (Size != ViewSize)
	{
		ViewSize = Size;
		UpdatePose();
	}

	if (NoticeUntil > 0 && FPlatformTime::Seconds() >= NoticeUntil)
	{
		NoticeUntil = 0;
		Invalidate(EInvalidateWidgetReason::Paint);
	}
}

void SArmory::UpdatePose()
{
	float Center = .52f;
	float Width = .59f;
	if (!Slot.IsEmpty())
	{
		const float Along = Preview.Along(Slot, Mounts.FindChecked(Slot).Point.X);
		Center = .716f + (.5f - Along) * .74f;
		Width = .78f;
	}
	else if (Page != TEXT("build"))
	{
		Center = .64f;
		Width = .57f;
	}

	const double Fit = ViewSize.X > 0. ? FMath::Min(1., ViewSize.Y * 1600. / (ViewSize.X * 900.)) : 1.;
	Preview.Pose(Rotation, Tilt, Width * Magnification * Fit, .5 + (Center - .5) * Fit, .493f);
}

void SArmory::ResetPose()
{
	Rotation = Tilt = 0.f;
	Magnification = 1.f;
	UpdatePose();
}

void SArmory::Message(const FString& Text)
{
	Notice = Text;
	NoticeUntil = FPlatformTime::Seconds() + 2.;
}

void SArmory::Activate(const FString& Action)
{
	NoticeUntil = 0;
	if (Action == TEXT("trial"))
	{
		bWantsTrial = true;
	}
	else if (Action.StartsWith(TEXT("slot:")))
	{
		Slot = Action.RightChop(5);
		Original = Data;
		ResetPose();
	}
	else if (Action.StartsWith(TEXT("part:")))
	{
		const FString Id = Action.RightChop(5);
		if (Data.Selected.FindRef(Slot) != Id)
		{
			Data = Original;
			if (Data.Selected.FindRef(Slot) != Id && !Data.SetPart(Slot, Id))
			{
				Message(TEXT("此配件不适用于当前枪身"));
			}
			Refresh();
		}
	}
	else if (Action.StartsWith(TEXT("gun:")))
	{
		if (Data.SelectGun(Action.RightChop(4)))
		{
			Refresh();
			ResetPose();
		}
		else
		{
			Message(TEXT("无法读取这把武器的配置"));
		}
	}
	else if (Action == TEXT("save"))
	{
		Message(Data.Save() ? TEXT("已保存当前武器的本地方案") : TEXT("保存失败，请检查本地目录"));
	}
	else if (Action == TEXT("restore") || Action == TEXT("clear"))
	{
		const bool bRestore = Action == TEXT("restore");
		if (bRestore ? Data.Restore() : Data.Reset())
		{
			Refresh();
			Message(bRestore ? TEXT("已应用本地方案") : TEXT("已恢复原厂状态"));
		}
		else
		{
			Message(TEXT("读取失败，保留当前配置"));
		}
	}
	else if (Action == TEXT("view"))
	{
		ResetPose();
	}
	else if (!Action.IsEmpty())
	{
		if (Action == TEXT("back") && !Slot.IsEmpty())
		{
			Data = Original;
			Refresh();
		}

		Slot.Reset();
		Original = {};
		Page = Action == TEXT("back") || Action == TEXT("apply") ? TEXT("build") : Action;
		ResetPose();
	}
	Invalidate(EInvalidateWidgetReason::Paint);
}

bool SArmory::SupportsKeyboardFocus() const
{
	return true;
}

FVector2D SArmory::ComputeDesiredSize(float LayoutScaleMultiplier) const
{
	return FVector2D(1600, 900);
}

FString SArmory::Hit(const FGeometry& Geometry, const FPointerEvent& Event) const
{
	const FVector2D Position = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
	for (const FArmoryTarget& Target : Targets)
	{
		if (Target.Area.ContainsPoint(Position))
		{
			return Target.Action;
		}
	}
	return {};
}

FReply SArmory::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (Event.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		Invalidate(EInvalidateWidgetReason::Paint);
		Pressed = Hit(Geometry, Event);
		bDragging = Pressed.IsEmpty() && HasModel();
		return FReply::Handled().CaptureMouse(AsShared()).SetUserFocus(AsShared());
	}
	if (Event.GetEffectingButton() == EKeys::RightMouseButton)
	{
		Activate(TEXT("back"));
	}
	return FReply::Handled();
}

FReply SArmory::OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (Event.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		if (!Pressed.IsEmpty() && Hit(Geometry, Event) == Pressed)
		{
			Activate(Pressed);
		}
		Pressed.Reset();
		bDragging = false;
	}
	Invalidate(EInvalidateWidgetReason::Paint);
	return FReply::Handled().ReleaseMouseCapture();
}

void SArmory::OnMouseCaptureLost(const FCaptureLostEvent& Event)
{
	Pressed.Reset();
	bDragging = false;
	Invalidate(EInvalidateWidgetReason::Paint);
	SLeafWidget::OnMouseCaptureLost(Event);
}

FReply SArmory::OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	Hover = Hit(Geometry, Event);
	if (bDragging)
	{
		const FVector2D Delta = Event.GetCursorDelta();
		Rotation = FRotator::NormalizeAxis(Rotation + Delta.X * .32);
		Tilt = FMath::Clamp(Tilt - Delta.Y * .28, -80., 80.);
		UpdatePose();
	}
	Invalidate(EInvalidateWidgetReason::Paint);
	return FReply::Handled();
}

FReply SArmory::OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (HasModel())
	{
		Magnification = FMath::Clamp(Magnification + Event.GetWheelDelta() * .075f, .70f, 1.35f);
		UpdatePose();
		Invalidate(EInvalidateWidgetReason::Paint);
	}
	return FReply::Handled();
}

FReply SArmory::OnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event)
{
	ResetPose();
	Invalidate(EInvalidateWidgetReason::Paint);
	return FReply::Handled();
}

FReply SArmory::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Escape)
	{
		Activate(TEXT("back"));
		return FReply::Handled();
	}
	return SLeafWidget::OnKeyDown(Geometry, Event);
}