// Evolution — words and counts of the research tree.

#include "UI/EvoResearchTell.h"
#include "UI/EvoCensusSubsystem.h"
#include "UI/EvoTraitWords.h"
#include "Ecology/EvoFoodResource.h"
#include "Genetics/EvoBodyGraph.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Planet/EvoHexGrid.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"

#define LOCTEXT_NAMESPACE "EvoResearchWords"

// ------------------------------------------------------------------------------------------------ Counting

namespace EvoReasonCounts
{
	/** Groups of neighbouring cells, three at least: a place, as someone looking at the planet would count them. OutMiddle: the middle of the largest. */
	static int32 Places(const UEvoSimulationSubsystem& Sim, int32& OutMiddle, TFunctionRef<bool(int32)> Is)
	{
		const int32 Num = Sim.GetNumCells();
		TBitArray<> Left(false, Num);
		for (int32 Cell = 0; Cell < Num; ++Cell) { Left[Cell] = Is(Cell); }
		int32 Groups = 0;
		TArray<int32> Stack, Members, Largest;
		for (int32 Cell = 0; Cell < Num; ++Cell)
		{
			if (!Left[Cell]) { continue; }
			Members.Reset();
			Stack = { Cell };
			Left[Cell] = false;
			while (!Stack.IsEmpty())
			{
				const int32 At = Stack.Pop(EAllowShrinking::No);
				Members.Add(At);
				for (const int32 Next : Sim.GetGrid().GetNeighbors(At)) { if (Left[Next]) { Left[Next] = false; Stack.Add(Next); } }
			}
			Groups += Members.Num() >= 3;
			if (Members.Num() >= 3 && Members.Num() > Largest.Num()) { Largest = Members; }
		}
		FVector3f Sum = FVector3f::ZeroVector;
		for (const int32 Cell : Largest) { Sum += Sim.GetGrid().GetCellCenter(Cell); }
		float Best = -2.f;
		OutMiddle = INDEX_NONE;
		for (const int32 Cell : Largest) { if (const float Near = Sim.GetGrid().GetCellCenter(Cell) | Sum.GetSafeNormal(); Near > Best) { Best = Near; OutMiddle = Cell; } }
		return Groups;
	}
	static int32 Animals(const UEvoSimulationSubsystem& Sim, int32& OutOne, TFunctionRef<bool(const FEvoCreature&)> Is)
	{
		int32 Number = 0;
		OutOne = INDEX_NONE;
		for (const FEvoCreature& C : Sim.GetCreatures())
		{
			if (!C.bAlive || !Is(C)) { continue; }
			++Number;
			if (OutOne == INDEX_NONE || (C.Age >= C.Phenotype.MaturityAge && Number < 6)) { OutOne = C.Id; }
		}
		return Number;
	}
	static int32 Reported(const UEvoSimulationSubsystem& Sim, bool bCaught)
	{
		int32 Number = 0;
		for (const FEvoSpecies& S : Sim.GetAllSpecies()) { if (!S.bExtinct) { Number += S.SelectionReport.AttacksSuffered - (bCaught ? S.SelectionReport.Escapes : 0); } }
		return FMath::Max(Number, 0);
	}
}

