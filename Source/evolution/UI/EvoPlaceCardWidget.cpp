// Evolution — reading of a place.

#include "UI/EvoPlaceCardWidget.h"
#include "UI/EvoCensusSubsystem.h"
#include "UI/EvoPlaceReading.h"
#include "UI/EvoPortraitDisc.h"
#include "UI/EvoTrack.h"
#include "UI/EvoUIStyle.h"
#include "Core/EvoPlayerController.h"
#include "Planet/EvoHexGrid.h"
#include "Planet/EvoLensSet.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

void UEvoPlaceCardWidget::NativeConstruct()
{
	auto Named = [this](const TCHAR* Name, int32 Index) { return GetWidgetFromName(*FString::Printf(TEXT("%s%d"), Name, Index)); };
	for (int32 I = 0; I < MaxGauges; ++I)
	{
		GaugeSigns[I] = Cast<UImage>(Named(TEXT("GaugeSign"), I));
		GaugeValues[I] = Cast<UTextBlock>(Named(TEXT("GaugeValue"), I));
		Gauges[I] = Cast<UEvoTrack>(Named(TEXT("Gauge"), I));
		GaugeWords[I] = Cast<UTextBlock>(Named(TEXT("GaugeWord"), I));
	}
	for (int32 I = 0; I < MaxFoods; ++I)
	{
		FoodParts[I] = Named(TEXT("Food"), I);
		FoodSigns[I] = Cast<UImage>(Named(TEXT("FoodSign"), I));
		FoodNames[I] = Cast<UTextBlock>(Named(TEXT("FoodName"), I));
	}
	for (int32 I = 0; I < MaxSpecies; ++I) { Portraits[I] = Cast<UEvoPortraitDisc>(Named(TEXT("Portrait"), I)); }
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
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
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
		if (!GaugeValues[I] || !Gauges[I] || !GaugeWords[I]) { continue; }
		SetText(GaugeValues[I], bTold ? Reading.Gauges[I].Value : FText::GetEmpty());
		SetText(GaugeWords[I], bTold ? Reading.Gauges[I].Word : FText::GetEmpty());
		if (!bTold) { continue; }
		Picture(GaugeSigns[I], Reading.Gauges[I].Factor);
		if (Gauges[I]->Scale != Style.GetScale(Reading.Gauges[I].Scale)) { Gauges[I]->SetScale(Style.GetScale(Reading.Gauges[I].Scale)); }
		Gauges[I]->SetValue(FMath::Clamp(Reading.Gauges[I].Place, 0.f, 1.f));
	}
	Optional(LensText, Reading.Lens);
	for (int32 I = 0; I < MaxFoods; ++I)
	{
		if (!FoodParts[I]) { continue; }
		FoodParts[I]->SetVisibility(Reading.Foods.IsValidIndex(I) ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (!Reading.Foods.IsValidIndex(I)) { continue; }
		Picture(FoodSigns[I], Reading.Foods[I].Id);
		SetText(FoodNames[I], Reading.Foods[I].Name.ToLower());
	}
	NoFoodText->SetVisibility(Reading.Foods.IsEmpty() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	// ---- Who could live there: the most typical adult of each species, as it is
	Species.Reset();
	for (const FEvoSpeciesReading& One : Census->GetLiving())
	{
		const FEvoCreature* Model = Species.Num() < MaxSpecies ? Census->FindModel(One.SpeciesId) : nullptr;
		if (Model && EvoPlace::CouldLive(*Simulation, *Model, Cell)) { Species.Add(One.SpeciesId); }
	}
	for (int32 I = 0; I < MaxSpecies; ++I)
	{
		if (!Portraits[I]) { continue; }
		Portraits[I]->SetVisibility(Species.IsValidIndex(I) ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (Species.IsValidIndex(I)) { Portraits[I]->ShowSpecies(Species[I]); }
	}
	NobodyText->SetVisibility(Species.IsEmpty() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	Optional(LivingText, Reading.Living);
	Optional(EffectsText, Reading.Effects);
}
