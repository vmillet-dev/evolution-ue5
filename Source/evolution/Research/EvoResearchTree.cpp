// Evolution — the research tree: what later versions of the game add to an asset made before them.

#include "Research/EvoResearchTree.h"

void UEvoResearchTree::PostLoad()
{
	Super::PostLoad();
	Upgrade();
}

void UEvoResearchTree::Upgrade()
{
	if (DefaultsVersion >= CurrentDefaultsVersion)
	{
		return;
	}
	if (DefaultsVersion < 1 && !FindNode(TEXT("Limbs")))
	{
		// Phase 7B: the body graph. After the numbers of legs, the way back: buds on a legless trunk, lost limbs that wake up.
		// One more choice to reach, so that every biological node can still be chosen.
		FEvoResearchNode& N = Nodes.AddDefaulted_GetRef();
		N.Id = TEXT("Limbs");
		N.DisplayName = NSLOCTEXT("EvoData", "NodeLimbs", "Limbs regained");
		N.Description = NSLOCTEXT("EvoData", "NodeLimbsDesc", "Buds may sprout along a legless trunk, and limbs a lineage lost may come back. A bud only pushes at first; it carries the body once it is grown.");
		N.Branch = EEvoResearchBranch::Biological;
		N.Nature = EEvoResearchNature::Body;
		N.Position = FIntPoint(3, 5);
		N.Capacity = 110;
		N.Requires = { TEXT("Legs") };
		N.BodyOperations = { EEvoBodyOperation::Bud, EEvoBodyOperation::Wake };
		N.Pressure = NSLOCTEXT("EvoData", "NodeLimbsPressure", "Rocky slopes and soft soils, where a little push helps a crawling body.");
		if (!FindMilestone(TEXT("Mix6")))
		{
			FEvoResearchMilestone& M = Milestones.AddDefaulted_GetRef();
			M.Id = TEXT("Mix6");
			M.DisplayName = NSLOCTEXT("EvoData", "MilestoneMix6", "Seven species and 1000 inhabitants");
			M.Species = 7;
			M.Individuals = 1000;
			M.EvolvedSpecies = 3;
			M.HoldSeconds = 60.f;
		}
	}
	DefaultsVersion = CurrentDefaultsVersion;
}
