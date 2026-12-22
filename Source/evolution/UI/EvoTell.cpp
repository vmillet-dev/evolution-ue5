// Evolution — words of the interface.

#include "UI/EvoTell.h"
#include "UI/EvoCensusSubsystem.h"
#include "Planet/EvoHexGrid.h"
#include "Simulation/EvoBiomeSet.h"
#include "Simulation/EvoSimulationSubsystem.h"

#define LOCTEXT_NAMESPACE "EvoTell"

FText EvoTell::Small(const FText& Text)
{
	const FString Words = Text.ToString();
	return Words.IsEmpty() ? Text : FText::FromString(FText::FromString(Words.Left(1)).ToLower().ToString() + Words.RightChop(1));
}

FText EvoTell::Capital(const FText& Text)
{
	const FString Words = Text.ToString();
	return Words.IsEmpty() ? Text : FText::FromString(FText::FromString(Words.Left(1)).ToUpper().ToString() + Words.RightChop(1));
}

FText EvoTell::Place(const UEvoSimulationSubsystem& Simulation, int32 Cell)
{
	const UEvoBiomeSet* Biomes = Simulation.GetBiomeSet();
	if (!Biomes || !Simulation.HasWorld() || !Simulation.GetGrid().IsValidCell(Cell)) { return FText::GetEmpty(); }
	const FText Biome = Biomes->GetBiomeName(static_cast<EEvoBiome>(Simulation.GetBiomes()[Cell]));
	const float Latitude = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Simulation.GetGrid().GetCellCenter(Cell).Z, -1.f, 1.f)));
	const FText Side = FMath::Abs(Latitude) < 15.f ? LOCTEXT("PlaceEquator", "{0} near the equator")
		: Latitude > 60.f ? LOCTEXT("PlaceFarNorth", "{0} in the far north") : Latitude > 0.f ? LOCTEXT("PlaceNorth", "{0} in the north")
		: Latitude < -60.f ? LOCTEXT("PlaceFarSouth", "{0} in the far south") : LOCTEXT("PlaceSouth", "{0} in the south");
	return FText::Format(Side, Biome);
}

FText EvoTell::State(const UEvoSimulationSubsystem& Simulation, const FEvoSpeciesReading& Reading)
{
	const FEvoSpecies* Species = Simulation.FindSpecies(Reading.SpeciesId);
	if (!Species) { return FText::GetEmpty(); }
	// The main pressure of the last report, when it shows in the number of the species or weighs a lot.
	const FEvoSelectionReport& Report = Species->SelectionReport;
	const FEvoSelectionPressure* Main = Report.Pressures.IsValidIndex(Report.MainPressure) ? &Report.Pressures[Report.MainPressure] : nullptr;
	const bool bWeighs = Main && (Main->Impact == EEvoPressureImpact::VeryUnfavorable || (Main->Impact == EEvoPressureImpact::Unfavorable && (Reading.bDanger || Reading.Trend < 0)));
	if (bWeighs && Reading.Trend <= 0)
	{
		switch (Main->Kind)
		{
		case EEvoSelectionPressure::Food: return Species->Diet == EEvoDiet::Herbivore ? LOCTEXT("StateFood", "short of food") : LOCTEXT("StatePrey", "short of prey");
		case EEvoSelectionPressure::Predation: return LOCTEXT("StatePredation", "hunted too much");
		case EEvoSelectionPressure::Competition: return LOCTEXT("StateCrowded", "too many for the room they have");
		case EEvoSelectionPressure::Reproduction: return LOCTEXT("StateBirths", "too few births");
		case EEvoSelectionPressure::Disease: return LOCTEXT("StateDisease", "an illness is spreading");
		case EEvoSelectionPressure::Catastrophe: return LOCTEXT("StateCatastrophe", "struck by a catastrophe");
		case EEvoSelectionPressure::Environment:
		{
			// Too cold or too hot: the side that killed the most.
			const int32 Low = EvoDeath::Environment(Main->FactorIndex, false), High = EvoDeath::Environment(Main->FactorIndex, true);
			auto Deaths = [Species](int32 Cause) { return Species->DeathsByCause.IsValidIndex(Cause) ? Species->DeathsByCause[Cause] : 0; };
			const FText Name = Simulation.GetDeathCauseName(Deaths(High) > Deaths(Low) ? High : Low);
			if (!Name.IsEmpty()) { return FText::Format(LOCTEXT("StateClimate", "held back by {0}"), Name); }
			break;
		}
		default: break;
		}
	}
	const int32 Before = Reading.Count - Reading.Change;
	return Reading.Trend > 0 ? (Reading.Change >= 0.2f * FMath::Max(Before, 1) ? LOCTEXT("StateFast", "growing fast") : LOCTEXT("StateGrowing", "growing"))
		: Reading.Trend < 0 ? LOCTEXT("StateFalling", "fewer and fewer") : LOCTEXT("StateStable", "steady");
}

#undef LOCTEXT_NAMESPACE
