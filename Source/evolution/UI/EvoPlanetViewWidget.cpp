// Evolution — "Your planet".

#include "UI/EvoPlanetViewWidget.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UI/Kit/EvoLayout.h"
#include "UI/Kit/EvoRows.h"
#include "UI/EvoCensusSubsystem.h"
#include "UI/Kit/EvoIdButton.h"
#include "UI/EvoPageWidget.h"
#include "UI/EvoPauseMenuWidget.h"
#include "Narrative/EvoTell.h"
#include "UI/EvoTrack.h"
#include "UI/EvoUIStyle.h"
#include "Planet/EvoPhotoSubsystem.h"
#include "UI/EvoScreensComponent.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Research/EvoResearchTree.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoSimulation.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "EvoGame"

void UEvoPlanetViewWidget::DeclareLayout(FEvoLayoutReader& Layout)
{
	Layout.Rows(GET_MEMBER_NAME_CHECKED(ThisClass, GoalList), 8, GoalRows);
	Layout.Rows(GET_MEMBER_NAME_CHECKED(ThisClass, GamesBox), 5, GameRows);
	Layout.Rows(GET_MEMBER_NAME_CHECKED(ThisClass, CountPart), 3, CountRows);
	Layout.Rows(GET_MEMBER_NAME_CHECKED(ThisClass, GamesBox), 4, NumberRows);
	Layout.Rows(GET_MEMBER_NAME_CHECKED(ThisClass, Path), MaxSigns, PathRows);
}

void UEvoPlanetViewWidget::NativeConstruct()
{
	FollowParent();
	ModelButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleModel);
	RestartButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleRestart);
	RulesButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleRules);
	for (int32 I = 0; I < MaxGames; ++I) { if (UEvoIdButton* One = GameRows[I]->Button) { One->Id = I; One->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleGame); } }
	Super::NativeConstruct();
}

void UEvoPlanetViewWidget::OnEntered()
{
	Answer = FText::GetEmpty();
	bRules = false;
	bHere = true;
}

void UEvoPlanetViewWidget::OnLeft()
{
	bHere = false;
	HoldLight(false);
}

bool UEvoPlanetViewWidget::GoBack()
{
	if (!bRules) { return false; }
	bRules = false;
	return true;
}

void UEvoPlanetViewWidget::HoldLight(bool bHold)
{
	if (!bHold && !bLight) { return; }
	bLight = bHold;
	if (const UEvoPhotoSubsystem* Photos = GetWorld() ? GetWorld()->GetSubsystem<UEvoPhotoSubsystem>() : nullptr) { Photos->HoldSun(bHold); }
}

void UEvoPlanetViewWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	// The side that faces the player is in the light, whatever the hour there: the sun goes back to its own place with the page.
	if (bHere) { HoldLight(true); }
	const FVector2D Size = Geometry.GetLocalSize();
	if (Size.X <= 1. || Size.Y <= 1. || float(Size.X) == LastWidth) { return; }
	LastWidth = float(Size.X);
	// Round on the screen, whatever its shape: clear as far as the edge of the planet, night beyond.
	if (UMaterialInstanceDynamic* Hole = Veil->GetDynamicMaterial()) { Hole->SetVectorParameterValue(TEXT("Hole"), FLinearColor(0.5f, 0.475f, 0.57f * float(Size.Y / Size.X), 0.485f)); }
	const float Room = LastWidth - 2.f * 490.f;
	NameFrame->SetMaxDesiredWidth(Room);
	CountFrame->SetMaxDesiredWidth(Room);
}