const FEvoReasonReader::FCounted& FEvoReasonReader::Look(const UEvoSimulationSubsystem& Sim, EEvoReasonMeasure Measure, FName Subject)
{
	using namespace EvoReasonCounts;
	static const FCounted Nothing;
	if (!Sim.HasWorld()) { return Nothing; }
	// Another planet: what was counted spoke of the one before.
	const uint32 Now = GetTypeHash(Sim.GetSetup().GameId);
	if (Now != World) { World = Now; Counted.Reset(); }
	FCounted& Known = Counted.FindOrAdd({ static_cast<uint8>(Measure), Subject });
	const double Clock = FPlatformTime::Seconds();
	if (Clock - Known.When < 2.) { return Known; }
	Known.When = Clock;
	switch (Measure)
	{
	case EEvoReasonMeasure::FoodPlaces:
	{
		const int32 Food = Sim.FindFood(Subject);
		const float Half = 0.5f * Sim.GetFoodDisplayMax(Food);
		Known.Value = Food == INDEX_NONE ? 0 : Places(Sim, Known.Cell, [&](int32 Cell) { return Sim.GetFoodAmount(Food, Cell) >= Half; });
		break;
	}
	case EEvoReasonMeasure::PlantPlaces:
	{
		const FEvoPlanting* Planting = Sim.FindPlanting(Subject);
		Known.Value = Planting ? Places(Sim, Known.Cell, [&](int32 Cell) { return Sim.GetPlantingSuitability(*Planting, Cell) >= 0.5f; }) : 0;
		break;
	}
	case EEvoReasonMeasure::SteepPlaces:
	{
		const TArray<float>& Slope = Sim.GetWorldFields().Slope;
		Known.Value = Places(Sim, Known.Cell, [&](int32 Cell) { return Slope.IsValidIndex(Cell) && Slope[Cell] >= 0.3f && Sim.GetAltitudes()[Cell] >= 0.f; });
		break;
	}
	case EEvoReasonMeasure::BurrowPlaces: Known.Value = Places(Sim, Known.Cell, [&](int32 Cell) { return Sim.IsCellLayerOpen(Cell, static_cast<uint8>(EEvoHabitatLayer::Burrow)); }); break;
	case EEvoReasonMeasure::Hunters: Known.Value = Animals(Sim, Known.Creature, [](const FEvoCreature& C) { return C.Diet == EEvoDiet::Carnivore && C.Layer == static_cast<uint8>(EEvoHabitatLayer::Ground); }); break;
	case EEvoReasonMeasure::NightHunters: Known.Value = Animals(Sim, Known.Creature, [&](const FEvoCreature& C) { return C.Diet == EEvoDiet::Carnivore && Sim.IsCellNight(C.Cell); }); break;
	case EEvoReasonMeasure::Sick: Known.Value = Animals(Sim, Known.Creature, [](const FEvoCreature& C) { return C.Ecology.Fever > 0.f; }); break;
	case EEvoReasonMeasure::Frozen: Known.Value = Animals(Sim, Known.Creature, [&](const FEvoCreature& C) { return Sim.GetTemperatures()[C.Cell] < 0.f; }); break;
	case EEvoReasonMeasure::InTrees: Known.Value = Animals(Sim, Known.Creature, [](const FEvoCreature& C) { return C.Layer == static_cast<uint8>(EEvoHabitatLayer::Canopy); }); break;
	case EEvoReasonMeasure::OnShores: Known.Value = Animals(Sim, Known.Creature, [&](const FEvoCreature& C) { return Sim.GetBiomes()[C.Cell] == static_cast<uint8>(EEvoBiome::Coast); }); break;
	case EEvoReasonMeasure::Legless: Known.Value = Animals(Sim, Known.Creature, [](const FEvoCreature& C) { return C.Phenotype.Body.LegPairs == 0; }); break;
	case EEvoReasonMeasure::Deaths:
	{
		UEvoCensusSubsystem* Census = UEvoCensusSubsystem::Get(&Sim);
		Known.Value = Census ? Census->GetLastMinute().Deaths : 0;
		break;
	}
	case EEvoReasonMeasure::Attacks: Known.Value = Reported(Sim, false); break;
	case EEvoReasonMeasure::Caught: Known.Value = Reported(Sim, true); break;
	}
	return Known;
}

TArray<FEvoReasonReading> FEvoReasonReader::Read(const UEvoSimulationSubsystem& Sim, const FEvoResearchNode& Node)
{
	TArray<FEvoReasonReading> Out;
	for (const FEvoResearchReason& Reason : Node.Reasons)
	{
		const FCounted Seen = Look(Sim, Reason.Measure, Reason.Subject);
		const int32 Number = Seen.Value;
		if (Number < Reason.Minimum || Reason.Sentence.IsEmpty()) { continue; }
		FEvoReasonReading& One = Out.AddDefaulted_GetRef();
		One.Text = FText::Format(Reason.Sentence, Number);
		One.Sign = Reason.Sign;
		One.Count = Number;
		One.Cell = Seen.Cell;
		One.Creature = Seen.Creature;
		One.Weight = float(Number) / FMath::Max(Reason.Minimum, 1);
	}
	Out.StableSort([](const FEvoReasonReading& A, const FEvoReasonReading& B) { return A.Weight > B.Weight; });
	return Out;
}

// ------------------------------------------------------------------------------------------------ Nodes

