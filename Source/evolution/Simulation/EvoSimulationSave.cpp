// Evolution — the state of the planet written down, read back, and its fingerprint.

#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationSnapshot.h"
#include "Ecology/EvoFoodResource.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSpeciesArchetype.h"

void UEvoSimulation::CaptureSnapshot(FEvoSimulationSnapshot& Out) const
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Evo_CaptureSnapshot);
	Out = FEvoSimulationSnapshot();
	Out.Version = FEvoSimulationSnapshot::CurrentVersion;
	if (!Grid.IsValid())
	{
		return;
	}

	Out.Seed = Seed;
	Out.RandomState = Rng.GetCurrentSeed();
	Out.GridSubdivisions = Grid->GetSubdivisions();
	Out.SimTime = SimTime;
	Out.NextStatsTime = NextStatsTime;
	Out.NextHistoryTime = NextHistoryTime;
	Out.NextSpeciationTime = NextSpeciationTime;
	Out.NextSelectionReportTime = NextSelectionReportTime;
	Out.EstablishedSpeciesSeconds = EstablishedSpeciesSeconds;
	Out.FactorLayout = MakeFactorLayout();
	Out.FoodLayout = MakeFoodLayout();
	Out.StepCount = StepCount;
	Out.NextCreatureId = NextCreatureId;
	Out.GlobalTemperatureDrift = GlobalTemperatureDrift;
	Out.GeneLayout = GenomeConfig->MakeGeneLayout();
	Out.ModuleLayout = GenomeConfig->MakeModuleLayout();
	Out.Altitude = Altitude;
	Out.Temperature = Temperature;
	Out.TemperatureOffset = TemperatureOffset;
	Out.TransientTemperature = TransientTemperature;
	Out.Humidity = Humidity;
	Out.HumidityOffset = HumidityOffset;
	Out.Fertility = Fertility;
	Out.Biomass = Biomass;
	Out.PlantCapacity = BiomassCapacity;
	Out.Biome = Biome;
	Out.MutationBoost = MutationBoost;
	Out.TreeCover = TreeCover;
	Out.HuntRemains = HuntRemains;
	Out.Fruit = Fruit;
	for (int32 F = 0; F < Foods.Num(); ++F)
	{
		if (FoodStocks.IsValidIndex(F) && FoodStocks[F].Num() > 0)
		{
			FEvoFoodStockSave& Stock = Out.FoodStocks.AddDefaulted_GetRef();
			Stock.Id = Foods[F]->Id;
			Stock.Amounts = FoodStocks[F];
		}
	}
	Out.Species = Species;
	Out.Events = Events;
	Out.NextEventId = NextEventId;
	Out.ClimateEventDrift = ClimateEventDrift;
	Out.Zones = Zones;
	Out.Blessings = Blessings;
	Out.NextZoneId = NextZoneId;
	Out.BlessingsGranted = BlessingsGranted;
	Out.Colonies = Colonies;
	Out.SeaLevel = SeaLevel;
	Out.Ground = Ground;
	Out.HumiditySetting = HumiditySetting;
	Out.Rainfall = Rainfall;
	Out.Sky = Calendar.GetLevers();
	CellLevers.Capture(GetGroundKinds(), Out.CellLevers);
	Out.Research = Research;
	Out.Chronicle = Chronicle;
	Out.Life = Life;
	Out.LostParents = LostParents;
	Out.Setup = Setup;
	Out.StartModel = StartModel;
	SaveFields(Out.Fields);
	for (const FEvoPlanting& Planting : Plantings)
	{
		if (!Planting.Cover.IsEmpty())
		{
			FEvoFoodStockSave& Saved = Out.Plantings.AddDefaulted_GetRef();
			Saved.Id = Planting.Id;
			Saved.Amounts = Planting.Cover;
		}
	}
	for (int32 F = 0; F < Factors.Num(); ++F)
	{
		if (Factors[F] && Factors[F]->UsesOffsetLayer())
		{
			FEvoFactorLayerSave& Layer = Out.FactorOffsets.AddDefaulted_GetRef();
			Layer.Id = Factors[F]->Id;
			Layer.Offsets = FactorOffsets[F];
		}
	}

	Out.Creatures.Reserve(Creatures.Num());
	for (const FEvoCreature& C : Creatures)
	{
		if (!C.bAlive)
		{
			continue;
		}
		FEvoCreatureSave& Save = Out.Creatures.AddDefaulted_GetRef();
		Save.Id = C.Id;
		Save.SpeciesId = C.SpeciesId;
		Save.Generation = C.Generation;
		Save.Genome = C.Genome;
		Save.Cell = C.Cell;
		Save.Energy = C.Energy;
		Save.Health = C.Health;
		Save.Age = C.Age;
		Save.ReproCooldown = C.ReproCooldown;
		Save.LifespanScale = C.LifespanScale;
		Save.ParentId = C.ParentId;
		Save.OtherParentId = C.OtherParentId;
		Save.MutationDistance = C.MutationDistance;
		Save.Layer = C.Layer;
		Save.Ecology = C.Ecology;
		Save.TargetCell = C.TargetCell;
		Save.FacingCell = C.FacingCell;
		Save.TargetLayer = C.TargetLayer;
		Save.MoveProgress = C.MoveProgress;
		Save.State = C.State;
		Save.ThinkTimer = C.ThinkTimer;
		Save.HuntTimer = C.HuntTimer;
		Save.FeedTimer = C.FeedTimer;
		Save.Origins = C.Origins;
		Save.Offspring = C.Offspring;
		// Version 16: free limbs (empty hands write nothing).
		if (C.Action.IsBusy())
		{
			Save.ActionKind = static_cast<uint8>(C.Action.Kind);
			Save.ActionPhase = static_cast<uint8>(C.Action.Phase);
			Save.ActionTimer = C.Action.Timer;
			Save.ActionFood = Foods.IsValidIndex(C.Action.Food) ? Foods[C.Action.Food]->Id : NAME_None;
			Save.ActionAmount = C.Action.Amount;
			Save.ActionTarget = C.Action.Target;
			Save.ActionOrigin = C.Action.Origin;
			Save.ActionPairKey = C.Action.PairKey;
		}
		Save.CarrierId = C.CarrierId;
	}
}

