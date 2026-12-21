// Evolution — structured events (vision 10.1): recorded by the systems that cause them, with a cause,
// a context, a consequence, the species involved and an importance. Detection only observes the
// simulation: no random draw and no change of state, so a seed plays the same game with or without it.

#include "Simulation/EvoSimulationSubsystem.h"
#include "Ecology/EvoFoodResource.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Genetics/EvoInnovationDefinition.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Algo/BinarySearch.h"

namespace EvoEventsPrivate
{
	static EEvoEventCategory DefaultCategory(EEvoEventType Type)
	{
		switch (Type)
		{
		case EEvoEventType::PopulationMilestone:
		case EEvoEventType::PopulationBoom:
		case EEvoEventType::PopulationCrash:
		case EEvoEventType::PressureShift:
			return EEvoEventCategory::Ecological;
		case EEvoEventType::Colonization:
			return EEvoEventCategory::Geographic;
		case EEvoEventType::Extinction:
		case EEvoEventType::DivinePower:
		case EEvoEventType::ClimateShift:
			return EEvoEventCategory::Catastrophic;
		default:
			return EEvoEventCategory::Biological;
		}
	}

	static FEvoEvent MakeEvent(EEvoEventType Type, EEvoEventImportance Importance)
	{
		FEvoEvent Event;
		Event.Type = Type;
		Event.Category = DefaultCategory(Type);
		Event.Importance = Importance;
		return Event;
	}

	static bool IsHarmful(const FEvoSelectionPressure& P)
	{
		return P.Impact == EEvoPressureImpact::Unfavorable || P.Impact == EEvoPressureImpact::VeryUnfavorable;
	}

	static const FEvoSelectionPressure* FindPressure(const FEvoSelectionReport& Report, EEvoSelectionPressure Kind, int32 FactorIndex)
	{
		return Report.Pressures.FindByPredicate([Kind, FactorIndex](const FEvoSelectionPressure& P)
		{
			return P.Kind == Kind && (Kind != EEvoSelectionPressure::Environment || P.FactorIndex == FactorIndex);
		});
	}

	static bool SamePressure(const FEvoEventCause& Cause, EEvoSelectionPressure Kind, int32 FactorIndex)
	{
		return Cause.Kind == EEvoEventCauseKind::Pressure && Cause.Pressure == Kind
			&& (Kind != EEvoSelectionPressure::Environment || Cause.FactorIndex == FactorIndex);
	}
}

// ------------------------------------------------------------------------------------------------
// History

int32 UEvoSimulationSubsystem::AddEvent(FEvoEvent& Event)
{
	Event.Id = NextEventId++;
	Event.Time = static_cast<float>(SimTime);

	const int32 MaxEvents = Config ? FMath::Max(16, Config->MaxEvents) : 500;
	if (Events.Num() >= MaxEvents)
	{
		// The oldest of the least important events goes first: the major moments of a long game stay.
		int32 Removed = INDEX_NONE;
		for (int32 Importance = 0; Importance <= static_cast<int32>(EEvoEventImportance::Major) && Removed == INDEX_NONE; ++Importance)
		{
			Removed = Events.IndexOfByPredicate([Importance](const FEvoEvent& E) { return static_cast<int32>(E.Importance) == Importance; });
		}
		Events.RemoveAt(Removed != INDEX_NONE ? Removed : 0);
	}
	Events.Add(Event);
	OnEventRecorded.Broadcast(Event);
	return Event.Id;
}

const FEvoEvent* UEvoSimulationSubsystem::FindEvent(int32 EventId) const
{
	// Ids grow with time and removals keep the order.
	const int32 Index = Algo::BinarySearchBy(Events, EventId, &FEvoEvent::Id);
	return Index != INDEX_NONE ? &Events[Index] : nullptr;
}

bool UEvoSimulationSubsystem::GetEvent(int32 EventId, FEvoEvent& OutEvent) const
{
	if (const FEvoEvent* Event = FindEvent(EventId))
	{
		OutEvent = *Event;
		return true;
	}
	return false;
}

TArray<FEvoEvent> UEvoSimulationSubsystem::GetSpeciesEvents(int32 SpeciesId) const
{
	return Events.FilterByPredicate([SpeciesId](const FEvoEvent& E) { return E.Involves(SpeciesId); });
}

int32 UEvoSimulationSubsystem::RecordEvent(FEvoEvent Event)
{
	if (Event.Context.TotalPopulation == 0 && Event.Context.LivingSpecies == 0)
	{
		Event.Context = MakeEventContext(Event.GetSpecies(EEvoEventRole::Subject), Event.Context.Cell);
	}
	return AddEvent(Event);
}

int32 UEvoSimulationSubsystem::FindLatestEvent(float SinceTime, TFunctionRef<bool(const FEvoEvent&)> Predicate) const
{
	for (int32 Index = Events.Num() - 1; Index >= 0 && Events[Index].Time >= SinceTime; --Index)
	{
		if (Predicate(Events[Index]))
		{
			return Events[Index].Id;
		}
	}
	return INDEX_NONE;
}

FEvoEventContext UEvoSimulationSubsystem::MakeEventContext(int32 SubjectSpeciesId, int32 Cell) const
{
	FEvoEventContext Context;
	Context.Cell = Cell;
	Context.Biome = Biome.IsValidIndex(Cell) ? Biome[Cell] : INDEX_NONE;
	Context.TemperatureDrift = GlobalTemperatureDrift;
	for (const FEvoSpecies& S : Species)
	{
		if (!S.bExtinct && S.Population > 0)
		{
			++Context.LivingSpecies;
			Context.TotalPopulation += S.Population;
		}
	}
	if (Species.IsValidIndex(SubjectSpeciesId))
	{
		const FEvoSpecies& S = Species[SubjectSpeciesId];
		Context.Population = S.Population;
		Context.Generation = S.MaxGeneration;
		const FEvoSelectionReport& Report = S.SelectionReport;
		if (Report.Pressures.IsValidIndex(Report.MainPressure))
		{
			const FEvoSelectionPressure& Main = Report.Pressures[Report.MainPressure];
			Context.bHasMainPressure = true;
			Context.MainPressure = Main.Kind;
			Context.MainPressureFactor = Main.FactorIndex;
			Context.MainPressureSeverity = Main.Severity;
		}
	}
	return Context;
}

