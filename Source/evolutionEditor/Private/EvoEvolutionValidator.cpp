// Evolution — checks the charters, capacities, forms and reference paths against the real assets.

#include "EvoEvolutionValidator.h"
#include "Charter/EvoBodyQuantities.h"
#include "Charter/EvoCharterCatalog.h"
#include "Charter/EvoFormCatalog.h"
#include "Charter/EvoPathCatalog.h"
#include "Charter/EvoPathSettings.h"
#include "Creatures/EvoCreatureVisualSet.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Ecology/EvoFoodResource.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoLifeTypes.h"
#include "Simulation/EvoSimulationConfig.h"
#include "UObject/Package.h"

// The masks and fixed arrays of the model must hold every slot (raising a capacity in EvoTypes.h stops here).
static_assert(EvoMaxGenes <= 64, "GeneLocks and FEvoGeneOrigins hold one bit per gene in 64 bits");
static_assert(EvoMaxModules <= 32, "ModuleLocks and FEvoGeneOrigins hold one bit per module in 32 bits");
static_assert(EvoMaxFoods <= 30, "FEvoSpecies::KnownFoods holds one bit per food plus hunting in 32 bits");
static_assert(EvoLayerCount <= 32 && EvoBiomeCount <= 32, "layers and biomes are kept as bits of 32");

FString FEvoValidationIssue::ToString() const
{
	return FString::Printf(TEXT("%s %s [%s].%s = %s : expected %s"), bError ? TEXT("ERROR") : TEXT("draft"), *Asset, *Entry, *Field, Value.IsEmpty() ? TEXT("(empty)") : *Value, *Expected);
}

bool FEvoValidationSet::Load()
{
	Genome = LoadObject<UEvoGenomeConfig>(nullptr, TEXT("/Game/Data/DA_Genome.DA_Genome"));
	Simulation = LoadObject<UEvoSimulationConfig>(nullptr, TEXT("/Game/Data/DA_SimulationConfig.DA_SimulationConfig"));
	Parts = Genome ? Genome->PartCatalog.LoadSynchronous() : nullptr;
	Forms = Genome ? Genome->FormCatalog.LoadSynchronous() : nullptr;
	Fields = Simulation ? Simulation->FieldSenseCatalog.LoadSynchronous() : nullptr;
	Paths = Simulation ? Simulation->PathCatalog.LoadSynchronous() : nullptr;
	return Genome && Simulation && Parts && Forms && Fields && Paths;
}

FEvoValidationSet FEvoValidationSet::Duplicate() const
{
	FEvoValidationSet Out;
	Out.Genome = DuplicateObject(Genome, GetTransientPackage());
	Out.Simulation = DuplicateObject(Simulation, GetTransientPackage());
	Out.Parts = DuplicateObject(Parts, GetTransientPackage());
	Out.Fields = DuplicateObject(Fields, GetTransientPackage());
	Out.Forms = DuplicateObject(Forms, GetTransientPackage());
	Out.Paths = DuplicateObject(Paths, GetTransientPackage());
	return Out;
}

namespace EvoValidatorPrivate
{
	/** Systems of the model that read a field. A sense is named by its own Id instead. */
	static const TSet<FName>& KnownConsumers()
	{
		static const TSet<FName> Names = { TEXT("Comfort"), TEXT("Plants"), TEXT("Trees"), TEXT("Foods"), TEXT("Biomes"), TEXT("Movement"), TEXT("Health"), TEXT("Hunting"), TEXT("Reproduction") };
		return Names;
	}

	struct FChecker
	{
		const FEvoValidationSet& Set;
		TArray<FEvoValidationIssue>& Issues;
		FString Asset;
		FString Entry;
		bool bDraft = false;

		FChecker(const FEvoValidationSet& InSet, TArray<FEvoValidationIssue>& InIssues) : Set(InSet), Issues(InIssues) {}

		void Add(bool bError, const FString& Field, const FString& Value, const FString& Expected)
		{
			FEvoValidationIssue& Issue = Issues.AddDefaulted_GetRef();
			Issue.bError = bError;
			Issue.Asset = Asset;
			Issue.Entry = Entry;
			Issue.Field = Field;
			Issue.Value = Value;
			Issue.Expected = Expected;
		}
		/** Wrong whatever the status of the sheet. */
		void Must(bool bOK, const FString& Field, const FString& Value, const FString& Expected) { if (!bOK) { Add(true, Field, Value, Expected); } }
		/** Missing: an error in a ready sheet, a note in a draft. */
		void Needs(bool bOK, const FString& Field, const FString& Value, const FString& Expected) { if (!bOK) { Add(!bDraft, Field, Value, Expected); } }

		template <typename T>
		void Unique(const TArray<T>& List, const FString& What)
		{
			TSet<FName> Seen;
			for (int32 I = 0; I < List.Num(); ++I)
			{
				Entry = FString::Printf(TEXT("%s %d"), *What, I);
				Must(!List[I].Id.IsNone(), TEXT("Id"), TEXT(""), TEXT("a stable name"));
				Must(!Seen.Contains(List[I].Id), TEXT("Id"), List[I].Id.ToString(), TEXT("an Id used only once"));
				Seen.Add(List[I].Id);
			}
		}
	};

