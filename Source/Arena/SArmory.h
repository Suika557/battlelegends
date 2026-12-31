#pragma once

#include "ArmoryData.h"
#include "ArmoryPreview.h"
#include "Widgets/SLeafWidget.h"

class APlayerController;
struct FArmoryCanvas;

struct FArmoryTarget
{
	FSlateRect Area;
	FString Action;
};

struct FArmoryMount
{
	FString Label;
	FVector2D Point;
	FVector2D Card;
};

class SArmory : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SArmory) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void Enter(APlayerController& PC);
	void Exit();
	void Activate(const FString& Action);
	void Message(const FString& Text);
	bool IsOpen() const;
	bool HasModel() const;
	virtual bool SupportsKeyboardFocus() const override;
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual void OnMouseCaptureLost(const FCaptureLostEvent& Event) override;

public:
	FArmoryData Data;
	bool bWantsTrial = false;

private:
	FString Hit(const FGeometry& Geometry, const FPointerEvent& Event) const;
	void Refresh();
	void UpdatePose();
	void ResetPose();
	void DrawMounts(FArmoryCanvas& UI) const;
	void DrawOptions(FArmoryCanvas& UI) const;
	void DrawStats(FArmoryCanvas& UI, float X, float Y, const FDepotStats& Base) const;
	void DrawControls(FArmoryCanvas& UI) const;

private:
	TWeakObjectPtr<APlayerController> Controller;
	FArmoryPreview Preview;
	FArmoryData Original;
	TArray<FString> Available;
	TMap<FString, FArmoryMount> Mounts;
	mutable TArray<FArmoryTarget> Targets;
	FString Page;
	FString Slot;
	FString Pressed;
	FString Hover;
	FString Notice;
	double NoticeUntil = 0;
	bool bDragging = false;
	FVector2D ViewSize = FVector2D::ZeroVector;
	float Rotation = 0;
	float Tilt = 0;
	float Magnification = 1;
};