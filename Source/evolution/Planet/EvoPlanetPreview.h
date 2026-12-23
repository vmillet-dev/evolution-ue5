// Evolution — a planet that is not played yet, painted on a globe.

#pragma once

#include "CoreMinimal.h"
#include "Planet/EvoGlobePainter.h"
#include "Simulation/EvoGameSetup.h"
#include "EvoPlanetPreview.generated.h"

class AEvoPlanet;
class UEvoLevelDefinition;
class UEvoSimulationSubsystem;
class UTexture2D;

/**
 * Shows a planet before its first day. A simulation of its own, which never ticks and which nobody else sees, shapes it exactly as the game will (no rule is written
 * twice); two painters wrap it on a globe from other threads: a quick one while a slider moves, a fine one once it rests. The last planet asked for wins.
 */
UCLASS()
class EVOLUTION_API UEvoPlanetPreview : public UObject
{
	GENERATED_BODY()

public:
	void Ask(UEvoLevelDefinition* Level, const FEvoGameSetup& Setup, const FEvoPlanetModel* Model = nullptr);
	/** At each frame. Like: the planet on the screen, for its sizes and its colours. True: the map has just changed. */
	bool Update(const AEvoPlanet* Like);

	/** Only a small map, painted once: for a row of small planets that share one painter. */
	void SetSmall() { bSmall = true; }
	/** The next paintings go into this map (null: a new one). */
	void UseMap(UTexture2D* InMap) { Map = InMap; }

	UTexture2D* GetMap() const { return Map; }
	/** The world of the last map (null: none yet): what lives in the words of the page. */
	const UEvoSimulationSubsystem* GetShown() const { return bShaped ? World : nullptr; }
	/** The last planet asked for is shaped: GetShown is that one. */
	bool IsShaped() const { return bShaped && !bAsked; }
	/** Nothing is being shaped nor painted, and the fine map is there. */
	bool IsSettled() const { return !bAsked && !bFineWanted && !Quick.IsBusy() && !Small.IsBusy() && !Fine.IsBusy() && (bSmall || FineSerial == Serial); }

	/** Milliseconds: to shape the last world (game thread), to paint it (other threads). */
	float GetShapeMs() const { return ShapeMs; }
	float GetQuickMs() const { return Quick.GetPaintMs(); }
	float GetFineMs() const { return Fine.GetPaintMs(); }
	int32 GetNumShaped() const { return Serial; }

	virtual void BeginDestroy() override;

	/** Colour of the trees seen from afar (that of the small planet). */
	FLinearColor Woods = FEvoGlobePainter::GetWoods();
	/** Seconds a slider rests before the fine map is painted. */
	float Rest = 0.12f;

private:
	void Show(const TArray<FColor>& Pixels, int32 Width, int32 Height);

	UPROPERTY(Transient) TObjectPtr<UEvoSimulationSubsystem> World;
	UPROPERTY(Transient) TObjectPtr<UTexture2D> Map;
	UPROPERTY(Transient) TObjectPtr<UEvoLevelDefinition> AskedLevel;
	FEvoGameSetup AskedSetup;
	FEvoPlanetModel AskedModel;
	FEvoGlobePainter& Fast() { return bSmall ? Small : Quick; }
	FEvoGlobePainter Quick = FEvoGlobePainter(1024);
	FEvoGlobePainter Small = FEvoGlobePainter(512);
	FEvoGlobePainter Fine = FEvoGlobePainter(2048);
	double AskedAt = 0.;
	int32 Serial = 0, QuickSerial = 0, FineSerial = 0;
	bool bAsked = false, bFineWanted = false, bShaped = false, bSmall = false;
	float ShapeMs = 0.f;
};
