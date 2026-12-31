#include "ArmoryIcons.h"

#include "Layout/Geometry.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateResourceHandle.h"
#include "Templates/UnrealTemplate.h"

// One untextured Slate mesh per illustration. Coordinates are authored in side view, muzzle left.
class FArmoryIllustration
{
public:
	explicit FArmoryIllustration(FArmoryDiagram* InOutDiagram) : Diagram(InOutDiagram)
	{
	}

	void Paint(FSlateWindowElementList& Elements, int32 Layer, const FGeometry& Geometry,
		const FVector2D& TopLeft, const FVector2D& Size, const FString& Id);

private:
	void Vertex(float X, float Y, FColor Color);
	void Face(float Y, float H, float Left, float Right, float LowerLeft, float LowerRight, FColor Top, FColor Bottom);
	void Panel(float X, float Y, float W, float H, FColor Top, FColor Bottom, float Shift = 0.f);
	void Cylinder(float X, float Y, float W, float H);
	bool Has(const FString& Slot) const;
	void Fit(const FString& Slot, float X, float Y, float ScaleX, float ScaleY);
	void Rifle(const FString& Id);
	void Stock(bool bTactical);
	void Sight(const FString& Id);
	void Rail(const FString& Id);
	void Attachment(const FString& Id);

private:
	TArray<FSlateVertex> Vertices;
	TArray<SlateIndex> Indices;
	FSlateRenderTransform Transform;
	FVector2f Origin;
	FVector2f Scale{1.f, 1.f};
	FArmoryDiagram* Diagram;

	const FColor Black{29, 38, 44};
	const FColor Dark{55, 66, 74};
	const FColor Steel{106, 125, 135};
	const FColor Satin{160, 178, 185};
	const FColor Silver{215, 228, 228};
	const FColor Tan{196, 174, 135};
	const FColor Earth{107, 88, 70};
	const FColor Moss{139, 151, 113};
	const FColor Olive{68, 77, 57};
};

void FArmoryIllustration::Vertex(float X, float Y, FColor Color)
{
	const FVector2f Position = Origin + FVector2f(X, Y) * Scale;
	Vertices.Add(FSlateVertex::Make(Transform, Position, FVector2f::ZeroVector, Color));
}

void FArmoryIllustration::Face(float Y, float H, float Left, float Right, float LowerLeft, float LowerRight, FColor Top, FColor Bottom)
{
	const SlateIndex First = SlateIndex(Vertices.Num());
	Vertex(Left, Y, Top);
	Vertex(Right, Y, Top);
	Vertex(LowerRight, Y + H, Bottom);
	Vertex(LowerLeft, Y + H, Bottom);
	Indices.Append({First, SlateIndex(First + 1), SlateIndex(First + 2), First, SlateIndex(First + 2), SlateIndex(First + 3)});
}

void FArmoryIllustration::Panel(float X, float Y, float W, float H, FColor Top, FColor Bottom, float Shift)
{
	Face(Y, H, X, X + W, X + Shift, X + W + Shift, Top, Bottom);
}

void FArmoryIllustration::Cylinder(float X, float Y, float W, float H)
{
	Panel(X, Y, W, H * .28f, Steel, Silver);
	Panel(X, Y + H * .28f, W, H * .72f, Satin, Black);
}

bool FArmoryIllustration::Has(const FString& Slot) const
{
	return Diagram && Diagram->Selected.Contains(Slot);
}

void FArmoryIllustration::Fit(const FString& Slot, float X, float Y, float ScaleX, float ScaleY)
{
	// Project the connector and the existing 48 x 32 part artwork from the same point.
	const FVector2f Anchor = Origin + FVector2f(X, Y) * Scale;
	Diagram->Mounts.Add(Slot, FVector2D(Anchor));
	if (const FString* Part = Diagram->Selected.Find(Slot))
	{
		TGuardValue<FVector2f> PartScale(Scale, Scale * FVector2f(ScaleX, ScaleY));
		TGuardValue<FVector2f> PartOrigin(Origin, Anchor - FVector2f(24, 16) * Scale);
		Attachment(*Part);
	}
}

