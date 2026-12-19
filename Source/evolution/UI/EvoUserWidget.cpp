// Evolution — base widget.

#include "UI/EvoUserWidget.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Core/EvoPlayerController.h"
#include "Components/TextBlock.h"

void UEvoUserWidget::NativeConstruct()
{
	Super::NativeConstruct();
	RefreshTimer = 0.f;
	Refresh();
	OnRefreshed();
}

void UEvoUserWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	RefreshTimer -= InDeltaTime;
	if (RefreshTimer <= 0.f)
	{
		RefreshTimer = RefreshInterval;
		Refresh();
		OnRefreshed();
	}
}

UEvoSimulationSubsystem* UEvoUserWidget::GetSimulation() const
{
	return UEvoSimulationSubsystem::Get(this);
}

UEvoPowerSubsystem* UEvoUserWidget::GetPowers() const
{
	return UEvoPowerSubsystem::Get(this);
}

UEvoObjectiveSubsystem* UEvoUserWidget::GetObjectives() const
{
	return UEvoObjectiveSubsystem::Get(this);
}

UEvoJournalSubsystem* UEvoUserWidget::GetJournal() const
{
	return UEvoJournalSubsystem::Get(this);
}

AEvoPlayerController* UEvoUserWidget::GetEvoController() const
{
	return Cast<AEvoPlayerController>(GetOwningPlayer());
}

void UEvoUserWidget::SetText(UTextBlock* Block, const FText& Text)
{
	if (Block && !Block->GetText().EqualTo(Text))
	{
		Block->SetText(Text);
	}
}
