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
	if (DefaultsVersion < 4) { Dress(); }
	DefaultsVersion = CurrentDefaultsVersion;
}

#define LOCTEXT_NAMESPACE "EvoResearchTree"

void UEvoResearchTree::Dress()
{
	using L = EEvoResearchLimb;
	using M = EEvoReasonMeasure;
	struct FWhy { M Measure; const TCHAR* Subject; int32 Minimum; FText Sentence; const TCHAR* Sign; };
	struct FLook { const TCHAR* Id; L Limb; FIntPoint Place; const TCHAR* Sign; FText Opened; TArray<FWhy> Why; FText Short; FText Price; FText Brief; };
	const FText Fruit = LOCTEXT("WhyFruit", "{0} {0}|plural(one=forest,other=forests) full of fruit"), Trees = LOCTEXT("WhyTrees", "{0} {0}|plural(one=animal lives,other=animals live) in the trees");
	const FText Ground = LOCTEXT("WhyHunters", "{0} {0}|plural(one=hunter,other=hunters) on the ground");
	const FText None;
	const FLook Looks[] = {
		// ---- Eating
		{ TEXT("Browse"), L::Feed, { 0, 0 }, TEXT("Leaves"), LOCTEXT("OpenBrowse", "Leaves can be lived on"), { { M::FoodPlaces, TEXT("Leaves"), 4, LOCTEXT("WhyLeaves", "{0} {0}|plural(one=wood,other=woods) full of leaves"), TEXT("Leaves") } } },
		{ TEXT("Mushroom"), L::Feed, { 1, 0 }, TEXT("Mushroom"), LOCTEXT("OpenMushroom", "Mushrooms can be lived on"), { { M::PlantPlaces, TEXT("Mushrooms"), 4, LOCTEXT("WhyMushroom", "{0} damp {0}|plural(one=wood,other=woods) where they would hold"), TEXT("Forest") } } },
		{ TEXT("Seeds"), L::Feed, { 0, 1 }, TEXT("Grains"), LOCTEXT("OpenSeeds", "Seeds can be lived on"), { { M::FoodPlaces, TEXT("Seeds"), 4, LOCTEXT("WhySeeds", "{0} dry {0}|plural(one=meadow,other=meadows) full of seeds"), TEXT("Grains") } } },
		{ TEXT("Cactus"), L::Feed, { 1, 1 }, TEXT("Cactus"), LOCTEXT("OpenCactus", "Cacti can be lived on"), { { M::PlantPlaces, TEXT("Cacti"), 3, LOCTEXT("WhyCactus", "{0} hot and dry {0}|plural(one=land,other=lands)"), TEXT("Dunes") } } },
		{ TEXT("Lichen"), L::Feed, { 2, 1 }, TEXT("Lichen"), LOCTEXT("OpenLichen", "Lichens can be lived on"), { { M::PlantPlaces, TEXT("Lichen"), 3, LOCTEXT("WhyLichen", "{0} cold {0}|plural(one=land,other=lands)"), TEXT("Snow") } } },
		{ TEXT("Insects"), L::Feed, { 0, 2 }, TEXT("Insect"), LOCTEXT("OpenInsects", "Insects can be lived on"), { { M::FoodPlaces, TEXT("Insects"), 4, LOCTEXT("WhyInsects", "Insects in {0} {0}|plural(one=place,other=places)"), TEXT("Insect") } } },
		{ TEXT("Scavenge"), L::Feed, { 1, 2 }, TEXT("Carcass"), LOCTEXT("OpenScavenge", "The dead can be lived on"), { { M::Deaths, nullptr, 8, LOCTEXT("WhyDeaths", "{0} deaths in the last minute"), TEXT("Carcass") } } },
		// ---- Staying safe
		{ TEXT("Thicket"), L::Protect, { 0, 0 }, TEXT("Thicket"), LOCTEXT("OpenThicket", "Thickets to plant"), { { M::Hunters, nullptr, 3, Ground, TEXT("Predator") } }, None, LOCTEXT("PriceThicket", "Takes 30 % of the grass.") },
		{ TEXT("Horns"), L::Protect, { 1, 0 }, TEXT("Horns"), LOCTEXT("OpenHorns", "Horns are possible"), { { M::Attacks, nullptr, 5, LOCTEXT("WhyAttacks", "{0} attacks in the last minute"), TEXT("Predator") } } },
		{ TEXT("Shell"), L::Protect, { 2, 0 }, TEXT("Shell"), LOCTEXT("OpenShell", "Shells are possible"), { { M::Caught, nullptr, 3, LOCTEXT("WhyCaught", "{0} animals caught in the last minute"), TEXT("Predator") } } },
		{ TEXT("Herbs"), L::Protect, { 0, 1 }, TEXT("Herbs"), LOCTEXT("OpenHerbs", "Healing herbs to plant"), { { M::Sick, nullptr, 3, LOCTEXT("WhySick", "{0} sick {0}|plural(one=animal,other=animals)"), TEXT("Epidemic") } }, LOCTEXT("ShortHerbs", "Herbs"), LOCTEXT("PriceHerbs", "Take 15 % of the grass.") },
		{ TEXT("Willows"), L::Protect, { 1, 1 }, TEXT("Willow"), LOCTEXT("OpenWillows", "Dwarf willows to plant"), { { M::Frozen, nullptr, 8, LOCTEXT("WhyFrozen", "{0} {0}|plural(one=animal,other=animals) in the frost"), TEXT("Snow") } }, LOCTEXT("ShortWillows", "Cold shelters"), LOCTEXT("PriceWillows", "Take 25 % of the grass.") },
		{ TEXT("Senses"), L::Protect, { 2, 1 }, TEXT("Antennae"), LOCTEXT("OpenSenses", "Antennae are possible"), { { M::NightHunters, nullptr, 2, LOCTEXT("WhyNight", "{0} {0}|plural(one=hunter,other=hunters) in the night"), TEXT("Night") } } },
		// ---- Conquering
		{ TEXT("Climb"), L::Explore, { 0, 0 }, TEXT("Forest"), LOCTEXT("OpenClimb", "The trees can be lived in"), { { M::FoodPlaces, TEXT("Fruit"), 3, Fruit, TEXT("Fruit") } } },
		{ TEXT("Glide"), L::Explore, { 1, 0 }, TEXT("Wings"), LOCTEXT("OpenGlide", "Gliding is possible"), { { M::InTrees, nullptr, 8, Trees, TEXT("Forest") } } },
		{ TEXT("Hands"), L::Explore, { 1, 1 }, TEXT("Hand"), LOCTEXT("OpenHands", "Hands are possible"), { { M::FoodPlaces, TEXT("Fruit"), 3, Fruit, TEXT("Fruit") }, { M::InTrees, nullptr, 8, Trees, TEXT("Forest") } },
			None, LOCTEXT("PriceHands", "Runs less well, and takes fine control."), LOCTEXT("BriefHands", "Fingers part, a thumb closes: to pick, to carry, to wrestle.") },
		{ TEXT("Swim"), L::Explore, { 0, 2 }, TEXT("Fish"), LOCTEXT("OpenSwim", "The water can be lived in"), { { M::FoodPlaces, TEXT("Kelp"), 3, LOCTEXT("WhyKelp", "{0} {0}|plural(one=shallow,other=shallows) full of kelp"), TEXT("Kelp") },
			{ M::OnShores, nullptr, 8, LOCTEXT("WhyShores", "{0} {0}|plural(one=animal,other=animals) on the shores"), TEXT("Sea") } } },
		{ TEXT("Dig"), L::Explore, { 1, 2 }, TEXT("Burrow"), LOCTEXT("OpenDig", "Burrows are possible"), { { M::FoodPlaces, TEXT("Tubers"), 3, LOCTEXT("WhyTubers", "Tubers under {0} {0}|plural(one=land,other=lands)"), TEXT("Tuber") }, { M::Hunters, nullptr, 3, Ground, TEXT("Predator") } } },
		// ---- Changing body
		{ TEXT("Trunk"), L::Shape, { 0, 0 }, TEXT("LongBody"), LOCTEXT("OpenTrunk", "Long bodies are possible"), { { M::BurrowPlaces, nullptr, 4, LOCTEXT("WhyBurrow", "{0} {0}|plural(one=land,other=lands) soft enough for a burrow"), TEXT("Burrow") } } },
		{ TEXT("Neck"), L::Shape, { 1, 0 }, TEXT("LongNeck"), LOCTEXT("OpenNeck", "Long necks are possible"), { { M::FoodPlaces, TEXT("Leaves"), 4, LOCTEXT("WhyHigh", "{0} {0}|plural(one=wood,other=woods) with leaves up high"), TEXT("Leaves") },
			{ M::Hunters, nullptr, 3, LOCTEXT("WhySeeComing", "{0} {0}|plural(one=hunter,other=hunters) to see coming"), TEXT("Predator") } } },
		{ TEXT("Legs"), L::Shape, { 1, 1 }, TEXT("Legs"), LOCTEXT("OpenLegs", "Legs may change in number"), { { M::SteepPlaces, nullptr, 4, LOCTEXT("WhySteep", "{0} steep {0}|plural(one=slope,other=slopes)"), TEXT("Relief") } }, LOCTEXT("ShortLegs", "Legs") },
		{ TEXT("Limbs"), L::Shape, { 2, 1 }, TEXT("LimbBud"), LOCTEXT("OpenLimbs", "Lost limbs may come back"), { { M::Legless, nullptr, 3, LOCTEXT("WhyLegless", "{0} {0}|plural(one=animal,other=animals) without legs"), TEXT("Crawl") } },
			None, LOCTEXT("PriceLimbs", "A bud must be fed long before it carries."), LOCTEXT("BriefLimbs", "Limbs may bud along a legless trunk, and those a lineage lost may come back.") },
		// ---- Horizon: what the planet offers, from left to right
		{ TEXT("Oasis"), L::Horizon, { 0, 0 }, TEXT("Oasis"), LOCTEXT("OpenOasis", "An oasis to place"), {} },
		{ TEXT("HotSpring"), L::Horizon, { 1, 0 }, TEXT("Spring"), LOCTEXT("OpenSpring", "A hot spring to place"), {}, LOCTEXT("ShortSpring", "Springs") },
		{ TEXT("Reef"), L::Horizon, { 2, 0 }, TEXT("Reef"), LOCTEXT("OpenReef", "Reefs to plant"), {} },
		{ TEXT("Winds"), L::Horizon, { 3, 0 }, TEXT("Wind"), LOCTEXT("OpenWinds", "The winds answer you"), {} },
		{ TEXT("Weather"), L::Horizon, { 4, 0 }, TEXT("Weather"), LOCTEXT("OpenWeather", "The weather answers you"), {} },
		{ TEXT("Grounds"), L::Horizon, { 5, 0 }, TEXT("Ground"), LOCTEXT("OpenGrounds", "Grounds to change"), {} },
		{ TEXT("Seasons"), L::Horizon, { 6, 0 }, TEXT("Sky"), LOCTEXT("OpenSeasons", "The seasons answer you"), {}, LOCTEXT("ShortSeasons", "Seasons") },
		{ TEXT("Signals"), L::Horizon, { 7, 0 }, TEXT("Noise"), LOCTEXT("OpenSignals", "Noises and scents to place"), {}, LOCTEXT("ShortSignals", "Noises") },
		{ TEXT("HeatSources"), L::Horizon, { 8, 0 }, TEXT("HeatSource"), LOCTEXT("OpenHeat", "Sources of heat to place"), {}, LOCTEXT("ShortHeat", "Heat") },
		{ TEXT("Plenty"), L::Horizon, { 9, 0 }, TEXT("Plenty"), LOCTEXT("OpenPlenty", "A season of plenty to give"), {}, LOCTEXT("ShortPlenty", "Plenty") },
		{ TEXT("Manna"), L::Horizon, { 10, 0 }, TEXT("Manna"), LOCTEXT("OpenManna", "Manna to give"), {} } };
	for (FEvoResearchNode& N : Nodes)
	{
		const FLook* Look = nullptr;
		for (const FLook& One : Looks) { if (N.Id == One.Id) { Look = &One; break; } }
		if (!Look) { continue; }
		if (N.Limb == L::Auto && N.Place.X < 0) { N.Limb = Look->Limb; N.Place = Look->Place; }
		if (N.Sign.IsNone()) { N.Sign = Look->Sign; }
		for (const TPair<FText*, const FText*>& Words : { TPair<FText*, const FText*>(&N.ShortName, &Look->Short), TPair<FText*, const FText*>(&N.Brief, &Look->Brief), TPair<FText*, const FText*>(&N.Opened, &Look->Opened), TPair<FText*, const FText*>(&N.Price, &Look->Price) })
		{
			if (Words.Key->IsEmpty()) { *Words.Key = *Words.Value; }
		}
		if (!N.Reasons.IsEmpty()) { continue; }
		for (const FWhy& Why : Look->Why)
		{
			FEvoResearchReason& Reason = N.Reasons.AddDefaulted_GetRef();
			Reason.Measure = Why.Measure;
			if (Why.Subject) { Reason.Subject = Why.Subject; }
			Reason.Minimum = Why.Minimum;
			Reason.Sentence = Why.Sentence;
			Reason.Sign = Why.Sign;
		}
	}
}

#undef LOCTEXT_NAMESPACE