void FArmoryIllustration::Rifle(const FString& Id)
{
	const bool bWood = Id == TEXT("sks");
	const bool bSks = bWood || Id == TEXT("sksAdvanced");
	const bool bSniper = Id == TEXT("awm");
	const bool bHeavy = Id == TEXT("heavy");
	const bool bBelt = Id == TEXT("m249");
	const FColor Finish = bSniper ? Moss : bSks ? Tan : Satin;
	const FColor Shade = bSniper ? Olive : bSks ? Earth : Dark;
	const float Front = bSks ? 35 : bSniper ? 43 : bBelt ? 31 : 24;

	const bool bOptic = Has(TEXT("optic"));
	const bool bLong = Diagram && Diagram->Selected.FindRef(TEXT("barrel")) == TEXT("barrel-long-sks");
	const float Shift = bLong ? -9.f : Has(TEXT("barrel")) ? 6.f : 0.f;
	Cylinder(3 + Shift, 15, Front - Shift, 3);
	if (Diagram)
	{
		const float Span = (Front - Shift - 1) / (bLong ? 45.f : 35.f);
		Fit(TEXT("barrel"), Shift + 5 + (bLong ? 23 : 18) * Span, 16.5f, Span, .68f);
		const bool bSuppressor = Diagram->Selected.FindRef(TEXT("muzzle")) == TEXT("muzzle-suppressor");
		Fit(TEXT("muzzle"), Shift + (bSuppressor ? -1.f : 4.5f), 16.5f, bSuppressor ? .44f : .25f, bSuppressor ? .57f : .36f);
	}
	if (!Has(TEXT("muzzle")))
	{
		Cylinder(1 + Shift, 14, bSniper ? 12 : 8, 5);
		for (int32 I = 0; I < (bSniper ? 4 : 3); ++I)
		{
			Panel(2 + Shift + I * 2, 14, 1, 3, Black, Dark);
		}
	}
	if (!bSniper && !bOptic)
	{
		if (!Has(TEXT("barrel")))
		{
			const float Post = bHeavy || bSks ? 14 : Front + 2;
			Panel(Post, 10, 2, 8, Silver, Steel);
			Panel(Post, 8, 1, 3, Silver, Satin);
			Face(10, 5, Post, Post + 1, Post, Post + 5, Satin, Dark);
			Cylinder(Front - 5, 12, 16, 2);
		}
		Panel(79, 8, 3, 5, Silver, Dark);
	}

	// Trigger, lower receiver and magazine.
	Panel(71, 23, 11, 2, Steel, Dark);
	Panel(71, 18, 2, 6, Satin, Dark);
	Panel(76, 19, 1, 4, Steel, Dark, -1);
	Panel(80, 19, 2, 6, Steel, Dark);
	if (Has(TEXT("mag")))
	{
		Face(19, 4, 55, 71, 56, 70, Steel, Black);
	}
	else if (bBelt)
	{
		Face(19, 5, 46, 71, 43, 70, Steel, Black);
		Panel(44, 24, 24, 15, Moss, Olive);
		Panel(44, 25, 24, 2, Olive, Black);
		for (int32 I = 0; I < 4; ++I)
		{
			Panel(46 + I * 6, 27, 2, 11, Olive, Dark);
		}
		Panel(44, 38, 24, 1, Steel, Black);
	}
	else if (bSniper || bWood)
	{
		Face(19, bWood ? 7 : 12, 56, 71, bWood ? 63 : 55, 71, Steel, Black);
	}
	else
	{
		const float Bend = bHeavy ? 7 : 4;
		Panel(59, 20, 11, 9, Steel, Dark, -2);
		Panel(57, 29, 11, 8, Dark, Steel, -Bend);
		Panel(56 - Bend, 37, 13, 2, Satin, Black);
		for (int32 I = 0; I < 3; ++I)
		{
			Panel(61 + I * 3, 21, 1, 8, Black, Steel, -2);
			Panel(59 + I * 3, 29, 1, 8, Steel, Black, -Bend);
		}
	}

	// Butt and grip silhouettes.
	if (bWood)
	{
		const FColor Walnut(121, 65, 42);
		const FColor Honey(226, 150, 85);
		Face(16, 6, Front, 96, Front + 5, 91, Honey, Walnut);
		Face(16, 8, 94, 126, 86, 126, Honey, Walnut);
		Face(22, 9, 96, 126, 119, 126, Walnut, Honey);
		Panel(101, 19, 21, 1, Walnut, Honey, 2);
		Panel(125, 15, 2, 17, Satin, Black);
	}
	else
	{
		if (!Has(TEXT("rearGrip")))
		{
			Panel(81, 19, 7, 16, Shade, Finish, 6);
			Panel(86, 34, 10, 2, Steel, Black);
		}
		if (!Has(TEXT("stock")))
		{
			Cylinder(89, 13, 30, 5);
			if (bHeavy || bBelt)
			{
				Face(12, 9, 96, 126, 100, 126, Satin, Dark);
				Face(21, 8, 100, 126, 118, 126, Dark, Steel);
				Panel(105, 16, 16, 1, Black, Steel);
			}
			else
			{
				Face(12, 7, 106, 126, 100, 126, Finish, Shade);
				Panel(100, 18, 6, 10, Shade, Finish, 18);
				Panel(121, 17, 4, 11, Finish, Shade);
				if (bSniper)
				{
					Panel(104, 8, 19, 4, Moss, Olive);
					Panel(90, 25, 30, 3, Moss, Olive);
					Panel(95, 17, 4, 9, Olive, Moss, 8);
				}
				Panel(110, 14, 12, 2, Shade, Steel);
			}
			Panel(124, 12, 3, 18, Steel, Black);
		}
	}

	if (bSks)
	{
		const FColor WoodTop(234, 163, 92);
		const FColor WoodBottom(144, 80, 43);
		Panel(Front, 11, 23, 5, bWood ? WoodTop : Tan, bWood ? WoodBottom : Earth);
		if (!bWood)
		{
			Face(16, 6, Front, 97, Front + 3, 91, Tan, Earth);
		}
		Panel(54, 11, 38, 6, Satin, Dark);
		Panel(57, 16, 33, 1, Black, Steel);
		Panel(70, 13, 11, 1, Black, Satin);
	}
	else
	{
		Face(11, 10, Front + 3, 59, Front, 60, Finish, Shade);
		Panel(Front, 18, 59 - Front, 3, Shade, Black);
		Panel(55, 11, 38, 10, Satin, Dark);
		Panel(58, 14, 22, 4, Black, Steel);
		Panel(60, 15, 11, 2, Satin, Dark);
		Panel(85, 14, 3, 2, Dark, Silver);
		Panel(56, 19, 36, 2, Steel, Black);
		Panel(Front + 5, 10, 85 - Front, 1, Silver, Steel);
		for (float X = Front + 5; X < 53; X += 5)
		{
			Panel(X, 14, 3, 2, Black, Dark);
		}
		if (bBelt)
		{
			if (!bOptic)
			{
				Panel(47, 6, 3, 6, Satin, Black, -2);
				Panel(47, 4, 22, 3, Silver, Dark);
				Panel(65, 6, 3, 5, Steel, Black);
			}
			Panel(39, 10, 28, 3, Steel, Black);
		}
		else if (bHeavy)
		{
			Cylinder(27, 9, 27, 4);
		}
		else
		{
			for (int32 X = bSniper ? 60 : 29; X < 83; X += 3)
			{
				Panel(X, 9, 2, 1, Silver, Steel);
			}
		}
	}

	if (Diagram)
	{
		const float Seat = bSks ? 11.f : bHeavy || bBelt ? 10.f : 9.f;
		const FString Optic = Diagram->Selected.FindRef(TEXT("optic"));
		const bool bScope = Optic == TEXT("optic-37") || Optic == TEXT("optic-8x");
		Fit(TEXT("optic"), 72, bOptic ? Seat - 6.75f : Seat, bScope ? .8f : .48f, .55f);
		// The SKS chassis is already represented by the chosen base silhouette.
		Diagram->Mounts.Add(TEXT("body"), FVector2D(Origin + FVector2f(84, 15) * Scale));
		Fit(TEXT("stock"), 108, 20, .9f, .73f);
		Fit(TEXT("rearGrip"), 89, 27.5f, .64f, .65f);
		Fit(TEXT("mag"), bBelt && !Has(TEXT("mag")) ? 56 : 61, bBelt ? 29.f : 30.9f, .84f, bBelt ? .68f : .77f);
		Fit(TEXT("grip"), bSks ? 45 : 42, bSks ? 29.5f : 28.5f, .63f, .65f);

		// Stagger the far and near sides vertically so both pairs stay legible in a flat side view.
		const float Span = 55 - Front;
		const float Rail = Front + 1 + Span * .25f;
		const float Patch = Front + 1 + Span * .75f;
		const float Width = Span / 90.f;
		Fit(TEXT("patchTop"), Front + 1 + Span * .5f, 9.5f, Width * 1.6f, .26f);
		Fit(TEXT("railRight"), Rail, 14, Width, .3f);
		Fit(TEXT("patchRight"), Patch, 14, Width, .3f);
		Fit(TEXT("railLeft"), Rail, 18.6f, Width, .3f);
		Fit(TEXT("patchLeft"), Patch, 18.6f, Width, .3f);
	}
}

