// Evolution — three ideas for this planet, today.

#include "UI/EvoIdeasPageWidget.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoIdButton.h"
#include "UI/EvoUIStyle.h"
#include "Core/EvoPhotoSubsystem.h"
#include "Core/EvoPlayerController.h"
#include "Creatures/EvoCreatureRendererComponent.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "EvoResearchWords"

void UEvoIdeasPageWidget::NativeConstruct()
{
	for (int32 I = 0; I < 3; ++I) { if (auto* Open_ = Named<UEvoIdButton>(TEXT("OpenButton"), I)) { Open_->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleOpen); } }
	TreeButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleTree);
	LaterButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleLater);
	const FVector2f Stops[] = { { 0.f, 0.9f }, { 0.75f, 0.25f }, { 1.f, 0.f } };
	for (int32 I = 0; I < 3; ++I)
	{
		if (auto* Light = Named<UImage>(TEXT("CardLight"), I)) { FSlateBrush Brush; Brush.SetResourceObject(MakeFade(UEvoUIStyle::Get().PortraitLight, Stops)); Light->SetBrush(Brush); }
	}
	Super::NativeConstruct();
}

FText UEvoIdeasPageWidget::GetPageName() const { return LOCTEXT("IdeasName", "The ideas"); }

void UEvoIdeasPageWidget::ShowSubject(int32 Subject)
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!Simulation || !Simulation->HasWorld() || !Simulation->GetResearchTree()) { return; }
	const FEvoResearchMilestone* Milestone = EvoResearchTell::GetWaiting(*Simulation);
	const FName Id = Milestone ? Milestone->Id : NAME_None;
	// The same choice shows the same ideas, whatever happened meanwhile: only those that can still be chosen.
	const bool bSame = Id == For && Choices == Simulation->GetResearch().Choices && !Shown.IsEmpty()
		&& !Shown.ContainsByPredicate([&](int32 Node) { return Node != INDEX_NONE && !(Simulation->GetResearchTree()->Nodes.IsValidIndex(Node) && Simulation->CanChooseNode(Simulation->GetResearchTree()->Nodes[Node].Id)); });
	if (!bSame)
	{
		For = Id;
		Choices = Simulation->GetResearch().Choices;
		const TArray<int32> Ideas = EvoResearchTell::GetIdeas(*Simulation, Reader, 3);
		// The strongest one in the middle.
		Shown = { INDEX_NONE, INDEX_NONE, INDEX_NONE };
		const int32 Seats[] = { 1, 0, 2 };
		for (int32 I = 0; I < FMath::Min(Ideas.Num(), 3); ++I) { Shown[Seats[I]] = Ideas[I]; }
		Pictures.Reset();
		Pictures.SetNum(3);
	}
	Why.SetNum(3);
	for (int32 I = 0; I < 3; ++I) { Why[I] = Shown[I] != INDEX_NONE ? Reader.Read(*Simulation, Simulation->GetResearchTree()->Nodes[Shown[I]]) : TArray<FEvoReasonReading>(); }
	SetText(TitleText, Milestone ? Milestone->DisplayName : LOCTEXT("ChoiceTitle", "A choice waits for you"));
	int32 Number = 0;
	bool bAll = true;
	for (int32 I = 0; I < 3; ++I) { Number += Shown[I] != INDEX_NONE; bAll &= Shown[I] == INDEX_NONE || !Why[I].IsEmpty(); }
	SetText(SubtitleText, bAll ? FText::Format(LOCTEXT("IdeasServe", "{0}|plural(one=One node would serve here now.,other={0} nodes would serve here now. Which one?)"), Number)
		: FText::Format(LOCTEXT("IdeasPossible", "{0}|plural(one=One node is possible.,other={0} nodes are possible. Which one?)"), Number));
	Open();
	TakePictures();
}

void UEvoIdeasPageWidget::Forget()
{
	For = NAME_None;
	Shown.Reset();
	Pictures.Reset();
}

void UEvoIdeasPageWidget::OnClosed()
{
	++Round;
	Waiting = 0;
	if (UEvoPhotoSubsystem* Photos = UEvoPhotoSubsystem::Get(this)) { Photos->Cancel(); }
}

