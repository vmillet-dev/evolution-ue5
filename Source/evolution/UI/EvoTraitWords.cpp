// Evolution — assets of a body and their price.

#include "UI/EvoTraitWords.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSimulationSubsystem.h"

#define LOCTEXT_NAMESPACE "EvoTraits"

namespace
{
	struct FWords { FText Name, Gain, Price; };
	/** Up, Down: the gene above or below the body it is compared with; for a structure, more or less of it. */
	struct FBoth { FWords Up, Down; };

	const TMap<FName, FBoth>& GetTable()
	{
		static TMap<FName, FBoth> Table;
		if (!Table.IsEmpty()) { return Table; }
		const FText Grass = LOCTEXT("PriceGrass", "digests grass less well"), Upkeep = LOCTEXT("PriceUpkeep", "costs energy every day");
		auto Add = [](const TCHAR* Id, FWords Up, FWords Down = FWords()) { Table.Add(Id, { MoveTemp(Up), MoveTemp(Down) }); };
		Add(TEXT("Size"), { LOCTEXT("SizeUp", "Large body"), LOCTEXT("SizeUpGain", "long reserves"), LOCTEXT("SizeUpPrice", "eats a lot") }, { LOCTEXT("SizeDown", "Small body"), LOCTEXT("SizeDownGain", "lives on little"), LOCTEXT("SizeDownPrice", "soon runs out") });
		Add(TEXT("Speed"), { LOCTEXT("SpeedUp", "Strong muscles"), LOCTEXT("SpeedUpGain", "moves fast"), LOCTEXT("SpeedUpPrice", "burns more energy") }, { LOCTEXT("SpeedDown", "Slight muscles"), LOCTEXT("SpeedDownGain", "burns little"), LOCTEXT("SpeedDownPrice", "flees slowly") });
		Add(TEXT("Vision"), { LOCTEXT("VisionUp", "Large eyes"), LOCTEXT("VisionUpGain", "sees far"), Upkeep }, { LOCTEXT("VisionDown", "Small eyes"), LOCTEXT("VisionDownGain", "cheap to feed"), LOCTEXT("VisionDownPrice", "sees danger late") });
		Add(TEXT("ColdTolerance"), { LOCTEXT("ColdUp", "Thick coat"), LOCTEXT("ColdUpGain", "stands the cold"), LOCTEXT("ColdUpPrice", "suffers from the heat") }, { LOCTEXT("ColdDown", "Thin coat"), LOCTEXT("ColdDownGain", "costs little"), LOCTEXT("ColdDownPrice", "feels the cold") });
		Add(TEXT("HeatTolerance"), { LOCTEXT("HeatUp", "Large ears"), LOCTEXT("HeatUpGain", "sheds its heat"), LOCTEXT("HeatUpPrice", "fragile in the cold") }, { LOCTEXT("HeatDown", "Small ears"), LOCTEXT("HeatDownGain", "keeps its heat"), LOCTEXT("HeatDownPrice", "suffers from the heat") });
		Add(TEXT("Metabolism"), { LOCTEXT("MetaUp", "Fast blood"), LOCTEXT("MetaUpGain", "grows and moves fast"), LOCTEXT("MetaUpPrice", "a short and hungry life") }, { LOCTEXT("MetaDown", "Slow blood"), LOCTEXT("MetaDownGain", "a long and thrifty life"), LOCTEXT("MetaDownPrice", "slow to grow") });
		Add(TEXT("DroughtTolerance"), { LOCTEXT("DryUp", "Hump of fat"), LOCTEXT("DryUpGain", "stands dry lands"), LOCTEXT("DryUpPrice", "heavy to carry") });
		Add(TEXT("LungCapacity"), { LOCTEXT("LungUp", "Broad chest"), LOCTEXT("LungUpGain", "breathes on the peaks"), Upkeep });
		Add(TEXT("Fertility"), { LOCTEXT("FertUp", "Large litters"), LOCTEXT("FertUpGain", "many young"), LOCTEXT("FertUpPrice", "each one born weaker") }, { LOCTEXT("FertDown", "Few young"), LOCTEXT("FertDownGain", "sturdy from birth"), LOCTEXT("FertDownPrice", "a family that grows slowly") });
		Add(TEXT("Defense"), { LOCTEXT("DefUp", "Thick hide"), LOCTEXT("DefUpGain", "repels hunters"), LOCTEXT("DefUpPrice", "heavier, slower") });
		Add(TEXT("Climbing"), { LOCTEXT("ClimbUp", "Grasping feet"), LOCTEXT("ClimbUpGain", "climbs into the trees"), LOCTEXT("ClimbUpPrice", "walks more slowly") });
		Add(TEXT("FruitDiet"), { LOCTEXT("FruitUp", "Gut for fruit"), LOCTEXT("FruitUpGain", "feeds on fruit"), Grass });
		Add(TEXT("Scavenging"), { LOCTEXT("ScavUp", "Strong stomach"), LOCTEXT("ScavUpGain", "eats carcasses"), Grass });
		Add(TEXT("Browsing"), { LOCTEXT("BrowseUp", "Long jaw"), LOCTEXT("BrowseUpGain", "feeds on leaves"), Grass });
		Add(TEXT("Insectivory"), { LOCTEXT("InsectUp", "Thin snout"), LOCTEXT("InsectUpGain", "catches insects"), Grass });
		Add(TEXT("Granivory"), { LOCTEXT("SeedUp", "Hard beak"), LOCTEXT("SeedUpGain", "cracks seeds"), Grass });
		Add(TEXT("Lichenivory"), { LOCTEXT("LichenUp", "Scraping jaw"), LOCTEXT("LichenUpGain", "eats the lichens of the rocks"), Grass });
		Add(TEXT("Fungivory"), { LOCTEXT("FungiUp", "Barbels"), LOCTEXT("FungiUpGain", "finds mushrooms"), Grass });
		Add(TEXT("Succulence"), { LOCTEXT("CactusUp", "Leathery lips"), LOCTEXT("CactusUpGain", "chews cacti"), Grass });
		Add(TEXT("Algivory"), { LOCTEXT("AlgaeUp", "Gut for algae"), LOCTEXT("AlgaeUpGain", "feeds on algae"), Grass });
		Add(TEXT("Proportions"), { LOCTEXT("LegUp", "Long legs"), LOCTEXT("LegUpGain", "long strides"), LOCTEXT("LegUpPrice", "every step costs more") }, { LOCTEXT("LegDown", "Short legs"), LOCTEXT("LegDownGain", "slips into water and burrows"), LOCTEXT("LegDownPrice", "short strides") });
		Add(TEXT("BodyLength"), { LOCTEXT("TrunkUp", "Long trunk"), LOCTEXT("TrunkUpGain", "swims and crawls better"), LOCTEXT("TrunkUpPrice", "heavier, loses its heat") });
		Add(TEXT("NeckLength"), { LOCTEXT("NeckUp", "Long neck"), LOCTEXT("NeckUpGain", "reaches the high leaves"), LOCTEXT("NeckUpPrice", "is spotted from afar") });
		Add(TEXT("TailLength"), { LOCTEXT("TailUp", "Long tail"), LOCTEXT("TailUpGain", "keeps its balance"), LOCTEXT("TailUpPrice", "one more weight to feed") });
		Add(TEXT("Fur"), { LOCTEXT("FurUp", "Dense fur"), LOCTEXT("FurUpGain", "keeps warm"), LOCTEXT("FurUpPrice", "suffers from the heat") }, { LOCTEXT("FurDown", "Bare skin"), LOCTEXT("FurDownGain", "stays cool"), LOCTEXT("FurDownPrice", "feels the cold") });
		Add(TEXT("Pigment"), { LOCTEXT("PigmentUp", "Dark coat"), LOCTEXT("PigmentUpGain", "warms up in the sun"), LOCTEXT("PigmentUpPrice", "suffers from the heat") }, { LOCTEXT("PigmentDown", "Pale coat"), LOCTEXT("PigmentDownGain", "stays cool in the sun"), LOCTEXT("PigmentDownPrice", "feels the cold") });
		Add(TEXT("Sociability"), { LOCTEXT("SocialUp", "Lives in company"), LOCTEXT("SocialUpGain", "seldom alone"), LOCTEXT("SocialUpPrice", "shares its food") });
		Add(TEXT("Caution"), { LOCTEXT("CautionUp", "Wary"), LOCTEXT("CautionUpGain", "keeps away from hunters"), LOCTEXT("CautionUpPrice", "explores little") }, { LOCTEXT("CautionDown", "Bold"), LOCTEXT("CautionDownGain", "explores more"), LOCTEXT("CautionDownPrice", "sees hunters close up") });
		Add(TEXT("Aggression"), { LOCTEXT("AggressionUp", "Combative"), LOCTEXT("AggressionUpGain", "dares more"), LOCTEXT("AggressionUpPrice", "gets into danger") }, { LOCTEXT("AggressionDown", "Peaceful"), LOCTEXT("AggressionDownGain", "stays out of danger"), LOCTEXT("AggressionDownPrice", "hunts late, flees early") });
		Add(TEXT("Immunity"), { LOCTEXT("ImmuneUp", "Strong defences"), LOCTEXT("ImmuneUpGain", "resists illness"), Upkeep });
		Add(TEXT("Thermoregulation"), { LOCTEXT("WarmUp", "Warm blood"), LOCTEXT("WarmUpGain", "active in the cold"), LOCTEXT("WarmUpPrice", "always hungrier") }, { LOCTEXT("WarmDown", "Cold blood"), LOCTEXT("WarmDownGain", "lives on little"), LOCTEXT("WarmDownPrice", "slow in the cold") });
		Add(TEXT("Legs"), { LOCTEXT("LegsUp", "More legs"), LOCTEXT("LegsUpGain", "a firm grip"), Upkeep }, { LOCTEXT("LegsDown", "Fewer legs"), LOCTEXT("LegsDownGain", "less to feed"), LOCTEXT("LegsDownPrice", "less sure on its feet") });
		Add(TEXT("Membrane"), { LOCTEXT("MembraneUp", "Fold of skin"), LOCTEXT("MembraneUpGain", "carries it in the air"), LOCTEXT("MembraneUpPrice", "costs energy on the ground too") });
		Add(TEXT("Tail"), { LOCTEXT("StrongTail", "Strong tail"), LOCTEXT("StrongTailGain", "swims and balances better"), LOCTEXT("StrongTailPrice", "one more weight to feed") }, { LOCTEXT("NoTail", "No tail"), LOCTEXT("NoTailGain", "less to feed"), LOCTEXT("NoTailPrice", "poor balance") });
		Add(TEXT("Fins"), { LOCTEXT("FinsUp", "Fins"), LOCTEXT("FinsUpGain", "swims fast"), LOCTEXT("FinsUpPrice", "slower on land") });
		Add(TEXT("Shell"), { LOCTEXT("ShellUp", "Shell"), LOCTEXT("ShellUpGain", "hard to bite"), LOCTEXT("ShellUpPrice", "slow, climbs badly") });
		Add(TEXT("Horns"), { LOCTEXT("HornsUp", "Horns"), LOCTEXT("HornsUpGain", "repels attacks"), Upkeep });
		Add(TEXT("Sensors"), { LOCTEXT("SensorsUp", "Antennae"), LOCTEXT("SensorsUpGain", "feels what is around"), Upkeep });
		Add(TEXT("Claws"), { LOCTEXT("ClawsUp", "Digging claws"), LOCTEXT("ClawsUpGain", "reaches buried tubers"), Upkeep });
		return Table;
	}