void FArmoryIllustration::Stock(bool bTactical)
{
	const FColor Finish = bTactical ? Tan : Satin;
	const FColor Shade = bTactical ? Earth : Dark;
	Cylinder(3, 7, 35, 8);
	Panel(4, 7, 2, 8, Steel, Black);
	Face(5, 11, 18, 43, 11, 43, Finish, Shade);
	Panel(13, 15, 8, 12, Shade, Finish, 14);
	Panel(36, 14, 7, 14, Finish, Shade);
	Panel(27, 25, 14, 3, Finish, Shade);
	Panel(41, 5, 4, 24, Steel, Black);
	Panel(18, 8, 20, 4, Shade, Black);
	Panel(21, 9, 15, 1, Steel, Satin);
	if (bTactical)
	{
		Panel(18, 3, 22, 4, Tan, Earth);
		Panel(22, 15, 18, 9, Earth, Tan, 4);
		for (int32 I = 0; I < 4; ++I)
		{
			Panel(25 + I * 3, 16, 1, 6, Dark, Earth, 3);
		}
	}
}

void FArmoryIllustration::Sight(const FString& Id)
{
	Panel(11, 24, 27, 4, Satin, Black);
	Panel(13, 28, 23, 1, Steel, Dark);
	if (Id == TEXT("optic-37") || Id == TEXT("optic-8x"))
	{
		const float Radius = Id == TEXT("optic-8x") ? 9 : 7;
		Panel(13, 15, 5, 9, Steel, Black);
		Panel(30, 15, 5, 9, Steel, Black);
		Cylinder(3, 10, 42, 8);
		Cylinder(1, 14 - Radius, 10, Radius * 2);
		Face(14 - Radius, Radius - 4, 10, 11, 10, 17, Steel, Silver);
		Face(18, Radius - 4, 10, 17, 10, 11, Dark, Black);
		Panel(2, 14 - Radius, 1, Radius * 2, Silver, Steel);
		Cylinder(33, 8, 13, 12);
		Panel(35, 8, 2, 12, Dark, Steel);
		Panel(44, 8, 1, 12, Silver, Steel);
		Panel(20, 6, 7, 13, Steel, Black);
		Panel(19, 4, 9, 4, Satin, Dark);
		Cylinder(19, 11, 9, 7);
	}
	else
	{
		const bool bReflex = Id == TEXT("optic-redDot");
		const float Top = bReflex ? 3 : 7;
		const float Shift = bReflex ? 2 : 6;
		Panel(12, Top, 19, 4, Silver, Steel, -1);
		Panel(11, Top + 2, 4, 17 - Top, Satin, Dark, -Shift);
		Panel(28, Top + 1, 5, 18 - Top, Steel, Dark, Shift);
		Face(Top + 4, 15 - Top, 15, 28, 15 - Shift, 28 + Shift, FColor(110, 211, 214, 175), FColor(56, 113, 136, 100));
		Panel(13, Top + 3, 1, 13 - Top, Silver, Steel, -Shift);
		Panel(8, 18, 31, 6, Satin, Dark);
		Panel(17, 20, 12, 2, Dark, Black);
		Cylinder(30, 17, 6, 6);
	}
}