	static bool IsFinite(const FRuntimeFloatCurve& Curve)
	{
		const FRichCurve* Rich = Curve.GetRichCurveConst();
		if (!Rich) { return true; }
		for (auto It = Rich->GetKeyIterator(); It; ++It)
		{
			if (!FMath::IsFinite(It->Time) || !FMath::IsFinite(It->Value) || !FMath::IsFinite(It->ArriveTangent) || !FMath::IsFinite(It->LeaveTangent)) { return false; }
		}
		return true;
	}

	static bool HasKeys(const FRuntimeFloatCurve& Curve)
	{
		const FRichCurve* Rich = Curve.GetRichCurveConst();
		return Rich && Rich->GetNumKeys() > 0;
	}

	static void Measurement(FChecker& C, const FEvoPerformanceGoal& Cost)
	{
		C.Needs(Cost.Target > 0.f && FMath::IsFinite(Cost.Target) && !Cost.Unit.IsEmpty(), TEXT("Cost.Target"), FString::SanitizeFloat(Cost.Target), TEXT("a target above 0 and its unit"));
		C.Needs(Cost.Last.bMeasured, TEXT("Cost.Last"), TEXT("not measured"), TEXT("a real measurement (never a zero standing for one)"));
		if (Cost.Last.bMeasured)
		{
			C.Must(FMath::IsFinite(Cost.Last.Value), TEXT("Cost.Last.Value"), FString::SanitizeFloat(Cost.Last.Value), TEXT("a finite number"));
			const bool bTraceable = !Cost.Last.Seeds.IsEmpty() && !Cost.Last.Load.IsEmpty() && !Cost.Last.Build.IsEmpty() && !Cost.Last.Machine.IsEmpty() && !Cost.Last.Date.IsEmpty() && !Cost.Last.Evidence.IsEmpty();
			C.Must(bTraceable, TEXT("Cost.Last"), TEXT("without its origin"), TEXT("seeds, load, build, machine, date and evidence"));
		}
	}

	static void PathReference(FChecker& C, const FEvoPathReference& Reference)
	{
		const FString Value = FString::Printf(TEXT("%s / %s"), *Reference.Path.ToString(), *Reference.Step.ToString());
		C.Needs(!Reference.Path.IsNone() && !Reference.Step.IsNone(), TEXT("Path"), Value, TEXT("a reference path and its step"));
		if (Reference.Path.IsNone()) { return; }
		const FEvoPathStep* Step = C.Set.Paths->Find(Reference.Path, Reference.Step);
		C.Must(Step != nullptr, TEXT("Path"), Value, TEXT("a path and a step of DA_PathCatalog"));
		if (Step)
		{
			C.Needs(Step->Waiting.IsEmpty(), TEXT("Path"), Value, TEXT("a step that can be run (") + Step->Waiting + TEXT(")"));
			C.Needs(!Step->Control.Name.IsEmpty(), TEXT("Path"), Value, TEXT("a step with a control environment"));
		}
	}

