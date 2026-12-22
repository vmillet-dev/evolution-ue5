// Evolution — base widget: access to the game subsystems and throttled refresh.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "EvoUserWidget.generated.h"

class UEvoSimulationSubsystem;
class UEvoPowerSubsystem;
class UEvoObjectiveSubsystem;
class UEvoJournalSubsystem;
class AEvoPlayerController;
class UTextBlock;

/**
 * All HUD widgets derive from this class. The C++ side holds the logic and binds to named
 * widgets of the Widget Blueprint (BindWidget): the layout and style live in the WBP and can be
 * changed freely in the UMG designer, as long as the bound names are kept.
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoUserWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Refreshes at once and starts the interval again: a parent reads several widgets at the same moment. */
	void RefreshNow();

protected:
	virtual void NativeConstruct() override;
	UFUNCTION() void ToggleTextSize();
	void RefreshTextSize();
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Called every RefreshInterval seconds and once on construction. */
	virtual void Refresh() {}

	/** Blueprint hook after each refresh. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Evolution|UI")
	void OnRefreshed();

	UFUNCTION(BlueprintPure, Category = "Evolution|UI")
	UEvoSimulationSubsystem* GetSimulation() const;

	UFUNCTION(BlueprintPure, Category = "Evolution|UI")
	UEvoPowerSubsystem* GetPowers() const;

	UFUNCTION(BlueprintPure, Category = "Evolution|UI")
	UEvoObjectiveSubsystem* GetObjectives() const;

	UFUNCTION(BlueprintPure, Category = "Evolution|UI")
	UEvoJournalSubsystem* GetJournal() const;

	UFUNCTION(BlueprintPure, Category = "Evolution|UI")
	AEvoPlayerController* GetEvoController() const;

	static void SetText(UTextBlock* Block, const FText& Text);

	/** Seconds between refreshes (0 = every frame). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Evolution|UI")
	float RefreshInterval = 0.2f;

private:
	float RefreshTimer = 0.f;
	bool bEnlarged = false;
};
