// Evolution — choices made before a game starts.

#include "UI/EvoNewGameWidget.h"
#include "UI/EvoPageText.h"
#include "UI/EvoChoiceButtonWidget.h"
#include "Core/EvoGameInstance.h"
#include "Core/EvoSettings.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Objectives/EvoObjective.h"
#include "Powers/EvoPowerDefinition.h"
#include "Research/EvoResearchTree.h"
#include "Save/EvoSaveSubsystem.h"
#include "Components/Button.h"
#include "Components/CheckBox.h"
#include "Components/EditableTextBox.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoNewGame"

void UEvoNewGameWidget::NativeConstruct()
{
	StartButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleStart);
	BackButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleBack);
	RandomButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleRandomSeed);
	DeleteButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleDelete);
	LifeCheck->OnCheckStateChanged.AddUniqueDynamic(this, &ThisClass::HandleOption);
	FreeCheck->OnCheckStateChanged.AddUniqueDynamic(this, &ThisClass::HandleOption);
	SeedBox->OnTextCommitted.AddUniqueDynamic(this, &ThisClass::HandleSeed);
	SetVisibility(ESlateVisibility::Collapsed);
	Super::NativeConstruct();
}

void UEvoNewGameWidget::Open()
{
	Chosen = 0;
	LifeCheck->SetIsChecked(true);
	FreeCheck->SetIsChecked(false);
	Gather();
	Seed = GetLevel() ? GetLevel()->Seed : 0;
	ShowSeed();
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Refresh();
}

void UEvoNewGameWidget::Gather()
{
	const FString Kept = Current() ? Current()->Key : FString();
	Choices.Reset();
	Levels.Reset();
	const UEvoProjectSettings& Settings = UEvoProjectSettings::Get();
	if (UEvoLevelDefinition* Level = Settings.DefaultLevel.LoadSynchronous())
	{
		Levels.Add(Level);
		for (const FEvoStartWorld& World : Level->Starts) { Choices.Add({ EKind::World, World.Id.ToString(), World.Name, World.Id, FEvoModelInfo(), Level }); }
		if (Level->Starts.IsEmpty()) { Choices.Add({ EKind::World, TEXT("Level"), Level->Title, NAME_None, FEvoModelInfo(), Level }); }
		for (const FEvoModelInfo& Model : GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>()->ListModels())
		{
			Choices.Add({ EKind::Model, Model.Slot, FText::Format(LOCTEXT("ModelEntry", "Your planet · {0}"), FText::FromString(Model.Name)), NAME_None, Model, Level });
		}
	}
	for (const TSoftObjectPtr<UEvoLevelDefinition>& Challenge : Settings.Challenges)
	{
		if (UEvoLevelDefinition* Level = Challenge.LoadSynchronous())
		{
			Levels.Add(Level);
			Choices.Add({ EKind::Challenge, Level->GetName(), FText::Format(LOCTEXT("ChallengeEntry", "Challenge · {0}"), Level->Title), NAME_None, FEvoModelInfo(), Level });
		}
	}
	Chosen = FMath::Max(0, Choices.IndexOfByPredicate([&Kept](const FChoice& C) { return C.Key == Kept; }));
	ChoiceList->ClearChildren();
	for (int32 I = 0; I < Choices.Num() && EntryClass; ++I)
	{
		auto* Row = CreateWidget<UEvoChoiceButtonWidget>(this, EntryClass);
		Row->Setup(I, Choices[I].Label, FText::GetEmpty());
		Row->WrapLabel(250.f);
		Row->OnChosen.AddUniqueDynamic(this, &ThisClass::HandleChoice);
		ChoiceList->AddChild(Row);
	}
}

bool UEvoNewGameWidget::Choose(const FString& Key)
{
	const int32 Index = Choices.IndexOfByPredicate([&Key](const FChoice& C) { return C.Key.Contains(Key); });
	if (Index == INDEX_NONE) { return false; }
	HandleChoice(Index);
	return true;
}