	static void Capacities(FChecker& C)
	{
		// The raw lists, before NumGenes / NumModules / NumTraits cut them silently.
		const UEvoGenomeConfig& G = *C.Set.Genome;
		const UEvoSimulationConfig& S = *C.Set.Simulation;
		C.Asset = TEXT("DA_Genome");
		C.Entry = TEXT("capacity");
		auto AtMost = [&C](const TCHAR* Field, int32 Count, int32 Max) { C.Must(Count <= Max, Field, FString::FromInt(Count), FString::Printf(TEXT("%d at most (EvoTypes.h)"), Max)); };
		AtMost(TEXT("Genes"), G.Genes.Num(), EvoMaxGenes);
		AtMost(TEXT("Modules"), G.Modules.Num(), EvoMaxModules);
		AtMost(TEXT("Traits"), G.Traits.Num(), EvoMaxTraits);
		// Arrays exposed to the editor are declared with literals: they must follow the constants.
		auto SameLength = [&C](const UScriptStruct* Struct, const TCHAR* Name, int32 Length)
		{
			const FProperty* P = Struct->FindPropertyByName(Name);
			C.Must(P && P->ArrayDim == Length, Struct->GetName() + TEXT(".") + Name, P ? FString::FromInt(P->ArrayDim) : TEXT("missing"), FString::Printf(TEXT("%d slots"), Length));
		};
		SameLength(FEvoGenome::StaticStruct(), TEXT("Genes"), EvoMaxGenes);
		SameLength(FEvoGenome::StaticStruct(), TEXT("Latent"), EvoMaxGenes);
		SameLength(FEvoGenome::StaticStruct(), TEXT("Modules"), EvoMaxModules);
		SameLength(FEvoGeneVector::StaticStruct(), TEXT("Values"), EvoMaxGenes);
		C.Must(sizeof(FEvoGeneOrigins::Father) * 8 >= EvoMaxGenes && sizeof(FEvoGeneOrigins::ModulesFather) * 8 >= EvoMaxModules, TEXT("FEvoGeneOrigins"), TEXT("too narrow"), TEXT("one bit per slot"));

		const FEvoComplexityBudget& B = G.Complexity;
		C.Entry = TEXT("Complexity");
		auto Within = [&C](const TCHAR* Field, int32 Value, int32 Min, int32 Max) { C.Must(Value >= Min && Value <= Max, Field, FString::FromInt(Value), FString::Printf(TEXT("%d to %d"), Min, Max)); };
		Within(TEXT("MaxAxialSegments"), B.MaxAxialSegments, 1, EvoCapAxialSegments);
		Within(TEXT("MinTrunkSegments"), B.MinTrunkSegments, 1, B.MaxAxialSegments);
		Within(TEXT("MaxAppendagePairs"), B.MaxAppendagePairs, 0, EvoCapAppendagePairs);
		Within(TEXT("MaxLimbBones"), B.MaxLimbBones, 1, EvoCapLimbBones);
		Within(TEXT("MaxDigits"), B.MaxDigits, 0, EvoCapDigits);
		Within(TEXT("MaxSenseSlots"), B.MaxSenseSlots, 0, EvoCapSenseSlots);
		C.Must(B.TissueCost >= 0.f && B.JointCost >= 0.f && B.OrganCost >= 0.f, TEXT("upkeep"), TEXT("negative"), TEXT("costs of 0 or more"));
		const FEvoModuleDefinition* Legs = G.Modules.FindByPredicate([&G](const FEvoModuleDefinition& M) { return M.Id == G.LegsModule; });
		if (Legs) { Within(TEXT("Legs.MaxLevel"), Legs->MaxLevel, 0, B.MaxAppendagePairs); }

		C.Asset = TEXT("DA_SimulationConfig");
		C.Entry = TEXT("capacity");
		AtMost(TEXT("EnvironmentFactors"), S.EnvironmentFactors.Num(), EvoMaxFactors);
		AtMost(TEXT("FoodResources"), S.FoodResources.Num(), EvoMaxFoods);
		AtMost(TEXT("Archetypes"), S.Archetypes.Num(), 255);
	}

	/** Names used by the genome config, the factors and the archetypes: the game ignores a wrong one in silence. */
	static void Genetics(FChecker& C)
	{
		const UEvoGenomeConfig& G = *C.Set.Genome;
		C.Asset = TEXT("DA_Genome");
		C.Unique(G.Genes, TEXT("gene"));
		C.Unique(G.Modules, TEXT("module"));
		C.Unique(G.Traits, TEXT("trait"));
		for (const FEvoGeneDefinition& Gene : G.Genes)
		{
			C.Entry = Gene.Id.ToString();
			C.Must(Gene.MinValue <= Gene.MaxValue && Gene.DefaultValue >= Gene.MinValue && Gene.DefaultValue <= Gene.MaxValue, TEXT("DefaultValue"), FString::SanitizeFloat(Gene.DefaultValue), TEXT("within its range"));
		}
		for (const FEvoModuleDefinition& Module : G.Modules)
		{
			C.Entry = Module.Id.ToString();
			C.Must(Module.MinLevel <= Module.DefaultLevel && Module.DefaultLevel <= Module.MaxLevel, TEXT("DefaultLevel"), FString::FromInt(Module.DefaultLevel), TEXT("within its levels"));
		}
		auto HasGene = [&G](FName Id) { return G.Genes.ContainsByPredicate([Id](const FEvoGeneDefinition& D) { return D.Id == Id; }); };
		auto HasModule = [&G](FName Id) { return G.Modules.ContainsByPredicate([Id](const FEvoModuleDefinition& D) { return D.Id == Id; }); };
		for (const FEvoTraitDefinition& Trait : G.Traits)
		{
			C.Entry = Trait.Id.ToString();
			C.Must(Trait.RequiredModule.IsNone() || HasModule(Trait.RequiredModule), TEXT("RequiredModule"), Trait.RequiredModule.ToString(), TEXT("a module of this asset"));
			for (const FEvoTraitTerm& Term : Trait.Terms)
			{
				C.Must(Term.Gene.IsNone() ? HasModule(Term.Module) : HasGene(Term.Gene), TEXT("Terms"), Term.Gene.IsNone() ? Term.Module.ToString() : Term.Gene.ToString(), TEXT("a gene or a module of this asset"));
			}
		}
		C.Asset = TEXT("DA_SimulationConfig");
		for (const UEvoEnvironmentFactor* Factor : C.Set.Simulation->EnvironmentFactors)
		{
			if (!Factor) { continue; }
			C.Entry = Factor->Id.ToString();
			for (const TArray<FEvoGeneEffect>* List : { &Factor->LowLimitGenes, &Factor->HighLimitGenes })
			{
				for (const FEvoGeneEffect& Effect : *List) { C.Must(Effect.Module.IsNone() ? HasGene(Effect.Gene) : HasModule(Effect.Module), TEXT("limit genes"), Effect.Module.IsNone() ? Effect.Gene.ToString() : Effect.Module.ToString(), TEXT("a gene or a module of DA_Genome")); }
			}
		}
		for (const UEvoSpeciesArchetype* Archetype : C.Set.Simulation->Archetypes)
		{
			C.Entry = Archetype ? Archetype->Id.ToString() : TEXT("archetype");
			C.Must(Archetype != nullptr, TEXT("Archetypes"), TEXT("None"), TEXT("an asset"));
			if (!Archetype) { continue; }
			for (const TPair<FName, float>& Gene : Archetype->FounderGenes) { C.Must(HasGene(Gene.Key), TEXT("FounderGenes"), Gene.Key.ToString(), TEXT("a gene of DA_Genome")); }
			C.Must(Archetype->Visuals != nullptr, TEXT("Visuals"), TEXT("None"), TEXT("an appearance"));
		}
	}

