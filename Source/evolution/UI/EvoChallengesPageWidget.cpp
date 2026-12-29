// Evolution — the challenges.

#include "UI/EvoChallengesPageWidget.h"
#include "UI/EvoGameTell.h"
#include "UI/EvoGlobeDisc.h"
#include "UI/EvoUIStyle.h"
#include "Core/EvoGameInstance.h"
#include "Core/EvoSettings.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoPlanetPreview.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Save/EvoSaveSubsystem.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"

#define LOCTEXT_NAMESPACE "EvoChallenges"

// ------------------------------------------------------------------------------------------------ A poster

void UEvoChallengeCardWidget::NativeConstruct()
{
	GoButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleGo);
	AgainButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleAgain);
	RulesButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleRules);
	RulesClose->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleRules);
	Super::NativeConstruct();
}

void UEvoChallengeCardWidget::Show(UEvoLevelDefinition* InLevel, UTexture2D* InGlobe)
{
	if (InLevel != Level) { bRules = false; }
	Level = InLevel;
	Globe = InGlobe;
	RefreshNow();
}

void UEvoChallengeCardWidget::Refresh()
{
	if (!Level) { return; }
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	SetText(TitleText, Level->Title);
	SetText(BriefText, Level->Brief.IsEmpty() ? Level->Description : Level->Brief);
	UTexture2D* Picture = Level->Poster.LoadSynchronous();
	if (Picture && Poster->GetBrush().GetResourceObject() != Picture)
	{
		FSlateBrush Brush = Poster->GetBrush();
		Brush.SetResourceObject(Picture);
		Poster->SetBrush(Brush);
	}
	Poster->SetColorAndOpacity(Picture ? FLinearColor::White : UEvoUIStyle::WithAlpha(Style.Veil, 0.5f));
	SetShown(PosterGlobe, !Picture);
	if (!Picture) { PosterGlobe->SetMap(Globe); PosterGlobe->SetView(0.f, 14.f); }

	const TArray<FEvoFact> Facts = EvoGameTell::Facts(*Level);
	for (int32 I = 0; I < MaxFacts; ++I)
	{
		SetShown(Named<UWidget>(TEXT("FactBox"), I), Facts.IsValidIndex(I));
		if (!Facts.IsValidIndex(I)) { continue; }
		SetText(Named<UTextBlock>(TEXT("FactText"), I), Facts[I].Text);
		if (UImage* Sign = Named<UImage>(TEXT("FactSign"), I)) { Sign->SetBrushResourceObject(Style.FindSign(Facts[I].Sign)); }
	}

	// ---- Under way somewhere: the planet played last
	const UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this);
	const FEvoPlanetEntry* Running = nullptr;
	const FSoftObjectPath Path(Level);
	if (Planets)
	{
		for (const FEvoPlanetEntry* Entry : Planets->GetPlanets())
		{
			const FEvoMomentCard* Last = Entry->GetNewest();
			if (Entry->Level == Path && Last && Last->Setup.Outcome == EEvoGameOutcome::Running && (!Running || Entry->PlayedAt > Running->PlayedAt)) { Running = Entry; }
		}
	}
	Planet = Running ? Running->Id : 0;
	Moment = Running ? Running->GetNewest()->Number : 0;

	// ---- What was done before
	FEvoGameRecord Same;
	Same.Level = Level->GetFName();
	Same.Seed = Level->Seed;
	const UEvoSaveSubsystem* Saves = GetGameInstance()->GetSubsystem<UEvoSaveSubsystem>();
	const TArray<FEvoGameRecord> Records = Saves ? Saves->GetRecords(Same) : TArray<FEvoGameRecord>();
	const FEvoGameRecord* Best = Records.FindByPredicate([](const FEvoGameRecord& R) { return R.Outcome != EEvoGameOutcome::Running; });
	SetText(GoText, Running ? LOCTEXT("Resume", "Resume") : Best ? LOCTEXT("TryAgain", "Try again") : LOCTEXT("TakeUp", "Take it up"));
	const bool bSolid = Running || Best;
	GoButton->SetStyle(Style.MakeButton(bSolid ? EEvoButtonLook::Solid : EEvoButtonLook::Line, FMargin(33.f, 0.f)));
	GoText->SetColorAndOpacity(FSlateColor(bSolid ? Style.Night : Style.Ivory));
	SetShown(AgainButton, Running != nullptr);
	SetText(RecordText, Running ? FText::Format(LOCTEXT("Under", "minute {0}"), FMath::FloorToInt32(Running->GetNewest()->Seconds / 60.f)) : !Best ? LOCTEXT("Never", "Not tried yet")
		: Best->Outcome == EEvoGameOutcome::Won ? FText::Format(LOCTEXT("Won", "Won in {0} min"), FMath::CeilToInt32(Best->EndMinutes))
		: Best->LivingIndividuals > 0 ? FText::Format(LOCTEXT("Record", "Your record: {0} alive"), FText::AsNumber(Best->LivingIndividuals)) : FText::Format(LOCTEXT("RecordTime", "Your record: {0} min"), FMath::FloorToInt32(Best->EndMinutes)));
	RecordText->SetColorAndOpacity(FSlateColor(Best || Running ? Style.Ivory : Style.Quiet));

	SetShown(RulesPart, bRules);
	SetShown(RulesButton, !bRules);
	if (bRules) { SetText(RulesBody, EvoGameTell::Rules(*Level)); }
}

