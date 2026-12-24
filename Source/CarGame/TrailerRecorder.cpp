#include "TrailerRecorder.h"

#include "AssetCompilingManager.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace
{
constexpr int32 SoundRate = 48000;

void AppendNumber(TArray<uint8>& Out, uint32 Value, int32 Bytes)
{
	for (int32 I = 0; I < Bytes; ++I) { Out.Add(static_cast<uint8>((Value >> (8 * I)) & 0xff)); }
}

void AppendTag(TArray<uint8>& Out, const char* Tag)
{
	for (int32 I = 0; I < 4; ++I) { Out.Add(static_cast<uint8>(Tag[I])); }
}
}

bool FTrailerRecorder::IsRequested()
{
	return FParse::Param(FCommandLine::Get(), TEXT("Trailer"));
}

FTrailerRecorder::FTrailerRecorder(UWorld* World, racecore::RaceSim& Sim, const racecore::TrackModel& Track)
	: Director(Sim, Track)
	, bPreview(FParse::Param(FCommandLine::Get(), TEXT("TrailerPreview")))
{
	Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()) + (bPreview ? TEXT("Trailer/Preview/") : TEXT("Trailer/Frames/"));
	IFileManager::Get().DeleteDirectory(*Folder, false, true);
	IFileManager::Get().MakeDirectory(*Folder, true);
	PictureHandle = UGameViewportClient::OnScreenshotCaptured().AddRaw(this, &FTrailerRecorder::OnPicture);

	FApp::SetUseFixedTimeStep(true);
	FApp::SetFixedDeltaTime(1.0 / racecore::TrailerDirector::FramesPerSecond);

	// Speed does not matter here, so use better settings than the game's own.
	const TCHAR* const Settings[] = {
		TEXT("r.ScreenPercentage 100"), TEXT("r.Shadow.MaxCSMResolution 4096"), TEXT("r.Shadow.MaxResolution 4096"),
		TEXT("r.Shadow.CSM.MaxCascades 4"), TEXT("r.Shadow.DistanceScale 1.5"), TEXT("r.MaxAnisotropy 16"),
		TEXT("r.MotionBlurQuality 4"), TEXT("r.Streaming.FullyLoadUsedTextures 1") };
	for (const TCHAR* Setting : Settings) { GEngine->Exec(World, Setting); }

	Director.Next(); // show the first shot while everything loads
}

FTrailerRecorder::~FTrailerRecorder()
{
	UGameViewportClient::OnScreenshotCaptured().Remove(PictureHandle);
}

bool FTrailerRecorder::IsReady()
{
	if (bAwaitingPicture)
	{
		if (++WaitedTicks > 600) { Finish(TEXT("The game window did not deliver a picture.")); }
		return false;
	}
	// Materials and textures may still be compiling, at the start or when first seen.
	const int32 Remaining = FAssetCompilingManager::Get().GetNumRemainingAssets();
	if (Remaining > 0)
	{
		if (QuietTicks > 0 || ++WaitedTicks % 300 == 1) { UE_LOG(LogTemp, Display, TEXT("Trailer: waiting for %d assets"), Remaining); }
		QuietTicks = 0;
		return false;
	}
	const int32 Needed = NumPictures == 0 ? 90 : 5;
	if (QuietTicks < Needed) { ++QuietTicks; }
	return QuietTicks >= Needed;
}

float FTrailerRecorder::Tick()
{
	if (bFinished || !IsReady()) { return 0.0f; }
	WaitedTicks = 0;
	if (!Director.Next())
	{
		Finish(FString());
		return 0.0f;
	}
	RenderSound();
	if (!Director.IsWarmUp() && (!bPreview || Director.IsMiddleOfShot()))
	{
		bAwaitingPicture = true;
		FScreenshotRequest::RequestScreenshot(false, false);
	}
	return static_cast<float>(Director.DeltaSeconds());
}

void FTrailerRecorder::RenderSound()
{
	constexpr int32 Count = SoundRate / racecore::TrailerDirector::FramesPerSecond;
	float Samples[Count];
	const racecore::SoundState State = Director.Sound();
	Synth.Render(Samples, Count, static_cast<float>(SoundRate), State.Rpm, State.Load, State.Squeal, State.Wind);
	for (const float Sample : Samples)
	{
		Gain += (State.Gain - Gain) * 0.002f;
		if (Director.IsWarmUp()) { continue; }
		AppendNumber(Sound, static_cast<uint32>(FMath::RoundToInt32(FMath::Clamp(Sample * Gain, -1.0f, 1.0f) * 32767.0f)), 2);
	}
}

void FTrailerRecorder::OnPicture(int32 Width, int32 Height, const TArray<FColor>& Pixels)
{
	if (!bAwaitingPicture) { return; }
	bAwaitingPicture = false;
	const FString Name = bPreview
		? FString::Printf(TEXT("%02d.jpg"), Director.Shot())
		: FString::Printf(TEXT("%04d.jpg"), Director.Frame());
	if (!FImageUtils::SaveImageByExtension(*(Folder + Name), FImageView(Pixels.GetData(), Width, Height), 95))
	{
		Finish(TEXT("Could not save a picture. Is the disk full?"));
		return;
	}
	if (NumPictures++ % 50 == 0) { UE_LOG(LogTemp, Display, TEXT("Trailer: picture %d, %d x %d"), NumPictures, Width, Height); }
}

void FTrailerRecorder::Finish(const FString& Problem)
{
	if (bFinished) { return; }
	bFinished = true;
	if (Problem.IsEmpty())
	{
		TArray<uint8> Wav;
		const uint32 Size = static_cast<uint32>(Sound.Num());
		AppendTag(Wav, "RIFF"); AppendNumber(Wav, 36 + Size, 4); AppendTag(Wav, "WAVE");
		AppendTag(Wav, "fmt "); AppendNumber(Wav, 16, 4);
		AppendNumber(Wav, 1, 2); AppendNumber(Wav, 1, 2); // uncompressed, one channel
		AppendNumber(Wav, SoundRate, 4); AppendNumber(Wav, SoundRate * 2, 4);
		AppendNumber(Wav, 2, 2); AppendNumber(Wav, 16, 2);
		AppendTag(Wav, "data"); AppendNumber(Wav, Size, 4);
		Wav.Append(Sound);
		if (!FFileHelper::SaveArrayToFile(Wav, *(Folder + TEXT("engine.wav")))) { UE_LOG(LogTemp, Error, TEXT("Trailer: could not save the sound")); }
		UE_LOG(LogTemp, Display, TEXT("Trailer: finished with %d pictures in %s"), NumPictures, *Folder);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("Trailer: %s"), *Problem);
	}
	FPlatformMisc::RequestExit(false);
}
