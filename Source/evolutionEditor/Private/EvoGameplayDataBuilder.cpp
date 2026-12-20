// Evolution — gameplay data: genes, environment factors, archetypes, creature looks, flora, powers, levels.

#include "EvoContentBuilder.h"
#include "EvoBuilderUtils.h"

#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoBiomeSet.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Genetics/EvoInnovationDefinition.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Ecology/EvoFoodResource.h"
#include "Creatures/EvoSpeciesArchetype.h"
#include "Creatures/EvoCreatureVisualSet.h"
#include "Planet/EvoFloraSet.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerAction.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Objectives/EvoObjective.h"

#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"

#define LOCTEXT_NAMESPACE "EvoContent"

namespace EvoGameplayDataPrivate
{
	template <typename T>
	T* NewAsset(const FString& PackagePath, bool& bOutCreated)
	{
		bOutCreated = false;
		const FString Name = FPackageName::GetShortName(PackagePath);
		if (FPaths::FileExists(FPackageName::LongPackageNameToFilename(PackagePath, FPackageName::GetAssetPackageExtension())))
		{
			return LoadObject<T>(nullptr, *(PackagePath + TEXT(".") + Name));
		}
		bOutCreated = true;
		return NewObject<T>(CreatePackage(*PackagePath), *Name, RF_Public | RF_Standalone);
	}

	static FEvoGeneEffect Effect(const TCHAR* Gene, float Amount, float Centre = 0.f)
	{
		FEvoGeneEffect Result;
		Result.Gene = Gene;
		Result.Amount = Amount;
		Result.Centre = Centre;
		return Result;
	}

	static FEvoGeneScaleDriver Driver(const TCHAR* Gene, const FVector& AtZero, const FVector& AtOne)
	{
		FEvoGeneScaleDriver Result;
		Result.Gene = Gene;
		Result.ScaleAtZero = AtZero;
		Result.ScaleAtOne = AtOne;
		return Result;
	}
}

