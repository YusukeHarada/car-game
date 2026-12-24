#include "TestCourse.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "RaceCore/TrackModel.h"
#include "RaceUnits.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
struct FQuadMesh
{
	TArray<FVector> Vertices;
	TArray<FVector> Normals;
	TArray<int32> Triangles;

	// Corners go around the quad; Facing picks which side is visible.
	void Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Facing)
	{
		FVector Normal = FVector::CrossProduct(C - A, D - B).GetSafeNormal();
		const bool bFlip = FVector::DotProduct(Normal, Facing) < 0.0;
		if (bFlip) { Normal = -Normal; }
		const int32 First = Vertices.Num();
		Vertices.Append({ A, B, C, D });
		for (int32 I = 0; I < 4; ++I) { Normals.Add(Normal); }
		// Unreal's front faces wind against the right-handed cross product.
		if (bFlip) { Triangles.Append({ First, First + 1, First + 2, First, First + 2, First + 3 }); }
		else { Triangles.Append({ First, First + 2, First + 1, First, First + 3, First + 2 }); }
	}

	void Box(const FVector& Base, double Yaw, const FVector& Size)
	{
		const FVector F(FMath::Cos(Yaw) * Size.X * 0.5, FMath::Sin(Yaw) * Size.X * 0.5, 0.0);
		const FVector R(-FMath::Sin(Yaw) * Size.Y * 0.5, FMath::Cos(Yaw) * Size.Y * 0.5, 0.0);
		const FVector U(0.0, 0.0, Size.Z);
		const FVector P[4] = { Base + F + R, Base + F - R, Base - F - R, Base - F + R };
		Quad(P[0] + U, P[1] + U, P[2] + U, P[3] + U, FVector::UpVector);
		for (int32 I = 0; I < 4; ++I)
		{
			const FVector& Q0 = P[I];
			const FVector& Q1 = P[(I + 1) % 4];
			Quad(Q0, Q1, Q1 + U, Q0 + U, (Q0 + Q1) * 0.5 - Base);
		}
	}
};
}

ATestCourse::ATestCourse()
{
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	UDirectionalLightComponent* Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(Mesh);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetRelativeRotation(FRotator(-38.0, 50.0, 0.0));
	Sun->Intensity = 8.0f;
	Sun->bAtmosphereSunLight = true;
	Sun->DynamicShadowDistanceMovableLight = 15000.0f;

	USkyAtmosphereComponent* Sky = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Sky"));
	Sky->SetupAttachment(Mesh);

	USkyLightComponent* SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(Mesh);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;

	UExponentialHeightFogComponent* Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(Mesh);
	Fog->FogDensity = 0.004f;

	// Has a "Color" vector parameter.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	BaseMaterial = Material.Object;
}

