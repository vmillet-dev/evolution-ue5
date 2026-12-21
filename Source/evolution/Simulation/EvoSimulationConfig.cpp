// Evolution — global simulation parameters: upgrades of assets made by earlier versions.

#include "Simulation/EvoSimulationConfig.h"
#include "Ecology/EvoFoodResource.h"

void UEvoSimulationConfig::PostLoad()
{
	Super::PostLoad();
	UpgradeRules();
}

void UEvoSimulationConfig::UpgradeRules()
{
	if (RulesVersion >= CurrentRulesVersion)
	{
		return;
	}
	if (RulesVersion < 1)
	{
		// Phase 7B-2: limbs that push without bearing dig burrows (forelimb diggers), even when they stiffen the crawling
		// wave below what burrowing by undulation needs. Bodies without such limbs have no traction: nothing changes for them.
		const bool bPresent = Adaptations.ContainsByPredicate([](const FEvoAdaptationRule& R) { return R.Ability == EEvoAdaptation::Digging && R.MinTraction > 0.f; });
		if (!bPresent)
		{
			FEvoAdaptationRule& Rule = Adaptations.AddDefaulted_GetRef();
			Rule.Ability = EEvoAdaptation::Digging;
			Rule.Name = NSLOCTEXT("EvoData", "BurrowPushing", "Burrowing with pushing limbs");
			Rule.Level = 0;
			Rule.MaxMass = 1.55f;
			Rule.MinTraction = 0.4f;
		}
	}
	if (RulesVersion < 2)
	{
		// Phase 7D: hands. Fruit picked faster and to the last pieces, tubers pulled out of soft soil from the ground. Bodies
		// without grasping or digging limbs eat exactly as before.
		for (UEvoFoodResource* Food : FoodResources)
		{
			if (Food) { UpgradeFood(*Food); }
		}
	}
	RulesVersion = CurrentRulesVersion;
}

void UEvoSimulationConfig::UpgradeFood(UEvoFoodResource& Food)
{
	if (Food.Id == TEXT("Fruit") && Food.ReachRate == 0.f && Food.ReachFloor == 0.f)
	{
		Food.ReachRate = 0.5f;
		Food.ReachFloor = 0.8f;
	}
	else if (Food.Id == TEXT("Tubers") && !Food.bLimbExtraction && Food.ExtractDigestion == 0.f)
	{
		Food.bLimbExtraction = true;
		Food.ExtractLayer = EEvoHabitatLayer::Ground;
		Food.ExtractDifficulty = 0.4f;
		Food.ExtractRate = 0.5f;
		Food.ExtractDigestion = 0.25f;
	}
}
