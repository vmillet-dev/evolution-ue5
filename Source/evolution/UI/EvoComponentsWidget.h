// Evolution — board of the common pieces of the interface (development: evo.Components).

#pragma once

#include "CoreMinimal.h"
#include "Creatures/EvoPortraitSubsystem.h"
#include "UI/EvoUserWidget.h"
#include "EvoComponentsWidget.generated.h"

class UEvoMiniPlanetWidget;

/** Fills the live pieces of WBP_Components: portraits "Portrait<n>" and numbers "Count<n>" with the species of the world, the most numerous first,
 *  then those that died out. Everything else on the board is a still sample. */
UCLASS()
class EVOLUTION_API UEvoComponentsWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** Species shown, in order. */
	const TArray<int32>& GetShown() const { return Shown; }

	/** Figures of the page on screen, and how many have their picture. */
	int32 GetNumFigures() const { return Figures; }
	int32 GetNumFiguresShown() const { return FiguresShown; }

	/** Page "planet": three sliders and a seed, as the player moves them (below 0: as it is). */
	void MoveSliders(float Water, float Warmth, float Relief, int32 InSeed);
	const class UEvoPlanetPreview* GetPreview() const { return Preview; }
	/** What the page asks for now. */
	struct FEvoGameSetup GetAskedSetup() const;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	virtual void Refresh() override;

	UFUNCTION() void HandleSlider(float Value) { AskPlanet(); }
	UFUNCTION() void HandleRandom();

private:
	/** The first of the lineage, a form on the way, the species now: three bodies of the records at one scale. */
	bool ReadLineage(TArray<FEvoForm>& Out) const;

	void AskPlanet();
	bool IsPlanetPage() const;
	UPROPERTY(Transient) TObjectPtr<class UEvoPlanetPreview> Preview;
	int32 Seed = 64352;
	float Longitude = 20.f;

	TArray<int32> Shown;
	int32 Figures = 0;
	int32 FiguresShown = 0;
};