FText EvoResearchTell::GetMissing(const UEvoSimulationSubsystem& Sim, const FEvoResearchNode& Node)
{
	const UEvoResearchTree* Tree = Sim.GetResearchTree();
	const FEvoResearchState& State = Sim.GetResearch();
	if (!Tree || !State.bActive || State.Nodes.Contains(Node.Id)) { return FText::GetEmpty(); }
	if (Node.Branch != EEvoResearchBranch::Biological) { return Node.Discovery.Sentence; }
	TArray<FText> Missing;
	for (const FName Needed : Node.Requires)
	{
		const FEvoResearchNode* Other = Tree->FindNode(Needed);
		if (Other && !State.Nodes.Contains(Needed)) { Missing.Add(FText::Format(LOCTEXT("NeedsNode", "\"{0}\" first"), Other->DisplayName)); }
	}
	for (const FEvoTraitRequirement& Need : Node.Traits)
	{
		const int32 Number = Sim.CountTraitCarriers(Need.Trait, Need.Minimum);
		if (Number < Need.Individuals) { Missing.Add(FText::Format(LOCTEXT("NeedsTrait", "{0}: {1} of {2} animals have it"), Sim.GetGenomeConfig()->GetTraitLabel(Need.Trait), Number, Need.Individuals)); }
	}
	return FText::Join(FText::FromString(TEXT("\n")), Missing);
}

EEvoNodeState EvoResearchTell::GetState(const UEvoSimulationSubsystem& Sim, const FEvoResearchNode& Node)
{
	const FEvoResearchState& State = Sim.GetResearch();
	if (!State.bActive || State.Nodes.Contains(Node.Id)) { return EEvoNodeState::Open; }
	return GetMissing(Sim, Node).IsEmpty() ? EEvoNodeState::Possible : EEvoNodeState::Later;
}

EEvoResearchLimb EvoResearchTell::GetLimb(const FEvoResearchNode& Node)
{
	if (Node.Branch != EEvoResearchBranch::Biological) { return EEvoResearchLimb::Horizon; }
	if (Node.Limb != EEvoResearchLimb::Auto && Node.Limb != EEvoResearchLimb::Horizon) { return Node.Limb; }
	switch (Node.Nature)
	{
	case EEvoResearchNature::Protection:	return EEvoResearchLimb::Protect;
	case EEvoResearchNature::Habitat:		return EEvoResearchLimb::Explore;
	case EEvoResearchNature::Body:			return EEvoResearchLimb::Shape;
	default:								return EEvoResearchLimb::Feed;
	}
}

FText EvoResearchTell::GetLimbName(EEvoResearchLimb Limb)
{
	switch (Limb)
	{
	case EEvoResearchLimb::Protect:	return LOCTEXT("LimbProtect", "Staying safe");
	case EEvoResearchLimb::Explore:	return LOCTEXT("LimbExplore", "Conquering");
	case EEvoResearchLimb::Shape:	return LOCTEXT("LimbShape", "Changing body");
	case EEvoResearchLimb::Horizon:	return LOCTEXT("LimbHorizon", "What the planet offers");
	default:						return LOCTEXT("LimbFeed", "Eating");
	}
}

const FText& EvoResearchTell::GetName(const FEvoResearchNode& Node) { return Node.ShortName.IsEmpty() ? Node.DisplayName : Node.ShortName; }
const FText& EvoResearchTell::GetBrief(const FEvoResearchNode& Node) { return Node.Brief.IsEmpty() ? Node.Description : Node.Brief; }

FText EvoResearchTell::GetPrice(const UEvoSimulationSubsystem& Sim, const FEvoResearchNode& Node)
{
	if (!Node.Price.IsEmpty()) { return Node.Price; }
	TArray<FName> Traits = Node.Modules;
	Traits.Append(Node.Genes);
	for (const FName Id : Traits)
	{
		FEvoAsset Words;
		if (EvoTraitWords::Find(Sim, Id, true, Words) && !Words.Price.IsEmpty()) { return FText::Format(LOCTEXT("PriceSentence", "{0}."), FText::FromString(Words.Price.ToString().Left(1).ToUpper() + Words.Price.ToString().Mid(1))); }
	}
	return FText::GetEmpty();
}

TArray<FName> EvoResearchTell::GetTraits(const FEvoResearchNode& Node)
{
	TArray<FName> Out = Node.Genes;
	Out.Append(Node.Modules);
	if (Node.BodyOperations.Contains(EEvoBodyOperation::Bud) || Node.BodyOperations.Contains(EEvoBodyOperation::Wake)) { Out.Add(EvoBodyTraits::Buds); }
	return Out;
}

