// Evolution — how the player likes to read the pages.

#include "UI/EvoReadingHabits.h"
#include "Engine/LocalPlayer.h"
#include "UI/EvoPageWidget.h"

UEvoReadingHabits* UEvoReadingHabits::Get(const UEvoPageWidget& Page)
{
	const ULocalPlayer* Player = Page.GetOwningLocalPlayer();
	return Player ? Player->GetSubsystem<UEvoReadingHabits>() : nullptr;
}

bool UEvoReadingHabits::ReadsNumbers(const UEvoPageWidget& Page) const { return InNumbers.Contains(Page.GetClass()->GetFName()); }

void UEvoReadingHabits::KeepNumbers(const UEvoPageWidget& Page, bool bNumbers)
{
	const FName Name = Page.GetClass()->GetFName();
	if (bNumbers)
	{
		InNumbers.Add(Name);
	}
	else
	{
		InNumbers.Remove(Name);
	}
}