void UEvoNewGameWidget::HandleChoice(int32 Index)
{
	Chosen = Index;
	bConfirmDelete = false;
	const FChoice* C = Current();
	Seed = C && C->Kind == EKind::Model ? C->Model.Seed : GetLevel() ? GetLevel()->Seed : 0;
	ShowSeed();
	Refresh();
}

void UEvoNewGameWidget::ShowSeed() { SeedBox->SetText(FText::AsNumber(Seed, &FNumberFormattingOptions::DefaultNoGrouping())); }

void UEvoNewGameWidget::HandleSeed(const FText& Text, ETextCommit::Type Method)
{
	const int32 Typed = FMath::Abs(FCString::Atoi(*Text.ToString()));
	if (Typed > 0) { Seed = Typed; }
	ShowSeed();
	Refresh();
}

void UEvoNewGameWidget::HandleRandomSeed()
{
	Seed = FMath::RandRange(1, 99999);
	ShowSeed();
	Refresh();
}

void UEvoNewGameWidget::HandleOption(bool bChecked) { Refresh(); }

UEvoLevelDefinition* UEvoNewGameWidget::GetLevel() const { return Current() ? Current()->Level.Get() : nullptr; }

bool UEvoNewGameWidget::HasLand() const
{
	const FChoice* C = Current();
	const FEvoStartWorld* World = C && C->Level.IsValid() ? C->Level->FindStart(C->World) : nullptr;
	return C && (C->Kind == EKind::Model ? C->Model.LandShare > 0.f : !World || World->bHasLand);
}

FEvoGameSetup UEvoNewGameWidget::GetChosenSetup() const
{
	FEvoGameSetup Out;
	const FChoice* C = Current();
	if (!C) { return Out; }
	Out.Seed = Seed;
	if (C->Kind != EKind::Challenge)
	{
		Out.World = C->World;
		Out.bWithLife = LifeCheck->IsChecked() && HasLand();
		Out.bFreeEvolution = FreeCheck->IsChecked();
	}
	return Out;
}

FText UEvoNewGameWidget::DescribeRecord(const FEvoGameRecord& R)
{
	const FText Found = FText::Format(LOCTEXT("RecordFound", "{0} {0}|plural(one=species,other=species) and {1} individuals at best, {2} {2}|plural(one=milestone,other=milestones)"), R.BestSpecies, FText::AsNumber(R.BestIndividuals), R.Milestones);
	if (R.Outcome == EEvoGameOutcome::Won) { return FText::Format(LOCTEXT("RecordWon", "won in {0} min · {1}"), EvoPageText::Rounded(R.EndMinutes), Found); }
	if (R.Outcome == EEvoGameOutcome::Lost) { return FText::Format(LOCTEXT("RecordLost", "lost at {0} min · {1}"), EvoPageText::Rounded(R.EndMinutes), Found); }
	return FText::Format(LOCTEXT("RecordPlayed", "{0} min played · {1}"), FMath::RoundToInt(R.Minutes), Found);
}