	/** True if the appearance of an archetype really draws the piece. */
	static bool Draws(const UEvoSpeciesArchetype& Archetype, FName Piece)
	{
		const UEvoCreatureVisualSet* Set = Archetype.Visuals;
		if (!Set || Piece.IsNone()) { return false; }
		const int64 Skeleton = StaticEnum<EEvoSkeletonPiece>()->GetValueByNameString(Piece.ToString());
		if (Set->Skeleton.bEnabled && Skeleton != INDEX_NONE && Skeleton < static_cast<int64>(EEvoSkeletonPiece::Count)) { return Set->Skeleton.BeadMesh != nullptr; }
		const int32 Part = Set->FindPart(Piece);
		return Part != INDEX_NONE && Set->Parts[Part].Mesh && !(Set->Skeleton.bEnabled && Set->Skeleton.ReplacedParts.Contains(Piece));
	}

	/** Moves the part from its minimum to its maximum in the real formulas and reads the quantity: how far it goes each way. */
	static bool Probe(const FEvoValidationSet& Set, const FEvoPartSpec& Part, FName Quantity, float& OutUp, float& OutDown)
	{
		const UEvoGenomeConfig& G = *Set.Genome;
		OutUp = OutDown = 0.f;
		for (const UEvoSpeciesArchetype* Archetype : Set.Simulation->Archetypes)
		{
			if (!Archetype) { continue; }
			auto Read = [&](float Expression, float& Out)
			{
				FEvoGenome Genome = G.MakeDefaultGenome();
				for (const FEvoPartExpression& Term : Part.Expression)
				{
					// The genotype whose curve gives this expression best.
					const int32 Gene = G.FindGene(Term.Gene), Module = Term.Gene.IsNone() ? G.FindModule(Term.Module) : INDEX_NONE;
					const float Low = Module != INDEX_NONE ? G.Modules[Module].MinLevel : Gene != INDEX_NONE ? G.Genes[Gene].MinValue : 0.f;
					const float High = Module != INDEX_NONE ? G.Modules[Module].MaxLevel : Gene != INDEX_NONE ? G.Genes[Gene].MaxValue : 1.f;
					const int32 Samples = Module != INDEX_NONE ? FMath::Max(1, FMath::RoundToInt(High - Low)) : 20;
					float Best = Low, Nearest = UE_BIG_NUMBER;
					for (int32 I = 0; I <= Samples; ++I)
					{
						const float X = FMath::Lerp(Low, High, static_cast<float>(I) / Samples);
						const float Gap = FMath::Abs(Term.Curve.GetRichCurveConst()->Eval(X) - Expression);
						if (Gap < Nearest) { Nearest = Gap; Best = X; }
					}
					if (Module != INDEX_NONE) { Genome.SetModule(Module, FMath::RoundToInt(Best)); }
					else if (Gene != INDEX_NONE) { Genome.Set(Gene, Best); }
				}
				const FEvoPhenotype Phenotype = G.ComputePhenotype(Genome, Archetype->Tuning, Set.Simulation->EnvironmentFactors);
				return EvoBody::Read(Quantity, G, Genome, Phenotype, Out);
			};
			float Start = 0.f;
			if (!Read(static_cast<float>(Part.Range.X), Start)) { return false; }
			for (const float Share : { 0.25f, 0.5f, 0.75f, 1.f })
			{
				float Value = 0.f;
				Read(FMath::Lerp(static_cast<float>(Part.Range.X), static_cast<float>(Part.Range.Y), Share), Value);
				OutUp = FMath::Max(OutUp, Value - Start);
				OutDown = FMath::Max(OutDown, Start - Value);
			}
		}
		return true;
	}

