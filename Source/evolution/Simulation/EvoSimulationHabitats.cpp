// Evolution — access, local daylight, dispersal, infections and observed group movements.
#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoHexGrid.h"
#include "Ecology/EvoFoodResource.h"

const FEvoHabitat* UEvoSimulationSubsystem::Habitat(uint8 Layer) const
{
	return Layer < EvoLayerCount && RawConfig->Habitats.IsValidIndex(HabitatIndex[Layer])
		? &RawConfig->Habitats[HabitatIndex[Layer]] : nullptr;
}

bool UEvoSimulationSubsystem::MeetsRule(const FEvoCreature& C, const FEvoAdaptationRule& Rule) const
{
	return C.Phenotype.BodyMass <= Rule.MaxMass && GenomeConfig->GetModuleLevel(C.Genome, Rule.Module) >= Rule.Level
		&& C.Phenotype.GetTrait(GenomeConfig->FindTrait(Rule.Trait)) >= Rule.Minimum
		&& C.Phenotype.Body.Undulation >= Rule.MinUndulation
		&& C.Phenotype.Body.Traction >= Rule.MinTraction
		&& C.Phenotype.Body.Lift >= Rule.MinLift
		&& C.Phenotype.Body.Paddle >= Rule.MinPaddle;
}

int32 UEvoSimulationSubsystem::AbilitiesOf(const FEvoCreature& C) const
{
	int32 Mask = 0;
	for (const FEvoAdaptationRule& Rule : Config->Adaptations)
	{
		if (MeetsRule(C, Rule))
		{
			Mask |= 1 << static_cast<int32>(Rule.Ability);
		}
	}
	return Mask;
}

bool UEvoSimulationSubsystem::IsLayerOpen(int32 Cell, uint8 Layer) const
{
	if (!Altitude.IsValidIndex(Cell)) { return false; }
	using L = EEvoHabitatLayer;
	const FEvoHabitat* H = Habitat(Layer);
	if (!H) { return Layer == 0 ? IsWalkable(Cell) : Layer == 1 && HasCanopy(Cell); }
	switch (H->Layer)
	{
	case L::Canopy: return HasCanopy(Cell);
	case L::Air: return true;
	case L::Water:
	case L::Seabed: return Altitude[Cell] < 0.f && -Altitude[Cell] <= H->MaxDepth;
	default: return IsWalkable(Cell) && Biomass[Cell] >= H->MinGrass * RawConfig->MaxBiomass && Fertility[Cell] >= H->MinFertility;
	}
}

bool UEvoSimulationSubsystem::CanOccupy(const FEvoCreature& C, int32 Cell, uint8 Layer) const
{
	const FEvoHabitat* H = Habitat(Layer);
	return (!H || (HasAbility(C, H->Requires) && C.Phenotype.BodyMass <= H->MaxMass))
		&& (Layer != static_cast<uint8>(EEvoHabitatLayer::Canopy) || CanClimb(C.Phenotype))
		&& IsLayerOpen(Cell, Layer);
}

float UEvoSimulationSubsystem::GetSunAngle(bool bInterpolateForDisplay) const
{
	// Biological rules still read the angle at the last completed simulation step.
	const float Substep = bInterpolateForDisplay ? GetInterpolationAlpha() * GetStepDuration() : 0.f;
	// The length of the day of the levers (phase 7E-3); the shift keeps the sun where it was when the length changed.
	if (SkyLevers.DayShift != 0.0)
	{
		return static_cast<float>(FMath::Fmod(35.0 + 360.0 * (GetSimTime() + Substep) / FMath::Max(10.f, GetDaySeconds()) + SkyLevers.DayShift, 360.0));
	}
	return FMath::Fmod(35.f + 360.f * (GetSimTime() + Substep) / FMath::Max(10.f, GetDaySeconds()), 360.f);
}

bool UEvoSimulationSubsystem::IsNight(int32 Cell) const
{
	return (SunDirection | Grid->GetCellCenter(Cell)) < 0.f || (ZoneDark.IsValidIndex(Cell) && ZoneDark[Cell]);
}

