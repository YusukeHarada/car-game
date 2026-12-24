// Runs without Unreal: cmake -S Tests -B build && cmake --build build && ctest --test-dir build
#include "CourseMesh.h"
#include "DemoDriver.h"
#include "EngineSynth.h"
#include "RaceSim.h"
#include "TrailerDirector.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace racecore;

static int Failures = 0;
#define EXPECT(Cond) do { if (!(Cond)) { if (++Failures < 30) { std::printf("FAIL line %d: %s\n", __LINE__, #Cond); } } } while (0)

static const int Me = RaceSim::PlayerIndex;

static void TestTrack(const TrackModel& T)
{
	double MinRadius = 1e9, MaxSlope = 0, Closest = 1e9;
	const std::vector<TrackSample>& D = T.Samples();
	for (size_t I = 0; I < D.size(); ++I)
	{
		MinRadius = std::min(MinRadius, 1.0 / std::max(1e-9, std::fabs(D[I].Curvature)));
		MaxSlope = std::max(MaxSlope, std::fabs(D[I].Slope));
		for (size_t J = I + 1; J < D.size(); ++J)
		{
			double Along = static_cast<double>(J - I) * T.Spacing();
			Along = std::min(Along, T.Length() - Along);
			if (Along > 200) { Closest = std::min(Closest, std::hypot(D[I].X - D[J].X, D[I].Y - D[J].Y)); }
		}
	}
	std::printf("track: %.0f m, min radius %.0f m, max slope %.3f, nearest legs %.0f m\n", T.Length(), MinRadius, MaxSlope, Closest);
	EXPECT(T.Length() > 2500 && T.Length() < 4500);
	EXPECT(MinRadius > 45);
	EXPECT(MaxSlope < 0.12);
	EXPECT(Closest > 90);
	for (double S = 0; S < T.Length(); S += 37.3)
	{
		CarState C;
		PlaceCar(T, nullptr, S, 4.0, C);
		EXPECT(std::fabs(C.Track.S - S) < 1.0);
		EXPECT(std::fabs(C.Track.Lateral - 4.0) < 0.1);
	}
}

static void TestTerrainBelowRoad(const TrackModel& T)
{
	const double Cell = 20; // the grid the test course renders
	double MinClear = 1e9;
	for (double S = 0; S < T.Length(); S += 6)
	{
		const TrackSample P = T.At(S);
		for (double L = -P.HalfWidth - 1; L <= P.HalfWidth + 1; L += 3)
		{
			const double X0 = std::floor((P.X - std::sin(P.Yaw) * L) / Cell) * Cell;
			const double Y0 = std::floor((P.Y + std::cos(P.Yaw) * L) / Cell) * Cell;
			for (int K = 0; K < 4; ++K)
			{
				MinClear = std::min(MinClear, P.Z - T.TerrainHeight(X0 + Cell * (K & 1), Y0 + Cell * (K >> 1)));
			}
		}
	}
	std::printf("terrain: min clearance under road %.2f m\n", MinClear);
	EXPECT(MinClear > 0.3);
}

static TrackModel MakeCircle(double Radius, double HalfWidth)
{
	std::vector<ControlPoint> P;
	for (int I = 0; I < 24; ++I)
	{
		const double A = 2 * kPi * I / 24;
		P.push_back({Radius * std::cos(A), Radius * std::sin(A), 5, HalfWidth});
	}
	return TrackModel(P);
}

static void TestDrift()
{
	const TrackModel T = MakeCircle(400, 300);
	const double Dt = 1.0 / 120;
	const CarSpec Spec;
	CarInput In;
	CarState Grip;
	PlaceCar(T, nullptr, 0, 0, Grip);
	Grip.Speed = 58;
	CarState Slide = Grip;

	In.Throttle = 1; In.Steer = 1;
	double GripTurn = 0, SlideTurn = 0;
	for (int I = 0; I < 240; ++I)
	{
		const double Before = Grip.Course;
		StepCar(T, nullptr, Spec, In, 1, 0, Grip, Dt);
		GripTurn += WrapAngle(Grip.Course - Before);
	}
	EXPECT(Grip.DriftDir == 0);
	for (int I = 0; I < 240; ++I)
	{
		In.Throttle = I < 36 ? 0.0 : 1.0; // lift briefly, then power through
		const double Before = Slide.Course;
		StepCar(T, nullptr, Spec, In, 1, 0, Slide, Dt);
		SlideTurn += WrapAngle(Slide.Course - Before);
	}
	std::printf("2 s from 58 m/s: grip %.0f deg (exit %.0f m/s), drift %.0f deg (exit %.0f m/s), nitro %.2f\n",
		GripTurn * 57.3, Grip.Speed, SlideTurn * 57.3, Slide.Speed, Slide.NitroGauge);
	EXPECT(Slide.DriftDir == 1);
	EXPECT(Slide.Slip() > 0.4);
	EXPECT(SlideTurn > GripTurn * 1.25);
	EXPECT(Slide.Speed > 48);
	EXPECT(Slide.NitroGauge > 0.3);

	In.Throttle = 1; In.Steer = -0.6; // counter-steer recovers
	int Ticks = 0;
	while (Slide.DriftDir != 0 && Ticks < 240) { StepCar(T, nullptr, Spec, In, 1, 0, Slide, Dt); ++Ticks; }
	std::printf("counter-steer recovery %.2f s\n", Ticks * Dt);
	EXPECT(Ticks < 120);
}

