#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "RaceCore/RaceSim.h"
#include "RacePawn.generated.h"

namespace racecore { struct CameraPose; }

class UCameraComponent;
class UEngineSoundComponent;

// Reads the controls and carries the race camera and the engine sound.
UCLASS()
class CARGAME_API ARacePawn : public APawn
{
	GENERATED_BODY()

public:
	ARacePawn();

	racecore::CarInput ReadInput() const;
	bool WasStartPressed() const;
	bool WasRestartPressed() const;

	void UpdateView(const racecore::RaceSim& Sim, const racecore::TrackModel& Track, float DeltaSeconds);
	void SetView(const racecore::CameraPose& Pose); // for the trailer

private:
	const APlayerController* Controls() const;

	UPROPERTY()
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY()
	TObjectPtr<UEngineSoundComponent> EngineSound;

	bool bBumperView = false;
	bool bSnapCamera = true;
	double CameraYaw = 0.0;
	double CameraHeight = 0.0;
	double CameraFov = 80.0;
	double OrbitTime = 0.0;
};