void UEvoPlanetViewWidget::RunAction(FName Command, int32 Value)
{
	UEvoScreensComponent* Screens = GetScreens();
	const UEvoSimulation* Simulation = GetSimulation();
	UEvoSaveSubsystem* Saves = GetGameInstance() ? GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>() : nullptr;
	if (!Simulation || !Saves) { return; }
	if (Command == TEXT("Restart"))
	{
		// Same question and same rule as in the pause menu: the world of now is kept apart first. The new world closes the book.
		if (Screens)
		{
			Screens->OpenPause(EEvoPauseQuestion::Restart);
		}
	}
	else if (Command == TEXT("Model"))
	{
		const FString Name = FText::Format(LOCTEXT("ModelName", "{0}, minute {1}"), EvoGameTell::PlanetName(*Simulation), FMath::FloorToInt(Simulation->GetSimTime() / 60.f)).ToString();
		Answer = Saves->SaveModel(this, Name) ? FText::Format(LOCTEXT("ModelKept", "Kept as “{0}”: relief, sea and settings, without the life. It waits for you in New planet."), FText::FromString(Name))
			: LOCTEXT("ModelFull", "Could not keep it: delete a model first in New planet.");
	}
	else if (Command == TEXT("Game")) { Chosen = Value; bRules = false; }
	else if (Command == TEXT("Rules")) { bRules = Value != 0; }
}

void UEvoPlanetViewWidget::Refresh()
{
	const UEvoSimulation* Simulation = GetSimulation();
	const UEvoSaveSubsystem* Saves = GetGameInstance() ? GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>() : nullptr;
	if (!Simulation || !Simulation->HasWorld() || !Saves) { return; }
	Goals = EvoGameTell::Goals(this, *Simulation);
	Games = EvoGameTell::Games(*Simulation, *Saves, MaxGames);
	Chosen = FMath::Clamp(Chosen, 0, Games.Num() - 1);

	SetText(NameText, EvoGameTell::PlanetName(*Simulation));
	SetText(KickerText, EvoGameTell::Origin(*Simulation));
	SetText(SeedText, EvoGameTell::Seed(*Simulation));
	SetText(AnswerText, Answer.IsEmpty() ? LOCTEXT("KeptFirst", "This game will be kept.") : Answer);

	// ---- Three numbers, counted like the line of the species
	UEvoCensusSubsystem* Census = UEvoCensusSubsystem::Get(this);
	int32 Living = 0, Animals = 0;
	if (Census) { for (const FEvoSpeciesReading& One : Census->GetLiving()) { Living += One.Count > 0; Animals += One.Count; } }
	const int32 Minutes = FMath::FloorToInt(Simulation->GetSimTime() / 60.f), Year = Simulation->GetYear();
	const FText Values[] = { FText::AsNumber(Minutes), FText::AsNumber(Living), FText::AsNumber(Animals) };
	const FText Words[] = { Year > 1 ? FText::Format(LOCTEXT("MinutesYear", "{0}|plural(one=minute,other=minutes), year {1}"), Minutes, Year) : FText::Format(LOCTEXT("Minutes", "{0}|plural(one=minute,other=minutes)"), Minutes),
		FText::Format(LOCTEXT("SpeciesTogether", "{0}|plural(one=species,other=species together)"), Living), FText::Format(LOCTEXT("Inhabitants", "{0}|plural(one=inhabitant,other=inhabitants)"), Animals) };
	for (int32 I = 0; I < 3; ++I)
	{
		SetText(CountRows[I]->Text, Values[I]);
		SetText(CountRows[I]->NoteText, Words[I]);
	}
	ShowGoals(*Simulation);
	ShowGames(*Simulation);
}

