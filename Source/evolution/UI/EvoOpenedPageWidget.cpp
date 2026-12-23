// Evolution — what a chosen node changes.

#include "UI/EvoOpenedPageWidget.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoNewsSubsystem.h"
#include "UI/EvoPortraitDisc.h"
#include "UI/EvoResearchTell.h"
#include "UI/EvoUIStyle.h"
#include "Core/EvoPlayerController.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "EvoResearchWords"

void UEvoOpenedPageWidget::NativeConstruct()
{
	WatchButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleWatch);
	AgainButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleAgain);
	const FVector2f Stops[] = { { 0.f, 0.f }, { 0.5f, 0.6f }, { 1.f, 0.92f } };
	FSlateBrush Brush;
	Brush.SetResourceObject(MakeFade(UEvoUIStyle::Get().Night, Stops));
	Shade->SetBrush(Brush);
	Super::NativeConstruct();
}

void UEvoOpenedPageWidget::ShowSubject(int32 Subject)
{
	Node = Subject;
	Carrier = INDEX_NONE;
	Open();
}

FName UEvoOpenedPageWidget::GetWatched() const
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const UEvoResearchTree* Tree = Simulation ? Simulation->GetResearchTree() : nullptr;
	if (!Tree || !Tree->Nodes.IsValidIndex(Node)) { return NAME_None; }
	const TArray<FName> Traits = EvoResearchTell::GetTraits(Tree->Nodes[Node]);
	// The first of its traits nobody has: hands are followed by the forms of body.
	for (const FName Trait : Traits)
	{
		const FEvoTraitSpread* Spread = Simulation->GetResearch().Traits.FindByPredicate([Trait](const FEvoTraitSpread& T) { return T.Trait == Trait; });
		if (Spread && Spread->AppearedTime < 0.f) { return Trait; }
	}
	return Traits.IsEmpty() && Tree->Nodes[Node].BodyOperations.Contains(EEvoBodyOperation::Terminal) && !Simulation->GetLifeRegistry().FindMilestone(TEXT("PrehensileHands"), EEvoMilestoneStage::Appearance) ? FName(TEXT("PrehensileHands")) : NAME_None;
}

void UEvoOpenedPageWidget::Refresh()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const UEvoResearchTree* Tree = Simulation && Simulation->HasWorld() ? Simulation->GetResearchTree() : nullptr;
	if (!IsOpen() || !Tree || !Tree->Nodes.IsValidIndex(Node)) { return; }
	const FEvoResearchNode& One = Tree->Nodes[Node];
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	Carrier = EvoResearchTell::FindCarrier(*Simulation, One, Carrier);
	if (Carrier != INDEX_NONE) { Portrait->ShowCreature(Carrier); }
	const bool bPortrait = Carrier != INDEX_NONE && Portrait->IsShown();
	SetShown(Portrait, bPortrait);
	SetShown(NodeSign, !bPortrait);
	NodeSign->SetBrushFromTexture(Style.FindSign(One.Sign));
	NodeSign->SetDesiredSizeOverride(FVector2D(92.));
	SetText(TitleText, One.Opened.IsEmpty() ? One.DisplayName : One.Opened);

	const TArray<FName> Traits = EvoResearchTell::GetTraits(One);
	const bool bBody = !Traits.IsEmpty() || !One.BodyOperations.IsEmpty();
	const int32 Tool = EvoResearchTell::FindTool(this, One);
	int32 Living = Traits.IsEmpty() && bBody ? EvoResearchTell::CountHands(*Simulation) : 0;
	for (const FName Trait : Traits)
	{
		const FEvoTraitSpread* Spread = Simulation->GetResearch().Traits.FindByPredicate([Trait](const FEvoTraitSpread& T) { return T.Trait == Trait; });
		if (Spread) { Living = FMath::Max(Living, Spread->Living); }
	}
	const FText ToolName = Tool != INDEX_NONE ? GetPowers()->GetAvailablePowers()[Tool]->DisplayName : FText::GetEmpty();
	const FText Story = !bBody ? FText::GetEmpty() : Living > 0 ? FText::Format(LOCTEXT("AlreadyHave", "{0} {0}|plural(one=animal has it already.,other=animals have it already.)"), Living)
		: LOCTEXT("FirstByChance", "Nobody has it yet. The first time will come by chance, in a newborn.");
	const FText Place = Tool == INDEX_NONE ? FText::GetEmpty() : FText::Format(LOCTEXT("NewTool", "A new tool: {0}."), ToolName);
	SetText(StoryText, Story.IsEmpty() ? Place : Place.IsEmpty() ? Story : FText::Format(LOCTEXT("TwoSentences", "{0} {1}"), Story, Place));

	// ---- To be told of the first one; or the tool, when there is nobody to wait for
	const FName Watched = GetWatched();
	UEvoNewsSubsystem* News = UEvoNewsSubsystem::Get(this);
	const bool bAsked = News && !Watched.IsNone() && News->IsWatched(Watched);
	const bool bWatch = !Watched.IsNone() && Living == 0;
	SetText(WatchText, bWatch ? (bAsked ? LOCTEXT("Watching", "You will be told") : LOCTEXT("Watch", "Tell me when the first one comes")) : FText::Format(LOCTEXT("TakeTool", "Take the tool: {0}"), ToolName));
	SetShown(WatchButton->GetParent(), bWatch || Tool != INDEX_NONE);
	WatchButton->SetIsEnabled(!bAsked);
	SetShown(AgainButton->GetParent(), Simulation->GetResearch().Choices > 0);
}

void UEvoOpenedPageWidget::HandleWatch()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const AEvoPlayerController* Controller = GetEvoController();
	const FName Watched = GetWatched();
	if (UEvoNewsSubsystem* News = UEvoNewsSubsystem::Get(this); News && !Watched.IsNone()) { News->Watch(Watched); RefreshNow(); return; }
	const UEvoResearchTree* Tree = Simulation ? Simulation->GetResearchTree() : nullptr;
	const int32 Tool = Tree && Tree->Nodes.IsValidIndex(Node) ? EvoResearchTell::FindTool(this, Tree->Nodes[Node]) : INDEX_NONE;
	if (Tool != INDEX_NONE && Controller && Controller->GetHUDWidget()) { Controller->GetHUDWidget()->TakeTool(Tool); }
}

void UEvoOpenedPageWidget::HandleAgain()
{
	if (const AEvoPlayerController* Controller = GetEvoController(); Controller && Controller->GetHUDWidget()) { UEvoHUDWidget* Hud = Controller->GetHUDWidget(); Hud->ClosePages(); Hud->ShowIdeas(true); }
}

#undef LOCTEXT_NAMESPACE
