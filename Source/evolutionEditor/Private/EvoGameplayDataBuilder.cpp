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
#include "Ecology/EvoLandFeature.h"
#include "Research/EvoResearchTree.h"
#include "Narrative/EvoChronicleDefinition.h"
#include "Simulation/EvoSimulationTypes.h"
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

		// Foods that only grow where the player plants them (phase 6B2): nobody digests them at first.
		Define(TEXT("Lichenivory"), LOCTEXT("GeneLichen", "Lichen scraping"), LOCTEXT("GeneLichenDesc", "A broad scraping jaw takes the lichens of cold rocks, food of the lands where little else grows; beyond 15 % grass is digested worse."), FLinearColor(0.72f, 0.82f, 0.62f), 0.f, 0.06f, 0.05f);
		Define(TEXT("Fungivory"), LOCTEXT("GeneFungi", "Mushroom eating"), LOCTEXT("GeneFungiDesc", "Barbels find mushrooms in the shade and the liver stands their toxins; beyond 15 % grass is digested worse."), FLinearColor(0.80f, 0.42f, 0.36f), 0.f, 0.06f, 0.06f);
		Define(TEXT("Succulence"), LOCTEXT("GeneSucculence", "Cactus eating"), LOCTEXT("GeneSucculenceDesc", "Leathery lips chew thorny, juicy plants of the deserts; beyond 15 % grass is digested worse."), FLinearColor(0.40f, 0.72f, 0.42f), 0.f, 0.06f, 0.05f);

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
		// Planted foods: nothing below a minimum of the gene, so nobody eats them by chance on the first day.
		auto Specialist = [&](const TCHAR* Id, const FText& Name, const FText& Text, const TCHAR* Gene)
		{
			FEvoTraitDefinition& Trait = Genome->Traits.AddDefaulted_GetRef();
			Trait.Id = Id;
			Trait.DisplayName = Name;
			Trait.Description = Text;
			Trait.Base = -0.2f;
			Trait.Terms = { GeneTerm(Gene, 1.4f) };
		};
		Specialist(TEXT("LichenDigestion"), LOCTEXT("TraitLichen", "Lichen digestion"), LOCTEXT("TraitLichenDesc", "Energy drawn from lichens: none until the scraping gene passes a minimum."), TEXT("Lichenivory"));
		Specialist(TEXT("MushroomDigestion"), LOCTEXT("TraitFungi", "Mushroom digestion"), LOCTEXT("TraitFungiDesc", "Energy drawn from mushrooms: none until the gene passes a minimum."), TEXT("Fungivory"));
		Specialist(TEXT("CactusDigestion"), LOCTEXT("TraitCactus", "Cactus digestion"), LOCTEXT("TraitCactusDesc", "Energy drawn from cacti: none until the gene passes a minimum."), TEXT("Succulence"));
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
			Grass->Terms.Add(GeneTerm(TEXT("Lichenivory"), -0.4f, 0.15f));
			Grass->Terms.Add(GeneTerm(TEXT("Fungivory"), -0.45f, 0.15f));
			Grass->Terms.Add(GeneTerm(TEXT("Succulence"), -0.4f, 0.15f));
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
		// Genes and traits added by version (phase 7E-2 and later), the same an older asset gets on load.
		Genome->UpgradeDefaults();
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

		// Planted foods: a pale scraping jaw (lichens), barbels (mushrooms), leathery lips (cacti).
		auto DietOrgan = [&](const TCHAR* Name, const TCHAR* Gene, const TCHAR* MeshName, EEvoPartLayout Layout, FVector Offset, FVector Axis, FVector Size, FVector Extent, FLinearColor Color, FVector Grown)
		{
			FEvoCreaturePart& Part = AddPart(S, Name, TEXT("Head"), MeshName, CreatureMaterial, Layout, Offset, Axis, Size, Extent);
			Part.VisibilityGene = Gene;
			Part.VisibilityThreshold = 0.15f;
			Part.GeneScale = { Driver(Gene, FVector(0.8f), Grown) };
			Part.ColorMode = EEvoPartColor::Fixed;
			Part.FixedColor = Color;
		};
		DietOrgan(TEXT("Scraper"), TEXT("Lichenivory"), TEXT("SM_LowPolySphere"), EEvoPartLayout::Single, FVector(0.72f, 0.f, -0.42f), FVector::UpVector, FVector(0.34f, 0.44f, 0.1f), Sphere, FLinearColor(0.80f, 0.78f, 0.66f), FVector(1.4f, 1.5f, 1.2f));
		DietOrgan(TEXT("Barbels"), TEXT("Fungivory"), TEXT("SM_Cone"), EEvoPartLayout::MirroredPair, FVector(0.82f, 0.2f, -0.36f), FVector(0.55f, 0.35f, -1.f), FVector(0.05f, 0.05f, 0.34f), Cone, FLinearColor(0.70f, 0.30f, 0.26f), FVector(1.1f, 1.1f, 1.8f));
		DietOrgan(TEXT("Lips"), TEXT("Succulence"), TEXT("SM_LowPolySphere"), EEvoPartLayout::Single, FVector(0.9f, 0.f, -0.26f), FVector::UpVector, FVector(0.16f, 0.34f, 0.2f), Sphere, FLinearColor(0.20f, 0.30f, 0.16f), FVector(1.5f, 1.3f, 1.4f));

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
		// Rules of later versions (body graph...): the same code upgrades assets made before them when they load.
		Config->UpgradeRules();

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

		// Foods of the palette: absent until planted, then they live by the same rules as the others (phase 6B2).
		UEvoFoodResource* Lichen = Food(TEXT("Lichen"), LOCTEXT("Lichen", "Lichens"), LOCTEXT("LichenDesc", "Slow crust of cold lands and peaks, where grass gives up."),
			EEvoFoodSource::Produced, L::Ground, 1.7f, TEXT("LichenDigestion"), 0.f, 0.4f);
		Produced(Lichen, 24.f, 0.01f, { CellDriver(EEvoCellQuantity::Temperature, -38.f, -24.f, 3.f, 11.f) },
			{ FLinearColor(0.08f, 0.09f, 0.10f), FLinearColor(0.45f, 0.55f, 0.40f), FLinearColor(0.88f, 0.95f, 0.72f) },
			LOCTEXT("LichenMap", "Lichens: dark none  >  pale green plenty (planted on cold lands)"));
		UEvoFoodResource* Mushroom = Food(TEXT("Mushrooms"), LOCTEXT("Mushrooms", "Mushrooms"), LOCTEXT("MushroomsDesc", "Grow back fast in the damp shade of the woods, but few stomachs stand them."),
			EEvoFoodSource::Produced, L::Ground, 2.3f, TEXT("MushroomDigestion"), 0.f, 0.4f);
		Produced(Mushroom, 16.f, 0.03f, { CellDriver(EEvoCellQuantity::TreeCover, 0.2f, 0.55f), CellDriver(EEvoCellQuantity::Humidity, 0.3f, 0.55f) },
			{ FLinearColor(0.08f, 0.07f, 0.08f), FLinearColor(0.50f, 0.18f, 0.16f), FLinearColor(0.96f, 0.62f, 0.50f) },
			LOCTEXT("MushroomsMap", "Mushrooms: dark none  >  red plenty (planted in damp shade)"));
		UEvoFoodResource* Cacti = Food(TEXT("Cacti"), LOCTEXT("Cacti", "Juicy cacti"), LOCTEXT("CactiDesc", "Store water under thorns in hot, dry lands; slow to grow back."),
			EEvoFoodSource::Produced, L::Ground, 1.8f, TEXT("CactusDigestion"), 0.f, 0.4f);
		Produced(Cacti, 28.f, 0.009f, { CellDriver(EEvoCellQuantity::Temperature, 14.f, 22.f), CellDriver(EEvoCellQuantity::Humidity, -1.f, -1.f, 0.32f, 0.5f) },
			{ FLinearColor(0.10f, 0.08f, 0.05f), FLinearColor(0.25f, 0.45f, 0.20f), FLinearColor(0.62f, 0.95f, 0.45f) },
			LOCTEXT("CactiMap", "Juicy cacti: dark none  >  green plenty (planted on hot, dry lands)"));
		for (UEvoFoodResource* Resource : { Lichen, Mushroom, Cacti }) { Resource->bPlanted = true; }

		// Living features to plant: shelter, protection, resistance. Each takes some room from the grass.
		auto Feature = [Config](const TCHAR* Id, const FText& Name, const FText& Text, TArray<FEvoFoodDriver> Drivers, float Hunting, float Disease, float Stress, float Grass)
		{
			UEvoLandFeature* F = NewObject<UEvoLandFeature>(Config);
			F->Id = Id;
			F->DisplayName = Name;
			F->Description = Text;
			F->Drivers = MoveTemp(Drivers);
			F->HuntingFactor = Hunting;
			F->DiseaseFactor = Disease;
			F->StressFactor = Stress;
			F->GrassFactor = Grass;
			Config->LandFeatures.Add(F);
		};
		Feature(TEXT("Thicket"), LOCTEXT("Thicket", "Thickets"), LOCTEXT("ThicketDesc", "Thorny cover where prey vanish from their hunters."),
			{ CellDriver(EEvoCellQuantity::Temperature, -6.f, 6.f, 36.f, 46.f), CellDriver(EEvoCellQuantity::Humidity, 0.14f, 0.32f) }, 0.45f, 1.f, 0.9f, 0.7f);
		Feature(TEXT("HealingHerbs"), LOCTEXT("Herbs", "Healing herbs"), LOCTEXT("HerbsDesc", "Animals living among them catch fever and parasites less."),
			{ CellDriver(EEvoCellQuantity::Temperature, 2.f, 11.f, 30.f, 40.f), CellDriver(EEvoCellQuantity::Humidity, 0.22f, 0.42f) }, 1.f, 0.35f, 1.f, 0.85f);
		Feature(TEXT("DwarfWillows"), LOCTEXT("Willows", "Dwarf willows"), LOCTEXT("WillowsDesc", "Low shelter of cold lands: wind, frost and thin air are felt less."),
			{ CellDriver(EEvoCellQuantity::Temperature, -32.f, -20.f, 9.f, 17.f) }, 0.85f, 1.f, 0.55f, 0.75f);

		Feature(TEXT("Reef"), LOCTEXT("Reef", "Reefs"), LOCTEXT("ReefDesc", "Corals of warm shallows: swimmers hide there and fall ill less."),
			{ CellDriver(EEvoCellQuantity::Altitude, -0.5f, -0.3f, -0.02f, 0.f), CellDriver(EEvoCellQuantity::Temperature, 6.f, 15.f) }, 0.5f, 0.7f, 1.f, 1.f);
		Config->LandFeatures.Last()->bAquatic = true;

		// Reach of the body plan: food on the ground needs the mouth down there, leaves a head up high.
		for (UEvoFoodResource* Resource : Config->FoodResources)
		{
			if (Resource->Id == TEXT("Leaves")) { Resource->HighReach = 0.6f; }
			else if (Resource->Id == TEXT("Seeds")) { Resource->GroundReach = 0.7f; }
			else if (Resource->Id == TEXT("Insects")) { Resource->GroundReach = 0.4f; }
			// Hands (phase 7D): the same values the upgrade gives assets made before them.
			UEvoSimulationConfig::UpgradeFood(*Resource);
		}

		// Colour of the bites drawn when an animal eats each food.
		const TMap<FName, FLinearColor> BiteColors = {
			{ TEXT("Grass"), FLinearColor(0.35f, 0.60f, 0.18f) }, { TEXT("Fruit"), FLinearColor(0.88f, 0.25f, 0.10f) },
			{ TEXT("Carcass"), FLinearColor(0.55f, 0.16f, 0.12f) }, { TEXT("Leaves"), FLinearColor(0.25f, 0.50f, 0.15f) },
			{ TEXT("Insects"), FLinearColor(0.25f, 0.20f, 0.10f) }, { TEXT("Seeds"), FLinearColor(0.90f, 0.70f, 0.25f) },
			{ TEXT("Algae"), FLinearColor(0.15f, 0.55f, 0.35f) }, { TEXT("Kelp"), FLinearColor(0.12f, 0.35f, 0.15f) },
			{ TEXT("Lichen"), FLinearColor(0.66f, 0.72f, 0.52f) }, { TEXT("Mushrooms"), FLinearColor(0.75f, 0.25f, 0.20f) }, { TEXT("Cacti"), FLinearColor(0.30f, 0.60f, 0.28f) },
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
		// Planted foods and features: each shows where it was planted and how far it has spread.
		FEvoFloraType& LichenType = FoodType(TEXT("LichenCrust"), TEXT("SM_Pebbles"), AllLand, 0.1f, TEXT("Lichen"), EEvoFoodDisplay::Ripeness, 4, EEvoFloraTint::Fixed);
		LichenType.FixedColor = FLinearColor(0.62f, 0.74f, 0.42f);
		LichenType.DepletedColor = FLinearColor(0.38f, 0.38f, 0.36f);
		LichenType.DepletedScale = 0.75f;
		LichenType.Density = 1.4f;
		LichenType.Sink = 0.25f;
		FEvoFloraType& CapType = FoodType(TEXT("MushroomPatch"), TEXT("SM_Mushroom"), AllLand, 0.09f, TEXT("Mushrooms"), EEvoFoodDisplay::Stock, 4, EEvoFloraTint::Fixed);
		CapType.FixedColor = FLinearColor(0.85f, 0.18f, 0.12f);
		CapType.Density = 1.4f;
		FEvoFloraType& CactusType = FoodType(TEXT("JuicyCactus"), TEXT("SM_Cactus"), AllLand, 0.2f, TEXT("Cacti"), EEvoFoodDisplay::Ripeness, 3, EEvoFloraTint::Fixed);
		CactusType.FixedColor = FLinearColor(0.30f, 0.68f, 0.30f);
		CactusType.DepletedColor = FLinearColor(0.45f, 0.40f, 0.24f);
		CactusType.DepletedScale = 0.6f;
		CactusType.Density = 1.3f;
		FEvoFloraType& ThicketType = FoodType(TEXT("ThicketBush"), TEXT("SM_Shrub"), AllLand, 0.2f, TEXT("Thicket"), EEvoFoodDisplay::Stock, 5, EEvoFloraTint::Fixed);
		ThicketType.FixedColor = FLinearColor(0.12f, 0.30f, 0.14f);
		ThicketType.Density = 1.5f;
		ThicketType.WidthJitter = FVector2D(0.9f, 1.5f);
		FEvoFloraType& HerbType = FoodType(TEXT("HealingHerb"), TEXT("SM_Flower"), AllLand, 0.11f, TEXT("HealingHerbs"), EEvoFoodDisplay::Stock, 4, EEvoFloraTint::Fixed);
		HerbType.Material = GrassMaterial;
		HerbType.FixedColor = FLinearColor(0.62f, 0.42f, 0.92f);
		HerbType.Density = 1.4f;
		FEvoFloraType& ReefType = FoodType(TEXT("PlantedReef"), TEXT("SM_Coral"), { {Ocean, 1.f} }, 0.17f, TEXT("Reef"), EEvoFoodDisplay::Stock, 4, EEvoFloraTint::Flowers);
		ReefType.DepthRange = FVector2D(-0.5f, -0.01f);
		ReefType.Density = 1.3f;
		FEvoFloraType& WillowType = FoodType(TEXT("DwarfWillow"), TEXT("SM_Bush"), AllLand, 0.15f, TEXT("DwarfWillows"), EEvoFoodDisplay::Stock, 4, EEvoFloraTint::Fixed);
		WillowType.FixedColor = FLinearColor(0.46f, 0.58f, 0.40f);
		WillowType.Density = 1.4f;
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
		{ TEXT("DA_Power_Water"), LOCTEXT("PowerDig", "Dig"), LOCTEXT("PowerDigDesc", "Lowers the ground. Below sea level it becomes a lake, a strait or a deeper sea, and moisture spreads around."),
			TEXT("T_Icon_Water"), TEXT("BP_FX_Water"), FLinearColor(0.25f, 0.62f, 1.f), 2.f, 4.f, true, 0.16f, false, true, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_ModifyAltitude>(P))->Delta = -0.11f; } },
		{ TEXT("DA_Power_Raise"), LOCTEXT("PowerLift", "Raise"), LOCTEXT("PowerLiftDesc", "Raises the ground: islands, isthmuses, hills, then cold mountains that close the way."),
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
			[Act](UEvoPowerDefinition* P) { auto* Sow = Act(P, NewObject<UEvoAction_AddPlants>(P)); Sow->CapacityFraction = 0.3f; Sow->bAdjustableDensity = true; Act(P, NewObject<UEvoAction_ModifyFertility>(P))->Delta = 0.05f; } },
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
		{ TEXT("DA_Power_Ice"), LOCTEXT("Ice", "Glaciation"), LOCTEXT("IceFrontDesc", "An ice front advances over a region, holds, then retreats, all in 6 minutes: 18 °C colder at the centre, and hardly anything grows under it."),
			TEXT("T_Icon_Ice"), TEXT("BP_FX_Cold"), FLinearColor(0.4f, 0.78f, 1.f), 6.f, 18.f, false, 0.2f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { auto* Z = Act(P, NewObject<UEvoAction_ExperimentZone>(P)); Z->TemperatureOffset = -18.f; Z->FoodGrowth = 0.25f; Z->Duration = 360.f; Z->FrontStart = 1.5f; Z->Moraine = 0.25f; } },
		{ TEXT("DA_Power_Forest"), LOCTEXT("Dense", "Dense forest"), LOCTEXT("DenseDesc", "Grow trees. Canopy fruit follows, grass loses light and the climate determines how long the forest lasts."),
			TEXT("T_Icon_Forest"), TEXT("BP_FX_Seed"), FLinearColor(0.35f, 0.92f, 0.4f), 3.f, 10.f, true, 0.3f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { auto* Trees = Act(P, NewObject<UEvoAction_GrowTrees>(P)); Trees->Amount = 0.95f; Trees->bAdjustableDensity = true; } },
		{ TEXT("DA_Power_Lab"), LOCTEXT("Lab", "Experimental zone"), LOCTEXT("LabCardDesc", "Gives a place other conditions for a while: another climate, no hunters, nothing that grows back. The animals come and go freely."),
			TEXT("T_Icon_Lab"), TEXT("BP_FX_Water"), FLinearColor(0.2f, 0.86f, 0.85f), 4.f, 12.f, false, 0.2f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { auto* Z = Act(P, NewObject<UEvoAction_ExperimentZone>(P)); Z->bAdjustable = true; Z->HumidityOffset = 0.3f; } },
		{ TEXT("DA_Power_Bless"), LOCTEXT("Bless", "Blessing"), LOCTEXT("BlessDesc", "For 4 minutes, favour reproduction above the average of the chosen trait in the most common lineage here. No targeted mutation."),
			TEXT("T_Icon_Bless"), TEXT("BP_FX_Life"), FLinearColor(1.f, 0.8f, 0.27f), 1.5f, 20.f, false, 0.2f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_Blessing>(P))->Gene = TEXT("Speed"); } },
		{ TEXT("DA_Power_Pair"), LOCTEXT("Pair", "Twin colonies"), LOCTEXT("PairDesc", "Click two shores to settle the inspected species with identical starting genomes. Replaces the previous comparison."),
			TEXT("T_Icon_Pair"), TEXT("BP_FX_Life"), FLinearColor(0.45f, 0.84f, 1.f), 0.f, 24.f, false, 0.2f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_PairedRelease>(P)); } },
		// ---- Palette of the editor: no number key, more can be added to the level's Palette without code.
		{ TEXT("DA_Tool_Flatten"), LOCTEXT("ToolFlatten", "Flatten"), LOCTEXT("ToolFlattenDesc", "Brings the ground to one altitude: the one picked with Alt + click, or that of the first cell of the stroke."),
			TEXT("T_Icon_Flatten"), TEXT("BP_FX_Terrain"), FLinearColor(0.92f, 0.78f, 0.45f), 2.f, 3.f, true, 0.16f, false, true, 0.f,
			[Act](UEvoPowerDefinition* P) { auto* A = Act(P, NewObject<UEvoAction_Sculpt>(P)); A->Mode = EEvoSculptMode::Flatten; A->Amount = 0.1f; } },
		{ TEXT("DA_Tool_Smooth"), LOCTEXT("ToolSmooth", "Smooth"), LOCTEXT("ToolSmoothDesc", "Softens cliffs, ridges and steep shores: each cell moves towards its surroundings."),
			TEXT("T_Icon_Smooth"), TEXT("BP_FX_Terrain"), FLinearColor(0.75f, 0.86f, 0.55f), 2.f, 3.f, true, 0.16f, false, true, 0.f,
			[Act](UEvoPowerDefinition* P) { auto* A = Act(P, NewObject<UEvoAction_Sculpt>(P)); A->Mode = EEvoSculptMode::Smooth; A->Amount = 0.5f; } },
		{ TEXT("DA_Tool_SeaLevel"), LOCTEXT("ToolSea", "Sea level"), LOCTEXT("ToolSeaDesc", "Moves the sea of the whole planet. The cells that would drown or emerge are shown before anything changes."),
			TEXT("T_Icon_Sea"), TEXT("BP_FX_Water"), FLinearColor(0.2f, 0.55f, 1.f), 0.f, 20.f, false, 0.2f, false, true, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_SeaLevel>(P)); } },
		{ TEXT("DA_Tool_Climate"), LOCTEXT("ToolClimate", "Local climate"), LOCTEXT("ToolClimateDesc", "Sets the lasting temperature and moisture of a place with two sliders. The land follows little by little."),
			TEXT("T_Icon_Climate"), TEXT("BP_FX_Heat"), FLinearColor(0.95f, 0.75f, 0.55f), 3.f, 4.f, true, 0.25f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_SetClimate>(P)); } },
		{ TEXT("DA_Tool_Enrich"), LOCTEXT("ToolEnrich", "Enrich the soil"), LOCTEXT("ToolEnrichDesc", "Compost: grass, trees and tubers do better for a while, then the soil returns to normal."),
			TEXT("T_Icon_Soil"), TEXT("BP_FX_Seed"), FLinearColor(0.62f, 0.45f, 0.25f), 2.f, 3.f, true, 0.25f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_ModifyFertility>(P))->Delta = 0.15f; } },
		{ TEXT("DA_Tool_Deplete"), LOCTEXT("ToolDeplete", "Deplete the soil"), LOCTEXT("ToolDepleteDesc", "Poorer soil: less grass, fewer trees, no burrows for a while."),
			TEXT("T_Icon_Deplete"), TEXT("BP_FX_Drought"), FLinearColor(0.70f, 0.62f, 0.50f), 2.f, 3.f, true, 0.25f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_ModifyFertility>(P))->Delta = -0.15f; } },
		{ TEXT("DA_Tool_Lichen"), LOCTEXT("ToolLichen", "Lichens"), LOCTEXT("ToolLichenDesc", "Food for cold lands and peaks. It spreads slowly; a scraping jaw is needed to live on it."),
			TEXT("T_Icon_Lichen"), TEXT("BP_FX_Seed"), FLinearColor(0.72f, 0.85f, 0.5f), 2.f, 3.f, true, 0.3f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_Plant>(P))->Planting = TEXT("Lichen"); } },
		{ TEXT("DA_Tool_Mushrooms"), LOCTEXT("ToolMushrooms", "Mushrooms"), LOCTEXT("ToolMushroomsDesc", "Food for the damp shade of the woods. It grows back fast; few stomachs stand it."),
			TEXT("T_Icon_Mushroom"), TEXT("BP_FX_Seed"), FLinearColor(0.95f, 0.45f, 0.35f), 2.f, 3.f, true, 0.3f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_Plant>(P))->Planting = TEXT("Mushrooms"); } },
		{ TEXT("DA_Tool_Cacti"), LOCTEXT("ToolCacti", "Juicy cacti"), LOCTEXT("ToolCactiDesc", "Food for hot, dry lands, slow to grow back; leathery lips are needed to eat it."),
			TEXT("T_Icon_Cactus"), TEXT("BP_FX_Seed"), FLinearColor(0.45f, 0.85f, 0.4f), 2.f, 3.f, true, 0.3f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_Plant>(P))->Planting = TEXT("Cacti"); } },
		{ TEXT("DA_Tool_Thicket"), LOCTEXT("ToolThicket", "Thickets"), LOCTEXT("ToolThicketDesc", "Thorny cover: hunts fail more often there, and grass loses room."),
			TEXT("T_Icon_Thicket"), TEXT("BP_FX_Seed"), FLinearColor(0.25f, 0.6f, 0.3f), 2.f, 3.f, true, 0.3f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_Plant>(P))->Planting = TEXT("Thicket"); } },
		{ TEXT("DA_Tool_Herbs"), LOCTEXT("ToolHerbs", "Healing herbs"), LOCTEXT("ToolHerbsDesc", "Animals living among them catch fever and parasites less; grass loses a little room."),
			TEXT("T_Icon_Herbs"), TEXT("BP_FX_Life"), FLinearColor(0.7f, 0.5f, 1.f), 2.f, 3.f, true, 0.3f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_Plant>(P))->Planting = TEXT("HealingHerbs"); } },
		{ TEXT("DA_Tool_Willows"), LOCTEXT("ToolWillows", "Dwarf willows"), LOCTEXT("ToolWillowsDesc", "Low shelter for cold lands: frost and thin air are felt less, grass loses room."),
			TEXT("T_Icon_Willow"), TEXT("BP_FX_Cold"), FLinearColor(0.65f, 0.8f, 0.6f), 2.f, 3.f, true, 0.3f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_Plant>(P))->Planting = TEXT("DwarfWillows"); } },
		{ TEXT("DA_Tool_Oasis"), LOCTEXT("ToolOasis", "Oasis"), LOCTEXT("ToolOasisDesc", "Places a spring: lasting moisture where the land is dry."),
			TEXT("T_Icon_Oasis"), TEXT("BP_FX_Rain"), FLinearColor(0.3f, 0.85f, 0.75f), 1.5f, 3.f, true, 0.3f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { auto* A = Act(P, NewObject<UEvoAction_SetClimate>(P)); A->bTemperature = false; A->Humidity = 0.75f; A->Share = 0.6f; } },
		{ TEXT("DA_Tool_HotSpring"), LOCTEXT("ToolHotSpring", "Hot spring"), LOCTEXT("ToolHotSpringDesc", "Places a warm spring in cold land: lasting heat and moisture."),
			TEXT("T_Icon_Spring"), TEXT("BP_FX_Heat"), FLinearColor(1.f, 0.6f, 0.45f), 1.5f, 3.f, true, 0.3f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { auto* A = Act(P, NewObject<UEvoAction_SetClimate>(P)); A->Temperature = 16.f; A->Humidity = 0.6f; A->Share = 0.6f; } },
		{ TEXT("DA_Tool_Reef"), LOCTEXT("ToolReef", "Reef"), LOCTEXT("ToolReefDesc", "Plants a reef on shallow seabeds: hunts fail more often there."),
			TEXT("T_Icon_Reef"), TEXT("BP_FX_Water"), FLinearColor(1.f, 0.55f, 0.6f), 2.f, 3.f, true, 0.3f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_Plant>(P))->Planting = TEXT("Reef"); } },
		{ TEXT("DA_Tool_Plenty"), LOCTEXT("ToolPlenty", "Season of plenty"), LOCTEXT("ToolPlentyDesc", "Plants and foods grow back twice and a half as fast in a region for 3 minutes."),
			TEXT("T_Icon_Plenty"), TEXT("BP_FX_Seed"), FLinearColor(0.7f, 1.f, 0.4f), 5.f, 20.f, false, 0.3f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { auto* Z = Act(P, NewObject<UEvoAction_ExperimentZone>(P)); Z->FoodGrowth = 2.5f; Z->Duration = 180.f; } },
		{ TEXT("DA_Tool_Manna"), LOCTEXT("ToolManna", "Manna"), LOCTEXT("ToolMannaDesc", "Feeds every animal of the zone at once."),
			TEXT("T_Icon_Manna"), TEXT("BP_FX_Life"), FLinearColor(1.f, 0.95f, 0.6f), 3.f, 25.f, false, 0.3f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_Feed>(P))->EnergyFraction = 0.6f; } },
		// ---- Levers of the world (phase 7E-3): the milieu, never a lineage. Opened by planetary nodes of the research tree.
		{ TEXT("DA_Tool_Sky"), LOCTEXT("ToolSky", "Sky and seasons"), LOCTEXT("ToolSkyDesc", "Sets the tilt of the seasons and the length of the day and of the year, for the whole planet. The sun and the year go on from where they are."),
			TEXT("T_Icon_Sky"), TEXT("BP_FX_Heat"), FLinearColor(1.f, 0.86f, 0.5f), 0.f, 12.f, false, 0.2f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_SetSky>(P)); } },
		{ TEXT("DA_Tool_Wind"), LOCTEXT("ToolWind", "Winds"), LOCTEXT("ToolWindDesc", "Shelters a valley from the wind, or opens a corridor where it blows harder. Glides, fires, scents, fog and the cold felt follow."),
			TEXT("T_Icon_Wind"), TEXT("BP_FX_Cold"), FLinearColor(0.75f, 0.9f, 1.f), 3.f, 4.f, true, 0.25f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_SetWind>(P)); } },
		{ TEXT("DA_Tool_Weather"), LOCTEXT("ToolWeather", "Weather"), LOCTEXT("ToolWeatherDesc", "Makes the skies of a place wetter (drizzle, fog) or clearer for good. The fronts keep passing over it."),
			TEXT("T_Icon_Weather"), TEXT("BP_FX_Rain"), FLinearColor(0.6f, 0.75f, 0.95f), 3.f, 4.f, true, 0.25f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_SetWeather>(P)); } },
		{ TEXT("DA_Tool_Ground"), LOCTEXT("ToolGround", "Grounds"), LOCTEXT("ToolGroundDesc", "Paints sand, rock, dunes, mud or snow on a place, or gives it back to nature: walking, digging and trails follow the ground."),
			TEXT("T_Icon_Ground"), TEXT("BP_FX_Terrain"), FLinearColor(0.85f, 0.7f, 0.45f), 2.f, 3.f, true, 0.25f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P) { Act(P, NewObject<UEvoAction_PaintGround>(P)); } },
		{ TEXT("DA_Tool_Noise"), LOCTEXT("ToolNoise", "Rumble"), LOCTEXT("ToolNoiseDesc", "A noise that covers the sounds of a place for a while."),
			TEXT("T_Icon_Noise"), TEXT("BP_FX_Terrain"), FLinearColor(0.8f, 0.7f, 1.f), 2.f, 6.f, false, 0.2f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P)
			{
				auto* E = Act(P, NewObject<UEvoAction_FieldEmission>(P));
				E->Kind = EEvoFieldEmission::Noise;
				E->Amount = 3.f;
				E->AmountRange = FVector2f(0.5f, 8.f);
				E->AmountStep = 0.5f;
			} },
		{ TEXT("DA_Tool_Scent"), LOCTEXT("ToolScent", "Lure"), LOCTEXT("ToolScentDesc", "A scent laid on a place for a while and carried by the wind: prey, carrion, mates or territory."),
			TEXT("T_Icon_Scent"), TEXT("BP_FX_Life"), FLinearColor(0.95f, 0.65f, 0.85f), 1.f, 6.f, false, 0.2f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P)
			{
				auto* E = Act(P, NewObject<UEvoAction_FieldEmission>(P));
				E->Kind = EEvoFieldEmission::Scent;
				E->ScentChannel = TEXT("Prey");
				E->Amount = 40.f;
				E->AmountRange = FVector2f(5.f, 100.f);
				E->AmountStep = 5.f;
			} },
		{ TEXT("DA_Tool_Heat"), LOCTEXT("ToolHeatSource", "Heat source"), LOCTEXT("ToolHeatSourceDesc", "Gives off warmth, or cold, over a place for a while: the bodies feel it at once."),
			TEXT("T_Icon_HeatSource"), TEXT("BP_FX_Heat"), FLinearColor(1.f, 0.55f, 0.35f), 2.f, 8.f, false, 0.2f, false, false, 0.f,
			[Act](UEvoPowerDefinition* P)
			{
				auto* E = Act(P, NewObject<UEvoAction_FieldEmission>(P));
				E->Kind = EEvoFieldEmission::Heat;
				E->Amount = 12.f;
				E->AmountRange = FVector2f(-20.f, 20.f);
				E->AmountStep = 2.f;
			} },
	};
	constexpr int32 NumLevelPowers = 20;

	// Where each tool lives, and for exceptional interventions: what for, at what risk, what stays.
	using Place = EEvoToolFamily;
	struct FToolNote { Place Family = Place::Auto; FText Benefit, Risk, Trace; };
	const TMap<FName, FToolNote> Notes = {
		{ TEXT("DA_Tool_Lichen"), { Place::Vegetation } }, { TEXT("DA_Tool_Mushrooms"), { Place::Vegetation } }, { TEXT("DA_Tool_Cacti"), { Place::Vegetation } },
		{ TEXT("DA_Tool_Enrich"), { Place::Vegetation } }, { TEXT("DA_Tool_Deplete"), { Place::Vegetation } },
		{ TEXT("DA_Tool_Thicket"), { Place::Wildlife } }, { TEXT("DA_Tool_Herbs"), { Place::Wildlife } }, { TEXT("DA_Tool_Willows"), { Place::Wildlife } },
		{ TEXT("DA_Tool_Reef"), { Place::Wildlife } },
		{ TEXT("DA_Tool_Sky"), { Place::Climate } }, { TEXT("DA_Tool_Wind"), { Place::Climate } }, { TEXT("DA_Tool_Weather"), { Place::Climate } }, { TEXT("DA_Tool_Ground"), { Place::Terrain } },
		{ TEXT("DA_Tool_Noise"), { Place::Laboratory } }, { TEXT("DA_Tool_Scent"), { Place::Laboratory } }, { TEXT("DA_Tool_Heat"), { Place::Laboratory } },
		{ TEXT("DA_Tool_Plenty"), { Place::Protection, LOCTEXT("PlentyFor", "carry a herd through a lean time."), LOCTEXT("PlentyRisk", "herds grow, then run short when it ends."), LOCTEXT("PlentyTrace", "nothing; growth slows down again.") } },
		{ TEXT("DA_Tool_Manna"), { Place::Protection, LOCTEXT("MannaFor", "save the last animals of a lineage."), LOCTEXT("MannaRisk", "hunters are fed too, and weak bodies are spared."), LOCTEXT("MannaTrace", "the births it allows.") } },
		{ TEXT("DA_Power_Sanctuary"), { Place::Protection, LOCTEXT("SanctuaryFor", "give prey time to recover."), LOCTEXT("SanctuaryRisk", "hunters inside may starve."), LOCTEXT("SanctuaryTrace", "nothing; hunting starts again.") } },
		{ TEXT("DA_Power_Bless"), { Place::Protection, LOCTEXT("BlessFor", "help a variation that already exists to spread."), LOCTEXT("BlessRisk", "the others reproduce less; diversity may shrink."), LOCTEXT("BlessTrace", "the genes passed on meanwhile.") } },
		{ TEXT("DA_Power_Mutation"), { Place::Protection, LOCTEXT("RaysFor", "more variety among the next births."), LOCTEXT("RaysRisk", "most changes are useless or harmful."), LOCTEXT("RaysTrace", "the mutations handed down.") } },
		{ TEXT("DA_Power_Dark"), { Place::Disturbance, LOCTEXT("DarkFor", "put sight to the test and favour night eyes."), LOCTEXT("DarkRisk", "grazers find less food, hunters fewer prey."), LOCTEXT("DarkTrace", "nothing; daylight returns.") } },
		{ TEXT("DA_Power_Ice"), { Place::Disturbance, LOCTEXT("IceFor", "drive herds across the land and test thick furs."), LOCTEXT("IceRisk", "food stops growing under the ice; the slow ones die."), LOCTEXT("IceTrace", "richer ground where the front has passed.") } },
		{ TEXT("DA_Power_Epidemic"), { Place::Disturbance, LOCTEXT("EpidemicFor", "thin out a crowded, uniform herd."), LOCTEXT("EpidemicRisk", "a small lineage may disappear."), LOCTEXT("EpidemicTrace", "fewer animals, and room for others.") } },
		{ TEXT("DA_Power_Volcano"), { Place::Disturbance, LOCTEXT("VolcanoFor", "open a new mountain and a fertile land."), LOCTEXT("VolcanoRisk", "everything near the crater burns."), LOCTEXT("VolcanoTrace", "a peak, and rich ashes for minutes.") } },
		{ TEXT("DA_Power_Meteor"), { Place::Disturbance, LOCTEXT("MeteorFor", "free a region for other forms of life."), LOCTEXT("MeteorRisk", "no survivor under the impact."), LOCTEXT("MeteorTrace", "a crater, often a lake, and fertile ashes.") } },
	};

	const TMap<FName, const TCHAR*> BorrowedIcons = { { TEXT("DA_Tool_Deplete"), TEXT("T_Icon_Drought") }, { TEXT("DA_Tool_Oasis"), TEXT("T_Icon_Rain") }, { TEXT("DA_Tool_HotSpring"), TEXT("T_Icon_Heat") },
		{ TEXT("DA_Tool_Reef"), TEXT("T_Icon_Water") }, { TEXT("DA_Tool_Plenty"), TEXT("T_Icon_Seed") }, { TEXT("DA_Tool_Manna"), TEXT("T_Icon_Life") } };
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
			if (const FToolNote* Note = Notes.Find(Spec.Asset))
			{
				Power->Family = Note->Family;
				Power->Benefit = Note->Benefit;
				Power->Risk = Note->Risk;
				Power->Trace = Note->Trace;
			}
			Spec.Actions(Power);
			SaveAsset(Power);
		}
		else if (const TCHAR* const* Borrowed = BorrowedIcons.Find(Spec.Asset); Borrowed && Power->Icon && Power->Icon->GetName() == *Borrowed)
		{
			// Made when six tools showed the icon of another one: each has its own now. An icon chosen by hand is kept.
			Power->Icon = LoadAsset<UTexture2D>(FString(TEXT("/Game/UI/Icons/")) + Spec.Icon);
			SaveAsset(Power);
		}
		Powers.Add(Power);
	}

	// ---- Place of each tool in the interface: family of the bottom line, order from the left, short name, map lit with it. An asset that
	// already has a family is left alone: the owner may have moved it.
	{
		using Shelf = EEvoShelf;
		struct FToolPlace { const TCHAR* Asset; Shelf Family; FText Short; const TCHAR* Lens; };
		const FToolPlace Places[] = {
			{ TEXT("DA_Power_Water"), Shelf::Land }, { TEXT("DA_Power_Raise"), Shelf::Land }, { TEXT("DA_Tool_Flatten"), Shelf::Land }, { TEXT("DA_Tool_Smooth"), Shelf::Land },
			{ TEXT("DA_Tool_Ground"), Shelf::Land, FText(), TEXT("Substrate") }, { TEXT("DA_Tool_Enrich"), Shelf::Land, LOCTEXT("ShortEnrich", "Rich soil") }, { TEXT("DA_Tool_Deplete"), Shelf::Land, LOCTEXT("ShortDeplete", "Poor soil") },
			{ TEXT("DA_Tool_SeaLevel"), Shelf::Land },
			{ TEXT("DA_Power_Cool"), Shelf::Climate }, { TEXT("DA_Power_Heat"), Shelf::Climate }, { TEXT("DA_Power_Rain"), Shelf::Climate }, { TEXT("DA_Power_Drought"), Shelf::Climate },
			{ TEXT("DA_Tool_Climate"), Shelf::Climate, FText(), TEXT("Temperature") }, { TEXT("DA_Tool_Oasis"), Shelf::Climate }, { TEXT("DA_Tool_HotSpring"), Shelf::Climate },
			{ TEXT("DA_Tool_Wind"), Shelf::Climate, FText(), TEXT("Wind") }, { TEXT("DA_Tool_Weather"), Shelf::Climate, FText(), TEXT("Weather") }, { TEXT("DA_Tool_Sky"), Shelf::Climate, LOCTEXT("ShortSky", "Sky, seasons") },
			{ TEXT("DA_Power_Seed"), Shelf::Plants }, { TEXT("DA_Power_Forest"), Shelf::Plants, LOCTEXT("ShortForest", "Forest") }, { TEXT("DA_Tool_Lichen"), Shelf::Plants }, { TEXT("DA_Tool_Mushrooms"), Shelf::Plants },
			{ TEXT("DA_Tool_Cacti"), Shelf::Plants, LOCTEXT("ShortCacti", "Cacti") }, { TEXT("DA_Tool_Thicket"), Shelf::Plants }, { TEXT("DA_Tool_Herbs"), Shelf::Plants, LOCTEXT("ShortHerbs", "Herbs") },
			{ TEXT("DA_Tool_Willows"), Shelf::Plants }, { TEXT("DA_Tool_Reef"), Shelf::Plants },
			{ TEXT("DA_Power_Life"), Shelf::Animals }, { TEXT("DA_Power_Predators"), Shelf::Animals, FText(), TEXT("Famine") }, { TEXT("DA_Tool_Manna"), Shelf::Animals }, { TEXT("DA_Power_Sanctuary"), Shelf::Animals },
			{ TEXT("DA_Power_Bless"), Shelf::Animals }, { TEXT("DA_Power_Mutation"), Shelf::Animals, LOCTEXT("ShortRays", "Rays"), TEXT("Mutation") }, { TEXT("DA_Power_Epidemic"), Shelf::Animals },
			{ TEXT("DA_Tool_Plenty"), Shelf::Wonders, LOCTEXT("ShortPlenty", "Plenty") }, { TEXT("DA_Power_Volcano"), Shelf::Wonders }, { TEXT("DA_Power_Meteor"), Shelf::Wonders }, { TEXT("DA_Power_Dark"), Shelf::Wonders }, { TEXT("DA_Power_Ice"), Shelf::Wonders },
			{ TEXT("DA_Power_Lab"), Shelf::Lab, LOCTEXT("ShortLab", "Test zone") }, { TEXT("DA_Power_Pair"), Shelf::Lab, LOCTEXT("ShortPair", "Twins") }, { TEXT("DA_Tool_Noise"), Shelf::Lab, FText(), TEXT("NoiseAmbient") },
			{ TEXT("DA_Tool_Scent"), Shelf::Lab, FText(), TEXT("Scent") }, { TEXT("DA_Tool_Heat"), Shelf::Lab, LOCTEXT("ShortHeat", "Heat"), TEXT("FeltTemperature") } };
		for (int32 I = 0; I < UE_ARRAY_COUNT(Places); ++I)
		{
			UEvoPowerDefinition* const* Found = Powers.FindByPredicate([&](const UEvoPowerDefinition* P) { return P && P->GetName() == Places[I].Asset; });
			UEvoPowerDefinition* Power = Found ? *Found : nullptr;
			if (!Power || Power->Shelf != Shelf::None) { continue; }
			Power->Shelf = Places[I].Family;
			Power->Order = (I + 1) * 10;
			Power->ShortName = Places[I].Short;
			Power->Lens = Places[I].Lens ? FName(Places[I].Lens) : NAME_None;
			SaveAsset(Power);
		}
		// The tray says how many clicks a tool asks for: the sentence that did leaves its description.
		const TPair<const TCHAR*, FText> Shorter[] = {
			{ TEXT("DA_Power_Volcano"), LOCTEXT("VolcanoShort", "Raises a volcano: burning lava around the crater, then very fertile ashes.") },
			{ TEXT("DA_Power_Meteor"), LOCTEXT("MeteorShort", "Partial extinction: a crater, fire, then fertile ashes and new niches.") } };
		for (const TPair<const TCHAR*, FText>& Pair : Shorter)
		{
			UEvoPowerDefinition* const* Found = Powers.FindByPredicate([&](const UEvoPowerDefinition* P) { return P && P->GetName() == Pair.Key; });
			const FString* Source = Found ? FTextInspector::GetSourceString((*Found)->Description) : nullptr;
			if (Source && *Source == *FTextInspector::GetSourceString(Pair.Value) + TEXT(" Click twice to confirm.")) { (*Found)->Description = Pair.Value; SaveAsset(*Found); }
		}
		// Questions of the laboratory, ready to be asked.
		UEvoPowerDefinition* const* Lab = Powers.FindByPredicate([](const UEvoPowerDefinition* P) { return P && P->GetName() == TEXT("DA_Power_Lab"); });
		if (auto* Zone = Lab ? (*Lab)->FindAction<UEvoAction_ExperimentZone>() : nullptr; Zone && Zone->Questions.IsEmpty())
		{
			auto Ask = [Zone](const FText& Text) -> FEvoLabQuestion& { FEvoLabQuestion& Question = Zone->Questions.AddDefaulted_GetRef(); Question.Text = Text; return Question; };
			Ask(LOCTEXT("AskCold", "Do they survive the cold?")).TemperatureOffset = -15.f;
			Ask(LOCTEXT("AskHunters", "And without hunters?")).HuntingFactor = 0.f;
			Ask(LOCTEXT("AskGrass", "And if nothing grows back?")).FoodGrowth = 0.f;
			// Written for the former bar, where the settings came before the place.
			if (FCString::Strcmp(*FTextInspector::GetSourceString((*Lab)->Description)->Left(18), TEXT("Click the settings")) == 0)
			{
				(*Lab)->Description = LOCTEXT("LabCardDesc", "Gives a place other conditions for a while: another climate, no hunters, nothing that grows back. The animals come and go freely.");
			}
			SaveAsset(*Lab);
		}
	}

	// ---------------------------------------------------------------- Research tree
	UEvoResearchTree* Tree = NewAsset<UEvoResearchTree>(TEXT("/Game/Data/DA_ResearchTree"), bCreated);
	if (bCreated)
	{
		using Nature = EEvoResearchNature;
		auto Milestone = [Tree](const TCHAR* Id, const FText& Name, int32 SpeciesCount, int32 Individuals, int32 Evolved, float Hold)
		{
			FEvoResearchMilestone& M = Tree->Milestones.AddDefaulted_GetRef();
			M.Id = Id;
			M.DisplayName = Name;
			M.Species = SpeciesCount;
			M.Individuals = Individuals;
			M.EvolvedSpecies = Evolved;
			M.HoldSeconds = Hold;
		};
		Milestone(TEXT("First"), LOCTEXT("MilestoneFirst", "Forty inhabitants"), 0, 40, 0, 30.f);
		Milestone(TEXT("Pop2"), LOCTEXT("MilestonePop2", "Ninety inhabitants"), 0, 90, 0, 45.f);
		Milestone(TEXT("Pop3"), LOCTEXT("MilestonePop3", "One hundred and sixty inhabitants"), 0, 160, 0, 45.f);
		Milestone(TEXT("Pop4"), LOCTEXT("MilestonePop4", "Two hundred and fifty inhabitants"), 0, 250, 0, 60.f);
		Milestone(TEXT("Pop5"), LOCTEXT("MilestonePop5", "Three hundred and eighty inhabitants"), 0, 380, 0, 60.f);
		Milestone(TEXT("Pop6"), LOCTEXT("MilestonePop6", "Five hundred and fifty inhabitants"), 0, 550, 0, 60.f);
		Milestone(TEXT("Pop7"), LOCTEXT("MilestonePop7", "Eight hundred inhabitants"), 0, 800, 0, 60.f);
		Milestone(TEXT("Pop8"), LOCTEXT("MilestonePop8", "One thousand two hundred inhabitants"), 0, 1200, 0, 60.f);
		Milestone(TEXT("Sp2"), LOCTEXT("MilestoneSp2", "Two species side by side"), 2, 0, 0, 60.f);
		Milestone(TEXT("Born1"), LOCTEXT("MilestoneBorn1", "A species born here"), 2, 0, 1, 60.f);
		Milestone(TEXT("Sp3"), LOCTEXT("MilestoneSp3", "Three species side by side"), 3, 0, 1, 60.f);
		Milestone(TEXT("Sp4"), LOCTEXT("MilestoneSp4", "Four species side by side"), 4, 0, 1, 60.f);
		Milestone(TEXT("Sp5"), LOCTEXT("MilestoneSp5", "Five species side by side"), 5, 0, 2, 60.f);
		Milestone(TEXT("Sp6"), LOCTEXT("MilestoneSp6", "Six species side by side"), 6, 0, 2, 60.f);
		Milestone(TEXT("Sp7"), LOCTEXT("MilestoneSp7", "Seven species side by side"), 7, 0, 3, 60.f);
		Milestone(TEXT("Mix1"), LOCTEXT("MilestoneMix1", "Two species and 100 inhabitants"), 2, 100, 0, 45.f);
		Milestone(TEXT("Mix2"), LOCTEXT("MilestoneMix2", "Three species and 200 inhabitants"), 3, 200, 0, 60.f);
		Milestone(TEXT("Mix3"), LOCTEXT("MilestoneMix3", "Four species and 350 inhabitants"), 4, 350, 1, 60.f);
		Milestone(TEXT("Mix4"), LOCTEXT("MilestoneMix4", "Five species and 550 inhabitants"), 5, 550, 2, 60.f);
		Milestone(TEXT("Mix5"), LOCTEXT("MilestoneMix5", "Six species and 800 inhabitants"), 6, 800, 2, 60.f);
		auto Node = [Tree](const TCHAR* Id, const FText& Name, const FText& Text, Nature Kind, int32 Capacity, const FText& Pressure) -> FEvoResearchNode&
		{
			FEvoResearchNode& N = Tree->Nodes.AddDefaulted_GetRef();
			N.Id = Id;
			N.DisplayName = Name;
			N.Description = Text;
			N.Nature = Kind;
			N.Capacity = Capacity;
			N.Pressure = Pressure;
			return N;
		};
		auto Tool = [&Powers](const TCHAR* Asset) -> UEvoPowerDefinition*
		{
			for (UEvoPowerDefinition* Power : Powers) { if (Power && Power->GetName() == Asset) { return Power; } }
			return nullptr;
		};
		{
			FEvoResearchNode& N = Node(TEXT("Browse"), LOCTEXT("NodeBrowse", "Leaves"), LOCTEXT("NodeBrowseDesc", "A fermenting gut for the leaves of the woods. Big bodies digest them best."), Nature::Gene, 70, LOCTEXT("NodeBrowsePressure", "Shade: where trees push the grass back, leaves are left."));
			N.Requires = {  };
			N.Genes = { TEXT("Browsing") };
			N.Modules = {  };
		}
		{
			FEvoResearchNode& N = Node(TEXT("Mushroom"), LOCTEXT("NodeMushroom", "Mushrooms"), LOCTEXT("NodeMushroomDesc", "A liver that stands toxins, and mushrooms to plant in damp shade."), Nature::Food, 90, LOCTEXT("NodeMushroomPressure", "Crowded woods where grass and leaves run short."));
			N.Requires = { TEXT("Browse") };
			N.Genes = { TEXT("Fungivory") };
			N.Modules = {  };
			N.Tools.Add(Tool(TEXT("DA_Tool_Mushrooms")));
		}
		{
			FEvoResearchNode& N = Node(TEXT("Seeds"), LOCTEXT("NodeSeeds", "Seeds"), LOCTEXT("NodeSeedsDesc", "A beak hard enough to crack seeds."), Nature::Gene, 70, LOCTEXT("NodeSeedsPressure", "Dry grasslands, and herds that eat the grass first."));
			N.Requires = {  };
			N.Genes = { TEXT("Granivory") };
			N.Modules = {  };
		}
		{
			FEvoResearchNode& N = Node(TEXT("Cactus"), LOCTEXT("NodeCactus", "Deserts"), LOCTEXT("NodeCactusDesc", "Leathery lips, and juicy cacti to plant in hot, dry lands."), Nature::Food, 90, LOCTEXT("NodeCactusPressure", "Heat and drought, where nothing else grows."));
			N.Requires = { TEXT("Seeds") };
			N.Genes = { TEXT("Succulence") };
			N.Modules = {  };
			N.Tools.Add(Tool(TEXT("DA_Tool_Cacti")));
		}
		{
			FEvoResearchNode& N = Node(TEXT("Lichen"), LOCTEXT("NodeLichen", "Cold lands"), LOCTEXT("NodeLichenDesc", "A scraping jaw, and lichens to plant on cold lands and peaks."), Nature::Food, 100, LOCTEXT("NodeLichenPressure", "Cold lands emptied by frost."));
			N.Requires = { TEXT("Cactus") };
			N.Genes = { TEXT("Lichenivory") };
			N.Modules = {  };
			N.Tools.Add(Tool(TEXT("DA_Tool_Lichen")));
		}
		{
			FEvoResearchNode& N = Node(TEXT("Insects"), LOCTEXT("NodeInsects", "Insects"), LOCTEXT("NodeInsectsDesc", "A thin snout and a sticky tongue for the insects of damp undergrowth."), Nature::Gene, 70, LOCTEXT("NodeInsectsPressure", "Small bodies pushed off the grass by bigger ones."));
			N.Requires = {  };
			N.Genes = { TEXT("Insectivory") };
			N.Modules = {  };
		}
		{
			FEvoResearchNode& N = Node(TEXT("Scavenge"), LOCTEXT("NodeScavenge", "Scavengers"), LOCTEXT("NodeScavengeDesc", "A stomach that stands rotting meat."), Nature::Gene, 70, LOCTEXT("NodeScavengePressure", "Deaths: the more they are, the more is left to eat."));
			N.Requires = { TEXT("Insects") };
			N.Genes = { TEXT("Scavenging") };
			N.Modules = {  };
		}
		{
			FEvoResearchNode& N = Node(TEXT("Climb"), LOCTEXT("NodeClimb", "Canopy"), LOCTEXT("NodeClimbDesc", "Grasping feet, and a gut for the fruit of the treetops."), Nature::Habitat, 110, LOCTEXT("NodeClimbPressure", "Hunters on the ground, fruit out of reach."));
			N.Requires = {  };
			N.Genes = { TEXT("Climbing"), TEXT("FruitDiet") };
			N.Modules = {  };
		}
		{
			FEvoResearchNode& N = Node(TEXT("Glide"), LOCTEXT("NodeGlide", "Gliding"), LOCTEXT("NodeGlideDesc", "A fold of skin between the limbs may spread, one level after another."), Nature::Body, 110, LOCTEXT("NodeGlidePressure", "Life in the trees: crossing from crown to crown."));
			N.Requires = { TEXT("Climb") };
			N.Genes = {  };
			N.Modules = { TEXT("Membrane") };
			{ FEvoTraitRequirement& R = N.Traits.AddDefaulted_GetRef(); R.Trait = TEXT("Climbing"); R.Minimum = 0.15f; R.Individuals = 8; }
		}
		{
			FEvoResearchNode& N = Node(TEXT("Swim"), LOCTEXT("NodeSwim", "Open water"), LOCTEXT("NodeSwimDesc", "Fins, and a gut for algae and kelp."), Nature::Habitat, 130, LOCTEXT("NodeSwimPressure", "Crowded shores facing a sea nobody grazes."));
			N.Requires = {  };
			N.Genes = { TEXT("Algivory") };
			N.Modules = { TEXT("Fins") };
		}
		{
			FEvoResearchNode& N = Node(TEXT("Dig"), LOCTEXT("NodeDig", "Burrows"), LOCTEXT("NodeDigDesc", "Claws that open the soil: tubers below, and shelter."), Nature::Habitat, 110, LOCTEXT("NodeDigPressure", "Hunters, frost, and starch under fertile soils."));
			N.Requires = { TEXT("Swim") };
			N.Genes = {  };
			N.Modules = { TEXT("Claws") };
		}
		{
			FEvoResearchNode& N = Node(TEXT("Trunk"), LOCTEXT("NodeTrunk", "Long bodies"), LOCTEXT("NodeTrunkDesc", "Trunk and tail of any length: crawling, undulating, balancing."), Nature::Body, 80, LOCTEXT("NodeTrunkPressure", "Burrows, water and tall grass to hide in."));
			N.Requires = {  };
			N.Genes = { TEXT("BodyLength"), TEXT("TailLength") };
			N.Modules = {  };
		}
		{
			FEvoResearchNode& N = Node(TEXT("Neck"), LOCTEXT("NodeNeck", "Long necks"), LOCTEXT("NodeNeckDesc", "Necks that lift the head, or let long legs graze."), Nature::Body, 80, LOCTEXT("NodeNeckPressure", "Leaves out of reach, hunters to see coming."));
			N.Requires = { TEXT("Trunk") };
			N.Genes = { TEXT("NeckLength") };
			N.Modules = {  };
		}
		{
			FEvoResearchNode& N = Node(TEXT("Legs"), LOCTEXT("NodeLegs", "Leg numbers"), LOCTEXT("NodeLegsDesc", "From no leg to four pairs: each number has its gait and its price."), Nature::Body, 110, LOCTEXT("NodeLegsPressure", "Slopes, branches, burrows or open plains."));
			N.Requires = { TEXT("Trunk") };
			N.Genes = {  };
			N.Modules = { TEXT("Legs") };
			{ FEvoTraitRequirement& R = N.Traits.AddDefaulted_GetRef(); R.Trait = TEXT("BodyLength"); R.Minimum = 0.3f; R.Individuals = 5; }
		}
		{
			FEvoResearchNode& N = Node(TEXT("Thicket"), LOCTEXT("NodeThicket", "Thickets"), LOCTEXT("NodeThicketDesc", "Thorny cover to plant: prey hide in it, hunters go hungry."), Nature::Protection, 70, LOCTEXT("NodeThicketPressure", "Herds hunted down to the last ones."));
			N.Requires = {  };
			N.Genes = {  };
			N.Modules = {  };
			N.Tools.Add(Tool(TEXT("DA_Tool_Thicket")));
		}
		{
			FEvoResearchNode& N = Node(TEXT("Horns"), LOCTEXT("NodeHorns", "Horns"), LOCTEXT("NodeHornsDesc", "Horns may grow and hold hunters off."), Nature::Gene, 70, LOCTEXT("NodeHornsPressure", "Repeated attacks."));
			N.Requires = { TEXT("Thicket") };
			N.Genes = {  };
			N.Modules = { TEXT("Horns") };
		}
		{
			FEvoResearchNode& N = Node(TEXT("Shell"), LOCTEXT("NodeShell", "Shells"), LOCTEXT("NodeShellDesc", "Armour that stops bites and slows the body down."), Nature::Body, 90, LOCTEXT("NodeShellPressure", "Hunters that always catch up."));
			N.Requires = { TEXT("Horns") };
			N.Genes = {  };
			N.Modules = { TEXT("Shell") };
		}
		{
			FEvoResearchNode& N = Node(TEXT("Herbs"), LOCTEXT("NodeHerbs", "Healing herbs"), LOCTEXT("NodeHerbsDesc", "Herbs to plant against fever and parasites."), Nature::Protection, 70, LOCTEXT("NodeHerbsPressure", "Crowded herds where fever runs."));
			N.Requires = {  };
			N.Genes = {  };
			N.Modules = {  };
			N.Tools.Add(Tool(TEXT("DA_Tool_Herbs")));
		}
		{
			FEvoResearchNode& N = Node(TEXT("Willows"), LOCTEXT("NodeWillows", "Shelters of the cold"), LOCTEXT("NodeWillowsDesc", "Dwarf willows to plant: frost is felt less among them."), Nature::Protection, 80, LOCTEXT("NodeWillowsPressure", "Cold that empties the land."));
			N.Requires = { TEXT("Herbs") };
			N.Genes = {  };
			N.Modules = {  };
			N.Tools.Add(Tool(TEXT("DA_Tool_Willows")));
		}
		{
			FEvoResearchNode& N = Node(TEXT("Senses"), LOCTEXT("NodeSenses", "Antennae"), LOCTEXT("NodeSensesDesc", "Antennae that feel the world in the dark."), Nature::Gene, 80, LOCTEXT("NodeSensesPressure", "Night, and whatever hides in it."));
			N.Requires = { TEXT("Willows") };
			N.Genes = {  };
			N.Modules = { TEXT("Sensors") };
		}
		{
			FEvoResearchNode& N = Node(TEXT("Oasis"), LOCTEXT("NodeOasis", "Oasis"), LOCTEXT("NodeOasisDesc", "A spring to place in dry land: lasting moisture, and shade to come."), Nature::Habitat, 60, FText::GetEmpty());
			N.Branch = EEvoResearchBranch::Planetary;
			N.Tools.Add(Tool(TEXT("DA_Tool_Oasis")));
			N.Discovery.Sentence = LOCTEXT("NodeOasisHow", "Opens when a species settles in a desert.");
			N.Discovery.bEvent = true;
			N.Discovery.Event = EEvoEventType::Colonization;
			N.Discovery.Biome = static_cast<int32>(EEvoBiome::Desert);
		}
		{
			FEvoResearchNode& N = Node(TEXT("HotSpring"), LOCTEXT("NodeHotSpring", "Hot springs"), LOCTEXT("NodeHotSpringDesc", "A warm spring to place in cold land: lasting heat and moisture."), Nature::Habitat, 60, FText::GetEmpty());
			N.Branch = EEvoResearchBranch::Planetary;
			N.Tools.Add(Tool(TEXT("DA_Tool_HotSpring")));
			N.Discovery.Sentence = LOCTEXT("NodeHotSpringHow", "Opens when a species settles in the tundra.");
			N.Discovery.bEvent = true;
			N.Discovery.Event = EEvoEventType::Colonization;
			N.Discovery.Biome = static_cast<int32>(EEvoBiome::Tundra);
		}
		{
			FEvoResearchNode& N = Node(TEXT("Reef"), LOCTEXT("NodeReef", "Reefs"), LOCTEXT("NodeReefDesc", "A reef to plant on shallow seabeds: swimmers hide and rest there."), Nature::Habitat, 60, FText::GetEmpty());
			N.Branch = EEvoResearchBranch::Planetary;
			N.Tools.Add(Tool(TEXT("DA_Tool_Reef")));
			N.Discovery.Sentence = LOCTEXT("NodeReefHow", "Opens when a species swims for the first time.");
			N.Discovery.bEvent = true;
			N.Discovery.Event = EEvoEventType::Innovation;
			N.Discovery.Subject = TEXT("Swimming");
		}
		{
			FEvoResearchNode& N = Node(TEXT("Plenty"), LOCTEXT("NodePlenty", "Season of plenty"), LOCTEXT("NodePlentyDesc", "Everything grows back faster in a region for 3 minutes."), Nature::Power, 60, FText::GetEmpty());
			N.Branch = EEvoResearchBranch::Divine;
			N.Tools.Add(Tool(TEXT("DA_Tool_Plenty")));
			N.Discovery.Sentence = LOCTEXT("NodePlentyHow", "Opens with the first objective completed.");
			N.Discovery.Objectives = 1;
		}
		{
			FEvoResearchNode& N = Node(TEXT("Manna"), LOCTEXT("NodeManna", "Manna"), LOCTEXT("NodeMannaDesc", "Feeds every animal of a zone, hunters and grazers alike."), Nature::Power, 60, FText::GetEmpty());
			N.Branch = EEvoResearchBranch::Divine;
			N.Tools.Add(Tool(TEXT("DA_Tool_Manna")));
			N.Discovery.Sentence = LOCTEXT("NodeMannaHow", "Opens after a species disappears.");
			N.Discovery.bEvent = true;
			N.Discovery.Event = EEvoEventType::Extinction;
		}
		// Nodes of later versions (body graph...): the same code upgrades trees made before them when they load.
		Tree->Upgrade();
		SaveAsset(Tree);
	}

	// Levers of the world (phase 7E-3): planetary nodes that open their tools, appended to trees made before them (an Id already
	// there is never touched: owner edits are kept). Each opens on a discovery possible without its tool, or after two objectives.
	// No room added: they give tools, the capacity of the planet stays that of the other nodes.
	{
		auto FindTool = [&Powers](const TCHAR* Asset) -> UEvoPowerDefinition*
		{
			for (UEvoPowerDefinition* Power : Powers) { if (Power && Power->GetName() == Asset) { return Power; } }
			return nullptr;
		};
		bool bChanged = false;
		auto Planetary = [&](const TCHAR* Id, const FText& Name, const FText& Text, std::initializer_list<const TCHAR*> Tools, const FText& How,
			EEvoEventType Event, FName Subject, int32 Biome)
		{
			if (Tree->FindNode(Id)) { return; }
			FEvoResearchNode& N = Tree->Nodes.AddDefaulted_GetRef();
			N.Id = Id;
			N.DisplayName = Name;
			N.Description = Text;
			N.Branch = EEvoResearchBranch::Planetary;
			N.Nature = EEvoResearchNature::Habitat;
			N.Capacity = 0;
			for (const TCHAR* Asset : Tools) { if (UEvoPowerDefinition* Power = FindTool(Asset)) { N.Tools.Add(Power); } }
			N.Discovery.Sentence = How;
			N.Discovery.bEvent = true;
			N.Discovery.Event = Event;
			N.Discovery.Subject = Subject;
			N.Discovery.Biome = Biome;
			N.Discovery.Objectives = 2;
			bChanged = true;
		};
		Planetary(TEXT("Winds"), LOCTEXT("NodeWinds", "Winds"), LOCTEXT("NodeWindsDesc", "Shelter a valley from the wind or open a corridor where it blows harder."),
			{ TEXT("DA_Tool_Wind") }, LOCTEXT("NodeWindsHow", "Opens with the first glide, or after two objectives."), EEvoEventType::Innovation, TEXT("Gliding"), -1);
		Planetary(TEXT("Weather"), LOCTEXT("NodeWeather", "Weather"), LOCTEXT("NodeWeatherDesc", "Make the skies of a place wetter or clearer for good."),
			{ TEXT("DA_Tool_Weather") }, LOCTEXT("NodeWeatherHow", "Opens when a species settles in the mountains, or after two objectives."), EEvoEventType::Colonization, NAME_None,
			static_cast<int32>(EEvoBiome::Mountain));
		Planetary(TEXT("Grounds"), LOCTEXT("NodeGrounds", "Grounds"), LOCTEXT("NodeGroundsDesc", "Paint sand, rock, dunes, mud or snow, where walking, digging and trails follow the ground."),
			{ TEXT("DA_Tool_Ground") }, LOCTEXT("NodeGroundsHow", "Opens with the first burrows, or after two objectives."), EEvoEventType::Innovation, TEXT("Digging"), -1);
		Planetary(TEXT("Seasons"), LOCTEXT("NodeSeasons", "Sky and seasons"), LOCTEXT("NodeSeasonsDesc", "Tilt the seasons, lengthen or shorten the day and the year of the whole planet."),
			{ TEXT("DA_Tool_Sky") }, LOCTEXT("NodeSeasonsHow", "Opens with the first migration of a herd, or after two objectives."), EEvoEventType::Migration, NAME_None, -1);
		Planetary(TEXT("Signals"), LOCTEXT("NodeSignals", "Noises and scents"), LOCTEXT("NodeSignalsDesc", "Cover the sounds of a place, or lay a scent the wind will carry."),
			{ TEXT("DA_Tool_Noise"), TEXT("DA_Tool_Scent") }, LOCTEXT("NodeSignalsHow", "Opens when hunters live on their hunt, or after two objectives."), EEvoEventType::NewFood, TEXT("Hunting"), -1);
		Planetary(TEXT("HeatSources"), LOCTEXT("NodeHeatSources", "Heat sources"), LOCTEXT("NodeHeatSourcesDesc", "Give off warmth or cold over a place for a while."),
			{ TEXT("DA_Tool_Heat") }, LOCTEXT("NodeHeatSourcesHow", "Opens when a species settles in the tundra, or after two objectives."), EEvoEventType::Colonization, NAME_None,
			static_cast<int32>(EEvoBiome::Tundra));
		if (bChanged) { SaveAsset(Tree); }
	}

	// ---------------------------------------------------------------- Chronicle: firsts, eras, titles
	UEvoChronicleDefinition* Chronicle = NewAsset<UEvoChronicleDefinition>(TEXT("/Game/Data/DA_Chronicle"), bCreated);
	if (bCreated)
	{
		auto On = [](EEvoEventType Type, FName Subject, float Value, int32 Biome)
		{
			FEvoWorldRule Rule;
			Rule.bEvent = true;
			Rule.Event = Type;
			Rule.Subject = Subject;
			Rule.Value = Value;
			Rule.Biome = Biome;
			return Rule;
		};
		auto When = [](EEvoWorldMeasure Measure, float Minimum)
		{
			FEvoWorldRule Rule;
			Rule.Measure = Measure;
			Rule.Minimum = Minimum;
			return Rule;
		};
		auto First = [Chronicle](const TCHAR* Id, const FText& Title, const FText& Sentence) -> FEvoFirstDefinition&
		{
			FEvoFirstDefinition& F = Chronicle->Firsts.AddDefaulted_GetRef();
			F.Id = Id;
			F.Title = Title;
			F.Sentence = Sentence;
			return F;
		};
		First(TEXT("Split"), LOCTEXT("FirstSplit", "first new species"), LOCTEXT("FirstSplitText", "Two populations no longer breed together.")).Rule = On(EEvoEventType::Speciation, NAME_None, -1.f, -1);
		First(TEXT("Island"), LOCTEXT("FirstIsland", "first crossing to another land"), LOCTEXT("FirstIslandText", "Life reaches a land it was cut off from.")).Rule = When(EEvoWorldMeasure::Crossings, 1.f);
		First(TEXT("Desert"), LOCTEXT("FirstDesert", "first desert settled"), LOCTEXT("FirstDesertText", "A species lives where water is scarce.")).Rule = On(EEvoEventType::Colonization, NAME_None, -1.f, static_cast<int32>(EEvoBiome::Desert));
		First(TEXT("Tundra"), LOCTEXT("FirstTundra", "first cold land settled"), LOCTEXT("FirstTundraText", "A species lives where the ground freezes.")).Rule = On(EEvoEventType::Colonization, NAME_None, -1.f, static_cast<int32>(EEvoBiome::Tundra));
		First(TEXT("Canopy"), LOCTEXT("FirstCanopy", "first life in the trees"), LOCTEXT("FirstCanopyText", "A species settles above the ground.")).Rule = On(EEvoEventType::Colonization, TEXT("Canopy"), -1.f, -1);
		First(TEXT("Glide"), LOCTEXT("FirstGlide", "first glide"), LOCTEXT("FirstGlideText", "An animal leaves a tree and lands on another.")).Rule = On(EEvoEventType::Innovation, TEXT("Gliding"), -1.f, -1);
		First(TEXT("Swim"), LOCTEXT("FirstSwim", "first swimmers"), LOCTEXT("FirstSwimText", "Life returns to the water.")).Rule = On(EEvoEventType::Innovation, TEXT("Swimming"), -1.f, -1);
		First(TEXT("Dig"), LOCTEXT("FirstDig", "first burrows"), LOCTEXT("FirstDigText", "Life goes underground.")).Rule = On(EEvoEventType::Innovation, TEXT("Digging"), -1.f, -1);
		First(TEXT("Flight"), LOCTEXT("FirstFlight", "first powered flight"), LOCTEXT("FirstFlightText", "A body beats its wings and stays up.")).Rule = On(EEvoEventType::Innovation, TEXT("Flight"), -1.f, -1);
		First(TEXT("Crawl"), LOCTEXT("FirstCrawl", "first body without legs"), LOCTEXT("FirstCrawlText", "A lineage lets go of its legs.")).Rule = On(EEvoEventType::NewTrait, TEXT("Legs"), 0.f, -1);
		First(TEXT("Biped"), LOCTEXT("FirstBiped", "first two-legged body"), LOCTEXT("FirstBipedText", "A lineage stands on a single pair of legs.")).Rule = On(EEvoEventType::NewTrait, TEXT("Legs"), 1.f, -1);
		First(TEXT("Carrion"), LOCTEXT("FirstCarrion", "first scavengers"), LOCTEXT("FirstCarrionText", "The dead feed the living.")).Rule = On(EEvoEventType::NewFood, TEXT("Carcass"), -1.f, -1);
		First(TEXT("Fever"), LOCTEXT("FirstFever", "first epidemic"), LOCTEXT("FirstFeverText", "Fever spreads from herd to herd.")).Rule = On(EEvoEventType::Outbreak, NAME_None, -1.f, -1);
		First(TEXT("Extinction"), LOCTEXT("FirstExtinction", "first extinction"), LOCTEXT("FirstExtinctionText", "A species disappears for good.")).Rule = On(EEvoEventType::Extinction, NAME_None, -1.f, -1);
		First(TEXT("MassDeath"), LOCTEXT("FirstMassDeath", "first mass extinction"), LOCTEXT("FirstMassDeathText", "Three species vanish within five minutes.")).Rule = When(EEvoWorldMeasure::RecentExtinctions, 3.f);
		First(TEXT("Trio"), LOCTEXT("FirstTrio", "first trio of species"), LOCTEXT("FirstTrioText", "Three species share the planet.")).Rule = When(EEvoWorldMeasure::LivingSpecies, 3.f);
		First(TEXT("Hundred"), LOCTEXT("FirstHundred", "first hundred generations"), LOCTEXT("FirstHundredText", "A hundred births in a straight line separate the first animal from the last.")).Rule = When(EEvoWorldMeasure::Generation, 100.f);
		// Milestones of body forms (phase 7D-2): the versioned defaults of the asset add them (old assets get them on load).
		Chronicle->Upgrade();
		{
			FEvoEraDefinition& Era = Chronicle->Eras.AddDefaulted_GetRef();
			Era.Id = TEXT("Pioneers");
			Era.Title = LOCTEXT("EraPioneers", "Age of the pioneers");
			Era.Reason = LOCTEXT("EraPioneersWhy", "A first handful of animals discovers the planet.");
		}
		{
			FEvoEraDefinition& Era = Chronicle->Eras.AddDefaulted_GetRef();
			Era.Id = TEXT("Dying");
			Era.Title = LOCTEXT("EraDying", "Great dying");
			Era.Reason = LOCTEXT("EraDyingWhy", "{0} of the animals alive five minutes ago are gone.");
			Era.Rule = When(EEvoWorldMeasure::PopulationFall, 0.6f);
			Era.bRepeats = true;
			Era.bShare = true;
		}
		{
			FEvoEraDefinition& Era = Chronicle->Eras.AddDefaulted_GetRef();
			Era.Id = TEXT("Renewal");
			Era.Title = LOCTEXT("EraRenewal", "Renewal");
			Era.Reason = LOCTEXT("EraRenewalWhy", "{0} animals live again after the great dying.");
			Era.Rule = When(EEvoWorldMeasure::Individuals, 90.f);
			Era.After = TEXT("Dying");
			Era.bRepeats = true;
		}
		{
			FEvoEraDefinition& Era = Chronicle->Eras.AddDefaulted_GetRef();
			Era.Id = TEXT("Cold");
			Era.Title = LOCTEXT("EraCold", "Age of the cold");
			Era.Reason = LOCTEXT("EraColdWhy", "The planet has lost {0} °C since the beginning.");
			Era.Rule = When(EEvoWorldMeasure::Cooling, 6.f);
		}
		{
			FEvoEraDefinition& Era = Chronicle->Eras.AddDefaulted_GetRef();
			Era.Id = TEXT("Skies");
			Era.Title = LOCTEXT("EraSkies", "Age of the skies");
			Era.Reason = LOCTEXT("EraSkiesWhy", "{0} of the animals live in the air.");
			Era.Rule = When(EEvoWorldMeasure::AirShare, 0.2f);
			Era.bShare = true;
		}
		{
			FEvoEraDefinition& Era = Chronicle->Eras.AddDefaulted_GetRef();
			Era.Id = TEXT("Waters");
			Era.Title = LOCTEXT("EraWaters", "Age of the waters");
			Era.Reason = LOCTEXT("EraWatersWhy", "{0} of the animals live in the sea.");
			Era.Rule = When(EEvoWorldMeasure::WaterShare, 0.3f);
			Era.bShare = true;
		}
		{
			FEvoEraDefinition& Era = Chronicle->Eras.AddDefaulted_GetRef();
			Era.Id = TEXT("Trees");
			Era.Title = LOCTEXT("EraTrees", "Age of the trees");
			Era.Reason = LOCTEXT("EraTreesWhy", "{0} of the animals live in the trees.");
			Era.Rule = When(EEvoWorldMeasure::CanopyShare, 0.3f);
			Era.bShare = true;
		}
		{
			FEvoEraDefinition& Era = Chronicle->Eras.AddDefaulted_GetRef();
			Era.Id = TEXT("Hunters");
			Era.Title = LOCTEXT("EraHunters", "Age of the hunters");
			Era.Reason = LOCTEXT("EraHuntersWhy", "Hunters make up {0} of the living.");
			Era.Rule = When(EEvoWorldMeasure::HunterShare, 0.08f);
			Era.bShare = true;
		}
		{
			FEvoEraDefinition& Era = Chronicle->Eras.AddDefaulted_GetRef();
			Era.Id = TEXT("Lineages");
			Era.Title = LOCTEXT("EraLineages", "Age of the lineages");
			Era.Reason = LOCTEXT("EraLineagesWhy", "{0} species share the planet.");
			Era.Rule = When(EEvoWorldMeasure::LivingSpecies, 4.f);
		}
		{
			FEvoEraDefinition& Era = Chronicle->Eras.AddDefaulted_GetRef();
			Era.Id = TEXT("Herds");
			Era.Title = LOCTEXT("EraHerds", "Age of the herds");
			Era.Reason = LOCTEXT("EraHerdsWhy", "{0} animals now walk the planet.");
			Era.Rule = When(EEvoWorldMeasure::Individuals, 150.f);
		}
		auto Title = [Chronicle](const TCHAR* Id, const FText& Name, EEvoSpeciesMeasure Measure, float Minimum, const FText& Record)
		{
			FEvoTitleDefinition& T = Chronicle->Titles.AddDefaulted_GetRef();
			T.Id = Id;
			T.Title = Name;
			T.Measure = Measure;
			T.Minimum = Minimum;
			T.Record = Record;
		};
		Title(TEXT("Multitude"), LOCTEXT("TitleMultitude", "The multitude"), EEvoSpeciesMeasure::PeakPopulation, 100.f, LOCTEXT("TitleMultitudeRecord", "{0} animals at its height"));
		Title(TEXT("Elder"), LOCTEXT("TitleElder", "The elder"), EEvoSpeciesMeasure::Lifetime, 10.f, LOCTEXT("TitleElderRecord", "{0} minutes of existence"));
		Title(TEXT("Mother"), LOCTEXT("TitleMother", "Mother of species"), EEvoSpeciesMeasure::Daughters, 1.f, LOCTEXT("TitleMotherRecord", "{0} daughter {0}|plural(one=species,other=species)"));
		Title(TEXT("Voyager"), LOCTEXT("TitleVoyager", "The voyagers"), EEvoSpeciesMeasure::Crossings, 3.f, LOCTEXT("TitleVoyagerRecord", "{0} arrivals on other lands"));
		Title(TEXT("Nomad"), LOCTEXT("TitleNomad", "The nomads"), EEvoSpeciesMeasure::Migrations, 3.f, LOCTEXT("TitleNomadRecord", "{0} migrations"));
		Title(TEXT("Settler"), LOCTEXT("TitleSettler", "The settlers"), EEvoSpeciesMeasure::Biomes, 4.f, LOCTEXT("TitleSettlerRecord", "{0} kinds of lands settled"));
		Title(TEXT("Frost"), LOCTEXT("TitleFrost", "Daughters of the frost"), EEvoSpeciesMeasure::Cold, 10.f, LOCTEXT("TitleFrostRecord", "endures {0} °C below zero"));
		Title(TEXT("Sun"), LOCTEXT("TitleSun", "Daughters of the sun"), EEvoSpeciesMeasure::Heat, 42.f, LOCTEXT("TitleSunRecord", "endures {0} °C"));
		Title(TEXT("Glider"), LOCTEXT("TitleGlider", "The gliders"), EEvoSpeciesMeasure::Glides, 5.f, LOCTEXT("TitleGliderRecord", "{0} glides"));
		Title(TEXT("Gourmet"), LOCTEXT("TitleGourmet", "The gourmets"), EEvoSpeciesMeasure::Foods, 4.f, LOCTEXT("TitleGourmetRecord", "{0} foods adopted"));
		SaveAsset(Chronicle);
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

		// Planets proposed when a game is created.
		auto Start = [Prototype](const TCHAR* Id, const FText& Name, const FText& Description) -> FEvoStartWorld&
		{
			FEvoStartWorld& World = Prototype->Starts.AddDefaulted_GetRef();
			World.Id = Id;
			World.Name = Name;
			World.Description = Description;
			World.Planet = Prototype->Planet;
			return World;
		};
		Start(TEXT("Generated"), LOCTEXT("WorldGenerated", "Generated planet"), LOCTEXT("WorldGeneratedText", "Seas, mountains and plains drawn from the seed. One herd of herbivores waits on a good pasture."));
		FEvoStartWorld& Plain = Start(TEXT("Plain"), LOCTEXT("WorldPlain", "Plain"), LOCTEXT("WorldPlainText", "One great flat land with a few shallow seas: no mountain holds anyone back. The relief is yours to draw."));
		Plain.Planet.OceanCoverage = 0.16f;
		Plain.Planet.RidgeStrength = 0.f;
		Plain.Planet.LandHeight = 0.16f;
		Plain.Planet.NoiseFrequency = 1.6f;
		Plain.Planet.HumidityScale = 1.f;
		FEvoStartWorld& Ocean = Start(TEXT("Ocean"), LOCTEXT("WorldOcean", "Ocean"), LOCTEXT("WorldOceanText", "Water everywhere, deep or shallow. Raise the sea floor, or lower the sea, and choose who will live there."));
		Ocean.Planet.OceanCoverage = 1.f;
		Ocean.Planet.HumidityScale = 1.f;
		Ocean.bHasLand = false;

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

		for (int32 Index = 0; Index < Powers.Num(); ++Index)
		{
			(Index < NumLevelPowers ? Prototype->Powers : Prototype->Palette).Add(Powers[Index]);
		}
		Prototype->ResearchTree = Tree;
		Prototype->Chronicle = Chronicle;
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
		AddHint(LOCTEXT("AdviceLake", "Life needs water. Open Land, take Dig, then hold the left button on dry land to make a lake: the shores turn green."), 14.f, 0, 13.f);
		AddHint(LOCTEXT("AdvicePlants", "In Plants, Sow feeds the herds; in Climate, Rain makes the grass grow. ×10 makes time go faster."), 32.f, 0, 12.f);
		AddHint(LOCTEXT("AdviceLenses", "The lenses, at the bottom right, show temperature, moisture, altitude... Each one is a pressure your creatures must adapt to."), 60.f, 0, 12.f);
		AddHint(LOCTEXT("AdvicePredators", "Feeling bold? In Animals, release predators: the herds may gain speed, sight and horns, or vanish. The rays make mutations more frequent."), 95.f, 0, 14.f);
		AddHint(LOCTEXT("AdviceCold", "The great cold is coming: the whole planet cools down. In Climate, cool the places where your creatures live to speed up the selection of thick furs, or warm a refuge if they suffer too much."), 3.f, 1, 16.f);
		AddHint(LOCTEXT("ColdTip", "Check the actual temperature on the map. Young must be born in the cold after this challenge begins and reach adulthood there."), 30.f, 1, 14.f);
		AddHint(LOCTEXT("AdviceTwins", "Try the Twins in the Lab. Water one of the two shores, then compare the groups from the page of their species."), 46.f, 0, 12.f);
		SaveAsset(Prototype);
	}
	else
	{
		// Advice written for the former bar and its number keys. A sentence changed by hand is kept.
		const TPair<const TCHAR*, FText> Rewritten[] = {
			{ TEXT("Life needs water: press 1 (Dig)"), LOCTEXT("AdviceLake", "Life needs water. Open Land, take Dig, then hold the left button on dry land to make a lake: the shores turn green.") },
			{ TEXT("Press 7 to sow plants"), LOCTEXT("AdvicePlants", "In Plants, Sow feeds the herds; in Climate, Rain makes the grass grow. ×10 makes time go faster.") },
			{ TEXT("The maps (bottom right)"), LOCTEXT("AdviceLenses", "The lenses, at the bottom right, show temperature, moisture, altitude... Each one is a pressure your creatures must adapt to.") },
			{ TEXT("Feeling bold? Release predators (9)"), LOCTEXT("AdvicePredators", "Feeling bold? In Animals, release predators: the herds may gain speed, sight and horns, or vanish. The rays make mutations more frequent.") },
			{ TEXT("The great cold is coming: the whole planet cools down. Cool the zones where your creatures live (3)"), LOCTEXT("AdviceCold", "The great cold is coming: the whole planet cools down. In Climate, cool the places where your creatures live to speed up the selection of thick furs, or warm a refuge if they suffer too much.") },
			{ TEXT("Try Twin colonies in the Lab. Water one shore and compare the groups in the species inspector"), LOCTEXT("AdviceTwins", "Try the Twins in the Lab. Water one of the two shores, then compare the groups from the page of their species.") } };
		bool bChanged = false;
		for (FEvoTutorialHint& Hint : Prototype->Hints)
		{
			const FString* Source = FTextInspector::GetSourceString(Hint.Text);
			for (const TPair<const TCHAR*, FText>& Pair : Rewritten) { if (Source && Source->StartsWith(Pair.Key)) { Hint.Text = Pair.Value; bChanged = true; break; } }
		}
		if (bChanged) { SaveAsset(Prototype); }
	}

	// ---------------------------------------------------------------- Challenges: each one is a level with its own rules
	auto MakeChallenge = [&](const TCHAR* Name, const FText& Title, const FText& Description, TFunctionRef<void(UEvoLevelDefinition*, FEvoSpeciesSpawn&)> Fill)
	{
		UEvoLevelDefinition* Level = NewAsset<UEvoLevelDefinition>(*FString::Printf(TEXT("/Game/Data/Levels/DA_Challenge_%s"), Name), bCreated);
		if (!bCreated) { return; }
		Level->Title = Title;
		Level->Description = Description;
		Level->Challenge.bEnabled = true;
		Level->bFreeEditing = false;
		Level->bEnergyFollowsPlanetTime = true;
		Level->EnergyPerSpeciesPerMinute = 1.f;
		Level->EnergyRegenPerSecond = 0.15f;
		Level->ResearchTree = Tree;
		Level->Chronicle = Chronicle;
		FEvoSpeciesSpawn& Founders = Level->InitialSpecies.AddDefaulted_GetRef();
		Founders.Archetype = Herbivore;
		Founders.Genome = Genome->MakeGenome({ {TEXT("Size"), 0.4f}, {TEXT("Speed"), 0.4f}, {TEXT("Vision"), 0.35f}, {TEXT("ColdTolerance"), 0.22f}, {TEXT("HeatTolerance"), 0.3f},
			{TEXT("Metabolism"), 0.5f}, {TEXT("DroughtTolerance"), 0.22f}, {TEXT("LungCapacity"), 0.15f}, {TEXT("Fertility"), 0.25f}, {TEXT("Defense"), 0.1f} }, 2, 0.93f);
		Founders.Count = 22;
		Founders.SpreadRadius = 2.5f;
		Fill(Level, Founders);
		SaveAsset(Level);
	};
	// Tools of a challenge: all those of the sandbox except the ones it forbids.
	auto GiveTools = [&](UEvoLevelDefinition* Level, TConstArrayView<const TCHAR*> Forbidden)
	{
		for (int32 Index = 0; Index < Powers.Num(); ++Index)
		{
			const bool bForbidden = Forbidden.ContainsByPredicate([&](const TCHAR* Name) { return Powers[Index]->GetName() == Name; });
			if (!bForbidden) { (Index < NumLevelPowers ? Level->Powers : Level->Palette).Add(Powers[Index]); }
		}
	};
	MakeChallenge(TEXT("Archipelago"), LOCTEXT("ArchipelagoTitle", "The archipelago"), LOCTEXT("ArchipelagoText", "Scattered islands, one herd on one of them. Carry life from shore to shore, then let distance do its work until species are born."),
		[&](UEvoLevelDefinition* Level, FEvoSpeciesSpawn&)
		{
			Level->Seed = 4242;
			Level->Planet = Prototype->Planet;
			Level->Planet.OceanCoverage = 0.66f;
			Level->Planet.NoiseFrequency = 2.1f;
			Level->Planet.HumidityScale = 1.f;
			Level->Challenge.MinutesLimit = 60.f;
			Level->Challenge.MaxResearchChoices = 5;
			Level->Challenge.Notes = { LOCTEXT("ArchipelagoNote", "Species you release do not count: they must be born here."), LOCTEXT("ArchipelagoSea", "The level of the sea cannot be changed.") };
			Level->StartingEnergy = 50.f;
			GiveTools(Level, { TEXT("DA_Tool_SeaLevel") });
			UEvoObjective_Lands* Lands = NewObject<UEvoObjective_Lands>(Level);
			Lands->RequiredLands = 3;
			Lands->MinAnimals = 10;
			Lands->EnergyReward = 30.f;
			Lands->Description = LOCTEXT("ArchipelagoLands", "Settle three separate lands, ten animals on each");
			Level->Objectives.Add(Lands);
			UEvoObjective_BornSpecies* Born = NewObject<UEvoObjective_BornSpecies>(Level);
			Born->RequiredSpecies = 2;
			Born->MinMembers = 12;
			Born->Description = LOCTEXT("ArchipelagoSpecies", "Two species born here and alive together, twelve members each");
			Level->Objectives.Add(Born);
		});
	MakeChallenge(TEXT("Glaciation"), LOCTEXT("GlaciationTitle", "The long winter"), LOCTEXT("GlaciationText", "The planet loses almost a degree each minute, and nothing will warm it again. Prepare bodies and refuges before the cold reaches the last pastures."),
		[&](UEvoLevelDefinition* Level, FEvoSpeciesSpawn&)
		{
			Level->Seed = 64352;
			Level->Planet = Prototype->Planet;
			Level->Planet.TemperatureDriftPerMinute = -0.9f;
			Level->Planet.MaxTemperatureDrift = 24.f;
			Level->Challenge.MinutesLimit = 30.f;
			Level->Challenge.MaxResearchChoices = 4;
			Level->Challenge.Notes = { LOCTEXT("GlaciationNote", "No tool warms the planet: neither the climate brush nor the springs.") };
			Level->StartingEnergy = 50.f;
			GiveTools(Level, { TEXT("DA_Power_Heat"), TEXT("DA_Tool_Climate"), TEXT("DA_Tool_HotSpring"), TEXT("DA_Tool_Heat"), TEXT("DA_Power_Life"), TEXT("DA_Power_Pair") });
			UEvoObjective_Endure* Endure = NewObject<UEvoObjective_Endure>(Level);
			Endure->Minutes = 30.f;
			Endure->MinAnimals = 40;
			Endure->Description = LOCTEXT("GlaciationGoal", "Forty animals alive when the thirtieth minute comes");
			Level->Objectives.Add(Endure);
		});
	MakeChallenge(TEXT("Refuge"), LOCTEXT("RefugeTitle", "The last refuge"), LOCTEXT("RefugeText", "A hot, dry planet and sixteen animals, the last of their lineage, with hunters on their trail. No other herd will be released."),
		[&](UEvoLevelDefinition* Level, FEvoSpeciesSpawn& Founders)
		{
			Level->Seed = 8919;
			Level->Planet = Prototype->Planet;
			Level->Planet.HumidityScale = 0.7f;
			Level->Planet.GlobalTemperatureOffset = 4.f;
			Level->Challenge.MinutesLimit = 25.f;
			Level->Challenge.MaxResearchChoices = 3;
			Level->Challenge.bLineageMustSurvive = true;
			Level->Challenge.Notes = { LOCTEXT("RefugeNote", "No animal can be released, and nothing feeds them by hand.") };
			Level->StartingEnergy = 40.f;
			GiveTools(Level, { TEXT("DA_Power_Life"), TEXT("DA_Power_Predators"), TEXT("DA_Power_Pair"), TEXT("DA_Tool_Manna") });
			Founders.Count = 16;
			FEvoSpeciesSpawn& Hunters = Level->InitialSpecies.AddDefaulted_GetRef();
			Hunters.Archetype = Carnivore;
			Hunters.Genome = Genome->MakeGenome(Carnivore->FounderGenes, 2, 0.06f);
			Hunters.Count = 2;
			UEvoObjective_Endure* Endure = NewObject<UEvoObjective_Endure>(Level);
			Endure->Minutes = 25.f;
			Endure->MinAnimals = 75;
			Endure->bFirstLineage = true;
			Endure->Description = LOCTEXT("RefugeGoal", "Seventy-five descendants of the first herd at the twenty-fifth minute");
			Level->Objectives.Add(Endure);
		});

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

	// The pages of a new planet and of the challenges (interface 4.5): two more worlds, a few words for each, the sentence and the picture of each challenge.
	// What the owner has written or taken out stays as it is.
	if (Prototype && Prototype->StartsVersion < 1)
	{
		auto Tell = [Prototype](const TCHAR* Id, const TCHAR* Before, const FText& Name, const FText& Brief)
		{
			FEvoStartWorld* World = Prototype->Starts.FindByPredicate([Id](const FEvoStartWorld& W) { return W.Id == Id; });
			if (!World) { return; }
			const FString* Source = FTextInspector::GetSourceString(World->Name);
			if (Source && *Source == Before) { World->Name = Name; }
			if (World->Brief.IsEmpty()) { World->Brief = Brief; }
		};
		Tell(TEXT("Generated"), TEXT("Generated planet"), LOCTEXT("WorldInland", "Inland sea"), LOCTEXT("BriefInland", "dry lands"));
		Tell(TEXT("Plain"), TEXT("Plain"), LOCTEXT("WorldPlains", "Great plains"), LOCTEXT("BriefPlains", "grass everywhere"));
		Tell(TEXT("Ocean"), TEXT("Ocean"), LOCTEXT("WorldOcean", "Ocean"), LOCTEXT("BriefOcean", "every land to raise"));
		auto Add = [Prototype](const TCHAR* Id, const FText& Name, const FText& Brief, const FText& Description) -> FEvoStartWorld&
		{
			// Before the ocean, the last of them.
			const int32 Ocean = Prototype->Starts.IndexOfByPredicate([](const FEvoStartWorld& W) { return W.Id == TEXT("Ocean"); });
			FEvoStartWorld World;
			World.Id = Id;
			World.Name = Name;
			World.Brief = Brief;
			World.Description = Description;
			World.Planet = Prototype->Planet;
			return Prototype->Starts[Prototype->Starts.Insert(World, Ocean == INDEX_NONE ? Prototype->Starts.Num() : Ocean)];
		};
		if (!Prototype->FindStart(TEXT("Archipelago")))
		{
			FEvoStartWorld& Isles = Add(TEXT("Archipelago"), LOCTEXT("WorldIsles", "Archipelago"), LOCTEXT("BriefIsles", "islands far apart"), LOCTEXT("WorldIslesText", "Islands scattered over a wide sea, and one herd on one of them. The others wait for those who will cross."));
			Isles.Planet.OceanCoverage = 0.66f;
			Isles.Planet.NoiseFrequency = 2.1f;
			Isles.Planet.HumidityScale = 1.f;
		}
		if (!Prototype->FindStart(TEXT("IceCap")))
		{
			FEvoStartWorld& Cap = Add(TEXT("IceCap"), LOCTEXT("WorldCap", "Ice cap"), LOCTEXT("BriefCap", "the cold rules"), LOCTEXT("WorldCapText", "Ice comes down from the poles onto the plains. Life keeps to the middle of the planet, and will owe much to the cold."));
			Cap.Planet.GlobalTemperatureOffset = -10.f;
		}
		Prototype->StartsVersion = 1;
		SaveAsset(Prototype);
	}
	{
		struct FPoster { const TCHAR* Name; FText Brief; FText Handicap; FText WonTitle; FText WonLine; };
		const FPoster Posters[] = {
			{ TEXT("Glaciation"), LOCTEXT("GlaciationBrief", "Almost a degree lost each minute, and nothing to warm the planet again."), LOCTEXT("GlaciationHandicap", "no tool of warmth"),
				LOCTEXT("GlaciationWon", "The cold did not win"), LOCTEXT("GlaciationWonLine", "animals came through the long winter.") },
			{ TEXT("Archipelago"), LOCTEXT("ArchipelagoBrief", "Scattered islands, a single herd. Carry life from shore to shore, distance will do the rest."), LOCTEXT("ArchipelagoHandicap", "the sea cannot be moved"),
				LOCTEXT("ArchipelagoWon", "Life has reached the islands"), LOCTEXT("ArchipelagoWonLine", "species were born here.") },
			{ TEXT("Refuge"), LOCTEXT("RefugeBrief", "Sixteen animals, the last of their lineage, on a burning planet. Two hunters are after them."), LOCTEXT("RefugeHandicap", "no herd to release"),
				LOCTEXT("RefugeWon", "The lineage goes on"), LOCTEXT("RefugeWonLine", "descendants of the first sixteen.") } };
		for (const FPoster& One : Posters)
		{
			const FString Path = FString::Printf(TEXT("/Game/Data/Levels/DA_Challenge_%s"), One.Name);
			UEvoLevelDefinition* Level = AssetExists(*Path) ? LoadAsset<UEvoLevelDefinition>(*Path) : nullptr;
			if (!Level) { continue; }
			bool bChanged = false;
			if (Level->Brief.IsEmpty()) { Level->Brief = One.Brief; bChanged = true; }
			if (Level->Challenge.Handicap.IsEmpty()) { Level->Challenge.Handicap = One.Handicap; bChanged = true; }
			if (Level->Challenge.WonTitle.IsEmpty()) { Level->Challenge.WonTitle = One.WonTitle; bChanged = true; }
			if (Level->Challenge.WonLine.IsEmpty()) { Level->Challenge.WonLine = One.WonLine; bChanged = true; }
			const FString Picture = FString::Printf(TEXT("/Game/UI/Posters/T_Poster_%s"), One.Name);
			if (Level->Poster.IsNull() && AssetExists(*Picture)) { Level->Poster = LoadAsset<UTexture2D>(*Picture); bChanged = true; }
			if (bChanged) { SaveAsset(Level); }
		}
	}

	// Levers of the world (phase 7E-3) in the palettes of levels made before them: the sandbox and the challenges, minus what a
	// challenge forbids (no heat source in the long winter, where no tool warms the planet). Tools already there are kept.
	{
		static const TCHAR* Levers[] = { TEXT("DA_Tool_Sky"), TEXT("DA_Tool_Wind"), TEXT("DA_Tool_Weather"), TEXT("DA_Tool_Ground"), TEXT("DA_Tool_Noise"), TEXT("DA_Tool_Scent"), TEXT("DA_Tool_Heat") };
		struct FLevelLevers { const TCHAR* Path; const TCHAR* Forbidden; };
		const FLevelLevers Levels[] = {
			{ TEXT("/Game/Data/Levels/DA_Level_Prototype"), nullptr },
			{ TEXT("/Game/Data/Levels/DA_Challenge_Archipelago"), nullptr },
			{ TEXT("/Game/Data/Levels/DA_Challenge_Glaciation"), TEXT("DA_Tool_Heat") },
			{ TEXT("/Game/Data/Levels/DA_Challenge_Refuge"), nullptr } };
		for (const FLevelLevers& Entry : Levels)
		{
			UEvoLevelDefinition* Level = AssetExists(Entry.Path) ? LoadAsset<UEvoLevelDefinition>(Entry.Path) : nullptr;
			if (!Level) { continue; }
			bool bChanged = false;
			for (const TCHAR* Name : Levers)
			{
				UEvoPowerDefinition* const* Tool = Powers.FindByPredicate([Name](const UEvoPowerDefinition* P) { return P && P->GetName() == Name; });
				const bool bHas = Level->Palette.ContainsByPredicate([Name](const UEvoPowerDefinition* P) { return P && P->GetName() == Name; })
					|| Level->Powers.ContainsByPredicate([Name](const UEvoPowerDefinition* P) { return P && P->GetName() == Name; });
				const bool bForbidden = Entry.Forbidden && FCString::Strcmp(Entry.Forbidden, Name) == 0;
				if (!Tool || bHas || bForbidden) { continue; }
				Level->Palette.Add(*Tool);
				bChanged = true;
			}
			if (bChanged) { SaveAsset(Level); }
		}
	}

	// Creature pieces and gaits made in Blender, set again on the visual sets (which may just have been regenerated).
	if (!ShouldBuild(TEXT("Creatures")))
	{
		BuildCreatureArt(false);
	}
}

#undef LOCTEXT_NAMESPACE