	static void Parts(FChecker& C)
	{
		const FEvoValidationSet& Set = C.Set;
		C.Asset = TEXT("DA_PartCharter");
		C.Unique(Set.Parts->Parts, TEXT("part"));
		static const TSet<FName> Bones = { TEXT("Trunk"), TEXT("Neck"), TEXT("Head"), TEXT("Tail") };
		const int32 MaxPairs = Set.Genome->Complexity.MaxAppendagePairs;
		for (const FEvoPartSpec& Part : Set.Parts->Parts)
		{
			C.Entry = Part.Id.ToString();
			C.bDraft = Part.Status == EEvoCharterStatus::Draft;
			C.Needs(!Part.DisplayName.IsEmpty(), TEXT("DisplayName"), TEXT(""), TEXT("a name for the player"));

			// Anchors: a known bone in the end, never a circle.
			C.Must(Bones.Contains(Part.Anchor) || Set.Parts->Find(Part.Anchor), TEXT("Anchor"), Part.Anchor.ToString(), TEXT("Trunk, Neck, Head, Tail or a part of this charter"));
			TSet<FName> Chain = { Part.Id };
			for (const FEvoPartSpec* Up = Set.Parts->Find(Part.Anchor); Up; Up = Set.Parts->Find(Up->Anchor))
			{
				if (Chain.Contains(Up->Id)) { C.Add(true, TEXT("Anchor"), Part.Anchor.ToString(), TEXT("a chain of anchors that ends on a bone, not a circle")); break; }
				Chain.Add(Up->Id);
			}
			C.Must(Part.MaxSlots >= 1 && Part.MaxSlots <= MaxPairs, TEXT("MaxSlots"), FString::FromInt(Part.MaxSlots), FString::Printf(TEXT("1 to %d (Complexity)"), MaxPairs));
			C.Must(FMath::IsFinite(Part.Range.X) && FMath::IsFinite(Part.Range.Y) && Part.Range.X < Part.Range.Y, TEXT("Range"), Part.Range.ToString(), TEXT("a minimum below a maximum"));

			C.Needs(Part.Expression.Num() > 0, TEXT("Expression"), TEXT(""), TEXT("the genes or modules that grow it"));
			bool bExpressed = Part.Expression.Num() > 0;
			for (const FEvoPartExpression& Term : Part.Expression)
			{
				const bool bKnown = Term.Gene.IsNone() ? Set.Genome->FindModule(Term.Module) != INDEX_NONE : Set.Genome->FindGene(Term.Gene) != INDEX_NONE;
				C.Must(bKnown, TEXT("Expression"), Term.Gene.IsNone() ? Term.Module.ToString() : Term.Gene.ToString(), TEXT("a gene or a module of DA_Genome"));
				C.Needs(HasKeys(Term.Curve), TEXT("Expression.Curve"), TEXT(""), TEXT("a curve from the genotype to the expression"));
				C.Must(IsFinite(Term.Curve), TEXT("Expression.Curve"), TEXT("not finite"), TEXT("finite keys and tangents"));
				bExpressed &= bKnown && HasKeys(Term.Curve) && IsFinite(Term.Curve);
			}

			int32 Benefits = 0, Costs = 0;
			for (const FEvoPartContribution& Effect : Part.Contributions)
			{
				(Effect.bBenefit ? Benefits : Costs)++;
				C.Needs(!Effect.Unit.IsEmpty() && !Effect.Where.IsEmpty(), TEXT("Contributions"), Effect.Quantity.ToString(), TEXT("a unit and where it matters"));
				if (!bExpressed) { continue; }
				float Up = 0.f, Down = 0.f;
				const bool bKnown = Probe(Set, Part, Effect.Quantity, Up, Down);
				C.Needs(bKnown, TEXT("Contributions"), Effect.Quantity.ToString(), TEXT("a number of the body (EvoBody::Read)"));
				if (!bKnown) { continue; }
				// The formulas must agree with the sheet: a benefit improves the number somewhere in the range, a cost worsens it.
				// A number neither good nor bad by itself (mass, stature) only has to move.
				const int32 Better = EvoBody::GetPreference(Effect.Quantity);
				const bool bAgrees = (Better == 0 ? FMath::Max(Up, Down) : Effect.bBenefit == (Better > 0) ? Up : Down) > 1.0e-4f;
				C.Needs(bAgrees, TEXT("Contributions"), FString::Printf(TEXT("%s (+%.3f / -%.3f)"), *Effect.Quantity.ToString(), Up, Down), Effect.bBenefit ? TEXT("a number this part really improves") : TEXT("a number this part really worsens"));
			}
			C.Needs(Part.Contributions.Num() > 0, TEXT("Contributions"), TEXT(""), TEXT("at least one mechanism (a part without effect does not enter)"));
			C.Needs(Part.Contributions.IsEmpty() || Benefits > 0, TEXT("Contributions"), TEXT("costs only"), TEXT("a benefit"));
			C.Needs(Part.Contributions.IsEmpty() || Costs > 0, TEXT("Contributions"), TEXT("benefits only"), TEXT("a cost"));

			for (const UEvoSpeciesArchetype* Archetype : Set.Simulation->Archetypes)
			{
				if (!Archetype) { continue; }
				const FEvoPartSignature* Signature = Part.Signatures.FindByPredicate([Archetype](const FEvoPartSignature& S) { return S.Archetype == Archetype->Id; });
				C.Needs(Signature != nullptr, TEXT("Signatures"), Archetype->Id.ToString(), TEXT("what shows the part on this appearance"));
				if (Signature) { C.Needs(Draws(*Archetype, Signature->Piece) && !Signature->Look.IsEmpty(), TEXT("Signatures"), Signature->Piece.ToString(), FString::Printf(TEXT("a piece the appearance of %s draws, described"), *Archetype->Id.ToString())); }
			}
			C.Needs(Part.PoseRole != EEvoPoseRole::None, TEXT("PoseRole"), TEXT("None"), TEXT("its role in the pose"));
			C.Needs(Part.Near != EEvoPartDetail::None && Part.Near != EEvoPartDetail::Hidden, TEXT("Near"), StaticEnum<EEvoPartDetail>()->GetNameStringByValue(static_cast<int64>(Part.Near)), TEXT("drawn near the camera (no effect without a visible signature)"));
			C.Needs(Part.Far != EEvoPartDetail::None, TEXT("Far"), TEXT("None"), TEXT("a fallback far from the camera (simple, merged or hidden)"));
			PathReference(C, Part.Path);
			Measurement(C, Part.Cost);
		}
		C.bDraft = false;
		C.Asset = TEXT("DA_Genome");
		C.Entry = TEXT("charters");
		for (const FName Id : Set.Genome->ActiveParts)
		{
			const FEvoPartSpec* Part = Set.Parts->Find(Id);
			C.Must(Part && Part->Status == EEvoCharterStatus::Ready, TEXT("ActiveParts"), Id.ToString(), TEXT("a ready sheet of DA_PartCharter"));
		}
	}

