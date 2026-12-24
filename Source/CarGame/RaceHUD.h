#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "RaceHUD.generated.h"

namespace racecore { class RaceSim; class TrackModel; }

UCLASS()
class CARGAME_API ARaceHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	// Positions and sizes use a virtual screen that is 1080 units high.
	void Label(const FString& Text, float X, float Y, float Size, const FLinearColor& Color, float Align = 0.0f);
	void Bar(float X, float Y, float W, float H, const FLinearColor& Color);
	void DrawMap(const racecore::RaceSim& Sim, const racecore::TrackModel& Track);

	float Unit = 1.0f;
	float ScreenW = 1920.0f;
	double GoShownAt = -10.0;
	bool bWasCounting = false;
};
