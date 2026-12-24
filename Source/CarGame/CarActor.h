#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CarActor.generated.h"

class UCarVisualData;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

namespace racecore { struct CarState; }

// Displays one simulated car. It has no physics of its own.
UCLASS(NotPlaceable)
class CARGAME_API ACarActor : public AActor
{
	GENERATED_BODY()

public:
	ACarActor();

	// Visual may be null or incomplete: engine shapes fill in for missing meshes.
	void Setup(const UCarVisualData* Visual, const FLinearColor& Tint);
	void Show(const racecore::CarState& Car, float DeltaSeconds);

private:
	UPROPERTY()
	TObjectPtr<USceneComponent> Root;

	UPROPERTY()
	TObjectPtr<USceneComponent> BodyPivot;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Cabin; // placeholder car only

	UPROPERTY()
	TArray<TObjectPtr<USceneComponent>> WheelPivots;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Wheels;

	UPROPERTY()
	TObjectPtr<UStaticMesh> CubeMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> CylinderMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> ShapeMaterial;

	float WheelRadiusCm = 33.0f;
	double WheelSpin = 0.0;
	double Lean = 0.0;
	double Squat = 0.0;
	double LastSpeed = 0.0;
};