void FArmoryIllustration::Rail(const FString& Id)
{
	const bool bLight = Id.EndsWith(TEXT("-xtm"));
	const bool bRail = Id.StartsWith(TEXT("rail"));
	const bool bScale = Id.EndsWith(TEXT("-railscales"));
	const int32 Count = bLight ? 5 : bScale ? 11 : Id.EndsWith(TEXT("-bcm")) ? 3 : 8;
	const float Step = 34.f / Count;
	const FColor Finish = bLight ? Tan : bScale ? Moss : Satin;
	const FColor Shade = bLight ? Earth : bScale ? Olive : Dark;
	Panel(4, 12, 40, 11, Steel, Black);
	Face(9, 4, 8, 46, 4, 44, Silver, Steel);
	Panel(44, 13, 2, 10, Satin, Dark, -2);
	for (int32 I = 0; I < Count; ++I)
	{
		const float X = 7 + I * Step;
		Panel(X, 10, Step - 1, 3, Finish, Shade, -2);
		Panel(X - 2, 13, Step - 1, 8, Finish, Shade, bScale ? 1 : 0);
		if (Step > 5)
		{
			Panel(X, 15, Step - 4, 4, Shade, Black);
		}
	}
	if (bRail)
	{
		Panel(4, 20, 39, 3, Satin, Dark);
		Panel(8, 19, 3, 3, Dark, Black);
		Panel(36, 19, 3, 3, Dark, Black);
	}
}