void UEvoSimulationSubsystem::ObserveAbility(const FEvoCreature& C, EEvoAdaptation Ability)
{
	if (Ability == EEvoAdaptation::None || !HasAbility(C, Ability)) { return; }
	FEvoSpecies& S = Species[C.SpeciesId];
	const int32 Bit = 1 << static_cast<int32>(Ability);
	if (S.Ecology.Discoveries & Bit) { return; }
	S.Ecology.Discoveries |= Bit;
	for (const FEvoAdaptationRule& Rule : Config->Adaptations)
	{
		// Several rules can give the same ability (claws or a long legless body for burrows): report the one met.
		if (Rule.Ability != Ability || !MeetsRule(C, Rule)) { continue; }
		const int32 ModuleLevel = GenomeConfig->GetModuleLevel(C.Genome, Rule.Module);
		const FName Id = StaticEnum<EEvoAdaptation>()->GetNameByValue(static_cast<int64>(Ability));
		AddLineageEvent(S, EEvoLineageEventType::Innovation, INDEX_NONE, C.Id, ModuleLevel, Id);
		FEvoEvent Event;
		Event.Type = EEvoEventType::Innovation;
		Event.Importance = EEvoEventImportance::Notable;
		Event.Category = EEvoEventCategory::Biological;
		Event.Species.Add({S.Id, EEvoEventRole::Subject, 1});
		Event.Context = MakeEventContext(S.Id, C.Cell);
		Event.Cause.Kind = EEvoEventCauseKind::Morphology;
		Event.Cause.Source = Rule.Module;
		Event.Cause.Value = ModuleLevel;
		Event.Consequence.Trait = Id;
		Event.Consequence.Count = 1;
		AddEvent(Event);
		break;
	}
}

void UEvoSimulationSubsystem::TrackMove(FEvoCreature& C, int32 Destination)
{
	if (C.Cell == Destination) { return; }
	FEvoEcologyState& E = C.Ecology;
	// Islands: arriving on another land mass than the last one stood on.
	const int32 Land = GetLandId(Destination);
	if (Land != INDEX_NONE)
	{
		if (E.HomeLand != INDEX_NONE && E.HomeLand != Land) { ++Species[C.SpeciesId].Ecology.Crossings; }
		E.HomeLand = Land;
	}
	if (E.Trail.IsEmpty()) { E.Trail.Add(C.Cell); }
	// Erase loops without drawing shortcuts through barriers.
	const int32 Earlier = E.Trail.Find(Destination);
	if (Earlier != INDEX_NONE) { E.Trail.SetNum(Earlier + 1, EAllowShrinking::No); }
	else
	{
		if (E.Trail.Num() >= 24) { E.Trail.RemoveAt(0, 1, EAllowShrinking::No); }
		E.Trail.Add(Destination);
	}
	if (E.SeedLife > 0.f && E.SeedOrigin != Destination && IsWalkable(Destination))
	{
		const float Room = ComputeTreeCapacity(Destination) - TreeCover[Destination];
		if (Room > 0.f && Config->SeedBoost > 0.f)
		{
			TreeCover[Destination] += FMath::Min(Room, Config->SeedBoost);
			++Species[C.SpeciesId].Ecology.Dispersals;
			SeedingTime[Destination] = GetSimTime();
			E.SeedLife = 0.f;
			RecordAction(C, EEvoCreatureAction::Seeds);
			PendingActions.Last().Cell = Destination;
		}
	}
}