static void TestNitroAndTopSpeed()
{
	const TrackModel T = MakeCircle(3000, 60);
	const CarSpec Spec;
	CarInput In;
	In.Throttle = 1;
	CarState C;
	PlaceCar(T, nullptr, 0, 0, C);
	double To100 = 0;
	for (int I = 0; I < 120 * 15; ++I)
	{
		In.Steer = Clamp(WrapAngle(C.Track.Frame.Yaw - C.Course) * 6 - C.Track.Lateral * 0.02, -1, 1);
		StepCar(T, nullptr, Spec, In, 1, 0, C, 1.0 / 120);
		if (To100 == 0 && C.Speed > 27.8) { To100 = I / 120.0; }
	}
	const double Cruise = C.Speed;
	C.NitroGauge = 2.5;
	In.bNitro = true;
	double Peak = 0;
	for (int I = 0; I < 120 * 4; ++I) { StepCar(T, nullptr, Spec, In, 1, 0, C, 1.0 / 120); Peak = std::max(Peak, C.Speed); }
	std::printf("0-100 in %.1f s, cruise %.0f km/h, nitro peak %.0f km/h\n", To100, Cruise * 3.6, Peak * 3.6);
	EXPECT(Cruise > 65 && Cruise <= 70);
	EXPECT(Peak > Cruise + 5);
	EXPECT(std::fabs(C.NitroGauge - 1.5) < 1e-6); // holding the button burned exactly one tank
}

static void TestWalls(const TrackModel& T)
{
	for (int Angle = -180; Angle < 180; Angle += 15) // throw the car at the walls, never get stuck
	{
		CarState C;
		PlaceCar(T, nullptr, 300, 6, C);
		C.Yaw = C.Course = WrapAngle(C.Yaw + Angle / 57.3);
		C.Speed = 50;
		CarInput In;
		In.Throttle = 1;
		for (int I = 0; I < 120 * 8; ++I)
		{
			StepCar(T, nullptr, CarSpec(), In, 1, 0, C, 1.0 / 120);
			EXPECT(std::fabs(C.Track.Lateral) <= C.Track.Frame.HalfWidth);
		}
		EXPECT(std::isfinite(C.X) && C.Speed > 10);
	}
}

// Stand-in for a map's collision mesh: flat facets several metres long, offset
// from the spline the way a hand-placed spline would be.
class FacetGround : public IGround
{
public:
	explicit FacetGround(const TrackModel& InTrack) : T(InTrack) {}
	bool Sample(double X, double Y, double NearZ, GroundHit& Out) const override
	{
		size_t Best = 0;
		double BestD2 = 1e30;
		const std::vector<TrackSample>& D = T.Samples();
		for (size_t I = 0; I < D.size(); I += 3)
		{
			const double D2 = (D[I].X - X) * (D[I].X - X) + (D[I].Y - Y) * (D[I].Y - Y);
			if (D2 < BestD2) { BestD2 = D2; Best = I; }
		}
		const TrackSample& A = D[Best];
		const double Ahead = (X - A.X) * std::cos(A.Yaw) + (Y - A.Y) * std::sin(A.Yaw);
		const size_t Other = (Best + D.size() + (Ahead > 0 ? 3 : -3)) % D.size();
		const double Run = (Ahead > 0 ? 3 : -3) * T.Spacing();
		const double Grade = (D[Other].Z - A.Z) / Run;
		Out.Z = A.Z + Grade * Ahead + 0.8;
		const double Size = std::sqrt(1 + Grade * Grade);
		Out.Nx = -Grade * std::cos(A.Yaw) / Size;
		Out.Ny = -Grade * std::sin(A.Yaw) / Size;
		Out.Nz = 1 / Size;
		return Out.Z < NearZ + 3.0;
	}

private:
	const TrackModel& T;
};