FText UEvoNewGameWidget::DescribeRules(const UEvoLevelDefinition& Level)
{
	TArray<FText> Lines;
	if (!Level.Objectives.IsEmpty())
	{
		Lines.Add(Level.Objectives.Num() > 1 ? LOCTEXT("RulesGoalsOrder", "Goals, in this order:") : LOCTEXT("RulesGoal", "Goal:"));
		int32 Number = 0;
		for (const UEvoObjective* Goal : Level.Objectives) { if (Goal) { Lines.Add(FText::Format(LOCTEXT("RulesGoalLine", "   {0}. {1}"), ++Number, Goal->Description)); } }
	}
	const FEvoChallengeRules& Rules = Level.Challenge;
	if (Rules.bEnabled)
	{
		if (Rules.MinutesLimit > 0.f) { Lines.Add(FText::Format(LOCTEXT("RulesTime", "Time allowed: {0} minutes of the planet, whatever the speed."), FMath::RoundToInt(Rules.MinutesLimit))); }
		if (Rules.bLineageMustSurvive) { Lines.Add(LOCTEXT("RulesLineage", "Lost if the lineage of the first species dies out.")); }
		for (const FText& Note : Rules.Notes) { Lines.Add(Note); }
	}
	if (Level.ResearchTree)
	{
		Lines.Add(Rules.bEnabled && Rules.MaxResearchChoices > 0 ? FText::Format(LOCTEXT("RulesChoices", "Research: {0} choices at most. They cannot be changed afterwards."), Rules.MaxResearchChoices)
			: LOCTEXT("RulesTree", "Research: one choice for each milestone, and no limit."));
	}
	TArray<FText> Free, Paid;
	auto Sort = [&](const TArray<TObjectPtr<UEvoPowerDefinition>>& Tools)
	{
		for (const UEvoPowerDefinition* Tool : Tools)
		{
			if (!Tool) { continue; }
			if (!Level.bUseDivineEnergy || Tool->Cost <= 0.f || (Tool->IsEditingTool() && Level.bFreeEditing)) { Free.Add(Tool->DisplayName); }
			else { Paid.Add(FText::Format(LOCTEXT("ToolCost", "{0} {1}"), Tool->DisplayName, FMath::RoundToInt(Tool->Cost))); }
		}
	};
	Sort(Level.Powers);
	Sort(Level.Palette);
	const FText Comma = FText::FromString(TEXT(", "));
	const UEvoLevelDefinition* Sandbox = UEvoProjectSettings::Get().DefaultLevel.LoadSynchronous();
	if (Rules.bEnabled && Sandbox)
	{
		TArray<FText> Missing;
		for (const auto* List : { &Sandbox->Powers, &Sandbox->Palette })
		{
			for (const TObjectPtr<UEvoPowerDefinition>& Tool : *List) { if (Tool && !Level.Powers.Contains(Tool) && !Level.Palette.Contains(Tool)) { Missing.Add(Tool->DisplayName); } }
		}
		if (!Missing.IsEmpty()) { Lines.Add(FText::Format(LOCTEXT("RulesMissing", "Not available here: {0}."), FText::Join(Comma, Missing))); }
	}
	if (!Free.IsEmpty()) { Lines.Add(FText::Format(LOCTEXT("RulesFree", "Free tools: {0}."), FText::Join(Comma, Free))); }
	if (!Paid.IsEmpty()) { Lines.Add(FText::Format(LOCTEXT("RulesPaid", "Tools that cost divine energy ({0} at the start, {1} at most): {2}."), FMath::RoundToInt(Level.StartingEnergy), FMath::RoundToInt(Level.MaxEnergy), FText::Join(Comma, Paid))); }
	return FText::Join(FText::FromString(TEXT("\n")), Lines);
}

FString UEvoNewGameWidget::GetDescription() const { return Description->GetText().ToString(); }

