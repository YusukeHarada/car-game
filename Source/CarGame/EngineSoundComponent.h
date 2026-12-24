#pragma once

#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include "RaceCore/EngineSynth.h"
#include <atomic>
#include "EngineSoundComponent.generated.h"

// Plays the procedural engine / tyre sound of the player's car.
UCLASS()
class CARGAME_API UEngineSoundComponent : public USynthComponent
{
	GENERATED_BODY()

public:
	UEngineSoundComponent(const FObjectInitializer& ObjectInitializer);

	// All values 0..1; called from the game thread.
	void SetState(float InRpm, float InLoad, float InSqueal, float InWind);

protected:
	virtual bool Init(int32& SampleRate) override;
	virtual int32 OnGenerateAudio(float* OutAudio, int32 NumSamples) override;

private:
	racecore::EngineSynth Synth;
	float Rate = 48000.0f;
	std::atomic<float> Rpm{0.15f};
	std::atomic<float> Load{0.0f};
	std::atomic<float> Squeal{0.0f};
	std::atomic<float> Wind{0.0f};
};
