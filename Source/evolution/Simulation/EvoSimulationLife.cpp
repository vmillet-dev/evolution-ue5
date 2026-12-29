// Evolution — life of the individuals (phase 6E): family, needs, fit to the place, remarkable specimens.
// Observation only: no random draw, nothing here is read by the model.

#include "Simulation/EvoSimulationSubsystem.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Ecology/EvoFoodResource.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoHexGrid.h"
#include "Algo/BinarySearch.h"

#define LOCTEXT_NAMESPACE "EvoLife"

// ------------------------------------------------------------------------------------------------
// Family records

int32 FEvoLifeRegistry::Find(int32 Id) const
{
	const int32 Index = Id == INDEX_NONE ? INDEX_NONE : Algo::BinarySearch(Ids, Id);
	return Index;
}

void FEvoLifeRegistry::Add(int32 Id, int32 Mother, int32 Father, int32 SpeciesId, int32 Generation, float Time)
{
	Ids.Add(Id);
	Mothers.Add(Mother);
	Fathers.Add(Father);
	Species.Add(SpeciesId);
	Generations.Add(Generation);
	Born.Add(Time);
	Died.Add(-1.f);
	Causes.Add(0);
	// Older saves have no provenance of pairs: pad, so the arrays stay parallel from here on.
	PairsFather.SetNumZeroed(Ids.Num());
}

void FEvoLifeRegistry::AddBodyChange(const FEvoBodyChange& Change, int32 Keep)
{
	if (BodyChanges.Num() >= FMath::Max(8, Keep))
	{
		// Drop the oldest of the same kind after its first one (the first bud, loss, atavism stay forever), else the oldest.
		int32 Drop = INDEX_NONE;
		bool bSeenFirst = false;
		for (int32 I = 0; I < BodyChanges.Num() && Drop == INDEX_NONE; ++I)
		{
			if (BodyChanges[I].Kind != Change.Kind) { continue; }
			if (bSeenFirst) { Drop = I; }
			bSeenFirst = true;
		}
		BodyChanges.RemoveAt(Drop != INDEX_NONE ? Drop : 0);
	}
	BodyChanges.Add(Change);
}

void FEvoLifeRegistry::Prune(int32 Keep)
{
	const int32 Count = Num();
	if (Count <= Keep) { return; }
	TBitArray<> Wanted(false, Count);
	for (int32 I = 0; I < Count; ++I)
	{
		if (Died[I] >= 0.f) { continue; }
		Wanted[I] = true;
		// Parents, grandparents and great-grandparents of the living.
		TArray<int32, TInlineAllocator<16>> Line = { I };
		for (int32 Depth = 0; Depth < 3; ++Depth)
		{
			TArray<int32, TInlineAllocator<16>> Up;
			for (const int32 Child : Line)
			{
				for (const int32 ParentId : { Mothers[Child], Fathers[Child] })
				{
					const int32 P = Find(ParentId);
					if (P != INDEX_NONE) { Wanted[P] = true; Up.Add(P); }
				}
			}
			Line = Up;
		}
	}
	int32 Room = Keep - Wanted.CountSetBits();
	for (int32 I = Count - 1; I >= 0 && Room > 0; --I) { if (!Wanted[I]) { Wanted[I] = true; --Room; } }
	int32 Out = 0;
	for (int32 I = 0; I < Count; ++I)
	{
		if (!Wanted[I]) { continue; }
		Ids[Out] = Ids[I]; Mothers[Out] = Mothers[I]; Fathers[Out] = Fathers[I]; Species[Out] = Species[I];
		Generations[Out] = Generations[I]; Born[Out] = Born[I]; Died[Out] = Died[I]; Causes[Out] = Causes[I];
		const uint8 FromFather = GetPairsFather(I);
		if (PairsFather.IsValidIndex(Out)) { PairsFather[Out] = FromFather; }
		++Out;
	}
	Ids.SetNum(Out); Mothers.SetNum(Out); Fathers.SetNum(Out); Species.SetNum(Out); Generations.SetNum(Out); Born.SetNum(Out); Died.SetNum(Out); Causes.SetNum(Out);
	PairsFather.SetNumZeroed(Out);
}