	/** One idea told once: a coat is a coat. */
	FName GetIdea(FName Id)
	{
		return Id == TEXT("Fur") || Id == TEXT("ColdTolerance") ? FName(TEXT("Coat")) : Id == TEXT("TailLength") ? FName(TEXT("Tail")) : Id;
	}
}

/** Below 15 % these genes change nothing. */
bool EvoTraitWords::IsDiet(FName Id)
{
	static const TSet<FName> Diets = { TEXT("FruitDiet"), TEXT("Scavenging"), TEXT("Browsing"), TEXT("Insectivory"), TEXT("Granivory"), TEXT("Lichenivory"), TEXT("Fungivory"), TEXT("Succulence"), TEXT("Algivory") };
	return Diets.Contains(Id);
}

bool EvoTraitWords::Find(const UEvoSimulationSubsystem& Simulation, FName Id, bool bHigh, FEvoAsset& Out)
{
	const FBoth* Both = GetTable().Find(Id);
	const FWords* Words = Both ? (bHigh ? &Both->Up : &Both->Down) : nullptr;
	Out.Id = Id;
	if (Words && !Words->Name.IsEmpty())
	{
		Out.Name = Words->Name;
		Out.Gain = Words->Gain;
		Out.Price = Words->Price;
		return true;
	}
	// A gene added as data, without words of its own yet: its description says both.
	const UEvoGenomeConfig* Genome = Simulation.GetGenomeConfig();
	const int32 Gene = Genome && !Both && bHigh ? Genome->FindGene(Id) : INDEX_NONE;
	if (Gene == INDEX_NONE) { return false; }
	Out.Name = Genome->Genes[Gene].DisplayName;
	Out.Gain = Genome->Genes[Gene].Description;
	Out.Price = LOCTEXT("PriceUpkeep", "costs energy every day");
	return true;
}

