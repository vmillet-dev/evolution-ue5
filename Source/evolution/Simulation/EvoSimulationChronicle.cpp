// Evolution — the chronicle (phase 6D): gestures of the player and what followed, historic firsts, eras, titles.
// Observation only: no random draw, no change of the living world.

#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoChronicleDefinition.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoHexGrid.h"

const UEvoChronicleDefinition* UEvoSimulationSubsystem::GetChronicleDefinition() const
{
	return Level && !Level->bIsBackgroundLevel ? Level->Chronicle.Get() : nullptr;
}

// ------------------------------------------------------------------------------------------------
// Gestures

FEvoZoneSample UEvoSimulationSubsystem::SampleZone(TConstArrayView<int32> Cells) const
{
	FEvoZoneSample Out;
	const TSet<int32> Zone(Cells);
	const float MaxGrass = FMath::Max(Config->MaxBiomass, 1.f);
	int32 Land = 0;
	for (int32 Cell = 0; Cell < Grid->Num(); ++Cell)
	{
		if (Altitude[Cell] < 0.f) { continue; }
		++Land;
		Out.WorldGrass += Biomass[Cell] / MaxGrass;
		Out.WorldTrees += TreeCover[Cell];
		Out.WorldTemperature += Temperature[Cell];
		Out.WorldHumidity += Humidity[Cell];
	}
	const float Inverse = 1.f / FMath::Max(1, Land);
	Out.WorldGrass *= Inverse; Out.WorldTrees *= Inverse; Out.WorldTemperature *= Inverse; Out.WorldHumidity *= Inverse;
	for (const int32 Cell : Zone)
	{
		++Out.Cells;
		Out.Grass += Biomass[Cell] / MaxGrass;
		Out.GrassRoom += ComputePlantCapacity(Cell) / MaxGrass;
		Out.Trees += TreeCover[Cell];
		Out.Temperature += Temperature[Cell];
		Out.Humidity += Humidity[Cell];
		Out.Fertility += Fertility[Cell];
		Out.Water += Altitude[Cell] < 0.f ? 1 : 0;
	}
	for (const FEvoCreature& C : Creatures)
	{
		if (!C.bAlive) { continue; }
		const bool bHunter = C.Diet != EEvoDiet::Herbivore;
		++(bHunter ? Out.WorldHunters : Out.WorldGrazers);
		if (Zone.Contains(C.Cell)) { ++(bHunter ? Out.Hunters : Out.Grazers); }
	}
	return Out;
}

int32 UEvoSimulationSubsystem::RecordIntervention(FEvoIntervention Gesture)
{
	const UEvoChronicleDefinition* Definition = GetChronicleDefinition();
	if (!Definition || Gesture.Cells.IsEmpty()) { return INDEX_NONE; }
	Gesture.Time = GetSimTime();
	// Several strokes of one tool at one place are one gesture of the player.
	if (!Chronicle.Interventions.IsEmpty())
	{
		FEvoIntervention& Last = Chronicle.Interventions.Last();
		const TSet<int32> Known(Last.Cells);
		const bool bSamePlace = Gesture.Cells.ContainsByPredicate([&Known](int32 Cell) { return Known.Contains(Cell); });
		if (Last.Looks == 0 && bSamePlace && Last.Label.EqualTo(Gesture.Label) && Gesture.Time - Last.Time <= Definition->MergeSeconds)
		{
			TArray<int32> Fresh;
			for (const int32 Cell : Gesture.Cells) { if (!Known.Contains(Cell)) { Fresh.Add(Cell); } }
			if (!Fresh.IsEmpty())
			{
				// Cells added to the zone: what they were before this stroke is taken from its own sample, in proportion.
				const float Share = float(Fresh.Num()) / FMath::Max(1, Gesture.Before.Cells);
				FEvoZoneSample& B = Last.Before;
				const FEvoZoneSample& G = Gesture.Before;
				B.Cells += Fresh.Num();
				B.Grass += G.Grass * Share; B.GrassRoom += G.GrassRoom * Share; B.Trees += G.Trees * Share; B.Temperature += G.Temperature * Share;
				B.Humidity += G.Humidity * Share; B.Fertility += G.Fertility * Share; B.Water += FMath::RoundToInt(G.Water * Share);
				B.Grazers += FMath::RoundToInt(G.Grazers * Share); B.Hunters += FMath::RoundToInt(G.Hunters * Share);
				Last.Cells.Append(Fresh);
			}
			++Last.Strokes;
			Last.LandsAfter = Gesture.LandsAfter;
			Last.Victims += Gesture.Victims;
			Last.After = SampleZone(Last.Cells);
			Last.FollowUps.Reset();
			DescribeDirectEffects(Last);
			if (FEvoEvent* Event = FindMutableEvent(Last.EventId); Event && Event->Type == EEvoEventType::Intervention) { Event->Consequence.Count = Last.Cells.Num(); }
			return Last.EventId;
		}
	}
	if (Chronicle.Interventions.Num() >= Definition->MaxInterventions) { Chronicle.Interventions.RemoveAt(0); }
	FEvoIntervention& Added = Chronicle.Interventions.Add_GetRef(MoveTemp(Gesture));
	Added.After = SampleZone(Added.Cells);
	if (Added.EventId == INDEX_NONE)
	{
		FEvoEvent Event;
		Event.Type = EEvoEventType::Intervention;
		Event.Category = EEvoEventCategory::Ecological;
		Event.Importance = EEvoEventImportance::Minor;
		Event.Context = MakeEventContext(INDEX_NONE, Added.Cell);
		Event.Cause.Kind = EEvoEventCauseKind::DivinePower;
		Event.Cause.SourceName = Added.Label;
		Event.Consequence.Count = Added.Cells.Num();
		Added.EventId = AddEvent(Event);
	}
	Added.FirstEventAfter = NextEventId;
	DescribeDirectEffects(Added);
	return Added.EventId;
}

