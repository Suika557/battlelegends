#include "DepotRange.h"
#include "Components/WidgetComponent.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/SBoxPanel.h"

const FVector2D ARangeButton::CaptionPixels(420, 192);

// Limit the angular size when standing directly over a control.
double ARangeButton::CaptionScale(double Distance)
{
	return FMath::Clamp(Distance / 165., .24, 1.) * .107;
}
TSharedRef<SWidget> ARangeButton::MakeCaption(const FString& Title, const FString& State, FLinearColor Team, bool Active)
{
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	const FLinearColor Accent = Active ? FLinearColor(.24f, 1, .68f) : Team;
	return SNew(SBorder).BorderImage(White).BorderBackgroundColor(Accent).Padding(
		FMargin(Active ? 6.f : 0.f, 8, Active ? 6.f : 0.f, Active ? 6.f : 0.f))
		[SNew(SBorder)
			 .BorderImage(White)
			 .BorderBackgroundColor(FLinearColor(.006f, .018f, .037f))
			 .Padding(0)
			 .HAlign(HAlign_Center)
			 .VAlign(VAlign_Center)
				 [SNew(SVerticalBox) +
				  SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					  [SNew(STextBlock).Text(FText::FromString(Title)).Font(FCoreStyle::GetDefaultFontStyle("Bold", 48)).ColorAndOpacity(Team)] +
				  SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SNew(STextBlock)
																			  .Text(FText::FromString(State))
																			  .Font(FCoreStyle::GetDefaultFontStyle("Regular", 36))
																			  .ColorAndOpacity(Active ? Accent : FLinearColor::White)]]];
}

bool ARangeButton::IsNearby(FVector Eye) const
{
	return FVector::DistSquared(Eye, GetActorLocation()) <= FMath::Square(UseDistance);
}

double ARangeButton::CaptionHit(FVector Eye, FVector Forward) const
{
	// Intersect only the facing panel. It has no collision on the gameplay trace.
	const FVector Offset = Eye - LabelPoint();
	const FRotator Facing = Offset.Rotation();
	const double Cos = -Forward.Dot(Facing.Vector());
	if(Cos <= 0)
	{
		return DBL_MAX;
	}
	const double Depth = Offset.Size() / Cos;
	const FVector Point = Facing.UnrotateVector(Offset + Forward * Depth);
	const FVector2D Half = CaptionPixels * (CaptionScale(Offset.Size()) * .5);
	return FMath::Abs(Point.Y) <= Half.X && FMath::Abs(Point.Z) <= Half.Y ? Depth : DBL_MAX;
}

void ARangeButton::UpdateCaption(FVector Eye, bool Visible, bool Active, bool Enabled)
{
	if(!Visible)
	{
		if(CaptionComp && CaptionComp->IsVisible())
		{
			CaptionComp->SetVisibility(false);
		}
		return;
	}
	if(!CaptionComp)
	{
		CaptionComp = NewObject<UWidgetComponent>(this);
		CaptionComp->SetupAttachment(GetRootComponent());
		// The button mesh is a scaled cube. The label has its own world dimensions.
		CaptionComp->SetAbsolute(true, true, true);
		CaptionComp->SetWidgetSpace(EWidgetSpace::World);
		CaptionComp->SetBlendMode(EWidgetBlendMode::Masked);
		CaptionComp->SetDrawSize(CaptionPixels);
		CaptionComp->SetPivot({.5, .5});
		CaptionComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		CaptionComp->SetGenerateOverlapEvents(false);
		CaptionComp->SetCanEverAffectNavigation(false);
		CaptionComp->SetCastShadow(false);
		CaptionComp->SetManuallyRedraw(true);
		CaptionComp->RegisterComponent();
	}
	const FVector ToEye = Eye - LabelPoint();
	CaptionComp->SetWorldTransform(FTransform(ToEye.Rotation(), LabelPoint(), FVector(CaptionScale(ToEye.Size()))));
	if(!CaptionComp->IsVisible())
	{
		CaptionComp->SetVisibility(true);
		CaptionComp->RequestRenderUpdate();
	}
	const int32 Style = (Active ? 2 : 0) + (Enabled && Action != ERangeAction::Refresh ? 1 : 0);
	if(Style == LastStyle)
	{
		return;
	}
	LastStyle = Style;
	const bool Refresh = Action == ERangeAction::Refresh;
	FString Title, State;
	FLinearColor Color = Team ? FLinearColor(1, .31f, .13f) : FLinearColor(.12f, .73f, 1);
	if(Action == ERangeAction::Supply)
	{
		Title = TEXT("补给");
		State = TEXT("[E] 补满备弹");
		Color = FLinearColor(.22f, 1, .7f);
	}
	else
	{
		const FString Name = Team ? TEXT("敌军") : TEXT("友军");
		Title = Refresh ? TEXT("刷新") + Name : Name + (Action == ERangeAction::Fire ? TEXT("开火") : TEXT("移动"));
		State = Refresh ? TEXT("[E] 归位") : Enabled ? TEXT("已开  [E] 关") : TEXT("已关  [E] 开");
	}
	CaptionComp->SetSlateWidget(MakeCaption(Title, State, Color, Active));
	CaptionComp->RequestRenderUpdate();
}
