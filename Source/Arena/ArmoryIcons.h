#pragma once

#include "CoreMinimal.h"

class FSlateWindowElementList;
struct FGeometry;

struct FArmoryDiagram
{
	const TMap<FString, FString>& Selected;
	TMap<FString, FVector2D>& Mounts;
};

struct FArmoryIcons
{
	static void Draw(FSlateWindowElementList& Elements, int32 Layer, const FGeometry& Geometry,
		const FVector2D& TopLeft, const FVector2D& Size, const FString& Id, FArmoryDiagram* InOutDiagram = nullptr);
};
