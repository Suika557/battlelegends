#include "SArmory.h"

#include "ArmoryIcons.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

struct FArmoryCanvas
{
	FArmoryCanvas(const FGeometry& InGeometry, FSlateWindowElementList& InElements, int32 InLayer,
		TArray<FArmoryTarget>& InTargets, const FString& InHover)
		: Geometry(InGeometry), Elements(InElements), Layer(InLayer), Targets(InTargets), Hover(InHover)
	{
		Size = Geometry.GetLocalSize();
		Scale = FMath::Min(Size.X / 1600., Size.Y / 900.);
		Origin = (Size - FVector2D(1600, 900) * Scale) * .5;
		Targets.Reset();
	}

	FVector2D At(float X, float Y) const
	{
		return Origin + FVector2D(X, Y) * Scale;
	}

	FPaintGeometry Rect(float X, float Y, float W, float H) const
	{
		return Geometry.ToPaintGeometry(FVector2f(W * Scale, H * Scale), FSlateLayoutTransform(FVector2f(At(X, Y))));
	}

	void Box(float X, float Y, float W, float H, FLinearColor Color)
	{
		const auto* Brush = FCoreStyle::Get().GetBrush("WhiteBrush");
		FSlateDrawElement::MakeBox(Elements, Layer++, Rect(X, Y, W, H), Brush, ESlateDrawEffect::None, Color);
	}

	void Fade(float X, float Y, float W, float H, FLinearColor Left, FLinearColor Right)
	{
		TArray<FSlateGradientStop> Stops = {{FVector2f(0, 0), Left}, {FVector2f(W * Scale, 0), Right}};
		FSlateDrawElement::MakeGradient(Elements, Layer++, Rect(X, Y, W, H), MoveTemp(Stops), Orient_Vertical);
	}

	void Line(float X, float Y, float EndX, float EndY, FLinearColor Color, float Weight = 1.f)
	{
		TArray<FVector2f> Points = {FVector2f(At(X, Y)), FVector2f(At(EndX, EndY))};
		FSlateDrawElement::MakeLines(Elements, Layer++, Geometry.ToPaintGeometry(), MoveTemp(Points),
			ESlateDrawEffect::None, Color, true, Weight * Scale);
	}

	void Outline(float X, float Y, float W, float H, FLinearColor Color)
	{
		Box(X, Y, W, 1, Color);
		Box(X, Y + H - 1, W, 1, Color);
		Box(X, Y, 1, H, Color);
		Box(X + W - 1, Y, 1, H, Color);
	}

	void Text(const FString& Label, float X, float Y, float FontSize, FLinearColor Color, float Align = 0.f, bool bBold = false)
	{
		const auto Font = FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", FMath::Max(1, FMath::RoundToInt(FontSize * Scale)));
		const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		const FVector2D Extent = Measure->Measure(Label, Font);
		const FVector2D Pos = At(X, Y) - Extent * FVector2D(Align, .5);
		const auto Paint = Geometry.ToPaintGeometry(FVector2f(Extent), FSlateLayoutTransform(FVector2f(Pos)));
		FSlateDrawElement::MakeText(Elements, Layer++, Paint, Label, Font, ESlateDrawEffect::None, Color);
	}

	void Icon(const FString& Id, float X, float Y, float W, float H)
	{
		FArmoryIcons::Draw(Elements, Layer++, Geometry, At(X, Y), FVector2D(W, H) * Scale, Id);
	}

	bool Target(const FString& Action, float X, float Y, float W, float H)
	{
		const auto A = At(X, Y);
		const auto B = At(X + W, Y + H);
		Targets.Add(FArmoryTarget{FSlateRect(A.X, A.Y, B.X, B.Y), Action});
		return Hover == Action;
	}

	void Button(const FString& Action, const FString& Label, float X, float Y, float W, bool bPrimary = false)
	{
		const bool bHot = Target(Action, X, Y, W, 52);
		Box(X, Y, W, 52, bPrimary ? (bHot ? Paper : Mint) : (bHot ? Focus : Panel));
		Outline(X, Y, W, 52, bHot || bPrimary ? Mint : Edge);
		Text(Label, X + W * .5f, Y + 25, 15, bPrimary ? Ink : Paper, .5f, true);
	}