void UEvoSimulationSubsystem::DetectMigrations()
{
	// Require actual travellers from the same neighbourhood reaching the same new area.
	// Keep the largest cohort per species per window, with a representative's exact path.
	const float Angle = Grid->GetMeanCellAngle();
	const float Distance = FMath::Square(Angle * FMath::Max(2, Config->MigrationRings) * 0.9f);
	const float Nearby = FMath::Square(Angle * 1.65f);
	TArray<int32> Movers;
	for (int32 I = 0; I < Creatures.Num(); ++I)
	{
		const auto& Trail = Creatures[I].Ecology.Trail;
		if (Trail.Num() > 1 && FVector3f::DistSquared(Grid->GetCellCenter(Trail[0]), Grid->GetCellCenter(Trail.Last())) >= Distance)
		{
			Movers.Add(I);
		}
	}
	TMap<int32, FIntPoint> Best;
	for (int32 I : Movers)
	{
		const FEvoCreature& C = Creatures[I];
		int32 Group = 0;
		for (int32 J : Movers)
		{
			const FEvoCreature& Peer = Creatures[J];
			if (Peer.SpeciesId == C.SpeciesId && FVector3f::DistSquared(Grid->GetCellCenter(C.Cell), Grid->GetCellCenter(Peer.Cell)) <= Nearby
				&& FVector3f::DistSquared(Grid->GetCellCenter(C.Ecology.Trail[0]), Grid->GetCellCenter(Peer.Ecology.Trail[0])) <= Nearby)
			{
				++Group;
			}
		}
		if (Group < FMath::Max(2, Config->MigrationGroup)) { continue; }
		FIntPoint& Winner = Best.FindOrAdd(C.SpeciesId, FIntPoint::ZeroValue);
		if (Group > Winner.Y) { Winner = FIntPoint(I, Group); }
	}
	for (FEvoSpecies& S : Species)
	{
		const FIntPoint* Winner = Best.Find(S.Id);
		if (!Winner) { continue; }
		const FEvoCreature& C = Creatures[Winner->X];
		auto& Routes = S.Ecology.Routes;
		if (Routes.Num() >= 8) { Routes.RemoveAt(0); }
		FEvoRoute& Route = Routes.AddDefaulted_GetRef();
		Route.Cells = C.Ecology.Trail;
		Route.Group = Winner->Y;
		Route.Time = GetSimTime();
		Route.Generation = S.MaxGeneration;
		FEvoEvent Event;
		Event.Type = EEvoEventType::Migration;
		Event.Category = EEvoEventCategory::Geographic;
		Event.Importance = EEvoEventImportance::Minor;
		Event.Context = MakeEventContext(S.Id, C.Cell);
		Event.Species.Add({S.Id, EEvoEventRole::Subject, Route.Group});
		Event.Consequence.Before = Route.Cells[0];
		Event.Consequence.After = Route.Cells.Last();
		Event.Consequence.Count = Route.Group;
		AddEvent(Event);
	}
	for (FEvoCreature& C : Creatures) { C.Ecology.Trail.Reset(); }
}

void UEvoSimulationSubsystem::Infect(FEvoCreature& C, bool bContact)
{
	FEvoEcologyState& E = C.Ecology;
	if (E.Fever > 0.f || E.Immunity > 0.f || Config->Health.Duration <= 0.f) { return; }
	E.Fever = Config->Health.Duration * (1.f - 0.4f * C.Phenotype.Resistance) * (FeatureDisease.IsValidIndex(C.Cell) ? FeatureDisease[C.Cell] : 1.f);
	FEvoEcologyRecord& Record = Species[C.SpeciesId].Ecology;
	++Record.Cases;
	Record.Transmissions += bContact;
	RecordAction(C, EEvoCreatureAction::Sick);
}

