// Evolution — "Your planet".

#include "UI/EvoPlanetViewWidget.h"
#include "UI/EvoCensusSubsystem.h"
#include "UI/EvoIdButton.h"
#include "UI/EvoPageWidget.h"
#include "UI/EvoPauseMenuWidget.h"
#include "Narrative/EvoTell.h"
#include "UI/EvoTrack.h"
#include "UI/EvoUIStyle.h"
#include "Game/EvoPhotoSubsystem.h"
#include "Game/EvoPlayerController.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Research/EvoResearchTree.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "EvoGame"

void UEvoPlanetViewWidget::NativeConstruct()
{
	FollowParent();
	ModelButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleModel);
	RestartButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleRestart);
	RulesButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleRules);
	for (int32 I = 0; I < MaxGames; ++I) { if (auto* One = Named<UEvoIdButton>(TEXT("Game"), I)) { One->Id = I; One->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleGame); } }
	const FVector2f Stops[] = { { 0.f, 0.f }, { 0.45f, 0.6f }, { 1.f, 0.94f } };
	FSlateBrush Brush;
	Brush.SetResourceObject(UEvoPageWidget::MakeFade(UEvoUIStyle::Get().Night, Stops));
	Ground->SetBrush(Brush);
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
	FSlateBrush Brush;
	Brush.SetResourceObject(UEvoPageWidget::MakeVeil(UEvoUIStyle::Get().Night, FVector2f(0.5f, 0.475f), FVector2f(0.57f * float(Size.Y / Size.X), 0.485f), 0.94f));
	Veil->SetBrush(Brush);
	const float Room = LastWidth - 2.f * 490.f;
	NameFrame->SetMaxDesiredWidth(Room);
	CountFrame->SetMaxDesiredWidth(Room);
}

void UEvoPlanetViewWidget::RunAction(FName Command, int32 Value)
{
	AEvoPlayerController* Controller = GetEvoController();
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	UEvoSaveSubsystem* Saves = GetGameInstance() ? GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>() : nullptr;
	if (!Simulation || !Saves) { return; }
	if (Command == TEXT("Restart"))
	{
		// Same question and same rule as in the pause menu: the world of now is kept apart first. The new world closes the book.
		if (Controller) { Controller->OpenPauseMenu(EEvoPauseQuestion::Restart); }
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
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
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
		SetText(Named<UTextBlock>(TEXT("Count"), I), Values[I]);
		SetText(Named<UTextBlock>(TEXT("Word"), I), Words[I]);
	}
	ShowGoals(*Simulation);
	ShowGames(*Simulation);
}

void UEvoPlanetViewWidget::ShowGoals(const UEvoSimulationSubsystem& Simulation)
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
	OutcomeTitle->SetColorAndOpacity(FSlateColor(Games[0].Record.Outcome == EEvoGameOutcome::Lost ? Style.Ember : Style.Glacier));
	const bool bClock = bChallenge && !bDecided && Level->Challenge.MinutesLimit > 0.f;
	SetShown(LeftText, bClock);
	if (bClock) { SetText(LeftText, FText::Format(LOCTEXT("TimeLeft", "{0} min left"), FMath::Max(0, FMath::CeilToInt(Level->Challenge.MinutesLimit - Simulation.GetSimTime() / 60.f)))); }
	SetShown(RulesButton->GetParent(), bChallenge);
	SetText(RulesWord, bRules ? LOCTEXT("RulesHide", "The games played here") : LOCTEXT("RulesShow", "The rules"));

	for (int32 I = 0; I < MaxGoals; ++I)
	{
		SetShown(Named<UWidget>(TEXT("Goal"), I), Goals.IsValidIndex(I));
		if (!Goals.IsValidIndex(I)) { continue; }
		const FEvoGoalLine& Goal = Goals[I];
		const bool bReached = Goal.State == EEvoGoalState::Reached, bLater = Goal.State == EEvoGoalState::Later, bMissed = Goal.State == EEvoGoalState::Missed;
		if (UImage* Disc = Named<UImage>(TEXT("GoalDisc"), I))
		{
			FSlateBrush Brush = UEvoUIStyle::MakeBox(bReached ? Style.Ivory : FLinearColor::Transparent, 17.f, bReached ? Style.Ivory : bMissed ? Style.Ember : bLater ? Style.Line : UEvoUIStyle::WithAlpha(Style.Glacier, Goal.State == EEvoGoalState::Bonus ? 0.55f : 1.f), 1.5f);
			Brush.ImageSize = FVector2D(34., 34.);
			Disc->SetBrush(Brush);
		}
		if (UImage* Sign = Named<UImage>(TEXT("GoalSign"), I))
		{
			SetShown(Sign, bReached || bLater);
			Sign->SetBrushResourceObject(Style.FindSign(bReached ? TEXT("Check") : TEXT("Lock")));
			Sign->SetColorAndOpacity(bReached ? Style.Night.CopyWithNewOpacity(1.f) : Style.Quiet);
		}
		if (UTextBlock* Text = Named<UTextBlock>(TEXT("GoalTitle"), I))
		{
			SetText(Text, Goal.Title);
			Text->SetColorAndOpacity(FSlateColor(bLater ? Style.Quiet : Style.Ivory));
		}
		UTextBlock* Under = Named<UTextBlock>(TEXT("GoalLine"), I);
		SetText(Under, Goal.Line);
		SetShown(Under, !Goal.Line.IsEmpty());
		if (UEvoTrack* Bar = Named<UEvoTrack>(TEXT("GoalBar"), I))
		{
			Bar->Fill = bMissed ? Style.Ember : Style.Glacier;
			SetShown(Bar->GetParent(), Goal.Progress >= 0.f);
			Bar->SetValue(FMath::Max(Goal.Progress, 0.f));
		}
	}
}

