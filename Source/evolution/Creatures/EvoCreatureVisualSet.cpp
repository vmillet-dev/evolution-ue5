// Evolution — data-driven creature appearance.

#include "Creatures/EvoCreatureVisualSet.h"

int32 UEvoCreatureVisualSet::FindPart(FName PartName) const
{
	if (PartName.IsNone())
	{
		return INDEX_NONE;
	}
	return Parts.IndexOfByPredicate([PartName](const FEvoCreaturePart& Part) { return Part.Name == PartName; });
}