bool UEvoSimulation::RestoreSnapshot(UEvoLevelDefinition* InLevel, const FEvoSimulationSnapshot& Snapshot)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Evo_RestoreSnapshot);
	if (Snapshot.Version > FEvoSimulationSnapshot::CurrentVersion)
	{
		UE_LOG(LogEvolution, Warning, TEXT("Save version %d is newer than supported %d"), Snapshot.Version, FEvoSimulationSnapshot::CurrentVersion);
		return false;
	}

	LoadConfigs(InLevel);
	Setup = Snapshot.Setup;
	if (Setup.Seed == 0) { Setup.Seed = Snapshot.Seed; }
	StartModel = Snapshot.StartModel;
	ChoosePlanet(Setup.World);
	InitializeLayers(Snapshot.GridSubdivisions);
	const int32 N = Grid->Num();
	auto CopyLayer = [N](TArray<float>& Dest, const TArray<float>& Source)
	{
		if (Source.Num() == N) { Dest = Source; }
	};
	if (Snapshot.Altitude.Num() != N)
	{
		UE_LOG(LogEvolution, Warning, TEXT("Save grid does not match (%d cells, expected %d)"), Snapshot.Altitude.Num(), N);
		return false;
	}

	Seed = Snapshot.Seed;
	Rng.Initialize(Snapshot.RandomState);
	SimTime = Snapshot.SimTime;
	StepCount = Snapshot.StepCount;
	NextCreatureId = Snapshot.NextCreatureId;
	GlobalTemperatureDrift = Snapshot.GlobalTemperatureDrift;
	NextStatsTime = SimTime;
	NextHistoryTime = SimTime;
	NextSpeciationTime = SimTime + Config->SpeciationInterval;
	NextSelectionReportTime = SimTime + Config->SelectionReportInterval;
	if (Snapshot.Version >= 10)
	{
		NextStatsTime = Snapshot.NextStatsTime;
		NextHistoryTime = Snapshot.NextHistoryTime;
		NextSpeciationTime = Snapshot.NextSpeciationTime;
	}
	// Totals are kept by position: they only make sense with the foods, the factors and the causes of death they were counted with.
	const bool bSameWindow = Snapshot.Version >= 20 && Snapshot.FoodLayout == MakeFoodLayout() && Snapshot.FactorLayout == MakeFactorLayout();
	if (bSameWindow) { NextSelectionReportTime = Snapshot.NextSelectionReportTime; }
	EstablishedSpeciesSeconds = Snapshot.EstablishedSpeciesSeconds;
	CurrentHistoryInterval = Snapshot.Species.Num() > 0 ? Snapshot.Species[0].HistorySampleInterval : Config->HistoryInterval;

	CopyLayer(Altitude, Snapshot.Altitude);
	SeaLevel = Snapshot.SeaLevel;
	CopyLayer(Ground, Snapshot.Ground);
	CopyLayer(HumiditySetting, Snapshot.HumiditySetting);
	CopyLayer(Rainfall, Snapshot.Rainfall);
	// Version 18: levers of the world (older saves: the config's sky, nothing painted nor sheltered).
	Calendar.RestoreLevers(Snapshot.Sky);
	CellLevers.Restore(GetGroundKinds(), Snapshot.CellLevers, Grid->Num());
	for (const FEvoFoodStockSave& Saved : Snapshot.Plantings)
	{
		if (FEvoPlanting* Planting = const_cast<FEvoPlanting*>(FindPlanting(Saved.Id))) { CopyLayer(Planting->Cover, Saved.Amounts); }
	}
	RefreshFeatureLayers();
	CopyLayer(Temperature, Snapshot.Temperature);
	CopyLayer(TemperatureOffset, Snapshot.TemperatureOffset);
	CopyLayer(TransientTemperature, Snapshot.TransientTemperature);
	CopyLayer(Humidity, Snapshot.Humidity);
	CopyLayer(HumidityOffset, Snapshot.HumidityOffset);
	CopyLayer(Fertility, Snapshot.Fertility);
	CopyLayer(Biomass, Snapshot.Biomass);
	CopyLayer(MutationBoost, Snapshot.MutationBoost);
	CopyLayer(TreeCover, Snapshot.TreeCover);
	CopyLayer(HuntRemains, Snapshot.HuntRemains);
	CopyLayer(Fruit, Snapshot.Fruit);
	// Version 9: food stocks found again by Id (saves before it, or foods added since: carcasses empty,
	// produced foods at their capacity once the climate is restored below).
	TArray<bool> RestoredFoods;
	RestoredFoods.Init(false, Foods.Num());
	for (const FEvoFoodStockSave& Stock : Snapshot.FoodStocks)
	{
		const int32 F = FindFood(Stock.Id);
		if (F != INDEX_NONE && FoodStocks[F].Num() == N && Stock.Amounts.Num() == N)
		{
			CopyLayer(FoodStocks[F], Stock.Amounts);
			RestoredFoods[F] = true;
		}
	}
	for (const FEvoFactorLayerSave& Layer : Snapshot.FactorOffsets)
	{
		const int32 F = FindFactor(Layer.Id);
		if (F != INDEX_NONE)
		{
			CopyLayer(FactorOffsets[F], Layer.Offsets);
		}
	}

	RecomputeWaterInfluence();
	RefreshLands();
	// Saves before version 6 had no trees: they stand where the climate allows them.
	if (Snapshot.TreeCover.Num() != N || Snapshot.Fruit.Num() != N)
	{
		InitializeTrees();
	}
	ClassifyBiomes();
	for (int32 Cell = 0; Cell < N; ++Cell)
	{
		BiomassCapacity[Cell] = ComputePlantCapacity(Cell);
	}
	// Version 19: as the climate last left them, a few steps before the save.
	CopyLayer(BiomassCapacity, Snapshot.PlantCapacity);
	if (Snapshot.Biome.Num() == N) { Biome = Snapshot.Biome; }
	FillProducedFoods(&RestoredFoods);
	UpdateFactors(0.f);

	// Genomes are found again by gene / module Id: the genome config may have changed since the save.
	// Saves before version 4 stored no layout (known gene order, leg pairs in their own field).
	const TArray<FName> SavedGenes = Snapshot.Version >= 4 ? Snapshot.GeneLayout : UEvoGenomeConfig::GetLegacyGeneLayout(Snapshot.Version);
	const TArray<FName> SavedModules = Snapshot.Version >= 4 ? Snapshot.ModuleLayout : TArray<FName>();
	FEvoGenomeRemap Remap = FEvoGenomeRemap::Make(SavedGenes, SavedModules, GenomeConfig->MakeGeneLayout(), GenomeConfig->MakeModuleLayout());
	for (int32 G = 0; G < Remap.GeneFill.Num(); ++G)
	{
		Remap.GeneFill[G] = GenomeConfig->Genes[G].DefaultValue;
	}
	FEvoSimulationSnapshot Upgraded = Snapshot;
	RemapSnapshot(Upgraded, Remap);
	if (!Remap.bIdentity)
	{
		UE_LOG(LogEvolution, Log, TEXT("Save genomes remapped: %d genes / %d modules saved, %d / %d in the genome config"),
			SavedGenes.Num(), SavedModules.Num(), GenomeConfig->NumGenes(), GenomeConfig->NumModules());
		// What the config no longer knows is lost for good at the next save.
		auto TellLost = [](TArray<FName> Saved, const TArray<FName>& Known, const TCHAR* What)
		{
			Saved.RemoveAll([&Known](FName Id) { return Known.Contains(Id); });
			UE_CLOG(!Saved.IsEmpty(), LogEvolution, Warning, TEXT("Save: %s unknown to the genome config, their values are dropped: %s"), What, *FString::JoinBy(Saved, TEXT(", "), [](FName Id) { return Id.ToString(); }));
		};
		TellLost(SavedGenes, GenomeConfig->MakeGeneLayout(), TEXT("genes"));
		TellLost(SavedModules, GenomeConfig->MakeModuleLayout(), TEXT("modules"));
	}

	Species = MoveTemp(Upgraded.Species);
	for (FEvoSpecies& S : Species)
	{
		if (!Snapshot.FoodLayout.IsEmpty())
		{
			if (S.KnownFoods >= 0)
			{
				const int32 Old = S.KnownFoods;
				S.KnownFoods = (Old & (1 << Snapshot.FoodLayout.Num())) ? 1 << Foods.Num() : 0;
				for (int32 I = 0; I < Snapshot.FoodLayout.Num(); ++I)
				{
					const int32 Food = FindFood(Snapshot.FoodLayout[I]);
					if (Food != INDEX_NONE && (Old & (1 << I))) { S.KnownFoods |= 1 << Food; }
				}
			}
			const auto Previous = MoveTemp(S.SelectionReport.FoodSources);
			S.SelectionReport.FoodSources.Init(0.f, Foods.Num());
			for (int32 I = 0; I < Snapshot.FoodLayout.Num() && I < Previous.Num(); ++I)
			{
				const int32 Food = FindFood(Snapshot.FoodLayout[I]);
				if (Food != INDEX_NONE) { S.SelectionReport.FoodSources[Food] = Previous[I]; }
			}
		}
		GenomeConfig->Sanitize(S.FounderGenome);
		GenomeConfig->Sanitize(S.TypeSpecimen.Genome);
		for (FEvoSpecimenRecord& Specimen : S.Specimens) { GenomeConfig->Sanitize(Specimen.Genome); }
		for (FEvoAncestorForm& Form : S.AncestorForms)
		{
			GenomeConfig->Sanitize(Form.MeanGenome);
		}
		S.DeathsByCause.SetNumZeroed(EvoDeath::NumCauses());
		if (S.RecentHighDeaths.Num() > 0)
		{
			S.RecentHighDeaths.SetNumZeroed(EvoDeath::NumCauses());
		}
		// Archetypes are found again by Id (the config list may have changed since the save).
		const int32 ArchetypeIndex = Archetypes.IndexOfByPredicate([&S](const UEvoSpeciesArchetype* A) { return A && A->Id == S.ArchetypeId; });
		S.Archetype = ArchetypeIndex != INDEX_NONE ? ArchetypeIndex : 0;
		if (const UEvoSpeciesArchetype* Archetype = GetArchetype(S.Archetype))
		{
			S.Diet = Archetype->Diet;
			S.ArchetypeId = Archetype->Id;
		}
	}

	Creatures.Reset(Upgraded.Creatures.Num());
	for (const FEvoCreatureSave& Save : Upgraded.Creatures)
	{
		if (!Grid->IsValidCell(Save.Cell))
		{
			continue;
		}
		FEvoCreature& C = Creatures.AddDefaulted_GetRef();
		C.Id = Save.Id;
		C.SpeciesId = Save.SpeciesId;
		C.Generation = Save.Generation;
		C.ParentId = Save.ParentId;
		C.OtherParentId = Save.OtherParentId;
		C.MutationDistance = Save.MutationDistance;
		C.Genome = Save.Genome;
		GenomeConfig->Sanitize(C.Genome);
		const int32 ArchetypeIndex = Species.IsValidIndex(Save.SpeciesId) ? Species[Save.SpeciesId].Archetype : 0;
		C.Archetype = static_cast<uint8>(ArchetypeIndex);
		C.Diet = Species.IsValidIndex(Save.SpeciesId) ? Species[Save.SpeciesId].Diet : EEvoDiet::Herbivore;
		C.Phenotype = ComputePhenotype(C.Genome, ArchetypeIndex);
		C.LifespanScale = Save.LifespanScale;
		C.Phenotype.Lifespan *= C.LifespanScale;
		C.Cell = Save.Cell;
		C.FacingCell = Grid->GetNeighbors(Save.Cell)[0];
		C.Energy = Save.Energy;
		C.Health = Save.Health;
		C.Age = Save.Age;
		C.ReproCooldown = Save.ReproCooldown;
		C.Ecology = Save.Ecology;
		C.Origins = Save.Origins;
		C.Offspring = Save.Offspring;
		C.Abilities = AbilitiesOf(C);
		C.Layer = Save.Layer < EvoLayerCount ? Save.Layer : 0;
		C.TargetLayer = C.Layer;
		if (Snapshot.Version >= 7)
		{
			C.ThinkTimer = Save.ThinkTimer;
			C.HuntTimer = Save.HuntTimer;
			C.FeedTimer = Save.FeedTimer;
			C.State = Save.State == EEvoCreatureState::Eating ? Save.State : EEvoCreatureState::Idle;
			if (Grid->IsValidCell(Save.FacingCell))
			{
				C.FacingCell = Save.FacingCell;
			}
			if (Grid->IsValidCell(Save.TargetCell))
			{
				C.TargetCell = Save.TargetCell;
				C.TargetLayer = Save.TargetLayer < EvoLayerCount ? Save.TargetLayer : C.Layer;
				C.MoveProgress = FMath::Clamp(Save.MoveProgress, 0.f, 1.f);
				C.State = Save.State;
			}
		}
		else
		{
			C.ThinkTimer = Rng.FRandRange(0.f, GetTuning(ArchetypeIndex).ThinkInterval);
		}
		if (C.Genome.BodyGraph.IsPresent())
		{
			FEvoMilestoneMeasure Measures[EvoMilestones::Count];
			C.Milestones = EvaluateMilestones(C.Genome, C.Phenotype, Measures);
		}
		// Version 16: what the free limbs hold (food found again by Id: a food gone from the config is lost with it).
		if (Snapshot.Version >= 16 && Save.ActionKind != 0 && Save.ActionKind <= static_cast<uint8>(EEvoActionKind::Young))
		{
			C.Action.Kind = static_cast<EEvoActionKind>(Save.ActionKind);
			C.Action.Phase = static_cast<EEvoActionPhase>(FMath::Min<uint8>(Save.ActionPhase, static_cast<uint8>(EEvoActionPhase::Consume)));
			C.Action.Timer = Save.ActionTimer;
			C.Action.Food = static_cast<int8>(Save.ActionFood.IsNone() ? INDEX_NONE : FindFood(Save.ActionFood));
			C.Action.Amount = Save.ActionAmount;
			C.Action.Target = Save.ActionTarget;
			C.Action.Origin = Grid->IsValidCell(Save.ActionOrigin) ? Save.ActionOrigin : INDEX_NONE;
			C.Action.PairKey = Save.ActionPairKey;
			if (C.Action.Kind == EEvoActionKind::Food && C.Action.Food < 0) { C.Action = FEvoAction(); }
		}
		C.CarrierId = Snapshot.Version >= 16 ? Save.CarrierId : INDEX_NONE;
	}
	// Links between a carrier and its young, by Id whatever the order: both sides must agree, the young stands where it is held.
	for (FEvoCreature& C : Creatures)
	{
		if (C.CarrierId != INDEX_NONE)
		{
			const int32 CarrierIndex = FindCreatureIndex(C.CarrierId);
			const FEvoCreature* Carrier = CarrierIndex != INDEX_NONE ? &Creatures[CarrierIndex] : nullptr;
			if (!Carrier || Carrier->Action.Kind != EEvoActionKind::Young || Carrier->Action.Phase != EEvoActionPhase::Transport || Carrier->Action.Target != C.Id)
			{
				C.CarrierId = INDEX_NONE;
			}
			else
			{
				C.Cell = Carrier->Cell;
				C.Layer = C.TargetLayer = Carrier->Layer;
				C.TargetCell = INDEX_NONE;
				C.MoveProgress = 0.f;
			}
		}
	}
	for (FEvoCreature& C : Creatures)
	{
		if (C.Action.Kind == EEvoActionKind::Young && C.Action.Phase == EEvoActionPhase::Transport)
		{
			const int32 YoungIndex = FindCreatureIndex(C.Action.Target);
			if (YoungIndex == INDEX_NONE || Creatures[YoungIndex].CarrierId != C.Id) { C.Action = FEvoAction(); }
		}
	}
	RebuildOccupancy();
	// Older saves have no lineage records (the second test also catches any species left without one).
	if (Snapshot.Version < 3 || Species.ContainsByPredicate([](const FEvoSpecies& S) { return S.LineageId == INDEX_NONE; }))
	{
		UpgradeLineageRecords();
	}
	if (Snapshot.Version < 4)
	{
		UpgradeModuleRecords();
	}
	// Event history (version 5), or the main events rebuilt from the lineage records.
	ClimateEventDrift = Snapshot.Version >= 5 ? Snapshot.ClimateEventDrift : GlobalTemperatureDrift;
	Chronicle = Snapshot.Chronicle;
	Life = MoveTemp(Upgraded.Life);
	for (FEvoBodyChange& Change : Life.BodyChanges) { GenomeConfig->Sanitize(Change.Genome); }
	for (FEvoBodyMilestone& Milestone : Life.Milestones) { GenomeConfig->Sanitize(Milestone.Genome); }
	LostParents = MoveTemp(Upgraded.LostParents);
	RebuildMilestoneSeen();
	CarryLedger = FEvoCarryLedger();
	if (Life.Num() == 0)
	{
		// Older saves: the families start with the animals alive, in the order of their births.
		TArray<int32> Order;
		for (int32 I = 0; I < Creatures.Num(); ++I) { Order.Add(I); }
		Order.Sort([this](int32 A, int32 B) { return Creatures[A].Id < Creatures[B].Id; });
		for (const int32 I : Order)
		{
			const FEvoCreature& C = Creatures[I];
			Life.Add(C.Id, C.ParentId, C.OtherParentId, C.SpeciesId, C.Generation, GetSimTime() - C.Age);
		}
	}
	Research = Snapshot.Research;
	Research.bActive &= GetResearchTree() != nullptr;
	RefreshResearch();
	if (Snapshot.Version >= 11)
	{
		Zones = Snapshot.Zones;
		Blessings = Snapshot.Blessings;
		NextZoneId = Snapshot.NextZoneId;
		BlessingsGranted = Snapshot.BlessingsGranted;
		Colonies = Snapshot.Colonies;
		RebuildZoneLayers();
	}
	EventCause = FEventCauseScope();
	if (Snapshot.Version >= 5)
	{
		Events = Upgraded.Events;
		NextEventId = FMath::Max(Snapshot.NextEventId, Events.Num() > 0 ? Events.Last().Id + 1 : 0);
	}
	else
	{
		UpgradeEventRecords();
		// Biomes occupied now count as settled (no colonisation event for them).
		for (const FEvoCreature& C : Creatures)
		{
			if (Species.IsValidIndex(C.SpeciesId) && Biome.IsValidIndex(C.Cell))
			{
				Species[C.SpeciesId].ColonizedBiomes |= 1 << Biome[C.Cell];
			}
		}
	}
	// Fields of the world (version 17): older saves start from the state at loading, without traces.
	RestoreFields(Snapshot.Version >= 17 ? Snapshot.Fields : TArray<FEvoFieldSave>());
	// Levels present now count as seen (a module added to the config since the save would otherwise look new).
	// The last complete report stays visible; the window being measured goes on, or starts afresh when its totals cannot be read any more.
	for (FEvoSpecies& S : Species)
	{
		MarkSeenModules(S, S.FounderGenome);
		if (!bSameWindow || S.SelectionTally.Deaths.Num() != EvoDeath::NumCauses()) { ResetSelectionTally(S); }
	}
	for (const FEvoCreature& C : Creatures)
	{
		if (Species.IsValidIndex(C.SpeciesId))
		{
			MarkSeenModules(Species[C.SpeciesId], C.Genome);
		}
	}

	++TerrainVersion;
	++WorldGeneration;
	for (int32& Version : ChunkVersions)
	{
		++Version;
	}

	bRunning = true;
	SpeciationDiagnostics = FEvoSpeciationDiagnostics();
	ConceptionDiagnostics = FEvoConceptionDiagnostics();
	// The last sample may be slightly behind the current population. Sampling here would
	// spuriously trigger lineage events and shift the saved reporting schedule.
	if (Snapshot.Version < 10) { UpdateStatistics(false); }
	else { OnStatisticsUpdated.Broadcast(); }
	// Detection state missing from older saves: measured from now on.
	for (FEvoSpecies& S : Species)
	{
		InitializeEventWatch(S);
	}

	OnSimulationStarted.Broadcast();
	return true;
}