void ATestCourse::Build(const racecore::TrackModel& Track)
{
	using RaceUnits::FrameLocation;
	FQuadMesh Road, White, Red, Wall, Verge, Ground, Sea, Pole;
	const FVector Up = FVector::UpVector;

	const std::vector<racecore::TrackSample>& Samples = Track.Samples();
	const int32 Count = static_cast<int32>(Samples.size());
	for (int32 I = 0; I < Count; ++I)
	{
		const racecore::TrackSample& A = Samples[I];
		const racecore::TrackSample& B = Samples[(I + 1) % Count];
		// A ribbon between two lateral / height profiles along this segment.
		auto Ribbon = [&A, &B](FQuadMesh& Out, double LatA0, double LatB0, double H0, double LatA1, double LatB1, double H1, const FVector& Facing)
		{
			Out.Quad(FrameLocation(A, LatA0, H0), FrameLocation(B, LatB0, H0), FrameLocation(B, LatB1, H1), FrameLocation(A, LatA1, H1), Facing);
		};
		const double Wa = A.HalfWidth, Wb = B.HalfWidth;
		Ribbon(Road, -Wa - 0.5, -Wb - 0.5, 0.0, Wa + 0.5, Wb + 0.5, 0.0, Up);
		if (I % 4 < 2) { Ribbon(White, -0.1, -0.1, 0.03, 0.1, 0.1, 0.03, Up); }

		const FVector RightDir(-FMath::Sin(A.Yaw), FMath::Cos(A.Yaw), 0.0);
		const bool bCorner = FMath::Abs(A.Curvature) > 1.0 / 220.0;
		for (const double Side : { -1.0, 1.0 })
		{
			const double Sa = Side * Wa, Sb = Side * Wb;
			Ribbon(White, Sa - Side * 0.6, Sb - Side * 0.6, 0.03, Sa - Side * 0.4, Sb - Side * 0.4, 0.03, Up);
			// Red and white barriers mark the corners.
			FQuadMesh& Barrier = bCorner ? ((I / 2) % 2 == 0 ? Red : White) : Wall;
			Ribbon(Barrier, Sa, Sb, 0.0, Sa, Sb, 0.9, RightDir * -Side);
			Ribbon(Barrier, Sa, Sb, 0.9, Sa + Side * 0.4, Sb + Side * 0.4, 0.9, Up);
			Ribbon(Barrier, Sa + Side * 0.4, Sb + Side * 0.4, 0.9, Sa + Side * 0.4, Sb + Side * 0.4, -0.5, RightDir * Side);
			Ribbon(Verge, Sa + Side * 0.4, Sb + Side * 0.4, 0.0, Sa + Side * 12.0, Sb + Side * 12.0, -6.0, Up);
			if (I % 10 == 0) // regular posts give a sense of speed
			{
				Pole.Box(FrameLocation(A, Sa + Side * 1.2, -1.0), A.Yaw, FVector(20, 20, 750));
				White.Box(FrameLocation(A, Sa + Side * 0.2, 6.4), A.Yaw, FVector(30, 220, 15));
			}
		}
	}

	// Start line and gantry.
	const racecore::TrackSample Start = Track.At(0.0);
	const racecore::TrackSample StartEnd = Track.At(1.2);
	const int32 Squares = 18;
	for (int32 I = 0; I < Squares; I += 2)
	{
		const double L0 = Start.HalfWidth * (2.0 * I / Squares - 1.0);
		const double L1 = Start.HalfWidth * (2.0 * (I + 1) / Squares - 1.0);
		White.Quad(FrameLocation(Start, L0, 0.04), FrameLocation(StartEnd, L0, 0.04),
			FrameLocation(StartEnd, L1, 0.04), FrameLocation(Start, L1, 0.04), Up);
	}
	for (const double Side : { -1.0, 1.0 })
	{
		Pole.Box(FrameLocation(Start, Side * (Start.HalfWidth + 0.8), 0.0), Start.Yaw, FVector(60, 60, 700));
	}
	Red.Box(FrameLocation(Start, 0.0, 6.0), Start.Yaw, FVector(80, (Start.HalfWidth + 1.0) * 200.0, 140));

	// Landscape grid around the course.
	FBox2D Bounds(ForceInit);
	for (const racecore::TrackSample& P : Samples) { Bounds += FVector2D(P.X, P.Y); }
	const double Cell = 20.0, Margin = 320.0;
	const int32 X0 = FMath::FloorToInt32((Bounds.Min.X - Margin) / Cell), X1 = FMath::CeilToInt32((Bounds.Max.X + Margin) / Cell);
	const int32 Y0 = FMath::FloorToInt32((Bounds.Min.Y - Margin) / Cell), Y1 = FMath::CeilToInt32((Bounds.Max.Y + Margin) / Cell);
	const int32 Stride = X1 - X0 + 1;
	TArray<FVector> Grid;
	for (int32 Y = Y0; Y <= Y1; ++Y)
	{
		for (int32 X = X0; X <= X1; ++X)
		{
			Grid.Add(FVector(X * Cell, Y * Cell, Track.TerrainHeight(X * Cell, Y * Cell)) * RaceUnits::CmPerMetre);
		}
	}
	for (int32 Y = 0; Y < Y1 - Y0; ++Y)
	{
		for (int32 X = 0; X < X1 - X0; ++X)
		{
			const int32 K = Y * Stride + X;
			Ground.Quad(Grid[K], Grid[K + 1], Grid[K + Stride + 1], Grid[K + Stride], Up);
		}
	}
	const double Far = 600000.0;
	Sea.Quad(FVector(-Far, -Far, -200), FVector(Far, -Far, -200), FVector(Far, Far, -200), FVector(-Far, Far, -200), Up);

	int32 Section = 0;
	auto Commit = [this, &Section](const FQuadMesh& Part, const FLinearColor& Color)
	{
		Mesh->CreateMeshSection(Section, Part.Vertices, Part.Triangles, Part.Normals,
			TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), false);
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		Material->SetVectorParameterValue(TEXT("Color"), Color);
		Mesh->SetMaterial(Section++, Material);
	};
	Commit(Road, FLinearColor(0.045f, 0.045f, 0.05f));
	Commit(White, FLinearColor(0.8f, 0.8f, 0.8f));
	Commit(Red, FLinearColor(0.65f, 0.03f, 0.02f));
	Commit(Wall, FLinearColor(0.35f, 0.37f, 0.4f));
	Commit(Verge, FLinearColor(0.12f, 0.2f, 0.05f));
	Commit(Ground, FLinearColor(0.08f, 0.17f, 0.04f));
	Commit(Sea, FLinearColor(0.01f, 0.09f, 0.18f));
	Commit(Pole, FLinearColor(0.2f, 0.21f, 0.23f));
}