void UEvoSimulationSubsystem::UpdateEcology(float Dt)
{
	// Abstract game statuses. Sample contacts before applying new cases, once per simulation second.
	const FEvoAffliction& H = Config->Health;
	TArray<int32> Cases;
	Cases.Init(0, Species.Num());
	TArray<int32> Fever, Spontaneous, Parasites;
	for (int32 I = 0; I < Creatures.Num(); ++I)
	{
		FEvoCreature& C = Creatures[I];
		FEvoEcologyState& E = C.Ecology;
		FEvoEcologyRecord& Record = Species[C.SpeciesId].Ecology;
		E.SeedLife = FMath::Max(0.f, E.SeedLife - Dt);
		E.Immunity = FMath::Max(0.f, E.Immunity - Dt);
		if (E.Fever > 0.f)
		{
			++Cases[C.SpeciesId];
			E.Fever = FMath::Max(0.f, E.Fever - Dt);
			if (E.Fever == 0.f) { E.Immunity = H.Recovery; ++Record.Recoveries; }
		}
		if (E.ParasiteHost != C.SpeciesId) { E.Parasite = 0.f; }
		E.Parasite = FMath::Max(0.f, E.Parasite - Dt);
		if (!C.IsInHuntingReach(C.Layer)) { continue; }

		int32 Crowd = 1, Sick = 0, Carriers = 0;
		for (int32 K = CellListStart[C.Cell]; K < CellListStart[C.Cell + 1]; ++K)
		{
			const FEvoCreature& Peer = Creatures[CellListItems[K]];
			if (C.Id == Peer.Id || !Peer.IsInHuntingReach(C.Layer)) { continue; }
			// Fever can also cross to a daughter species. A parasite requires the exact host.
			if (Species[Peer.SpeciesId].LineageId != Species[C.SpeciesId].LineageId) { continue; }
			++Crowd;
			Sick += Peer.Ecology.Fever > 0.f;
			Carriers += Peer.Ecology.ParasiteHost == C.SpeciesId && Peer.SpeciesId == C.SpeciesId && Peer.Ecology.Parasite > 0.f;
		}
		const float Susceptible = (1.f - C.Phenotype.Resistance) * (FeatureDisease.IsValidIndex(C.Cell) ? FeatureDisease[C.Cell] : 1.f);
		const bool bDense = Crowd >= FMath::Max(2, H.MinCrowd);
		if (E.Fever <= 0.f && E.Immunity <= 0.f && (Sick || bDense)
			&& Rng.FRand() < Susceptible * (Sick ? H.ContactChance * Sick : H.OutbreakChance))
		{
			(Sick ? Fever : Spontaneous).Add(I);
		}
		if (E.Parasite <= 0.f && (Carriers || bDense) && Rng.FRand() < Susceptible * (Carriers ? H.ContactChance * 0.45f : H.ParasiteChance))
		{
			Parasites.Add(I);
		}
	}
	for (int32 I : Fever) { Infect(Creatures[I], true); }
	for (int32 I : Spontaneous) { Infect(Creatures[I], false); }
	for (int32 I : Parasites)
	{
		FEvoCreature& C = Creatures[I];
		C.Ecology.ParasiteHost = C.SpeciesId;
		C.Ecology.Parasite = H.ParasiteDuration;
		++Species[C.SpeciesId].Ecology.Infestations;
	}
	for (FEvoSpecies& S : Species)
	{
		if (Cases[S.Id] < FMath::Max(3, S.Population / 10) || GetSimTime() - S.Ecology.LastOutbreak < 90.f) { continue; }
		S.Ecology.LastOutbreak = GetSimTime();
		FEvoEvent Event;
		Event.Type = EEvoEventType::Outbreak;
		Event.Category = EEvoEventCategory::Catastrophic;
		Event.Importance = EEvoEventImportance::Notable;
		Event.Species.Add({S.Id, EEvoEventRole::Subject, Cases[S.Id]});
		Event.Context = MakeEventContext(S.Id, INDEX_NONE);
		Event.Cause.Kind = EEvoEventCauseKind::Pressure;
		Event.Cause.Pressure = EEvoSelectionPressure::Disease;
		Event.Consequence.Count = Cases[S.Id];
		AddEvent(Event);
	}
}

float UEvoSimulationSubsystem::LayerPotential(int32 Cell, uint8 Layer) const
{
	if (Layer >= EvoLayerCount || !IsLayerOpen(Cell, Layer)) { return 0.f; }
	const FEvoHabitat* H = Habitat(Layer);
	const int32 Hunters = GetLayerPredators(Cell, Layer);
	const int32 Prey = FMath::Max(0, GetLayerCount(Cell, Layer) - Hunters);
	// A niche for a body meeting the access requirements, not a forecast of its evolution.
	float Energy = 0.f;
	for (const int32 F : GetLayerFoods(Layer)) { Energy += GetFoodAmount(F, Cell) * Foods[F]->EnergyValue; }
	const float Foraging = Energy / (1.f + 3.f * ZoneCompetition[Cell] * Prey + Hunters * HuntingAt(Cell));
	const float Hunting = 20.f * Prey * HuntingAt(Cell) / (1.f + Hunters * ZoneCompetition[Cell]);
	const float Cost = H ? FMath::Max(H->BurnScale, 0.1f) : 1.f;
	return FMath::Clamp(FMath::Max(Foraging, Hunting) / (80.f * Cost), 0.f, 1.f);
}

float UEvoSimulationSubsystem::HuntingOpportunity(int32 Cell) const
{
	if (!IsLayerOpen(Cell, 0)) { return 0.f; }
	auto Available = [this](int32 At)
	{
		return FMath::Max(0, GetLayerCount(At, 0) - GetLayerPredators(At, 0)) * HuntingAt(At);
	};
	float Prey = Available(Cell);
	for (int32 Neighbor : Grid->GetNeighbors(Cell)) { Prey += Available(Neighbor); }
	return FMath::Clamp(Prey / (8.f + GetLayerPredators(Cell, 0)), 0.f, 1.f);
}