void FArmoryIllustration::Attachment(const FString& Id)
{
	if (Id.StartsWith(TEXT("optic-")))
	{
		Sight(Id);
	}
	else if (Id.StartsWith(TEXT("stock-")))
	{
		Stock(Id == TEXT("stock-tactical"));
	}
	else if (Id.StartsWith(TEXT("patch")) || Id.StartsWith(TEXT("rail")))
	{
		Rail(Id);
	}
	else if (Id == TEXT("muzzle-suppressor"))
	{
		Cylinder(2, 10, 37, 12);
		Cylinder(35, 9, 8, 14);
		Cylinder(42, 11, 4, 10);
		for (int32 I = 0; I < 4; ++I)
		{
			Panel(6 + I * 4, 10, 1, 12, Steel, Black);
		}
	}
	else if (Id.StartsWith(TEXT("muzzle-")))
	{
		const bool bBrake = Id == TEXT("muzzle-comp");
		Cylinder(8, 10, 33, 12);
		Cylinder(5, 7, 25, 18);
		Cylinder(34, 9, 5, 14);
		if (bBrake)
		{
			for (int32 I = 0; I < 3; ++I)
			{
				Panel(8 + I * 7, 8, 4, 13, Black, Dark, 2);
				Panel(12 + I * 7, 8, 1, 13, Silver, Steel, 2);
			}
		}
		else
		{
			Panel(5, 10, 19, 2, Black, Dark);
			Panel(5, 15, 19, 3, Black, Dark);
			Panel(5, 21, 19, 2, Black, Dark);
		}
	}
	else if (Id.StartsWith(TEXT("barrel-")))
	{
		const bool bLong = Id == TEXT("barrel-long-sks");
		Cylinder(bLong ? 1 : 6, 14, bLong ? 42 : 34, 5);
		Cylinder(bLong ? 2 : 7, 13, 4, 7);
		Cylinder(28, 12, bLong ? 18 : 13, 9);
		Cylinder(35, 10, 4, 12);
		Cylinder(19, 9, 19, 3);
		Panel(17, 9, 4, 11, Satin, Dark);
		if (!Has(TEXT("optic")))
		{
			Panel(18, 6, 2, 4, Silver, Steel);
		}
	}
	else if (Id.StartsWith(TEXT("mag-")))
	{
		const bool bLong = Id == TEXT("mag-ext");
		const float Bend = bLong ? 6 : 3;
		Panel(19, 2, 15, 15, Satin, Dark, -2);
		Panel(17, 17, 15, 12, Dark, Steel, -Bend);
		Panel(16 - Bend, 28, 17, 3, Satin, Black);
		Panel(19, 3, 15, 2, Dark, Black);
		for (int32 I = 0; I < 3; ++I)
		{
			Panel(21 + 4 * I, 7, 2, 10, Dark, Black, -2);
			Panel(19 + 4 * I, 17, 2, 9, Black, Dark, -Bend);
		}
	}
	else if (Id == TEXT("grip-vertical") || Id == TEXT("rearGrip-rubber"))
	{
		const bool bRear = Id == TEXT("rearGrip-rubber");
		const float X = bRear ? 12 : 18;
		const float Shift = bRear ? 9 : 0;
		Face(3, 6, X - 4, X + 16, X, X + 12, Silver, Dark);
		Panel(X, 9, 12, 19, Steel, Dark, Shift);
		Panel(X + 1, 9, 2, 19, Satin, Steel, Shift);
		for (int32 I = 0; I < 5; ++I)
		{
			Panel(X + 2 + Shift * I / 5, 11 + I * 3, 10, 1, Dark, Black);
		}
		Panel(X + Shift - 1, 27, 14, 3, Satin, Black);
	}
	else if (Id == TEXT("body-advanced-sks"))
	{
		Face(10, 7, 2, 45, 5, 41, Tan, Earth);
		Panel(6, 8, 13, 4, Tan, Earth);
		Panel(20, 10, 17, 2, Black, Steel);
		Panel(32, 16, 6, 10, Tan, Earth, 4);
		Panel(24, 17, 2, 4, Steel, Dark);
		Panel(24, 21, 11, 1, Dark, Steel);
		Panel(5, 14, 10, 1, Earth, Black);
	}
}