static double TestRace(const TrackModel& T, const IGround* Ground, double FrameTime)
{
	RaceSim Sim(T, Ground, 3);
	Sim.bAutoPlayer = true;
	EXPECT(Sim.Phase() == RacePhase::Title);
	Sim.StartRace();
	EXPECT(Sim.RankOf(Me) == RaceSim::NumRacers);
	double Time = 0, AirTime = 0, WallTime = 0, MinSpeed = 1e9;
	while (Time < 400 && Sim.Phase() != RacePhase::Finished)
	{
		Sim.Advance(FrameTime, CarInput());
		Time += FrameTime;
		if (Sim.Player().Car.bAirborne) { AirTime += FrameTime; }
		for (const Racer& R : Sim.Racers())
		{
			EXPECT(std::isfinite(R.Car.X) && std::isfinite(R.Car.Speed));
			if (R.Car.WallTimer > 0) { WallTime += FrameTime; }
			if (Sim.RaceTime() > 10 && !R.bFinished) { MinSpeed = std::min(MinSpeed, R.Car.Speed); }
		}
	}
	EXPECT(Sim.Phase() == RacePhase::Finished);
	const double Finish = Sim.Player().FinishTime;
	std::printf("race @%.0f fps%s: grip-only player P%d in %.1f s (best lap %.1f), airborne %.1f s, wall %.1f car-s, min speed %.0f m/s\n",
		1 / FrameTime, Ground ? " on mesh" : "", Sim.RankOf(Me), Finish, Sim.Player().BestLap, AirTime, WallTime, MinSpeed);
	EXPECT(AirTime < Finish * 0.1);
	EXPECT(MinSpeed > 12);
	for (int I = 0; I < 300; ++I) { Sim.Advance(0.1, CarInput()); }
	double Low = 1e9, High = 0;
	bool Seen[RaceSim::NumRacers] = {};
	for (int I = 0; I < RaceSim::NumRacers; ++I)
	{
		const Racer& R = Sim.Racers()[I];
		EXPECT(R.bFinished);
		Low = std::min(Low, R.FinishTime); High = std::max(High, R.FinishTime);
		Seen[Sim.RankOf(I) - 1] = true;
	}
	for (bool bSeen : Seen) { EXPECT(bSeen); }
	std::printf("  field finishes between %.1f and %.1f s\n", Low, High);
	return Finish;
}

// Playing the way the game intends must pay off.
static void TestDriftingWins(const TrackModel& T)
{
	RaceSim Sim(T, nullptr, 3);
	Sim.StartRace();
	int Drifts = 0, LastDir = 0;
	double DriftTime = 0, WallTime = 0;
	for (int I = 0; I < 60 * 400 && Sim.Phase() != RacePhase::Finished; ++I)
	{
		const CarState& C = Sim.Player().Car;
		Sim.Advance(1.0 / 60, DriveDemo(T, C));
		if (C.DriftDir != 0 && LastDir == 0) { ++Drifts; }
		LastDir = C.DriftDir;
		DriftTime += C.DriftDir != 0 ? 1.0 / 60 : 0;
		WallTime += C.WallTimer > 0 ? 1.0 / 60 : 0;
	}
	std::printf("drifting player P%d in %.1f s (best lap %.1f), %d drifts, %.1f s sliding, wall %.1f s\n", Sim.RankOf(Me),
		Sim.Player().FinishTime, Sim.Player().BestLap, Drifts, DriftTime, WallTime);
	EXPECT(Sim.Player().bFinished);
	EXPECT(Sim.RankOf(Me) <= 3);
}

static void TestReverseDoesNotCountLap(const TrackModel& T)
{
	RaceSim Sim(T, nullptr, 3);
	Sim.StartRace();
	CarState& C = Sim.Racers()[Me].Car;
	C.Yaw = C.Course = WrapAngle(C.Yaw + kPi);
	CarInput In;
	In.Throttle = 1;
	bool bWrongWay = false;
	for (int I = 0; I < 60 * 12; ++I)
	{
		In.Steer = Clamp(WrapAngle(C.Track.Frame.Yaw + kPi - C.Course) * 5, -1, 1);
		Sim.Advance(1.0 / 60, In);
		bWrongWay = bWrongWay || Sim.IsWrongWay(Me);
	}
	EXPECT(bWrongWay);
	EXPECT(Sim.Player().Distance < -200);
	EXPECT(Sim.Player().LapsDone == 0);
}