int32 UEvoSimulationSubsystem::FindSpeciesHomeCell(int32 SpeciesId, int32 BiomeFilter) const
{
	TMap<int32, int32> Counts;
	int32 Best = INDEX_NONE;
	int32 BestCount = 0;
	for (const FEvoCreature& C : Creatures)
	{
		if (!C.bAlive || C.SpeciesId != SpeciesId)
		{
			continue;
		}
		if (BiomeFilter != INDEX_NONE && (!Biome.IsValidIndex(C.Cell) || Biome[C.Cell] != BiomeFilter))
		{
			continue;
		}
		const int32 Count = ++Counts.FindOrAdd(C.Cell);
		if (Count > BestCount || (Count == BestCount && C.Cell < Best))
		{
			BestCount = Count;
			Best = C.Cell;
		}
	}
	return Best;
}

// ------------------------------------------------------------------------------------------------
// Causes

bool UEvoSimulationSubsystem::GetDeathCausePressure(int32 Cause, FEvoEventCause& OutCause) const
{
	OutCause.Kind = EEvoEventCauseKind::Pressure;
	OutCause.SourceName = GetDeathCauseName(Cause);
	switch (Cause)
	{
	case static_cast<int32>(EEvoDeathCause::Starvation):	OutCause.Pressure = EEvoSelectionPressure::Food; return true;
	case static_cast<int32>(EEvoDeathCause::Predation):		OutCause.Pressure = EEvoSelectionPressure::Predation; return true;
	case static_cast<int32>(EEvoDeathCause::Catastrophe):	OutCause.Pressure = EEvoSelectionPressure::Catastrophe; return true;
	case static_cast<int32>(EEvoDeathCause::Disease):		OutCause.Pressure = EEvoSelectionPressure::Disease; return true;
	case static_cast<int32>(EEvoDeathCause::OldAge):		OutCause = FEvoEventCause(); return false;
	default:
		break;
	}
	if (Cause == EvoDeath::Development())
	{
		OutCause.Pressure = EEvoSelectionPressure::Development;
		return true;
	}
	if (!EvoDeath::IsEnvironment(Cause))
	{
		OutCause = FEvoEventCause();
		return false;
	}
	OutCause.Pressure = EEvoSelectionPressure::Environment;
	OutCause.FactorIndex = (Cause - EvoFixedDeathCauses) / 2;
	return true;
}

int32 UEvoSimulationSubsystem::FindMainDeathCause(const FEvoSpecies& S, int32& OutDeaths) const
{
	int32 Best = INDEX_NONE;
	OutDeaths = 0;
	for (int32 Cause = 0; Cause < S.DeathsByCause.Num(); ++Cause)
	{
		if (Cause == EvoDeath::Fixed(EEvoDeathCause::OldAge))
		{
			continue;
		}
		const int32 Deaths = S.DeathsByCause[Cause] - (S.RecentHighDeaths.IsValidIndex(Cause) ? S.RecentHighDeaths[Cause] : 0);
		if (Deaths > OutDeaths)
		{
			OutDeaths = Deaths;
			Best = Cause;
		}
	}
	return Best;
}

int32 UEvoSimulationSubsystem::FindMainPredator(const FEvoSpecies& S, int32& OutKills) const
{
	int32 Best = INDEX_NONE;
	OutKills = 0;
	const TArray<int32>& KilledBy = S.SelectionTally.KilledBy;
	for (int32 Predator = 0; Predator < KilledBy.Num(); ++Predator)
	{
		if (KilledBy[Predator] > OutKills)
		{
			OutKills = KilledBy[Predator];
			Best = Predator;
		}
	}
	return Best;
}

int32 UEvoSimulationSubsystem::FindCauseEvent(const FEvoSpecies& S, const FEvoEventCause& Cause, float SinceTime, int32 PredatorId) const
{
	using namespace EvoEventsPrivate;
	if (Cause.Kind != EEvoEventCauseKind::Pressure)
	{
		return INDEX_NONE;
	}
	const int32 SpeciesId = S.Id;
	// The moment this pressure became the species' main threat.
	int32 Found = FindLatestEvent(SinceTime, [&Cause, SpeciesId](const FEvoEvent& E)
	{
		return E.Type == EEvoEventType::PressureShift && E.GetSpecies(EEvoEventRole::Subject) == SpeciesId && SamePressure(E.Cause, Cause.Pressure, Cause.FactorIndex);
	});
	if (Found != INDEX_NONE)
	{
		return Found;
	}
	switch (Cause.Pressure)
	{
	case EEvoSelectionPressure::Catastrophe:
	case EEvoSelectionPressure::Disease:
		// A power that killed some of them.
		return FindLatestEvent(SinceTime, [SpeciesId](const FEvoEvent& E) { return E.Type == EEvoEventType::DivinePower && E.Involves(SpeciesId); });
	case EEvoSelectionPressure::Environment:
		// The global climate moves the temperature only.
		return Cause.FactorIndex == TemperatureFactor
			? FindLatestEvent(SinceTime, [](const FEvoEvent& E) { return E.Type == EEvoEventType::ClimateShift; })
			: INDEX_NONE;
	case EEvoSelectionPressure::Food:
		// More mouths on the same plants after a boom, or plants killed by the climate.
		return FindLatestEvent(SinceTime, [SpeciesId](const FEvoEvent& E)
		{
			return E.Type == EEvoEventType::ClimateShift || (E.Type == EEvoEventType::PopulationBoom && E.GetSpecies(EEvoEventRole::Subject) == SpeciesId);
		});
	case EEvoSelectionPressure::Predation:
		// The arrival of the predator, however long ago.
		return PredatorId != INDEX_NONE
			? FindLatestEvent(-1.f, [PredatorId](const FEvoEvent& E)
				{
					return (E.Type == EEvoEventType::SpeciesIntroduced || E.Type == EEvoEventType::Speciation) && E.GetSpecies(EEvoEventRole::Subject) == PredatorId;
				})
			: INDEX_NONE;
	default:
		return INDEX_NONE;
	}
}