void UEvoSimulationSubsystem::DescribeDirectEffects(FEvoIntervention& Gesture) const
{
	const UEvoChronicleDefinition* Definition = GetChronicleDefinition();
	const FEvoZoneSample &B = Gesture.Before, &A = Gesture.After;
	const float Inverse = 1.f / FMath::Max(1, A.Cells);
	auto Add = [&Gesture, this](EEvoTracked Quantity, float Before, float After)
	{
		FEvoFollowUp& F = Gesture.FollowUps.AddDefaulted_GetRef();
		F.Certainty = EEvoLinkCertainty::Established;
		F.Quantity = Quantity;
		F.Time = GetSimTime();
		F.Before = Before;
		F.After = After;
	};
	if (A.Water != B.Water) { Add(EEvoTracked::Water, B.Water, A.Water); }
	if (Gesture.LandsAfter != Gesture.LandsBefore) { Add(EEvoTracked::Lands, Gesture.LandsBefore, Gesture.LandsAfter); }
	if (Gesture.Victims > 0) { Add(EEvoTracked::Victims, 0.f, Gesture.Victims); }
	if (FMath::Abs(A.Grass - B.Grass) * Inverse >= Definition->ShareThreshold) { Add(EEvoTracked::Grass, B.Grass * Inverse, A.Grass * Inverse); }
	if (FMath::Abs(A.Trees - B.Trees) * Inverse >= Definition->ShareThreshold) { Add(EEvoTracked::Trees, B.Trees * Inverse, A.Trees * Inverse); }
	if (FMath::Abs(A.Fertility - B.Fertility) * Inverse >= Definition->ShareThreshold) { Add(EEvoTracked::Fertility, B.Fertility * Inverse, A.Fertility * Inverse); }
}

