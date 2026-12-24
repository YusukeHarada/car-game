// Conversions between RaceCore (metres, radians) and Unreal (cm, degrees).
#pragma once

#include "CoreMinimal.h"
#include "RaceCore/CarSim.h"

namespace RaceUnits
{
constexpr double CmPerMetre = 100.0;

inline FVector CarLocation(const racecore::CarState& Car)
{
	return FVector(Car.X, Car.Y, Car.Z) * CmPerMetre;
}

inline FVector FrameLocation(const racecore::TrackSample& Frame, double Lateral, double Height)
{
	return FVector(Frame.X - FMath::Sin(Frame.Yaw) * Lateral, Frame.Y + FMath::Cos(Frame.Yaw) * Lateral,
		Frame.Z + Height) * CmPerMetre;
}
}
