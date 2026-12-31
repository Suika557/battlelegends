#include "ArmoryPreview.h"
#include "DepotMotion.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

struct FArmoryStudio
{
	static constexpr double Altitude = 30000.;
	static constexpr double Depth = 450.;
	static constexpr double FieldOfView = 21.;
	static constexpr double Backdrop = 200.;
	static constexpr float Vignette = .52f;
	static constexpr float Radius = 275.f;
	static constexpr auto Cube = TEXT("/Engine/BasicShapes/Cube.Cube");
	static constexpr auto Surface = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");

	struct FPanel
	{
		FVector Offset;
		FLinearColor Color;
		float Width, Height, Candela;
		bool bBackdrop;
	};

	inline static const FPanel Panels[] = {
		{{-88., -48., 82.}, {.83f, .92f, 1.f}, 125.f, 52.f, 14.f, false},
		{{-92., 95., -30.}, {1.f, .78f, .57f}, 66.f, 88.f, 5.f, false},
		{{45., 15., 48.}, {.42f, .82f, 1.f}, 142.f, 12.f, 11.f, false},
		{{22., -55., -57.}, {.7f, .85f, 1.f}, 72.f, 10.f, 4.f, false},
		{{96., -25., 22.}, {.8f, .92f, 1.f}, 90.f, 30.f, 5.f, true}
	};

	static double Width()
	{
		return 2. * Depth * FMath::Tan(FMath::DegreesToRadians(FieldOfView * .5));
	}
};

void FArmoryPreview::BuildStage(ACameraActor& Stage)
{
	Stage.SetActorHiddenInGame(false);
	auto* CameraComp = Stage.GetCameraComponent();
	CameraComp->SetConstraintAspectRatio(false);
	CameraComp->bOverrideAspectRatioAxisConstraint = true;
	CameraComp->SetAspectRatioAxisConstraint(EAspectRatioAxisConstraint::AspectRatio_MaintainXFOV);
	CameraComp->SetFieldOfView(FArmoryStudio::FieldOfView);
	auto& Post = CameraComp->PostProcessSettings;
	Post.bOverride_AutoExposureMethod = true;
	Post.AutoExposureMethod = AEM_Manual;
	Post.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Post.AutoExposureApplyPhysicalCameraExposure = false;
	Post.bOverride_AutoExposureBias = true;
	Post.AutoExposureBias = 0.f;
	Post.bOverride_VignetteIntensity = true;
	Post.VignetteIntensity = FArmoryStudio::Vignette;
	Post.bOverride_MotionBlurAmount = true;
	Post.MotionBlurAmount = 0.f;
	Post.bOverride_BloomIntensity = true;
	Post.BloomIntensity = 0.f;

	// Keep the range sun, weapon lights and backdrop lights on separate channels.
	const FVector Origin(FArmoryStudio::Depth, 0., 0.);
	const FVector Wall(FArmoryStudio::Depth + FArmoryStudio::Backdrop, 0., 0.);
	auto* BackdropComp = NewObject<UStaticMeshComponent>(&Stage);
	BackdropComp->SetupAttachment(Stage.GetRootComponent());
	BackdropComp->SetMobility(EComponentMobility::Movable);
	BackdropComp->SetRelativeLocation(Wall);
	BackdropComp->SetRelativeScale3D(FVector(.02, 14., 14.));
	BackdropComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BackdropComp->SetCanEverAffectNavigation(false);
	BackdropComp->SetCastShadow(false);
	BackdropComp->SetLightingChannels(false, false, true);
	BackdropComp->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, FArmoryStudio::Cube));
	if(auto* Base = LoadObject<UMaterialInterface>(nullptr, FArmoryStudio::Surface))
	{
		auto* Material = UMaterialInstanceDynamic::Create(Base, BackdropComp);
		Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(.012f, .023f, .035f));
		BackdropComp->SetMaterial(0, Material);
	}
	BackdropComp->RegisterComponent();

	for(const auto& Panel : FArmoryStudio::Panels)
	{
		auto* LightComp = NewObject<URectLightComponent>(&Stage);
		LightComp->SetupAttachment(Stage.GetRootComponent());
		LightComp->SetMobility(EComponentMobility::Movable);
		const FVector Position = Origin + Panel.Offset;
		LightComp->SetRelativeLocation(Position);
		LightComp->SetRelativeRotation(((Panel.bBackdrop ? Wall : Origin) - Position).Rotation());
		LightComp->SetLightingChannels(false, !Panel.bBackdrop, Panel.bBackdrop);
		LightComp->SetCastShadows(false);
		LightComp->SetIntensityUnits(ELightUnits::Candelas);
		LightComp->SetIntensity(Panel.Candela);
		LightComp->SetLightColor(Panel.Color);
		LightComp->SetSourceWidth(Panel.Width);
		LightComp->SetSourceHeight(Panel.Height);
		LightComp->SetAttenuationRadius(FArmoryStudio::Radius);
		LightComp->RegisterComponent();
	}
}

