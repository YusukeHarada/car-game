#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "CarVisualData.generated.h"

class UStaticMesh;

// Describes how to assemble a car from one body mesh and one wheel mesh.
// The finished car must face +X with its origin on the ground, centred.
UCLASS(BlueprintType)
class CARGAME_API UCarVisualData : public UDataAsset
{
	GENERATED_BODY()

public:
	UCarVisualData()
	{
		WheelPositions = { FVector(130, -78, 33), FVector(130, 78, 33), FVector(-130, -78, 33), FVector(-130, 78, 33) };
	}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body")
	TObjectPtr<UStaticMesh> BodyMesh;

	// Moves, turns and scales the body so that it faces +X.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body")
	FTransform BodyTransform;

	// Optional vector parameter in the body materials used to colour rivals.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body")
	FName TintParameter;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wheels")
	TObjectPtr<UStaticMesh> WheelMesh;

	// Turns and scales the wheel so that its axle runs along Y.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wheels")
	FTransform WheelTransform;

	// Turn right-hand wheels by 180 degrees so the rim faces outwards.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wheels")
	bool bFlipRightWheels = true;

	// Wheel centres in cm: front left, front right, rear left, rear right.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, EditFixedSize, Category = "Wheels")
	TArray<FVector> WheelPositions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wheels", meta = (ClampMin = "5"))
	float WheelRadius = 33.0f;
};
