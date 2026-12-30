// Evolution — the charters of the project are valid, and a copy made wrong on purpose is refused where it is wrong.

#include "EvoEvolutionValidator.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Charter/EvoCharterCatalog.h"
#include "Charter/EvoFormCatalog.h"
#include "Charter/EvoPathCatalog.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Misc/AutomationTest.h"
#include "Simulation/EvoSimulationConfig.h"
#include <limits>

namespace EvoCharterTests
{
	using FSet = FEvoValidationSet;

	/** The first sheet of the project that is ready. */
	static FEvoPartSpec& Part(FSet& S)
	{
		FEvoPartSpec* Found = S.Parts->Parts.FindByPredicate([](const FEvoPartSpec& E) { return E.Status == EEvoCharterStatus::Ready; });
		return Found ? *Found : S.Parts->Parts.AddDefaulted_GetRef();
	}
	static FEvoFieldSenseSpec& Field(FSet& S)
	{
		FEvoFieldSenseSpec* Found = S.Fields->Entries.FindByPredicate([](const FEvoFieldSenseSpec& E) { return E.Status == EEvoCharterStatus::Ready; });
		return Found ? *Found : S.Fields->Entries.AddDefaulted_GetRef();
	}
	/** A complete sense reading the ready field through the ready part. */
	static FEvoFieldSenseSpec& Sense(FSet& S)
	{
		FEvoFieldSenseSpec Out = Field(S);
		Out.Sources = { Out.Id };
		Out.Id = TEXT("TestSense");
		Out.bSense = true;
		Out.IntervalSteps = 1;
		Out.EnergyCost = 0.05f;
		Out.MapName = Out.Legend = FText::FromString(TEXT("Test"));
		Out.Organs = { Part(S).Id };
		return S.Fields->Entries.Add_GetRef(Out);
	}
	template <typename T>
	static void Fill(TArray<T>& List, int32 Count)
	{
		while (List.Num() < Count)
		{
			T Entry;
			Entry.Id = *FString::Printf(TEXT("Filler%d"), List.Num());
			List.Add(Entry);
		}
	}

	struct FCase
	{
		const TCHAR* Name;
		/** Field the validator must point at. */
		const TCHAR* Field;
		void (*Break)(FSet&);
	};

	static const FCase Cases[] = {
		{ TEXT("two parts with the same Id"), TEXT("Id"), [](FSet& S) { const FEvoPartSpec Copy = Part(S); S.Parts->Parts.Add(Copy); } },
		{ TEXT("a part without a name"), TEXT("Id"), [](FSet& S) { Part(S).Id = NAME_None; } },
		{ TEXT("a gene that does not exist"), TEXT("Expression"), [](FSet& S) { Part(S).Expression[0].Module = NAME_None; Part(S).Expression[0].Gene = TEXT("Nowhere"); } },
		{ TEXT("anchors in a circle"), TEXT("Anchor"), [](FSet& S) { FEvoPartSpec Other = Part(S); Other.Id = TEXT("Other"); Other.Anchor = Part(S).Id; Part(S).Anchor = Other.Id; S.Parts->Parts.Add(Other); } },
		{ TEXT("an anchor that does not exist"), TEXT("Anchor"), [](FSet& S) { Part(S).Anchor = TEXT("Nowhere"); } },
		{ TEXT("a part without effect"), TEXT("Contributions"), [](FSet& S) { Part(S).Contributions.Reset(); } },
		{ TEXT("a benefit without a cost"), TEXT("Contributions"), [](FSet& S) { Part(S).Contributions.RemoveAll([](const FEvoPartContribution& E) { return !E.bBenefit; }); } },
		{ TEXT("an effect the formulas do not have"), TEXT("Contributions"), [](FSet& S) { Part(S).Contributions[0].Quantity = TEXT("LitterSize"); } },
		{ TEXT("a curve that is not finite"), TEXT("Expression.Curve"), [](FSet& S) { Part(S).Expression[0].Curve.EditorCurveData.AddKey(2.f, std::numeric_limits<float>::quiet_NaN()); } },
		{ TEXT("no fallback far from the camera"), TEXT("Far"), [](FSet& S) { Part(S).Far = EEvoPartDetail::None; } },
		{ TEXT("a part never drawn"), TEXT("Near"), [](FSet& S) { Part(S).Near = EEvoPartDetail::Hidden; } },
		{ TEXT("a part missing on one appearance"), TEXT("Signatures"), [](FSet& S) { Part(S).Signatures.RemoveAt(1); } },
		{ TEXT("a piece no appearance draws"), TEXT("Signatures"), [](FSet& S) { Part(S).Signatures[0].Piece = TEXT("Nowhere"); } },
		{ TEXT("a part without a path"), TEXT("Path"), [](FSet& S) { Part(S).Path = FEvoPathReference(); } },
		{ TEXT("a cost not measured"), TEXT("Cost.Last"), [](FSet& S) { Part(S).Cost.Last.bMeasured = false; } },
		{ TEXT("a measurement without its origin"), TEXT("Cost.Last"), [](FSet& S) { Field(S).Cost.Last.Evidence.Reset(); } },
		{ TEXT("a draft in use"), TEXT("ActiveParts"), [](FSet& S) { Part(S).Status = EEvoCharterStatus::Draft; } },
		{ TEXT("an update period of zero"), TEXT("IntervalSteps"), [](FSet& S) { Field(S).IntervalSteps = 0; } },
		{ TEXT("a period the climate does not use"), TEXT("IntervalSteps"), [](FSet& S) { Field(S).IntervalSteps = 7; } },
		{ TEXT("a field nobody reads"), TEXT("Consumers"), [](FSet& S) { Field(S).Consumers.Reset(); } },
		{ TEXT("a map without a legend"), TEXT("Legend"), [](FSet& S) { Field(S).Id = TEXT("Other"); } },
		{ TEXT("a sense without an organ"), TEXT("Organs"), [](FSet& S) { Sense(S).Organs.Reset(); } },
		{ TEXT("a sense whose organ one appearance lacks"), TEXT("Organs"), [](FSet& S) { Sense(S); Part(S).Signatures.RemoveAt(1); } },
		{ TEXT("a free sense"), TEXT("EnergyCost"), [](FSet& S) { Sense(S).EnergyCost = 0.f; } },
		{ TEXT("a path without a control"), TEXT("Control"), [](FSet& S) { S.Paths->Paths[0].Steps[0].Control.Name.Reset(); } },
		{ TEXT("a path with an unknown setting"), TEXT("Settings"), [](FSet& S) { S.Paths->Paths[0].Steps[0].Target.Settings.Add(TEXT("Nowhere"), 1.f); } },
		{ TEXT("a form with an unknown parent"), TEXT("Parent"), [](FSet& S) { S.Forms->Rules[0].Parent = TEXT("Nowhere"); } },
		{ TEXT("a form on an unknown number"), TEXT("Conditions"), [](FSet& S) { S.Forms->Rules[0].Conditions[0].Quantity = TEXT("Nowhere"); } },
		{ TEXT("one gene too many"), TEXT("Genes"), [](FSet& S) { Fill(S.Genome->Genes, EvoMaxGenes + 1); } },
		{ TEXT("one module too many"), TEXT("Modules"), [](FSet& S) { Fill(S.Genome->Modules, EvoMaxModules + 1); } },
		{ TEXT("one trait too many"), TEXT("Traits"), [](FSet& S) { Fill(S.Genome->Traits, EvoMaxTraits + 1); } },
		{ TEXT("one environment factor too many"), TEXT("EnvironmentFactors"), [](FSet& S) { S.Simulation->EnvironmentFactors.SetNum(EvoMaxFactors + 1); } },
		{ TEXT("one food too many"), TEXT("FoodResources"), [](FSet& S) { S.Simulation->FoodResources.SetNum(EvoMaxFoods + 1); } },
		{ TEXT("more segments than compiled"), TEXT("MaxAxialSegments"), [](FSet& S) { S.Genome->Complexity.MaxAxialSegments = EvoCapAxialSegments + 1; } },
		{ TEXT("more pairs than compiled"), TEXT("MaxAppendagePairs"), [](FSet& S) { S.Genome->Complexity.MaxAppendagePairs = EvoCapAppendagePairs + 1; } } };
}

