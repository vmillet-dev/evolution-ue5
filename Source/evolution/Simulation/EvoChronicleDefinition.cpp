// Evolution — what the chronicle needs to find its firsts, its eras and its titles.

#include "Simulation/EvoChronicleDefinition.h"
#include "Core/EvoDataCheck.h"

#if WITH_EDITOR
namespace EvoChronicleDefinitionPrivate
{
	/** Met by an event, a measure, a trait or a milestone: without any, it would be met at once or never. */
	bool WaitsForSomething(const FEvoWorldRule& Rule)
	{
		return Rule.bEvent || Rule.Measure != EEvoWorldMeasure::None || !Rule.Trait.IsNone() || !Rule.Milestone.IsNone();
	}
	const TCHAR* Rule = TEXT("an event, a measure, a trait or a milestone to wait for");
}

EDataValidationResult UEvoChronicleDefinition::IsDataValid(FDataValidationContext& Context) const
{
	using namespace EvoChronicleDefinitionPrivate;
	FEvoDataCheck Check(*this, Context);
	Check.Ids(Firsts, TEXT("Firsts"));
	Check.Ids(Eras, TEXT("Eras"));
	Check.Ids(Titles, TEXT("Titles"));
	for (int32 Index = 0; Index < Firsts.Num(); ++Index)
	{
		const FEvoFirstDefinition& First = Firsts[Index];
		Check.Filled(First.Title, FEvoDataCheck::At(TEXT("Firsts"), Index, TEXT("Title")));
		Check.Filled(First.Sentence, FEvoDataCheck::At(TEXT("Firsts"), Index, TEXT("Sentence")));
		Check.Must(WaitsForSomething(First.Rule), FEvoDataCheck::At(TEXT("Firsts"), Index, TEXT("Rule")), TEXT("empty"), Rule);
	}
	for (int32 Index = 0; Index < Eras.Num(); ++Index)
	{
		const FEvoEraDefinition& Era = Eras[Index];
		Check.Filled(Era.Title, FEvoDataCheck::At(TEXT("Eras"), Index, TEXT("Title")));
		Check.Must(Era.After.IsNone() || (Era.After != Era.Id && FindEra(Era.After)), FEvoDataCheck::At(TEXT("Eras"), Index, TEXT("After")), Era.After.ToString(), TEXT("another era of this asset, or None"));
	}
	for (int32 Index = 0; Index < Titles.Num(); ++Index)
	{
		Check.Filled(Titles[Index].Title, FEvoDataCheck::At(TEXT("Titles"), Index, TEXT("Title")));
		Check.Filled(Titles[Index].Record, FEvoDataCheck::At(TEXT("Titles"), Index, TEXT("Record")));
	}
	return Check.GetResult(Super::IsDataValid(Context));
}
#endif