void UEvoSimulationSubsystem::BeginEventCause(EEvoEventCauseKind Kind, FName Source, const FText& SourceName, int32 Cell)
{
	EventCause = FEventCauseScope();
	EventCause.bActive = true;
	EventCause.Kind = Kind;
	EventCause.Source = Source;
	EventCause.SourceName = SourceName;
	EventCause.Cell = Cell;
}

void UEvoSimulationSubsystem::SetEventCauseText(const FText& Text, bool bMajor)
{
	if (EventCause.bActive)
	{
		EventCause.Text = Text;
		EventCause.bMajor |= bMajor;
	}
}

void UEvoSimulationSubsystem::TakeEventCause(TArray<int32>& OutVictims)
{
	OutVictims = MoveTemp(EventCause.Victims);
	EventCause = FEventCauseScope();
}

int32 UEvoSimulationSubsystem::EndEventCause()
{
	using namespace EvoEventsPrivate;
	if (!EventCause.bActive)
	{
		return INDEX_NONE;
	}
	const FEventCauseScope Scope = MoveTemp(EventCause);
	EventCause = FEventCauseScope();

	int32 Victims = 0;
	for (const int32 Count : Scope.Victims)
	{
		Victims += Count;
	}
	if (Victims == 0 && Scope.Text.IsEmpty())
	{
		return INDEX_NONE;
	}

	// Statistics are not refreshed yet: the populations still count the victims.
	const FEvoEventContext Context = MakeEventContext(INDEX_NONE, Scope.Cell);
	const EEvoEventImportance Importance = Scope.bMajor ? EEvoEventImportance::Major
		: Victims >= FMath::Max(10, Context.TotalPopulation / 10) ? EEvoEventImportance::Notable
		: EEvoEventImportance::Minor;
	FEvoEvent Event = MakeEvent(EEvoEventType::DivinePower, Importance);
	Event.Category = Victims > 0 ? EEvoEventCategory::Catastrophic : EEvoEventCategory::Ecological;
	for (int32 SpeciesId = 0; SpeciesId < Scope.Victims.Num(); ++SpeciesId)
	{
		if (Scope.Victims[SpeciesId] > 0)
		{
			Event.Species.Add({ SpeciesId, EEvoEventRole::Affected, Scope.Victims[SpeciesId] });
		}
	}
	Event.Cause.Kind = Scope.Kind;
	Event.Cause.Source = Scope.Source;
	Event.Cause.SourceName = Scope.SourceName;
	Event.Context = Context;
	Event.Consequence.Count = Victims;
	Event.Text = Scope.Text;
	return AddEvent(Event);
}

// ------------------------------------------------------------------------------------------------
// Detection

void UEvoSimulationSubsystem::InitializeEventWatch(FEvoSpecies& S)
{
	if (S.AdaptationReferenceTime < 0.f)
	{
		S.AdaptationReference = S.GeneMean;
		S.AdaptationReferenceTime = static_cast<float>(SimTime);
		S.AdaptationReferenceGeneration = S.MaxGeneration;
	}
	if (S.RecentHighPopulation <= 0)
	{
		S.RecentHighPopulation = S.Population;
		S.RecentHighTime = static_cast<float>(SimTime);
		S.RecentHighDeaths = S.DeathsByCause;
	}
	if (S.GenerationMilestonesReached == INDEX_NONE)
	{
		S.GenerationMilestonesReached = 0;
		while (Config->GenerationMilestones.IsValidIndex(S.GenerationMilestonesReached) && S.MaxGeneration >= Config->GenerationMilestones[S.GenerationMilestonesReached])
		{
			++S.GenerationMilestonesReached;
		}
	}
}

void UEvoSimulationSubsystem::RecordMilestoneEvent(const FEvoSpecies& S, EEvoEventType Type, int32 Value)
{
	FEvoEvent Event = EvoEventsPrivate::MakeEvent(Type, EEvoEventImportance::Minor);
	Event.Species.Add({ S.Id, EEvoEventRole::Subject, S.Population });
	Event.Context = MakeEventContext(S.Id, FindSpeciesHomeCell(S.Id));
	Event.Consequence.After = static_cast<float>(Value);
	AddEvent(Event);
}

void UEvoSimulationSubsystem::DetectMilestoneEvents(FEvoSpecies& S)
{
	if (S.GenerationMilestonesReached == INDEX_NONE)
	{
		InitializeEventWatch(S);
		return;
	}
	const TArray<int32>& Milestones = Config->GenerationMilestones;
	while (Milestones.IsValidIndex(S.GenerationMilestonesReached) && S.MaxGeneration >= Milestones[S.GenerationMilestonesReached])
	{
		RecordMilestoneEvent(S, EEvoEventType::GenerationMilestone, Milestones[S.GenerationMilestonesReached]);
		++S.GenerationMilestonesReached;
	}
}

