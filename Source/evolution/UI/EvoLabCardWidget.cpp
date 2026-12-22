// Evolution — card of the experimental zone.

#include "UI/EvoLabCardWidget.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoPickWidget.h"
#include "UI/EvoSettingWidget.h"
#include "UI/EvoUIStyle.h"
#include "Core/EvoPlayerController.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/WrapBox.h"
#include "Components/WrapBoxSlot.h"

#define LOCTEXT_NAMESPACE "EvoTray"

void UEvoLabCardWidget::NativeConstruct()
{
	Conditions.Reset();
	for (int32 I = 0; I < 6; ++I)
	{
		auto* Setting = Cast<UEvoSettingWidget>(GetWidgetFromName(*FString::Printf(TEXT("Setting%d"), I)));
		if (!Setting) { continue; }
		Setting->OnChanged.AddUniqueDynamic(this, &ThisClass::HandleChanged);
		Conditions.Add(Setting);
	}
	RunButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleRun);
	CompareButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleCompare);
	SetVisibility(ESlateVisibility::Collapsed);
	Super::NativeConstruct();
}

UEvoAction_ExperimentZone* UEvoLabCardWidget::GetZone() const
{
	const AEvoPlayerController* Controller = GetEvoController();
	const UEvoPowerDefinition* Tool = Controller ? Controller->GetSelectedPower() : nullptr;
	UEvoAction_ExperimentZone* Zone = Tool ? Tool->FindAction<UEvoAction_ExperimentZone>() : nullptr;
	return Zone && Zone->bAdjustable ? Zone : nullptr;
}

void UEvoLabCardWidget::Refresh()
{
	UEvoAction_ExperimentZone* Zone = GetZone();
	UEvoPowerSubsystem* Powers = GetPowers();
	const AEvoPlayerController* Controller = GetEvoController();
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Zone || !Powers || !Simulation || !HasAppeared()) { return; }
	const FEvoStakes& Stakes = Controller->GetStakes();
	SetText(InsideText, FText::Format(LOCTEXT("LabInside", "{0} {0}|plural(one=cell,other=cells), {1} {1}|plural(one=animal,other=animals) inside"), Stakes.Cells.Num(), Stakes.Animals));
	if (OpenedWorld != Simulation->GetWorldGeneration())
	{
		// The first card of a game opens on a question; then the tool keeps what the player set.
		OpenedWorld = Simulation->GetWorldGeneration();
		bOwnWay = false;
		if (!Zone->Questions.IsEmpty()) { Zone->Ask(Zone->Questions[0]); Powers->TouchSettings(); }
	}

	// ---- The questions of the tool, then the player's own
	if (Questions.Num() != Zone->Questions.Num() + 1 && QuestionClass)
	{
		QuestionBox->ClearChildren();
		Questions.Reset();
		for (int32 I = 0; I <= Zone->Questions.Num(); ++I)
		{
			UEvoPickWidget* Question = CreateWidget<UEvoPickWidget>(this, QuestionClass);
			Question->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleQuestion);
			QuestionBox->AddChildToWrapBox(Question);
			Questions.Add(Question);
		}
	}
	int32 Asked = bOwnWay ? INDEX_NONE : Zone->Questions.IndexOfByPredicate([Zone](const FEvoLabQuestion& One) { return Zone->Asks(One); });
	if (Asked == INDEX_NONE) { Asked = Zone->Questions.Num(); }
	for (int32 I = 0; I < Questions.Num(); ++I)
	{
		Questions[I]->Setup(I, Zone->Questions.IsValidIndex(I) ? Zone->Questions[I].Text : LOCTEXT("LabOwnWay", "My own way"));
		Questions[I]->SetChosen(I == Asked);
	}

	// ---- The conditions
	TArray<FEvoToolSetting> Settings;
	Zone->GetSettings(Powers, Settings);
	for (int32 I = 0; I < Conditions.Num() && I < Settings.Num(); ++I) { Conditions[I]->Show(I, Settings[I]); }

	const UEvoPowerDefinition* Tool = Controller->GetSelectedPower();
	const float Cost = Powers->UsesDivineEnergy() ? Powers->GetCost(Tool) : 0.f;
	RunPrice->SetVisibility(Cost > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	SetText(RunCost, FText::AsNumber(FMath::CeilToInt(Cost)));
	RunButton->SetIsEnabled(Powers->CanAfford(Tool));
	// Inside against outside, or twin colonies: only when there is something to compare.
	Subject = Stakes.Groups.IsEmpty() ? INDEX_NONE : Stakes.Groups[0].SpeciesId;
	FEvoPopulationComparison Pair;
	const bool bCompare = Subject != INDEX_NONE && Simulation->ComparePopulations(Subject, Pair);
	CompareButton->SetIsEnabled(bCompare);
	CompareText->SetColorAndOpacity(FSlateColor(bCompare ? UEvoUIStyle::Get().Ivory : UEvoUIStyle::WithAlpha(UEvoUIStyle::Get().Quiet, 0.6f)));
}

void UEvoLabCardWidget::HandleQuestion(int32 Index)
{
	UEvoAction_ExperimentZone* Zone = GetZone();
	if (!Zone) { return; }
	bOwnWay = !Zone->Questions.IsValidIndex(Index);
	if (!bOwnWay) { Zone->Ask(Zone->Questions[Index]); }
	GetPowers()->TouchSettings();
	RefreshNow();
}

void UEvoLabCardWidget::HandleChanged(int32 Index, float Value)
{
	UEvoAction_ExperimentZone* Zone = GetZone();
	if (!Zone) { return; }
	Zone->ChangeSetting(GetPowers(), Index, Value);
	bOwnWay = false;
	GetPowers()->TouchSettings();
	RefreshNow();
}

void UEvoLabCardWidget::HandleRun()
{
	if (AEvoPlayerController* Controller = GetEvoController()) { Controller->RunPlacedTool(); }
}

void UEvoLabCardWidget::HandleCompare()
{
	const AEvoPlayerController* Controller = GetEvoController();
	if (Controller && Controller->GetHUDWidget()) { Controller->GetHUDWidget()->ShowComparison(Subject); }
}

#undef LOCTEXT_NAMESPACE
