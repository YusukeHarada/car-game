#include "RaceHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "RaceCore/RaceSim.h"
#include "RaceGameMode.h"

namespace
{
const FLinearColor HudWhite(1.0f, 1.0f, 1.0f);
const FLinearColor HudYellow(1.0f, 0.8f, 0.1f);
const FLinearColor HudCyan(0.1f, 0.8f, 1.0f);
const FLinearColor HudRed(1.0f, 0.15f, 0.1f);

FString FormatRaceTime(double Seconds)
{
	const int32 Total = FMath::FloorToInt32(Seconds * 1000.0);
	return FString::Printf(TEXT("%d'%02d\"%03d"), Total / 60000, Total / 1000 % 60, Total % 1000);
}

const TCHAR* RankSuffix(int32 Rank)
{
	return Rank == 1 ? TEXT("ST") : Rank == 2 ? TEXT("ND") : Rank == 3 ? TEXT("RD") : TEXT("TH");
}
}

void ARaceHUD::Label(const FString& Text, float X, float Y, float Size, const FLinearColor& Color, float Align)
{
	UFont* Font = GEngine->GetLargeFont();
	float W = 0.0f, H = 0.0f;
	GetTextSize(Text, W, H, Font, 1.0f);
	const float Scale = Size * Unit / FMath::Max(H, 1.0f);
	const float Px = X * Unit - W * Scale * Align;
	const float Py = Y * Unit;
	const float Shadow = FMath::Max(1.0f, Size * 0.05f * Unit);
	DrawText(Text, FLinearColor(0, 0, 0, 0.7f), Px + Shadow, Py + Shadow, Font, Scale);
	DrawText(Text, Color, Px, Py, Font, Scale);
}

void ARaceHUD::Bar(float X, float Y, float W, float H, const FLinearColor& Color)
{
	DrawRect(Color, X * Unit, Y * Unit, W * Unit, H * Unit);
}

void ARaceHUD::DrawMap(const racecore::RaceSim& Sim, const racecore::TrackModel& Track)
{
	const std::vector<racecore::TrackSample>& Samples = Track.Samples();
	FBox2D Bounds(ForceInit);
	for (const racecore::TrackSample& P : Samples) { Bounds += FVector2D(P.X, P.Y); }
	const double Size = 230.0;
	const FVector2D Extent = Bounds.GetSize();
	const double Scale = Size / FMath::Max3(Extent.X, Extent.Y, 1.0);
	const FVector2D Origin(50.0, 1030.0 - Size);
	auto ToScreen = [&](double X, double Y)
	{
		// Unreal's Y axis points right when X points up.
		return FVector2D(Origin.X + (Y - Bounds.Min.Y) * Scale, Origin.Y + (Bounds.Max.X - X) * Scale) * Unit;
	};

	const int32 Count = static_cast<int32>(Samples.size());
	const int32 Skip = FMath::Max(1, Count / 150);
	for (int32 I = 0; I < Count; I += Skip)
	{
		const racecore::TrackSample& Next = Samples[(I + Skip) < Count ? I + Skip : 0];
		const FVector2D A = ToScreen(Samples[I].X, Samples[I].Y);
		const FVector2D B = ToScreen(Next.X, Next.Y);
		DrawLine(A.X, A.Y, B.X, B.Y, FLinearColor(1, 1, 1, 0.7f), 4.0f * Unit);
	}
	for (int32 I = 0; I < racecore::RaceSim::NumRacers; ++I)
	{
		const bool bPlayer = I == racecore::RaceSim::PlayerIndex; // drawn last, on top
		const racecore::CarState& Car = Sim.Racers()[I].Car;
		const FVector2D P = ToScreen(Car.X, Car.Y);
		const float Dot = (bPlayer ? 14.0f : 8.0f) * Unit;
		DrawRect(bPlayer ? HudYellow : HudWhite, P.X - Dot * 0.5f, P.Y - Dot * 0.5f, Dot, Dot);
	}
}