void UEvoNewGameWidget::Refresh()
{
	const FChoice* C = Current();
	const UEvoLevelDefinition* Level = GetLevel();
	if (!IsVisible() || !C || !Level) { return; }
	for (int32 I = 0; I < ChoiceList->GetChildrenCount(); ++I) { CastChecked<UEvoChoiceButtonWidget>(ChoiceList->GetChildAt(I))->SetSelected(I == Chosen); }
	const bool bChallenge = C->Kind == EKind::Challenge, bModel = C->Kind == EKind::Model;
	Options->SetVisibility(bChallenge ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	const bool bLand = HasLand();
	LifeCheck->SetVisibility(bLand ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	SetText(LifeText, bLand ? LOCTEXT("WithLife", "With the first herbivores") : LOCTEXT("NoLand", "No life at the start: raise some land, then release animals"));
	SetText(StartText, bModel ? LOCTEXT("StartModel", "Start again from this world") : bChallenge ? LOCTEXT("StartChallenge", "Take up the challenge") : LOCTEXT("StartWorld", "Start"));
	DeleteButton->GetParent()->SetVisibility(bModel ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	SetText(DeleteText, bConfirmDelete ? LOCTEXT("DeleteSure", "Delete for good?") : LOCTEXT("DeleteModel", "Delete this model"));

	TArray<FText> Lines;
	if (bModel)
	{
		SetText(Heading, FText::FromString(C->Model.Name));
		Lines.Add(FText::Format(LOCTEXT("ModelDescription", "A planet you shaped: {0} of land in {1} {1}|plural(one=piece,other=pieces), kept on {2}."), FText::AsPercent(C->Model.LandShare), C->Model.Lands, FText::AsDate(C->Model.SavedAt, EDateTimeStyle::Short)));
		Lines.Add(LOCTEXT("ModelKeeps", "Its relief, its sea level and the settings of climate and soil come back. Plants grow again, and other lives begin: resuming a saved game is another matter (Resume, in the menu)."));
	}
	else
	{
		const FEvoStartWorld* World = Level->FindStart(C->World);
		SetText(Heading, World ? World->Name : Level->Title);
		Lines.Add(World ? World->Description : Level->Description);
	}
	if (bChallenge) { Lines.Add(DescribeRules(*Level)); }
	else if (FreeCheck->IsChecked()) { Lines.Add(LOCTEXT("FreeChosen", "Free evolution: no research tree, every gene and every tool from the start. Its records are kept apart.")); }
	else { Lines.Add(LOCTEXT("TreeChosen", "No restriction: every editing tool is free, powers cost divine energy, and the research tree opens traits and new things to place.")); }

	const UEvoSaveSubsystem* Saves = GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>();
	FEvoGameRecord Start;
	const FEvoGameSetup Setup = GetChosenSetup();
	Start.Level = Level->GetFName();
	Start.World = Setup.World;
	Start.Seed = Seed;
	Start.bFreeEvolution = Setup.bFreeEvolution;
	Start.bWithLife = Setup.bWithLife;
	if (bModel)
	{
		Start.ModelPrint = C->Model.Print;
		Start.World = C->Model.World;
	}
	const TArray<FEvoGameRecord> Records = Saves->GetRecords(Start);
	if (Records.IsEmpty()) { Lines.Add(LOCTEXT("NoRecord", "Seed: the same number gives the same planet. You have not played this one yet.")); }
	else { Lines.Add(FText::Format(LOCTEXT("BestRecord", "Your best game on this very planet: {0}."), DescribeRecord(Records[0]))); }
	if (const FEvoSaveSummary* Old = Saves->GetSummary(Saves->GetSlotFor(Level)))
	{
		Lines.Add(FText::Format(bChallenge ? LOCTEXT("ReplacesChallenge", "The saved challenge ({0} min) will be replaced at the first save. Your sandbox keeps its own save.") : LOCTEXT("ReplacesSandbox", "The saved sandbox ({0} min) will be replaced at the first save."), FMath::RoundToInt(Old->Minutes)));
	}
	SetText(Description, FText::Join(FText::FromString(TEXT("\n\n")), Lines));
}

void UEvoNewGameWidget::HandleStart()
{
	if (auto* Instance = Cast<UEvoGameInstance>(GetGameInstance()); Instance && Current())
	{
		Instance->StartGame(GetLevel(), GetChosenSetup(), Current()->Kind == EKind::Model ? Current()->Model.Slot : FString());
	}
}

void UEvoNewGameWidget::HandleBack()
{
	SetVisibility(ESlateVisibility::Collapsed);
	OnClosed.ExecuteIfBound();
}

void UEvoNewGameWidget::HandleDelete()
{
	if (!Current() || Current()->Kind != EKind::Model) { return; }
	if (!bConfirmDelete) { bConfirmDelete = true; Refresh(); return; }
	GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>()->DeleteModel(Current()->Model.Slot);
	bConfirmDelete = false;
	Gather();
	HandleChoice(Chosen);
}

#undef LOCTEXT_NAMESPACE
