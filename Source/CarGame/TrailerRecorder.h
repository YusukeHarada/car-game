#pragma once

#include "CoreMinimal.h"
#include "RaceCore/EngineSynth.h"
#include "RaceCore/TrailerDirector.h"

// Films the trailer picture by picture when the game is started with -Trailer,
// or one picture per shot with -Trailer -TrailerPreview. The game waits for
// every picture, so the film is smooth even on a slow Mac.
// See Tools/Trailer/make_trailer.sh, which also turns the pictures into a film.
class FTrailerRecorder
{
public:
	FTrailerRecorder(UWorld* World, racecore::RaceSim& Sim, const racecore::TrackModel& Track);
	~FTrailerRecorder();

	static bool IsRequested();

	// Moves the race on, unless a picture is still being taken. Returns the race time that passed.
	float Tick();
	const racecore::TrailerDirector& GetDirector() const { return Director; }

private:
	bool IsReady();
	void RenderSound();
	void OnPicture(int32 Width, int32 Height, const TArray<FColor>& Pixels);
	void Finish(const FString& Problem);

	racecore::TrailerDirector Director;
	racecore::EngineSynth Synth;
	TArray<uint8> Sound; // 16 bit mono
	FString Folder;
	FDelegateHandle PictureHandle;
	const bool bPreview;
	bool bAwaitingPicture = false;
	bool bFinished = false;
	int32 WaitedTicks = 0;
	int32 QuietTicks = 0;
	int32 NumPictures = 0;
	float Gain = 0.0f;
};
