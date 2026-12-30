// Evolution — legend of a map.

#include "UI/EvoLensLegendWidget.h"
#include "UI/Kit/EvoLayout.h"
#include "UI/Kit/EvoRows.h"
#include "UI/EvoPortraitDisc.h"
#include "UI/EvoTrack.h"
#include "Game/EvoPlayerController.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Planet/EvoLensSet.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoPlanetTerrainComponent.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulation.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoLens"

void UEvoLensLegendWidget::DeclareLayout(FEvoLayoutReader& Layout)
{
	Layout.Rows(GET_MEMBER_NAME_CHECKED(ThisClass, RangePart), MaxRows, RangeRows);
	Layout.Rows(GET_MEMBER_NAME_CHECKED(ThisClass, KindPart), MaxKinds, KindRows);
}

void UEvoLensLegendWidget::NativeConstruct()
{
	if (CloseButton) { CloseButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleClose); }
	SetVisibility(ESlateVisibility::Collapsed);
	Super::NativeConstruct();
}

void UEvoLensLegendWidget::Show(bool bShown)
{
	if (bShown && !HasAppeared()) { RefreshNow(); }
	Appear(bShown);
}

void UEvoLensLegendWidget::HandleClose()
{
	if (AEvoPlayerController* Controller = GetEvoController()) { Controller->SetHeatmap(0); }
}

TArray<FEvoStandingRange> UEvoLensLegendWidget::MeasureRanges(const UEvoSimulation& Simulation, int32 Factor, const TArray<int32>& Species)
{
	TArray<FEvoStandingRange> Out;
	const UEvoEnvironmentFactor* Read = Simulation.GetFactor(Factor);
	if (!Read) { return Out; }
	// A side without a limit goes to the end of the scale.
	const float Least = Read->HeatmapRamp.Min, Most = Read->HeatmapRamp.Max;
	TArray<double> Lows, Highs;
	TArray<int32> Counts;
	Lows.SetNumZeroed(Species.Num());
	Highs.SetNumZeroed(Species.Num());
	Counts.SetNumZeroed(Species.Num());
	for (const FEvoCreature& C : Simulation.GetCreatures())
	{
		const int32 Row = Species.IndexOfByKey(C.SpeciesId);
		if (Row == INDEX_NONE || !C.bAlive) { continue; }
		const FEvoToleranceWindow& Range = C.Phenotype.Tolerance[Factor];
		Lows[Row] += Read->bHasLowLimit ? FMath::Clamp(Range.Low, Least, Most) : Least;
		Highs[Row] += Read->bHasHighLimit ? FMath::Clamp(Range.High, Least, Most) : Most;
		++Counts[Row];
	}
	for (int32 I = 0; I < Species.Num(); ++I) { if (Counts[I] > 0) { Out.Add({ Species[I], float(Lows[I] / Counts[I]), float(Highs[I] / Counts[I]) }); } }
	return Out;
}