void FEvoLostParents::KeepOnly(const TSet<int32>& Wanted)
{
	const int32 Stride = GetStride();
	int32 Kept = 0;
	for (int32 I = 0; I < Ids.Num(); ++I)
	{
		if (!Wanted.Contains(Ids[I])) { continue; }
		Ids[Kept] = Ids[I];
		FMemory::Memmove(Genes.GetData() + Kept * Stride, Genes.GetData() + I * Stride, Stride * sizeof(float));
		++Kept;
	}
	Ids.SetNum(Kept);
	Genes.SetNum(Kept * Stride);
}

FEvoFamily UEvoSimulationSubsystem::GetFamily(int32 CreatureId) const
{
	FEvoFamily Out;
	Out.Self = Life.Find(CreatureId);
	if (Out.Self == INDEX_NONE) { return Out; }
	const int32 MotherId = Life.Mothers[Out.Self], FatherId = Life.Fathers[Out.Self];
	Out.Mother = Life.Find(MotherId);
	Out.Father = Life.Find(FatherId);
	for (const int32 Parent : { Out.Mother, Out.Father })
	{
		if (Parent == INDEX_NONE) { continue; }
		for (const int32 Id : { Life.Mothers[Parent], Life.Fathers[Parent] })
		{
			if (const int32 Found = Life.Find(Id); Found != INDEX_NONE) { Out.Grandparents.AddUnique(Found); }
		}
	}
	TSet<int32> Descendants = { CreatureId };
	// Parents are always older than their children: one pass in the order of births finds every descendant.
	for (int32 I = 0; I < Life.Num(); ++I)
	{
		if (I == Out.Self) { continue; }
		const int32 M = Life.Mothers[I], F = Life.Fathers[I];
		const bool bSameMother = MotherId != INDEX_NONE && (M == MotherId || F == MotherId), bSameFather = FatherId != INDEX_NONE && (F == FatherId || M == FatherId);
		if (bSameMother && (bSameFather || (FatherId == INDEX_NONE && F == INDEX_NONE))) { Out.Siblings.Add(I); }
		else if (bSameMother || bSameFather) { Out.HalfSiblings.Add(I); }
		const bool bChild = M == CreatureId || F == CreatureId;
		if (bChild) { Out.Children.Add(I); }
		if (bChild || (M != INDEX_NONE && Descendants.Contains(M)) || (F != INDEX_NONE && Descendants.Contains(F)))
		{
			Descendants.Add(Life.Ids[I]);
			Out.LivingDescendants += Life.Died[I] < 0.f;
			Out.Grandchildren += !bChild && (Out.Children.Contains(Life.Find(M)) || Out.Children.Contains(Life.Find(F)));
		}
	}
	return Out;
}

// ------------------------------------------------------------------------------------------------
// Needs and fit

TArray<FEvoFactorFit> UEvoSimulationSubsystem::GetFactorFit(const FEvoPhenotype& Phenotype, int32 Cell) const
{
	TArray<FEvoFactorFit> Out;
	FEvoPerformance Here;
	EvaluateEnvironment(Phenotype, Cell, Here);
	for (int32 F = 0; F < FMath::Min(Factors.Num(), EvoMaxFactors); ++F)
	{
		if (!Factors[F]) { continue; }
		FEvoFactorFit& Fit = Out.AddDefaulted_GetRef();
		Fit.Factor = F;
		Fit.Value = FactorValues[F][Cell];
		Fit.Low = Phenotype.Tolerance[F].Low;
		Fit.High = Phenotype.Tolerance[F].High;
		Fit.bHasLow = Factors[F]->bHasLowLimit;
		Fit.bHasHigh = Factors[F]->bHasHighLimit;
		Fit.Stress = Here.FactorStress[F];
		Fit.Burn = Here.FactorBurn[F];
		Fit.Damage = Here.FactorDamage[F];
	}
	return Out;
}

