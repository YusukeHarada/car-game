#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RaceCore/TrackModel.h"
#include "RaceCourse.generated.h"

class UCarVisualData;
class USplineComponent;

// Place one in a map and lay its closed spline along the middle of the road.
// The road height itself is found by tracing against the map's collision.
UCLASS()
class CARGAME_API ARaceCourse : public AActor
{
	GENERATED_BODY()

public:
	ARaceCourse();

	virtual void OnConstruction(const FTransform& Transform) override;

	// Points in metres, starting at the start line. Empty if the spline is unusable.
	std::vector<racecore::ControlPoint> BuildControlPoints() const;

	// Half of the drivable width in metres. A spline point's Scale Y multiplies it.
	UPROPERTY(EditAnywhere, Category = "Race", meta = (ClampMin = "3"))
	float HalfWidth = 7.0f;

	// Moves the start line along the spline, in metres.
	UPROPERTY(EditAnywhere, Category = "Race")
	float StartOffset = 0.0f;

	UPROPERTY(EditAnywhere, Category = "Race")
	bool bReverseDirection = false;

	UPROPERTY(EditAnywhere, Category = "Race", meta = (ClampMin = "1", ClampMax = "20"))
	int32 Laps = 3;

	UPROPERTY(EditAnywhere, Category = "Cars")
	TObjectPtr<UCarVisualData> PlayerCar;

	// Used in turn for the rivals; the player's car is used when empty.
	UPROPERTY(EditAnywhere, Category = "Cars")
	TArray<TObjectPtr<UCarVisualData>> RivalCars;

private:
	UPROPERTY(VisibleAnywhere, Category = "Race")
	TObjectPtr<USplineComponent> Spline;
};
