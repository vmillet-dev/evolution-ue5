// Evolution — energy and time panel.

#include "UI/EvoTimePanelWidget.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Components/Button.h"

#define LOCTEXT_NAMESPACE "EvoUI"

void UEvoTimePanelWidget::NativeConstruct()
{
	PauseButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandlePause);
	NormalButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleNormal);
	FastButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleFast);
	VeryFastButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleVeryFast);
	Super::NativeConstruct();
}

void UEvoTimePanelWidget::SetSpeed(EEvoTimeSpeed Speed)
{
	if (UEvoSimulationSubsystem* Simulation = GetSimulation())
	{
		Simulation->SetTimeSpeed(Speed);
		Refresh();
	}
}

void UEvoTimePanelWidget::HandlePause() { SetSpeed(EEvoTimeSpeed::Paused); }
void UEvoTimePanelWidget::HandleNormal() { SetSpeed(EEvoTimeSpeed::Normal); }
void UEvoTimePanelWidget::HandleFast() { SetSpeed(EEvoTimeSpeed::Fast); }
void UEvoTimePanelWidget::HandleVeryFast() { SetSpeed(EEvoTimeSpeed::VeryFast); }

void UEvoTimePanelWidget::Refresh()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const UEvoPowerSubsystem* Powers = GetPowers();

	if (Powers)
	{
		const bool bUsesEnergy = Powers->UsesDivineEnergy();
		if (EnergyRow)
		{
			EnergyRow->SetVisibility(bUsesEnergy ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		}
		EnergyBar->SetPercent(Powers->GetEnergy() / FMath::Max(Powers->GetMaxEnergy(), 1.f));
		SetText(EnergyText, FText::Format(LOCTEXT("Energy", "{0} / {1}"), FText::AsNumber(FMath::FloorToInt(Powers->GetEnergy())), FText::AsNumber(FMath::RoundToInt(Powers->GetMaxEnergy()))));
	}

	if (Simulation)
	{
		const EEvoTimeSpeed Speed = Simulation->GetTimeSpeed();
		auto Mark = [this, Speed](UButton* Button, EEvoTimeSpeed Value, const TCHAR* Caption)
		{
			const bool bActive = Speed == Value;
			Button->SetBackgroundColor(bActive ? ActiveButtonColor : InactiveButtonColor);
			if (auto* Label = Cast<UTextBlock>(Button->GetContent()))
			{
				Label->SetColorAndOpacity(bActive ? FSlateColor(FLinearColor(0.01f,0.04f,0.06f)) : FSlateColor(FLinearColor::White));
				SetText(Label, FText::AsCultureInvariant(FString(bActive ? TEXT("› ") : TEXT("")) + Caption));
			}
		};
		Mark(PauseButton, EEvoTimeSpeed::Paused, TEXT("II"));
		Mark(NormalButton, EEvoTimeSpeed::Normal, TEXT("×1"));
		Mark(FastButton, EEvoTimeSpeed::Fast, TEXT("×10"));
		Mark(VeryFastButton, EEvoTimeSpeed::VeryFast, TEXT("×100"));

		int32 MaxGeneration = 0;
		for (const FEvoSpecies& S : Simulation->GetAllSpecies())
		{
			MaxGeneration = FMath::Max(MaxGeneration, S.MaxGeneration);
		}
		SetText(ClockText, FText::Format(LOCTEXT("Clock", "{0}  \u00B7  generation {1}"), UEvoJournalSubsystem::FormatSimTime(Simulation->GetSimTime()), FText::AsNumber(MaxGeneration)));
	}
}

#undef LOCTEXT_NAMESPACE
