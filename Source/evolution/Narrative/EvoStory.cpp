// Evolution — the story of a planet in a few sentences.

#include "Narrative/EvoStory.h"
#include "Narrative/EvoTell.h"
#include "Simulation/EvoChronicleDefinition.h"
#include "Simulation/EvoSimulationSubsystem.h"

#define LOCTEXT_NAMESPACE "EvoGame"

TArray<FText> EvoStory::Tell(const UEvoSimulationSubsystem& Simulation)
{
	TArray<FText> Out;
	auto NameOf = [&Simulation](int32 Id) { const FEvoSpecies* S = Simulation.FindSpecies(Id); return S ? S->Name : FText::GetEmpty(); };
	// How the last species were born, those that still live.
	TArray<const FEvoSpecies*> Born;
	const FEvoSpecies* Lost = nullptr;
	const FEvoSpecies* Most = nullptr;
	for (const FEvoSpecies& S : Simulation.GetAllSpecies())
	{
		if (S.bExtinct) { if (!Lost || S.ExtinctTime > Lost->ExtinctTime) { Lost = &S; } continue; }
		if (!Most || S.Population > Most->Population) { Most = &S; }
		if (S.ParentSpeciesId != INDEX_NONE && S.SplitKind != EEvoSplitKind::Unknown) { Born.Add(&S); }
	}
	Born.StableSort([](const FEvoSpecies& A, const FEvoSpecies& B) { return A.FoundedTime > B.FoundedTime; });
	for (int32 I = 0; I < FMath::Min(Born.Num(), 2); ++I)
	{
		const FText Who = Born[I]->Name, From = NameOf(Born[I]->ParentSpeciesId);
		switch (Born[I]->SplitKind)
		{
		case EEvoSplitKind::Geographic: Out.Add(FText::Format(LOCTEXT("StoryBarrier", "The {0} left the {1} the day a barrier came between them."), Who, From)); break;
		case EEvoSplitKind::Island: Out.Add(FText::Format(LOCTEXT("StoryIsland", "The {0} became a species of their own on an island, far from the {1}."), Who, From)); break;
		case EEvoSplitKind::Climatic: Out.Add(FText::Format(LOCTEXT("StoryClimate", "The {0} drew away from the {1} by getting used to another climate."), Who, From)); break;
		case EEvoSplitKind::Ecological: Out.Add(FText::Format(LOCTEXT("StoryLife", "The {0} drew away from the {1} by living another way: other places, other meals."), Who, From)); break;
		default: Out.Add(FText::Format(LOCTEXT("StoryMates", "The {0} stopped choosing their mates among the {1}."), Who, From)); break;
		}
	}
	// The last firsts of the planet.
	const UEvoChronicleDefinition* Definition = Simulation.GetChronicleDefinition();
	const TArray<FEvoFirstRecord>& Firsts = Simulation.GetChronicle().Firsts;
	for (int32 I = Firsts.Num() - 1, Told = 0; I >= 0 && Told < 2; --I)
	{
		const FEvoFirstDefinition* First = Definition ? Definition->FindFirst(Firsts[I].Id) : nullptr;
		if (First) { Out.Add(FText::Format(LOCTEXT("StoryFirst", "{0}. {1}"), EvoTell::Capital(First->Title), First->Sentence)); ++Told; }
	}
	if (Lost) { Out.Add(FText::Format(LOCTEXT("StoryLost", "The {0} are gone. There were {1} of them in their best days."), Lost->Name, FText::AsNumber(Lost->PeakPopulation))); }
	if (Most)
	{
		int32 Generation = 0;
		for (const FEvoCreature& C : Simulation.GetCreatures()) { if (C.bAlive && C.SpeciesId == Most->Id) { Generation = FMath::Max(Generation, C.Generation); } }
		Out.Add(FText::Format(LOCTEXT("StoryNow", "{0} {1} live here, {2} {2}|plural(one=generation,other=generations) after the first day."), FText::AsNumber(Most->Population), Most->Name, Generation));
	}
	else { Out.Add(LOCTEXT("StoryEmpty", "Nothing lives here any more. The planet is waiting.")); }
	return Out;
}

#undef LOCTEXT_NAMESPACE