static void TestSynth()
{
	EngineSynth Synth;
	std::vector<float> Buffer(48000);
	Synth.Render(Buffer.data(), 48000, 48000, 1, 1, 1, 1);
	float Peak = 0;
	for (float V : Buffer) { EXPECT(std::isfinite(V)); Peak = std::max(Peak, std::fabs(V)); }
	EXPECT(Peak > 0.1f && Peak < 0.9f);
}

static void TestCourseMesh(const TrackModel& T)
{
	const CourseMesh M = CourseMesh::Build(T);
	size_t Total = 0;
	auto Clearance = [&T](double X, double Y)
	{
		double Best = 1e9;
		for (const TrackSample& P : T.Samples()) { Best = std::min(Best, std::hypot(P.X - X, P.Y - Y) - P.HalfWidth); }
		return Best;
	};
	for (int S = 0; S < static_cast<int>(Surface::Count); ++S)
	{
		const MeshPart& Part = M.Parts[S];
		EXPECT(!Part.Triangles.empty() && Part.Triangles.size() % 3 == 0);
		Total += Part.Triangles.size() / 3;
		for (const MeshVertex& V : Part.Vertices)
		{
			EXPECT(std::fabs(std::sqrt(V.Nx * V.Nx + V.Ny * V.Ny + V.Nz * V.Nz) - 1) < 1e-3);
			EXPECT(std::fabs(std::sqrt(V.Tx * V.Tx + V.Ty * V.Ty + V.Tz * V.Tz) - 1) < 1e-3);
			EXPECT(std::isfinite(V.U) && std::isfinite(V.V) && V.Rock >= 0 && V.Rock <= 1 && V.Sand >= 0 && V.Sand <= 1);
		}
		int Backwards = 0;
		for (size_t I = 0; I < Part.Triangles.size(); I += 3)
		{
			for (int K = 0; K < 3; ++K) { EXPECT(Part.Triangles[I + K] >= 0 && Part.Triangles[I + K] < static_cast<int>(Part.Vertices.size())); }
			const MeshVertex& A = Part.Vertices[Part.Triangles[I]];
			const MeshVertex& B = Part.Vertices[Part.Triangles[I + 1]];
			const MeshVertex& C = Part.Vertices[Part.Triangles[I + 2]];
			const double Ux = B.X - A.X, Uy = B.Y - A.Y, Uz = B.Z - A.Z, Vx = C.X - A.X, Vy = C.Y - A.Y, Vz = C.Z - A.Z;
			// Unreal's visible side is opposite to the numeric cross product.
			if ((Uy * Vz - Uz * Vy) * A.Nx + (Uz * Vx - Ux * Vz) * A.Ny + (Ux * Vy - Uy * Vx) * A.Nz > 1e-4) { ++Backwards; }
		}
		EXPECT(Backwards == 0);
	}
	for (const Surface S : { Surface::Foliage, Surface::FacadeA, Surface::FacadeB })
	{
		for (const MeshVertex& V : M.Part(S).Vertices) { EXPECT(Clearance(V.X, V.Y) > 4.0); }
	}
	for (const RockPlacement& R : M.Rocks) { EXPECT(Clearance(R.X, R.Y) - R.Size > 4.0); }
	std::printf("course mesh: %zu triangles, %zu trees, %zu rocks\n", Total, M.Part(Surface::Foliage).Triangles.size() / 24, M.Rocks.size());
	EXPECT(Total < 150000);
	EXPECT(M.Rocks.size() > 20);
}

// True when the straight line from A to B passes through a triangle.
static bool Blocks(const MeshPart& Part, size_t First, const double (&A)[3], const double (&B)[3])
{
	double P[3][3];
	for (int K = 0; K < 3; ++K)
	{
		const MeshVertex& V = Part.Vertices[Part.Triangles[First + K]];
		P[K][0] = V.X; P[K][1] = V.Y; P[K][2] = V.Z;
	}
	double D[3], E[3], F[3], O[3];
	for (int K = 0; K < 3; ++K) { D[K] = B[K] - A[K]; E[K] = P[1][K] - P[0][K]; F[K] = P[2][K] - P[0][K]; O[K] = A[K] - P[0][K]; }
	auto Cross = [](const double (&U)[3], const double (&V)[3], double (&Out)[3])
	{
		for (int K = 0; K < 3; ++K) { Out[K] = U[(K + 1) % 3] * V[(K + 2) % 3] - U[(K + 2) % 3] * V[(K + 1) % 3]; }
	};
	auto Dot = [](const double (&U)[3], const double (&V)[3]) { return U[0] * V[0] + U[1] * V[1] + U[2] * V[2]; };
	double Pv[3], Qv[3];
	Cross(D, F, Pv);
	const double Det = Dot(E, Pv);
	if (std::fabs(Det) < 1e-9) { return false; }
	Cross(O, E, Qv);
	const double U = Dot(O, Pv) / Det, V = Dot(D, Qv) / Det, T = Dot(F, Qv) / Det;
	return U >= 0 && V >= 0 && U + V <= 1 && T > 0 && T < 1;
}

