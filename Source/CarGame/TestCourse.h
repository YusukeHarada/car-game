#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TestCourse.generated.h"

class UExponentialHeightFogComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UProceduralMeshComponent;
class USkyAtmosphereComponent;

namespace racecore { class TrackModel; }

// Scenery and lighting of the built-in course. Uses the materials prepared by
// Content/Python/carassets.py, or plain colours while those do not exist.
UCLASS(NotPlaceable)
class CARGAME_API ATestCourse : public AActor
{
	GENERATED_BODY()

public:
	ATestCourse();

	void Build(const racecore::TrackModel& Track);

private:
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Mesh;

	// Sea and sky dome: far away, and must not cast shadows.
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Backdrop;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Rocks;

	UPROPERTY()
	TObjectPtr<USkyAtmosphereComponent> Atmosphere;

	UPROPERTY()
	TObjectPtr<UExponentialHeightFogComponent> Fog;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> BaseMaterial;
};
