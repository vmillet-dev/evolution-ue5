// Evolution — names of forms recognised on an expressed body.

#include "Charter/EvoFormCatalog.h"
#include "Charter/EvoBodyQuantities.h"
#include "Genetics/EvoGenomeConfig.h"

namespace EvoFormsPrivate
{
	static bool Meets(const TArray<FEvoFormPredicate>& Conditions, const UEvoGenomeConfig& Config, const FEvoFormSubject& Body)
	{
		for (const FEvoFormPredicate& Condition : Conditions)
		{
			float Value = 0.f;
			if (!EvoBody::Read(Condition.Quantity, Config, *Body.Genome, *Body.Phenotype, Value) || Value < Condition.Min || Value > Condition.Max) { return false; }
		}
		return true;
	}

	static bool Applies(const UEvoFormCatalog& Catalog, const FEvoFormRule& Rule, const UEvoGenomeConfig& Config, const FEvoFormSubject& Body, TConstArrayView<FEvoFormSubject> Ancestors, int32 Depth)
	{
		// The depth stops a cycle of parents (the validator refuses them).
		if (Rule.bDraft || Rule.Conditions.IsEmpty() || Depth > 16 || !Meets(Rule.Conditions, Config, Body)) { return false; }
		if (!Rule.LostThrough.IsEmpty())
		{
			int32 Stage = 0;
			for (const FEvoFormSubject& Ancestor : Ancestors)
			{
				if (Stage == 0 && Meets(Rule.Conditions, Config, Ancestor)) { Stage = 1; }
				else if (Stage == 1 && Meets(Rule.LostThrough, Config, Ancestor)) { Stage = 2; break; }
			}
			if (Stage < 2) { return false; }
		}
		if (Rule.Parent.IsNone()) { return true; }
		const FEvoFormRule* Parent = Catalog.Find(Rule.Parent);
		return Parent && Applies(Catalog, *Parent, Config, Body, Ancestors, Depth + 1);
	}
}

TArray<FName> EvoForms::Classify(const UEvoFormCatalog& Catalog, const UEvoGenomeConfig& Config, const FEvoFormSubject& Body, TConstArrayView<FEvoFormSubject> Ancestors)
{
	TArray<FName> Out;
	if (!Body.Genome || !Body.Phenotype) { return Out; }
	for (const FEvoFormRule& Rule : Catalog.Rules)
	{
		if (EvoFormsPrivate::Applies(Catalog, Rule, Config, Body, Ancestors, 0)) { Out.Add(Rule.Id); }
	}
	return Out;
}