BEGIN_DEFINE_SPEC(FEvoCharterSpec, "Evolution.Rapide.Chartes", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	FEvoValidationSet Project;

	/** The errors of a set, one per line: drafts may lack anything. */
	static FString Errors(const FEvoValidationSet& Set)
	{
		FString Out;
		for (const FEvoValidationIssue& Issue : FEvoEvolutionValidator::Validate(Set)) { if (Issue.bError) { Out += Issue.ToString() + TEXT("\n"); } }
		return Out;
	}
END_DEFINE_SPEC(FEvoCharterSpec)

void FEvoCharterSpec::Define()
{
	using namespace EvoCharterTests;

	BeforeEach([this]() { TestTrue(TEXT("DA_Genome et DA_SimulationConfig nomment leurs quatre catalogues"), Project.Load()); });

	It(TEXT("Les fiches du projet sont valides"), [this]()
	{
		TestEqual(TEXT("Erreurs"), Errors(Project), FString());
	});

	It(TEXT("Une fiche fausse est refusée, sur le champ fautif"), [this]()
	{
		if (!TestTrue(TEXT("Une fiche complète sert de modèle"), Part(Project).Signatures.Num() >= 2 && !Part(Project).Expression.IsEmpty() && !Part(Project).Contributions.IsEmpty())) { return; }
		for (const FCase& Case : Cases)
		{
			FEvoValidationSet Copy = Project.Duplicate();
			Case.Break(Copy);
			const bool bRefused = FEvoEvolutionValidator::Validate(Copy).ContainsByPredicate([&Case](const FEvoValidationIssue& Issue) { return Issue.bError && Issue.Field == Case.Field; });
			TestTrue(FString::Printf(TEXT("%s : erreur attendue sur %s, trouvé \"%s\""), Case.Name, Case.Field, *Errors(Copy)), bRefused);
		}
	});

	It(TEXT("Un sens complet et des capacités remplies jusqu'à la dernière sont acceptés"), [this]()
	{
		FEvoValidationSet WithSense = Project.Duplicate();
		Sense(WithSense);
		TestEqual(TEXT("Sens complet"), Errors(WithSense), FString());
		FEvoValidationSet Full = Project.Duplicate();
		Fill(Full.Genome->Genes, EvoMaxGenes);
		Fill(Full.Genome->Modules, EvoMaxModules);
		Fill(Full.Genome->Traits, EvoMaxTraits);
		TestEqual(TEXT("Capacités pleines"), Errors(Full), FString());
	});
}

#endif
