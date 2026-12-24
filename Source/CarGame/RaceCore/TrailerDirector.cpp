#include "TrailerDirector.h"

#include "DemoDriver.h"

#include <algorithm>
#include <cmath>

namespace racecore
{
namespace
{
enum class StartAt { Clock, Distance }; // seconds since the countdown began, or metres driven by the player
enum class Mount { Course, Car, Game };

struct Offset { double Along, Right, Up; };

struct TrailerShot
{
	const char* Name;
	double Bar; // when it begins, in bars of the music
	StartAt By;
	double Start; // where the warm-up begins
	double Rate;  // below 1 is slow motion
	float Gain;
	Mount On;     // Course: distance along the track. Car: relative to the direction of travel.
	Offset From, To;
	bool bLookAtPlayer;
	Offset Look;   // offset from the player, or a place on the course
	double Fov;
};

constexpr double FramesPerBar = 56.25; // 128 beats per minute

const TrailerShot Shots[] = {
	{ "coast",   0,    StartAt::Clock,    0,     1.0, 0.0f, Mount::Course, { 60, 45, 34 }, { 95, 38, 28 }, false, { 260, 0, 0 }, 75 },
	{ "grid",    1,    StartAt::Clock,    0,     1.0, 0.3f, Mount::Car, { 6.5, -4.5, 1.6 }, { 5.0, -2.5, 0.8 }, true, { 0, 0, 0.7 }, 60 },
	{ "count",   2,    StartAt::Clock,    0.58,  1.0, 0.6f, Mount::Course, { 5, -1, 0.7 }, { 3, -1, 0.7 }, false, { -30, 0, 1.0 }, 60 },
	{ "launch",  3,    StartAt::Clock,    2.47,  1.0, 0.8f, Mount::Course, { 3, -5.5, 0.8 }, { 13, -5.7, 1.3 }, false, { -30, 1, 0.8 }, 65 },
	{ "chase",   4,    StartAt::Distance, 680,   1.0, 1.0f, Mount::Car, { -6.5, 1.5, 1.7 }, { -5.5, 2.5, 1.3 }, true, { 3, 0, 0.6 }, 75 },
	{ "nose",    5,    StartAt::Distance, 5800,  1.0, 0.8f, Mount::Car, { 7.0, -2.0, 1.0 }, { 5.5, -3.0, 0.8 }, true, { 0, 0, 0.6 }, 65 },
	{ "side",    6,    StartAt::Distance, 1052,  1.0, 0.9f, Mount::Car, { 1.0, 6.0, 1.0 }, { 4.5, 4.5, 1.0 }, true, { 0, 0, 0.6 }, 65 },
	{ "pack",    7,    StartAt::Distance, 1170,  1.0, 1.0f, Mount::Car, { -14, -2.5, 5.5 }, { -11, 2.0, 4.5 }, true, { 10, 0, 0.6 }, 70 },
	{ "nitro",   8,    StartAt::Distance, 1458,  1.0, 1.0f, Mount::Car, { -5.5, 1.5, 2.5 }, { -6.5, 0.5, 2.2 }, true, { 4, 0, 0.6 }, 80 },
	{ "play",    9.5,  StartAt::Distance, 1570,  1.0, 0.9f, Mount::Game, {}, {}, true, {}, 0 },
	{ "lead",    11,   StartAt::Distance, 2125,  1.0, 1.0f, Mount::Car, { 7.5, 1.5, 0.8 }, { 5.5, -2.0, 0.7 }, true, { 0, 0, 0.7 }, 75 },
	{ "slide",   12,   StartAt::Distance, 2696,  0.5, 0.8f, Mount::Course, { 2771, 1, 1.0 }, { 2771, 1, 1.0 }, true, { 0, 0, 0.6 }, 40 },
	{ "finish",  13,   StartAt::Distance, 10085, 1.0, 0.9f, Mount::Course, { 24, 4, 1.4 }, { 24, 4, 1.4 }, true, { 0, 0, 0.9 }, 45 },
	{ "title",   14.2, StartAt::Distance, 3560,  0.3, 0.4f, Mount::Car, { 5.5, -3.5, 1.1 }, { 6.5, -1.0, 1.3 }, true, { 0, 0, 1.2 }, 65 },
};
constexpr int ShotCount = static_cast<int>(sizeof(Shots) / sizeof(Shots[0]));

int FirstFrame(int Shot)
{
	return Shot < ShotCount ? static_cast<int>(std::lround(Shots[Shot].Bar * FramesPerBar)) : TrailerDirector::NumFrames;
}

Offset Mix(const Offset& A, const Offset& B, double T)
{
	return { Lerp(A.Along, B.Along, T), Lerp(A.Right, B.Right, T), Lerp(A.Up, B.Up, T) };
}
}

TrailerDirector::TrailerDirector(RaceSim& InSim, const TrackModel& InTrack)
	: Sim(InSim), Track(InTrack)
{
}

int TrailerDirector::NumShots() { return ShotCount; }
const char* TrailerDirector::ShotName() const { return Shots[ShotIndex].Name; }
bool TrailerDirector::UsesGameView() const { return Shots[ShotIndex].On == Mount::Game; }
bool TrailerDirector::FollowsPlayer() const { return Shots[ShotIndex].bLookAtPlayer; }
double TrailerDirector::DeltaSeconds() const { return Shots[ShotIndex].Rate / FramesPerSecond; }

bool TrailerDirector::IsMiddleOfShot() const
{
	return !IsWarmUp() && FilmFrame == (FirstFrame(ShotIndex) + FirstFrame(ShotIndex + 1)) / 2;
}

void TrailerDirector::BeginShot()
{
	// Replay the race up to the moment the shot needs.
	const TrailerShot& S = Shots[ShotIndex];
	const double Tick = 1.0 / 60;
	Sim.StartRace();
	for (double Time = 0; Time < 400; Time += Tick)
	{
		if ((S.By == StartAt::Clock ? Time : Sim.Player().Distance) >= S.Start - 1e-6) { break; }
		Sim.Advance(Tick, DriveDemo(Track, Sim.Player().Car));
	}
	WarmUpLeft = WarmUpFrames;
	PlaceCamera(0, true);
}

bool TrailerDirector::Next()
{
	if (WarmUpLeft > 0) { --WarmUpLeft; }
	if (WarmUpLeft == 0)
	{
		if (FilmFrame + 1 >= NumFrames) { return false; }
		if (FilmFrame + 1 == FirstFrame(ShotIndex + 1) && (ShotIndex < 0 || FilmFrame >= FirstFrame(ShotIndex)))
		{
			++ShotIndex;
			BeginShot();
			return true;
		}
		++FilmFrame;
	}
	for (int I = 0; I < 2; ++I) { Sim.Advance(DeltaSeconds() / 2, DriveDemo(Track, Sim.Player().Car)); }
	const int First = FirstFrame(ShotIndex);
	const double Length = FirstFrame(ShotIndex + 1) - First;
	PlaceCamera(IsWarmUp() ? 0.0 : (FilmFrame - First) / Length, false);
	return true;
}

void TrailerDirector::PlaceCamera(double Alpha, bool bSnap)
{
	const TrailerShot& S = Shots[ShotIndex];
	const CarState& Car = Sim.Player().Car;
	if (bSnap) { FollowYaw = Car.Course; }
	FollowYaw += WrapAngle(Car.Course - FollowYaw) * (1 - std::exp(-7 * DeltaSeconds()));
	if (S.On == Mount::Game) { return; }

	struct Place { double X, Y, Z; };
	auto OnCourse = [this](const Offset& P)
	{
		const TrackSample At = Track.At(Track.WrapS(P.Along));
		return Place{ At.X - std::sin(At.Yaw) * P.Right, At.Y + std::cos(At.Yaw) * P.Right, At.Z + P.Up };
	};
	auto ByCar = [this, &Car](const Offset& P)
	{
		const double Fx = std::cos(FollowYaw), Fy = std::sin(FollowYaw);
		const double Dx = Fx * P.Along - Fy * P.Right, Dy = Fy * P.Along + Fx * P.Right;
		// Follow the slope of the road.
		const double Rise = -(Car.Nx * Dx + Car.Ny * Dy) / std::max(Car.Nz, 0.3);
		Place Out{ Car.X + Dx, Car.Y + Dy, Car.Z + Rise + P.Up };
		// Stay inside the barriers.
		const TrackPosition At = Track.Project(Out.X, Out.Y, Car.Track.S + P.Along);
		const double Limit = At.Frame.HalfWidth - 0.7;
		const double Excess = At.Lateral - Clamp(At.Lateral, -Limit, Limit);
		Out.X += std::sin(At.Frame.Yaw) * Excess;
		Out.Y -= std::cos(At.Frame.Yaw) * Excess;
		return Out;
	};

	const Offset Spot = Mix(S.From, S.To, Alpha);
	const Place Eye = S.On == Mount::Car ? ByCar(Spot) : OnCourse(Spot);
	const Place Aim = S.bLookAtPlayer ? ByCar(S.Look) : OnCourse(S.Look);
	Pose.X = Eye.X;
	Pose.Y = Eye.Y;
	Pose.Z = Eye.Z;
	Pose.Yaw = std::atan2(Aim.Y - Eye.Y, Aim.X - Eye.X);
	Pose.Pitch = std::atan2(Aim.Z - Eye.Z, std::hypot(Aim.X - Eye.X, Aim.Y - Eye.Y));
	Pose.Fov = S.Fov;
}

SoundState TrailerDirector::Sound() const
{
	const CarState& Car = Sim.Player().Car;
	const bool bWaiting = Sim.Phase() == RacePhase::Countdown;
	SoundState Out;
	Out.Rpm = static_cast<float>(bWaiting ? 0.35 + 0.3 * std::fabs(std::sin(Sim.Countdown() * 5.5)) : Car.Rpm);
	Out.Load = Car.NitroTime > 0 ? 1.0f : 0.7f;
	Out.Squeal = static_cast<float>(Car.DriftDir != 0 && !Car.bAirborne ? Clamp(std::fabs(Car.Slip()) / 0.5, 0, 1) : 0.0);
	Out.Wind = static_cast<float>(Clamp(Car.Speed / 80, 0, 1));
	Out.Gain = Shots[ShotIndex].Gain;
	return Out;
}
}