static void TestTrailer(const TrackModel& T)
{
	RaceSim Sim(T, nullptr, 3);
	TrailerDirector Film(Sim, T);
	const CourseMesh Scenery = CourseMesh::Build(T);
	int Frames = 0, WarmUps = 0, Middles = 0, Hidden = 0, OffScreen = 0;
	double Nearest = 1e9, Lowest = 1e9, FinishedAt = 0;
	while (Film.Next())
	{
		EXPECT(Frames + WarmUps < 3000);
		if (Film.IsWarmUp()) { ++WarmUps; continue; }
		EXPECT(Film.Frame() == Frames);
		++Frames;
		Middles += Film.IsMiddleOfShot();
		const SoundState Sound = Film.Sound();
		EXPECT(Sound.Rpm >= 0 && Sound.Rpm <= 1 && Sound.Gain >= 0 && Sound.Gain <= 1);
		if (Sim.Player().bFinished && FinishedAt == 0) { FinishedAt = Film.Frame(); EXPECT(Sim.RankOf(Me) == 1); }
		if (Film.UsesGameView()) { continue; }

		const CameraPose& C = Film.Camera();
		EXPECT(std::isfinite(C.X + C.Y + C.Z + C.Yaw + C.Pitch));
		Lowest = std::min(Lowest, C.Z - T.TerrainHeight(C.X, C.Y));
		for (const Racer& R : Sim.Racers())
		{
			if (C.Z - R.Car.Z > 1.8) { continue; } // passes over the roof
			Nearest = std::min(Nearest, std::hypot(R.Car.X - C.X, R.Car.Y - C.Y));
		}
		if (!Film.FollowsPlayer()) { continue; }
		const CarState& Car = Sim.Player().Car;
		const double Bearing = WrapAngle(std::atan2(Car.Y - C.Y, Car.X - C.X) - C.Yaw);
		if (std::fabs(Bearing) > C.Fov * 0.45 * kPi / 180) { ++OffScreen; }
		if (Film.Frame() % 6) { continue; }
		const double Eye[3] = { C.X, C.Y, C.Z }, Roof[3] = { Car.X, Car.Y, Car.Z + 0.9 };
		bool bHidden = false;
		for (int S = 0; S < static_cast<int>(Surface::Sky); ++S)
		{
			const MeshPart& Part = Scenery.Parts[S];
			for (size_t I = 0; I < Part.Triangles.size() && !bHidden; I += 3) { bHidden = Blocks(Part, I, Eye, Roof); }
		}
		Hidden += bHidden;
	}
	std::printf("trailer: %d frames in %d shots, nearest car %.1f m, finish at %.1f s\n", Frames, Film.NumShots(), Nearest, FinishedAt / 30);
	EXPECT(Frames == TrailerDirector::NumFrames);
	EXPECT(Middles == Film.NumShots());
	EXPECT(WarmUps == Film.NumShots() * TrailerDirector::WarmUpFrames);
	EXPECT(FinishedAt > 0);
	EXPECT(Nearest > 1.9);
	EXPECT(Lowest > 0.5);
	EXPECT(Hidden == 0);
	EXPECT(OffScreen == 0);
}

int main()
{
	const TrackModel T = TrackModel::MakeTestCourse();
	TestTrack(T);
	TestTerrainBelowRoad(T);
	TestCourseMesh(T);
	TestDrift();
	TestNitroAndTopSpeed();
	TestWalls(T);
	const double At60 = TestRace(T, nullptr, 1.0 / 60);
	EXPECT(std::fabs(TestRace(T, nullptr, 1.0 / 144) - At60) < At60 * 0.03);
	EXPECT(std::fabs(TestRace(T, nullptr, 1.0 / 25) - At60) < At60 * 0.03);
	const FacetGround Mesh(T);
	TestRace(T, &Mesh, 1.0 / 60);
	TestDriftingWins(T);
	TestReverseDoesNotCountLap(T);
	TestTrailer(T);
	TestSynth();
	if (Failures) { std::printf("%d FAILURES\n", Failures); return 1; }
	std::printf("all passed\n");
	return 0;
}