void UEvoSimulationSubsystem::DetectReportEvents(FEvoSpecies& S, const FEvoSelectionReport& Previous, const TArray<int32>& BiomeCounts)
{
	using namespace EvoEventsPrivate;
	if (S.bExtinct || S.Population <= 0)
	{
		return;
	}
	InitializeEventWatch(S);
	const FEvoSelectionReport& Report = S.SelectionReport;
	const float Now = static_cast<float>(SimTime);
	const int32 Population = S.Population;

	// Adaptation: a gene mean moved since the last one. The cause is a pressure only when the gene shapes
	// the comfort range of a factor that weighs on the species (a mechanism, not a correlation).
	if (GenomeConfig && Population >= 8)
	{
		int32 BestGene = INDEX_NONE;
		float BestDelta = 0.f;
		for (int32 G = 0; G < GenomeConfig->NumGenes(); ++G)
		{
			const float Delta = S.GeneMean.Values[G] - S.AdaptationReference.Values[G];
			if (FMath::Abs(Delta) > FMath::Abs(BestDelta))
			{
				BestDelta = Delta;
				BestGene = G;
			}
		}
		if (BestGene != INDEX_NONE && FMath::Abs(BestDelta) >= Config->AdaptationThreshold)
		{
			const FName GeneId = GenomeConfig->Genes[BestGene].Id;
			FEvoEvent Event = MakeEvent(EEvoEventType::Adaptation, FMath::Abs(BestDelta) >= 2.f * Config->AdaptationThreshold ? EEvoEventImportance::Notable : EEvoEventImportance::Minor);
			Event.Species.Add({ S.Id, EEvoEventRole::Subject, Population });
			Event.Context = MakeEventContext(S.Id, FindSpeciesHomeCell(S.Id));
			auto UsesGene = [GeneId](const TArray<FEvoGeneEffect>& Effects) { return Effects.ContainsByPredicate([GeneId](const FEvoGeneEffect& E) { return E.Gene == GeneId; }); };
			for (int32 F = 0; F < Factors.Num(); ++F)
			{
				const FEvoSelectionPressure* Current = FindPressure(Report, EEvoSelectionPressure::Environment, F);
				const FEvoSelectionPressure* Earlier = FindPressure(Previous, EEvoSelectionPressure::Environment, F);
				const float Severity = FMath::Max(Current && IsHarmful(*Current) ? Current->Severity : 0.f, Earlier && IsHarmful(*Earlier) ? Earlier->Severity : 0.f);
				if (Factors[F] && Severity > Event.Cause.Value && (UsesGene(Factors[F]->LowLimitGenes) || UsesGene(Factors[F]->HighLimitGenes)))
				{
					Event.Cause.Kind = EEvoEventCauseKind::Pressure;
					Event.Cause.Pressure = EEvoSelectionPressure::Environment;
					Event.Cause.FactorIndex = F;
					Event.Cause.SourceName = Factors[F]->DisplayName;
					Event.Cause.Value = Severity;
				}
			}
			Event.Consequence.Trait = GeneId;
			Event.Consequence.Before = S.AdaptationReference.Values[BestGene];
			Event.Consequence.After = S.GeneMean.Values[BestGene];
			Event.Consequence.Duration = Now - S.AdaptationReferenceTime;
			// Chance alone moves a mean by about its spread x sqrt(generations / population): compare the change with it.
			const int32 Generations = S.AdaptationReferenceGeneration >= 0 ? FMath::Max(1, S.MaxGeneration - S.AdaptationReferenceGeneration)
				: FMath::Max(1, FMath::RoundToInt(Event.Consequence.Duration / 30.f));
			const FEvoGeneDefinition& Gene = GenomeConfig->Genes[BestGene];
			const float Chance = Gene.Category == EEvoGeneCategory::Regulation ? GenomeConfig->RegulationChance : GenomeConfig->MutationChancePerGene;
			const float Spread = FMath::Sqrt(FMath::Square(S.GeneStdDev.Values[BestGene]) + Chance * FMath::Square(Gene.MutationSigma * GenomeConfig->GlobalMutationScale));
			const float DriftScale = FMath::Max(0.01f, Spread * FMath::Sqrt(static_cast<float>(Generations) / FMath::Max(Population, 2)));
			const float Z = FMath::Abs(BestDelta) / DriftScale;
			const EEvoChangeReading Reading = Z < Config->DriftSigmas ? EEvoChangeReading::Variation
				: (Event.Cause.Kind == EEvoEventCauseKind::Pressure && Z >= Config->AdvantageSigmas ? EEvoChangeReading::Advantage : EEvoChangeReading::Drift);
			Event.Consequence.Reading = static_cast<uint8>(Reading);
			AddEvent(Event);
			S.AdaptationReference = S.GeneMean;
			S.AdaptationReferenceTime = Now;
			S.AdaptationReferenceGeneration = S.MaxGeneration;
		}
	}

	// Collapse: measured from the recent high, so that slow declines count too.
	if (Population >= S.RecentHighPopulation)
	{
		S.RecentHighPopulation = Population;
		S.RecentHighTime = Now;
		S.RecentHighDeaths = S.DeathsByCause;
	}
	else if (S.RecentHighPopulation >= Config->MinEventPopulation && Population <= S.RecentHighPopulation * (1.f - Config->CrashFraction))
	{
		const bool bEndangered = Population < FMath::Max(8, S.PeakPopulation / 5);
		FEvoEvent Event = MakeEvent(EEvoEventType::PopulationCrash, bEndangered ? EEvoEventImportance::Major : EEvoEventImportance::Notable);
		Event.Species.Add({ S.Id, EEvoEventRole::Subject, S.RecentHighPopulation - Population });
		Event.Context = MakeEventContext(S.Id, FindSpeciesHomeCell(S.Id));
		Event.Context.Population = S.RecentHighPopulation;
		int32 Deaths = 0;
		const int32 DeathCause = FindMainDeathCause(S, Deaths);
		int32 PredatorId = INDEX_NONE;
		if (DeathCause != INDEX_NONE && GetDeathCausePressure(DeathCause, Event.Cause))
		{
			Event.Cause.Value = static_cast<float>(Deaths);
			if (Event.Cause.Pressure == EEvoSelectionPressure::Predation)
			{
				int32 Kills = 0;
				PredatorId = FindMainPredator(S, Kills);
				if (PredatorId != INDEX_NONE)
				{
					Event.Species.Add({ PredatorId, EEvoEventRole::Cause, Kills });
				}
			}
		}
		else
		{
			// Only old age: births no longer replace the dead.
			Event.Cause.Kind = EEvoEventCauseKind::Pressure;
			Event.Cause.Pressure = EEvoSelectionPressure::Reproduction;
			const FEvoSelectionPressure* Reproduction = FindPressure(Report, EEvoSelectionPressure::Reproduction, INDEX_NONE);
			Event.Cause.Value = Reproduction ? Reproduction->LifetimeOffspring : 0.f;
		}
		Event.Cause.EventId = FindCauseEvent(S, Event.Cause, S.RecentHighTime, PredatorId);
		Event.Consequence.Before = static_cast<float>(S.RecentHighPopulation);
		Event.Consequence.After = static_cast<float>(Population);
		Event.Consequence.Count = S.RecentHighPopulation - Population;
		Event.Consequence.Duration = Now - S.RecentHighTime;
		AddEvent(Event);
		S.RecentHighPopulation = Population;
		S.RecentHighTime = Now;
		S.RecentHighDeaths = S.DeathsByCause;
	}

	// Boom: the population multiplied within this window (introductions and splits aside, births minus deaths).
	const int32 StartPopulation = Population - (Report.Births - Report.Deaths);
	const bool bBoom = Report.WindowSeconds > 0.f && StartPopulation > 0 && Population >= Config->MinEventPopulation && Population >= StartPopulation * Config->BoomFactor;
	if (bBoom && !S.bBoomInLastWindow)
	{
		FEvoEvent Event = MakeEvent(EEvoEventType::PopulationBoom, EEvoEventImportance::Notable);
		Event.Species.Add({ S.Id, EEvoEventRole::Subject, Population - StartPopulation });
		Event.Context = MakeEventContext(S.Id, FindSpeciesHomeCell(S.Id));
		Event.Context.Population = StartPopulation;
		// Births outpacing deaths: offspring per lifetime is what the report measured.
		const FEvoSelectionPressure* Reproduction = FindPressure(Report, EEvoSelectionPressure::Reproduction, INDEX_NONE);
		Event.Cause.Kind = EEvoEventCauseKind::Pressure;
		Event.Cause.Pressure = EEvoSelectionPressure::Reproduction;
		Event.Cause.Value = Reproduction ? Reproduction->LifetimeOffspring : 0.f;
		Event.Consequence.Before = static_cast<float>(StartPopulation);
		Event.Consequence.After = static_cast<float>(Population);
		Event.Consequence.Count = Population - StartPopulation;
		Event.Consequence.Duration = Report.WindowSeconds;
		AddEvent(Event);
	}
	S.bBoomInLastWindow = bBoom;

	// Pressure shift: a new main threat, once it clearly dominates the previous one (no event when two
	// pressures alternate, nor on the first report of a species or after loading).
	if (Previous.WindowSeconds > 0.f && Report.Pressures.IsValidIndex(Report.MainPressure) && Report.SampleEvents >= Config->MinReportSample && Population * 2 >= Config->MinEventPopulation)
	{
		const FEvoSelectionPressure& Main = Report.Pressures[Report.MainPressure];
		const FEvoSelectionPressure* PreviousMain = Previous.Pressures.IsValidIndex(Previous.MainPressure) ? &Previous.Pressures[Previous.MainPressure] : nullptr;
		const bool bSame = PreviousMain && PreviousMain->Kind == Main.Kind && PreviousMain->FactorIndex == Main.FactorIndex;
		const FEvoSelectionPressure* PreviousNow = PreviousMain ? FindPressure(Report, PreviousMain->Kind, PreviousMain->FactorIndex) : nullptr;
		const float PreviousSeverity = PreviousNow && IsHarmful(*PreviousNow) ? PreviousNow->Severity : 0.f;
		if (!bSame && Main.Severity >= PreviousSeverity * Config->PressureShiftDominance)
		{
			FEvoEvent Event = MakeEvent(EEvoEventType::PressureShift, Main.Impact == EEvoPressureImpact::VeryUnfavorable ? EEvoEventImportance::Notable : EEvoEventImportance::Minor);
			Event.Species.Add({ S.Id, EEvoEventRole::Subject, Main.Deaths });
			Event.Context = MakeEventContext(S.Id, FindSpeciesHomeCell(S.Id));
			Event.Cause.Kind = EEvoEventCauseKind::Pressure;
			Event.Cause.Pressure = Main.Kind;
			Event.Cause.FactorIndex = Main.FactorIndex;
			Event.Cause.SourceName = Main.DisplayName;
			Event.Cause.Value = Main.Severity;
			int32 PredatorId = INDEX_NONE;
			if (Main.Kind == EEvoSelectionPressure::Predation)
			{
				int32 Kills = 0;
				PredatorId = FindMainPredator(S, Kills);
				if (PredatorId != INDEX_NONE)
				{
					Event.Species.Add({ PredatorId, EEvoEventRole::Cause, Kills });
				}
			}
			// Only causes from the last two windows (the pressure shift itself is this event).
			FEvoEventCause Lookup = Event.Cause;
			Lookup.Kind = EEvoEventCauseKind::Pressure;
			Event.Cause.EventId = FindCauseEvent(S, Lookup, Now - 2.f * Config->SelectionReportInterval, PredatorId);
			const FEvoSelectionPressure* Before = FindPressure(Previous, Main.Kind, Main.FactorIndex);
			Event.Consequence.Trait = Main.Kind == EEvoSelectionPressure::Environment && Factors.IsValidIndex(Main.FactorIndex) && Factors[Main.FactorIndex] ? Factors[Main.FactorIndex]->Id : NAME_None;
			Event.Consequence.Before = Before ? Before->Severity : 0.f;
			Event.Consequence.After = Main.Severity;
			Event.Consequence.Count = Main.Deaths;
			Event.Consequence.Duration = Report.WindowSeconds;
			AddEvent(Event);
		}
	}

	// First meals: a food (or hunting) gives a real share of the energy for the first time. Easy to find again from the
	// journal at high speed, without a forced pause (notable, not major).
	{
		float Eaten = Report.MeatEnergy;
		for (const float Energy : Report.FoodSources) { Eaten += Energy; }
		int32 Diet = 0;
		const int32 HuntingBit = 1 << FMath::Min(Report.FoodSources.Num(), 30);
		for (int32 F = 0; F < Report.FoodSources.Num() && F < 30; ++F)
		{
			Diet |= Eaten > 0.f && Report.FoodSources[F] >= 0.1f * Eaten ? (1 << F) : 0;
		}
		Diet |= Eaten > 0.f && Report.MeatEnergy >= 0.1f * Eaten ? HuntingBit : 0;
		if (S.KnownFoods < 0)
		{
			S.KnownFoods = Diet;
		}
		else if (const int32 New = Diet & ~S.KnownFoods)
		{
			for (int32 Bit = 0; Bit <= 30; ++Bit)
			{
				if (!(New & (1 << Bit))) { continue; }
				const bool bHunting = (1 << Bit) == HuntingBit;
				const UEvoFoodResource* Food = bHunting ? nullptr : Foods.IsValidIndex(Bit) ? Foods[Bit].Get() : nullptr;
				FEvoEvent Event = MakeEvent(EEvoEventType::NewFood, EEvoEventImportance::Notable);
				Event.Species.Add({ S.Id, EEvoEventRole::Subject, Population });
				Event.Context = MakeEventContext(S.Id, S.SelectionTally.LastMealCell[bHunting ? EvoMaxFoods : Bit]);
				Event.Consequence.Trait = bHunting ? FName(TEXT("Hunting")) : (Food ? Food->Id : NAME_None);
				Event.Consequence.After = bHunting ? Report.MeatEnergy / Eaten : Report.FoodSources[Bit] / Eaten;
				AddEvent(Event);
			}
			S.KnownFoods |= New;
		}
	}

	// Colonisation: enough individuals in a new biome at two checks in a row (passers-by do not count).
	if (BiomeCounts.Num() >= (S.Id + 1) * EvoBiomeCount)
	{
		const int32* Counts = &BiomeCounts[S.Id * EvoBiomeCount];
		const int32 MinCount = FMath::Max(Config->ColonizationMinIndividuals, FMath::CeilToInt(Population * 0.05f));
		int32 Present = 0;
		int32 Settled = 0;
		for (int32 B = 0; B < EvoBiomeCount; ++B)
		{
			Present |= Counts[B] > 0 ? (1 << B) : 0;
			Settled |= Counts[B] >= MinCount ? (1 << B) : 0;
		}
		if (S.ColonizedBiomes == 0)
		{
			S.ColonizedBiomes = Present;
			S.PendingBiomes = 0;
		}
		else
		{
			const int32 NewBiomes = Settled & ~S.ColonizedBiomes;
			const int32 Confirmed = NewBiomes & S.PendingBiomes;
			for (int32 B = 0; B < EvoBiomeCount; ++B)
			{
				if ((Confirmed & (1 << B)) == 0)
				{
					continue;
				}
				FEvoEvent Event = MakeEvent(EEvoEventType::Colonization, EEvoEventImportance::Notable);
				Event.Species.Add({ S.Id, EEvoEventRole::Subject, Counts[B] });
				Event.Context = MakeEventContext(S.Id, FindSpeciesHomeCell(S.Id, B));
				Event.Context.Biome = B;
				Event.Cause.Kind = EEvoEventCauseKind::Dispersal;
				Event.Cause.Value = static_cast<float>(Population);
				int32 KnownBiomes = 0;
				for (int32 Known = 0; Known < EvoBiomeCount; ++Known)
				{
					KnownBiomes += (S.ColonizedBiomes >> Known) & 1;
				}
				Event.Consequence.Before = static_cast<float>(KnownBiomes);
				Event.Consequence.After = Event.Consequence.Before + 1.f;
				Event.Consequence.Count = Counts[B];
				S.ColonizedBiomes |= 1 << B;
				AddEvent(Event);
			}
			S.PendingBiomes = NewBiomes & ~Confirmed;
		}
	}

	// Habitat layers (the canopy): same rule, enough individuals living there at two checks in a row.
	{
		const int32 MinCount = FMath::Max(Config->ColonizationMinIndividuals, FMath::CeilToInt(Population * 0.05f));
		const int32 CanopyBit = 1 << static_cast<int32>(EEvoHabitatLayer::Canopy);
		const int32 Settled = (1 << static_cast<int32>(EEvoHabitatLayer::Ground)) | (S.CanopyPopulation >= MinCount ? CanopyBit : 0);
		if (S.ColonizedLayers == 0)
		{
			S.ColonizedLayers = Settled;
			S.PendingLayers = 0;
		}
		else
		{
			const int32 NewLayers = Settled & ~S.ColonizedLayers;
			if (NewLayers & S.PendingLayers & CanopyBit)
			{
				const int32 Climbing = GenomeConfig ? GenomeConfig->FindTrait(GenomeConfig->ClimbingTrait) : INDEX_NONE;
				FEvoEvent Event = MakeEvent(EEvoEventType::Colonization, EEvoEventImportance::Notable);
				Event.Species.Add({ S.Id, EEvoEventRole::Subject, S.CanopyPopulation });
				int32 Home = INDEX_NONE;
				int32 HomeCount = 0;
				TMap<int32, int32> Counts;
				for (const FEvoCreature& C : Creatures)
				{
					if (C.bAlive && C.SpeciesId == S.Id && C.Layer == static_cast<uint8>(EEvoHabitatLayer::Canopy))
					{
						const int32 Count = ++Counts.FindOrAdd(C.Cell);
						if (Count > HomeCount || (Count == HomeCount && C.Cell < Home))
						{
							HomeCount = Count;
							Home = C.Cell;
						}
					}
				}
				Event.Context = MakeEventContext(S.Id, Home);
				// The population now climbs well enough: the mean climbing trait is what changed.
				Event.Cause.Kind = EEvoEventCauseKind::Dispersal;
				Event.Cause.Source = GenomeConfig ? GenomeConfig->ClimbingTrait : NAME_None;
				Event.Cause.Value = S.TraitMean.IsValidIndex(Climbing) ? S.TraitMean[Climbing] : 0.f;
				Event.Consequence.Trait = TEXT("Canopy");
				Event.Consequence.Before = 1.f;
				Event.Consequence.After = 2.f;
				Event.Consequence.Count = S.CanopyPopulation;
				S.ColonizedLayers |= CanopyBit;
				AddEvent(Event);
			}
			S.PendingLayers = NewLayers & ~S.ColonizedLayers;
		}
	}
}