	const FGeometry& Geometry;
	FSlateWindowElementList& Elements;
	int32 Layer;
	TArray<FArmoryTarget>& Targets;
	const FString& Hover;
	TMap<FString, FVector2D> DiagramMounts;
	FVector2D Origin;
	FVector2D Size;
	float Scale = 1;
	const FLinearColor Mint{.042f, .88f, .57f};
	const FLinearColor Paper{.86f, .93f, .95f};
	const FLinearColor Muted{.39f, .5f, .55f};
	const FLinearColor Edge{.42f, .56f, .61f, .42f};
	const FLinearColor Ink{.004f, .013f, .019f};
	const FLinearColor Panel{.015f, .033f, .046f, .93f};
	const FLinearColor Focus{.025f, .14f, .135f, .97f};
	const FLinearColor Red{1.f, .225f, .16f};
};

void SArmory::DrawMounts(FArmoryCanvas& UI) const
{
	for (const FString& Key : Available)
	{
		const auto* Mount = Mounts.Find(Key);
		if (!Mount)
		{
			continue;
		}
		const auto& Card = Mount->Card;
		const bool bHot = Hover == TEXT("slot:") + Key;
		const FVector2D* Anchor = UI.DiagramMounts.Find(Key);
		const FVector2D Local = Anchor ? *Anchor : Preview.Project(Key, Mount->Point) * UI.Size;
		const FVector2D Target = (Local - UI.Origin) / UI.Scale;

		const FLinearColor Tint = bHot ? UI.Mint : UI.Paper.CopyWithNewOpacity(.45f);
		const float Elbow = Card.Y < 450 ? 346.f : 566.f;
		UI.Line(Card.X, Card.Y, Card.X, Elbow, Tint);
		UI.Line(Card.X, Elbow, Target.X, Target.Y, Tint);
		UI.Box(Target.X - 3, Target.Y - 3, 6, 6, UI.Ink);
		UI.Outline(Target.X - 3, Target.Y - 3, 6, 6, bHot ? UI.Mint : UI.Paper);
	}

	for (const FString& Key : Available)
	{
		const auto* Mount = Mounts.Find(Key);
		if (!Mount)
		{
			continue;
		}
		const float X = Mount->Card.X, Y = Mount->Card.Y;
		const bool bHot = UI.Target(TEXT("slot:") + Key, X - 58, Y - 54, 116, 108);
		const FString Id = Data.Selected.FindRef(Key);
		const bool bFitted = !Id.IsEmpty();
		const FLinearColor Tint = bHot || bFitted ? UI.Mint : UI.Paper;
		UI.Box(X - 50, Y - 50, 100, 100, bHot ? UI.Focus : UI.Panel);
		if (bHot && bFitted)
		{
			for (const auto& Part : Data.Parts)
			{
				if (Part.Id == Id)
				{
					const float LabelY = Y > 450 ? Y + 72 : Y - 72;
					UI.Box(X - 113, LabelY - 16, 226, 32, UI.Ink);
					UI.Text(Part.Name, X, LabelY, 12, UI.Mint, .5f);
					break;
				}
			}
		}
		UI.Outline(X - 50, Y - 50, 100, 100, bHot || bFitted ? UI.Mint : UI.Edge);
		UI.Box(X - 49, Y - 49, 98, 26, Tint.CopyWithNewOpacity(.115f));
		UI.Text(Mount->Label, X, Y - 37, 12, Tint, .5f);
		if (bFitted)
		{
			UI.Icon(Id, X - 41, Y - 17, 82, 59);
			UI.Box(X - 49, Y + 47, 98, 3, UI.Mint);
		}
		else
		{
			UI.Box(X - 11, Y + 12, 22, 2, Tint);
			UI.Box(X - 1, Y + 2, 2, 22, Tint);
		}
	}
}

