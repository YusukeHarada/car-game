// Plays the trailer: picks moments of an automatically driven race and places
// the camera. Works frame by frame, so it does not depend on rendering speed.
#pragma once

#include "RaceSim.h"

namespace racecore
{
struct CameraPose
{
	double X = 0, Y = 0, Z = 0;
	double Yaw = 0, Pitch = 0; // radians, positive pitch looks up
	double Fov = 60;           // horizontal, degrees
};

struct SoundState
{
	float Rpm = 0, Load = 0, Squeal = 0, Wind = 0; // see EngineSynth
	float Gain = 0;
};

class TrailerDirector
{
public:
	static constexpr int FramesPerSecond = 30;
	static constexpr int NumFrames = 900;
	static constexpr int WarmUpFrames = 16; // shown before every shot, not part of the film

	TrailerDirector(RaceSim& InSim, const TrackModel& InTrack);

	// Moves on by one frame. False once the film is over.
	bool Next();

	bool IsWarmUp() const { return WarmUpLeft > 0; }
	int Frame() const { return FilmFrame; } // 0..NumFrames-1
	int Shot() const { return ShotIndex; }
	const char* ShotName() const;
	bool IsMiddleOfShot() const;
	static int NumShots();

	// True when the player's own camera and the race display should be shown.
	bool UsesGameView() const;
	bool FollowsPlayer() const; // the camera is aimed at the player's car
	const CameraPose& Camera() const { return Pose; }
	SoundState Sound() const;
	double DeltaSeconds() const; // race time that passes in one frame

private:
	void BeginShot();
	void PlaceCamera(double Alpha, bool bSnap);

	RaceSim& Sim;
	const TrackModel& Track;
	CameraPose Pose;
	int ShotIndex = -1;
	int FilmFrame = -1;
	int WarmUpLeft = 0;
	double FollowYaw = 0;
};
}