void UEvoLensLegendWidget::Refresh()
{
	const UEvoSimulation* Simulation = GetSimulation();
	const AEvoPlayerController* Controller = GetEvoController();
	const AEvoPlanet* Planet = Controller ? Controller->GetPlanet() : nullptr;
	if (!Simulation || !Simulation->HasWorld() || !Planet) { return; }
	const TArray<FEvoHeatmapLayer> Maps = Simulation->GetHeatmapLayers();
	const int32 Shown = Controller->GetHeatmap();
	// Fading out, it keeps telling the map it was about.
	if (!Maps.IsValidIndex(Shown) || Shown == 0) { return; }
	const FEvoHeatmapLayer& Map = Maps[Shown];
	const UEvoLensSet& Lenses = UEvoLensSet::Get();
	const FEvoLensDefinition* Lens = Lenses.Find(Map.Id);
	SetText(NameText, Lens && !Lens->Word.IsEmpty() ? Lens->Word : Map.Name);
	if (NoteText) { SetText(NoteText, Lens && !Lens->Note.IsEmpty() ? Lens->Note : Map.Legend); }

	// ---- The colours, exactly those painted
	FEvoColorRamp Ramp;
	bool bOverRelief = false;
	const bool bScale = Planet->GetTerrain()->GetRamp(Map, Ramp, bOverRelief);
	ScalePart->SetVisibility(bScale ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	const bool bFelt = Map.Source == EEvoHeatmapSource::WorldField && Map.FactorIndex / 16 == static_cast<int32>(EEvoFieldMap::FeltTemperature);
	const int32 FactorIndex = Map.Source == EEvoHeatmapSource::Factor ? Map.FactorIndex : bFelt ? Simulation->FindFactor(TEXT("Temperature")) : INDEX_NONE;
	const UEvoEnvironmentFactor* Factor = Simulation->GetFactor(FactorIndex);
	if (bScale)
	{
		constexpr int32 Samples = 17;
		const FLinearColor Ground = Lenses.GetRelief(0.2f);
		TArray<FLinearColor> Colours;
		for (int32 I = 0; I < Samples; ++I)
		{
			const float Value = FMath::Lerp(Ramp.Min, Ramp.Max, float(I) / (Samples - 1));
			Colours.Add(bOverRelief ? Ramp.EvaluateOver(Ground, Value) : Map.Source == EEvoHeatmapSource::Migration ? FMath::Lerp(Ramp.Stops[0], Ramp.Stops.Last(), float(I) / (Samples - 1)) : Ramp.Evaluate(Value));
		}
		if (Scale->Scale != Colours) { Scale->SetScale(Colours); }
		SetText(LowText, Lens && !Lens->Low.IsEmpty() ? Lens->Low : Factor ? Factor->FormatValue(Ramp.Min) : FText::AsNumber(Ramp.Min));
		SetText(HighText, Lens && !Lens->High.IsEmpty() ? Lens->High : Factor ? Factor->FormatValue(Ramp.Max) : FText::AsNumber(Ramp.Max));
		if (MiddleText)
		{
			// Where the scale goes through zero.
			const bool bZero = Factor && Ramp.Min < 0.f && Ramp.Max > 0.f;
			MiddleText->SetVisibility(bZero ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
			if (bZero)
			{
				SetText(MiddleText, Factor->FormatValue(0.f));
				if (auto* Frame = Cast<UCanvasPanelSlot>(MiddleText->Slot)) { const float At = -Ramp.Min / (Ramp.Max - Ramp.Min); Frame->SetAnchors(FAnchors(At, 0.f)); }
			}
		}
	}

	// ---- Each species on that scale
	const TArray<FEvoStandingRange> Ranges = Factor && !RangeRows.IsEmpty() ? MeasureRanges(*Simulation, FactorIndex, Species) : TArray<FEvoStandingRange>();
	Rows = FMath::Min(Ranges.Num(), MaxRows);
	for (int32 I = 0; I < RangeRows.Num(); ++I)
	{
		SetShown(RangeRows[I], I < Rows);
		if (I >= Rows) { continue; }
		const float Span = FMath::Max(Ramp.Max - Ramp.Min, KINDA_SMALL_NUMBER);
		RangeRows[I]->Portrait->ShowSpecies(Ranges[I].SpeciesId);
		RangeRows[I]->Track->SetRange((Ranges[I].Low - Ramp.Min) / Span, (Ranges[I].High - Ramp.Min) / Span);
	}

	if (ScaleIndent) { ScaleIndent->SetVisibility(Rows > 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed); }

	// ---- A map painted by kinds: one swatch for each
	TArray<TPair<FLinearColor, FText>> Kinds;
	if (!bScale)
	{
		const UEvoPlanetTerrainComponent* Terrain = Planet->GetTerrain();
		if (Map.Source == EEvoHeatmapSource::Health && Terrain->IllnessColors.Num() > 1)
		{
			Kinds = { { Terrain->IllnessColors[0], LOCTEXT("Fever", "fever") }, { Terrain->IllnessColors[1], LOCTEXT("Parasites", "parasites") } };
		}
		else if (Map.FactorIndex / 16 == static_cast<int32>(EEvoFieldMap::Weather) && Terrain->SkyColors.Num() > 2)
		{
			Kinds = { { Terrain->SkyColors[0], LOCTEXT("Fog", "fog") }, { Terrain->SkyColors[1], LOCTEXT("Rain", "rain") }, { Terrain->SkyColors[2], LOCTEXT("Storm", "storm") } };
		}
		else { for (const FEvoSubstrateKind& Kind : Simulation->GetConfig()->Fields.Substrate.Kinds) { Kinds.Emplace(Kind.MapColor, Kind.DisplayName.ToLower()); } }
	}
	for (int32 I = 0; I < MaxKinds; ++I)
	{
		SetShown(KindRows[I], Kinds.IsValidIndex(I));
		if (!Kinds.IsValidIndex(I)) { continue; }
		KindRows[I]->Sign->SetColorAndOpacity(Kinds[I].Key.CopyWithNewOpacity(1.f));
		SetText(KindRows[I]->Text, Kinds[I].Value);
	}
}

#undef LOCTEXT_NAMESPACE
