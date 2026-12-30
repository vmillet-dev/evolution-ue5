// Evolution — the tray that finds animals: the herds of a species one after the other, and a few searches in plain words.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoUserWidget.h"
#include "EvoFindTrayWidget.generated.h"

class UButton;
class UTextBlock;
struct FEvoHerd;

/** What a player looks for. */
UENUM()
enum class EEvoSearch : uint8
{
	Hungry,
	Young,
	Hunters,
	Random
};

/** Same place and same size as the tray of the tools. */
UCLASS(Abstract)
class EVOLUTION_API UEvoFindTrayWidget : public UEvoUserWidget
{
	GENERATED_BODY()

public:
	/** Lights a species (INDEX_NONE: closes). */
	void Show(int32 SpeciesId);
	int32 GetSpecies() const { return Species; }

	/** Herd the tray speaks of, by its place in the list of the species (largest first; INDEX_NONE: none). */
	int32 GetHerd() const { return Herd; }
	void ChooseHerd(int32 Index);
	/** The herd closest to a cell, where the player already is. */
	void StandAt(int32 Cell);
	/** Flies to it; once there, to the next one. */
	void GoOn();
	void Go();
	void GoTo(int32 Index);

	/** Animals of the whole planet that answer a search, in the order they are visited. */
	static TArray<int32> Find(const class UEvoSimulation& Simulation, EEvoSearch Search);
	/** Flies to the next animal of a search and opens its card. False: there is none. */
	bool Visit(EEvoSearch Search);

	virtual bool ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const override;

protected:
	virtual void NativeConstruct() override;
	virtual void Refresh() override;
	UFUNCTION() void HandlePrevious();
	UFUNCTION() void HandleNext();
	UFUNCTION() void HandleGo() { Go(); }
	UFUNCTION() void HandleSheet();
	UFUNCTION() void HandleHungry() { Visit(EEvoSearch::Hungry); }
	UFUNCTION() void HandleYoung() { Visit(EEvoSearch::Young); }
	UFUNCTION() void HandleHunters() { Visit(EEvoSearch::Hunters); }
	UFUNCTION() void HandleRandom() { Visit(EEvoSearch::Random); }

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> PreviousButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> NextButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PlaceText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StateText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> GoButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> SheetButton;
	/** Buttons of the searches, in the order of EEvoSearch. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> HungryButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> YoungButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> HuntersButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> RandomButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> HungrySign;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> YoungSign;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> HuntersSign;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> RandomSign;

private:
	TConstArrayView<FEvoHerd> GetHerds() const;
	int32 Species = INDEX_NONE;
	int32 Herd = INDEX_NONE;
	/** Where the herd is: the list is made again all the time, and its places change with the numbers. */
	FVector3f Middle = FVector3f::ZeroVector;
	bool bVisited = false;
	/** Last animal each search has led to. */
	int32 Last[4] = { INDEX_NONE, INDEX_NONE, INDEX_NONE, INDEX_NONE };
	int32 Found[4] = {};
};
