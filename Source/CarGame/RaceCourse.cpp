#include "RaceCourse.h"

#include "Components/SplineComponent.h"

ARaceCourse::ARaceCourse()
{
	Spline = CreateDefaultSubobject<USplineComponent>(TEXT("Spline"));
	SetRootComponent(Spline);
	Spline->SetClosedLoop(true);
	const TArray<FVector> Oval = { FVector(0, 0, 0), FVector(20000, 0, 0), FVector(30000, 10000, 0),
		FVector(20000, 20000, 0), FVector(0, 20000, 0), FVector(-10000, 10000, 0) };
	Spline->SetSplinePoints(Oval, ESplineCoordinateSpace::Local, true);
}

void ARaceCourse::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
#if WITH_EDITORONLY_DATA
	// Draws the drivable width in the editor viewport.
	Spline->bShouldVisualizeScale = true;
	Spline->ScaleVisualizationWidth = HalfWidth * 100.0f;
#endif
}

std::vector<racecore::ControlPoint> ARaceCourse::BuildControlPoints() const
{
	std::vector<racecore::ControlPoint> Points;
	const float LengthCm = Spline->GetSplineLength();
	if (Spline->GetNumberOfSplinePoints() < 3 || LengthCm < 30000.0f)
	{
		return Points;
	}
	const int32 Count = FMath::RoundToInt32(LengthCm / 800.0f);
	for (int32 I = 0; I < Count; ++I)
	{
		float Along = LengthCm * I / Count;
		if (bReverseDirection) { Along = -Along; }
		Along = FMath::Fmod(Along + StartOffset * 100.0f, LengthCm);
		if (Along < 0.0f) { Along += LengthCm; }

		const FVector P = Spline->GetLocationAtDistanceAlongSpline(Along, ESplineCoordinateSpace::World) / 100.0;
		const double WidthScale = Spline->GetScaleAtDistanceAlongSpline(Along).Y;
		Points.push_back({ P.X, P.Y, P.Z, FMath::Max(3.0, HalfWidth * WidthScale) });
	}
	return Points;
}