void UEvoIdeasPageWidget::Refresh()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!IsOpen() || !Simulation || !Simulation->HasWorld() || !Simulation->GetResearchTree() || Shown.Num() < 3 || Why.Num() < 3) { return; }
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const TArray<FEvoResearchNode>& Nodes = Simulation->GetResearchTree()->Nodes;
	for (int32 I = 0; I < 3; ++I)
	{
		const bool bThere = Nodes.IsValidIndex(Shown[I]);
		SetShown(Named<UWidget>(TEXT("Card"), I), bThere);
		if (!bThere) { continue; }
		const FEvoResearchNode& Node = Nodes[Shown[I]];
		SetText(Named<UTextBlock>(TEXT("CardName"), I), Node.DisplayName);
		SetText(Named<UTextBlock>(TEXT("CardBrief"), I), EvoResearchTell::GetBrief(Node));
		const bool bWhy = !Why[I].IsEmpty();
		SetText(Named<UTextBlock>(TEXT("WhyText"), I), bWhy ? Why[I][0].Text : Node.Pressure);
		UTexture2D* Sign = bWhy ? Style.FindSign(Why[I][0].Sign) : nullptr;
		SetShown(Named<UWidget>(TEXT("WhyFrame"), I), Sign != nullptr);
		if (auto* Image = Named<UImage>(TEXT("WhySign"), I); Image && Sign) { Image->SetBrushFromTexture(Sign); Image->SetDesiredSizeOverride(FVector2D(34.)); }
		const FText Price = EvoResearchTell::GetPrice(*Simulation, Node);
		SetText(Named<UTextBlock>(TEXT("PriceText"), I), Price);
		SetShown(Named<UWidget>(TEXT("PriceRow"), I), !Price.IsEmpty());
		if (auto* Press = Named<UEvoIdButton>(TEXT("OpenButton"), I)) { Press->Id = Shown[I]; Press->SetIsEnabled(Simulation->CanChooseNode(Node.Id)); }
		// The pictogram stands until the photograph comes, and stays when there is nothing to photograph.
		const bool bPicture = HasPicture(I);
		if (auto* Image = Named<UImage>(TEXT("CardSign"), I)) { Image->SetBrushFromTexture(Style.FindSign(Node.Sign)); Image->SetDesiredSizeOverride(FVector2D(104.)); SetShown(Image, !bPicture); }
		if (auto* Image = Named<UImage>(TEXT("CardPicture"), I))
		{
			SetShown(Image, bPicture);
			if (bPicture && Image->GetBrush().GetResourceObject() != Pictures[I])
			{
				// The middle of what the camera saw, in the shape of the card.
				const float Wide = Pictures[I]->GetSizeX(), Tall = Pictures[I]->GetSizeY(), Half = 0.5f * FMath::Min(1.f, (438.f / 270.f) * Tall / FMath::Max(Wide, 1.f));
				FSlateBrush Brush;
				Brush.SetResourceObject(Pictures[I]);
				Brush.ImageSize = FVector2D(438., 270.);
				Brush.SetUVRegion(FBox2f(FVector2f(0.5f - Half, 0.f), FVector2f(0.5f + Half, 1.f)));
				Image->SetBrush(Brush);
				Image->SetRenderOpacity(0.f);
			}
		}
	}
}

void UEvoIdeasPageWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	if (!IsOpen()) { return; }
	const float Step = FMath::Min(InDeltaTime, 0.05f);
	// The world shows again, out of focus, once its camera is back.
	const float Night = IsTaking() ? 1.f : 0.f;
	if (Cover->GetRenderOpacity() != Night) { Cover->SetRenderOpacity(Night > 0.f ? 1.f : FMath::FInterpConstantTo(Cover->GetRenderOpacity(), 0.f, Step, 2.f)); }
	float Tallest = 0.f;
	for (int32 I = 0; I < 3; ++I)
	{
		if (UWidget* Image = Named<UWidget>(TEXT("CardPicture"), I); Image && HasPicture(I) && Image->GetRenderOpacity() < 1.f) { Image->SetRenderOpacity(FMath::FInterpConstantTo(Image->GetRenderOpacity(), 1.f, Step, 3.f)); }
		if (const UWidget* Words = Shown.IsValidIndex(I) && Shown[I] != INDEX_NONE ? Named<UWidget>(TEXT("CardWords"), I) : nullptr) { Tallest = FMath::Max(Tallest, float(Words->GetDesiredSize().Y)); }
	}
	// The same height for the three pictures: what the longest words leave.
	const float Room = FMath::Clamp(682.f - 4.f - Tallest, 110.f, 270.f);
	for (int32 I = 0; I < 3; ++I) { if (auto* Frame = Named<USizeBox>(TEXT("PictureFrame"), I); Frame && Tallest > 0.f && FMath::Abs(Frame->GetHeightOverride() - Room) > 0.5f) { Frame->SetHeightOverride(Room); } }
}

