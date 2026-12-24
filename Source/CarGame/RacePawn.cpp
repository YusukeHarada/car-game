#include "RacePawn.h"

#include "Camera/CameraComponent.h"
#include "EngineSoundComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "RaceCore/TrailerDirector.h"
#include "RaceUnits.h"

ARacePawn::ARacePawn()
{
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	SetRootComponent(Camera);
	EngineSound = CreateDefaultSubobject<UEngineSoundComponent>(TEXT("EngineSound"));
	EngineSound->SetupAttachment(Camera);
}

const APlayerController* ARacePawn::Controls() const
{
	return Cast<APlayerController>(GetController());
}

racecore::CarInput ARacePawn::ReadInput() const
{
	racecore::CarInput Out;
	const APlayerController* PC = Controls();
	if (!PC) { return Out; }

	auto Down = [PC](const FKey& A, const FKey& B) { return PC->IsInputKeyDown(A) || PC->IsInputKeyDown(B); };
	const double Stick = PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
	const double DeadZone = 0.15;
	if (FMath::Abs(Stick) > DeadZone)
	{
		Out.Steer = FMath::Sign(Stick) * (FMath::Abs(Stick) - DeadZone) / (1.0 - DeadZone);
	}
	if (Down(EKeys::A, EKeys::Left) || PC->IsInputKeyDown(EKeys::Gamepad_DPad_Left)) { Out.Steer -= 1.0; }
	if (Down(EKeys::D, EKeys::Right) || PC->IsInputKeyDown(EKeys::Gamepad_DPad_Right)) { Out.Steer += 1.0; }
	Out.Throttle = Down(EKeys::W, EKeys::Up) ? 1.0 : PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis);
	Out.Brake = Down(EKeys::S, EKeys::Down) ? 1.0 : PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis);
	Out.bNitro = Down(EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom);
	return Out;
}

bool ARacePawn::WasStartPressed() const
{
	const APlayerController* PC = Controls();
	return PC && (PC->WasInputKeyJustPressed(EKeys::Enter) || PC->WasInputKeyJustPressed(EKeys::Gamepad_Special_Right)
		|| PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom));
}

bool ARacePawn::WasRestartPressed() const
{
	const APlayerController* PC = Controls();
	return PC && (PC->WasInputKeyJustPressed(EKeys::R) || PC->WasInputKeyJustPressed(EKeys::Gamepad_Special_Left));
}

void ARacePawn::SetView(const racecore::CameraPose& Pose)
{
	SetActorLocationAndRotation(FVector(Pose.X, Pose.Y, Pose.Z) * RaceUnits::CmPerMetre,
		FRotator(FMath::RadiansToDegrees(Pose.Pitch), FMath::RadiansToDegrees(Pose.Yaw), 0.0));
	Camera->SetFieldOfView(static_cast<float>(Pose.Fov));
}

void ARacePawn::UpdateView(const racecore::RaceSim& Sim, const racecore::TrackModel& Track, float DeltaSeconds)
{
	const racecore::CarState& Car = Sim.Player().Car;
	const FVector CarAt = RaceUnits::CarLocation(Car);
	const APlayerController* PC = Controls();
	if (PC && (PC->WasInputKeyJustPressed(EKeys::C) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top)))
	{
		bBumperView = !bBumperView;
	}
	if (!EngineSound->IsPlaying()) { EngineSound->Start(); }

	const racecore::RacePhase Phase = Sim.Phase();
	const bool bDriving = Phase == racecore::RacePhase::Racing;
	const float Throttle = (bDriving || Phase == racecore::RacePhase::Countdown) ? static_cast<float>(ReadInput().Throttle) : 0.0f;
	const float Slide = static_cast<float>(FMath::Clamp(FMath::Abs(Car.Slip()) / 0.5, 0.0, 1.0));
	const float Rpm = Phase == racecore::RacePhase::Countdown ? 0.15f + 0.6f * Throttle : static_cast<float>(Car.Rpm);
	EngineSound->SetState(Rpm, Car.NitroTime > 0 ? 1.0f : Throttle,
		(Car.DriftDir != 0 && !Car.bAirborne) ? Slide : 0.0f, static_cast<float>(FMath::Clamp(Car.Speed / 80.0, 0.0, 1.0)));

	if (Phase == racecore::RacePhase::Title || Phase == racecore::RacePhase::Finished)
	{
		// Slow orbit around the car.
		OrbitTime += DeltaSeconds;
		const double Angle = Car.Yaw + 2.4 + OrbitTime * 0.25;
		const FVector From = CarAt + FVector(FMath::Cos(Angle) * 650.0, FMath::Sin(Angle) * 650.0, 210.0);
		SetActorLocationAndRotation(From, (CarAt + FVector(0, 0, 70) - From).Rotation());
		Camera->SetFieldOfView(70.0f);
		bSnapCamera = true;
		return;
	}

	// Follow the direction of travel more than the nose, so slides are visible.
	const double WantedYaw = Car.Course + Car.Slip() * 0.35;
	const double WantedFov = 78.0 + 14.0 * FMath::Clamp(Car.Speed / 70.0, 0.0, 1.0) + (Car.NitroTime > 0 ? 10.0 : 0.0);
	if (bSnapCamera)
	{
		CameraYaw = WantedYaw;
		CameraHeight = Car.Z;
		CameraFov = WantedFov;
		bSnapCamera = false;
	}
	CameraYaw += racecore::WrapAngle(WantedYaw - CameraYaw) * (1.0 - FMath::Exp(-9.0 * DeltaSeconds));
	CameraHeight += (Car.Z - CameraHeight) * (1.0 - FMath::Exp(-14.0 * DeltaSeconds));
	CameraFov += (WantedFov - CameraFov) * (1.0 - FMath::Exp(-5.0 * DeltaSeconds));

	const FVector Forward(FMath::Cos(CameraYaw), FMath::Sin(CameraYaw), 0.0);
	const double Climb = -(Car.Nx * Forward.X + Car.Ny * Forward.Y) / FMath::Max(Car.Nz, 0.3);
	const double ClimbPitch = FMath::RadiansToDegrees(FMath::Atan(Climb));
	const double YawDegrees = FMath::RadiansToDegrees(CameraYaw);
	Camera->SetFieldOfView(static_cast<float>(CameraFov));
	if (bBumperView)
	{
		const FVector Nose(FMath::Cos(Car.Yaw), FMath::Sin(Car.Yaw), Climb);
		SetActorLocationAndRotation(CarAt + Nose * 225.0 + FVector(0, 0, 75), FRotator(ClimbPitch, YawDegrees, 0.0));
		return;
	}

	const double Behind = 5.6;
	racecore::TrackPosition At = Track.Project(Car.X - Forward.X * Behind, Car.Y - Forward.Y * Behind, Car.Track.S - Behind);
	// Stay inside the barriers.
	const double Limit = At.Frame.HalfWidth - 0.4;
	const double Lateral = FMath::Clamp(At.Lateral, -Limit, Limit);
	FVector From = RaceUnits::FrameLocation(At.Frame, Lateral, 0.0);
	From.Z = (CameraHeight - Climb * Behind + 2.1) * RaceUnits::CmPerMetre;
	SetActorLocationAndRotation(From, FRotator(ClimbPitch - 8.0, YawDegrees, 0.0));
}