void SArmory::DrawStats(FArmoryCanvas& UI, float X, float Y, const FDepotStats& Base) const
{
	const FDepotStats& Gun = Data.Stats;
	struct FStat
	{
		FString Name;
		double Value, Previous;
		int32 Digits;
		bool bLower;
	};
	const FStat Rows[] = {
		{TEXT("基础伤害"), double(Gun.Damage), double(Base.Damage), 0, false},
		{TEXT("射速  RPM"), 60. / Gun.Interval, 60. / Base.Interval, 0, false},
		{TEXT("弹匣容量"), double(Gun.Magazine), double(Base.Magazine), 0, false},
		{TEXT("开镜时间  ms"), Gun.AdsTime * 1000., Base.AdsTime * 1000., 0, true},
		{TEXT("开镜移速  cm/s"), Gun.AimSpeed, Base.AimSpeed, 0, false},
		{TEXT("腰射后坐力  °"), Gun.Kick, Base.Kick, 2, true},
		{TEXT("开镜后坐力  °"), Gun.AimKick, Base.AimKick, 2, true},
		{TEXT("水平后坐力  °"), Gun.Yaw, Base.Yaw, 2, true},
		{TEXT("腰射散布  °"), Gun.HipSpreadBase, Base.HipSpreadBase, 2, true},
		{TEXT("换弹时间  s"), Gun.ReloadTime, Base.ReloadTime, 2, true},
		{TEXT("移动速度  cm/s"), Gun.Speed, Base.Speed, 0, false}
	};
	UI.Box(X, Y, 314, 562, UI.Ink.CopyWithNewOpacity(.89f));
	UI.Box(X, Y, 3, 39, UI.Mint);
	UI.Text(TEXT("武器属性"), X + 16, Y + 19, 15, UI.Paper, 0, true);
	UI.Text(Slot.IsEmpty() ? TEXT("对比原厂") : TEXT("对比更换前"), X + 296, Y + 19, 11, UI.Muted, 1);
	UI.Box(X, Y + 40, 314, 1, UI.Edge);
	Y += 64;
	for (const FStat& Row : Rows)
	{
		const double Delta = Row.Value - Row.Previous;
		const bool bChanged = !FMath::IsNearlyZero(Delta, .0001);
		const auto Tint = bChanged ? ((Delta < 0) == Row.bLower ? UI.Mint : UI.Red) : UI.Muted;
		UI.Text(Row.Name, X + 16, Y, 12, UI.Paper);
		if (bChanged)
		{
			UI.Text(FString::Printf(TEXT("%+.*f"), Row.Digits, Delta), X + 227, Y, 12, Tint, 1);
		}
		UI.Text(FString::Printf(TEXT("%.*f"), Row.Digits, Row.Value), X + 296, Y, 14, UI.Paper, 1, true);
		// The center tick represents the comparison value, not an invented score.
		const float Span = 140.f * FMath::Clamp(Delta / FMath::Max(.01, FMath::Abs(Row.Previous)), -1., 1.);
		UI.Box(X + 16, Y + 18, 280, 3, UI.Edge);
		UI.Box(X + 155, Y + 16, 2, 7, UI.Paper);
		if (bChanged)
		{
			UI.Box(X + 156 + FMath::Min(Span, 0.f), Y + 18, FMath::Abs(Span), 3, Tint);
		}
		Y += 45;
	}
}