void UEvoSimulation::RemapSnapshot(FEvoSimulationSnapshot& Snapshot, const FEvoGenomeRemap& Remap)
{
	if (Remap.bIdentity)
	{
		return;
	}
	// Per-module arrays follow the module layout (missing modules: zero, recomputed or filled later).
	auto RemapModuleArray = [&Remap](auto& Values)
	{
		auto Source = Values;
		Values.SetNumZeroed(Remap.ModuleSource.Num());
		for (int32 Index = 0; Index < Values.Num(); ++Index)
		{
			const int32 From = Remap.ModuleSource[Index];
			Values[Index] = Source.IsValidIndex(From) ? Source[From] : 0;
		}
	};
	for (FEvoSpecies& S : Snapshot.Species)
	{
		Remap.Apply(S.FounderGenome);
		Remap.Apply(S.TypeSpecimen.Genome);
		for (FEvoSpecimenRecord& Specimen : S.Specimens) { Remap.Apply(Specimen.Genome); }
		for (FEvoAncestorForm& Form : S.AncestorForms)
		{
			Remap.Apply(Form.MeanGenome);
		}
		Remap.Apply(S.GeneMean, false);
		Remap.Apply(S.GeneMin, false);
		Remap.Apply(S.GeneMax, false);
		Remap.Apply(S.GeneStdDev, true);
		for (FEvoGeneVector& Sample : S.GeneHistory)
		{
			Remap.Apply(Sample, false);
		}
		RemapModuleArray(S.ModuleMean);
		RemapModuleArray(S.SeenModuleLevels);
		Remap.Apply(S.AdaptationReference, false);
	}
	// The witnesses of the registry of lives keep a whole genome too.
	for (FEvoBodyChange& Change : Snapshot.Life.BodyChanges) { Remap.Apply(Change.Genome); }
	for (FEvoBodyMilestone& Milestone : Snapshot.Life.Milestones) { Remap.Apply(Milestone.Genome); }
	FEvoLostParents Lost;
	for (const int32 Id : Snapshot.LostParents.Ids)
	{
		FEvoGeneVector Values;
		FMemory::Memcpy(Values.Values, Snapshot.LostParents.Find(Id), sizeof(float) * FMath::Min<int32>(Snapshot.LostParents.GetStride(), EvoMaxGenes));
		Remap.Apply(Values, false);
		Lost.Add(Id, MakeArrayView(Values.Values, Remap.GeneSource.Num()));
	}
	Snapshot.LostParents = MoveTemp(Lost);
	for (FEvoCreatureSave& Save : Snapshot.Creatures)
	{
		Remap.Apply(Save.Genome);
		// The origins are bits per slot: they follow their genes.
		auto Move = [](uint64 Bits, const TArray<int32>& Source)
		{
			uint64 Out = 0;
			for (int32 I = 0; I < Source.Num() && I < 64; ++I) { if (Source[I] != INDEX_NONE && ((Bits >> Source[I]) & 1)) { Out |= 1ull << I; } }
			return Out;
		};
		Save.Origins.Father = static_cast<int64>(Move(static_cast<uint64>(Save.Origins.Father), Remap.GeneSource));
		Save.Origins.Mutated = static_cast<int64>(Move(static_cast<uint64>(Save.Origins.Mutated), Remap.GeneSource));
		Save.Origins.ModulesFather = static_cast<int32>(Move(static_cast<uint32>(Save.Origins.ModulesFather), Remap.ModuleSource));
		Save.Origins.ModulesMutated = static_cast<int32>(Move(static_cast<uint32>(Save.Origins.ModulesMutated), Remap.ModuleSource));
	}
}

