// Evolution — the pieces of the pages by the names they had before the rows (UI/Kit/EvoRows.h), for the checks written then.

#pragma once

#include "CoreMinimal.h"

class UUserWidget;
class UWidget;

namespace EvoFormer
{
	/** "KinName3": the piece NameText of the fourth row. Null: neither a piece nor a row of that name. */
	UWidget* Find(const UUserWidget& In, const FString& Name);
}