void UEvoPlanetViewWidget::ShowGoals(const UEvoSimulation& Simulation)
{
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const UEvoLevelDefinition* Level = Simulation.GetLevel();
	const bool bChallenge = Level && Level->Challenge.bEnabled;
	SetShown(GoalPart, !Goals.IsEmpty() || bChallenge);

	FText Title, Line;
	const bool bDecided = EvoGameTell::Outcome(Games[0].Record, Title, Line);
	SetShown(OutcomeTitle, bDecided);
	SetShown(OutcomeText, bDecided);
	SetText(OutcomeTitle, Title);
	SetText(OutcomeText, Line);
	EvoKit::SetTone(OutcomeTitle, Games[0].Record.Outcome == EEvoGameOutcome::Lost ? EEvoTone::Ember : EEvoTone::Glacier);
	const bool bClock = bChallenge && !bDecided && Level->Challenge.MinutesLimit > 0.f;
	SetShown(LeftText, bClock);
	if (bClock) { SetText(LeftText, FText::Format(LOCTEXT("TimeLeft", "{0} min left"), FMath::Max(0, FMath::CeilToInt(Level->Challenge.MinutesLimit - Simulation.GetSimTime() / 60.f)))); }
	SetShown(RulesButton->GetParent(), bChallenge);
	SetText(RulesWord, bRules ? LOCTEXT("RulesHide", "The games played here") : LOCTEXT("RulesShow", "The rules"));

	for (int32 I = 0; I < MaxGoals; ++I)
	{
		SetShown(GoalRows[I], Goals.IsValidIndex(I));
		if (!Goals.IsValidIndex(I)) { continue; }
		const FEvoGoalLine& Goal = Goals[I];
		const bool bReached = Goal.State == EEvoGoalState::Reached, bLater = Goal.State == EEvoGoalState::Later, bMissed = Goal.State == EEvoGoalState::Missed;
		if (UImage* Disc = Cast<UImage>(GoalRows[I]->Disc))
		{
			FSlateBrush Brush = UEvoUIStyle::MakeBox(bReached ? Style.Ivory : FLinearColor::Transparent, 17.f, bReached ? Style.Ivory : bMissed ? Style.Ember : bLater ? Style.Line : UEvoUIStyle::WithAlpha(Style.Glacier, Goal.State == EEvoGoalState::Bonus ? 0.55f : 1.f), 1.5f);
			Brush.ImageSize = FVector2D(34., 34.);
			Disc->SetBrush(Brush);
		}
		if (UImage* Sign = GoalRows[I]->Sign)
		{
			SetShown(Sign, bReached || bLater);
			Sign->SetBrushResourceObject(Style.FindSign(bReached ? TEXT("Check") : TEXT("Lock")));
			EvoKit::SetTone(Sign, bReached ? EEvoTone::Night : EEvoTone::Quiet);
		}
		if (UTextBlock* Text = GoalRows[I]->TitleText)
		{
			SetText(Text, Goal.Title);
			EvoKit::SetTone(Text, bLater ? EEvoTone::Quiet : EEvoTone::Ivory);
		}
		UTextBlock* Under = GoalRows[I]->LineText;
		SetText(Under, Goal.Line);
		SetShown(Under, !Goal.Line.IsEmpty());
		if (UEvoTrack* Bar = GoalRows[I]->Track)
		{
			Bar->Fill = bMissed ? Style.Ember : Style.Glacier;
			SetShown(Bar->GetParent(), Goal.Progress >= 0.f);
			Bar->SetValue(FMath::Max(Goal.Progress, 0.f));
		}
	}
}