void UEvoSimulationSubsystem::LookBack(FEvoIntervention& Gesture)
{
	const UEvoChronicleDefinition* Definition = GetChronicleDefinition();
	const FEvoZoneSample Now = SampleZone(Gesture.Cells);
	const FEvoZoneSample& Start = Gesture.After;
	const float Inverse = 1.f / FMath::Max(1, Now.Cells);
	auto Tell = [&](EEvoTracked Quantity, float Before, float After, float WorldBefore, float WorldAfter, float Threshold, bool bMechanism)
	{
		const float Change = After - Before, World = WorldAfter - WorldBefore;
		FEvoFollowUp* Known = Gesture.FollowUps.FindByPredicate([Quantity, &Gesture](const FEvoFollowUp& F) { return F.Quantity == Quantity && F.Time > Gesture.Time; });
		if (FMath::Abs(Change) < Threshold) { return; }
		if (!Known) { Known = &Gesture.FollowUps.AddDefaulted_GetRef(); }
		Known->Quantity = Quantity;
		Known->Time = GetSimTime();
		Known->Before = Before;
		Known->After = After;
		Known->WorldBefore = WorldBefore;
		Known->WorldAfter = WorldAfter;
		// The rest of the planet went the same way, at least half as far: nothing points at the gesture.
		const bool bEverywhere = Change * World > 0.f && FMath::Abs(World) >= 0.5f * FMath::Abs(Change);
		Known->Certainty = bEverywhere ? EEvoLinkCertainty::Contemporary : bMechanism ? EEvoLinkCertainty::Established : EEvoLinkCertainty::Hypothesis;
	};
	// Grass grows towards what the climate, the soil and the shade allow: if the gesture moved that limit the same way, the link is known.
	const float Grass = (Now.Grass - Start.Grass) * Inverse, Room = (Start.GrassRoom - Gesture.Before.GrassRoom + Now.GrassRoom - Start.GrassRoom) * Inverse;
	const bool bRoom = Grass * Room > 0.f && FMath::Abs(Room) >= 0.5f * FMath::Abs(Grass);
	// Temperature and moisture follow the relief, the water and the climate settings slowly.
	float Heat = 0.f, Wet = 0.f;
	for (const int32 Cell : Gesture.Cells)
	{
		Heat += GetTargetTemperature(Cell) * Inverse;
		Wet += GetSettledHumidity(Cell) * Inverse;
	}
	const bool bHeat = (Heat - Start.Temperature * Inverse) * (Now.Temperature - Start.Temperature) > 0.f || FMath::Abs(Heat - Now.Temperature * Inverse) < 1.f;
	const bool bWet = (Wet - Start.Humidity * Inverse) * (Now.Humidity - Start.Humidity) > 0.f || FMath::Abs(Wet - Now.Humidity * Inverse) < 0.05f;
	Tell(EEvoTracked::Grass, Start.Grass * Inverse, Now.Grass * Inverse, Start.WorldGrass, Now.WorldGrass, Definition->ShareThreshold, bRoom);
	Tell(EEvoTracked::Trees, Start.Trees * Inverse, Now.Trees * Inverse, Start.WorldTrees, Now.WorldTrees, Definition->ShareThreshold, false);
	Tell(EEvoTracked::Temperature, Start.Temperature * Inverse, Now.Temperature * Inverse, Start.WorldTemperature, Now.WorldTemperature, Definition->DegreesThreshold, bHeat);
	Tell(EEvoTracked::Humidity, Start.Humidity * Inverse, Now.Humidity * Inverse, Start.WorldHumidity, Now.WorldHumidity, Definition->ShareThreshold, bWet);
	// Animals move and breed for many reasons: a change at the same place is never more than a hypothesis.
	auto Animals = [&](EEvoTracked Quantity, int32 Before, int32 After, int32 WorldBefore, int32 WorldAfter)
	{
		const float Scale = float(Before) / FMath::Max(1, WorldBefore);
		const float Threshold = FMath::Max<float>(Definition->AnimalThreshold, Definition->AnimalShare * FMath::Max(Before, After));
		Tell(Quantity, Before, After, Before, WorldAfter * Scale, Threshold, false);
	};
	Animals(EEvoTracked::Grazers, Start.Grazers, Now.Grazers, Start.WorldGrazers, Now.WorldGrazers);
	Animals(EEvoTracked::Hunters, Start.Hunters, Now.Hunters, Start.WorldHunters, Now.WorldHunters);

	// Events since the gesture: caused by it (chain of causes), at the same place, or merely at the same time.
	const TSet<int32> Zone(Gesture.Cells);
	TSet<int32> Chain = { Gesture.EventId };
	int32 Elsewhere = 0;
	for (const FEvoFollowUp& F : Gesture.FollowUps) { Elsewhere += F.Quantity == EEvoTracked::Event && F.Certainty == EEvoLinkCertainty::Contemporary; }
	for (const FEvoEvent& Event : Events)
	{
		if (Event.Id < Gesture.FirstEventAfter || Event.Type == EEvoEventType::Intervention || Event.Type == EEvoEventType::HistoricFirst || Event.Type == EEvoEventType::Era) { continue; }
		const bool bCaused = Event.Cause.EventId != INDEX_NONE && Chain.Contains(Event.Cause.EventId);
		if (bCaused) { Chain.Add(Event.Id); }
		if (Gesture.FollowUps.ContainsByPredicate([&Event](const FEvoFollowUp& F) { return F.EventId == Event.Id; })) { continue; }
		bool bHere = Zone.Contains(Event.Context.Cell);
		if (!bHere && Grid->IsValidCell(Event.Context.Cell))
		{
			for (const int32 Neighbor : Grid->GetNeighbors(Event.Context.Cell)) { bHere |= Zone.Contains(Neighbor); }
		}
		const bool bWorthTelling = Event.Importance != EEvoEventImportance::Minor;
		if (!bCaused && !bHere && (!bWorthTelling || Elsewhere >= 3)) { continue; }
		FEvoFollowUp& F = Gesture.FollowUps.AddDefaulted_GetRef();
		F.Quantity = EEvoTracked::Event;
		F.Time = Event.Time;
		F.EventId = Event.Id;
		F.Certainty = bCaused ? EEvoLinkCertainty::Established : bHere ? EEvoLinkCertainty::Hypothesis : EEvoLinkCertainty::Contemporary;
		Elsewhere += F.Certainty == EEvoLinkCertainty::Contemporary;
	}
}

