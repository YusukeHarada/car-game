#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "RaceCore/RaceSim.h"
#include "RaceGameMode.generated.h"

class ACarActor;

// Owns the race simulation and connects it to the map, the cars and the player.
UCLASS()
class CARGAME_API ARaceGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ARaceGameMode();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// Null until the race has been set up.
	const racecore::RaceSim* GetSim() const { return Sim.Get(); }
	const racecore::TrackModel* GetTrack() const { return Track.Get(); }
	const FString& GetNotice() const { return Notice; }

private:
	// Destroyed in reverse order: the simulation refers to the other two.
	TUniquePtr<racecore::TrackModel> Track;
	TUniquePtr<racecore::IGround> Ground;
	TUniquePtr<racecore::RaceSim> Sim;

	UPROPERTY()
	TArray<TObjectPtr<ACarActor>> Cars;

	FString Notice;
};