TArray<FEvoNeed> UEvoSimulationSubsystem::GetNeeds(int32 CreatureId) const
{
	TArray<FEvoNeed> Out;
	const FEvoCreature* C = FindCreature(CreatureId);
	if (!C) { return Out; }
	auto Add = [&Out](const TCHAR* Id, const FText& Label, float Urgency) { Out.Add({ Id, Label, FMath::Clamp(Urgency, 0.f, 1.f) }); };
	const float Energy = C->Energy / FMath::Max(C->Phenotype.MaxEnergy, 1.f);
	Add(TEXT("Hunger"), LOCTEXT("NeedHunger", "Hunger"), (0.75f - Energy) / 0.6f);
	// Discomfort of the place, named after what is wrong with it.
	float Cold = 0.f, Heat = 0.f, Dry = 0.f, Thin = 0.f, Other = 0.f;
	for (const FEvoFactorFit& Fit : GetFactorFit(C->Phenotype, C->Cell))
	{
		const float Weight = FMath::Clamp(Fit.Burn / FMath::Max(C->Phenotype.BaseBurn, 0.01f) + Fit.Damage * 25.f, 0.f, 1.f);
		if (Fit.Stress <= 0.f) { continue; }
		const bool bLow = Fit.bHasLow && Fit.Value < Fit.Low;
		if (Factors[Fit.Factor]->IsA<UEvoTemperatureFactor>()) { (bLow ? Cold : Heat) = Weight; }
		else if (Factors[Fit.Factor]->IsA<UEvoHumidityFactor>()) { Dry = Weight; }
		else if (Factors[Fit.Factor]->IsA<UEvoAltitudeFactor>()) { Thin = Weight; }
		else { Other = FMath::Max(Other, Weight); }
	}
	Add(TEXT("Cold"), LOCTEXT("NeedCold", "Cold"), Cold);
	Add(TEXT("Heat"), LOCTEXT("NeedHeat", "Heat"), Heat);
	Add(TEXT("Thirst"), LOCTEXT("NeedDry", "Dry air"), Dry);
	if (Thin > 0.f) { Add(TEXT("Air"), LOCTEXT("NeedAir", "Thin air"), Thin); }
	if (Other > 0.f) { Add(TEXT("Stress"), LOCTEXT("NeedOther", "Harsh place"), Other); }
	// Fear: hunters it could see, in its own layer.
	float Fear = 0.f;
	if (C->Diet == EEvoDiet::Herbivore)
	{
		TArray<int32> Around, Rings, Steps;
		Grid->GatherRings(C->Cell, FMath::Max(1, C->Phenotype.VisionRings), Around, Rings, Steps);
		for (int32 I = 0; I < Around.Num(); ++I)
		{
			const int32 Hunters = GetLayerPredators(Around[I], C->Layer);
			if (Hunters > 0) { Fear = FMath::Max(Fear, 1.f - 0.25f * Rings[I]); }
		}
	}
	Add(TEXT("Fear"), LOCTEXT("NeedFear", "Fear"), C->Intention == EEvoIntention::Flee ? FMath::Max(Fear, 0.9f) : Fear);
	Add(TEXT("Fever"), LOCTEXT("NeedFever", "Illness"), C->Ecology.Fever > 0.f ? 0.8f : C->Ecology.Parasite > 0.f ? 0.5f : 0.f);
	Add(TEXT("Wound"), LOCTEXT("NeedWound", "Wounds"), 1.f - C->Health);
	return Out;
}

FText UEvoSimulationSubsystem::DescribeIntention(const FEvoCreature& C) const
{
	if (C.State == EEvoCreatureState::Gliding) { return LOCTEXT("DoesGlide", "Glides to another place"); }
	if (C.MealFood >= 0 && Foods.IsValidIndex(C.MealFood)) { return FText::Format(LOCTEXT("DoesEat", "Eats: {0}"), Foods[C.MealFood]->DisplayName); }
	if (C.MealFood == -2 || C.FeedTimer > 0.f) { return LOCTEXT("DoesFeed", "Eats its prey"); }
	const bool bMoves = C.TargetCell != INDEX_NONE;
	switch (C.Intention)
	{
	case EEvoIntention::Flee: return LOCTEXT("DoesFlee", "Flees a hunter");
	case EEvoIntention::Hunt: return bMoves ? LOCTEXT("DoesStalk", "Goes after a prey") : LOCTEXT("DoesHunt", "Hunts");
	case EEvoIntention::Food: return bMoves ? LOCTEXT("DoesSeekFood", "Goes where there is more to eat") : LOCTEXT("DoesGraze", "Looks for food here");
	case EEvoIntention::Safety: return LOCTEXT("DoesAvoid", "Moves away from hunters");
	case EEvoIntention::Comfort: return LOCTEXT("DoesComfort", "Looks for a climate it stands better");
	case EEvoIntention::Company: return LOCTEXT("DoesJoin", "Joins its own kind");
	case EEvoIntention::Mate: return LOCTEXT("DoesCourt", "Looks for a mate");
	case EEvoIntention::Explore: return LOCTEXT("DoesExplore", "Explores at random");
	default: return LOCTEXT("DoesRest", "Stays here");
	}
}