void ARaceHUD::DrawHUD()
{
	Super::DrawHUD();
	const ARaceGameMode* Mode = GetWorld()->GetAuthGameMode<ARaceGameMode>();
	if (!Canvas || !Mode || !Mode->GetSim() || !Mode->ShowsHud()) { return; }
	const racecore::RaceSim& Sim = *Mode->GetSim();
	const racecore::Racer& Me = Sim.Player();
	const racecore::RacePhase Phase = Sim.Phase();
	const int32 MyIndex = racecore::RaceSim::PlayerIndex;

	Unit = Canvas->ClipY / 1080.0f;
	ScreenW = Canvas->ClipX / Unit;
	const float Mid = ScreenW * 0.5f;
	const double Now = GetWorld()->GetTimeSeconds();

	if (!Mode->GetNotice().IsEmpty()) { Label(Mode->GetNotice(), Mid, 1040, 24, HudYellow, 0.5f); }

	if (Phase == racecore::RacePhase::Title)
	{
		Label(TEXT("COASTLINE DRIFT"), Mid, 180, 130, HudWhite, 0.5f);
		if (FMath::Fmod(Now, 1.0) < 0.65) { Label(TEXT("PRESS ENTER / START"), Mid, 780, 48, HudYellow, 0.5f); }
		Label(TEXT("W/S or Up/Down: gas, brake    A/D or Left/Right: steer    SPACE: nitro    C: camera    R: restart"), Mid, 890, 26, HudWhite, 0.5f);
		Label(TEXT("Lift off the gas while steering to drift. Drifting fills the nitro."), Mid, 930, 26, HudCyan, 0.5f);
#if PLATFORM_MAC
		Label(TEXT("Command+Q: quit"), Mid, 970, 26, HudWhite, 0.5f);
#endif
		return;
	}

	const int32 Rank = Sim.RankOf(MyIndex);
	if (Phase == racecore::RacePhase::Finished)
	{
		Label(Rank == 1 ? TEXT("YOU WIN!") : TEXT("FINISH"), Mid, 160, 130, Rank == 1 ? HudYellow : HudWhite, 0.5f);
		Label(FString::Printf(TEXT("%d%s / %d"), Rank, RankSuffix(Rank), racecore::RaceSim::NumRacers), Mid, 330, 90, HudWhite, 0.5f);
		Label(TEXT("TOTAL  ") + FormatRaceTime(Me.FinishTime), Mid, 470, 48, HudWhite, 0.5f);
		Label(TEXT("BEST LAP  ") + FormatRaceTime(Me.BestLap), Mid, 540, 48, HudCyan, 0.5f);
		if (FMath::Fmod(Now, 1.0) < 0.65) { Label(TEXT("PRESS ENTER / START"), Mid, 850, 48, HudYellow, 0.5f); }
		return;
	}

	// Position, lap and times.
	Label(FString::Printf(TEXT("%d%s"), Rank, RankSuffix(Rank)), 50, 35, 110, Rank == 1 ? HudYellow : HudWhite);
	Label(FString::Printf(TEXT("/ %d"), racecore::RaceSim::NumRacers), 55, 150, 40, HudWhite);
	Label(FString::Printf(TEXT("LAP %d/%d"), Sim.CurrentLap(MyIndex), Sim.NumLaps()), Mid, 35, 56, HudWhite, 0.5f);
	Label(TEXT("LAP  ") + FormatRaceTime(Sim.RaceTime() - Me.LapStart), ScreenW - 50, 40, 44, HudWhite, 1.0f);
	Label(TEXT("BEST  ") + (Me.BestLap > 0 ? FormatRaceTime(Me.BestLap) : FString(TEXT("--"))), ScreenW - 50, 95, 36, HudCyan, 1.0f);

	// Speed, gear and revs.
	const racecore::CarState& Car = Me.Car;
	Label(FString::Printf(TEXT("%d"), FMath::RoundToInt32(Car.Speed * 3.6)), ScreenW - 150, 860, 120, HudWhite, 1.0f);
	Label(TEXT("km/h"), ScreenW - 135, 925, 40, HudWhite);
	Label(FString::Printf(TEXT("%d"), Car.Gear), ScreenW - 90, 850, 64, HudYellow);
	Bar(ScreenW - 450, 1000, 400, 16, FLinearColor(0, 0, 0, 0.5f));
	Bar(ScreenW - 450, 1000, 400.0f * static_cast<float>(Car.Rpm), 16, Car.Rpm > 0.9 ? HudRed : HudWhite);

	// Three nitro tanks.
	Label(Car.NitroTime > 0 ? TEXT("NITRO!") : TEXT("NITRO"), Mid, 960, 30, HudCyan, 0.5f);
	for (int32 I = 0; I < 3; ++I)
	{
		const float X = Mid - 230 + 155.0f * I;
		const float Fill = static_cast<float>(FMath::Clamp(Car.NitroGauge - I, 0.0, 1.0));
		Bar(X, 1000, 150, 22, FLinearColor(0, 0, 0, 0.5f));
		Bar(X, 1000, 150 * Fill, 22, Fill >= 1.0f ? HudCyan : FLinearColor(0.05f, 0.35f, 0.6f));
	}

	if (Mode->GetTrack()) { DrawMap(Sim, *Mode->GetTrack()); }

	if (Car.DriftDir != 0) { Label(TEXT("DRIFT"), Mid, 800, 50, HudYellow, 0.5f); }
	else if (Me.bSlipstream) { Label(TEXT("SLIPSTREAM"), Mid, 800, 44, HudCyan, 0.5f); }
	if (Sim.IsWrongWay(MyIndex)) { Label(TEXT("WRONG WAY"), Mid, 400, 110, HudRed, 0.5f); }

	const bool bCounting = Phase == racecore::RacePhase::Countdown;
	if (bWasCounting && !bCounting) { GoShownAt = Now; }
	bWasCounting = bCounting;
	if (bCounting) { Label(FString::Printf(TEXT("%d"), FMath::CeilToInt32(Sim.Countdown())), Mid, 330, 220, HudYellow, 0.5f); }
	else if (Now - GoShownAt < 1.0) { Label(TEXT("GO!"), Mid, 330, 220, HudYellow, 0.5f); }
}