// ------------------------------------------------------------------------------------------------
// Firsts and eras

float UEvoSimulationSubsystem::MeasureWorld(EEvoWorldMeasure Measure) const
{
	const int32 Total = Creatures.Num();
	auto LayerShare = [this, Total](std::initializer_list<EEvoHabitatLayer> Wanted)
	{
		int32 Count = 0;
		for (const FEvoCreature& C : Creatures) { for (const EEvoHabitatLayer L : Wanted) { Count += C.Layer == static_cast<uint8>(L); } }
		return Total >= 20 ? float(Count) / Total : 0.f;
	};
	switch (Measure)
	{
	case EEvoWorldMeasure::LivingSpecies: return ResearchCensus.Species;
	case EEvoWorldMeasure::Individuals: return Total;
	case EEvoWorldMeasure::HunterShare:
	{
		int32 Hunters = 0;
		for (const FEvoCreature& C : Creatures) { Hunters += C.Diet != EEvoDiet::Herbivore; }
		return Total >= 20 ? float(Hunters) / Total : 0.f;
	}
	case EEvoWorldMeasure::CanopyShare: return LayerShare({ EEvoHabitatLayer::Canopy });
	case EEvoWorldMeasure::WaterShare: return LayerShare({ EEvoHabitatLayer::Water, EEvoHabitatLayer::Seabed });
	case EEvoWorldMeasure::AirShare: return LayerShare({ EEvoHabitatLayer::Air });
	case EEvoWorldMeasure::ForestShare:
	{
		int32 Land = 0, Forest = 0;
		for (int32 Cell = 0; Cell < Grid->Num(); ++Cell) { Land += Altitude[Cell] >= 0.f; Forest += Altitude[Cell] >= 0.f && TreeCover[Cell] >= Config->MinCanopyCover; }
		return float(Forest) / FMath::Max(1, Land);
	}
	case EEvoWorldMeasure::RecentExtinctions:
	{
		int32 Lost = 0;
		for (const FEvoSpecies& S : Species) { Lost += S.bExtinct && GetSimTime() - S.ExtinctTime <= 300.f; }
		return Lost;
	}
	case EEvoWorldMeasure::PopulationFall:
	{
		int32 Peak = 0;
		for (const int32 Count : Chronicle.RecentPopulations) { Peak = FMath::Max(Peak, Count); }
		return Peak >= 60 ? 1.f - float(Total) / Peak : 0.f;
	}
	case EEvoWorldMeasure::Crossings:
	{
		int32 Sum = 0;
		for (const FEvoSpecies& S : Species) { Sum += S.Ecology.Crossings; }
		return Sum;
	}
	case EEvoWorldMeasure::Generation:
	{
		int32 Best = 0;
		for (const FEvoSpecies& S : Species) { Best = FMath::Max(Best, S.MaxGeneration); }
		return Best;
	}
	case EEvoWorldMeasure::Cooling: return -GlobalTemperatureDrift;
	case EEvoWorldMeasure::Warming: return GlobalTemperatureDrift;
	default: return 0.f;
	}
}

const FEvoEvent* UEvoSimulationSubsystem::FindRuleEvent(const FEvoWorldRule& Rule, int32 SinceEventId) const
{
	return Rule.bEvent ? Events.FindByPredicate([&](const FEvoEvent& E)
	{
		return E.Id > SinceEventId && E.Type == Rule.Event && (Rule.Biome < 0 || E.Context.Biome == Rule.Biome)
			&& (Rule.Value < 0.f || FMath::IsNearlyEqual(E.Consequence.After, Rule.Value, 0.01f)) && (Rule.Subject.IsNone() || IsAbout(E, Rule.Subject));
	}) : nullptr;
}