void UEvoPlanetViewWidget::ShowGames(const UEvoSimulationSubsystem& Simulation)
{
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const UEvoLevelDefinition* Level = Simulation.GetLevel();
	bRules &= Level && Level->Challenge.bEnabled;
	SetShown(GamesBox, !bRules);
	SetShown(RulesBox, bRules);
	if (bRules) { SetText(RulesText, EvoGameTell::Rules(*Level)); }
	for (int32 I = 0; I < MaxGames; ++I)
	{
		SetShown(Named<UWidget>(TEXT("GameBox"), I), Games.IsValidIndex(I));
		if (!Games.IsValidIndex(I)) { continue; }
		const FEvoGameLine& Game = Games[I];
		if (UTextBlock* Text = Named<UTextBlock>(TEXT("GameName"), I)) { SetText(Text, Game.Name); Text->SetColorAndOpacity(FSlateColor(I == Chosen ? Style.Ivory : Style.Quiet)); }
		SetText(Named<UTextBlock>(TEXT("GameLine"), I), Game.Line);
		if (UEvoTrack* Bar = Named<UEvoTrack>(TEXT("GameBar"), I)) { Bar->Fill = Game.bNow ? Style.Glacier : Style.Ivory; Bar->SetValue(Game.Share); }
	}

	// ---- The path and the numbers of the one chosen
	const FEvoGameLine& Game = Games[Chosen];
	const UEvoResearchTree* Tree = Simulation.GetLevel() ? Simulation.GetLevel()->ResearchTree.Get() : nullptr;
	const TArray<FName>& Path = Game.Record.Choices;
	SetText(PathTitle, Game.bNow ? LOCTEXT("PathNow", "The path of this game") : LOCTEXT("PathThen", "The path of that game"));
	const int32 Shown = FMath::Min(Path.Num(), MaxSigns);
	for (int32 I = 0; I < MaxSigns; ++I)
	{
		UImage* Sign = Named<UImage>(TEXT("PathSign"), I);
		SetShown(Named<UWidget>(TEXT("PathBox"), I), I < Shown);
		const FEvoResearchNode* Node = I < Shown && Tree ? Tree->FindNode(Path[I]) : nullptr;
		if (Sign && Node) { Sign->SetBrushResourceObject(Style.FindSign(Node->Sign)); }
	}
	const FText Note = Game.bFree ? LOCTEXT("PathFree", "Free evolution: no path to choose.") : Path.IsEmpty() ? LOCTEXT("PathNone", "Nothing chosen yet.")
		: Path.Num() > Shown ? FText::Format(LOCTEXT("PathMore", "and {0} more"), Path.Num() - Shown) : FText::GetEmpty();
	SetText(PathNote, Note);
	SetShown(PathNote, !Note.IsEmpty());
	const TArray<FText> Numbers = EvoGameTell::Numbers(this, Simulation, Game);
	for (int32 I = 0; I < MaxNumbers; ++I)
	{
		UTextBlock* Text = Named<UTextBlock>(TEXT("Number"), I);
		SetText(Text, Numbers.IsValidIndex(I) ? Numbers[I] : FText::GetEmpty());
		SetShown(Text, Numbers.IsValidIndex(I));
	}
}

bool UEvoPlanetViewWidget::ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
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
	const TArray<FName>& Path = Games[Chosen].Record.Choices;
	const UEvoResearchTree* Tree = Simulation->GetLevel() ? Simulation->GetLevel()->ResearchTree.Get() : nullptr;
	for (int32 I = 0; I < FMath::Min(Path.Num(), MaxSigns); ++I)
	{
		const FEvoResearchNode* Node = Tree ? Tree->FindNode(Path[I]) : nullptr;
		if (!Node || !Under(Named<UWidget>(TEXT("PathBox"), I))) { continue; }
		OutTip.Title = Node->DisplayName;
		OutTip.Body = Node->Brief;
		// The minute is known for the game being played only.
		const TArray<float>& Times = Simulation->GetResearch().NodeTimes;
		if (Games[Chosen].bNow && Times.IsValidIndex(I)) { OutTip.Note = FText::Format(LOCTEXT("TipMinute", "Minute {0}"), FMath::FloorToInt(Times[I] / 60.f)); }
		return true;
	}
	if (Games[Chosen].bNow && Under(Named<UWidget>(TEXT("Number"), 3)))
	{
		OutTip.Title = LOCTEXT("TipLastMinute", "The last minute");
		OutTip.Body = EvoGameTell::LastMinute(this);
		return true;
	}
	return false;
}

#undef LOCTEXT_NAMESPACE
