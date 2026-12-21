// Evolution — chronicle defaults added to assets made before them.

#include "Narrative/EvoChronicleDefinition.h"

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
	DefaultsVersion = CurrentDefaultsVersion;
}

#undef LOCTEXT_NAMESPACE