void UEvoPlanetViewWidget::ShowGames(const UEvoSimulation& Simulation)
{
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const UEvoLevelDefinition* Level = Simulation.GetLevel();
	bRules &= Level && Level->Challenge.bEnabled;
	SetShown(GamesBox, !bRules);
	SetShown(RulesBox, bRules);
	if (bRules) { SetText(RulesText, EvoGameTell::Rules(*Level)); }
	for (int32 I = 0; I < MaxGames; ++I)
	{
		SetShown(GameRows[I], Games.IsValidIndex(I));
		if (!Games.IsValidIndex(I)) { continue; }
		const FEvoGameLine& Game = Games[I];
		if (UTextBlock* Text = GameRows[I]->NameText) { SetText(Text, Game.Name); EvoKit::SetTone(Text, I == Chosen ? EEvoTone::Ivory : EEvoTone::Quiet); }
		SetText(GameRows[I]->WordText, Game.Line);
		if (UEvoTrack* Bar = GameRows[I]->Track) { Bar->Fill = Game.bNow ? Style.Glacier : Style.Ivory; Bar->SetValue(Game.Share); }
	}

	// ---- The path and the numbers of the one chosen
	const FEvoGameLine& Game = Games[Chosen];
	const UEvoResearchTree* Tree = Simulation.GetLevel() ? Simulation.GetLevel()->ResearchTree.Get() : nullptr;
	const TArray<FName>& Choices = Game.Record.Choices;
	SetText(PathTitle, Game.bNow ? LOCTEXT("PathNow", "The path of this game") : LOCTEXT("PathThen", "The path of that game"));
	const int32 Shown = FMath::Min(Choices.Num(), MaxSigns);
	for (int32 I = 0; I < MaxSigns; ++I)
	{
		UImage* Sign = PathRows[I]->Sign;
		SetShown(PathRows[I], I < Shown);
		const FEvoResearchNode* Node = I < Shown && Tree ? Tree->FindNode(Choices[I]) : nullptr;
		if (Sign && Node) { Sign->SetBrushResourceObject(Style.FindSign(Node->Sign)); }
	}
	const FText Note = Game.bFree ? LOCTEXT("PathFree", "Free evolution: no path to choose.") : Choices.IsEmpty() ? LOCTEXT("PathNone", "Nothing chosen yet.")
		: Choices.Num() > Shown ? FText::Format(LOCTEXT("PathMore", "and {0} more"), Choices.Num() - Shown) : FText::GetEmpty();
	SetText(PathNote, Note);
	SetShown(PathNote, !Note.IsEmpty());
	const TArray<FText> Numbers = EvoGameTell::Numbers(this, Simulation, Game);
	for (int32 I = 0; I < MaxNumbers; ++I)
	{
		SetText(NumberRows[I]->Text, Numbers.IsValidIndex(I) ? Numbers[I] : FText::GetEmpty());
		SetShown(NumberRows[I], Numbers.IsValidIndex(I));
	}
}

bool UEvoPlanetViewWidget::ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const
{
	const UEvoSimulation* Simulation = GetSimulation();
	if (!Simulation || !Simulation->HasWorld() || !Games.IsValidIndex(Chosen)) { return false; }
	auto Under = [&](const UWidget* Widget) { if (!Widget || !Widget->IsVisible() || !IsUnder(Widget, ScreenPoint)) { return false; } OutAnchor = Widget->GetCachedGeometry(); return true; };
	if (Under(ModelButton))
	{
		OutTip.Title = LOCTEXT("TipModel", "A model of this planet");
		OutTip.Body = LOCTEXT("TipModelBody", "Its relief, its sea and its settings, without the life. Other games can start from it.");
		return true;
	}
	if (Under(RestartButton))
	{
		OutTip.Title = LOCTEXT("TipRestart", "The same planet, from the first day");
		OutTip.Body = LOCTEXT("GameFair", "Same relief, same seed, same first animals: with the same gestures at the same moments, the two games would be identical.");
		return true;
	}
	if (!GamesBox->IsVisible()) { return false; }
	const TArray<FName>& Choices = Games[Chosen].Record.Choices;
	const UEvoResearchTree* Tree = Simulation->GetLevel() ? Simulation->GetLevel()->ResearchTree.Get() : nullptr;
	for (int32 I = 0; I < FMath::Min(Choices.Num(), MaxSigns); ++I)
	{
		const FEvoResearchNode* Node = Tree ? Tree->FindNode(Choices[I]) : nullptr;
		if (!Node || !Under(PathRows[I])) { continue; }
		OutTip.Title = Node->DisplayName;
		OutTip.Body = Node->Brief;
		// The minute is known for the game being played only.
		const TArray<float>& Times = Simulation->GetResearch().NodeTimes;
		if (Games[Chosen].bNow && Times.IsValidIndex(I)) { OutTip.Note = FText::Format(LOCTEXT("TipMinute", "Minute {0}"), FMath::FloorToInt(Times[I] / 60.f)); }
		return true;
	}
	if (Games[Chosen].bNow && Under(NumberRows[3]->Text))
	{
		OutTip.Title = LOCTEXT("TipLastMinute", "The last minute");
		OutTip.Body = EvoGameTell::LastMinute(this);
		return true;
	}
	return false;
}

#undef LOCTEXT_NAMESPACE
