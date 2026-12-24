#include "TestCourse.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/StaticMesh.h"
#include "GeneratedAssets.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "RaceCore/CourseMesh.h"
#include "RaceCore/TrackModel.h"
#include "RaceUnits.h"
#include "UObject/ConstructorHelpers.h"

ATestCourse::ATestCourse()
{
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Backdrop = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Backdrop"));
	Backdrop->SetupAttachment(Mesh);
	Backdrop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Backdrop->SetCastShadow(false);

	Rocks = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Rocks"));
	Rocks->SetupAttachment(Mesh);
	Rocks->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	UDirectionalLightComponent* Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(Mesh);
	Sun->SetMobility(EComponentMobility::Movable);
	// Lines up with the sun in the sky picture.
	Sun->SetRelativeRotation(FRotator(-racecore::CourseMesh::SunElevationDeg, racecore::CourseMesh::SunAzimuthDeg - 180.0, 0.0));
	Sun->Intensity = 8.0f;
	Sun->bAtmosphereSunLight = true;
	Sun->DynamicShadowDistanceMovableLight = 15000.0f;

	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Sky"));
	Atmosphere->SetupAttachment(Mesh);

	USkyLightComponent* SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(Mesh);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(Mesh);
	Fog->FogDensity = 0.004f;

	// Has a "Color" vector parameter.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	BaseMaterial = Material.Object;
}

void ATestCourse::Build(const racecore::TrackModel& Track)
{
	using racecore::Surface;
	const racecore::CourseMesh Course = racecore::CourseMesh::Build(Track);

	int32 MeshSections = 0, BackdropSections = 0;
	auto Add = [this, &Course](UProceduralMeshComponent* Target, int32& Section, Surface Which, UMaterialInterface* Material)
	{
		const racecore::MeshPart& Part = Course.Part(Which);
		TArray<FVector> Vertices, Normals;
		TArray<FVector2D> Uvs;
		TArray<FColor> Colors;
		TArray<FProcMeshTangent> Tangents;
		TArray<int32> Triangles;
		const int32 Count = static_cast<int32>(Part.Vertices.size());
		Vertices.Reserve(Count);
		Normals.Reserve(Count);
		Uvs.Reserve(Count);
		Colors.Reserve(Count);
		Tangents.Reserve(Count);
		for (const racecore::MeshVertex& V : Part.Vertices)
		{
			Vertices.Add(FVector(V.X, V.Y, V.Z) * RaceUnits::CmPerMetre);
			Normals.Add(FVector(V.Nx, V.Ny, V.Nz));
			Uvs.Add(FVector2D(V.U, V.V));
			Colors.Add(FColor(static_cast<uint8>(V.Rock * 255.0f), static_cast<uint8>(V.Sand * 255.0f), 0));
			Tangents.Add(FProcMeshTangent(V.Tx, V.Ty, V.Tz));
		}
		Triangles.Reserve(static_cast<int32>(Part.Triangles.size()));
		for (const int32 Index : Part.Triangles) { Triangles.Add(Index); }
		Target->CreateMeshSection(Section, Vertices, Triangles, Normals, Uvs, Colors, Tangents, false);
		Target->SetMaterial(Section++, Material);
	};
	auto Plain = [this](const FLinearColor& Color) -> UMaterialInterface*
	{
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		Material->SetVectorParameterValue(TEXT("Color"), Color);
		return Material;
	};
	auto Finished = [](const TCHAR* Name) { return GeneratedAssets::Load<UMaterialInterface>(TEXT("Materials"), Name); };
	auto FinishedOr = [&Plain, &Finished](const TCHAR* Name, const FLinearColor& Color)
	{
		UMaterialInterface* Material = Finished(Name);
		return Material ? Material : Plain(Color);
	};

	Add(Mesh, MeshSections, Surface::Road, FinishedOr(TEXT("M_Road"), FLinearColor(0.045f, 0.045f, 0.05f)));
	Add(Mesh, MeshSections, Surface::White, Plain(FLinearColor(0.8f, 0.8f, 0.8f)));
	Add(Mesh, MeshSections, Surface::Red, Plain(FLinearColor(0.65f, 0.03f, 0.02f)));
	Add(Mesh, MeshSections, Surface::Concrete, FinishedOr(TEXT("M_Concrete"), FLinearColor(0.35f, 0.37f, 0.4f)));
	Add(Mesh, MeshSections, Surface::Pole, Plain(FLinearColor(0.2f, 0.21f, 0.23f)));
	Add(Mesh, MeshSections, Surface::Ground, FinishedOr(TEXT("M_Ground"), FLinearColor(0.08f, 0.17f, 0.04f)));
	Add(Mesh, MeshSections, Surface::FacadeA, FinishedOr(TEXT("M_FacadeA"), FLinearColor(0.7f, 0.7f, 0.66f)));
	Add(Mesh, MeshSections, Surface::FacadeB, FinishedOr(TEXT("M_FacadeB"), FLinearColor(0.6f, 0.42f, 0.3f)));
	Add(Backdrop, BackdropSections, Surface::Sea, FinishedOr(TEXT("M_Sea"), FLinearColor(0.01f, 0.09f, 0.18f)));

	// These only make sense with their pictures.
	if (UMaterialInterface* Foliage = Finished(TEXT("M_Foliage"))) { Add(Mesh, MeshSections, Surface::Foliage, Foliage); }
	if (UMaterialInterface* Sky = Finished(TEXT("M_Sky")))
	{
		Add(Backdrop, BackdropSections, Surface::Sky, Sky);
		Atmosphere->SetVisibility(false);
		// Fade into the picture's horizon, but leave the dome itself clear.
		Fog->SetFogInscatteringColor(FLinearColor(0.66f, 0.68f, 0.82f));
		Fog->SetFogCutoffDistance(static_cast<float>(racecore::CourseMesh::SkyRadius * 0.9 * RaceUnits::CmPerMetre));
	}
	if (UStaticMesh* Rock = GeneratedAssets::Load<UStaticMesh>(TEXT("Meshes/SM_Rock"), TEXT("SM_Rock")))
	{
		Rocks->SetStaticMesh(Rock);
		for (const racecore::RockPlacement& R : Course.Rocks)
		{
			// The mesh is one metre long.
			Rocks->AddInstance(FTransform(FRotator(0.0, FMath::RadiansToDegrees(R.Yaw), 0.0),
				FVector(R.X, R.Y, R.Z) * RaceUnits::CmPerMetre, FVector(R.Size)));
		}
	}
}