TArray<float> UEvoSimulationSubsystem::GetEcologyMap(EEvoHeatmapSource Source) const
{
	TArray<float> Values;
	const int32 N = Grid->Num();
	if (Source == EEvoHeatmapSource::Potential)
	{
		// Per layer: food energy per occupant, discounted by the cost of living there. The best layer of each cell.
		Values.Init(0.f, N);
		for (int32 Cell = 0; Cell < N; ++Cell)
		{
			float Best = 0.f;
			for (uint8 L = 0; L < EvoLayerCount; ++L)
			{
				Best = FMath::Max(Best, LayerPotential(Cell, L));
			}
			Values[Cell] = Best;
		}
	}
	else if (Source == EEvoHeatmapSource::Refuges)
	{
		// Escapes from ground hunters: trees, burrows, water, sanctuaries.
		Values.Init(0.f, N);
		for (int32 Cell = 0; Cell < N; ++Cell)
		{
			float Refuge = 0.f;
			Refuge = FMath::Max(Refuge, HasCanopy(Cell) ? 0.6f : 0.f);
			Refuge = FMath::Max(Refuge, IsLayerOpen(Cell, static_cast<uint8>(EEvoHabitatLayer::Burrow)) ? 0.5f : 0.f);
			Refuge = FMath::Max(Refuge, Altitude[Cell] < 0.f ? 0.4f : 0.f);
			Refuge = FMath::Max(Refuge, 1.f - FMath::Min(HuntingAt(Cell), 1.f));
			Values[Cell] = Refuge;
		}
	}
	else if (Source == EEvoHeatmapSource::Famine)
	{
		// Prey within a pounce (the cell and its neighbours): where released hunters would go hungry.
		Values.Init(0.f, N);
		for (int32 Cell = 0; Cell < N; ++Cell)
		{
			if (Altitude[Cell] < 0.f) { continue; }
			Values[Cell] = 1.f - HuntingOpportunity(Cell);
		}
	}
	if (Source == EEvoHeatmapSource::Health)
	{
		Values.Init(0.f, Grid->Num());
		for (const FEvoCreature& C : Creatures)
		{
			if (C.Ecology.Fever > 0.f) { Values[C.Cell] = 1.f; }
			else if (C.Ecology.Parasite > 0.f && !Values[C.Cell]) { Values[C.Cell] = 0.5f; }
		}
	}
	else if (Source == EEvoHeatmapSource::Migration)
	{
		Values.Init(0.f, Grid->Num());
		for (const FEvoSpecies& S : Species)
		{
			if (S.Ecology.Routes.IsEmpty()) { continue; }
			const auto& Path = S.Ecology.Routes.Last().Cells;
			for (int32 I = 0; I < Path.Num(); ++I)
			{
				if (Values.IsValidIndex(Path[I])) { Values[Path[I]] = (I + 1.f) / Path.Num(); }
			}
		}
	}
	return Values;
}

bool UEvoSimulationSubsystem::CanReleasePair(int32 SpeciesId, int32 A, int32 B, int32 Size) const
{
	return Species.IsValidIndex(SpeciesId) && Size > 0 && Size <= (Config->MaxCreatures - Creatures.Num()) / 2
		&& A != B && IsLayerOpen(A, 0) && IsLayerOpen(B, 0)
		&& Creatures.ContainsByPredicate([SpeciesId](const FEvoCreature& C) { return C.bAlive && C.SpeciesId == SpeciesId; });
}

void UEvoSimulationSubsystem::ReleasePair(int32 SpeciesId, int32 A, int32 B, int32 Size)
{
	if (!CanReleasePair(SpeciesId, A, B, Size)) { return; }
	TArray<int32> Donors;
	for (int32 I = 0; I < Creatures.Num(); ++I)
	{
		FEvoCreature& C = Creatures[I];
		C.Ecology.Colony = INDEX_NONE;
		if (C.bAlive && C.SpeciesId == SpeciesId) { Donors.Add(I); }
	}
	Colonies.Reset();
	for (int32 Cell : { A, B })
	{
		FEvoColony& Group = Colonies.AddDefaulted_GetRef();
		Group.SpeciesId = SpeciesId;
		Group.Start = GetSimTime();
		Group.Founders = Size;
		Group.Cell = Cell;
	}
	// Take the same sample of existing genomes to each site, without a founder mutation.
	for (int32 I = 0; I < Size; ++I)
	{
		const int32 Donor = Donors[Rng.RandRange(0, Donors.Num() - 1)];
		const FEvoGenome Genome = Creatures[Donor].Genome;
		const int32 Generation = Creatures[Donor].Generation;
		for (int32 K = 0; K < 2; ++K)
		{
			const int32 Index = AddCreature(SpeciesId, Genome, Colonies[K].Cell, Generation, 0.8f);
			FEvoCreature& C = Creatures[Index];
			C.Age = C.Phenotype.MaturityAge;
			C.Ecology.Colony = K;
		}
	}
}