void FArmoryIllustration::Paint(FSlateWindowElementList& Elements, int32 Layer, const FGeometry& Geometry,
	const FVector2D& TopLeft, const FVector2D& Size, const FString& Id)
{
	const bool bRifle = Id == TEXT("standard") || Id == TEXT("heavy") || Id == TEXT("sks")
		|| Id == TEXT("sksAdvanced") || Id == TEXT("awm") || Id == TEXT("m249");
	// Reserve the same room for a long barrel, suppressor, optic and extended magazine on every edit.
	const FVector2f Canvas = Diagram ? FVector2f(148, 48) : bRifle ? FVector2f(128, 42) : FVector2f(48, 32);
	const float Factor = FMath::Min(float(Size.X) / Canvas.X, float(Size.Y) / Canvas.Y);
	Scale = FVector2f(Factor, Factor);
	Origin = FVector2f(TopLeft) + (FVector2f(Size) - Canvas * Scale) * .5f;
	if (Diagram)
	{
		Origin += FVector2f(20, 5) * Scale;
	}
	Transform = Geometry.GetAccumulatedRenderTransform();
	Vertices.Reserve(Diagram ? 768 : bRifle ? 256 : 128);
	Indices.Reserve(Diagram ? 1152 : bRifle ? 384 : 192);

	if (bRifle)
	{
		Rifle(Id);
	}
	else
	{
		Attachment(Id);
	}

	if (!Vertices.IsEmpty())
	{
		FSlateDrawElement::MakeCustomVerts(Elements, Layer, FSlateResourceHandle(), Vertices, Indices, nullptr, 0, 0);
	}
}

void FArmoryIcons::Draw(FSlateWindowElementList& Elements, int32 Layer, const FGeometry& Geometry,
	const FVector2D& TopLeft, const FVector2D& Size, const FString& Id, FArmoryDiagram* InOutDiagram)
{
	if (Size.X > 0 && Size.Y > 0)
	{
		FArmoryIllustration Illustration(InOutDiagram);
		Illustration.Paint(Elements, Layer, Geometry, TopLeft, Size, Id);
	}
}