uint32 UEvoSimulation::ComputeStateChecksum(EChecksum Format) const
{
	uint32 Hash = GetTypeHash(StepCount);
	auto MixFloats = [&Hash](const TArray<float>& Values)
	{
		Hash = FCrc::MemCrc32(Values.GetData(), Values.Num() * sizeof(float), Hash);
	};
	Hash = HashCombine(Hash, GetTypeHash(Rng.GetCurrentSeed()));
	Hash = HashCombine(Hash, GetTypeHash(NextCreatureId));
	MixFloats(Altitude);
	MixFloats(Temperature);
	MixFloats(Humidity);
	MixFloats(Biomass);
	MixFloats(Fertility);
	MixFloats(TreeCover);
	MixFloats(HuntRemains);
	MixFloats(Fruit);
	if (SeaLevel != 0.f) { MixFloats(Ground); }
	MixFloats(HumiditySetting);
	MixFloats(Rainfall);
	// Levers of the world: only once touched, so that a game without them keeps its checksum.
	if (const FEvoSkyLevers& Sky = Calendar.GetLevers(); Sky.IsSet())
	{
		Hash = HashCombine(Hash, GetTypeHash(Sky.SeasonTilt));
		Hash = HashCombine(Hash, GetTypeHash(Sky.DaySeconds));
		Hash = HashCombine(Hash, GetTypeHash(Sky.YearSeconds));
		Hash = HashCombine(Hash, GetTypeHash(Sky.DayShift));
		Hash = HashCombine(Hash, GetTypeHash(Sky.YearShift));
	}
	MixFloats(CellLevers.GetWindLayer());
	MixFloats(CellLevers.GetWeatherLayer());
	for (const TArray<float>& Paint : CellLevers.GetGroundLayers())
	{
		MixFloats(Paint);
	}
	if (Research.bActive)
	{
		for (const FName Node : Research.Nodes) { Hash = HashCombine(Hash, GetTypeHash(Node.ToString())); }
		Hash = HashCombine(Hash, GetTypeHash(Research.Milestones.Num()));
	}
	for (const FEvoPlanting& Planting : Plantings) { MixFloats(Planting.Cover); }
	for (const TArray<float>& Stock : FoodStocks)
	{
		MixFloats(Stock);
	}
	for (const FEvoCreature& C : Creatures)
	{
		Hash = HashCombine(Hash, GetTypeHash(C.Id));
		Hash = HashCombine(Hash, GetTypeHash(C.ParentId));
		Hash = HashCombine(Hash, GetTypeHash(C.OtherParentId));
		Hash = HashCombine(Hash, GetTypeHash(C.SpeciesId));
		Hash = FCrc::MemCrc32(C.Genome.Latent, sizeof(C.Genome.Latent), Hash);
		Hash = HashCombine(Hash, GetTypeHash(C.Cell));
		Hash = HashCombine(Hash, GetTypeHash(C.Energy));
		const FEvoEcologyState& E = C.Ecology;
		for (float Value : {C.Health, E.Fever, E.Immunity, E.Parasite, E.SeedLife}) { Hash = HashCombine(Hash, GetTypeHash(Value)); }
		Hash = HashCombine(Hash, GetTypeHash(E.ParasiteHost));
		Hash = HashCombine(Hash, GetTypeHash(E.SeedOrigin));
		Hash = FCrc::MemCrc32(E.Trail.GetData(), E.Trail.Num() * sizeof(int32), Hash);
		Hash = HashCombine(Hash, GetTypeHash(C.Layer));
		Hash = HashCombine(Hash, GetTypeHash(C.TargetCell));
		Hash = HashCombine(Hash, GetTypeHash(C.TargetLayer));
		Hash = HashCombine(Hash, GetTypeHash(C.MoveProgress));
		Hash = HashCombine(Hash, GetTypeHash(static_cast<uint8>(C.State)));
		Hash = FCrc::MemCrc32(C.Genome.Genes, sizeof(C.Genome.Genes), Hash);
		Hash = FCrc::MemCrc32(C.Genome.Modules, sizeof(C.Genome.Modules), Hash);
		// Free limbs, only when busy: empty hands hash as before.
		if (C.Action.IsBusy() || C.CarrierId != INDEX_NONE)
		{
			const FEvoAction& A = C.Action;
			Hash = HashCombine(Hash, GetTypeHash(static_cast<uint8>(A.Kind) | (static_cast<uint8>(A.Phase) << 4)));
			for (const float Value : { A.Timer, A.Amount }) { Hash = HashCombine(Hash, GetTypeHash(Value)); }
			for (const int32 Value : { static_cast<int32>(A.Food), A.Target, A.Origin, C.CarrierId }) { Hash = HashCombine(Hash, GetTypeHash(Value)); }
		}
		// Body graph field by field (never padding), only when present: genomes without one hash as before.
		const FEvoBodyGenome& Body = C.Genome.BodyGraph;
		if (Body.IsPresent())
		{
			for (uint8 Value : { Body.Version, Body.NumSegments, Body.NumPairs, Body.NumSenses }) { Hash = HashCombine(Hash, GetTypeHash(Value)); }
			// The archived V20 games counted slots but did not describe them.
			if (Format == EChecksum::WithSenseSlots)
			{
				for (int32 I = 0; I < Body.NumSenses; ++I)
				{
					const FEvoSenseSlotGene& Sense = Body.Senses[I];
					Hash = HashCombine(Hash, GetTypeHash(Sense.Key));
					Hash = HashCombine(Hash, GetTypeHash(static_cast<uint8>(Sense.Kind)));
					Hash = HashCombine(Hash, GetTypeHash(Sense.bPaired));
					Hash = HashCombine(Hash, GetTypeHash(Sense.Position));
					Hash = HashCombine(Hash, GetTypeHash(Sense.Height));
				}
			}
			for (int32 I = 0; I < Body.NumSegments; ++I)
			{
				Hash = HashCombine(Hash, GetTypeHash(Body.Segments[I].Key));
				Hash = HashCombine(Hash, GetTypeHash(Body.Segments[I].Weight));
			}
			for (int32 I = 0; I < Body.NumPairs; ++I)
			{
				const FEvoAppendageGene& P = Body.Pairs[I];
				for (uint8 Value : { P.Key, P.Anchor, static_cast<uint8>(P.Identity), static_cast<uint8>(P.Ancestral), static_cast<uint8>(P.Origin) }) { Hash = HashCombine(Hash, GetTypeHash(Value)); }
				for (float Value : { P.Position, P.Growth, P.Robustness }) { Hash = HashCombine(Hash, GetTypeHash(Value)); }
				Hash = HashCombine(Hash, GetTypeHash(P.OriginCarrier));
				// Tips of the limbs, only when set: plain paws hash as before.
				if (!P.HasPlainTip())
				{
					Hash = HashCombine(Hash, GetTypeHash(P.Digits));
					for (float Value : { P.Claw, P.Opposition, P.Dexterity }) { Hash = HashCombine(Hash, GetTypeHash(Value)); }
				}
				// Wing membranes and webbing, only when set.
				if (P.HasSurface())
				{
					for (float Value : { P.Vane, P.Webbing }) { Hash = HashCombine(Hash, GetTypeHash(Value)); }
				}
			}
		}
	}
	for (const FEvoSpecies& S : Species)
	{
		Hash = HashCombine(Hash, GetTypeHash(S.Population));
		Hash = HashCombine(Hash, GetTypeHash(S.TotalBirths));
		Hash = HashCombine(Hash, GetTypeHash(static_cast<uint8>(S.SplitKind)));
		Hash = HashCombine(Hash, GetTypeHash(S.Glides));
		Hash = HashCombine(Hash, GetTypeHash(S.Ecology.Discoveries));
		Hash = HashCombine(Hash, GetTypeHash(S.Ecology.Cases));
		Hash = HashCombine(Hash, GetTypeHash(S.Ecology.Dispersals));
		for (const FEvoRoute& Route : S.Ecology.Routes)
		{
			Hash = FCrc::MemCrc32(Route.Cells.GetData(), Route.Cells.Num() * sizeof(int32), Hash);
		}
		Hash = HashCombine(Hash, GetTypeHash(S.KeyEvents.Num()));
		Hash = HashCombine(Hash, GetTypeHash(S.AncestorForms.Num()));
	}
	Hash = HashCombine(Hash, GetTypeHash(NextEventId));
	Hash = HashCombine(Hash, GetTypeHash(Events.Num()));
	return Hash;
}