void UEvoSimulationSubsystem::DetectClimateEvent()
{
	const float Step = FMath::Max(0.5f, Config->ClimateEventStep);
	if (FMath::Abs(GlobalTemperatureDrift - ClimateEventDrift) < Step)
	{
		return;
	}
	const int32 Previous = FindLatestEvent(-1.f, [](const FEvoEvent& E) { return E.Type == EEvoEventType::ClimateShift; });
	const FEvoEvent* PreviousEvent = FindEvent(Previous);
	FEvoEvent Event = EvoEventsPrivate::MakeEvent(EEvoEventType::ClimateShift, EEvoEventImportance::Notable);
	Event.Context = MakeEventContext(INDEX_NONE, INDEX_NONE);
	Event.Cause.Kind = EEvoEventCauseKind::Climate;
	Event.Cause.FactorIndex = TemperatureFactor;
	Event.Cause.Value = ClimateDriftRate;
	Event.Cause.EventId = Previous;
	Event.Consequence.Trait = Factors.IsValidIndex(TemperatureFactor) && Factors[TemperatureFactor] ? Factors[TemperatureFactor]->Id : NAME_None;
	Event.Consequence.Before = ClimateEventDrift;
	Event.Consequence.After = GlobalTemperatureDrift;
	Event.Consequence.Duration = static_cast<float>(SimTime) - (PreviousEvent ? PreviousEvent->Time : 0.f);
	ClimateEventDrift = GlobalTemperatureDrift;
	AddEvent(Event);
}