TArray<FEvoAsset> EvoTraitWords::Compare(const UEvoSimulationSubsystem& Simulation, const FEvoGenome& Body, const FEvoGenome& From, int32 Most)
{
	TArray<FEvoAsset> All;
	const UEvoGenomeConfig* Genome = Simulation.GetGenomeConfig();
	if (!Genome) { return All; }
	for (int32 G = 0; G < Genome->NumGenes(); ++G)
	{
		const FName Id = Genome->Genes[G].Id;
		const float Now = Body.Genes[G], Then = From.Genes[G], Gap = Now - Then;
		if (FMath::Abs(Gap) < 0.1f || (IsDiet(Id) && Now < 0.18f)) { continue; }
		// A tail that is not there has no length.
		if (Id == TEXT("TailLength") && Body.GetModule(Genome->FindModule(TEXT("Tail"))) == 0) { continue; }
		FEvoAsset Asset;
		Asset.Weight = FMath::Abs(Gap) / 0.45f;
		Asset.Before = Then;
		Asset.Now = Now;
		Asset.BeforeText = FText::AsPercent(Then);
		Asset.NowText = FText::AsPercent(Now);
		if (Find(Simulation, Id, Gap > 0.f, Asset)) { All.Add(MoveTemp(Asset)); }
	}
	for (int32 M = 0; M < Genome->NumModules(); ++M)
	{
		const int32 Gap = Body.GetModule(M) - From.GetModule(M);
		FEvoAsset Asset;
		Asset.Weight = 0.55f + 0.3f * FMath::Abs(Gap);
		const float Top = FMath::Max(1, Genome->Modules[M].MaxLevel);
		Asset.Before = From.GetModule(M) / Top;
		Asset.Now = Body.GetModule(M) / Top;
		Asset.BeforeText = FText::AsNumber(From.GetModule(M));
		Asset.NowText = FText::AsNumber(Body.GetModule(M));
		if (Gap != 0 && Find(Simulation, Genome->Modules[M].Id, Gap > 0, Asset)) { All.Add(MoveTemp(Asset)); }
	}
	All.StableSort([](const FEvoAsset& A, const FEvoAsset& B) { return A.Weight > B.Weight; });
	TSet<FName> Told;
	All.RemoveAll([&Told](const FEvoAsset& One) { bool bKnown = false; Told.Add(GetIdea(One.Id), &bKnown); return bKnown; });
	if (All.Num() > Most) { All.SetNum(Most); }
	return All;
}

#undef LOCTEXT_NAMESPACE
