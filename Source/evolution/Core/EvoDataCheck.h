// Evolution — what is wrong in an asset, said where it is.

#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

/**
 * For the IsDataValid of a data asset: each fault names the asset, the place in it, what stands there and what is expected. The names an asset borrows from others
 * (genes, foods, maps) are not its business: they are checked wherever a property offers them (meta GetOptions, UEvoContentValidator).
 */
class EVOLUTION_API FEvoDataCheck
{
public:
	FEvoDataCheck(const UObject& InObject, FDataValidationContext& InContext) : Object(InObject), Context(InContext) {}

	/** Field: with its place in a list ("Nodes[3].Requires"). */
	bool Must(bool bOK, const FString& Field, const FString& Value, const FString& Expected);
	bool Must(bool bOK, const FString& Field, float Value, const FString& Expected) { return Must(bOK, Field, FString::SanitizeFloat(Value), Expected); }
	/** A text of the player. */
	bool Filled(const FText& Text, const FString& Field) { return Must(!Text.IsEmpty(), Field, TEXT("empty"), TEXT("a text for the player")); }
	/** Every entry has a stable name, used only once. */
	template <typename T>
	void Ids(const TArray<T>& List, const FString& Field)
	{
		TSet<FName> Seen;
		for (int32 Index = 0; Index < List.Num(); ++Index)
		{
			const FName Id = List[Index].Id;
			Must(!Id.IsNone() && !Seen.Contains(Id), At(Field, Index, TEXT("Id")), Id.ToString(), TEXT("a stable name, used only once"));
			Seen.Add(Id);
		}
	}
	static FString At(const FString& Field, int32 Index, const TCHAR* Inner) { return FString::Printf(TEXT("%s[%d].%s"), *Field, Index, Inner); }

	/** With what the class above has found. */
	EDataValidationResult GetResult(EDataValidationResult Super) const;

private:
	const UObject& Object;
	FDataValidationContext& Context;
	bool bValid = true;
};
#endif
