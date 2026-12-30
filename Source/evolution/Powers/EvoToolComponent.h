// Evolution — the tool in the hand of the player.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Simulation/EvoWorldEditTypes.h"
#include "EvoToolComponent.generated.h"

class AEvoPlanet;
class UEvoPowerDefinition;
class UEvoPowerSubsystem;
class UEvoSelectionComponent;

DECLARE_MULTICAST_DELEGATE_OneParam(FEvoToolTaken, int32 /* Index */);
DECLARE_DELEGATE_TwoParams(FEvoToolSaid, const FText& /* Text */, float /* Seconds */);

/**
 * The tool in the hand of the player: which one, where it aims, what it would do there, the confirmation it waits for, the stroke it draws and the map it lights.
 * Belongs to their controller. What a tool does to the planet, and what it costs, belong to UEvoPowerSubsystem.
 */
UCLASS()
class EVOLUTION_API UEvoToolComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Of whoever plays on this planet. Null in the main menu: nobody does. */
	static UEvoToolComponent* Get(const UObject* WorldContextObject);

	// ---------------------------------------------------------------- In hand

	/** Takes a tool in hand (the same again, or INDEX_NONE: puts it down). One that the research has not opened yet stays where it is. */
	void Select(int32 NewIndex);
	void PutDown() { Select(INDEX_NONE); }
	int32 GetIndex() const { return Index; }
	UEvoPowerDefinition* GetTool() const;

	/** Told with the index of the tool taken (INDEX_NONE: the hand is empty). */
	FEvoToolTaken OnTaken;
	/** What the tool answers to the player: a refusal, what has just been done. */
	FEvoToolSaid OnSaid;

	// ---------------------------------------------------------------- Aim

	/** Each frame: the cell under the mouse (INDEX_NONE: the sky). bOnWorld: nothing of the interface stands before the planet. */
	void Follow(int32 Cell, bool bOnWorld, float DeltaTime);

	/** Middle of the zone the tool would touch: the one placed, the one to confirm, or the one under the mouse (the last one while the mouse sets the tool). */
	int32 GetAimCell() const;

	/** What the tool would touch there (read again when the cell, the tool or its settings change, and twice a second). */
	bool HasStakes() const { return bHasStakes; }
	const FEvoStakes& GetStakes() const { return Stakes; }
	/** Changes each time they are read again. */
	int32 GetStakesSerial() const { return StakesSerial; }

	/** A second click is awaited, and what it would do. */
	bool IsAwaitingConfirmation() const { return ConfirmCell != INDEX_NONE; }
	const FText& GetWarning() const { return Warning; }

	/** Zone of the laboratory put down and waiting for its conditions (INDEX_NONE: none). */
	int32 GetPlacedCell() const { return PlacedCell; }

	// ---------------------------------------------------------------- Gestures

	/** The button goes down on a cell. bSample: reads the altitude there instead of drawing. */
	void Press(int32 Cell, bool bSample);
	/** The button comes up: the stroke is over, and is undone as one. */
	void Release();
	/** One step back: the confirmation, then the zone placed, then the tool. False: the hand is empty. */
	bool GiveUp();

	/** Starts the experiment on the zone placed. */
	void RunPlaced();
	/** Applies a tool that concerns the whole planet, after its preview. bKept: the world of before has been kept, and the player is told where. */
	void ApplyToPlanet(bool bKept);

	void Undo();
	void Redo();

	/** Another world: nothing prepared in the previous one applies. */
	void StartOver();

protected:
	/** Seconds to confirm a dangerous tool with a second click. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay")
	float ConfirmationTimeout = 4.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay")
	FLinearColor ConfirmBrushColor = FLinearColor(1.f, 0.25f, 0.1f);

	/** How much the cells of the zone aimed at are tinted, and those about to change side of the shore: the world stays legible under them. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay", meta = (ClampMin = "0", ClampMax = "1"))
	float FootprintOpacity = 0.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay", meta = (ClampMin = "0", ClampMax = "1"))
	float MarkOpacity = 0.75f;

	/** Cells a gesture is about to drown, to bring out of the sea, to close or to open. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay")
	FLinearColor SubmergedColor = FLinearColor(0.05f, 0.3f, 1.f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay")
	FLinearColor EmergedColor = FLinearColor(1.f, 0.8f, 0.2f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay")
	FLinearColor RidgeColor = FLinearColor(1.f, 0.35f, 0.75f);

private:
	UEvoPowerSubsystem* GetPowers() const;
	UEvoSelectionComponent* GetSelection() const;
	AEvoPlanet* GetPlanet() const;
	void Say(const FText& Text, float Seconds = 2.5f) const { OnSaid.ExecuteIfBound(Text, Seconds); }

	/** Pays and applies the tool there. Refused: says why, and the stroke ends. */
	void Apply(int32 Cell);
	/** Cells between the last pass of the stroke and the one under the mouse: a fast gesture leaves no gap. */
	void ContinueStroke(int32 To);
	void PressRelease(int32 Cell);
	/** Is it the second click of the gesture announced? Otherwise announces it there. */
	bool Confirm(int32 Cell);
	void ReadStakes();
	/** Lights the map of the tool, and gives back the player's when it is put down (a map chosen meanwhile stays). */
	void LightMap();
	void ShowZone() const;

	int32 Index = INDEX_NONE;

	/** Under the mouse; the last one, kept while the mouse is on the interface: the zone stays in sight while its settings change. */
	int32 HoveredCell = INDEX_NONE;
	int32 RestCell = INDEX_NONE;
	int32 PlacedCell = INDEX_NONE;

	int32 ConfirmCell = INDEX_NONE;
	float ConfirmTime = 0.f;
	FText Warning;

	FEvoStakes Stakes;
	bool bHasStakes = false;
	uint32 StakesKey = 0;
	int32 StakesSerial = 0;
	float StakesAge = 0.f;

	bool bDrawing = false;
	int32 LastDrawnCell = INDEX_NONE;
	float RepeatTimer = 0.f;

	/** Map lit by the tool, the one it replaced, and the settings it was read for (a lure shows the scent it lays). */
	FName ToolMap, MapBefore;
	int32 MapTool = INDEX_NONE;
	int32 MapSettings = INDEX_NONE;
};
