#if WITH_EDITOR
// Editor-only bridge for Tools/BuildKit.py. Unreal builds and stores native static
// meshes with the authored normals and finish. No text files are read at runtime.
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "MeshDescriptionBuilder.h"
#include "StaticMeshAttributes.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Misc/FileHelper.h"
#include "Materials/MaterialInterface.h"
#include "HAL/IConsoleManager.h"

struct FImportKit
{
	// Only edit the dedicated copy. The original keeps its factory buttstock.
	static void PrepareStock()
	{
		auto Copy = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/FPS/Kit/SKM_Stockless.SKM_Stockless"));
		if(!ensure(Copy))
		{
			return;
		}
		Copy->PreEditChange(nullptr);
		for(int LOD = 0; LOD < Copy->GetLODNum(); ++LOD)
		{
			auto Desc = Copy->GetMeshDescription(LOD);
			if(!Desc)
			{
				continue;
			}
			Copy->ModifyMeshDescription(LOD);
			TArray<FTriangleID> Remove;
			for(auto ID : Desc->Triangles().GetElementIDs())
			{
				for(auto Vertex : Desc->GetTriangleVertices(ID))
				{
					if(Desc->GetVertexPosition(Vertex).Y < -14.f)
					{
						Remove.Add(ID);
						break;
					}
				}
			}
			if(Remove.Num())
			{
				Desc->DeleteTriangles(Remove);
				FElementIDRemappings Remap;
				Desc->Compact(Remap);
				Copy->CommitMeshDescription(LOD);
			}
			UE_LOG(LogTemp, Display, TEXT("Kit stock LOD %d removed %d"), LOD, Remove.Num());
		}
		Copy->PostEditChange();
		Copy->MarkPackageDirty();
	}

	static void BuildKit()
	{
		auto Finish = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/FPS/Kit/M_Kit.M_Kit"));
		if(!ensure(Finish))
		{
			return;
		}
		TArray<FString> Lines;
		if(!FFileHelper::LoadFileToStringArray(Lines, *(FPaths::ProjectSavedDir() / TEXT("KitMesh.txt"))))
		{
			return;
		}
		int32 Cursor = 0;
		while(Cursor < Lines.Num())
		{
			const FString Name = Lines[Cursor++];
			if(!Name.StartsWith(TEXT("SM_")))
			{
				return;
			}
			for(auto C : Name)
			{
				if(!FChar::IsAlnum(C) && C != '_')
				{
					return;
				}
			}
			const FString Path = TEXT("/Game/FPS/Kit/") + Name;
			auto Mesh = LoadObject<UStaticMesh>(nullptr, *(Path + TEXT(".") + Name), nullptr, LOAD_NoWarn);
			bool Fresh = !Mesh;
			if(Fresh)
			{
				Mesh = NewObject<UStaticMesh>(CreatePackage(*Path), *Name, RF_Public | RF_Standalone);
			}
			FMeshDescription Desc;
			FStaticMeshAttributes(Desc).Register();
			FMeshDescriptionBuilder Builder;
			Builder.SetMeshDescription(&Desc);
			Builder.SetNumUVLayers(1);
			const FName Slot(TEXT("Finish"));
			const auto Group = Builder.AppendPolygonGroup(Slot);
			TMap<FVector, FVertexID> Positions;
			while(Cursor < Lines.Num() && !Lines[Cursor].StartsWith(TEXT("SM_")))
			{
				FVertexInstanceID V[3];
				for(int I = 0; I < 3; ++I)
				{
					if(!Lines.IsValidIndex(Cursor))
					{
						return;
					}
					TArray<FString> Values;
					Lines[Cursor++].ParseIntoArrayWS(Values);
					if(!ensure(Values.Num() == 10))
					{
						return;
					}
					FVector Pos(Number(Values, 0), Number(Values, 1), Number(Values, 2));
					FVector Normal(Number(Values, 3), Number(Values, 4), Number(Values, 5)), T, B;
					Normal.FindBestAxisVectors(T, B);
					if(!Positions.Contains(Pos))
					{
						Positions.Add(Pos, Builder.AppendVertex(Pos));
					}
					V[I] = Builder.AppendInstance(Positions.FindChecked(Pos));
					Builder.SetInstanceTangentSpace(V[I], Normal, T, 1.f);
					Builder.SetInstanceUV(V[I], {Pos.Dot(T) * .1, Pos.Dot(B) * .1});
					Builder.SetInstanceColor(V[I], FVector4f(Number(Values, 6), Number(Values, 7), Number(Values, 8), Number(Values, 9)));
				}
				Builder.AppendTriangle(V[0], V[2], V[1], Group);
			}
			Mesh->GetStaticMaterials().Reset();
			Mesh->GetStaticMaterials().Add(FStaticMaterial(Finish, Slot, Slot));
			Mesh->SetNumSourceModels(1);
			auto& Settings = Mesh->GetSourceModel(0).BuildSettings;
			Settings.bRecomputeNormals = false;
			Settings.bRecomputeTangents = false;
			Settings.bGenerateLightmapUVs = false;
			Mesh->CreateMeshDescription(0, MoveTemp(Desc));
			Mesh->CommitMeshDescription(0);
			Mesh->Build(false);
			if(Fresh)
			{
				FAssetRegistryModule::AssetCreated(Mesh);
			}
			Mesh->MarkPackageDirty();
			UE_LOG(LogTemp, Display, TEXT("Kit mesh %s"), *Name);
		}
	}

private:
	static double Number(const TArray<FString>& Values, int32 Index)
	{
		return FCString::Atod(*Values[Index]);
	}
};

FAutoConsoleCommand DepotPrepareStock(TEXT("Depot.PrepareStock"), TEXT("Trim the dedicated stockless rifle copy"),
									  FConsoleCommandDelegate::CreateStatic(&FImportKit::PrepareStock));
FAutoConsoleCommand DepotImportKit(TEXT("Depot.BuildKit"), TEXT("Import authored kit in editor"),
								   FConsoleCommandDelegate::CreateStatic(&FImportKit::BuildKit));
#endif
