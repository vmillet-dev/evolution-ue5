// Evolution — reading of a place.

#include "UI/EvoPlaceCardWidget.h"
#include "UI/Kit/EvoLayout.h"
#include "UI/Kit/EvoRows.h"
#include "UI/EvoCensusSubsystem.h"
#include "UI/EvoPlaceReading.h"
#include "UI/EvoPortraitDisc.h"
#include "UI/EvoTrack.h"
#include "UI/EvoUIStyle.h"
#include "Game/EvoPlayerController.h"
#include "Simulation/EvoHexGrid.h"
#include "Planet/EvoLensSet.h"
#include "Simulation/EvoSimulation.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

void UEvoPlaceCardWidget::DeclareLayout(FEvoLayoutReader& Layout)
{
	Layout.Rows(GET_MEMBER_NAME_CHECKED(ThisClass, GaugePart), 3, GaugeRows);
	Layout.Rows(GET_MEMBER_NAME_CHECKED(ThisClass, FoodPart), 4, FoodRows);
	Layout.Rows(GET_MEMBER_NAME_CHECKED(ThisClass, PortraitPart), 5, Portraits);
}

void UEvoPlaceCardWidget::NativeConstruct()
{
	SetVisibility(ESlateVisibility::Collapsed);
	Super::NativeConstruct();
}

void UEvoPlaceCardWidget::Tell(int32 InCell)
{
	if (InCell != INDEX_NONE && (InCell != Cell || !IsVisible()))
	{
		Cell = InCell;
		RefreshNow();
	}
	Appear(InCell != INDEX_NONE);
}

void UEvoPlaceCardWidget::Refresh()
{
	const UEvoSimulation* Simulation = GetSimulation();
	const AEvoPlayerController* Controller = GetEvoController();
	UEvoCensusSubsystem* Census = UEvoCensusSubsystem::Get(this);
	if (!Simulation || !Simulation->HasWorld() || !Controller || !Census || !Simulation->GetGrid().IsValidCell(Cell)) { return; }
	const TArray<FEvoHeatmapLayer> Maps = Simulation->GetHeatmapLayers();
	const FEvoHeatmapLayer* Map = Maps.IsValidIndex(Controller->GetHeatmap()) ? &Maps[Controller->GetHeatmap()] : nullptr;
	const FEvoPlaceReading Reading = EvoPlace::Read(*Simulation, Cell, Map);
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const UEvoLensSet& Lenses = UEvoLensSet::Get();
	auto Optional = [](UTextBlock* Block, const FText& Text) { SetText(Block, Text); Block->SetVisibility(Text.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible); };
	auto Picture = [&Lenses](UImage* Sign, FName Id)
	{
		const TObjectPtr<UTexture2D>* Found = Lenses.Pictures.Find(Id);
		UTexture2D* Texture = Found && *Found ? Found->Get() : Lenses.OtherPicture.Get();
		if (Sign && Texture && Sign->GetBrush().GetResourceObject() != Texture) { Sign->SetBrushResourceObject(Texture); }
	};
	SetText(TitleText, Reading.Title);
	SetText(WhereText, Reading.Where);
	for (int32 I = 0; I < MaxGauges; ++I)
	{
		const bool bTold = Reading.Gauges.IsValidIndex(I);
		const UEvoGaugeRow& Row = *GaugeRows[I];
		SetText(Row.ValueText, bTold ? Reading.Gauges[I].Value : FText::GetEmpty());
		SetText(Row.WordText, bTold ? Reading.Gauges[I].Word : FText::GetEmpty());
		if (!bTold) { continue; }
		Picture(Row.Sign, Reading.Gauges[I].Factor);
		if (Row.Track->Scale != Style.GetScale(Reading.Gauges[I].Scale)) { Row.Track->SetScale(Style.GetScale(Reading.Gauges[I].Scale)); }
		Row.Track->SetValue(FMath::Clamp(Reading.Gauges[I].Place, 0.f, 1.f));
	}
	Optional(LensText, Reading.Lens);
	for (int32 I = 0; I < MaxFoods; ++I)
	{
		SetShown(FoodRows[I], Reading.Foods.IsValidIndex(I));
		if (!Reading.Foods.IsValidIndex(I)) { continue; }
		Picture(FoodRows[I]->Sign, Reading.Foods[I].Id);
		SetText(FoodRows[I]->Text, Reading.Foods[I].Name.ToLower());
	}
	NoFoodText->SetVisibility(Reading.Foods.IsEmpty() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	// ---- Who could live there: the most typical adult of each species, as it is
	Species.Reset();
	for (const FEvoSpeciesReading& One : Census->GetLiving())
	{
		const FEvoCreature* Model = Species.Num() < MaxSpecies ? Census->FindModel(One.SpeciesId) : nullptr;
		if (Model && Simulation->CouldLive(*Model, Cell)) { Species.Add(One.SpeciesId); }
	}
	for (int32 I = 0; I < MaxSpecies; ++I)
	{
		Portraits[I]->SetVisibility(Species.IsValidIndex(I) ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (Species.IsValidIndex(I)) { Portraits[I]->ShowSpecies(Species[I]); }
	}
	NobodyText->SetVisibility(Species.IsEmpty() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	Optional(LivingText, Reading.Living);
	Optional(EffectsText, Reading.Effects);
}