int32 EvoResearchTell::FindCarrier(const UEvoSimulationSubsystem& Sim, const FEvoResearchNode& Node, int32 Known)
{
	const bool bHands = Node.BodyOperations.Contains(EEvoBodyOperation::Terminal);
	TArray<FName> Traits;
	for (const FName Trait : GetTraits(Node))
	{
		// The research counts them already: nobody to look for when nobody lives.
		const FEvoTraitSpread* Spread = Sim.GetResearch().Traits.FindByPredicate([Trait](const FEvoTraitSpread& T) { return T.Trait == Trait; });
		if (Spread && Spread->Living > 0) { Traits.Add(Trait); }
	}
	if (Traits.IsEmpty() && !bHands) { return INDEX_NONE; }
	auto Has = [&](const FEvoCreature& C) { return C.bAlive && (bHands ? C.Phenotype.Body.Grasp >= 0.05f : Traits.ContainsByPredicate([&](FName Trait) { return Sim.CarriesTrait(C.Genome, Trait); })); };
	if (const FEvoCreature* C = Sim.FindCreature(Known); C && Has(*C)) { return Known; }
	int32 Young = INDEX_NONE;
	for (const FEvoCreature& C : Sim.GetCreatures())
	{
		if (!Has(C)) { continue; }
		if (C.Age >= C.Phenotype.MaturityAge) { return C.Id; }
		if (Young == INDEX_NONE) { Young = C.Id; }
	}
	return Young;
}

int32 EvoResearchTell::CountHands(const UEvoSimulationSubsystem& Sim)
{
	int32 Number = 0;
	for (const FEvoCreature& C : Sim.GetCreatures()) { Number += C.bAlive && C.Phenotype.Body.Grasp >= 0.05f; }
	return Number;
}

void EvoResearchTell::CountOpen(const UEvoSimulationSubsystem& Sim, int32& OutNodes, int32& OutAllNodes, int32& OutFound, int32& OutAllFound)
{
	OutNodes = OutAllNodes = OutFound = OutAllFound = 0;
	const UEvoResearchTree* Tree = Sim.GetResearchTree();
	if (!Tree) { return; }
	const FEvoResearchState& State = Sim.GetResearch();
	for (const FEvoResearchNode& Node : Tree->Nodes)
	{
		const bool bOpen = !State.bActive || State.Nodes.Contains(Node.Id), bNode = Node.Branch == EEvoResearchBranch::Biological;
		(bNode ? OutAllNodes : OutAllFound) += 1;
		(bNode ? OutNodes : OutFound) += bOpen;
	}
}

int32 EvoResearchTell::FindTool(const UObject* WorldContext, const FEvoResearchNode& Node)
{
	const UEvoPowerSubsystem* Powers = UEvoPowerSubsystem::Get(WorldContext);
	if (!Powers) { return INDEX_NONE; }
	for (const UEvoPowerDefinition* Tool : Node.Tools)
	{
		const int32 Index = Powers->GetAvailablePowers().IndexOfByPredicate([Tool](const UEvoPowerDefinition* One) { return One && One == Tool; });
		if (Index != INDEX_NONE) { return Index; }
	}
	return INDEX_NONE;
}

// ------------------------------------------------------------------------------------------------ What comes next

const FEvoResearchMilestone* EvoResearchTell::GetWaiting(const UEvoSimulationSubsystem& Sim)
{
	const UEvoResearchTree* Tree = Sim.GetResearchTree();
	const FEvoResearchState& State = Sim.GetResearch();
	const FEvoResearchMilestone* Oldest = nullptr;
	int32 Left = State.Choices;
	for (int32 I = State.Milestones.Num() - 1; I >= 0 && Left > 0 && Tree; --I)
	{
		if (const FEvoResearchMilestone* M = Tree->FindMilestone(State.Milestones[I])) { Oldest = M; Left -= M->Choices; }
	}
	return Oldest;
}

