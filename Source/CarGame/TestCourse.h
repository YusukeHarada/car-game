#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TestCourse.generated.h"

class UMaterialInterface;
class UProceduralMeshComponent;

namespace racecore { class TrackModel; }

// Placeholder scenery and lighting for the built-in course (no assets needed).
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

	UPROPERTY()
	TObjectPtr<UMaterialInterface> BaseMaterial;
};