void FArmoryPreview::Show(APlayerController& PC, const FDepotStats& Stats)
{
	if(Controller.Get() != &PC || !Camera.IsValid())
	{
		Hide();
		FActorSpawnParameters Spawn;
		Spawn.ObjectFlags |= RF_Transient;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FVector Location(0., 0., FArmoryStudio::Altitude);
		Camera = PC.GetWorld()->SpawnActor<ACameraActor>(Location, FRotator::ZeroRotator, Spawn);
		if(Camera.IsValid())
		{
			BuildStage(*Camera.Get());
			Controller = &PC;
			PreviousTarget = PC.GetViewTarget();

			// Temporal jitter makes the narrow highlights shimmer even on the frozen preview pose.
			auto* Viewport = PC.GetWorld()->GetGameViewport();
			if (Viewport && Viewport->GetEngineShowFlags()->TemporalAA)
			{
				TemporalViewport = Viewport;
				Viewport->GetEngineShowFlags()->SetTemporalAA(false);
			}
		}
	}

	if(Camera.IsValid())
	{
		ClearModel();
		auto* MeshComp = NewObject<USkeletalMeshComponent>(Camera.Get());
		MeshComp->SetupAttachment(Camera->GetRootComponent());
		MeshComp->SetRelativeLocation(FVector(FArmoryStudio::Depth, 0., 0.));
		MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		MeshComp->SetCanEverAffectNavigation(false);
		MeshComp->SetCastShadow(false);
		MeshComp->SetForceDisableNanite(true);
		MeshComp->SetLightingChannels(false, true, false);
		MeshComp->RegisterComponent();
		GunComp = MeshComp;
		FDepotMotion Motion;
		if(!Motion.Preview(*MeshComp, Stats, GunToAxis, Length, Mounts))
		{
			ClearModel();
		}

		if(PC.GetViewTarget() != Camera.Get())
		{
			PC.SetViewTarget(Camera.Get());
		}
	}
}

void FArmoryPreview::ClearModel()
{
	if(GunComp.IsValid())
	{
		TArray<USceneComponent*> Parts;
		GunComp->GetChildrenComponents(false, Parts);
		for(auto* PartComp : Parts)
		{
			PartComp->DestroyComponent();
		}
		GunComp->DestroyComponent();
		GunComp.Reset();
		Mounts.Reset();
	}
}

void FArmoryPreview::Hide()
{
	if (auto* Viewport = TemporalViewport.Get())
	{
		Viewport->GetEngineShowFlags()->SetTemporalAA(true);
	}
	TemporalViewport.Reset();

	if(Camera.IsValid())
	{
		if(Controller.IsValid() && Controller->GetViewTarget() == Camera.Get())
		{
			Controller->SetViewTarget(PreviousTarget.IsValid() ? PreviousTarget.Get() : Controller->GetPawn());
		}

		ClearModel();
		Camera->Destroy();
	}
	Camera.Reset();
	GunComp.Reset();
	Controller.Reset();
	PreviousTarget.Reset();
}

bool FArmoryPreview::IsVisible() const
{
	return Camera.IsValid() && GunComp.IsValid();
}

void FArmoryPreview::Pose(float Yaw, float Pitch, float Scale, float CenterX, float CenterY)
{
	Center = FVector2D(CenterX, CenterY);
	if(IsVisible() && Controller.IsValid())
	{
		int32 Width = 0, Height = 0;
		Controller->GetViewportSize(Width, Height);
		if(Width > 0 && Height > 0)
		{
			Aspect = double(Width) / Height;
		}

		const double Span = FArmoryStudio::Width();
		const FVector Position(FArmoryStudio::Depth, (CenterX - .5) * Span, (.5 - CenterY) * Span / Aspect);
		const FQuat Rotation = FRotator(Pitch, 0., 0.).Quaternion() * FRotator(0., Yaw - 90., 0.).Quaternion();
		AxisToView = FTransform(Rotation, Position, FVector(Scale * Span / Length));
		GunComp->SetRelativeTransform(GunToAxis * AxisToView);
	}
}

double FArmoryPreview::Along(const FString& Key, double Default) const
{
	const FVector* Position = Mounts.Find(Key);
	return Position ? .5 - Position->X / Length : Default;
}

FVector2D FArmoryPreview::Project(const FString& Key, const FVector2D& Point) const
{
	if(!IsVisible())
	{
		return Center;
	}

	const FVector* Position = Mounts.Find(Key);
	const FVector Local = Position ? *Position : FVector((.5 - Point.X) * Length, 0., Point.Y * Length);
	const FVector CameraPoint = AxisToView.TransformPosition(Local);
	if(CameraPoint.X <= 0.)
	{
		return Center;
	}
	const double Factor = FArmoryStudio::Depth / (CameraPoint.X * FArmoryStudio::Width());
	return FVector2D(.5 + CameraPoint.Y * Factor, .5 - CameraPoint.Z * Aspect * Factor);
}