TArray<FEvoNextMilestone> EvoResearchTell::GetNext(const UEvoSimulationSubsystem& Sim, int32 Most)
{
	TArray<FEvoNextMilestone> Out;
	const UEvoResearchTree* Tree = Sim.GetResearchTree();
	if (!Tree || !Sim.IsResearchActive()) { return Out; }
	const FEvoResearchState& State = Sim.GetResearch();
	const FEvoLifeCensus Life = Sim.CountLife();
	const float Native = Life.Individuals > 0 ? float(Life.Natives) / Life.Individuals : 0.f;
	TArray<TPair<int32, FEvoNextMilestone>> All;
	for (const FEvoResearchMilestone& M : Tree->Milestones)
	{
		if (State.Milestones.Contains(M.Id)) { continue; }
		FEvoNextMilestone Next;
		Next.Milestone = &M;
		Next.Share = 2.f;
		auto Worst = [&](float Share, const FText& Wanted, int32 Now) { if (Share < Next.Share) { Next.Share = Share; Next.Wanted = Wanted; Next.Now = FText::AsNumber(Now); } };
		if (M.Individuals > 0) { Worst(float(Life.Individuals) / M.Individuals, FText::Format(LOCTEXT("WantIndividuals", "{0} inhabitants"), FText::AsNumber(M.Individuals)), Life.Individuals); }
		if (M.Species > 0) { Worst(float(Life.CountedSpecies) / M.Species, FText::Format(LOCTEXT("WantSpecies", "{0} species together"), M.Species), Life.CountedSpecies); }
		if (M.EvolvedSpecies > 0) { Worst(float(Life.CountedEvolved) / M.EvolvedSpecies, FText::Format(LOCTEXT("WantEvolved", "{0} species born here"), M.EvolvedSpecies), Life.CountedEvolved); }
		if (Next.Share >= 1.f)
		{
			// Everything is there but the births, or but the time.
			if (Native < Tree->MinNativeShare) { Next.Share = 0.95f; Next.Held = LOCTEXT("MoreBirths", "more animals must be born here"); }
			else
			{
				const float* Held = State.Held.Find(M.Id);
				Next.Share = 1.f;
				Next.Held = FText::Format(LOCTEXT("StillHold", "{0} s more"), FMath::Max(0, FMath::CeilToInt(M.HoldSeconds - (Held ? *Held : 0.f))));
			}
		}
		All.Add({ M.Species > 0 && M.Individuals > 0 ? 2 : M.Species > 0 || M.EvolvedSpecies > 0 ? 1 : 0, Next });
	}
	All.StableSort([](const TPair<int32, FEvoNextMilestone>& A, const TPair<int32, FEvoNextMilestone>& B) { return A.Value.Share > B.Value.Share; });
	int32 Kinds = 0;
	for (const TPair<int32, FEvoNextMilestone>& One : All)
	{
		// Two milestones that wait for the same thing say it once.
		if (Out.Num() >= Most || (Kinds & (1 << One.Key)) || Out.ContainsByPredicate([&](const FEvoNextMilestone& Other) { return Other.Wanted.EqualTo(One.Value.Wanted); })) { continue; }
		Kinds |= 1 << One.Key;
		Out.Add(One.Value);
	}
	return Out;
}

TArray<int32> EvoResearchTell::GetIdeas(const UEvoSimulationSubsystem& Sim, FEvoReasonReader& Reader, int32 Most)
{
	TArray<int32> Out;
	const UEvoResearchTree* Tree = Sim.GetResearchTree();
	if (!Tree) { return Out; }
	struct FIdea { int32 Node; EEvoResearchLimb Limb; float Weight; };
	TArray<FIdea> All;
	for (int32 I = 0; I < Tree->Nodes.Num(); ++I)
	{
		if (!Sim.CanChooseNode(Tree->Nodes[I].Id)) { continue; }
		const TArray<FEvoReasonReading> Why = Reader.Read(Sim, Tree->Nodes[I]);
		All.Add({ I, GetLimb(Tree->Nodes[I]), Why.IsEmpty() ? 0.f : FMath::Min(Why[0].Weight, 3.f) });
	}
	All.StableSort([](const FIdea& A, const FIdea& B) { return A.Weight > B.Weight; });
	TSet<EEvoResearchLimb> Limbs;
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		for (const FIdea& One : All)
		{
			if (Out.Num() >= Most || Out.Contains(One.Node) || (Pass == 0 && Limbs.Contains(One.Limb))) { continue; }
			Limbs.Add(One.Limb);
			Out.Add(One.Node);
		}
	}
	return Out;
}

#undef LOCTEXT_NAMESPACE