	static void FieldsAndSenses(FChecker& C)
	{
		const FEvoValidationSet& Set = C.Set;
		C.Asset = TEXT("DA_FieldSenseCharter");
		C.Unique(Set.Fields->Entries, TEXT("entry"));
		for (const FEvoFieldSenseSpec& Field : Set.Fields->Entries)
		{
			C.Entry = Field.Id.ToString();
			C.bDraft = Field.Status == EEvoCharterStatus::Draft;
			const TObjectPtr<UEvoEnvironmentFactor>* Found = Set.Simulation->EnvironmentFactors.FindByPredicate([&Field](const UEvoEnvironmentFactor* F) { return F && F->Id == Field.Id; });
			const UEvoEnvironmentFactor* Factor = Found ? Found->Get() : nullptr;
			C.Needs(!Field.DisplayName.IsEmpty(), TEXT("DisplayName"), TEXT(""), TEXT("a name for the player"));
			C.Needs(!Field.Unit.IsEmpty(), TEXT("Unit"), TEXT(""), TEXT("a unit"));
			C.Must(FMath::IsFinite(Field.Range.X) && FMath::IsFinite(Field.Range.Y) && Field.Range.X < Field.Range.Y, TEXT("Range"), Field.Range.ToString(), TEXT("a minimum below a maximum"));
			C.Needs(Field.Sources.Num() > 0, TEXT("Sources"), TEXT(""), TEXT("what feeds it"));
			C.Must(Field.IntervalSteps >= 1, TEXT("IntervalSteps"), FString::FromInt(Field.IntervalSteps), TEXT("a whole number of steps, 1 or more"));
			if (Factor) { C.Must(Field.IntervalSteps == Set.Simulation->ClimateUpdateInterval, TEXT("IntervalSteps"), FString::FromInt(Field.IntervalSteps), FString::Printf(TEXT("%d, the interval the climate really uses"), Set.Simulation->ClimateUpdateInterval)); }
			// A field of the world (phase 7E): the interval the simulation really uses.
			for (int32 F = 0; F < EvoWorldFieldCount; ++F)
			{
				const EEvoWorldField Kind = static_cast<EEvoWorldField>(F);
				if (Field.Id != FEvoWorldFields::FieldId(Kind)) { continue; }
				const int32 Interval = Set.Simulation->Fields.GetInterval(Kind);
				C.Needs(Field.IntervalSteps == Interval, TEXT("IntervalSteps"), FString::FromInt(Field.IntervalSteps), FString::Printf(TEXT("%d, the interval of DA_SimulationConfig > World fields"), Interval));
			}
			C.Must(FMath::IsFinite(Field.SpreadRate) && Field.SpreadRate >= 0.f && FMath::IsFinite(Field.ResponseTime) && Field.ResponseTime >= 0.f, TEXT("SpreadRate"), FString::SanitizeFloat(Field.SpreadRate), TEXT("finite rates of 0 or more"));
			C.Needs(Field.Spread == EEvoFieldSpread::None || Field.SpreadRate > 0.f, TEXT("SpreadRate"), TEXT("0"), TEXT("a rate for a field that spreads"));
			C.Needs(!Field.Effect.IsEmpty(), TEXT("Effect"), TEXT(""), TEXT("what it changes for a living being"));

			C.Needs(Field.Consumers.Num() > 0, TEXT("Consumers"), TEXT(""), TEXT("an explicit reader (a field nobody reads is a cost without a reason)"));
			for (const FName Consumer : Field.Consumers)
			{
				const FEvoFieldSenseSpec* Reader = Set.Fields->Find(Consumer);
				C.Must(KnownConsumers().Contains(Consumer) || (Reader && Reader->bSense), TEXT("Consumers"), Consumer.ToString(), TEXT("a system of the model or a sense of this charter"));
			}
			const bool bMap = Factor ? Factor->bShowHeatmap && !Factor->HeatmapLegend.IsEmpty() : !Field.MapName.IsEmpty() && !Field.Legend.IsEmpty();
			C.Needs(bMap, TEXT("Legend"), TEXT(""), TEXT("a map and its legend"));

			if (Field.bSense)
			{
				C.Needs(Field.EnergyCost > 0.f, TEXT("EnergyCost"), FString::SanitizeFloat(Field.EnergyCost), TEXT("energy per second above 0 (no sense without a cost)"));
				C.Needs(Field.Organs.Num() > 0, TEXT("Organs"), TEXT(""), TEXT("the organ that holds it (no sense without a visible organ)"));
				for (const FName Organ : Field.Organs)
				{
					const FEvoPartSpec* Part = Set.Parts->Find(Organ);
					C.Must(Part != nullptr, TEXT("Organs"), Organ.ToString(), TEXT("a part of DA_PartCharter"));
					if (!Part) { continue; }
					for (const UEvoSpeciesArchetype* Archetype : Set.Simulation->Archetypes)
					{
						if (!Archetype) { continue; }
						const FEvoPartSignature* Signature = Part->Signatures.FindByPredicate([Archetype](const FEvoPartSignature& S) { return S.Archetype == Archetype->Id; });
						C.Needs(Signature && Draws(*Archetype, Signature->Piece), TEXT("Organs"), Organ.ToString(), FString::Printf(TEXT("an organ drawn on %s"), *Archetype->Id.ToString()));
					}
				}
				for (const FName Source : Field.Sources) { C.Must(Set.Fields->Find(Source) != nullptr, TEXT("Sources"), Source.ToString(), TEXT("a field of this charter (what the sense reads)")); }
			}
			PathReference(C, Field.Path);
			Measurement(C, Field.Cost);
		}
		C.bDraft = false;
		C.Asset = TEXT("DA_SimulationConfig");
		C.Entry = TEXT("charters");
		for (const FName Id : Set.Simulation->ActiveFields)
		{
			const FEvoFieldSenseSpec* Field = Set.Fields->Find(Id);
			C.Must(Field && Field->Status == EEvoCharterStatus::Ready, TEXT("ActiveFields"), Id.ToString(), TEXT("a ready sheet of DA_FieldSenseCharter"));
		}
	}

