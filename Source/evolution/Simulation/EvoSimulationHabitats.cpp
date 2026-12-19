// Evolution — access, local daylight, dispersal, infections and observed group movements.
#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Planet/EvoHexGrid.h"

const FEvoHabitat* UEvoSimulationSubsystem::Habitat(uint8 Layer) const
{
	return Layer < EvoLayerCount && Config->Habitats.IsValidIndex(HabitatIndex[Layer])
		? &Config->Habitats[HabitatIndex[Layer]] : nullptr;
}

int32 UEvoSimulationSubsystem::AbilitiesOf(const FEvoCreature& C) const
{
	int32 Mask = 0;
	for (const FEvoAdaptationRule& Rule : Config->Adaptations)
	{
		if (C.Phenotype.BodyMass <= Rule.MaxMass && GenomeConfig->GetModuleLevel(C.Genome, Rule.Module) >= Rule.Level
			&& C.Phenotype.GetTrait(GenomeConfig->FindTrait(Rule.Trait)) >= Rule.Minimum)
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
	default: return IsWalkable(Cell) && Biomass[Cell] >= H->MinGrass * Config->MaxBiomass && Fertility[Cell] >= H->MinFertility;
	}
}

bool UEvoSimulationSubsystem::CanOccupy(const FEvoCreature& C, int32 Cell, uint8 Layer) const
{
	const FEvoHabitat* H = Habitat(Layer);
	return (!H || (HasAbility(C, H->Requires) && C.Phenotype.BodyMass <= H->MaxMass))
		&& (Layer != static_cast<uint8>(EEvoHabitatLayer::Canopy) || CanClimb(C.Phenotype))
		&& IsLayerOpen(Cell, Layer);
}

float UEvoSimulationSubsystem::GetSunAngle() const
{
	return FMath::Fmod(35.f + 360.f * GetSimTime() / FMath::Max(10.f, Config->DaySeconds), 360.f);
}

bool UEvoSimulationSubsystem::IsNight(int32 Cell) const
{
	return (SunDirection | Grid->GetCellCenter(Cell)) < 0.f;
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
		if (Rule.Ability != Ability) { continue; }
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
	E.Fever = Config->Health.Duration * (1.f - 0.4f * C.Phenotype.Resistance);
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
		const float Susceptible = 1.f - C.Phenotype.Resistance;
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

TArray<float> UEvoSimulationSubsystem::GetEcologyMap(EEvoHeatmapSource Source) const
{
	TArray<float> Values;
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