bool UEvoSimulationSubsystem::MeetsWorldRule(const FEvoWorldRule& Rule, int32 SinceEventId, int32& OutEventId, float& OutValue) const
{
	OutEventId = INDEX_NONE;
	OutValue = 0.f;
	// Milestones of body forms: the persistent proof of the life registry, whatever is left of the event history.
	if (!Rule.Milestone.IsNone())
	{
		const FEvoBodyMilestone* Proof = Life.FindMilestone(Rule.Milestone, EEvoMilestoneStage::Appearance);
		if (!Proof || Proof->EventId <= SinceEventId) { return false; }
		OutEventId = Proof->EventId;
		OutValue = Proof->First;
		return true;
	}
	if (const FEvoEvent* Event = FindRuleEvent(Rule, SinceEventId))
	{
		OutEventId = Event->Id;
		OutValue = Event->Consequence.After;
		return true;
	}
	if (Rule.Measure != EEvoWorldMeasure::None)
	{
		OutValue = MeasureWorld(Rule.Measure);
		return OutValue >= Rule.Minimum;
	}
	if (!Rule.Trait.IsNone())
	{
		OutValue = CountTraitCarriers(Rule.Trait, Rule.TraitMinimum);
		return OutValue >= Rule.Carriers;
	}
	return false;
}

void UEvoSimulationSubsystem::UpdateChronicle()
{
	const UEvoChronicleDefinition* Definition = GetChronicleDefinition();
	if (!Definition) { return; }
	const float Now = GetSimTime();
	if (Now >= Chronicle.NextSample)
	{
		Chronicle.NextSample = Now + 30.f;
		Chronicle.RecentPopulations.Add(Creatures.Num());
		if (Chronicle.RecentPopulations.Num() > 10) { Chronicle.RecentPopulations.RemoveAt(0); }
	}
	for (int32 Index = 0; Index < Chronicle.Interventions.Num(); ++Index)
	{
		FEvoIntervention& Gesture = Chronicle.Interventions[Index];
		if (Definition->Looks.IsValidIndex(Gesture.Looks) && Now - Gesture.Time >= Definition->Looks[Gesture.Looks])
		{
			++Gesture.Looks;
			LookBack(Gesture);
		}
	}

	auto Announce = [this](EEvoEventType Type, FName Id, const FText& Title, EEvoEventImportance Importance, int32 SourceEvent, float Measured, const FEvoBodyMilestone* Proof = nullptr)
	{
		FEvoEvent Event;
		Event.Type = Type;
		Event.Category = EEvoEventCategory::Historic;
		Event.Importance = Importance;
		const FEvoEvent* Origin = SourceEvent != INDEX_NONE ? FindEvent(SourceEvent) : nullptr;
		if (Origin)
		{
			Event.Species = Origin->Species;
			Event.Context = Origin->Context;
		}
		else if (Proof)
		{
			// The milestone's event left the history: its proof still says who, where and when.
			Event.Species.Add({ Proof->SpeciesId, EEvoEventRole::Subject, 1 });
			Event.Context = MakeEventContext(Proof->SpeciesId, Proof->Cell);
		}
		else { Event.Context = MakeEventContext(INDEX_NONE, INDEX_NONE); }
		Event.Cause.Kind = EEvoEventCauseKind::Chronicle;
		Event.Cause.Source = Id;
		Event.Cause.SourceName = Title;
		Event.Cause.EventId = SourceEvent;
		Event.Consequence.After = Measured;
		return AddEvent(Event);
	};
	int32 SourceEvent = INDEX_NONE;
	float Value = 0.f;
	for (const FEvoFirstDefinition& First : Definition->Firsts)
	{
		if (Chronicle.Firsts.ContainsByPredicate([&First](const FEvoFirstRecord& R) { return R.Id == First.Id; })) { continue; }
		// Firsts look at the whole history: one added to the data later is found in an old game too.
		if (!MeetsWorldRule(First.Rule, INDEX_NONE, SourceEvent, Value)) { continue; }
		FEvoFirstRecord Record;
		Record.Id = First.Id;
		const FEvoEvent* Origin = SourceEvent != INDEX_NONE ? FindEvent(SourceEvent) : nullptr;
		const FEvoBodyMilestone* Proof = First.Rule.Milestone.IsNone() ? nullptr : Life.FindMilestone(First.Rule.Milestone, EEvoMilestoneStage::Appearance);
		Record.Time = Origin ? Origin->Time : Proof ? Proof->Time : Now;
		Record.EventId = Announce(EEvoEventType::HistoricFirst, First.Id, First.Title, EEvoEventImportance::Notable, SourceEvent, Value, Proof);
		Chronicle.Firsts.Add(Record);
	}

	const FEvoEraRecord* Current = Chronicle.Eras.IsEmpty() ? nullptr : &Chronicle.Eras.Last();
	for (const FEvoEraDefinition& Era : Definition->Eras)
	{
		const bool bStart = !Current;
		if (!bStart)
		{
			if (Now - Current->StartTime < Definition->MinEraSeconds) { break; }
			const bool bKnown = Chronicle.Eras.ContainsByPredicate([&Era](const FEvoEraRecord& R) { return R.Id == Era.Id; });
			if (Era.Id == Current->Id || (bKnown && !Era.bRepeats) || (!Era.After.IsNone() && Era.After != Current->Id)) { continue; }
			if (!MeetsWorldRule(Era.Rule, Current->EventId, SourceEvent, Value)) { continue; }
		}
		FEvoEraRecord Record;
		Record.Id = Era.Id;
		Record.StartTime = Now;
		Record.Value = bStart ? Creatures.Num() : Value;
		// The first era of a game is written without a banner: nothing has happened yet.
		Record.EventId = Announce(EEvoEventType::Era, Era.Id, Era.Title, bStart ? EEvoEventImportance::Minor : EEvoEventImportance::Notable, bStart ? INDEX_NONE : SourceEvent, Record.Value);
		Chronicle.Eras.Add(Record);
		break;
	}
	Chronicle.LastEventId = Events.IsEmpty() ? Chronicle.LastEventId : Events.Last().Id;
}