// ------------------------------------------------------------------------------------------------
// Specimens

FEvoSpecimenRecord UEvoSimulationSubsystem::MakeSpecimenRecord(const FEvoCreature& C, EEvoSpecimenKind Kind, float Value) const
{
	FEvoSpecimenRecord Out;
	Out.Kind = Kind;
	Out.CreatureId = C.Id;
	Out.ParentId = C.ParentId;
	Out.OtherParentId = C.OtherParentId;
	Out.Generation = C.Generation;
	Out.BirthTime = GetSimTime() - C.Age;
	Out.Time = GetSimTime();
	Out.Cell = C.Cell;
	Out.Biome = Biome.IsValidIndex(C.Cell) ? Biome[C.Cell] : INDEX_NONE;
	Out.Value = Value;
	Out.DeathCause = C.bAlive ? INDEX_NONE : C.DeathCause;
	Out.Mass = C.Phenotype.BodyMass;
	Out.Speed = C.Phenotype.Speed;
	Out.Lifespan = C.Phenotype.Lifespan;
	Out.Age = C.Age;
	Out.Seed = HashCombine(GetTypeHash(Seed), GetTypeHash(C.Id));
	Out.Genome = C.Genome;
	return Out;
}

void UEvoSimulationSubsystem::OfferSpecimen(FEvoSpecies& S, const FEvoCreature& C, EEvoSpecimenKind Kind, float Value, bool bAlways)
{
	FEvoSpecimenRecord* Known = S.Specimens.FindByPredicate([Kind](const FEvoSpecimenRecord& R) { return R.Kind == Kind; });
	if (Known && !bAlways && Value <= Known->Value) { return; }
	const FEvoSpecimenRecord Record = MakeSpecimenRecord(C, Kind, Value);
	if (Known) { *Known = Record; }
	else { S.Specimens.Add(Record); }
}

void UEvoSimulationSubsystem::RememberBirth(const FEvoCreature& C)
{
	Life.Add(C.Id, C.ParentId, C.OtherParentId, C.SpeciesId, C.Generation, GetSimTime() - C.Age);
	Life.PairsFather.Last() = C.Origins.PairsFather;
	RecordBodyChanges(C);
	if (Life.Num() > Config->MaxLifeRecords + 2000) { Life.Prune(Config->MaxLifeRecords); }
	if (!Species.IsValidIndex(C.SpeciesId)) { return; }
	FEvoSpecies& S = Species[C.SpeciesId];
	if (!S.Specimens.ContainsByPredicate([](const FEvoSpecimenRecord& R) { return R.Kind == EEvoSpecimenKind::First; })) { OfferSpecimen(S, C, EEvoSpecimenKind::First, 0.f, true); }
	OfferSpecimen(S, C, EEvoSpecimenKind::Largest, C.Phenotype.BodyMass, false);
	OfferSpecimen(S, C, EEvoSpecimenKind::Fastest, C.Phenotype.Speed, false);
}

