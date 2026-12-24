#include "RaceGameMode.h"

#include "CarActor.h"
#include "CarVisualData.h"
#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "RaceCourse.h"
#include "RaceHUD.h"
#include "RacePawn.h"
#include "TestCourse.h"

namespace
{
// Finds the road by tracing down against the map's collision.
class FTraceGround : public racecore::IGround
{
public:
	explicit FTraceGround(const UWorld* InWorld) : World(InWorld), Params(SCENE_QUERY_STAT(RaceGround), true) {}

	virtual bool Sample(double X, double Y, double NearZ, racecore::GroundHit& Out) const override
	{
		// Only look close to the car, so bridges above or below are ignored.
		const FVector Top(X * 100.0, Y * 100.0, (NearZ + 2.0) * 100.0);
		const FVector Bottom(Top.X, Top.Y, (NearZ - 10.0) * 100.0);
		FHitResult Hit;
		if (!World.IsValid() || !World->LineTraceSingleByChannel(Hit, Top, Bottom, ECC_WorldStatic, Params)
			|| Hit.bStartPenetrating || Hit.ImpactNormal.Z < 0.5)
		{
			return false;
		}
		Out.Z = Hit.ImpactPoint.Z / 100.0;
		Out.Nx = Hit.ImpactNormal.X;
		Out.Ny = Hit.ImpactNormal.Y;
		Out.Nz = Hit.ImpactNormal.Z;
		return true;
	}

private:
	TWeakObjectPtr<const UWorld> World;
	FCollisionQueryParams Params;
};
}

ARaceGameMode::ARaceGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = ARacePawn::StaticClass();
	HUDClass = ARaceHUD::StaticClass();
}

void ARaceGameMode::BeginPlay()
{
	Super::BeginPlay();
	UWorld* World = GetWorld();

	const ARaceCourse* Course = nullptr;
	for (TActorIterator<ARaceCourse> It(World); It; ++It)
	{
		Course = *It;
		break;
	}

	std::vector<racecore::ControlPoint> Points;
	if (Course)
	{
		Points = Course->BuildControlPoints();
		if (Points.empty()) { Notice = TEXT("RaceCourse needs 3+ points and 300 m or more. Using the test course."); }
	}
	int32 Laps = 3;
	if (!Points.empty())
	{
		Track = MakeUnique<racecore::TrackModel>(Points);
		Ground = MakeUnique<FTraceGround>(World);
		Laps = Course->Laps;

		// Warn early when the road has no collision under the spline.
		int32 Missed = 0;
		const int32 Checks = 100;
		for (int32 I = 0; I < Checks; ++I)
		{
			const racecore::TrackSample At = Track->At(Track->Length() * I / Checks);
			racecore::GroundHit Hit;
			if (!Ground->Sample(At.X, At.Y, At.Z, Hit)) { ++Missed; }
		}
		if (Missed > 0)
		{
			Notice = FString::Printf(TEXT("No road collision found under %d%% of the RaceCourse spline."), Missed);
			UE_LOG(LogTemp, Warning, TEXT("%s"), *Notice);
		}
	}
	else
	{
		Track = MakeUnique<racecore::TrackModel>(racecore::TrackModel::MakeTestCourse());
		World->SpawnActor<ATestCourse>()->Build(*Track);
	}
	Sim = MakeUnique<racecore::RaceSim>(*Track, Ground.Get(), Laps);

	for (int32 I = 0; I < racecore::RaceSim::NumRacers; ++I)
	{
		const bool bPlayer = I == racecore::RaceSim::PlayerIndex;
		const UCarVisualData* Visual = nullptr;
		if (Course)
		{
			Visual = Course->PlayerCar;
			if (!bPlayer && Course->RivalCars.Num() > 0) { Visual = Course->RivalCars[I % Course->RivalCars.Num()]; }
		}
		// Red is reserved for the player.
		const FLinearColor Tint = bPlayer ? FLinearColor(0.8f, 0.02f, 0.02f)
			: FLinearColor::MakeFromHSV8(static_cast<uint8>(25 + I * 19), 200, 200);
		ACarActor* Car = World->SpawnActor<ACarActor>();
		Car->Setup(Visual, Tint);
		Car->Show(Sim->Racers()[I].Car, 0.0f);
		Cars.Add(Car);
	}
}

void ARaceGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Sim) { return; }

	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	ARacePawn* Pawn = PC ? Cast<ARacePawn>(PC->GetPawn()) : nullptr;
	racecore::CarInput Input;
	if (Pawn)
	{
		Input = Pawn->ReadInput();
		const racecore::RacePhase Phase = Sim->Phase();
		const bool bWaiting = Phase == racecore::RacePhase::Title || Phase == racecore::RacePhase::Finished;
		if ((bWaiting && Pawn->WasStartPressed()) || (!bWaiting && Pawn->WasRestartPressed())) { Sim->StartRace(); }
	}
	Sim->Advance(DeltaSeconds, Input);

	for (int32 I = 0; I < Cars.Num(); ++I) { Cars[I]->Show(Sim->Racers()[I].Car, DeltaSeconds); }
	if (Pawn) { Pawn->UpdateView(*Sim, *Track, DeltaSeconds); }
}
