#include "EngineSoundComponent.h"

UEngineSoundComponent::UEngineSoundComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bAllowSpatialization = false; // the camera is always the listener
}

bool UEngineSoundComponent::Init(int32& SampleRate)
{
	NumChannels = 1;
	Rate = static_cast<float>(SampleRate);
	return true;
}

int32 UEngineSoundComponent::OnGenerateAudio(float* OutAudio, int32 NumSamples)
{
	Synth.Render(OutAudio, NumSamples, Rate, Rpm.load(), Load.load(), Squeal.load(), Wind.load());
	return NumSamples;
}

void UEngineSoundComponent::SetState(float InRpm, float InLoad, float InSqueal, float InWind)
{
	Rpm.store(InRpm);
	Load.store(InLoad);
	Squeal.store(InSqueal);
	Wind.store(InWind);
}