void FEvoContentBuilder::BuildGameplayData()
{
	using namespace EvoGameplayDataPrivate;
	bool bCreated = false;

	auto Mesh = [this](const TCHAR* Name) { return LoadAsset<UStaticMesh>(FString(TEXT("/Game/Meshes/")) + Name); };
	auto Material = [this](const TCHAR* Name) { return LoadAsset<UMaterialInterface>(FString(TEXT("/Game/Materials/")) + Name); };

	// ---------------------------------------------------------------- Genes
	UEvoGenomeConfig* Genome = NewAsset<UEvoGenomeConfig>(TEXT("/Game/Data/DA_Genome"), bCreated);
	if (bCreated)
	{
		auto Define = [Genome](const TCHAR* Id, const FText& Name, const FText& Description, const FLinearColor& Color, float Default, float Sigma, float Cost)
		{
			FEvoGeneDefinition& Def = Genome->Genes.AddDefaulted_GetRef();
			Def.Id = Id;
			Def.DisplayName = Name;
			Def.Description = Description;
			Def.UIColor = Color;
			Def.DefaultValue = Default;
			Def.MutationSigma = Sigma;
			Def.EnergyCost = Cost;
		};
		// Saves find genes by Id (version 4); level genomes below are built by name.
		Define(TEXT("Size"), LOCTEXT("GeneSize", "Size"), LOCTEXT("GeneSizeDesc", "Bigger bodies store more energy, resist cold and dominate at the feeding spot, but need more food."), FLinearColor(0.93f, 0.62f, 0.36f), 0.4f, 0.05f, 0.f);
		Define(TEXT("Speed"), LOCTEXT("GeneMuscle", "Muscle power"), LOCTEXT("GeneMuscleDesc", "Stronger muscles move the body faster on the ground, in burrows, in water and in the trees, at a higher energy cost; what that speed becomes depends on the shape of the body."), FLinearColor(0.42f, 0.80f, 0.93f), 0.4f, 0.05f, 0.30f);
		Define(TEXT("Vision"), LOCTEXT("GeneVision", "Vision"), LOCTEXT("GeneVisionDesc", "Bigger eyes spot food, better climates and predators from further away."), FLinearColor(0.75f, 0.62f, 0.95f), 0.35f, 0.05f, 0.20f);
		Define(TEXT("ColdTolerance"), LOCTEXT("GeneCold", "Cold tolerance"), LOCTEXT("GeneColdDesc", "A thick, pale fur protects from cold but suffers in the heat."), FLinearColor(0.70f, 0.88f, 1.00f), 0.2f, 0.08f, 0.22f);
		Define(TEXT("HeatTolerance"), LOCTEXT("GeneHeat", "Heat tolerance"), LOCTEXT("GeneHeatDesc", "Large ears release heat: comfortable in hot lands, fragile in the cold."), FLinearColor(1.00f, 0.55f, 0.40f), 0.3f, 0.08f, 0.2f);
		Define(TEXT("Metabolism"), LOCTEXT("GeneMetabolism", "Metabolism"), LOCTEXT("GeneMetabolismDesc", "A fast metabolism means faster growth and movement, but a shorter, hungrier life."), FLinearColor(0.60f, 0.92f, 0.52f), 0.5f, 0.05f, 0.f);
		Define(TEXT("DroughtTolerance"), LOCTEXT("GeneDrought", "Water storage"), LOCTEXT("GeneDroughtDesc", "A fatty hump stores water: endures dry lands, but costs energy to carry."), FLinearColor(0.95f, 0.80f, 0.45f), 0.2f, 0.07f, 0.15f);
		Define(TEXT("LungCapacity"), LOCTEXT("GeneLungs", "Lung capacity"), LOCTEXT("GeneLungsDesc", "A broad chest breathes the thin air of high mountains."), FLinearColor(0.55f, 0.85f, 0.80f), 0.15f, 0.07f, 0.12f);
		Define(TEXT("Fertility"), LOCTEXT("GeneFertility", "Fertility"), LOCTEXT("GeneFertilityDesc", "More young per birth, but each one starts weaker: many fragile offspring or a few robust ones."), FLinearColor(1.00f, 0.62f, 0.80f), 0.25f, 0.06f, 0.05f);
		Define(TEXT("Defense"), LOCTEXT("GeneToughness", "Toughness"), LOCTEXT("GeneToughnessDesc", "Thick skin and bony plates on the back repel predators and wound them, but weigh and slow the creature down (horns are a separate structure)."), FLinearColor(0.85f, 0.80f, 0.65f), 0.1f, 0.06f, 0.18f);
		// Canopy (phase 2): climbers reach the fruit and the safety of dense forests.
		Define(TEXT("Climbing"), LOCTEXT("GeneClimbing", "Climbing"), LOCTEXT("GeneClimbingDesc", "Grasping feet and claws to climb trees: fruit and safety in the canopy of dense forests, but heavy bodies climb badly and the walk is slower."), FLinearColor(0.55f, 0.75f, 0.40f), 0.05f, 0.06f, 0.25f);
		Define(TEXT("FruitDiet"), LOCTEXT("GeneFruitDiet", "Fruit diet"), LOCTEXT("GeneFruitDietDesc", "A gut made for fruit, the rich food of the canopy; grass becomes harder to digest."), FLinearColor(0.95f, 0.45f, 0.55f), 0.15f, 0.06f, 0.04f);
		// Food web (phase 4): carcasses feed the stomachs that tolerate rotting meat.
		Define(TEXT("Scavenging"), LOCTEXT("GeneScavenging", "Scavenging"), LOCTEXT("GeneScavengingDesc", "A stomach that tolerates rotting meat: carcasses become food, but grass is digested worse."), FLinearColor(0.72f, 0.58f, 0.50f), 0.f, 0.06f, 0.06f);
		// Leaves, insects and seeds: each diet has its body (big guts ferment leaves, small agile bodies catch insects and pick seeds).
		Define(TEXT("Browsing"), LOCTEXT("GeneBrowsing", "Browsing"), LOCTEXT("GeneBrowsingSpecDesc", "A long head and a fermenting gut for the leaves of woods and bushes, digested better by big bodies; beyond 15 % grass is digested a little worse."), FLinearColor(0.36f, 0.62f, 0.30f), 0.f, 0.06f, 0.05f);
		Define(TEXT("Insectivory"), LOCTEXT("GeneInsectivory", "Insect eating"), LOCTEXT("GeneInsectivorySpecDesc", "A thin snout and a sticky tongue catch insects, rich food of warm and moist lands, easier for small bodies; beyond 15 % grass is digested worse."), FLinearColor(0.85f, 0.62f, 0.20f), 0.f, 0.06f, 0.05f);
		Define(TEXT("Granivory"), LOCTEXT("GeneGranivory", "Seed eating"), LOCTEXT("GeneGranivorySpecDesc", "A hard beak cracks seeds, rich and slow to grow back in dry grasslands, picked better by small bodies; beyond 15 % grass is digested worse (tubers depend on claws, not on the beak)."), FLinearColor(0.80f, 0.70f, 0.38f), 0.f, 0.06f, 0.05f);

		// Morphological modules: discrete body structures changed by rare structural mutations.
		Genome->Genes[Genome->FindGene(TEXT("ColdTolerance"))].bDiploid = true;
		Define(TEXT("Proportions"), LOCTEXT("DevLegLength", "Leg length"), LOCTEXT("DevLegLengthDesc", "Long legs stride faster, lift the head higher and shed heat, but cost more to move, get in each other's way on a short trunk, drag in burrows and water, and need a long neck to graze."),
			FLinearColor(0.94f, 0.72f, 0.47f), 0.5f, 0.09f, 0.f);
		Genome->Genes.Last().Category = EEvoGeneCategory::Regulation;
		Genome->Genes.Last().bDiploid = true;
		// Body plan (shape of the body): segment lengths regulated continuously, legs counted by the Legs module.
		// No energy cost of their own: they pay through the body they build (mass, movement, heat, being seen).
		Define(TEXT("BodyLength"), LOCTEXT("DevBodyLength", "Body length"), LOCTEXT("DevBodyLengthDesc", "A longer trunk weighs more, makes room for more legs and undulates: faster crawling, swimming and burrowing, coiling around trunks; but it sags on legs and loses heat."),
			FLinearColor(0.80f, 0.60f, 0.85f), 0.2f, 0.06f, 0.f);
		Genome->Genes.Last().Category = EEvoGeneCategory::Regulation;
		Genome->Genes.Last().bDiploid = true;
		Define(TEXT("NeckLength"), LOCTEXT("DevNeckLength", "Neck length"), LOCTEXT("DevNeckLengthDesc", "A long neck lifts the head: it sees further, reaches high leaves and lets long legs graze, but it weighs, loses heat, gets the body spotted and unbalances a biped."),
			FLinearColor(0.70f, 0.80f, 0.45f), 0.25f, 0.06f, 0.f);
		Genome->Genes.Last().Category = EEvoGeneCategory::Regulation;
		Genome->Genes.Last().bDiploid = true;
		Define(TEXT("TailLength"), LOCTEXT("DevTailLength", "Tail length"), LOCTEXT("DevTailLengthDesc", "A long tail balances a biped, holds on in the trees and propels in water, but it weighs and loses heat (only with a tail)."),
			FLinearColor(0.85f, 0.70f, 0.55f), 0.4f, 0.06f, 0.f);
		Genome->Genes.Last().Category = EEvoGeneCategory::Regulation;
		Genome->Genes.Last().bDiploid = true;
		Define(TEXT("Fur"), LOCTEXT("DevFur", "Fur density"), LOCTEXT("DevFurDesc", "Insulation helps in the cold but traps heat."),
			FLinearColor(0.94f, 0.72f, 0.47f), 0.5f, 0.09f, 0.06f);
		Genome->Genes.Last().Category = EEvoGeneCategory::Regulation;
		Genome->Genes.Last().bDiploid = true;
		Define(TEXT("Pigment"), LOCTEXT("DevPigment", "Pigmentation"), LOCTEXT("DevPigmentHeatDesc", "A dark coat absorbs the sun: warmer in the cold, hotter in the heat."),
			FLinearColor(0.94f, 0.72f, 0.47f), 0.5f, 0.09f, 0.f);
		Genome->Genes.Last().Category = EEvoGeneCategory::Regulation;
		Genome->Genes.Last().bDiploid = true;
		Define(TEXT("Sociability"), LOCTEXT("DevSociability", "Sociability"), LOCTEXT("DevSociabilityDesc", "Seeks company even where food is shared."),
			FLinearColor(0.46f, 0.88f, 0.83f), 0.5f, 0.09f, 0.f);
		Genome->Genes.Last().Category = EEvoGeneCategory::Behaviour;
		Define(TEXT("Caution"), LOCTEXT("DevCaution", "Caution"), LOCTEXT("DevCautionDesc", "Avoids predators and explores less."),
			FLinearColor(0.46f, 0.88f, 0.83f), 0.5f, 0.09f, 0.f);
		Genome->Genes.Last().Category = EEvoGeneCategory::Behaviour;
		Define(TEXT("Aggression"), LOCTEXT("DevAggression", "Aggression"), LOCTEXT("DevAggressionDesc", "Pursues prey earlier and takes more risks."),
			FLinearColor(0.46f, 0.88f, 0.83f), 0.5f, 0.09f, 0.f);
		Genome->Genes.Last().Category = EEvoGeneCategory::Behaviour;

		Define(TEXT("Immunity"), LOCTEXT("Immunity", "Resistance"), LOCTEXT("ImmunityDesc", "Immune defences limit fever and parasites but consume energy."), FLinearColor(0.35f,0.84f,0.62f), 0.26f, 0.08f, 0.12f);
		Genome->Genes.Last().Category = EEvoGeneCategory::Regulation;
		Define(TEXT("Algivory"), LOCTEXT("Algivory", "Algae digestion"), LOCTEXT("AlgivorySpecDesc", "Digests the algae and kelp of the sea; beyond 15 % grass becomes harder to digest."), FLinearColor(0.15f,0.82f,0.80f), 0.08f, 0.08f, 0.06f);
		Genome->Genes.Last().Category = EEvoGeneCategory::Regulation;

		FEvoModuleDefinition& Legs = Genome->Modules.AddDefaulted_GetRef();
		Legs.Id = TEXT("Legs");
		Legs.DisplayName = LOCTEXT("ModuleLegs", "Legs");
		Legs.Description = LOCTEXT("ModuleLegPairsDesc", "Pairs of legs, from none to four. Without legs the body crawls slowly but cheaply, hides in the grass and slips into burrows and water; one pair stands tall but needs a tail for balance; more pairs grip, dig and carry armour better, cost energy and need a long trunk.");
		Legs.MinLevel = 0;
		Legs.MaxLevel = 4;
		Legs.DefaultLevel = 2;
		Legs.MutationChance = 0.01f;
		// Two pairs cost what they did when the minimum was one pair: legless bodies save it, more pairs pay more.
		Legs.EnergyCostPerLevel = 0.04f;
		FEvoModuleDefinition& Membrane = Genome->Modules.AddDefaulted_GetRef();
		Membrane.Id = TEXT("Membrane");
		Membrane.DisplayName = LOCTEXT("ModuleMembrane", "Membrane");
		Membrane.Description = LOCTEXT("ModuleMembraneDesc", "Skin folds along the flanks grow into gliding surfaces. Each level costs energy, even on the ground.");
		Membrane.MinLevel = 0;
		Membrane.MaxLevel = 3;
		Membrane.DefaultLevel = 0;
		Membrane.MutationChance = 0.025f;
		Membrane.EnergyCostPerLevel = 0.04f;
		auto Module = [Genome](FName Id, FText Name, FText Description, int32 Default, float Cost)
		{
			FEvoModuleDefinition& Def = Genome->Modules.AddDefaulted_GetRef();
			Def.Id = Id;
			Def.DisplayName = Name;
			Def.Description = Description;
			Def.MinLevel = 0;
			Def.MaxLevel = 2;
			Def.DefaultLevel = Default;
			Def.MutationChance = 0.012f;
			Def.EnergyCostPerLevel = Cost;
		};
		Module(TEXT("Tail"), LOCTEXT("DevTail", "Tail"), LOCTEXT("DevTailBodyDesc", "A tail balances bipeds and climbers and propels swimmers; level 2 is long and strong. Its length is the tail length gene."), 1, 0.015f);
		Module(TEXT("Fins"), LOCTEXT("DevFins", "Fins"), LOCTEXT("DevFinsDesc", "Faster in the shallows, slower inland."), 0, 0.02f);
		Module(TEXT("Shell"), LOCTEXT("DevShell", "Shell"), LOCTEXT("DevShellDesc", "Protection slows heavy bodies and hinders climbing."), 0, 0.045f);
		Module(TEXT("Horns"), LOCTEXT("DevHorns", "Horns"), LOCTEXT("DevHornsDesc", "Repels attacks at an energy cost."), 0, 0.03f);
		Module(TEXT("Sensors"), LOCTEXT("DevSensors", "Antennae"), LOCTEXT("DevSensorsDesc", "Extra sensory organs extend perception but consume energy."), 0, 0.035f);
		Module(TEXT("Claws"), LOCTEXT("Claws", "Digging claws"), LOCTEXT("ClawsDesc", "Strong claws reach buried tubers at a metabolic cost."), 0, 0.035f);
		Genome->bModulesInitialized = true;

		// Phenotype traits: one per built-in formula, each reading its gene (designers combine genes and modules here).
		Genome->BuildDefaultTraits();
		// Carrion digestion: nothing below a minimum of the gene, and a gut made for carrion digests grass worse.
		auto GeneTerm = [](FName Gene, float Weight, float Threshold = 0.f)
		{
			FEvoTraitTerm Term;
			Term.Gene = Gene;
			Term.Weight = Weight;
			Term.Threshold = Threshold;
			return Term;
		};
		FEvoTraitDefinition& Carrion = Genome->Traits.AddDefaulted_GetRef();
		Carrion.Id = TEXT("CarrionDigestion");
		Carrion.DisplayName = LOCTEXT("TraitCarrion", "Carrion digestion");
		Carrion.Description = LOCTEXT("TraitCarrionDesc", "Energy drawn from carcasses: none until the scavenging gene passes a minimum.");
		Carrion.Base = -0.1f;
		Carrion.Terms.Add(GeneTerm(TEXT("Scavenging"), 1.1f));
		// Leaves: a fermenting gut, better in big bodies (more time to ferment the fibre).
		FEvoTraitDefinition& Leaves = Genome->Traits.AddDefaulted_GetRef();
		Leaves.Id = TEXT("LeafDigestion");
		Leaves.DisplayName = LOCTEXT("TraitLeaves", "Leaf digestion");
		Leaves.Description = LOCTEXT("TraitLeavesDesc", "Energy drawn from leaves: grows with the browsing gene and with body size.");
		Leaves.Base = -0.05f;
		Leaves.Terms = { GeneTerm(TEXT("Browsing"), 1.f), GeneTerm(TEXT("Size"), 0.6f) };
		// Insects: caught by small, quick bodies.
		FEvoTraitDefinition& Insects = Genome->Traits.AddDefaulted_GetRef();
		Insects.Id = TEXT("InsectDigestion");
		Insects.DisplayName = LOCTEXT("TraitInsects", "Insect catching");
		Insects.Description = LOCTEXT("TraitInsectsDesc", "Energy drawn from insects: grows with the insect eating gene, falls with body size.");
		Insects.Base = 0.12f;
		Insects.Terms = { GeneTerm(TEXT("Insectivory"), 1.2f), GeneTerm(TEXT("Size"), -0.35f) };
		// Seeds: cracked by a hard beak, small seeds picked better by small bodies.
		FEvoTraitDefinition& Seeds = Genome->Traits.AddDefaulted_GetRef();
		Seeds.Id = TEXT("SeedDigestion");
		Seeds.DisplayName = LOCTEXT("TraitSeeds", "Seed cracking");
		Seeds.Description = LOCTEXT("TraitSeedsDesc", "Energy drawn from seeds: grows with the seed eating gene, falls a little with body size.");
		Seeds.Base = 0.07f;
		Seeds.Terms = { GeneTerm(TEXT("Granivory"), 1.1f), GeneTerm(TEXT("Size"), -0.25f) };
		// Tubers: dug out with claws. Stronger claws (level 2) reach more starch, bigger bodies dig deeper.
		FEvoTraitDefinition& TuberTrait = Genome->Traits.AddDefaulted_GetRef();
		TuberTrait.Id = TEXT("TuberDigestion");
		TuberTrait.DisplayName = LOCTEXT("TraitTubers", "Tuber digging");
		TuberTrait.Description = LOCTEXT("TraitTubersDesc", "Energy drawn from tubers: grows with the level of the digging claws and a little with body size.");
		TuberTrait.Base = 0.05f;
		TuberTrait.Terms.Add(GeneTerm(TEXT("Size"), 0.15f));
		FEvoTraitTerm& ClawTerm = TuberTrait.Terms.AddDefaulted_GetRef();
		ClawTerm.Module = TEXT("Claws");
		ClawTerm.Weight = 0.25f;
		if (FEvoTraitDefinition* Grass = Genome->Traits.FindByPredicate([Genome](const FEvoTraitDefinition& T) { return T.Id == Genome->GrassDigestionTrait; }))
		{
			Grass->Terms.Add(GeneTerm(TEXT("Scavenging"), -0.2f));
			// A gut that starts to specialise costs nothing yet; a specialised one digests grass much worse.
			Grass->Terms.Add(GeneTerm(TEXT("Browsing"), -0.2f, 0.15f));
			Grass->Terms.Add(GeneTerm(TEXT("Insectivory"), -0.45f, 0.15f));
			Grass->Terms.Add(GeneTerm(TEXT("Granivory"), -0.45f, 0.15f));
			Grass->Terms.Add(GeneTerm(TEXT("Algivory"), -0.5f, 0.15f));
		}
		// Development and behaviour use named traits like the core physiology.
		for (const FEvoGeneDefinition& Gene : Genome->Genes)
		{
			if (Gene.Category == EEvoGeneCategory::Fundamental) { continue; }
			FEvoTraitDefinition& Trait = Genome->Traits.AddDefaulted_GetRef();
			Trait.Id = Gene.Id;
			Trait.DisplayName = Gene.DisplayName;
			Trait.Base = 0.f;
			FEvoTraitTerm& Term = Trait.Terms.AddDefaulted_GetRef();
			Term.Gene = Gene.Id;
			Term.Weight = 1.f;
		}
		auto Develop = [Genome](FName Id, FName Structure, float Weight)
		{
			FEvoTraitDefinition* Trait = Genome->Traits.FindByPredicate([Id](const auto& T) { return T.Id == Id; });
			if (!Trait)
			{
				Trait = &Genome->Traits.AddDefaulted_GetRef();
				Trait->Id = Id;
				Trait->DisplayName = Genome->Modules[Genome->FindModule(Structure)].DisplayName;
				Trait->Base = 0.f;
			}
			FEvoTraitTerm& Term = Trait->Terms.AddDefaulted_GetRef();
			Term.Module = Structure;
			Term.Weight = Weight;
		};
		// The tail length only exists with a tail.
		if (FEvoTraitDefinition* TailTrait = Genome->Traits.FindByPredicate([](const FEvoTraitDefinition& T) { return T.Id == TEXT("TailLength"); }))
		{
			TailTrait->RequiredModule = TEXT("Tail");
		}
		Develop(TEXT("Shell"), TEXT("Shell"), 0.5f);
		Develop(TEXT("Fins"), TEXT("Fins"), 0.5f);
		Develop(Genome->ArmourTrait, TEXT("Shell"), 0.24f);
		Develop(Genome->ArmourTrait, TEXT("Horns"), 0.16f);
		Develop(Genome->PerceptionTrait, TEXT("Sensors"), 0.22f);
		Develop(Genome->ClimbingTrait, TEXT("Tail"), 0.035f);
		Genome->bTraitsInitialized = true;
		SaveAsset(Genome);
	}

	// ---------------------------------------------------------------- Creature looks
	UMaterialInterface* CreatureMaterial = Material(TEXT("M_Creature"));
	UMaterialInterface* EyeMaterial = Material(TEXT("M_CreatureEye"));
	UMaterialInterface* PupilMaterial = Material(TEXT("M_CreaturePupil"));
	auto AddPart = [&](UEvoCreatureVisualSet* Set, const TCHAR* Name, const TCHAR* Parent, const TCHAR* MeshName, UMaterialInterface* PartMaterial, EEvoPartLayout Layout,
		const FVector& Offset, const FVector& Direction, const FVector& Size, const FVector& MeshExtent) -> FEvoCreaturePart&
	{
		FEvoCreaturePart& Part = Set->Parts.AddDefaulted_GetRef();
		Part.Name = Name;
		Part.Parent = Parent;
		Part.Mesh = Mesh(MeshName);
		Part.Material = PartMaterial;
		Part.Layout = Layout;
		Part.Offset = Offset;
		Part.Direction = Direction;
		Part.Size = Size;
		Part.MeshExtent = MeshExtent;
		return Part;
	};
	const FVector Sphere(50.f), Cone(50.f, 50.f, 100.f);
	auto AddMembrane = [&](UEvoCreatureVisualSet* Set)
	{
		FEvoCreaturePart& Skin = AddPart(Set, TEXT("Membrane"), TEXT("Body"), TEXT("SM_Membrane"), CreatureMaterial,
			EEvoPartLayout::Single, FVector(0.f, 0.f, -0.24f), FVector::UpVector, FVector(0.94f, 1.16f, 0.16f), FVector(50.f, 50.f, 7.f));
		Skin.Module = TEXT("Membrane");
		Skin.GrowthPerLevel = FVector(0.12f, 0.22f, 0.f);
		Skin.Animation = EEvoPartAnimation::Spread;
		Skin.GlideScale = FVector(1.12f, 1.8f, 0.85f);
		Skin.ColorMultiplier = 1.45f;

		Set->LegLengthGene = TEXT("Proportions");
		Set->SaturationGene = TEXT("Pigment");
		Set->SaturationRange = FVector2D(0.15, 1.);
		Set->FurGene = TEXT("Fur");
		Set->Parts[0].GeneScale.Add(Driver(TEXT("Fur"), FVector(0.94f), FVector(1.14f)));
		auto Organ = [&](const TCHAR* Id, const TCHAR* Parent, FVector Offset, FVector Axis, FVector Size, bool bRound, bool bPair, float Shade)
		{
			FEvoCreaturePart& Part = AddPart(Set, Id, Parent, bRound ? TEXT("SM_LowPolySphere") : TEXT("SM_Cone"), CreatureMaterial,
				bPair ? EEvoPartLayout::MirroredPair : EEvoPartLayout::Single, Offset, Axis, Size, bRound ? Sphere : Cone);
			Part.Module = Id;
			Part.GrowthPerLevel = FVector(0.28f, 0.28f, 0.5f);
			Part.ColorMultiplier = Shade;
		};
		Organ(TEXT("Shell"), TEXT("Body"), FVector(-0.15,0,0.54), FVector::UpVector, FVector(0.94,1.04,0.62), true, false, 0.42f);
		Organ(TEXT("Fins"), TEXT("Body"), FVector(-0.35,0.78,0), FVector(-0.6,1,-0.25), FVector(0.35,0.08,0.83), true, true, 1.5f);
		Organ(TEXT("Claws"), TEXT("Body"), FVector(0.65,0.53,-0.45), FVector(1,0,-0.55), FVector(0.23,0.20,0.60), false, true, 1.65f);
		Organ(TEXT("Sensors"), TEXT("Head"), FVector(0.35,0.25,0.75), FVector(0.65,0.4,1), FVector(0.06,0.06,0.74), false, true, 0.5f);
		Organ(TEXT("Horns"), TEXT("Head"), FVector(0.67,0.42,0.42), FVector(0.95,0.35,0.65), FVector(0.15,0.15,0.62), false, true, 1.8f);
	};

	// Body plan made visible (until the body is assembled from a skeleton): trunk and tail lengths scale their parts,
	// the head rides on a neck stretched by the neck length gene. Each driver gives scale 1 at the default gene.
	const FEvoGeneScaleDriver BodyLengthDriver = Driver(TEXT("BodyLength"), FVector(0.7f, 1.045f, 1.045f), FVector(2.2f, 0.82f, 0.82f));
	const FEvoGeneScaleDriver TailLengthDriver = Driver(TEXT("TailLength"), FVector(1.f, 1.f, 0.35f), FVector(1.f, 1.f, 1.975f));
	auto AddNeck = [&](UEvoCreatureVisualSet* S, const FVector& Offset, const FVector& Direction, float Thickness)
	{
		FEvoCreaturePart& Neck = AddPart(S, TEXT("Neck"), TEXT("Body"), TEXT("SM_Cone"), CreatureMaterial, EEvoPartLayout::Single, Offset, Direction, FVector(Thickness, Thickness, 1.f), Cone);
		Neck.GeneScale = { Driver(TEXT("NeckLength"), FVector(1.f, 1.f, 0.12f), FVector(0.85f, 0.85f, 1.85f)) };
		Neck.ColorMultiplier = 1.02f;
	};

	// Body assembled from the body plan: the parts Body, Head, Neck, Tail and Leg stay in the set (drawn again if the
	// skeleton is switched off), the organs hung on Body and Head ride on its trunk and head.
	// Pieces and gait come from the Blender art (DA_CreatureArt, applied at the end of this step); SM_CreatureBead is their
	// fallback. Organs share the skin material (vertex skin / keratin mask and occlusion of the Blender pieces).
	UMaterialInterface* SkinMaterial = Material(TEXT("M_CreatureSkin"));
	auto UseSkeleton = [&](UEvoCreatureVisualSet* S, float GirthScale, float LegScale)
	{
		FEvoSkeletonLook& K = S->Skeleton;
		K.bEnabled = true;
		K.BeadMesh = Mesh(TEXT("SM_CreatureBead"));
		K.Material = SkinMaterial ? SkinMaterial : CreatureMaterial;
		for (FEvoCreaturePart& Part : S->Parts)
		{
			if (Part.Material == CreatureMaterial && SkinMaterial) { Part.Material = SkinMaterial; }
		}
		K.MeshExtent = 50.f;
		K.GirthScale = GirthScale;
		K.LegScale = LegScale;
		K.TrunkScale = { Driver(TEXT("ColdTolerance"), FVector(1.f), FVector(1.f, 1.13f, 1.13f)), Driver(TEXT("LungCapacity"), FVector(1.f), FVector(1.f, 1.12f, 1.06f)),
			Driver(TEXT("Fur"), FVector(1.f, 0.95f, 0.95f), FVector(1.f, 1.12f, 1.12f)) };
		K.HeadScale = { Driver(TEXT("Browsing"), FVector(1.f), FVector(1.38f, 0.94f, 1.04f)) };
	};
	// Organs of the head placed on the Blender heads (offsets in half sizes of the head box, sizes relative to it).
	auto PlaceOnHead = [&](UEvoCreatureVisualSet* S, const TCHAR* Name, const FVector& Offset, const FVector& Size)
	{
		const int32 Index = S->FindPart(Name);
		if (Index == INDEX_NONE) { return; }
		S->Parts[Index].Offset = Offset;
		S->Parts[Index].Size = Size;
	};

	// Toughness: bony plates along the back (horns are the Horns structure, on the head).
	auto AddPlates = [&](UEvoCreatureVisualSet* S)
	{
		FEvoCreaturePart& Plates = AddPart(S, TEXT("Plates"), TEXT("Body"), TEXT("SM_Cone"), CreatureMaterial, EEvoPartLayout::MirroredPair, FVector(-0.05f, 0.22f, 0.8f), FVector(-0.25f, 0.4f, 1.f), FVector(0.09f, 0.05f, 0.24f), Cone);
		Plates.VisibilityGene = TEXT("Defense");
		Plates.VisibilityThreshold = 0.22f;
		Plates.GeneScale = { Driver(TEXT("Defense"), FVector(0.6f), FVector(1.5f)) };
		Plates.ColorMode = EEvoPartColor::Fixed;
		Plates.FixedColor = FLinearColor(0.78f, 0.74f, 0.62f);
	};

	// Behaviours made visible: gestures of each habitat, bites, births, hunts, watches, sickness, seeds carried.
	auto AddBehaviours = [&](UEvoCreatureVisualSet* S)
	{
		UStaticMesh* Speck = Mesh(TEXT("SM_Speck"));
		UMaterialInterface* SpeckMaterial = Material(TEXT("M_Speck"));
		auto Cue = [&](EEvoBehaviourCue Kind, EEvoCueMotion Motion, float Amount, float Life, float Size, float Speed, FVector Offset, float Spread, FLinearColor Color)
		{
			FEvoBehaviourEffect& E = S->BehaviourEffects.AddDefaulted_GetRef();
			E.Cue = Kind;
			E.Mesh = Speck;
			E.Material = SpeckMaterial;
			E.Motion = Motion;
			E.Amount = Amount;
			E.Lifetime = Life;
			E.Size = Size;
			E.Speed = Speed;
			E.Offset = Offset;
			E.Spread = Spread;
			E.Color = Color;
		};
		using B = EEvoBehaviourCue;
		using M = EEvoCueMotion;
		Cue(B::Footsteps, M::Stay, 3.f, 2.5f, 0.22f, 0.f, FVector(-0.3, 0, 0.02), 0.4f, FLinearColor(0.12f, 0.10f, 0.08f));
		Cue(B::Wake, M::Stay, 8.f, 1.4f, 0.35f, 0.f, FVector(-0.9, 0, 0.05), 0.5f, FLinearColor(0.75f, 0.85f, 0.90f));
		Cue(B::Bubbles, M::Rise, 4.f, 1.6f, 0.14f, 2.5f, FVector(0.5, 0, 1.2), 0.4f, FLinearColor(0.70f, 0.90f, 1.f));
		Cue(B::Clods, M::Fall, 6.f, 0.7f, 0.2f, 2.f, FVector(0.6, 0, 0.2), 0.4f, FLinearColor(0.30f, 0.20f, 0.12f));
		Cue(B::Bark, M::Fall, 5.f, 0.8f, 0.14f, 0.8f, FVector(0, 0, 0.5), 0.5f, FLinearColor(0.32f, 0.22f, 0.14f));
		Cue(B::Wingbeat, M::Burst, 4.f, 0.5f, 0.16f, 1.5f, FVector(0, 0, 0.6), 0.9f, FLinearColor(0.85f, 0.88f, 0.95f));
		Cue(B::Bite, M::Fall, 5.f, 0.6f, 0.13f, 1.2f, FVector(1.4, 0, 0.4), 0.25f, FLinearColor(0.35f, 0.55f, 0.18f));
		Cue(B::Birth, M::Burst, 12.f, 1.2f, 0.18f, 2.f, FVector(0, 0, 0.8), 0.3f, FLinearColor(1.f, 0.85f, 0.55f));
		Cue(B::Hunt, M::Burst, 10.f, 0.6f, 0.22f, 2.5f, FVector(0.3, 0, 0.3), 0.5f, FLinearColor(0.55f, 0.42f, 0.30f));
		Cue(B::PackHunt, M::Orbit, 6.f, 1.5f, 0.16f, 0.8f, FVector(0, 0, 2.2), 0.5f, FLinearColor(0.95f, 0.45f, 0.15f));
		Cue(B::Capture, M::Burst, 16.f, 0.9f, 0.25f, 2.5f, FVector(0, 0, 0.4), 0.5f, FLinearColor(0.50f, 0.40f, 0.30f));
		Cue(B::Share, M::Fall, 8.f, 0.8f, 0.15f, 1.2f, FVector(1.2, 0, 0.4), 0.3f, FLinearColor(0.55f, 0.16f, 0.12f));
		Cue(B::Watch, M::Orbit, 8.f, 2.2f, 0.16f, 0.6f, FVector(0, 0, 2.6), 0.6f, FLinearColor(1.f, 0.92f, 0.30f));
		Cue(B::Flee, M::Burst, 10.f, 0.6f, 0.2f, 1.8f, FVector(-0.8, 0, 0.1), 0.5f, FLinearColor(0.60f, 0.50f, 0.35f));
		Cue(B::Defend, M::Burst, 12.f, 0.5f, 0.14f, 3.f, FVector(1.0, 0, 1.0), 0.3f, FLinearColor(1.f, 1.f, 0.85f));
		Cue(B::Fever, M::Rise, 2.f, 1.5f, 0.15f, 0.9f, FVector(0, 0, 2.0), 0.4f, FLinearColor(0.55f, 0.85f, 0.20f));
		Cue(B::Parasites, M::Orbit, 2.f, 2.f, 0.09f, 1.5f, FVector(0, 0, 1.2), 1.f, FLinearColor(0.10f, 0.08f, 0.06f));
		Cue(B::Seeds, M::Orbit, 1.f, 2.f, 0.13f, 0.15f, FVector(-0.2, 0, 1.9), 0.15f, FLinearColor(0.62f, 0.22f, 0.12f));
		S->PerceptionRingMesh = Mesh(TEXT("SM_ThinRing"));
		S->PerceptionRingMaterial = Material(TEXT("M_FX"));
		S->RouteMarkerMesh = Speck;
		S->RouteMarkerMaterial = SpeckMaterial;
	};

	UEvoCreatureVisualSet* HerbivoreLook = NewAsset<UEvoCreatureVisualSet>(TEXT("/Game/Data/Creatures/DA_Visuals_Herbivore"), bCreated);
	if (bCreated)
	{
		UEvoCreatureVisualSet* S = HerbivoreLook;
		AddBehaviours(S);
		FEvoCreaturePart& Body = AddPart(S, TEXT("Body"), nullptr, TEXT("SM_CreatureBody"), CreatureMaterial, EEvoPartLayout::Single, FVector(0.f, 0.f, 0.425f), FVector::UpVector, FVector(1.25f, 0.92f, 0.85f), Sphere);
		Body.GeneScale = { Driver(TEXT("ColdTolerance"), FVector(1.f), FVector(1.14f)), Driver(TEXT("LungCapacity"), FVector(1.f), FVector(1.f, 1.14f, 1.06f)), BodyLengthDriver };
		Body.Animation = EEvoPartAnimation::Breathe;

		FEvoCreaturePart& Hump = AddPart(S, TEXT("Hump"), TEXT("Body"), TEXT("SM_CreatureBody"), CreatureMaterial, EEvoPartLayout::Single, FVector(-0.15f, 0.f, 0.78f), FVector::UpVector, FVector(0.5f, 0.42f, 0.36f), Sphere);
		Hump.VisibilityGene = TEXT("DroughtTolerance");
		Hump.VisibilityThreshold = 0.3f;
		Hump.GeneScale = { Driver(TEXT("DroughtTolerance"), FVector(0.7f), FVector(1.35f)) };
		Hump.ColorMultiplier = 0.92f;

		AddNeck(S, FVector(0.6f, 0.f, 0.05f), FVector(0.43f, 0.f, 0.9f), 0.3f);
		FEvoCreaturePart& Head = AddPart(S, TEXT("Head"), TEXT("Body"), TEXT("SM_CreatureHead"), CreatureMaterial, EEvoPartLayout::Single, FVector(0.677f, 0.f, -0.023f), FVector::UpVector, FVector(0.58f, 0.61f, 0.55f), Sphere);
		// Carried by the neck: at the default neck length the head sits where it always did.
		Head.OffsetGene = TEXT("NeckLength");
		Head.OffsetAtOne = FVector(1.25f, 0.f, 1.75f);
		Head.Animation = EEvoPartAnimation::Graze;
		Head.ColorMultiplier = 1.06f;
		// Browsers: a long head reaching into the bushes.
		Head.GeneScale = { Driver(TEXT("Browsing"), FVector(1.f), FVector(1.38f, 0.94f, 1.04f)) };

		// Insect eaters: a thin snout; seed eaters: a hard beak.
		FEvoCreaturePart& Snout = AddPart(S, TEXT("Snout"), TEXT("Head"), TEXT("SM_Cone"), CreatureMaterial, EEvoPartLayout::Single, FVector(0.86f, 0.f, -0.22f), FVector(1.f, 0.f, -0.3f), FVector(0.09f, 0.09f, 0.42f), Cone);
		Snout.VisibilityGene = TEXT("Insectivory");
		Snout.VisibilityThreshold = 0.15f;
		Snout.GeneScale = { Driver(TEXT("Insectivory"), FVector(0.8f, 0.8f, 0.55f), FVector(0.9f, 0.9f, 1.6f)) };
		Snout.ColorMultiplier = 0.82f;

		FEvoCreaturePart& Beak = AddPart(S, TEXT("Beak"), TEXT("Head"), TEXT("SM_Cone"), CreatureMaterial, EEvoPartLayout::Single, FVector(0.8f, 0.f, -0.34f), FVector(1.f, 0.f, -0.55f), FVector(0.22f, 0.18f, 0.26f), Cone);
		Beak.VisibilityGene = TEXT("Granivory");
		Beak.VisibilityThreshold = 0.15f;
		Beak.GeneScale = { Driver(TEXT("Granivory"), FVector(0.75f), FVector(1.35f, 1.35f, 1.2f)) };
		Beak.ColorMode = EEvoPartColor::Fixed;
		Beak.FixedColor = FLinearColor(0.80f, 0.66f, 0.34f);

		FEvoCreaturePart& Eye = AddPart(S, TEXT("Eye"), TEXT("Head"), TEXT("SM_LowPolySphere"), EyeMaterial, EEvoPartLayout::MirroredPair, FVector(0.62f, 0.457f, 0.295f), FVector::UpVector, FVector(0.116f), Sphere);
		Eye.GeneScale = { Driver(TEXT("Vision"), FVector(1.f), FVector(2.1f)) };
		Eye.Animation = EEvoPartAnimation::Blink;
		Eye.ColorMode = EEvoPartColor::Material;
		Eye.bCastShadow = false;

		FEvoCreaturePart& Pupil = AddPart(S, TEXT("Pupil"), TEXT("Eye"), TEXT("SM_LowPolySphere"), PupilMaterial, EEvoPartLayout::Single, FVector(0.62f, 0.f, 0.f), FVector::UpVector, FVector(0.6f), Sphere);
		Pupil.bSizeRelativeToParent = true;
		Pupil.Animation = EEvoPartAnimation::Blink;
		Pupil.ColorMode = EEvoPartColor::Material;
		Pupil.bCastShadow = false;

		FEvoCreaturePart& Ear = AddPart(S, TEXT("Ear"), TEXT("Head"), TEXT("SM_Cone"), CreatureMaterial, EEvoPartLayout::MirroredPair, FVector(-0.1f, 0.43f, 0.58f), FVector(-0.2f, 0.6f, 1.f), FVector(0.065f, 0.032f, 0.145f), Cone);
		Ear.GeneScale = { Driver(TEXT("HeatTolerance"), FVector(1.f), FVector(4.f)) };
		Ear.ColorMultiplier = 1.12f;

		AddPlates(S);

		FEvoCreaturePart& Leg = AddPart(S, TEXT("Leg"), TEXT("Body"), TEXT("SM_CreatureLeg"), CreatureMaterial, EEvoPartLayout::LegPairs, FVector(0.f, 0.55f, 0.f), FVector::UpVector, FVector(0.16f, 0.16f, 1.f), Cone);
		Leg.GeneScale = { Driver(TEXT("Size"), FVector(0.8f, 0.8f, 1.f), FVector(1.2f, 1.2f, 1.f)) };
		Leg.Animation = EEvoPartAnimation::LegSwing;
		Leg.ColorMultiplier = 0.72f;

		FEvoCreaturePart& Tail = AddPart(S, TEXT("Tail"), TEXT("Body"), TEXT("SM_Cone"), CreatureMaterial, EEvoPartLayout::Single, FVector(-0.85f, 0.f, 0.1f), FVector(-0.75f, 0.f, 0.6f), FVector(0.2f, 0.2f, 0.75f), Cone);
		Tail.Module = TEXT("Tail");
		Tail.GrowthPerLevel = FVector(0.3f, 0.3f, 0.6f);
		Tail.GeneScale = { TailLengthDriver };
		Tail.Animation = EEvoPartAnimation::TailWag;
		Tail.ColorMultiplier = 0.88f;
		AddMembrane(S);
		UseSkeleton(S, 1.4f, 0.8f);
		S->Skeleton.HeadSize = FVector(0.5f, 0.27f, 0.295f);
		PlaceOnHead(S, TEXT("Eye"), FVector(0.08f, 0.8f, 0.16f), FVector(0.07f, 0.13f, 0.12f));
		PlaceOnHead(S, TEXT("Ear"), FVector(-0.5f, 0.58f, 0.72f), FVector(0.06f, 0.13f, 0.32f));
		PlaceOnHead(S, TEXT("Snout"), FVector(0.85f, 0.f, -0.45f), FVector(0.09f, 0.16f, 0.42f));
		PlaceOnHead(S, TEXT("Beak"), FVector(0.8f, 0.f, -0.55f), FVector(0.22f, 0.3f, 0.26f));
		PlaceOnHead(S, TEXT("Horns"), FVector(-0.2f, 0.42f, 0.82f), FVector(0.1f, 0.18f, 0.8f));
		PlaceOnHead(S, TEXT("Sensors"), FVector(-0.05f, 0.36f, 0.74f), FVector(0.05f, 0.09f, 0.95f));
		SaveAsset(S);
	}

	UEvoCreatureVisualSet* CarnivoreLook = NewAsset<UEvoCreatureVisualSet>(TEXT("/Game/Data/Creatures/DA_Visuals_Carnivore"), bCreated);
	if (bCreated)
	{
		UEvoCreatureVisualSet* S = CarnivoreLook;
		AddBehaviours(S);
		S->BodyRadius = 0.07f;
		S->SizeScaleRange = FVector2D(0.8f, 1.5f);
		S->LegLengthRange = FVector2D(0.7f, 1.45f);
		S->SaturationRange = FVector2D(0.45f, 0.7f);
		S->ValueRange = FVector2D(0.42f, 0.62f);
		S->FurColor = FLinearColor(0.8f, 0.82f, 0.85f);
		S->FurBlend = 0.5f;
		S->StridesPerCell = 2.6f;

		FEvoCreaturePart& Body = AddPart(S, TEXT("Body"), nullptr, TEXT("SM_CreatureBody"), CreatureMaterial, EEvoPartLayout::Single, FVector(0.f, 0.f, 0.36f), FVector::UpVector, FVector(1.45f, 0.78f, 0.72f), Sphere);
		Body.GeneScale = { Driver(TEXT("ColdTolerance"), FVector(1.f), FVector(1.12f)), Driver(TEXT("LungCapacity"), FVector(1.f), FVector(1.f, 1.12f, 1.05f)), BodyLengthDriver };
		Body.Animation = EEvoPartAnimation::Breathe;

		AddPlates(S);
		FEvoCreaturePart& Hump = AddPart(S, TEXT("Hump"), TEXT("Body"), TEXT("SM_CreatureBody"), CreatureMaterial, EEvoPartLayout::Single, FVector(-0.1f, 0.f, 0.75f), FVector::UpVector, FVector(0.45f, 0.36f, 0.3f), Sphere);
		Hump.VisibilityGene = TEXT("DroughtTolerance");
		Hump.VisibilityThreshold = 0.35f;
		Hump.ColorMultiplier = 0.9f;

		AddNeck(S, FVector(0.68f, 0.f, 0.02f), FVector(0.38f, 0.f, 0.92f), 0.27f);
		FEvoCreaturePart& Head = AddPart(S, TEXT("Head"), TEXT("Body"), TEXT("SM_CreatureHead"), CreatureMaterial, EEvoPartLayout::Single, FVector(0.767f, 0.f, -0.027f), FVector::UpVector, FVector(0.56f, 0.5f, 0.48f), Sphere);
		Head.OffsetGene = TEXT("NeckLength");
		Head.OffsetAtOne = FVector(1.3f, 0.f, 1.6f);
		Head.Animation = EEvoPartAnimation::Graze;

		FEvoCreaturePart& Snout = AddPart(S, TEXT("Snout"), TEXT("Head"), TEXT("SM_Cone"), CreatureMaterial, EEvoPartLayout::Single, FVector(0.7f, 0.f, -0.2f), FVector(1.f, 0.f, -0.12f), FVector(0.2f, 0.18f, 0.42f), Cone);
		Snout.ColorMultiplier = 0.85f;
		Snout.GeneScale = { Driver(TEXT("Insectivory"), FVector(1.f), FVector(0.65f, 0.65f, 1.6f)) };

		FEvoCreaturePart& Eye = AddPart(S, TEXT("Eye"), TEXT("Head"), TEXT("SM_LowPolySphere"), EyeMaterial, EEvoPartLayout::MirroredPair, FVector(0.6f, 0.36f, 0.38f), FVector::UpVector, FVector(0.1f), Sphere);
		Eye.GeneScale = { Driver(TEXT("Vision"), FVector(1.f), FVector(2.f)) };
		Eye.Animation = EEvoPartAnimation::Blink;
		Eye.ColorMode = EEvoPartColor::Material;
		Eye.bCastShadow = false;

		FEvoCreaturePart& Pupil = AddPart(S, TEXT("Pupil"), TEXT("Eye"), TEXT("SM_LowPolySphere"), PupilMaterial, EEvoPartLayout::Single, FVector(0.6f, 0.f, 0.f), FVector::UpVector, FVector(0.55f, 0.35f, 0.7f), Sphere);
		Pupil.bSizeRelativeToParent = true;
		Pupil.Animation = EEvoPartAnimation::Blink;
		Pupil.ColorMode = EEvoPartColor::Material;
		Pupil.bCastShadow = false;

		FEvoCreaturePart& Ear = AddPart(S, TEXT("Ear"), TEXT("Head"), TEXT("SM_Cone"), CreatureMaterial, EEvoPartLayout::MirroredPair, FVector(-0.2f, 0.45f, 0.7f), FVector(0.f, 0.35f, 1.f), FVector(0.07f, 0.045f, 0.2f), Cone);
		Ear.GeneScale = { Driver(TEXT("HeatTolerance"), FVector(1.f), FVector(2.6f)) };
		Ear.ColorMultiplier = 0.9f;

		FEvoCreaturePart& Leg = AddPart(S, TEXT("Leg"), TEXT("Body"), TEXT("SM_CreatureLeg"), CreatureMaterial, EEvoPartLayout::LegPairs, FVector(0.f, 0.5f, 0.f), FVector::UpVector, FVector(0.15f, 0.15f, 1.f), Cone);
		Leg.GeneScale = { Driver(TEXT("Size"), FVector(0.85f, 0.85f, 1.f), FVector(1.2f, 1.2f, 1.f)) };
		Leg.Animation = EEvoPartAnimation::LegSwing;
		Leg.ColorMultiplier = 0.6f;

		FEvoCreaturePart& Tail = AddPart(S, TEXT("Tail"), TEXT("Body"), TEXT("SM_Cone"), CreatureMaterial, EEvoPartLayout::Single, FVector(-0.92f, 0.f, 0.15f), FVector(-0.92f, 0.f, 0.3f), FVector(0.15f, 0.15f, 1.05f), Cone);
		Tail.Module = TEXT("Tail");
		Tail.GrowthPerLevel = FVector(0.3f, 0.3f, 0.6f);
		Tail.GeneScale = { TailLengthDriver };
		Tail.Animation = EEvoPartAnimation::TailWag;
		Tail.ColorMultiplier = 0.75f;
		AddMembrane(S);
		UseSkeleton(S, 1.3f, 0.85f);
		S->Skeleton.HeadSize = FVector(0.48f, 0.31f, 0.29f);
		PlaceOnHead(S, TEXT("Eye"), FVector(0.18f, 0.78f, 0.14f), FVector(0.075f, 0.115f, 0.12f));
		PlaceOnHead(S, TEXT("Ear"), FVector(-0.5f, 0.6f, 0.7f), FVector(0.06f, 0.13f, 0.36f));
		PlaceOnHead(S, TEXT("Snout"), FVector(0.75f, 0.f, -0.25f), FVector(0.2f, 0.18f, 0.42f));
		PlaceOnHead(S, TEXT("Horns"), FVector(-0.15f, 0.4f, 0.82f), FVector(0.1f, 0.16f, 0.8f));
		PlaceOnHead(S, TEXT("Sensors"), FVector(-0.05f, 0.34f, 0.76f), FVector(0.05f, 0.08f, 0.95f));
		SaveAsset(S);
	}

	// ---------------------------------------------------------------- Archetypes
	UEvoSpeciesArchetype* Herbivore = NewAsset<UEvoSpeciesArchetype>(TEXT("/Game/Data/Creatures/DA_Archetype_Herbivore"), bCreated);
	if (bCreated)
	{
		Herbivore->Id = TEXT("Herbivore");
		Herbivore->DisplayName = LOCTEXT("Herbivore", "Herbivore");
		Herbivore->Diet = EEvoDiet::Herbivore;
		Herbivore->PredatorFear = 16.f;
		Herbivore->FounderGenes = { {TEXT("Size"), 0.45f}, {TEXT("Speed"), 0.45f}, {TEXT("Vision"), 0.4f}, {TEXT("ColdTolerance"), 0.3f}, {TEXT("HeatTolerance"), 0.3f},
			{TEXT("Metabolism"), 0.55f}, {TEXT("DroughtTolerance"), 0.2f}, {TEXT("LungCapacity"), 0.15f}, {TEXT("Fertility"), 0.25f}, {TEXT("Defense"), 0.1f},
			{TEXT("Climbing"), 0.08f}, {TEXT("FruitDiet"), 0.15f}, {TEXT("Scavenging"), 0.f}, {TEXT("Browsing"), 0.f}, {TEXT("Insectivory"), 0.f}, {TEXT("Granivory"), 0.f} };
		Herbivore->HueRange = FVector2D(0.12f, 0.62f);
		Herbivore->Visuals = HerbivoreLook;
		SaveAsset(Herbivore);
	}

	UEvoSpeciesArchetype* Carnivore = NewAsset<UEvoSpeciesArchetype>(TEXT("/Game/Data/Creatures/DA_Archetype_Carnivore"), bCreated);
	if (bCreated)
	{
		Carnivore->Id = TEXT("Carnivore");
		Carnivore->DisplayName = LOCTEXT("Carnivore", "Carnivore");
		Carnivore->Diet = EEvoDiet::Carnivore;
		FEvoCreatureTuning& T = Carnivore->Tuning;
		T.MinBodyMass = 0.8f;
		T.MaxBodyMass = 2.4f;
		T.EnergyPerMass = 75.f;
		T.BaseBurnPerMass = 0.45f;
		T.MoveBurnPerSpeed = 0.7f;
		T.MinSpeed = 0.3f;
		T.MaxSpeed = 1.15f;
		T.Lifespan = 150.f;
		T.MaturityAge = 24.f;
		T.ReproCooldown = 26.f;
		T.ReproEnergyThreshold = 0.7f;
		T.BirthEnergyFraction = 0.4f;
		T.MaxCreaturesPerCell = 3;
		T.CrowdPenalty = 8.f;
		T.WanderChance = 0.2f;
		Carnivore->MeatEnergyPerMass = 70.f;
		Carnivore->HuntSuccess = 0.5f;
		Carnivore->HuntInterval = 1.5f;
		Carnivore->MaxPreyMassRatio = 1.6f;
		Carnivore->HungerThreshold = 0.65f;
		Carnivore->FeedingTime = 4.f;
		Carnivore->PreyAttraction = 14.f;
		Carnivore->FounderGenes = { {TEXT("Size"), 0.5f}, {TEXT("Speed"), 0.55f}, {TEXT("Vision"), 0.5f}, {TEXT("ColdTolerance"), 0.3f}, {TEXT("HeatTolerance"), 0.3f},
			{TEXT("Metabolism"), 0.5f}, {TEXT("DroughtTolerance"), 0.2f}, {TEXT("LungCapacity"), 0.15f}, {TEXT("Fertility"), 0.1f}, {TEXT("Defense"), 0.f},
			{TEXT("Climbing"), 0.05f}, {TEXT("FruitDiet"), 0.f}, {TEXT("Scavenging"), 0.3f}, {TEXT("Browsing"), 0.f}, {TEXT("Insectivory"), 0.f}, {TEXT("Granivory"), 0.f} };
		Carnivore->HueRange = FVector2D(0.02f, 0.1f);
		Carnivore->NameStarts = { TEXT("Grak"), TEXT("Vor"), TEXT("Skar"), TEXT("Thal"), TEXT("Ruk"), TEXT("Zan"), TEXT("Krel"), TEXT("Drav") };
		Carnivore->NameEnds = { TEXT("fang"), TEXT("rax"), TEXT("gor"), TEXT("thos"), TEXT("dra"), TEXT("vok"), TEXT("mar") };
		Carnivore->Visuals = CarnivoreLook;
		SaveAsset(Carnivore);
	}

	UEvoInnovationDefinition* Glide = NewAsset<UEvoInnovationDefinition>(TEXT("/Game/Data/Innovations/DA_Gliding"), bCreated);
	if (bCreated)
	{
		Glide->Id = TEXT("Gliding");
		Glide->DisplayName = LOCTEXT("Gliding", "Gliding");
		Glide->RequiredModule = TEXT("Membrane");
		Glide->MinLevel = 2;
		Glide->RequiredTrait = Genome->ClimbingTrait;
		Glide->MinTrait = 0.18f;
		Glide->MinTreeCover = 0.55f;
		SaveAsset(Glide);
	}

	// ---------------------------------------------------------------- Simulation config: environment factors and archetypes
	UEvoSimulationConfig* Config = NewAsset<UEvoSimulationConfig>(TEXT("/Game/Data/DA_SimulationConfig"), bCreated);
	if (bCreated)
	{
		UEvoTemperatureFactor* Temperature = NewObject<UEvoTemperatureFactor>(Config);
		Temperature->LowLimit = 6.f;
		Temperature->LowLimitGenes = { Effect(TEXT("ColdTolerance"), -38.f), Effect(TEXT("HeatTolerance"), 5.f), Effect(TEXT("Size"), -10.f), Effect(TEXT("Fur"), -9.f), Effect(TEXT("Pigment"), -3.f, 0.5f) };
		Temperature->HighLimit = 27.f;
		Temperature->HighLimitGenes = { Effect(TEXT("HeatTolerance"), 21.f), Effect(TEXT("ColdTolerance"), -9.f), Effect(TEXT("Size"), -4.f), Effect(TEXT("Fur"), -6.f), Effect(TEXT("Pigment"), -2.5f, 0.5f) };
		// Skin folds along the flanks shed heat before they carry a glider (each level of the membrane).
		// Allen's rule: long necks, tails, legs and trunks shed heat (better in the heat, worse in the cold).
		Temperature->LowLimitGenes.Append({ Effect(TEXT("NeckLength"), 4.f, 0.25f), Effect(TEXT("TailLength"), 3.f, 0.4f), Effect(TEXT("BodyLength"), 5.f, 0.2f), Effect(TEXT("Proportions"), 3.f, 0.5f) });
		Temperature->HighLimitGenes.Append({ Effect(TEXT("NeckLength"), 3.f, 0.25f), Effect(TEXT("TailLength"), 2.f, 0.4f), Effect(TEXT("BodyLength"), 3.f, 0.2f), Effect(TEXT("Proportions"), 3.f, 0.5f) });
		FEvoGeneEffect& Folds = Temperature->HighLimitGenes.AddDefaulted_GetRef();
		Folds.Module = TEXT("Membrane");
		Folds.Amount = 1.5f;
		Temperature->MinComfortWidth = 8.f;
		Temperature->ComfortCurvature = 0.6f;
		Temperature->StressBurnPerUnit = 0.12f;
		Temperature->StressDamagePerUnit = 0.006f;
		Temperature->AvoidanceWeight = 2.5f;
		Config->EnvironmentFactors.Add(Temperature);

		UEvoHumidityFactor* Humidity = NewObject<UEvoHumidityFactor>(Config);
		Humidity->LowLimit = 0.22f;
		Humidity->LowLimitGenes = { Effect(TEXT("DroughtTolerance"), -0.3f) };
		Humidity->StressBurnPerUnit = 4.f;
		Humidity->StressDamagePerUnit = 0.2f;
		Humidity->AvoidanceWeight = 40.f;
		Config->EnvironmentFactors.Add(Humidity);

		UEvoAltitudeFactor* Altitude = NewObject<UEvoAltitudeFactor>(Config);
		Altitude->HighLimit = 2200.f;
		Altitude->HighLimitGenes = { Effect(TEXT("LungCapacity"), 3500.f) };
		Altitude->StressBurnPerUnit = 0.0005f;
		Altitude->StressDamagePerUnit = 0.00002f;
		Altitude->AvoidanceWeight = 0.008f;
		Config->EnvironmentFactors.Add(Altitude);

		// Food web: grass on the ground, fruit in the canopy, carcasses left by deaths (scavengers, then the soil).
		auto Food = [Config](FName Id, const FText& Name, const FText& Description, EEvoFoodSource Source, EEvoHabitatLayer Layer, float Energy, FName Trait, float DefaultDigestion, float MinScale)
		{
			UEvoFoodResource* Resource = NewObject<UEvoFoodResource>(Config);
			Resource->Id = Id;
			Resource->DisplayName = Name;
			Resource->Description = Description;
			Resource->Source = Source;
			Resource->Layer = Layer;
			Resource->EnergyValue = Energy;
			Resource->DigestionTrait = Trait;
			Resource->DefaultDigestion = DefaultDigestion;
			Resource->MinAmountScale = MinScale;
			Config->FoodResources.Add(Resource);
			return Resource;
		};
		Food(TEXT("Grass"), LOCTEXT("FoodGrass", "Grass"), LOCTEXT("FoodGrassDesc", "Plants of the ground, grazed by every plant eater."),
			EEvoFoodSource::Grass, EEvoHabitatLayer::Ground, 1.f, Genome->GrassDigestionTrait, 1.f, 1.f)->GroundReach = 1.f;
		Food(TEXT("Fruit"), LOCTEXT("FoodFruit", "Fruit"), LOCTEXT("FoodFruitDesc", "Rich food of dense forests, out of reach of those that cannot climb."),
			EEvoFoodSource::Fruit, EEvoHabitatLayer::Canopy, 2.f, Genome->FruitDigestionTrait, 0.f, 0.5f);
		UEvoFoodResource* Carcass = Food(TEXT("Carcass"), LOCTEXT("FoodCarcass", "Carcasses"), LOCTEXT("FoodCarcassDesc", "Remains of the dead and leftovers of hunts: food for scavengers, then nutrients for the soil."),
			EEvoFoodSource::Carcass, EEvoHabitatLayer::Ground, 2.5f, TEXT("CarrionDigestion"), 0.f, 0.5f);
		Carcass->bPlantFood = false;
		Carcass->GroundReach = 0.5f;
		Carcass->bShowHeatmap = true;
		Carcass->HeatmapRamp.Stops = { FLinearColor(0.10f, 0.08f, 0.07f), FLinearColor(0.55f, 0.12f, 0.10f), FLinearColor(0.92f, 0.86f, 0.74f) };
		Carcass->HeatmapRamp.Max = 40.f;
		Carcass->HeatmapLegend = LOCTEXT("LegendCarcass", "Carcasses: dark none  >  pale many (scavengers feed there, then the soil)");

		// Produced foods: each grows where its cell allows it, and each needs its own body to be worth eating.
		auto CellDriver = [](EEvoCellQuantity Quantity, float ZeroBelow, float FullFrom, float FullUntil = 1.0e6f, float ZeroAbove = 2.0e6f)
		{
			FEvoFoodDriver Result;
			Result.Quantity = Quantity;
			Result.ZeroBelow = ZeroBelow;
			Result.FullFrom = FullFrom;
			Result.FullUntil = FullUntil;
			Result.ZeroAbove = ZeroAbove;
			return Result;
		};
		auto Produced = [&](UEvoFoodResource* Resource, float Capacity, float GrowthRate, TArray<FEvoFoodDriver> Drivers, TArray<FLinearColor> Ramp, const FText& Legend)
		{
			Resource->Capacity = Capacity;
			Resource->GrowthRate = GrowthRate;
			Resource->Drivers = MoveTemp(Drivers);
			Resource->bShowHeatmap = true;
			Resource->HeatmapRamp.Stops = MoveTemp(Ramp);
			Resource->HeatmapRamp.Max = Capacity;
			Resource->HeatmapLegend = Legend;
		};
		// Leaves of bushes and low branches: where trees stand, where shade leaves little grass.
		Produced(Food(TEXT("Leaves"), LOCTEXT("FoodLeaves", "Leaves"), LOCTEXT("FoodLeavesDesc", "Browse of woods and bushes, plentiful where shade leaves little grass; a fermenting gut and a big body digest it."),
				EEvoFoodSource::Produced, EEvoHabitatLayer::Ground, 1.f, TEXT("LeafDigestion"), 0.f, 1.f),
			40.f, 0.02f, { CellDriver(EEvoCellQuantity::TreeCover, 0.05f, 0.6f) },
			{ FLinearColor(0.08f, 0.09f, 0.07f), FLinearColor(0.22f, 0.42f, 0.16f), FLinearColor(0.55f, 0.85f, 0.35f) },
			LOCTEXT("LegendLeaves", "Leaves within reach: dark none  >  green plenty (woods and bushes, food of browsers)"));
		// Insects: warm, moist land; they breed fast.
		UEvoFoodResource* Insects = Food(TEXT("Insects"), LOCTEXT("FoodInsects", "Insects"), LOCTEXT("FoodInsectsDesc", "Rich food of warm, moist lands that breeds back fast; small, quick bodies catch it best."),
			EEvoFoodSource::Produced, EEvoHabitatLayer::Ground, 1.8f, TEXT("InsectDigestion"), 0.f, 0.5f);
		Insects->bPlantFood = false;
		Produced(Insects, 15.f, 0.04f, { CellDriver(EEvoCellQuantity::Temperature, 5.f, 24.f, 34.f, 44.f), CellDriver(EEvoCellQuantity::Humidity, 0.2f, 0.65f) },
			{ FLinearColor(0.09f, 0.08f, 0.07f), FLinearColor(0.50f, 0.30f, 0.08f), FLinearColor(0.98f, 0.76f, 0.25f) },
			LOCTEXT("LegendInsects", "Insects: dark none  >  amber swarming (warm and moist lands, food of insect eaters)"));
		// Seeds: made by the grass, kept by dry soils (they rot or sprout in wet ones).
		Produced(Food(TEXT("Seeds"), LOCTEXT("FoodSeeds", "Seeds"), LOCTEXT("FoodSeedsDesc", "Rich food made by the grass, kept by dry soils and slow to grow back; a hard beak cracks it."),
				EEvoFoodSource::Produced, EEvoHabitatLayer::Ground, 2.5f, TEXT("SeedDigestion"), 0.f, 0.5f),
			15.f, 0.02f, { CellDriver(EEvoCellQuantity::Grass, 0.03f, 0.35f), CellDriver(EEvoCellQuantity::Humidity, -1.f, -1.f, 0.4f, 0.85f) },
			{ FLinearColor(0.09f, 0.08f, 0.06f), FLinearColor(0.48f, 0.38f, 0.16f), FLinearColor(0.96f, 0.86f, 0.50f) },
			LOCTEXT("LegendSeeds", "Seeds: dark none  >  golden plenty (dry grasslands, food of seed eaters)"));

		// Different layers have independent reserves. Thorny roots are accessible only from below.
		using L = EEvoHabitatLayer;
		using A = EEvoAdaptation;
		auto Habitat = [Config](L Layer, FText Name, A Ability, float Speed, float Burn) -> FEvoHabitat&
		{
			FEvoHabitat& H = Config->Habitats.AddDefaulted_GetRef();
			H.Layer = Layer;
			H.Name = Name;
			H.Requires = Ability;
			H.SpeedScale = Speed;
			H.BurnScale = Burn;
			return H;
		};
		Habitat(L::Ground, LOCTEXT("Soil", "Ground"), A::None, 1.f, 1.f);
		Habitat(L::Canopy, LOCTEXT("Crown", "Canopy"), A::None, 1.f, 1.f);
		Habitat(L::Burrow, LOCTEXT("Burrow", "Burrows"), A::Digging, 0.54f, 1.08f).MinFertility = 0.24f;
		FEvoHabitat& Shrubs = Habitat(L::Understory, LOCTEXT("Low", "Understory"), A::None, 0.8f, 1.04f);
		Shrubs.MaxMass = 0.95f;
		Shrubs.MinGrass = 0.12f;
		Habitat(L::Air, LOCTEXT("Air", "Air"), A::Flight, 2.45f, 1.64f);
		Habitat(L::Water, LOCTEXT("Water", "Surface water"), A::Swimming, 1.18f, 1.08f);
		Habitat(L::Seabed, LOCTEXT("Seabed", "Seabed"), A::Swimming, 0.72f, 1.24f).MaxDepth = 0.48f;
		auto Ability = [Config](A Kind, FText Name, FName ModuleId, int32 Level, FName Trait, float Min, float Mass)
		{
			FEvoAdaptationRule& Rule = Config->Adaptations.AddDefaulted_GetRef();
			Rule.Ability = Kind;
			Rule.Name = Name;
			Rule.Module = ModuleId;
			Rule.Level = Level;
			Rule.Trait = Trait;
			Rule.Minimum = Min;
			Rule.MaxMass = Mass;
		};
		Ability(A::Digging, LOCTEXT("Dig", "Digging"), TEXT("Claws"), 1, Genome->LocomotionTrait, 0.23f, 1.55f);
		Ability(A::Swimming, LOCTEXT("Swim", "Swimming"), TEXT("Fins"), 1, Genome->LocomotionTrait, 0.18f, 1.85f);
		Ability(A::Flight, LOCTEXT("Fly", "Powered flight"), TEXT("Membrane"), 2, Genome->LocomotionTrait, 0.35f, 1.12f);
		Ability(A::NightVision, LOCTEXT("Night", "Night vision"), TEXT("Sensors"), 1, Genome->PerceptionTrait, 0.52f, 10.f);
		Ability(A::Shell, LOCTEXT("ShellAbility", "Armoured shell"), TEXT("Shell"), 1, Genome->ArmourTrait, 0.25f, 10.f);
		// Body plan: a long body undulating without legs swims and slips into burrows without fins or claws.
		Ability(A::Swimming, LOCTEXT("SwimUndulating", "Swimming by undulation"), NAME_None, 0, NAME_None, 0.f, 1.85f);
		Config->Adaptations.Last().MinUndulation = 0.55f;
		Ability(A::Digging, LOCTEXT("BurrowUndulating", "Burrowing by undulation"), NAME_None, 0, NAME_None, 0.f, 1.3f);
		Config->Adaptations.Last().MinUndulation = 0.6f;

		const TArray<FLinearColor> Aquatic = { FLinearColor(0.01f,0.04f,0.12f), FLinearColor(0.08f,0.8f,0.65f) };
		const auto Warm = CellDriver(EEvoCellQuantity::Temperature, -3.f, 14.f, 32.f, 45.f);
		Produced(Food(TEXT("Algae"), LOCTEXT("Algae", "Algae"), LOCTEXT("SeaFood", "Sunlit algae feed swimmers."),
			EEvoFoodSource::Produced, L::Water, 3.2f, TEXT("Algivory"), 0.f, 0.3f),
			22.f, 0.022f, {Warm}, Aquatic, LOCTEXT("AlgaeMap", "Algae · turquoise marks rich waters"));
		Produced(Food(TEXT("Kelp"), LOCTEXT("Kelp", "Kelp"), LOCTEXT("KelpDesc", "Kelp beds thrive on shallow seabeds."),
			EEvoFoodSource::Produced, L::Seabed, 4.f, TEXT("Algivory"), 0.f, 0.3f),
			28.f, 0.012f, {Warm, CellDriver(EEvoCellQuantity::Altitude,-0.48f,-0.12f)}, Aquatic, LOCTEXT("KelpMap", "Kelp · turquoise marks rich seabeds"));
		Produced(Food(TEXT("Tubers"), LOCTEXT("Tubers", "Tubers"), LOCTEXT("TuberDesc", "Thorny plants store starch underground in fertile soils."),
			EEvoFoodSource::Produced, L::Burrow, 2.4f, TEXT("TuberDigestion"), 0.f, 0.4f),
			26.f, 0.012f, {Warm, CellDriver(EEvoCellQuantity::Fertility,0.24f,0.65f)},
			{FLinearColor(0.10f,0.05f,0.02f),FLinearColor(0.98f,0.60f,0.25f)}, LOCTEXT("TuberMap", "Tubers · fertile soil in gold"));
		Insects->Layer = L::Understory;
		UEvoFoodResource* Swarm = Food(TEXT("Swarm"), LOCTEXT("Swarm", "Flying insects"), LOCTEXT("SwarmDesc", "Insects swarm over warm wetlands."),
			EEvoFoodSource::Produced, L::Air, 3.f, TEXT("InsectDigestion"), 0.f, 0.25f);
		Swarm->bPlantFood = false;
		Swarm->Capacity = 11.f;
		Swarm->GrowthRate = 0.015f;
		Swarm->Drivers = {Warm, CellDriver(EEvoCellQuantity::Humidity, 0.35f, 0.75f)};

		// Reach of the body plan: food on the ground needs the mouth down there, leaves a head up high.
		for (UEvoFoodResource* Resource : Config->FoodResources)
		{
			if (Resource->Id == TEXT("Leaves")) { Resource->HighReach = 0.6f; }
			else if (Resource->Id == TEXT("Seeds")) { Resource->GroundReach = 0.7f; }
			else if (Resource->Id == TEXT("Insects")) { Resource->GroundReach = 0.4f; }
		}

		// Colour of the bites drawn when an animal eats each food.
		const TMap<FName, FLinearColor> BiteColors = {
			{ TEXT("Grass"), FLinearColor(0.35f, 0.60f, 0.18f) }, { TEXT("Fruit"), FLinearColor(0.88f, 0.25f, 0.10f) },
			{ TEXT("Carcass"), FLinearColor(0.55f, 0.16f, 0.12f) }, { TEXT("Leaves"), FLinearColor(0.25f, 0.50f, 0.15f) },
			{ TEXT("Insects"), FLinearColor(0.25f, 0.20f, 0.10f) }, { TEXT("Seeds"), FLinearColor(0.90f, 0.70f, 0.25f) },
			{ TEXT("Algae"), FLinearColor(0.15f, 0.55f, 0.35f) }, { TEXT("Kelp"), FLinearColor(0.12f, 0.35f, 0.15f) },
			{ TEXT("Tubers"), FLinearColor(0.60f, 0.45f, 0.25f) }, { TEXT("Swarm"), FLinearColor(0.30f, 0.28f, 0.20f) } };
		for (UEvoFoodResource* Resource : Config->FoodResources)
		{
			if (const FLinearColor* Color = Resource ? BiteColors.Find(Resource->Id) : nullptr) { Resource->DisplayColor = *Color; }
		}
		Config->Archetypes = { Herbivore, Carnivore };
		Config->Gliding = Glide;
		SaveAsset(Config);
	}
	if (UEvoBiomeSet* Biomes = NewAsset<UEvoBiomeSet>(TEXT("/Game/Data/DA_Biomes"), bCreated); bCreated)
	{
		SaveAsset(Biomes);
	}

	// ---------------------------------------------------------------- Flora
	UEvoFloraSet* Flora = NewAsset<UEvoFloraSet>(TEXT("/Game/Data/DA_Flora"), bCreated);
	if (bCreated)
	{
		UMaterialInterface* Vegetation = Material(TEXT("M_Vegetation"));
		// Two sided, lit from above: blades, fronds and petals.
		UMaterialInterface* GrassMaterial = Material(TEXT("M_Grass"));
		enum : int32 { Ocean, Coast, Plain, Forest, Desert, Tundra, Ice, Mountain };
		// Generated variants of a model (SM_<Name>_1, _2...: DA_FloraRecipes), picked per slot.
		auto Variants = [this](const TCHAR* MeshName)
		{
			TArray<TObjectPtr<UStaticMesh>> Out;
			for (int32 K = 1; K < 16; ++K)
			{
				const FString Path = FString::Printf(TEXT("/Game/Meshes/%s_%d"), MeshName, K);
				if (!AssetExists(Path))
				{
					break;
				}
				Out.Add(LoadAsset<UStaticMesh>(Path));
			}
			return Out;
		};
		auto Add = [&](const TCHAR* Name, const TCHAR* MeshName, UMaterialInterface* TypeMaterial, EEvoFloraLayer Layer, std::initializer_list<TPair<int32, float>> Weights,
			FVector2D Temperatures, float Size, EEvoFloraTint Tint) -> FEvoFloraType&
		{
			FEvoFloraType& Type = Flora->Types.AddDefaulted_GetRef();
			Type.Name = Name;
			Type.Mesh = Mesh(MeshName);
			Type.Variants = Variants(MeshName);
			Type.Material = TypeMaterial;
			Type.Layer = Layer;
			for (const TPair<int32, float>& W : Weights)
			{
				Type.BiomeWeights[W.Key] = W.Value;
			}
			Type.TemperatureRange = Temperatures;
			Type.Size = Size;
			Type.Tint = Tint;
			return Type;
		};
		using L = EEvoFloraLayer;
		// Trees: many (20 slots per cell: wooded cells read as a carpet of crowns) at the size canopy creatures need, varied
		// (models, widths, sizes), smaller where the cover is thin, tall in old forests.
		auto Tree = [&](const TCHAR* Name, const TCHAR* MeshName, std::initializer_list<TPair<int32, float>> Weights, FVector2D Temperatures, float Size) -> FEvoFloraType&
		{
			FEvoFloraType& Type = Add(Name, MeshName, Vegetation, L::Canopy, Weights, Temperatures, Size, EEvoFloraTint::Leaves);
			Type.Density = 1.6f;
			Type.SizeJitter = FVector2D(0.72f, 1.3f);
			Type.WidthJitter = FVector2D(0.85f, 1.2f);
			Type.SizeFromGrowth = 0.35f;
			return Type;
		};
		Tree(TEXT("PineTree"), TEXT("SM_TreePine"), { {Forest, 0.5f}, {Tundra, 0.4f}, {Mountain, 0.25f}, {Plain, 0.12f} }, FVector2D(-30.f, 16.f), 0.34f);
		Tree(TEXT("FirTree"), TEXT("SM_TreeFir"), { {Forest, 0.4f}, {Tundra, 0.4f}, {Mountain, 0.3f}, {Plain, 0.08f} }, FVector2D(-40.f, 8.f), 0.37f);
		Tree(TEXT("RoundTree"), TEXT("SM_TreeRound"), { {Forest, 0.6f}, {Plain, 0.2f}, {Coast, 0.1f} }, FVector2D(6.f, 34.f), 0.34f);
		Tree(TEXT("BroadTree"), TEXT("SM_TreeBroad"), { {Forest, 0.3f}, {Plain, 0.16f}, {Coast, 0.06f}, {Desert, 0.03f} }, FVector2D(10.f, 40.f), 0.34f);
		Tree(TEXT("BirchTree"), TEXT("SM_TreeBirch"), { {Forest, 0.3f}, {Tundra, 0.2f}, {Plain, 0.1f}, {Mountain, 0.08f} }, FVector2D(-20.f, 22.f), 0.36f);
		Tree(TEXT("PalmTree"), TEXT("SM_PalmTree"), { {Coast, 0.35f}, {Plain, 0.08f}, {Desert, 0.06f} }, FVector2D(22.f, 55.f), 0.4f).WidthJitter = FVector2D(0.95f, 1.1f);
		// Dead snags: a few in harsh lands, they do not follow the canopy.
		FEvoFloraType& DeadTree = Add(TEXT("DeadTree"), TEXT("SM_DeadTree"), Vegetation, L::Canopy, { {Tundra, 0.05f}, {Mountain, 0.04f}, {Desert, 0.03f}, {Plain, 0.015f} }, FVector2D(-60.f, 60.f), 0.3f, EEvoFloraTint::Leaves);
		DeadTree.bFollowsPlants = false;
		DeadTree.Density = 0.25f;
		DeadTree.TiltDegrees = 10.f;
		FEvoFloraType& Bush = Add(TEXT("Bush"), TEXT("SM_Bush"), Vegetation, L::Understory, { {Plain, 0.5f}, {Forest, 0.4f}, {Coast, 0.5f}, {Tundra, 0.35f}, {Desert, 0.1f}, {Mountain, 0.25f} }, FVector2D(-20.f, 42.f), 0.22f, EEvoFloraTint::Leaves);
		Bush.WidthJitter = FVector2D(0.85f, 1.3f);
		Bush.Density = 1.3f;
		FEvoFloraType& Fern = Add(TEXT("Fern"), TEXT("SM_Fern"), GrassMaterial, L::Understory, { {Forest, 0.45f}, {Coast, 0.08f}, {Plain, 0.04f} }, FVector2D(0.f, 36.f), 0.12f, EEvoFloraTint::Leaves);
		Fern.Density = 1.4f;
		Fern.bCastShadow = false;
		Fern.CullDistance = 7000.f;
		Fern.WidthJitter = FVector2D(0.85f, 1.2f);
		FEvoFloraType& Shrub = Add(TEXT("Shrub"), TEXT("SM_Shrub"), Vegetation, L::Understory, { {Desert, 0.35f}, {Plain, 0.2f}, {Tundra, 0.25f}, {Mountain, 0.25f}, {Coast, 0.08f} }, FVector2D(-35.f, 55.f), 0.15f, EEvoFloraTint::Leaves);
		Shrub.WidthJitter = FVector2D(0.8f, 1.3f);
		Shrub.Density = 1.2f;
		FEvoFloraType& Cactus = Add(TEXT("Cactus"), TEXT("SM_Cactus"), Vegetation, L::Understory, { {Desert, 0.45f}, {Plain, 0.04f} }, FVector2D(18.f, 60.f), 0.26f, EEvoFloraTint::Fixed);
		Cactus.FixedColor = FLinearColor(0.22f, 0.45f, 0.2f);
		Cactus.Density = 3.f;
		FEvoFloraType& Grass = Add(TEXT("Grass"), TEXT("SM_GrassTuft"), GrassMaterial, L::Ground, { {Plain, 1.f}, {Coast, 0.6f}, {Forest, 0.45f}, {Tundra, 0.7f}, {Mountain, 0.35f}, {Desert, 0.12f} }, FVector2D(-25.f, 48.f), 0.1f, EEvoFloraTint::Leaves);
		Grass.SizeJitter = FVector2D(0.6f, 1.35f);
		Grass.WidthJitter = FVector2D(0.8f, 1.3f);
		Grass.Density = 1.6f;
		Grass.bCastShadow = false;
		// Small plants of the cells only show up close: from orbit they would read as noise (the ground cover takes over below).
		Grass.CullDistance = 7000.f;
		Grass.Sink = 0.15f;
		Grass.TiltDegrees = 12.f;
		FEvoFloraType& DryGrass = Add(TEXT("DryGrass"), TEXT("SM_GrassTuft"), GrassMaterial, L::Ground, { {Desert, 0.4f}, {Plain, 0.4f}, {Tundra, 0.3f}, {Mountain, 0.25f}, {Coast, 0.15f} }, FVector2D(-40.f, 60.f), 0.1f, EEvoFloraTint::Fixed);
		DryGrass.FixedColor = FLinearColor(0.5f, 0.42f, 0.2f);
		DryGrass.bFollowsPlants = false;
		DryGrass.Density = 0.9f;
		DryGrass.CullDistance = 6000.f;
		DryGrass.bCastShadow = false;
		DryGrass.Sink = 0.15f;
		DryGrass.TiltDegrees = 14.f;
		FEvoFloraType& Pebbles = Add(TEXT("Pebbles"), TEXT("SM_Pebbles"), Vegetation, L::Ground, { {Desert, 0.25f}, {Plain, 0.12f}, {Mountain, 0.3f}, {Tundra, 0.2f}, {Coast, 0.15f}, {Ice, 0.15f} }, FVector2D(-100.f, 100.f), 0.07f, EEvoFloraTint::Ground);
		Pebbles.bFollowsPlants = false;
		Pebbles.SizeJitter = FVector2D(0.6f, 1.5f);
		Pebbles.TiltDegrees = 8.f;
		Pebbles.Sink = 0.2f;
		Pebbles.bCastShadow = false;
		Pebbles.CullDistance = 5000.f;
		FEvoFloraType& Flowers = Add(TEXT("Flowers"), TEXT("SM_Flower"), GrassMaterial, L::Ground, { {Plain, 0.3f}, {Forest, 0.08f}, {Coast, 0.1f}, {Tundra, 0.08f} }, FVector2D(2.f, 33.f), 0.085f, EEvoFloraTint::Flowers);
		Flowers.Density = 1.3f;
		Flowers.bCastShadow = false;
		Flowers.CullDistance = 6500.f;
		Flowers.Sink = 0.12f;
		FEvoFloraType& Mushrooms = Add(TEXT("Mushrooms"), TEXT("SM_Mushroom"), Vegetation, L::Ground, { {Forest, 0.22f} }, FVector2D(0.f, 28.f), 0.07f, EEvoFloraTint::Fixed);
		Mushrooms.FixedColor = FLinearColor(0.75f, 0.14f, 0.1f);
		Mushrooms.bCastShadow = false;
		Mushrooms.CullDistance = 4500.f;
		FEvoFloraType& Deadwood = Add(TEXT("Deadwood"), TEXT("SM_Deadwood"), Vegetation, L::Ground, { {Forest, 0.07f}, {Tundra, 0.03f} }, FVector2D(-40.f, 40.f), 0.035f, EEvoFloraTint::Leaves);
		Deadwood.bFollowsPlants = false;
		Deadwood.TiltDegrees = 4.f;
		Deadwood.Sink = 0.1f;
		Deadwood.CullDistance = 6000.f;
		FEvoFloraType& Reeds = Add(TEXT("Reeds"), TEXT("SM_Reed"), GrassMaterial, L::Ground, { {Coast, 0.45f} }, FVector2D(0.f, 40.f), 0.17f, EEvoFloraTint::Leaves);
		Reeds.bCastShadow = false;
		Reeds.CullDistance = 7000.f;
		FEvoFloraType& Rock = Add(TEXT("Rock"), TEXT("SM_Rock"), Vegetation, L::Rocks, { {Mountain, 0.9f}, {Desert, 0.45f}, {Tundra, 0.4f}, {Ice, 0.35f}, {Coast, 0.15f}, {Plain, 0.08f}, {Forest, 0.05f} }, FVector2D(-100.f, 100.f), 0.15f, EEvoFloraTint::Ground);
		Rock.bFollowsPlants = false;
		Rock.SizeJitter = FVector2D(0.5f, 1.7f);
		Rock.WidthJitter = FVector2D(0.8f, 1.3f);
		Rock.TiltDegrees = 12.f;
		Rock.Sink = 0.2f;
		// Kelp beds follow the kelp stock of the seabeds: grazed fronds shrink and pale, then grow back.
		FEvoFloraType& Kelp = Add(TEXT("Kelp"), TEXT("SM_Kelp"), GrassMaterial, L::Aquatic, { {Ocean, 1.f} }, FVector2D(-5.f, 45.f), 0.22f, EEvoFloraTint::Fixed);
		Kelp.FixedColor = FLinearColor(0.1f, 0.32f, 0.14f);
		Kelp.DepletedColor = FLinearColor(0.22f, 0.24f, 0.15f);
		Kelp.DepthRange = FVector2D(-0.5f, -0.1f);
		Kelp.FoodResource = TEXT("Kelp");
		Kelp.FoodDisplay = EEvoFoodDisplay::Ripeness;
		Kelp.OwnSlots = 3;
		Kelp.Density = 1.2f;
		Kelp.bCastShadow = false;
		// Bones where carcasses lie: scavengers gather there, then the soil gets the rest.
		FEvoFloraType& Remains = Add(TEXT("Remains"), TEXT("SM_Remains"), CreatureMaterial, L::Remains, { {Coast, 1.f}, {Plain, 1.f}, {Forest, 1.f}, {Desert, 1.f}, {Tundra, 1.f}, {Ice, 1.f}, {Mountain, 1.f} }, FVector2D(-100.f, 100.f), 0.07f, EEvoFloraTint::Fixed);
		Remains.FixedColor = FLinearColor(0.82f, 0.77f, 0.66f);
		Remains.FoodResource = TEXT("Carcass");
		Remains.MeshHeight = 34.f;
		Remains.TiltDegrees = 8.f;
		Remains.Sink = 0.1f;
		Remains.bCastShadow = false;
		FEvoFloraType& Coral = Add(TEXT("Coral"), TEXT("SM_Coral"), Vegetation, L::Aquatic, { {Ocean, 0.5f} }, FVector2D(16.f, 45.f), 0.14f, EEvoFloraTint::Flowers);
		Coral.DepthRange = FVector2D(-0.22f, -0.012f);
		Coral.bFollowsPlants = false;
		Coral.Density = 0.95f;
		Coral.bCastShadow = false;
		FEvoFloraType& SeaRock = Add(TEXT("SeaRock"), TEXT("SM_Rock"), Vegetation, L::Aquatic, { {Ocean, 0.2f} }, FVector2D(-100.f, 100.f), 0.16f, EEvoFloraTint::Fixed);
		SeaRock.FixedColor = FLinearColor(0.2f, 0.22f, 0.25f);
		SeaRock.DepthRange = FVector2D(-0.8f, -0.01f);
		SeaRock.bFollowsPlants = false;
		SeaRock.TiltDegrees = 25.f;
		SeaRock.Sink = 0.25f;
		SeaRock.bCastShadow = false;

		// Every food shows where it grows and how much is left (own slots in each cell, so foods never hide one another).
		const std::initializer_list<TPair<int32, float>> AllLand = { {Coast, 1.f}, {Plain, 1.f}, {Forest, 1.f}, {Desert, 1.f}, {Tundra, 1.f}, {Ice, 1.f}, {Mountain, 1.f} };
		auto FoodType = [&](const TCHAR* Name, const TCHAR* MeshName, std::initializer_list<TPair<int32, float>> Weights, float Size, FName Resource, EEvoFoodDisplay Display, int32 OwnSlots, EEvoFloraTint Tint) -> FEvoFloraType&
		{
			FEvoFloraType& Type = Add(Name, MeshName, Vegetation, L::Remains, Weights, FVector2D(-100.f, 100.f), Size, Tint);
			Type.FoodResource = Resource;
			Type.FoodDisplay = Display;
			Type.OwnSlots = OwnSlots;
			Type.bCastShadow = false;
			Type.CullDistance = 9000.f;
			return Type;
		};
		// Fruit hangs in the crowns: the bunches thin out as climbers eat them and come back as they ripen.
		FEvoFloraType& FruitType = FoodType(TEXT("Fruit"), TEXT("SM_Fruit"), AllLand, 0.045f, TEXT("Fruit"), EEvoFoodDisplay::Stock, 4, EEvoFloraTint::Fixed);
		FruitType.Anchor = EEvoFloraAnchor::TreeCrown;
		FruitType.AnchorSpread = 0.07f;
		FruitType.FixedColor = FLinearColor(0.88f, 0.22f, 0.10f);
		FruitType.Density = 1.3f;
		FruitType.TiltDegrees = 15.f;
		// Browse: low leafy branches under the trees, stripped to bare twigs by browsers.
		FEvoFloraType& Browse = FoodType(TEXT("Browse"), TEXT("SM_Browse"), AllLand, 0.12f, TEXT("Leaves"), EEvoFoodDisplay::Ripeness, 3, EEvoFloraTint::Leaves);
		Browse.DepletedColor = FLinearColor(0.30f, 0.21f, 0.12f);
		Browse.DepletedScale = 0.6f;
		Browse.Density = 1.1f;
		// Ears of grain on dry grasslands: golden when full, bare straw once seed eaters have passed.
		FEvoFloraType& Ears = FoodType(TEXT("GrainEars"), TEXT("SM_GrainEar"), AllLand, 0.11f, TEXT("Seeds"), EEvoFoodDisplay::Ripeness, 5, EEvoFloraTint::Fixed);
		Ears.Material = GrassMaterial;	// leaves and awns are single sided
		Ears.FixedColor = FLinearColor(0.95f, 0.70f, 0.18f);
		Ears.DepletedColor = FLinearColor(0.52f, 0.47f, 0.34f);
		Ears.DepletedScale = 0.75f;
		Ears.Density = 1.2f;
		Ears.TiltDegrees = 10.f;
		Ears.Sink = 0.12f;
		// Tuber plants on fertile soils: a spiky rosette over the starch that diggers take.
		FEvoFloraType& Tubers = FoodType(TEXT("TuberPlant"), TEXT("SM_TuberPlant"), AllLand, 0.1f, TEXT("Tubers"), EEvoFoodDisplay::Ripeness, 2, EEvoFloraTint::Fixed);
		Tubers.Material = GrassMaterial;
		Tubers.FixedColor = FLinearColor(0.10f, 0.36f, 0.15f);
		Tubers.DepletedColor = FLinearColor(0.36f, 0.30f, 0.16f);
		Tubers.Density = 1.2f;
		Tubers.Sink = 0.2f;
		// Algae mats float on warm seas and spread with their stock.
		FEvoFloraType& Algae = FoodType(TEXT("AlgaeMat"), TEXT("SM_AlgaeMat"), { {Ocean, 1.f} }, 0.011f, TEXT("Algae"), EEvoFoodDisplay::Stock, 3, EEvoFloraTint::Fixed);
		Algae.Anchor = EEvoFloraAnchor::WaterSurface;
		Algae.MeshHeight = 10.f;
		Algae.FixedColor = FLinearColor(0.06f, 0.30f, 0.17f);
		Algae.SizeJitter = FVector2D(0.6f, 1.5f);
		Algae.TiltDegrees = 0.f;
		Algae.Density = 1.2f;
		// Fungi sprout on remains while decomposers return them to the soil.
		FEvoFloraType& Fungi = FoodType(TEXT("Fungi"), TEXT("SM_Mushroom"), AllLand, 0.045f, TEXT("Carcass"), EEvoFoodDisplay::Stock, 1, EEvoFloraTint::Fixed);
		Fungi.FixedColor = FLinearColor(0.86f, 0.80f, 0.62f);
		Fungi.Density = 0.7f;
		// Seedlings where animals carried seeds: the forest spreads behind the fruit eaters.
		FEvoFloraType& Seedlings = FoodType(TEXT("Seedlings"), TEXT("SM_Sapling"), AllLand, 0.06f, NAME_None, EEvoFoodDisplay::Stock, 2, EEvoFloraTint::Leaves);
		Seedlings.Material = GrassMaterial;
		Seedlings.Signal = EEvoCellSignal::Seeding;
		Seedlings.Density = 1.f;
		Seedlings.TemperatureRange = FVector2D(-30.f, 50.f);

		// Animated specks: insects, swarms (over the sea too), flies on carcasses, embers of fires, sparkles of cosmic rays.
		UStaticMesh* Speck = Mesh(TEXT("SM_Speck"));
		UMaterialInterface* SpeckMaterial = Material(TEXT("M_Speck"));
		auto Particles = [&](const TCHAR* Name, EEvoCellSignal Signal, FName Resource, EEvoParticleStyle Style, float MinSignal, float Height, float HeightSpread, float Radius,
			float Speed, int32 PerCell, int32 MaxCells, float Size, FLinearColor Color, FLinearColor Second) -> FEvoCellParticles&
		{
			FEvoCellParticles& P = Flora->Particles.AddDefaulted_GetRef();
			P.Name = Name;
			P.Mesh = Speck;
			P.Material = SpeckMaterial;
			P.Signal = Signal;
			P.FoodResource = Resource;
			P.Style = Style;
			P.MinSignal = MinSignal;
			P.Height = Height;
			P.HeightSpread = HeightSpread;
			P.Radius = Radius;
			P.Speed = Speed;
			P.ParticlesPerCell = PerCell;
			P.MaxCells = MaxCells;
			P.Size = Size;
			P.Color = Color;
			P.SecondColor = Second;
			return P;
		};
		Particles(TEXT("UndergrowthInsects"), EEvoCellSignal::FoodStock, TEXT("Insects"), EEvoParticleStyle::Swarm, 0.3f, 0.02f, 0.035f, 0.26f, 2.4f, 10, 80, 0.009f,
			FLinearColor(0.07f, 0.06f, 0.04f), FLinearColor(0.40f, 0.30f, 0.10f));
		Particles(TEXT("FlyingSwarms"), EEvoCellSignal::FoodStock, TEXT("Swarm"), EEvoParticleStyle::Swarm, 0.35f, 0.16f, 0.09f, 0.3f, 0.9f, 16, 50, 0.012f,
			FLinearColor(0.30f, 0.28f, 0.20f), FLinearColor(0.16f, 0.15f, 0.11f));
		Particles(TEXT("CarrionFlies"), EEvoCellSignal::FoodStock, TEXT("Carcass"), EEvoParticleStyle::Swarm, 0.05f, 0.015f, 0.03f, 0.1f, 2.2f, 8, 40, 0.01f,
			FLinearColor(0.05f, 0.06f, 0.07f), FLinearColor(0.18f, 0.30f, 0.16f));
		FEvoCellParticles& Embers = Particles(TEXT("FireEmbers"), EEvoCellSignal::Fire, NAME_None, EEvoParticleStyle::Rise, 0.1f, 0.f, 0.45f, 0.35f, 0.5f, 16, 60, 0.035f,
			FLinearColor(1.f, 0.36f, 0.04f), FLinearColor(0.16f, 0.15f, 0.14f));
		Embers.FarSizeScale = 3.f;
		Embers.FarParticleShare = 0.6f;
		FEvoCellParticles& Sparkles = Particles(TEXT("CosmicSparkles"), EEvoCellSignal::Mutation, NAME_None, EEvoParticleStyle::Twinkle, 0.08f, 0.03f, 0.25f, 0.4f, 1.2f, 8, 80, 0.045f,
			FLinearColor(0.32f, 0.12f, 0.75f), FLinearColor(0.08f, 0.55f, 0.75f));
		Sparkles.FarSizeScale = 3.f;
		Flora->FlowerColors = { FLinearColor(0.95f, 0.82f, 0.2f), FLinearColor(0.95f, 0.35f, 0.45f), FLinearColor(0.55f, 0.4f, 0.95f), FLinearColor(0.97f, 0.97f, 0.94f), FLinearColor(0.95f, 0.5f, 0.15f), FLinearColor(0.3f, 0.6f, 0.95f) };

		// Ground cover near the camera: a meadow of blades where the grass is lush, dry tufts and stones where it is not,
		// clover and wild flowers among the grass, leaf litter and ferns under the trees.
		auto Cover = [&](const TCHAR* Name, std::initializer_list<const TCHAR*> MeshNames, UMaterialInterface* CoverMaterial, EEvoGroundCoverSource Source,
			std::initializer_list<TPair<int32, float>> Weights, float ItemsPerCell, float Size, EEvoFloraTint Tint) -> FEvoGroundCoverType&
		{
			FEvoGroundCoverType& Type = Flora->GroundCover.AddDefaulted_GetRef();
			Type.Name = Name;
			for (const TCHAR* MeshName : MeshNames)
			{
				Type.Meshes.Add(Mesh(MeshName));
				Type.Meshes.Append(Variants(MeshName));
			}
			Type.Material = CoverMaterial;
			Type.Source = Source;
			for (const TPair<int32, float>& W : Weights)
			{
				Type.BiomeWeights[W.Key] = W.Value;
			}
			Type.ItemsPerCell = ItemsPerCell;
			Type.Size = Size;
			Type.Tint = Tint;
			return Type;
		};
		FEvoGroundCoverType& Meadow = Cover(TEXT("MeadowGrass"), { TEXT("SM_GrassClump") }, GrassMaterial, EEvoGroundCoverSource::Grass,
			{ {Plain, 1.f}, {Coast, 0.8f}, {Forest, 0.55f}, {Tundra, 0.65f}, {Mountain, 0.45f}, {Desert, 0.12f} }, 1500.f, 0.035f, EEvoFloraTint::Leaves);
		Meadow.TemperatureRange = FVector2D(-22.f, 46.f);
		FEvoGroundCoverType& DryTufts = Cover(TEXT("DryTufts"), { TEXT("SM_DryClump") }, GrassMaterial, EEvoGroundCoverSource::Dryness,
			{ {Desert, 0.7f}, {Plain, 0.45f}, {Tundra, 0.5f}, {Mountain, 0.4f}, {Coast, 0.2f} }, 260.f, 0.03f, EEvoFloraTint::Fixed);
		DryTufts.FixedColor = FLinearColor(0.52f, 0.43f, 0.21f);
		FEvoGroundCoverType& Clover = Cover(TEXT("Clover"), { TEXT("SM_Clover") }, GrassMaterial, EEvoGroundCoverSource::Grass,
			{ {Plain, 0.5f}, {Forest, 0.35f}, {Coast, 0.3f}, {Tundra, 0.15f} }, 120.f, 0.05f, EEvoFloraTint::Leaves);
		Clover.GroundBrightness = 0.95f;
		Clover.TemperatureRange = FVector2D(-5.f, 36.f);
		FEvoGroundCoverType& Wildflowers = Cover(TEXT("Wildflowers"), { TEXT("SM_TinyFlowers") }, GrassMaterial, EEvoGroundCoverSource::Grass,
			{ {Plain, 0.6f}, {Coast, 0.3f}, {Tundra, 0.3f}, {Forest, 0.2f}, {Mountain, 0.2f} }, 110.f, 0.03f, EEvoFloraTint::Flowers);
		Wildflowers.TemperatureRange = FVector2D(2.f, 35.f);
		FEvoGroundCoverType& Litter = Cover(TEXT("LeafLitter"), { TEXT("SM_Litter") }, GrassMaterial, EEvoGroundCoverSource::Trees,
			{ {Forest, 1.f}, {Plain, 0.4f}, {Tundra, 0.4f}, {Coast, 0.3f} }, 220.f, 0.06f, EEvoFloraTint::Fixed);
		Litter.FixedColor = FLinearColor(0.42f, 0.24f, 0.08f);
		Litter.ColorVariation = 0.25f;
		Litter.TiltDegrees = 4.f;
		FEvoGroundCoverType& ForestFerns = Cover(TEXT("ForestFerns"), { TEXT("SM_Fern") }, GrassMaterial, EEvoGroundCoverSource::Trees,
			{ {Forest, 0.8f}, {Coast, 0.15f} }, 50.f, 0.05f, EEvoFloraTint::Leaves);
		ForestFerns.GroundBrightness = 1.05f;
		ForestFerns.TemperatureRange = FVector2D(0.f, 36.f);
		FEvoGroundCoverType& Stones = Cover(TEXT("Stones"), { TEXT("SM_Pebbles") }, Vegetation, EEvoGroundCoverSource::Always,
			{ {Desert, 0.8f}, {Mountain, 0.8f}, {Tundra, 0.6f}, {Coast, 0.4f}, {Plain, 0.25f}, {Ice, 0.3f}, {Forest, 0.15f} }, 90.f, 0.05f, EEvoFloraTint::Ground);
		Stones.TiltDegrees = 6.f;
		// Spray where the breakers meet the shore: translucent puffs at sea level, each bursting on its own beat (M_Spray).
		FEvoGroundCoverType& Spray = Cover(TEXT("ShoreSpray"), { TEXT("SM_SprayPuff") }, Material(TEXT("M_Spray")), EEvoGroundCoverSource::Shore,
			{ {Ocean, 1.f}, {Coast, 1.f}, {Plain, 1.f}, {Forest, 1.f}, {Desert, 1.f}, {Tundra, 1.f}, {Mountain, 1.f} }, 500.f, 0.022f, EEvoFloraTint::Fixed);
		Spray.FixedColor = FLinearColor(0.95f, 0.98f, 0.97f);
		Spray.ColorVariation = 0.05f;
		Spray.SizeJitter = FVector2D(0.6f, 1.4f);
		Spray.TiltDegrees = 10.f;
		Spray.TemperatureRange = FVector2D(-4.f, 100.f);
		SaveAsset(Flora);
	}

	// ---------------------------------------------------------------- Powers
	struct FPowerSpec
	{
		const TCHAR* Asset; FText Name; FText Description; const TCHAR* Icon; const TCHAR* EffectBP; FLinearColor Color;
		float Radius; float Cost; bool bContinuous; float Repeat; bool bConfirm; bool bUndoable; float Delay;
		TFunction<void(UEvoPowerDefinition*)> Actions;
	};
	auto Act = [](UEvoPowerDefinition* Power, auto* Action) { Power->Actions.Add(Action); return Action; };
	const FPowerSpec Specs[] =
	{
		{ TEXT("DA_Power_Water"), LOCTEXT("PowerWater", "Water"), LOCTEXT("PowerWaterDesc", "Digs the ground below sea level: creates seas and lakes, and brings moisture around them."),
			TEXT("T_Icon_Water"), TEXT("BP_FX_Water"), FLinearColor(0.25f, 0.62f, 1.f), 2.f, 4.f, true, 0.16f, false, true, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_ModifyAltitude>(P))->Delta = -0.11f; } },
		{ TEXT("DA_Power_Raise"), LOCTEXT("PowerRaise", "Land"), LOCTEXT("PowerRaiseDesc", "Raises the ground: new land, hills and cold mountains with thin air. Undo with Ctrl+Z for 10 seconds."),
			TEXT("T_Icon_Raise"), TEXT("BP_FX_Terrain"), FLinearColor(0.92f, 0.65f, 0.38f), 2.f, 3.f, true, 0.16f, false, true, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_ModifyAltitude>(P))->Delta = 0.1f; } },
		{ TEXT("DA_Power_Cool"), LOCTEXT("PowerCool", "Cool"), LOCTEXT("PowerCoolDesc", "Lowers the target temperature of a zone; the real temperature follows slowly."),
			TEXT("T_Icon_Cold"), TEXT("BP_FX_Cold"), FLinearColor(0.62f, 0.9f, 1.f), 3.f, 3.f, true, 0.25f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_ModifyTemperature>(P))->DeltaCelsius = -2.5f; } },
		{ TEXT("DA_Power_Heat"), LOCTEXT("PowerHeat", "Warm"), LOCTEXT("PowerHeatDesc", "Raises the target temperature of a zone; the real temperature follows slowly."),
			TEXT("T_Icon_Heat"), TEXT("BP_FX_Heat"), FLinearColor(1.f, 0.55f, 0.22f), 3.f, 3.f, true, 0.25f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_ModifyTemperature>(P))->DeltaCelsius = 2.5f; } },
		{ TEXT("DA_Power_Rain"), LOCTEXT("PowerRain", "Rain"), LOCTEXT("PowerRainDesc", "Makes a zone wetter for a while: plants grow on dry land."),
			TEXT("T_Icon_Rain"), TEXT("BP_FX_Rain"), FLinearColor(0.45f, 0.72f, 0.95f), 3.f, 4.f, true, 0.3f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_ModifyHumidity>(P))->Delta = 0.18f; } },
		{ TEXT("DA_Power_Drought"), LOCTEXT("PowerDrought", "Drought"), LOCTEXT("PowerDroughtDesc", "Dries a zone out: plants thin out and only creatures able to store water stay comfortable."),
			TEXT("T_Icon_Drought"), TEXT("BP_FX_Drought"), FLinearColor(0.95f, 0.75f, 0.35f), 3.f, 4.f, true, 0.3f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P)
			{
				Act(P, NewObject<UEvoAction_ModifyHumidity>(P))->Delta = -0.2f;
				UEvoAction_AddPlants* Wither = Act(P, NewObject<UEvoAction_AddPlants>(P));
				Wither->CapacityFraction = 0.f;
				Wither->BurnFraction = 0.06f;
			} },
		{ TEXT("DA_Power_Seed"), LOCTEXT("PowerSeed", "Sow"), LOCTEXT("PowerSeedDesc", "Adds plants to a zone (they only last where the climate suits them)."),
			TEXT("T_Icon_Seed"), TEXT("BP_FX_Seed"), FLinearColor(0.48f, 0.92f, 0.42f), 2.f, 3.f, true, 0.25f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_AddPlants>(P))->CapacityFraction = 0.3f; Act(P, NewObject<UEvoAction_ModifyFertility>(P))->Delta = 0.05f; } },
		{ TEXT("DA_Power_Life"), LOCTEXT("PowerLife", "Herbivores"), LOCTEXT("PowerLifeDesc", "Places a group of a brand new herbivore species."),
			TEXT("T_Icon_Life"), TEXT("BP_FX_Life"), FLinearColor(1.f, 0.82f, 0.4f), 1.5f, 25.f, false, 0.2f, false, false, 0.f,
			[Act, Herbivore](UEvoPowerDefinition* P) { UEvoAction_IntroduceSpecies* A = Act(P, NewObject<UEvoAction_IntroduceSpecies>(P)); A->Archetype = Herbivore; A->Count = 12; } },
		{ TEXT("DA_Power_Predators"), LOCTEXT("PowerPredators", "Predators"), LOCTEXT("PowerPredatorsDesc", "Releases a pack of carnivores. Their prey will evolve speed, vision and horns... or vanish."),
			TEXT("T_Icon_Predator"), TEXT("BP_FX_Predator"), FLinearColor(0.95f, 0.35f, 0.3f), 1.5f, 30.f, false, 0.2f, false, false, 0.f,
			[Act, Carnivore](UEvoPowerDefinition* P) { UEvoAction_IntroduceSpecies* A = Act(P, NewObject<UEvoAction_IntroduceSpecies>(P)); A->Archetype = Carnivore; A->Count = 6; } },
		{ TEXT("DA_Power_Mutation"), LOCTEXT("PowerMutation", "Cosmic rays"), LOCTEXT("PowerMutationDesc", "Bathes a zone in radiation: births there mutate much more for a minute. Faster evolution, for better or worse."),
			TEXT("T_Icon_Mutation"), TEXT("BP_FX_Mutation"), FLinearColor(0.72f, 0.45f, 1.f), 3.f, 12.f, false, 0.2f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_MutationBoost>(P))->Boost = 2.5f; } },
		{ TEXT("DA_Power_Epidemic"), LOCTEXT("PowerEpidemic", "Epidemic"), LOCTEXT("PowerEpidemicDesc", "Spreads a disease: deadlier in crowded herds and in genetically uniform species."),
			TEXT("T_Icon_Epidemic"), TEXT("BP_FX_Epidemic"), FLinearColor(0.6f, 0.9f, 0.3f), 3.f, 15.f, false, 0.2f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P)
			{
				Act(P, NewObject<UEvoAction_Epidemic>(P))->Severity = 0.55f;
				UEvoAction_JournalEntry* Entry = Act(P, NewObject<UEvoAction_JournalEntry>(P));
				Entry->Message = LOCTEXT("EpidemicJournal", "An epidemic breaks out: {0} creatures die. Diverse species resist better.");
				Entry->Category = EEvoJournalCategory::Power;
			} },
		{ TEXT("DA_Power_Volcano"), LOCTEXT("PowerVolcano", "Volcano"), LOCTEXT("PowerVolcanoDesc", "Raises a volcano: burning lava around the crater, then very fertile ashes. Click twice to confirm."),
			TEXT("T_Icon_Volcano"), TEXT("BP_FX_Volcano"), FLinearColor(1.f, 0.45f, 0.1f), 2.5f, 35.f, false, 0.2f, true, false, 0.f,
			[Act](UEvoPowerDefinition* P)
			{
				UEvoAction_ModifyAltitude* Cone = Act(P, NewObject<UEvoAction_ModifyAltitude>(P));
				Cone->Delta = 0.42f;
				Cone->WeightExponent = 2.5f;
				UEvoAction_ModifyTemperature* Lava = Act(P, NewObject<UEvoAction_ModifyTemperature>(P));
				Lava->DeltaCelsius = 35.f;
				Lava->bTransient = true;
				UEvoAction_AddPlants* Fire = Act(P, NewObject<UEvoAction_AddPlants>(P));
				Fire->CapacityFraction = 0.f;
				Fire->BurnFraction = 0.95f;
				Fire->MinWeight = 0.3f;
				Act(P, NewObject<UEvoAction_ModifyFertility>(P))->Delta = 0.6f;
				UEvoAction_Cull* Victims = Act(P, NewObject<UEvoAction_Cull>(P));
				Victims->Fraction = 0.95f;
				Victims->MinWeight = 0.45f;
				UEvoAction_JournalEntry* Entry = Act(P, NewObject<UEvoAction_JournalEntry>(P));
				Entry->Message = LOCTEXT("VolcanoJournal", "A volcano erupts: {0} creatures perish. Its ashes will make the richest soil of the planet.");
			} },
		{ TEXT("DA_Power_Meteor"), LOCTEXT("PowerMeteor", "Meteor"), LOCTEXT("PowerMeteorDesc", "Partial extinction: a crater, fire, then fertile ashes and new niches. Click twice to confirm."),
			TEXT("T_Icon_Meteor"), TEXT("BP_FX_Meteor"), FLinearColor(1.f, 0.35f, 0.15f), 3.f, 40.f, false, 0.2f, true, false, 1.6f,
			[Act](UEvoPowerDefinition* P)
			{
				Act(P, NewObject<UEvoAction_Impact>(P))->CraterDepth = 0.45f;
				UEvoAction_JournalEntry* Entry = Act(P, NewObject<UEvoAction_JournalEntry>(P));
				Entry->Message = LOCTEXT("MeteorJournal", "A meteor strikes the planet: {0} creatures perish, the ashes will feed new plants.");
			} },
		{ TEXT("DA_Power_Dark"), LOCTEXT("Dark", "Eclipse"), LOCTEXT("DarkDesc", "Night for 3 minutes. Animals without night vision see less far."),
			TEXT("T_Icon_Dark"), TEXT("BP_FX_Mutation"), FLinearColor(0.55f, 0.4f, 1.f), 4.f, 8.f, false, 0.2f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_ExperimentZone>(P))->bDarkness = true; } },
		{ TEXT("DA_Power_Sanctuary"), LOCTEXT("Sanctuary", "Sanctuary"), LOCTEXT("SanctuaryDesc", "Protect prey from capture for 3 minutes. Hunters may go hungry."),
			TEXT("T_Icon_Sanctuary"), TEXT("BP_FX_Life"), FLinearColor(0.3f, 1.f, 0.72f), 3.f, 15.f, false, 0.2f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_ExperimentZone>(P))->HuntingFactor = 0.f; } },
		{ TEXT("DA_Power_Ice"), LOCTEXT("Ice", "Glaciation"), LOCTEXT("IceDesc", "Cool a region for 5 minutes, down to 18 °C below its usual target at the centre."),
			TEXT("T_Icon_Ice"), TEXT("BP_FX_Cold"), FLinearColor(0.4f, 0.78f, 1.f), 6.f, 18.f, false, 0.2f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { auto* Z = Act(P, NewObject<UEvoAction_ExperimentZone>(P)); Z->TemperatureOffset = -18.f; Z->Duration = 300.f; } },
		{ TEXT("DA_Power_Forest"), LOCTEXT("Dense", "Dense forest"), LOCTEXT("DenseDesc", "Grow trees. Canopy fruit follows, grass loses light and the climate determines how long the forest lasts."),
			TEXT("T_Icon_Forest"), TEXT("BP_FX_Seed"), FLinearColor(0.35f, 0.92f, 0.4f), 3.f, 10.f, false, 0.2f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_GrowTrees>(P))->Amount = 0.95f; } },
		{ TEXT("DA_Power_Lab"), LOCTEXT("Lab", "Experimental zone"), LOCTEXT("LabDesc", "Click the settings to change them, then choose a site. Effects fade towards the edge. Animals move freely."),
			TEXT("T_Icon_Lab"), TEXT("BP_FX_Water"), FLinearColor(0.2f, 0.86f, 0.85f), 4.f, 12.f, false, 0.2f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { auto* Z = Act(P, NewObject<UEvoAction_ExperimentZone>(P)); Z->bAdjustable = true; Z->HumidityOffset = 0.3f; } },
		{ TEXT("DA_Power_Bless"), LOCTEXT("Bless", "Blessing"), LOCTEXT("BlessDesc", "For 4 minutes, favour reproduction above the average of the chosen trait in the most common lineage here. No targeted mutation."),
			TEXT("T_Icon_Bless"), TEXT("BP_FX_Life"), FLinearColor(1.f, 0.8f, 0.27f), 1.5f, 20.f, false, 0.2f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_Blessing>(P))->Gene = TEXT("Speed"); } },
		{ TEXT("DA_Power_Pair"), LOCTEXT("Pair", "Twin colonies"), LOCTEXT("PairDesc", "Click two shores to settle the inspected species with identical starting genomes. Replaces the previous comparison."),
			TEXT("T_Icon_Pair"), TEXT("BP_FX_Life"), FLinearColor(0.45f, 0.84f, 1.f), 0.f, 24.f, false, 0.2f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_PairedRelease>(P)); } },
	};

	TArray<UEvoPowerDefinition*> Powers;
	for (const FPowerSpec& Spec : Specs)
	{
		UEvoPowerDefinition* Power = NewAsset<UEvoPowerDefinition>(FString(TEXT("/Game/Data/Powers/")) + Spec.Asset, bCreated);
		if (bCreated)
		{
			Power->DisplayName = Spec.Name;
			Power->Description = Spec.Description;
			Power->Icon = LoadAsset<UTexture2D>(FString(TEXT("/Game/UI/Icons/")) + Spec.Icon);
			Power->EffectClass = LoadBlueprintClass(FString(TEXT("/Game/VFX/")) + Spec.EffectBP);
			Power->Color = Spec.Color;
			Power->RadiusCells = Spec.Radius;
			Power->Cost = Spec.Cost;
			Power->bContinuous = Spec.bContinuous;
			Power->RepeatInterval = Spec.Repeat;
			Power->bRequiresConfirmation = Spec.bConfirm;
			Power->bUndoable = Spec.bUndoable;
			Power->ImpactDelay = Spec.Delay;
			Spec.Actions(Power);
			SaveAsset(Power);
		}
		Powers.Add(Power);
	}

	// ---------------------------------------------------------------- Levels
	UEvoLevelDefinition* Prototype = NewAsset<UEvoLevelDefinition>(TEXT("/Game/Data/Levels/DA_Level_Prototype"), bCreated);
	if (bCreated)
	{
		Prototype->Title = LOCTEXT("ProtoTitle", "First breath");
		Prototype->Description = LOCTEXT("ProtoDesc", "An arid planet with a single sea and one herbivore species. Make life thrive, then help it face the cold.");
		Prototype->Seed = 64352; // Phase 4 reference coast, viable with or without the predator introduction.
		Prototype->Planet.GridSubdivisions = 16;
		Prototype->Planet.OceanCoverage = 0.3f;
		Prototype->Planet.NoiseFrequency = 1.25f;
		Prototype->Planet.RidgeStrength = 0.4f;
		Prototype->Planet.LandExponent = 1.5f;
		Prototype->Planet.InitialPlantFraction = 0.5f;
		Prototype->Planet.HumidityScale = 0.8f;

		FEvoSpeciesSpawn& Founders = Prototype->InitialSpecies.AddDefaulted_GetRef();
		Founders.Archetype = Herbivore;
		Founders.Genome = Genome->MakeGenome({ {TEXT("Size"), 0.4f}, {TEXT("Speed"), 0.4f}, {TEXT("Vision"), 0.35f}, {TEXT("ColdTolerance"), 0.22f}, {TEXT("HeatTolerance"), 0.3f},
			{TEXT("Metabolism"), 0.5f}, {TEXT("DroughtTolerance"), 0.22f}, {TEXT("LungCapacity"), 0.15f}, {TEXT("Fertility"), 0.25f}, {TEXT("Defense"), 0.1f} }, 2, 0.93f);
		Founders.Count = 22;
		Founders.SpreadRadius = 2.5f;

		UEvoObjective_Population* Population = NewObject<UEvoObjective_Population>(Prototype);
		Population->TargetPopulation = 300;
		Population->Description = LOCTEXT("ObjPopulation", "Reach 300 creatures in one species");
		Population->EnergyReward = 30.f;
		Prototype->Objectives.Add(Population);

		UEvoObjective_TemperatureTolerance* Cold = NewObject<UEvoObjective_TemperatureTolerance>(Prototype);
		Cold->TargetTemperature = -10.f;
		Cold->RequiredIndividuals = 10;
		Cold->bRequireExposure = true;
		Cold->RequiredNatives = 3;
		Cold->Description = LOCTEXT("ColdNatives", "Raise a generation at −10 °C or colder");
		Cold->EnergyReward = 40.f;
		Cold->ClimateDriftPerMinute = -1.6f;
		Cold->MaxClimateDrift = 14.f;
		Prototype->Objectives.Add(Cold);

		auto Challenge = [Prototype](UEvoObjective* Goal, FText Text)
		{
			Goal->Description = Text;
			Goal->EnergyReward = 10.f;
			Prototype->SecondaryObjectives.Add(Goal);
		};
		Challenge(NewObject<UEvoObjective_SurviveCold>(Prototype), LOCTEXT("SurviveIce", "10 in a cold zone after 2 min"));
		Challenge(NewObject<UEvoObjective_Predators>(Prototype), LOCTEXT("HuntTogether", "Two hunting species of 4+"));
		Challenge(NewObject<UEvoObjective_LayerResidents>(Prototype), LOCTEXT("Arboreal", "15 of one species in the canopy"));
		Challenge(NewObject<UEvoObjective_Biomes>(Prototype), LOCTEXT("Expand", "Settle three biomes"));
		Challenge(NewObject<UEvoObjective_NaturalSpeciation>(Prototype), LOCTEXT("Natural", "Speciation without a blessing"));
		Challenge(NewObject<UEvoObjective_Generations>(Prototype), LOCTEXT("Century", "Reach generation 100"));

		for (UEvoPowerDefinition* Power : Powers)
		{
			Prototype->Powers.Add(Power);
		}
		Prototype->StartingEnergy = 60.f;
		Prototype->MaxEnergy = 100.f;
		Prototype->EnergyRegenPerSecond = 0.8f;

		auto AddHint = [Prototype](const FText& Text, float Delay, int32 ObjectiveIndex, float Duration)
		{
			FEvoTutorialHint& Hint = Prototype->Hints.AddDefaulted_GetRef();
			Hint.Text = Text;
			Hint.Delay = Delay;
			Hint.ObjectiveIndex = ObjectiveIndex;
			Hint.Duration = Duration;
		};
		AddHint(LOCTEXT("Hint1", "Welcome, gardener god. Right-drag to turn the planet, scroll to zoom in on your first creatures."), 2.f, 0, 10.f);
		AddHint(LOCTEXT("Hint2", "Life needs water: press 1 and hold the left button on dry land to dig a lake. The shores turn green."), 14.f, 0, 13.f);
		AddHint(LOCTEXT("Hint3", "Press 7 to sow plants, 5 to bring rain, and speed up time with the x10 button."), 32.f, 0, 12.f);
		AddHint(LOCTEXT("HintMaps", "The maps (bottom right) show temperature, humidity, altitude... each one is a pressure your creatures must adapt to."), 60.f, 0, 12.f);
		AddHint(LOCTEXT("HintPredators", "Feeling bold? Release predators (9): the herds will evolve speed, vision and horns. Cosmic rays (0) speed up mutations."), 95.f, 0, 14.f);
		AddHint(LOCTEXT("Hint4", "The great cold is coming: the whole planet cools down. Cool the zones where your creatures live (3) to speed up the selection of thick fur, or warm a refuge (4) if they suffer too much."), 3.f, 1, 16.f);
		AddHint(LOCTEXT("ColdTip", "Check the actual temperature on the map. Young must be born in the cold after this challenge begins and reach adulthood there."), 30.f, 1, 14.f);
		AddHint(LOCTEXT("LabTip", "Try Twin colonies in the Lab. Water one shore and compare the groups in the species inspector."), 46.f, 0, 12.f);
		SaveAsset(Prototype);
	}

	UEvoLevelDefinition* Background = NewAsset<UEvoLevelDefinition>(TEXT("/Game/Data/Levels/DA_Level_MenuBackground"), bCreated);
	if (bCreated)
	{
		Background->Title = LOCTEXT("MenuTitle", "Main menu planet");
		Background->Seed = 77;
		Background->Planet.OceanCoverage = 0.42f;
		Background->Planet.InitialPlantFraction = 0.85f;
		Background->Planet.HumidityScale = 1.1f;
		Background->bUseDivineEnergy = false;
		Background->bIsBackgroundLevel = true;
		const float Hues[3] = { 0.93f, 0.55f, 0.18f };
		for (int32 Index = 0; Index < 3; ++Index)
		{
			FEvoSpeciesSpawn& Spawn = Background->InitialSpecies.AddDefaulted_GetRef();
			Spawn.Archetype = Herbivore;
			Spawn.Genome = Genome->MakeGenome({ {TEXT("Size"), FMath::Frac(Hues[Index] * 3.f)}, {TEXT("Speed"), 0.5f}, {TEXT("Vision"), 0.4f}, {TEXT("ColdTolerance"), 0.3f},
				{TEXT("HeatTolerance"), 0.3f + Index * 0.2f}, {TEXT("DroughtTolerance"), Index == 2 ? 0.7f : 0.2f}, {TEXT("Defense"), Index == 1 ? 0.7f : 0.1f} }, Index == 1 ? 2 : 3, Hues[Index]);
			Spawn.Count = 30;
		}
		FEvoSpeciesSpawn& Hunters = Background->InitialSpecies.AddDefaulted_GetRef();
		Hunters.Archetype = Carnivore;
		Hunters.Genome = Genome->MakeGenome(Carnivore->FounderGenes, 2, 0.06f);
		Hunters.Count = 6;
		SaveAsset(Background);
	}

	// Creature pieces and gaits made in Blender, set again on the visual sets (which may just have been regenerated).
	if (!ShouldBuild(TEXT("Creatures")))
	{
		BuildCreatureArt(false);
	}
}

#undef LOCTEXT_NAMESPACE