void SArmory::DrawOptions(FArmoryCanvas& UI) const
{
	if (!Slot.IsEmpty())
	{
		UI.Text(TEXT("选择") + Mounts.FindChecked(Slot).Label, 43, 145, 19, UI.Paper, 0, true);
		const float X = 43;
		float Y = 183;
		const FString Active = Data.Selected.FindRef(Slot);
		TArray<FArmoryPart> Options = {{TEXT(""), TEXT("原厂配置"), Slot}};
		for (const auto& Part : Data.Parts)
		{
			if (Part.Slot == Slot && Original.CanFit(Part))
			{
				Options.Add(Part);
			}
		}
		const float Step = FMath::Min(92.f, 548.f / Options.Num());
		for (const auto& Part : Options)
		{
			const bool bActive = Active == Part.Id;
			const bool bHot = UI.Target(TEXT("part:") + Part.Id, X, Y, 304, Step - 6);
			UI.Box(X, Y, 304, Step - 6, bActive || bHot ? UI.Focus : UI.Panel);
			UI.Outline(X, Y, 304, Step - 6, bActive ? UI.Mint : UI.Edge);
			if (!Part.Id.IsEmpty())
			{
				UI.Icon(Part.Id, X + 8, Y + 8, 84, Step - 23);
			}
			else
			{
				UI.Outline(X + 34, Y + Step * .5f - 18, 30, 30, UI.Muted);
				UI.Line(X + 34, Y + Step * .5f + 12, X + 64, Y + Step * .5f - 18, UI.Paper, 2);
			}
			UI.Text(Part.Name, X + 101, Y + Step * .5f - 13, 13, bActive ? UI.Mint : UI.Paper);
			UI.Text(bActive ? TEXT("已选中") : TEXT("点击预览"), X + 101, Y + Step * .5f + 12, 10, UI.Muted);
			Y += Step;
		}
		DrawStats(UI, 362, 183, Original.Stats);
		if (Slot == TEXT("body") && Original.Stats.IsAdvanced() && !Data.Stats.IsAdvanced())
		{
			UI.Text(TEXT("恢复木托将卸下不兼容的配件"), 43, 749, 13, UI.Red);
		}
	}
	else if (Page == TEXT("guns"))
	{
		float Y = 169;
		const float Step = FMath::Min(112.f, 580.f / Data.Guns.Num());
		for (const FString& Id : Data.Guns)
		{
			const bool bActive = Id == Data.Stats.Id;
			const bool bHot = UI.Target(TEXT("gun:") + Id, 154, Y, 352, Step - 7);
			UI.Box(154, Y, 352, Step - 7, bActive || bHot ? UI.Focus : UI.Panel);
			UI.Outline(154, Y, 352, Step - 7, bActive ? UI.Mint : UI.Edge);
			UI.Icon(bActive && Data.Stats.IsAdvanced() ? TEXT("sksAdvanced") : Id, 166, Y + 13, 173, Step - 32);
			UI.Text(Data.Names.FindRef(Id), 349, Y + Step * .5f - 13, 13, bActive ? UI.Mint : UI.Paper);
			UI.Text(bActive ? TEXT("当前武器") : TEXT("查看武器"), 349, Y + Step * .5f + 13, 10, UI.Muted);
			Y += Step;
		}
	}
	else if (Page == TEXT("stats"))
	{
		DrawStats(UI, 157, 175, Data.Factory);
	}
	else if (Page == TEXT("plans"))
	{
		UI.Box(152, 174, 348, 564, UI.Ink.CopyWithNewOpacity(.88f));
		UI.Text(TEXT("当前配装"), 170, 200, 17, UI.Paper, 0, true);
		float Y = 243;
		for (const auto& Part : Data.Parts)
		{
			if (Data.Selected.FindRef(Part.Slot) == Part.Id)
			{
				UI.Text(Mounts.FindRef(Part.Slot).Label, 170, Y, 12, UI.Muted);
				UI.Text(Part.Name, 482, Y, 12, UI.Paper, 1);
				Y += 29;
			}
		}
		if (Data.Selected.IsEmpty())
		{
			UI.Text(TEXT("原厂配置"), 170, Y, 13, UI.Muted);
		}
		UI.Box(170, 610, 312, 1, UI.Edge);
		UI.Text(TEXT("每把枪单独保存一个本地方案"), 170, 639, 12, UI.Muted);
		if (Data.HasSaved())
		{
			UI.Button(TEXT("restore"), TEXT("应用已保存的方案"), 170, 664, 312);
		}
		else
		{
			UI.Text(TEXT("这把枪还没有保存方案"), 170, 688, 13, UI.Paper);
		}
	}
}