// ------------------------------------------------------------------------------------------------ The page

void UEvoChallengesPageWidget::NativeConstruct()
{
	BeforeButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleBefore);
	AfterButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleAfter);
	for (int32 I = 0; I < MaxCards; ++I) { if (UEvoChallengeCardWidget* Card = GetCard(I)) { Card->OnGo = [this](UEvoChallengeCardWidget& One, bool bResume) { Go(One, bResume); }; } }
	Super::NativeConstruct();
}

UEvoChallengeCardWidget* UEvoChallengesPageWidget::GetCard(int32 Index) const { return Named<UEvoChallengeCardWidget>(TEXT("Card"), Index); }

int32 UEvoChallengesPageWidget::GetNumShown() const
{
	const float Wide = float(GetCachedGeometry().GetLocalSize().X);
	return Wide <= 0.f ? MaxCards : FMath::Clamp(FMath::FloorToInt32((Wide - 96.f + 36.f) / 620.f), 1, int32(MaxCards));
}

void UEvoChallengesPageWidget::OnOpened()
{
	Levels.Reset();
	for (const TSoftObjectPtr<UEvoLevelDefinition>& One : UEvoProjectSettings::Get().Challenges) { if (UEvoLevelDefinition* Level = One.LoadSynchronous()) { Levels.Add(Level); } }
	Globes.SetNum(Levels.Num());
	First = 0;
	Said = FText::GetEmpty();
}

bool UEvoChallengesPageWidget::GoBack()
{
	for (int32 I = 0; I < MaxCards; ++I) { UEvoChallengeCardWidget* Card = GetCard(I); if (Card && Card->IsVisible() && Card->ShowsRules()) { Card->SetRules(false); return true; } }
	return false;
}

void UEvoChallengesPageWidget::Scroll(int32 By)
{
	First = FMath::Clamp(First + By, 0, FMath::Max(0, Levels.Num() - GetNumShown()));
	RefreshNow();
}

bool UEvoChallengesPageWidget::Choose(const FString& Key)
{
	const int32 Index = Levels.IndexOfByPredicate([&Key](const UEvoLevelDefinition* L) { return L && L->GetName().Contains(Key); });
	if (Index == INDEX_NONE) { return false; }
	First = FMath::Clamp(First, FMath::Max(0, Index - GetNumShown() + 1), Index);
	RefreshNow();
	return true;
}

void UEvoChallengesPageWidget::Refresh()
{
	if (!IsOpen()) { return; }
	const int32 Shown = GetNumShown();
	First = FMath::Clamp(First, 0, FMath::Max(0, Levels.Num() - Shown));
	for (int32 I = 0; I < MaxCards; ++I)
	{
		UEvoChallengeCardWidget* Card = GetCard(I);
		const int32 Index = First + I;
		const bool bThere = I < Shown && Levels.IsValidIndex(Index);
		SetShown(Card, bThere);
		if (Card && bThere) { Card->Show(Levels[Index], Globes[Index]); }
	}
	SetShown(BeforeButton, First > 0);
	SetShown(AfterButton, First + Shown < Levels.Num());
	SetText(SaidText, Said);
}

bool UEvoChallengesPageWidget::IsSettled() const { return Painting == INDEX_NONE && !Globes.Contains(nullptr); }

void UEvoChallengesPageWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	TActorIterator<AEvoPlanet> Planet(GetWorld());
	if (!IsOpen() || !Planet) { return; }
	if (!Painter) { Painter = NewObject<UEvoPlanetPreview>(this); }
	Painter->Update(*Planet);
	if (Painting != INDEX_NONE && Painter->IsSettled())
	{
		if (Globes.IsValidIndex(Painting)) { Globes[Painting] = Painter->GetMap(); }
		Painting = INDEX_NONE;
		RefreshNow();
	}
	const int32 Next = Painting == INDEX_NONE ? Globes.IndexOfByKey(nullptr) : INDEX_NONE;
	if (!Levels.IsValidIndex(Next)) { return; }
	Painting = Next;
	Painter->UseMap(nullptr);
	FEvoGameSetup Setup;
	Setup.Seed = Levels[Next]->Seed;
	Painter->Ask(Levels[Next], Setup);
}

void UEvoChallengesPageWidget::Go(UEvoChallengeCardWidget& Card, bool bResume)
{
	UEvoGameInstance* Game = GetGameInstance<UEvoGameInstance>();
	UEvoLevelDefinition* Level = Card.GetLevel();
	if (!Game || !Level) { return; }
	TWeakObjectPtr<UEvoChallengesPageWidget> Self = this;
	if (bResume) { Game->TravelTo(Card.GetPlanet(), Card.GetMoment(), EEvoMomentKind::Auto, [Self](const FText& Why) { if (Self.IsValid()) { Self->Say(Why); } }); return; }
	FEvoGameSetup Setup;
	Setup.Seed = Level->Seed;
	FEvoJourney Where;
	Where.Place = Level->Title;
	Where.Sentence = Level->Brief.IsEmpty() ? Level->Description : Level->Brief;
	const int32 Index = Levels.IndexOfByKey(Level);
	if (Globes.IsValidIndex(Index)) { Where.Globe = TStrongObjectPtr<UTexture2D>(Globes[Index]); }
	Game->TravelToNew(Level, Setup, FString(), Where, [Self](const FText& Why) { if (Self.IsValid()) { Self->Say(Why); } });
}

#undef LOCTEXT_NAMESPACE
