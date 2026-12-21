// Evolution — global simulation parameters: upgrades of assets made by earlier versions.

#include "Simulation/EvoSimulationConfig.h"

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
	RulesVersion = CurrentRulesVersion;
}