bool UEvoSimulationSubsystem::ComparePopulations(int32 SpeciesId, FEvoPopulationComparison& Out) const
{
	if (!Species.IsValidIndex(SpeciesId) || !GenomeConfig)
	{
		return false;
	}
	const bool bPaired = Colonies.Num() == 2 && Colonies[0].SpeciesId == SpeciesId;
	// Group the members by land mass (swimmers count on the land they last stood on); one land: inside / outside a zone.
	TMap<int32, TArray<int32>> ByLand;
	for (int32 I = 0; I < Creatures.Num(); ++I)
	{
		const FEvoCreature& C = Creatures[I];
		if (!C.bAlive) { continue; }
		if (bPaired)
		{
			if (Colonies.IsValidIndex(C.Ecology.Colony)) { ByLand.FindOrAdd(C.Ecology.Colony).Add(I); }
			continue;
		}
		if (C.SpeciesId != SpeciesId) { continue; }
		const int32 Land = GetLandId(C.Cell) != INDEX_NONE ? GetLandId(C.Cell) : C.Ecology.HomeLand;
		ByLand.FindOrAdd(Land).Add(I);
	}
	TArray<TPair<FText, TArray<int32>>> Groups;
	TArray<TPair<int32, TArray<int32>>> Lands;
	for (TPair<int32, TArray<int32>>& Pair : ByLand) { if (Pair.Key != INDEX_NONE && Pair.Value.Num() >= 3) { Lands.Emplace(Pair.Key, Pair.Value); } }
	Lands.Sort([](const TPair<int32, TArray<int32>>& A, const TPair<int32, TArray<int32>>& B) { return A.Value.Num() > B.Value.Num(); });
	if (bPaired)
	{
		Groups.Emplace(NSLOCTEXT("EvoExperiments", "SiteA", "Colony A"), ByLand.FindOrAdd(0));
		Groups.Emplace(NSLOCTEXT("EvoExperiments", "SiteB", "Colony B"), ByLand.FindOrAdd(1));
	}
	else if (Lands.Num() >= 2)
	{
		// The two most populated; each keeps its side while their numbers cross.
		if (Lands[0].Key > Lands[1].Key) { Lands.Swap(0, 1); }
		for (int32 K = 0; K < 2; ++K)
		{
			Groups.Emplace(FText::Format(NSLOCTEXT("EvoExperiments", "LandGroup", "Land {0}"), FText::AsNumber(Lands[K].Key + 1)), Lands[K].Value);
		}
	}
	else
	{
		TArray<int32> Inside, Outside;
		const FEvoExperimentZone* Zone = nullptr;
		for (const FEvoExperimentZone& Z : Zones)
		{
			int32 Local = 0;
			for (const FEvoCreature& C : Creatures)
			{
				Local += C.bAlive && C.SpeciesId == SpeciesId && ZoneOfCell[C.Cell] == Z.Id ? 1 : 0;
			}
			if (Local >= 3) { Zone = &Z; }
		}
		for (const TPair<int32, TArray<int32>>& Pair : ByLand)
		{
			for (const int32 I : Pair.Value)
			{
				const FEvoExperimentZone* Here = FindZoneAt(Creatures[I].Cell);
				if (!Here) { Outside.Add(I); }
				else if (Here == Zone) { Inside.Add(I); }
			}
		}
		if (!Zone || Inside.Num() < 3 || Outside.Num() < 3) { return false; }
		Groups.Emplace(FText::Format(NSLOCTEXT("EvoExperiments", "ZoneGroup", "Zone \"{0}\""), Zone->Label), Inside);
		Groups.Emplace(NSLOCTEXT("EvoExperiments", "OutsideGroup", "Outside the zone"), Outside);
	}
	Out.By = bPaired ? EEvoComparedBy::Colonies : Lands.Num() >= 2 ? EEvoComparedBy::Lands : EEvoComparedBy::Zone;
	const int32 NumGenes = GenomeConfig->NumGenes();
	FEvoPopulationGroup* Targets[2] = { &Out.A, &Out.B };
	for (int32 K = 0; K < 2; ++K)
	{
		FEvoPopulationGroup& G = *Targets[K];
		G = FEvoPopulationGroup();
		G.Place = Groups[K].Key;
		if (bPaired)
		{
			G.History = Colonies[K];
			G.HomeCell = Colonies[K].Cell;
		}
		int32 Adults = 0, Young = 0;
		int32 BiomeCounts[EvoBiomeCount] = {};
		double GeneSums[EvoMaxGenes] = {};
		TMap<int32, int32> Crowds;
		for (const int32 I : Groups[K].Value)
		{
			const FEvoCreature& C = Creatures[I];
			++G.Count;
			const int32 Here = ++Crowds.FindOrAdd(C.Cell);
			if (G.CrowdCell == INDEX_NONE || Here > Crowds[G.CrowdCell]) { G.CrowdCell = C.Cell; }
			G.SurvivingFounders += C.ParentId == INDEX_NONE ? 1 : 0;
			(C.Age >= C.Phenotype.MaturityAge ? Adults : Young) += 1;
			G.EnergyRatio += C.Energy / FMath::Max(C.Phenotype.MaxEnergy, 1.f);
			G.SickShare += C.Ecology.Fever > 0.f ? 1.f : 0.f;
			G.MeanAge += C.Age;
			G.Temperature += Temperature[C.Cell];
			G.Humidity += Humidity[C.Cell];
			G.MeanGeneration += C.Generation;
			++BiomeCounts[Biome[C.Cell]];
			for (int32 Gene = 0; Gene < NumGenes; ++Gene) { GeneSums[Gene] += C.Genome.Genes[Gene]; }
		}
		if (!bPaired) { G.HomeCell = G.CrowdCell; }
		// One to look at: an adult on the ground, among the crowd if there is one.
		int32 Best = -1;
		for (const int32 I : Groups[K].Value)
		{
			const FEvoCreature& C = Creatures[I];
			const int32 Seen = (C.Layer == static_cast<uint8>(EEvoHabitatLayer::Ground) ? 4 : 0) + (C.Cell == G.CrowdCell ? 2 : 0) + (C.Age >= C.Phenotype.MaturityAge ? 1 : 0);
			if (Seen > Best) { Best = Seen; G.Someone = C.Id; }
		}
		const float Count = FMath::Max(G.Count, 1);
		G.YoungPerAdult = static_cast<float>(Young) / FMath::Max(Adults, 1);
		G.EnergyRatio /= Count; G.SickShare /= Count; G.MeanAge /= Count; G.Temperature /= Count; G.Humidity /= Count; G.MeanGeneration /= Count;
		int32 BestBiome = 0;
		for (int32 B = 0; B < EvoBiomeCount; ++B) { BestBiome = BiomeCounts[B] > BiomeCounts[BestBiome] ? B : BestBiome; }
		G.Biome = static_cast<EEvoBiome>(BestBiome);
		for (int32 Gene = 0; Gene < NumGenes; ++Gene) { G.Genes.Values[Gene] = static_cast<float>(GeneSums[Gene] / Count); }
	}
	Out.TopGenes.Reset();
	if (!Out.A.Count || !Out.B.Count)
	{
		Out.Divergence = 0.f;
		return true;
	}
	Out.Divergence = GenomeDistance(Out.A.Genes.Values, Out.B.Genes.Values);
	TArray<int32> Order;
	for (int32 Gene = 0; Gene < NumGenes; ++Gene) { Order.Add(Gene); }
	Order.Sort([&Out](int32 X, int32 Y) { return FMath::Abs(Out.A.Genes.Values[X] - Out.B.Genes.Values[X]) > FMath::Abs(Out.A.Genes.Values[Y] - Out.B.Genes.Values[Y]); });
	for (int32 K = 0; K < FMath::Min(4, Order.Num()); ++K) { Out.TopGenes.Add(GenomeConfig->Genes[Order[K]].Id); }
	return true;
}