	static void Forms(FChecker& C)
	{
		const FEvoValidationSet& Set = C.Set;
		C.Asset = TEXT("DA_FormCatalog");
		C.Unique(Set.Forms->Rules, TEXT("form"));
		const FEvoGenome Genome = Set.Genome->MakeDefaultGenome();
		const FEvoPhenotype Phenotype = Set.Genome->ComputePhenotype(Genome, FEvoCreatureTuning(), Set.Simulation->EnvironmentFactors);
		for (const FEvoFormRule& Rule : Set.Forms->Rules)
		{
			C.Entry = Rule.Id.ToString();
			C.bDraft = Rule.bDraft;
			C.Needs(!Rule.DisplayName.IsEmpty() && !Rule.Description.IsEmpty(), TEXT("DisplayName"), Rule.DisplayName.ToString(), TEXT("a name and a description"));
			C.Needs(Rule.Conditions.Num() > 0, TEXT("Conditions"), TEXT(""), TEXT("at least one condition"));
			C.Must(Rule.Parent.IsNone() || Set.Forms->Find(Rule.Parent), TEXT("Parent"), Rule.Parent.ToString(), TEXT("a form of this catalogue"));
			TSet<FName> Chain = { Rule.Id };
			for (const FEvoFormRule* Up = Set.Forms->Find(Rule.Parent); Up; Up = Set.Forms->Find(Up->Parent))
			{
				if (Chain.Contains(Up->Id)) { C.Add(true, TEXT("Parent"), Rule.Parent.ToString(), TEXT("a family without a circle")); break; }
				Chain.Add(Up->Id);
			}
			for (const TArray<FEvoFormPredicate>* List : { &Rule.Conditions, &Rule.LostThrough })
			{
				for (const FEvoFormPredicate& Condition : *List)
				{
					float Value = 0.f;
					C.Needs(EvoBody::Read(Condition.Quantity, *Set.Genome, Genome, Phenotype, Value), TEXT("Conditions"), Condition.Quantity.ToString(), TEXT("a number of the body (EvoBody::Read)"));
					C.Must(FMath::IsFinite(Condition.Min) && FMath::IsFinite(Condition.Max) && Condition.Min <= Condition.Max, TEXT("Conditions"), Condition.Quantity.ToString(), TEXT("a minimum below a maximum"));
				}
			}
		}
		C.bDraft = false;
	}