// ------------------------------------------------------------------------------------------------
// Titles

float UEvoSimulationSubsystem::MeasureSpecies(const FEvoSpecies& S, EEvoSpeciesMeasure Measure) const
{
	switch (Measure)
	{
	case EEvoSpeciesMeasure::PeakPopulation: return S.PeakPopulation;
	case EEvoSpeciesMeasure::Lifetime: return ((S.bExtinct ? S.ExtinctTime : GetSimTime()) - S.FoundedTime) / 60.f;
	case EEvoSpeciesMeasure::Generations: return S.MaxGeneration - S.FoundedGeneration;
	case EEvoSpeciesMeasure::Daughters: return GetDaughterSpecies(S.Id).Num();
	case EEvoSpeciesMeasure::Crossings: return S.Ecology.Crossings;
	case EEvoSpeciesMeasure::Migrations: return S.Ecology.Routes.Num();
	case EEvoSpeciesMeasure::Biomes: return FMath::CountBits64(static_cast<uint64>(S.ColonizedBiomes));
	case EEvoSpeciesMeasure::Cold: return -S.BestColdLimit;
	case EEvoSpeciesMeasure::Heat: return S.BestHeatLimit;
	case EEvoSpeciesMeasure::Glides: return S.Glides;
	case EEvoSpeciesMeasure::Foods: return S.KnownFoods > 0 ? FMath::CountBits64(static_cast<uint64>(S.KnownFoods)) : 0;
	default: return 0.f;
	}
}

TArray<TPair<int32, float>> UEvoSimulationSubsystem::GetSpeciesTitles(int32 SpeciesId) const
{
	TArray<TPair<int32, float>> Out;
	const UEvoChronicleDefinition* Definition = GetChronicleDefinition();
	// A title compares species: the only one the planet ever had stands out from nobody.
	if (!Definition || Species.Num() < 2) { return Out; }
	for (int32 Index = 0; Index < Definition->Titles.Num(); ++Index)
	{
		const FEvoTitleDefinition& Title = Definition->Titles[Index];
		int32 Best = INDEX_NONE;
		float BestValue = 0.f;
		for (const FEvoSpecies& S : Species)
		{
			const float Value = MeasureSpecies(S, Title.Measure);
			if (Value >= Title.Minimum && (Best == INDEX_NONE || Value > BestValue)) { Best = S.Id; BestValue = Value; }
		}
		if (Best == SpeciesId && Best != INDEX_NONE) { Out.Emplace(Index, BestValue); }
	}
	return Out;
}
