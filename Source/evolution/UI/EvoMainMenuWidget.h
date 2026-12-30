// Evolution — main menu.

#pragma once

#include "CoreMinimal.h"
#include "UI/EvoScreenWidget.h"
#include "EvoMainMenuWidget.generated.h"

class UButton;
class UTextBlock;

/**
 * A thin pane on the left, the planet on the right. Nine times out of ten the player comes back to a planet: that is the only filled button, and it says which one. The
 * first time there is none, and the filled button makes one. The planet appears once it is dressed (AEvoMenuGameMode).
 */
UCLASS(Abstract)
class EVOLUTION_API UEvoMainMenuWidget : public UEvoScreenWidget
{
	GENERATED_BODY()

public:
	class UEvoPlanetsPageWidget* GetPlanetsPage() const { return PlanetsPage; }
	class UEvoNewWorldPageWidget* GetNewWorldPage() const { return NewWorldPage; }
	class UEvoChallengesPageWidget* GetChallengesPage() const { return ChallengesPage; }
	/** The one that stands over the menu (null: the menu itself). */
	class UEvoPageWidget* GetPage() const;
	/** How much of the planet is still hidden, from 0 to 1. */
	float GetVeil() const { return VeilLeft; }

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float InDeltaTime) override;
	virtual void Refresh() override;
	virtual UEvoScreenWidget* GetFront() const override;

	UFUNCTION() void HandleResume();
	UFUNCTION() void HandleNewGame();
	UFUNCTION() void HandleChallenges();
	UFUNCTION() void HandlePlanets();
	UFUNCTION() void HandlePageChanged();
	UFUNCTION() void HandleOptions();
	UFUNCTION() void HandleQuit();

	/** Night over the planet until it is dressed. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> Veil;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> MenuFrame;
	/** With a planet to come back to; without one, the same button makes the first. */
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> ResumePart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ResumeButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ResumeLine;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> FirstPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> FirstButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> NewPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> NewGameButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ChallengesButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ChallengesValue;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> PlanetsPart;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> PlanetsButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PlanetsValue;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> OptionsButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> QuitButton;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<class UEvoPlanetsPageWidget> PlanetsPage;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<class UEvoOptionsPageWidget> OptionsPage;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<class UEvoNewWorldPageWidget> NewWorldPage;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<class UEvoChallengesPageWidget> ChallengesPage;

private:
	float VeilLeft = 1.f;
};