	static void Paths(FChecker& C)
	{
		const FEvoValidationSet& Set = C.Set;
		C.Asset = TEXT("DA_PathCatalog");
		C.Unique(Set.Paths->Paths, TEXT("path"));
		C.Entry = TEXT("judgement");
		C.Must(Set.Paths->NeutralMargin > 0.f && Set.Paths->Resamplings >= 200 && Set.Paths->MinSeeds >= 2, TEXT("NeutralMargin"), FString::SanitizeFloat(Set.Paths->NeutralMargin), TEXT("a margin above 0, 200 resamplings and 2 seeds or more"));
		const FEvoGenome Genome = Set.Genome->MakeDefaultGenome();
		const FEvoPhenotype Phenotype = Set.Genome->ComputePhenotype(Genome, FEvoCreatureTuning(), Set.Simulation->EnvironmentFactors);
		for (const FEvoPath& Path : Set.Paths->Paths)
		{
			C.Unique(Path.Steps, Path.Id.ToString() + TEXT(" step"));
			for (const FEvoPathStep& Step : Path.Steps)
			{
				C.Entry = Path.Id.ToString() + TEXT("/") + Step.Id.ToString();
				C.Must(!Step.Target.Name.IsEmpty(), TEXT("Target"), TEXT(""), TEXT("a named environment where the pressure acts"));
				C.Must(!Step.Control.Name.IsEmpty(), TEXT("Control"), TEXT(""), TEXT("a named control environment (no path without a control)"));
				C.Must(Step.Control.Name.IsEmpty() || Step.Control.Name != Step.Target.Name, TEXT("Control"), Step.Control.Name, TEXT("an environment other than the target"));
				if (!Step.Waiting.IsEmpty()) { continue; }
				const bool bCalibration = Step.ExpectedTarget == EEvoPathOutcome::Neutral || Step.ExpectedTarget == EEvoPathOutcome::Any;
				C.Must(bCalibration || !Step.B.IsEmpty(), TEXT("B"), TEXT(""), TEXT("the trait this step changes"));
				C.Must(Step.Minutes > 0.f && Step.Founders >= 4 && Step.Founders <= Set.Simulation->MaxCreatures, TEXT("Founders"), FString::FromInt(Step.Founders), FString::Printf(TEXT("4 to %d, for more than 0 minutes"), Set.Simulation->MaxCreatures));
				for (const FEvoPathVariant* Variant : { &Step.Background, &Step.A, &Step.B })
				{
					for (const TPair<FName, float>& Gene : Variant->Genes)
					{
						const int32 Index = Set.Genome->FindGene(Gene.Key);
						C.Must(Index != INDEX_NONE && Gene.Value >= Set.Genome->Genes[Index].MinValue && Gene.Value <= Set.Genome->Genes[Index].MaxValue, TEXT("Genes"), FString::Printf(TEXT("%s %.2f"), *Gene.Key.ToString(), Gene.Value), TEXT("a gene of DA_Genome within its range"));
					}
					for (const TPair<FName, int32>& Module : Variant->Modules)
					{
						const int32 Index = Set.Genome->FindModule(Module.Key);
						C.Must(Index != INDEX_NONE && Module.Value >= Set.Genome->Modules[Index].MinLevel && Module.Value <= Set.Genome->Modules[Index].MaxLevel, TEXT("Modules"), FString::Printf(TEXT("%s %d"), *Module.Key.ToString(), Module.Value), TEXT("a module of DA_Genome within its levels"));
					}
				}
				float Value = 0.f;
				C.Must(EvoBody::Read(Step.Effect, *Set.Genome, Genome, Phenotype, Value), TEXT("Effect"), Step.Effect.ToString(), TEXT("a number of the body (EvoBody::Read)"));
				for (const FEvoPathEnvironment* Place : { &Step.Target, &Step.Control })
				{
					for (const TPair<FString, float>& Setting : Place->Settings) { C.Must(EvoSettings::Read(*Set.Simulation, Setting.Key, Value), TEXT("Settings"), Setting.Key, TEXT("a number of DA_SimulationConfig, or Food.<Id>.<Property>")); }
				}
			}
		}
	}
}

TArray<FEvoValidationIssue> FEvoEvolutionValidator::Validate(const FEvoValidationSet& Set)
{
	using namespace EvoValidatorPrivate;
	TArray<FEvoValidationIssue> Issues;
	FChecker Checker(Set, Issues);
	Capacities(Checker);
	// Beyond the capacities the formulas would cut the lists: the rest would only report consequences.
	if (!Issues.IsEmpty()) { return Issues; }
	Genetics(Checker);
	Parts(Checker);
	FieldsAndSenses(Checker);
	Forms(Checker);
	Paths(Checker);
	return Issues;
}