void UEvoIdeasPageWidget::TakePictures()
{
	const AEvoPlayerController* Controller = GetEvoController();
	const AEvoPlanet* Planet = Controller ? Controller->GetPlanet() : nullptr;
	UEvoPhotoSubsystem* Photos = UEvoPhotoSubsystem::Get(this);
	++Round;
	Waiting = 0;
	if (!Planet || !Photos || !Planet->GetGrid()) { return; }
	for (int32 I = 0; I < 3; ++I)
	{
		if (Shown[I] == INDEX_NONE || HasPicture(I) || Why[I].IsEmpty()) { continue; }
		const FEvoReasonReading& Reason = Why[I][0];
		UEvoPhotoSubsystem::FShot Shot;
		FVector Location;
		if (Reason.Creature != INDEX_NONE && Planet->GetCreatureLocation(Reason.Creature, Location))
		{
			float Half = 0.f, Middle = 0.f;
			const bool bSized = Planet->GetCreatureRenderer()->GetCreatureSize(Reason.Creature, Half, Middle);
			Shot.Altitude = bSized ? FMath::Clamp(AnimalLengths * 2.f * Half / FMath::Max(Planet->PlanetRadius, 1.f), 0.06f, 0.4f) : 0.1f;
			Shot.Subject = Reason.Creature;
			Shot.Stand = FVector2D(0.5, 0.64);
		}
		else if (Reason.Cell != INDEX_NONE) { Location = Planet->GetCellWorldPosition(Reason.Cell); Shot.Altitude = PlaceAltitude; }
		else { continue; }
		Shot.Direction = (Location - Planet->GetPlanetCenter()).GetSafeNormal();
		Shot.Done = [Self = TWeakObjectPtr<UEvoIdeasPageWidget>(this), I, Ticket = Round](UTexture2D* Picture) { if (Self.IsValid()) { Self->ReceivePicture(I, Ticket, Picture); } };
		++Waiting;
		Photos->Take(MoveTemp(Shot));
	}
	// Nothing to photograph: the world stays where it is, out of focus.
	Cover->SetRenderOpacity(Waiting > 0 ? 1.f : 0.f);
}

void UEvoIdeasPageWidget::ReceivePicture(int32 Card, int32 Ticket, UTexture2D* Picture)
{
	if (Ticket != Round || !IsOpen()) { return; }
	Waiting = FMath::Max(0, Waiting - 1);
	if (Pictures.IsValidIndex(Card)) { Pictures[Card] = Picture; }
	RefreshNow();
}

void UEvoIdeasPageWidget::HandleOpen(int32 Node)
{
	UEvoSimulationSubsystem* Simulation = UEvoSimulationSubsystem::Get(this);
	const AEvoPlayerController* Controller = GetEvoController();
	const UEvoResearchTree* Tree = Simulation ? Simulation->GetResearchTree() : nullptr;
	if (!Tree || !Tree->Nodes.IsValidIndex(Node) || !Controller || !Controller->GetHUDWidget()) { return; }
	if (!Simulation->ChooseNode(Tree->Nodes[Node].Id)) { return; }
	Shown.Reset();
	Controller->GetHUDWidget()->ShowOpened(Node);
}

void UEvoIdeasPageWidget::HandleTree()
{
	if (const AEvoPlayerController* Controller = GetEvoController(); Controller && Controller->GetHUDWidget()) { Controller->GetHUDWidget()->ShowBook(EEvoBookPage::Research); }
}

void UEvoIdeasPageWidget::HandleLater()
{
	if (const AEvoPlayerController* Controller = GetEvoController(); Controller && Controller->GetHUDWidget()) { Controller->GetHUDWidget()->PutIdeasOff(); }
}

#undef LOCTEXT_NAMESPACE
