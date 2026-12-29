// Evolution — chronicle defaults added to assets made before them.

#include "Simulation/EvoChronicleDefinition.h"

#define LOCTEXT_NAMESPACE "EvoChronicle"

void UEvoChronicleDefinition::PostLoad()
{
	Super::PostLoad();
	Upgrade();
}

void UEvoChronicleDefinition::Upgrade()
{
	if (DefaultsVersion >= CurrentDefaultsVersion)
	{
		return;
	}
	auto Add = [this](const TCHAR* Id, const FText& Title, const FText& Sentence)
	{
		if (FindFirst(Id)) { return; }
		FEvoFirstDefinition& F = Firsts.AddDefaulted_GetRef();
		F.Id = Id;
		F.Title = Title;
		F.Sentence = Sentence;
		F.Rule.Milestone = Id;
	};
	// Version 1 (phase 7D-2): milestones of body forms, proved in the life registry (the old Crawl / Biped firsts stay: a pair
	// lost or kept proves neither a posture nor a return).
	if (DefaultsVersion < 1)
	{
		Add(TEXT("RegainedLegs"), LOCTEXT("FirstRegainedLegs", "first legs regained"), LOCTEXT("FirstRegainedLegsText", "A lineage that had lost a pair of legs walks on it again."));
		Add(TEXT("Upright"), LOCTEXT("FirstUpright", "first upright form"), LOCTEXT("FirstUprightText", "A body stands up on one pair of legs, balanced."));
		Add(TEXT("PrehensileHands"), LOCTEXT("FirstPrehensileHands", "first prehensile hands"), LOCTEXT("FirstPrehensileHandsText", "Free forelimbs close a thumb on what they hold."));
	}
	if (DefaultsVersion < 2)
	{
		struct FLook { const TCHAR* Id; const TCHAR* Sign; FText Hint; };
		const FText None;
		const FLook Dressed[] = {
			{ TEXT("Split"), TEXT("Research"), LOCTEXT("HintSplit", "Two herds that no longer meet") }, { TEXT("Island"), TEXT("Route"), LOCTEXT("HintIsland", "A land on the other side of the water") },
			{ TEXT("Desert"), TEXT("Dunes"), LOCTEXT("HintDesert", "Living where water is scarce") }, { TEXT("Tundra"), TEXT("Snow"), LOCTEXT("HintTundra", "Living where the ground freezes") },
			{ TEXT("Canopy"), TEXT("Forest"), LOCTEXT("HintCanopy", "A life above the ground") }, { TEXT("Glide"), TEXT("Wings"), LOCTEXT("HintGlide", "From tree to tree, without touching the ground") },
			{ TEXT("Swim"), TEXT("Fish"), LOCTEXT("HintSwim", "A body that goes back to the water") }, { TEXT("Dig"), TEXT("Burrow"), LOCTEXT("HintDig", "A roof under the earth") },
			{ TEXT("Flight"), TEXT("Flight"), LOCTEXT("HintFlight", "Wings that carry") }, { TEXT("Crawl"), TEXT("Crawl"), LOCTEXT("HintCrawl", "A body that has let go of its legs") },
			{ TEXT("Biped"), TEXT("Steps"), LOCTEXT("HintBiped", "Standing on a single pair of legs") }, { TEXT("Carrion"), TEXT("Carcass"), LOCTEXT("HintCarrion", "A meal nobody hunted") },
			{ TEXT("Trio"), TEXT("Trio"), LOCTEXT("HintTrio", "Three species on the same planet") }, { TEXT("Hundred"), TEXT("Genes"), LOCTEXT("HintHundred", "A hundred births in a straight line") },
			{ TEXT("RegainedLegs"), TEXT("LimbBud"), LOCTEXT("HintRegainedLegs", "Legs that come back") }, { TEXT("Upright"), TEXT("Upright"), LOCTEXT("HintUpright", "A body that stands up") },
			{ TEXT("PrehensileHands"), TEXT("Hand"), LOCTEXT("HintHands", "Fingers that close on a fruit") },
			{ TEXT("Fever"), TEXT("Epidemic"), None }, { TEXT("Extinction"), TEXT("Dark"), None }, { TEXT("MassDeath"), TEXT("Meteor"), None } };
		for (FEvoFirstDefinition& First : Firsts)
		{
			for (const FLook& Look : Dressed)
			{
				if (First.Id != Look.Id) { continue; }
				if (First.Sign.IsNone()) { First.Sign = Look.Sign; }
				if (First.Hint.IsEmpty()) { First.Hint = Look.Hint; }
			}
		}
	}
	DefaultsVersion = CurrentDefaultsVersion;
}

#undef LOCTEXT_NAMESPACE