void UEvoSimulationSubsystem::RecordBodyChanges(const FEvoCreature& C)
{
	// Only changes of this birth (the pairs whose carrier it is): observation, no draw, no effect on the living.
	const FEvoBodyGenome& Body = C.Genome.BodyGraph;
	if (!Body.IsPresent() || !C.Origins.bKnown || C.Origins.PairsMutated == 0) { return; }
	for (int32 I = 0; I < Body.NumPairs && I < 8; ++I)
	{
		if (((C.Origins.PairsMutated >> I) & 1) == 0) { continue; }
		const FEvoAppendageGene& P = Body.Pairs[I];
		EEvoBodyOperation Kind;
		if (P.IsDormant()) { Kind = EEvoBodyOperation::Loss; }
		else if (P.OriginCarrier != C.Id) { continue; }
		else if ((C.Origins.PairsReexpressed >> I) & 1) { Kind = EEvoBodyOperation::Wake; }
		else if (P.Origin == EEvoAppendageOrigin::Mutation) { Kind = P.Growth <= GenomeConfig->BodyGraph.BudGrowth + KINDA_SMALL_NUMBER ? EEvoBodyOperation::Bud : EEvoBodyOperation::Identity; }
		else { continue; }
		FEvoBodyChange Change;
		Change.CreatureId = C.Id;
		Change.SpeciesId = C.SpeciesId;
		Change.Generation = C.Generation;
		Change.Time = static_cast<float>(GetSimTime());
		Change.Key = P.Key;
		Change.Kind = Kind;
		Change.Growth = P.Growth;
		Change.Genome = C.Genome;
		Life.AddBodyChange(Change, Config->MaxBodyChanges);
	}
}

bool UEvoSimulationSubsystem::TraceBodyPair(int32 CreatureId, uint8 Key, TArray<int32>& OutPath) const
{
	OutPath.Reset();
	// The pair knows where it started: its carrier. The path is the line of parents from the carrier down to this one.
	int32 Carrier = INDEX_NONE;
	if (const FEvoCreature* C = FindCreature(CreatureId))
	{
		const int32 Pair = C->Genome.BodyGraph.FindPair(Key);
		Carrier = Pair != INDEX_NONE ? C->Genome.BodyGraph.Pairs[Pair].OriginCarrier : INDEX_NONE;
	}
	if (Carrier < 0) { return false; }
	// Breadth first through the registry, upwards, keeping where each step came from.
	TMap<int32, int32> Child;
	TArray<int32> Frontier = { CreatureId };
	Child.Add(CreatureId, INDEX_NONE);
	for (int32 Depth = 0; Depth < 200 && !Frontier.IsEmpty() && !Child.Contains(Carrier); ++Depth)
	{
		TArray<int32> Next;
		for (const int32 Id : Frontier)
		{
			const int32 Index = Life.Find(Id);
			if (Index == INDEX_NONE) { continue; }
			for (const int32 Parent : { Life.Mothers[Index], Life.Fathers[Index] })
			{
				if (Parent == INDEX_NONE || Child.Contains(Parent)) { continue; }
				Child.Add(Parent, Id);
				Next.Add(Parent);
			}
		}
		Frontier = MoveTemp(Next);
	}
	if (!Child.Contains(Carrier)) { return false; }
	for (int32 Id = Carrier; Id != INDEX_NONE; Id = Child.FindChecked(Id)) { OutPath.Add(Id); }
	return true;
}

void UEvoSimulationSubsystem::RememberDeath(const FEvoCreature& C)
{
	if (const int32 Index = Life.Find(C.Id); Index != INDEX_NONE)
	{
		Life.Died[Index] = GetSimTime();
		Life.Causes[Index] = C.DeathCause;
	}
	if (C.Offspring > 0) { LostParents.Add(C.Id, MakeArrayView(C.Genome.Genes, GenomeConfig->NumGenes())); }
	if (!Species.IsValidIndex(C.SpeciesId)) { return; }
	FEvoSpecies& S = Species[C.SpeciesId];
	OfferSpecimen(S, C, EEvoSpecimenKind::Oldest, C.Age, false);
	if (C.Offspring > 0) { OfferSpecimen(S, C, EEvoSpecimenKind::Prolific, C.Offspring, false); }
	// The last one to die is the last representative: each death replaces it while the species is nearly gone.
	if (S.Population <= 5) { OfferSpecimen(S, C, EEvoSpecimenKind::Last, 0.f, true); }
}

#undef LOCTEXT_NAMESPACE
