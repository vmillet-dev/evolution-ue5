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
	if (DefaultsVersion < 2 && !FindNode(TEXT("Hands")))
	{
		// Phase 7D: the tips of the limbs. After the canopy: fingers that separate, a thumb that closes, fine control.
		FEvoResearchNode& N = Nodes.AddDefaulted_GetRef();
		N.Id = TEXT("Hands");
		N.DisplayName = NSLOCTEXT("EvoData", "NodeHands", "Hands");
		N.Description = NSLOCTEXT("EvoData", "NodeHandsDesc", "Digits may separate, a thumb may close against them and limbs may gain fine control. A grasping limb picks the last fruit at the tips of the branches and pulls tubers out of soft soil, but it runs less and costs coordination.");
		N.Branch = EEvoResearchBranch::Biological;
		N.Nature = EEvoResearchNature::Body;
		N.Position = FIntPoint(2, 3);
		N.Capacity = 110;
		N.Requires = { TEXT("Climb") };
		N.BodyOperations = { EEvoBodyOperation::Terminal };
		N.Pressure = NSLOCTEXT("EvoData", "NodeHandsPressure", "Fruit high in the trees and starch under soft soils, for bodies whose forelimbs are free.");
		if (!FindMilestone(TEXT("Mix7")))
		{
			FEvoResearchMilestone& M = Milestones.AddDefaulted_GetRef();
			M.Id = TEXT("Mix7");
			M.DisplayName = NSLOCTEXT("EvoData", "MilestoneMix7", "Eight species and 1200 inhabitants");
			M.Species = 8;
			M.Individuals = 1200;
			M.EvolvedSpecies = 4;
			M.HoldSeconds = 60.f;
		}
	}
	if (DefaultsVersion < 3)
	{
		// Phase 7D: wings and fins of the body graph. The gliding node also opens a membrane along the limbs, open water
		// webbing between the digits. Nodes the owner removed stay removed.
		auto Open = [this](FName Id, EEvoBodyOperation Op)
		{
			for (FEvoResearchNode& N : Nodes)
			{
				if (N.Id == Id) { N.BodyOperations.AddUnique(Op); }
			}
		};
		Open(TEXT("Glide"), EEvoBodyOperation::Vane);
		Open(TEXT("Swim"), EEvoBodyOperation::Webbing);
	}
	DefaultsVersion = CurrentDefaultsVersion;
}