void UEvoSimulationSubsystem::RecordExtinctionEvent(FEvoSpecies& S)
{
	using namespace EvoEventsPrivate;
	FEvoEvent Event = MakeEvent(EEvoEventType::Extinction, EEvoEventImportance::Major);
	Event.Species.Add({ S.Id, EEvoEventRole::Subject, 0 });
	Event.Context = MakeEventContext(S.Id, S.LastDeathCell);
	int32 Deaths = 0;
	const int32 DeathCause = FindMainDeathCause(S, Deaths);
	if (DeathCause != INDEX_NONE && GetDeathCausePressure(DeathCause, Event.Cause))
	{
		Event.Cause.Value = static_cast<float>(Deaths);
		if (Event.Cause.Pressure == EEvoSelectionPressure::Predation)
		{
			int32 Kills = 0;
			const int32 PredatorId = FindMainPredator(S, Kills);
			if (PredatorId != INDEX_NONE)
			{
				Event.Species.Add({ PredatorId, EEvoEventRole::Cause, Kills });
			}
		}
	}
	else
	{
		Event.Cause.Kind = EEvoEventCauseKind::Pressure;
		Event.Cause.Pressure = EEvoSelectionPressure::Reproduction;
	}
	// The decline that led there.
	const int32 SpeciesId = S.Id;
	Event.Cause.EventId = FindLatestEvent(-1.f, [SpeciesId](const FEvoEvent& E)
	{
		return (E.Type == EEvoEventType::PopulationCrash || E.Type == EEvoEventType::PressureShift) && E.GetSpecies(EEvoEventRole::Subject) == SpeciesId;
	});

	// Descendants still alive: the lineage goes on without this species.
	int32 LivingDescendants = 0;
	for (const FEvoSpecies& Other : Species)
	{
		if (Other.bExtinct || Other.Population == 0 || Other.Id == S.Id)
		{
			continue;
		}
		for (int32 Ancestor = Other.ParentSpeciesId, Guard = 0; Species.IsValidIndex(Ancestor) && Guard < Species.Num(); Ancestor = Species[Ancestor].ParentSpeciesId, ++Guard)
		{
			if (Ancestor == S.Id)
			{
				++LivingDescendants;
				break;
			}
		}
	}
	Event.Consequence.Before = static_cast<float>(S.PeakPopulation);
	Event.Consequence.After = 0.f;
	Event.Consequence.Count = LivingDescendants;
	Event.Consequence.Duration = static_cast<float>(SimTime) - S.FoundedTime;
	AddEvent(Event);
}

