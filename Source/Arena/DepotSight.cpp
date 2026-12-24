#include "DepotCharacter.h"
#include "ProceduralMeshComponent.h"
#include "Algo/Reverse.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/SkeletalMeshComponent.h"

// Bevelled extrusions in the XZ plane. The aperture is open, including its top.
struct ADepotCharacter::FDepotSightHousing
{
	TArray<FVector> Positions, Normals;
	TArray<int32> Triangles;
	void Face(TArray<FVector> Points)
	{
		const FVector N = FVector::CrossProduct(Points[1] - Points[0], Points[2] - Points[0]).GetSafeNormal();
		int32 Start = Positions.Num();
		for(auto V : Points)
		{
			Positions.Add(V);
			Normals.Add(N);
		}
		for(int32 I = 2; I < Points.Num(); ++I)
		{
			Triangles.Append({Start, Start + I, Start + I - 1});
		}
	}
	void Extrude(TArray<FVector2D> Loop, double Front, double Back)
	{
		TArray<FVector> A, B;
		for(auto V : Loop)
		{
			A.Add({V.X, Front, V.Y});
			B.Add({V.X, Back, V.Y});
		}
		Face(A);
		for(int32 I = 0; I < A.Num(); I++)
		{
			int32 J = (I + 1) % A.Num();
			Face({A[I], B[I], B[J], A[J]});
		}
		Algo::Reverse(B);
		Face(B);
	}
	void Block(double X, double Z, double W, double H, double Y0, double Y1, double Bevel)
	{
		double L = X - W * .5, R = X + W * .5, D = Z - H * .5, U = Z + H * .5, C = Bevel;
		Extrude({{L + C, D}, {R - C, D}, {R, D + C}, {R, U - C}, {R - C, U}, {L + C, U}, {L, U - C}, {L, D + C}}, Y0, Y1);
	}
};

void ADepotCharacter::CreateSightSection(UProceduralMeshComponent* SightComp, int32 Index, const FDepotSightHousing& Housing, FLinearColor Tint,
										 UMaterialInterface* Base)
{
	SightComp->CreateMeshSection(Index, Housing.Positions, Housing.Triangles, Housing.Normals, {}, {}, {}, false);
	if(auto Material = SightComp->CreateDynamicMaterialInstance(Index, Base))
	{
		Material->SetVectorParameterValue(TEXT("Color"), Tint);
	}
}

void ADepotCharacter::MountSight(USkeletalMeshComponent* Gun)
{
	if(!Loadout->OpenSight)
	{
		return;
	}
	auto SightComp = NewObject<UProceduralMeshComponent>(this);
	SightComp->ComponentTags.Add(TEXT("DepotOptic"));
	SightComp->SetupAttachment(Gun);
	SightComp->SetRelativeLocation(Loadout->SightCenter);
	SightComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SightComp->SetCanEverAffectNavigation(false);
	SightComp->SetCastShadow(false);
	bool Local = Gun == FirstGunComp;
	SightComp->SetOnlyOwnerSee(Local);
	SightComp->SetOwnerNoSee(!Local);

	FDepotSightHousing Frame, Trim, Inset;
	Frame.Block(0, -5.62, 4.55, .95, -2.75, 4.5, .19);
	Trim.Block(0, -4.93, 4.15, .48, -2.5, 4.35, .09);
	Frame.Block(0, -2.79, 4.85, 1.66, -2.4, 3.9, .23);
	Trim.Block(0, -1.97, 4.60, .22, -2.34, 3.85, .06);
	Inset.Block(0, -2.79, 3.69, .92, -2.48, -2.39, .16);
	for(int S : {-1, 1})
	{
		Frame.Block(S * 1.63, -4.18, .85, 1.37, -2.27, 3.98, .12);
		Trim.Block(S * 2.39, -5.46, .56, .65, -1.76, 2.73, .13);
		Frame.Block(S * 2.61, -.10, .26, 2.78, -.31, .37, .085);
		TArray<FVector2D> Diagonal = {{S * 1.76, -2.08}, {S * 2.05, -2.08}, {S * 2.74, -1.42}, {S * 2.74, -1.1}, {S * 2.48, -1.32}};
		if(S < 0)
		{
			Algo::Reverse(Diagonal);
		}
		Frame.Extrude(Diagonal, -.31, .37);
		Trim.Block(S * 1.48, -2.8, .33, .33, -2.53, -2.47, .09);
		Inset.Block(S * 1.48, -2.8, .19, .065, -2.55, -2.52, .02);
	}
	auto Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	CreateSightSection(SightComp, 0, Frame, {.029f, .035f, .043f}, Base);
	CreateSightSection(SightComp, 1, Trim, {.095f, .111f, .13f}, Base);
	CreateSightSection(SightComp, 2, Inset, {.009f, .012f, .016f}, Base);
	SightComp->RegisterComponent();
}