void SArmory::DrawControls(FArmoryCanvas& UI) const
{
	const float ExtraX = UI.Origin.X / UI.Scale;
	const float ExtraY = UI.Origin.Y / UI.Scale;
	UI.Fade(-ExtraX, -ExtraY, 1600 + 2 * ExtraX, 82 + ExtraY, UI.Ink.CopyWithNewOpacity(.99f), UI.Ink.CopyWithNewOpacity(.78f));
	UI.Box(0, 81, 1600, 1, UI.Edge);
	for (int32 I = 0; I < 3; ++I)
	{
		UI.Line(44 + I * 11, 54, 57 + I * 11, 26, I < 2 ? UI.Mint : UI.Paper, 6);
	}
	UI.Text(TEXT("武器改装"), 102, 39, 20, UI.Paper, 0, true);
	UI.Box(238, 25, 1, 30, UI.Edge);
	UI.Text(Data.Names.FindRef(Data.Stats.Id), 263, 40, 17, UI.Paper, 0, true);
	UI.Text(FString::Printf(TEXT("已装配    %02d  /  %02d"), Data.Selected.Num(), Available.Num()), 1555, 40, 14, UI.Mint, 1, true);

	if (Slot.IsEmpty())
	{
		const FString Items[][2] = {{TEXT("build"), TEXT("改装")}, {TEXT("guns"), TEXT("武器")},
			{TEXT("stats"), TEXT("属性")}, {TEXT("plans"), TEXT("方案")}};
		float Y = 225;
		for (int32 I = 0; I < UE_ARRAY_COUNT(Items); ++I)
		{
			const bool bActive = Page == Items[I][0];
			const bool bHot = UI.Target(Items[I][0], 26, Y, 93, 97);
			const auto Color = bActive ? UI.Mint : UI.Paper;
			UI.Fade(26, Y, 93, 97, bActive || bHot ? UI.Focus : UI.Panel, UI.Panel.CopyWithNewOpacity(.2f));
			if (bActive)
			{
				UI.Box(26, Y, 3, 97, UI.Mint);
			}
			if (I == 0)
			{
				for (int32 J = 0; J < 3; ++J)
				{
					UI.Line(56, Y + 21 + J * 10, 88, Y + 21 + J * 10, Color, 1.5f);
					UI.Box(J == 1 ? 77 : 63, Y + 17 + J * 10, 4, 8, Color);
				}
			}
			else if (I == 1)
			{
				UI.Icon(TEXT("standard"), 42, Y + 17, 61, 30);
			}
			else if (I == 2)
			{
				for (int32 J = 0; J < 4; ++J)
				{
					UI.Box(56 + J * 9, Y + 34 - J * 6, 5, 10 + J * 6, Color);
				}
			}
			else
			{
				UI.Outline(59, Y + 16, 26, 32, Color);
				UI.Box(64, Y + 25, 16, 2, Color);
				UI.Box(64, Y + 31, 16, 2, Color);
				UI.Box(64, Y + 37, 10, 2, Color);
			}
			UI.Text(Items[I][1], 72, Y + 70, 14, Color, .5f, true);
			Y += 104;
		}
	}

	UI.Box(-ExtraX, 785, 1600 + 2 * ExtraX, 115 + ExtraY, UI.Ink.CopyWithNewOpacity(.86f));
	UI.Box(0, 785, 1600, 1, UI.Edge);
	if (!Slot.IsEmpty())
	{
		UI.Button(TEXT("back"), TEXT("取消更换"), 42, 816, 170);
		UI.Button(TEXT("apply"), TEXT("确认装配"), 1357, 816, 200, true);
	}
	else
	{
		UI.Button(TEXT("trial"), TEXT("靶场试用     >>"), 42, 816, 205, true);
		UI.Button(TEXT("clear"), TEXT("卸下全部"), 1173, 816, 166);
		UI.Button(TEXT("save"), TEXT("保存方案"), 1352, 816, 205);
		if (Page != TEXT("build"))
		{
			UI.Button(TEXT("build"), TEXT("返回改装"), 262, 816, 158);
		}
	}

	if (HasModel())
	{
		UI.Text(TEXT("拖动旋转     /     滚轮缩放"), 786, 841, 12, UI.Muted, 1);
		const bool bHot = UI.Target(TEXT("view"), 806, 820, 104, 43);
		UI.Text(TEXT("重置视角"), 858, 841, 12, bHot ? UI.Paper : UI.Mint, .5f);
	}
	else
	{
		UI.Text(TEXT("未找到本地模型，显示配装示意图"), 800, 841, 12, UI.Muted, .5f);
	}

	if (NoticeUntil > FPlatformTime::Seconds())
	{
		UI.Box(578, 93, 444, 47, UI.Ink);
		UI.Box(578, 93, 3, 47, UI.Mint);
		UI.Text(Notice, 800, 116, 14, UI.Paper, .5f);
	}
}

int32 SArmory::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
	FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	FArmoryCanvas UI(Geometry, Elements, Layer, Targets, Hover);
	if (UI.Scale <= 0)
	{
		return Layer;
	}

	if (!HasModel())
	{
		UI.Box(-UI.Origin.X / UI.Scale, -UI.Origin.Y / UI.Scale, UI.Size.X / UI.Scale, UI.Size.Y / UI.Scale, UI.Panel);
		const bool bOverview = Page == TEXT("build") && Slot.IsEmpty();
		const FVector2D TopLeft = UI.At(bOverview ? 267.f : 692.f, 286);
		const FVector2D Size = FVector2D(bOverview ? 974 : 868, 316) * UI.Scale;
		const FString Id = Data.Stats.IsAdvanced() ? TEXT("sksAdvanced") : Data.Stats.Id;
		FArmoryDiagram Diagram{Data.Selected, UI.DiagramMounts};
		FArmoryIcons::Draw(Elements, UI.Layer++, Geometry, TopLeft, Size, Id, &Diagram);
	}

	UI.Fade(0, 82, 323, 703, UI.Ink.CopyWithNewOpacity(.77f), UI.Ink.CopyWithNewOpacity(0));
	if (Page == TEXT("build") && Slot.IsEmpty())
	{
		if (!bDragging)
		{
			DrawMounts(UI);
		}
	}
	else
	{
		DrawOptions(UI);
	}
	DrawControls(UI);
	return UI.Layer;
}