void UEvoSimulationSubsystem::RecordSpeciationEvent(int32 DaughterId, int32 ParentId, int32 ParentPopulation, float Distance, const float* ParentCenter, const float* DaughterCenter)
{
	if (!Species.IsValidIndex(DaughterId) || !Species.IsValidIndex(ParentId))
	{
		return;
	}
	FEvoEvent Event = EvoEventsPrivate::MakeEvent(EEvoEventType::Speciation, EEvoEventImportance::Major);
	Event.Species.Add({ DaughterId, EEvoEventRole::Subject, Species[DaughterId].Population });
	Event.Species.Add({ ParentId, EEvoEventRole::Parent, Species[ParentId].Population });
	// The parent's situation: the daughter has no history of its own yet.
	Event.Context = MakeEventContext(ParentId, FindSpeciesHomeCell(DaughterId));
	Event.Context.Population = ParentPopulation;
	Event.Cause.Kind = EEvoEventCauseKind::Divergence;
	Event.Cause.Value = Distance;

	// The gene that differs most between the two groups.
	int32 BestGene = INDEX_NONE;
	float BestDelta = 0.f;
	for (int32 G = 0; G < GenomeConfig->NumGenes(); ++G)
	{
		const float Delta = FMath::Abs(DaughterCenter[G] - ParentCenter[G]);
		if (Delta > BestDelta)
		{
			BestDelta = Delta;
			BestGene = G;
		}
	}
	if (BestGene != INDEX_NONE)
	{
		Event.Consequence.Trait = GenomeConfig->Genes[BestGene].Id;
		Event.Consequence.Before = ParentCenter[BestGene];
		Event.Consequence.After = DaughterCenter[BestGene];
	}
	Event.Consequence.Count = Species[DaughterId].Population;
	AddEvent(Event);
}

void UEvoSimulationSubsystem::RecordGlide(const FEvoCreature& C, int32 LaunchCell)
{
	const UEvoInnovationDefinition* Def = Config->Gliding;
	if (!Def || !Species.IsValidIndex(C.SpeciesId))
	{
		return;
	}
	FEvoSpecies& S = Species[C.SpeciesId];
	if (++S.Glides > 1)
	{
		return;
	}
	const bool bFirst = !Species.ContainsByPredicate([&S](const FEvoSpecies& Other) { return Other.Id != S.Id && Other.Glides > 0; });
	const int32 ModuleLevel = GenomeConfig->GetModuleLevel(C.Genome, Def->RequiredModule);
	AddLineageEvent(S, EEvoLineageEventType::Innovation, INDEX_NONE, C.Id, ModuleLevel, Def->Id);
	FEvoEvent Event = EvoEventsPrivate::MakeEvent(EEvoEventType::Innovation, bFirst ? EEvoEventImportance::Major : EEvoEventImportance::Notable);
	Event.Category = bFirst ? EEvoEventCategory::Historic : EEvoEventCategory::Biological;
	Event.Species.Add({ S.Id, EEvoEventRole::Subject, 1 });
	Event.Context = MakeEventContext(S.Id, LaunchCell);
	Event.Cause.Kind = EEvoEventCauseKind::Morphology;
	Event.Cause.Source = Def->RequiredModule;
	Event.Cause.Value = static_cast<float>(ModuleLevel);
	Event.Consequence.Trait = Def->Id;
	Event.Consequence.Count = 1;
	AddEvent(Event);
}

void UEvoSimulationSubsystem::RecordNewTraitEvent(const FEvoSpecies& S, int32 Module, int32 ParentLevel, int32 NewLevel, int32 Cell)
{
	FEvoEvent Event = EvoEventsPrivate::MakeEvent(EEvoEventType::NewTrait, EEvoEventImportance::Minor);
	Event.Species.Add({ S.Id, EEvoEventRole::Subject, 1 });
	Event.Context = MakeEventContext(S.Id, Cell);
	const FName ModuleId = GenomeConfig->Modules.IsValidIndex(Module) ? GenomeConfig->Modules[Module].Id : NAME_None;
	Event.Cause.Kind = EEvoEventCauseKind::Mutation;
	Event.Cause.Source = ModuleId;
	Event.Consequence.Trait = ModuleId;
	Event.Consequence.Before = static_cast<float>(ParentLevel);
	Event.Consequence.After = static_cast<float>(NewLevel);
	Event.Consequence.Count = 1;
	AddEvent(Event);
}

void UEvoSimulationSubsystem::RecordIntroductionEvent(const FEvoSpecies& S, int32 Cell, int32 Count)
{
	FEvoEvent Event = EvoEventsPrivate::MakeEvent(EEvoEventType::SpeciesIntroduced, EEvoEventImportance::Notable);
	Event.Species.Add({ S.Id, EEvoEventRole::Subject, Count });
	Event.Context = MakeEventContext(S.Id, Cell);
	Event.Context.Population = 0;
	if (EventCause.bActive)
	{
		Event.Cause.Kind = EventCause.Kind;
		Event.Cause.Source = EventCause.Source;
		Event.Cause.SourceName = EventCause.SourceName;
	}
	Event.Consequence.After = static_cast<float>(Count);
	Event.Consequence.Count = Count;
	AddEvent(Event);
}

// ------------------------------------------------------------------------------------------------
// Older saves

void UEvoSimulationSubsystem::UpgradeEventRecords()
{
	using namespace EvoEventsPrivate;
	// Only the lineage records are known: dates, species and values, without places or measured causes.
	TArray<FEvoEvent> Rebuilt;
	for (const FEvoSpecies& S : Species)
	{
		for (const FEvoLineageEvent& Key : S.KeyEvents)
		{
			FEvoEvent Event;
			switch (Key.Type)
			{
			case EEvoLineageEventType::Introduced:
				Event = MakeEvent(EEvoEventType::SpeciesIntroduced, EEvoEventImportance::Notable);
				Event.Cause.Kind = Key.Time <= 0.f ? EEvoEventCauseKind::Level : EEvoEventCauseKind::None;
				break;
			case EEvoLineageEventType::SplitFrom:
				Event = MakeEvent(EEvoEventType::Speciation, EEvoEventImportance::Major);
				Event.Cause.Kind = EEvoEventCauseKind::Divergence;
				Event.Species.Add({ Key.OtherSpeciesId, EEvoEventRole::Parent, 0 });
				break;
			case EEvoLineageEventType::NewTrait:
				Event = MakeEvent(EEvoEventType::NewTrait, EEvoEventImportance::Minor);
				Event.Cause.Kind = EEvoEventCauseKind::Mutation;
				Event.Cause.Source = Key.Trait;
				Event.Consequence.Trait = Key.Trait;
				Event.Consequence.After = static_cast<float>(Key.Value);
				Event.Consequence.Count = 1;
				break;
			case EEvoLineageEventType::PopulationMilestone:
				Event = MakeEvent(EEvoEventType::PopulationMilestone, EEvoEventImportance::Minor);
				Event.Consequence.After = static_cast<float>(Key.Value);
				break;
			case EEvoLineageEventType::Extinct:
				Event = MakeEvent(EEvoEventType::Extinction, EEvoEventImportance::Major);
				Event.Consequence.Before = static_cast<float>(S.PeakPopulation);
				Event.Consequence.Duration = Key.Time - S.FoundedTime;
				break;
			default:
				// Daughter species: told by the daughter's own split.
				continue;
			}
			Event.Species.Insert(FEvoEventSpecies(S.Id, EEvoEventRole::Subject, 0), 0);
			Event.Time = Key.Time;
			Event.Context.Generation = Key.Generation;
			Rebuilt.Add(MoveTemp(Event));
		}
	}
	Rebuilt.StableSort([](const FEvoEvent& A, const FEvoEvent& B) { return A.Time < B.Time; });
	const int32 MaxEvents = FMath::Max(16, Config->MaxEvents);
	while (Rebuilt.Num() > MaxEvents)
	{
		const int32 Minor = Rebuilt.IndexOfByPredicate([](const FEvoEvent& E) { return E.Importance == EEvoEventImportance::Minor; });
		Rebuilt.RemoveAt(Minor != INDEX_NONE ? Minor : 0);
	}
	for (int32 Index = 0; Index < Rebuilt.Num(); ++Index)
	{
		Rebuilt[Index].Id = Index;
	}
	Events = MoveTemp(Rebuilt);
	NextEventId = Events.Num();
}
