// Evolution — runs the validation, then checks that copies made wrong on purpose are refused.

#include "EvoEvolutionValidator.h"
#include "EvoCharterDefaults.h"
#include "Charter/EvoCharterCatalog.h"
#include "Charter/EvoFormCatalog.h"
#include "Charter/EvoPathCatalog.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoSimulationConfig.h"
#include "UObject/Package.h"
#include <limits>

DEFINE_LOG_CATEGORY_STATIC(LogEvoBuilder, Log, All);

namespace EvoValidatorTests
{
	using FSet = FEvoValidationSet;

	/** The complete sheets shipped by the builder (the first ready one). */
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

	static FString Export(const UObject* Object)
	{
		FString Out;
		for (TFieldIterator<FProperty> It(Object->GetClass()); It; ++It)
		{
			FString Value;
			It->ExportTextItem_InContainer(Value, Object, nullptr, nullptr, PPF_None);
			Out += It->GetName() + TEXT("=") + Value + TEXT("\n");
		}
		return Out;
	}

	/** Receiving the defaults again changes nothing; receiving them all from the start keeps what was edited and removes nothing. */
	template <typename T, typename F>
	static bool KeepsEdits(const T* Catalog, F Title)
	{
		T* Copy = DuplicateObject(Catalog, GetTransientPackage());
		if (EvoCharterDefaults::Upgrade(*Copy) || Export(Copy) != Export(Catalog)) { return false; }
		const FString Edit = TEXT("written by the owner");
		Title(*Copy) = Edit;
		const FString Before = Export(Copy);
		const int32 Version = Copy->DefaultsVersion;
		Copy->DefaultsVersion = 0;
		return EvoCharterDefaults::Upgrade(*Copy) && Copy->DefaultsVersion == Version && Title(*Copy) == Edit && Export(Copy) == Before;
	}
}

int32 FEvoEvolutionValidator::Run()
{
	using namespace EvoValidatorTests;
	FEvoValidationSet Project;
	if (!Project.Load())
	{
		UE_LOG(LogEvoBuilder, Error, TEXT("Validation: a config or a catalogue is missing. Run .\\Tools\\BuildContent.ps1 \"-Only=Charters\""));
		return 1;
	}
	int32 Errors = 0, Notes = 0;
	for (const FEvoValidationIssue& Issue : Validate(Project))
	{
		(Issue.bError ? Errors : Notes)++;
		if (Issue.bError) { UE_LOG(LogEvoBuilder, Error, TEXT("Validation: %s"), *Issue.ToString()); }
		else { UE_LOG(LogEvoBuilder, Display, TEXT("Validation: %s"), *Issue.ToString()); }
	}
	UE_LOG(LogEvoBuilder, Display, TEXT("Validation of the project: %s (%d parts, %d fields and senses, %d forms, %d paths; %d errors, %d notes on drafts)"), Errors == 0 ? TEXT("PASSED") : TEXT("FAILED"),
		Project.Parts->Parts.Num(), Project.Fields->Entries.Num(), Project.Forms->Rules.Num(), Project.Paths->Paths.Num(), Errors, Notes);

	// Counter-examples: one mistake in a copy, and the field that must be reported. Meaningless on a project already wrong.
	if (Errors > 0 || Part(Project).Signatures.Num() < 2 || Part(Project).Expression.IsEmpty() || Part(Project).Contributions.IsEmpty())
	{
		UE_LOG(LogEvoBuilder, Display, TEXT("Validation: FAILED (counter-examples not run: they start from a valid project with a complete sheet)"));
		return 1;
	}
	int32 Refused = 0;
	for (const FCase& Case : Cases)
	{
		FEvoValidationSet Copy = Project.Duplicate();
		Case.Break(Copy);
		const TArray<FEvoValidationIssue> Found = Validate(Copy);
		const FEvoValidationIssue* Issue = Found.FindByPredicate([&Case](const FEvoValidationIssue& I) { return I.bError && I.Field == Case.Field; });
		Refused += Issue != nullptr;
		UE_LOG(LogEvoBuilder, Display, TEXT("  %s %s -> %s"), Issue ? TEXT("refused ") : TEXT("ACCEPTED"), Case.Name, Issue ? *Issue->ToString() : TEXT("nothing reported"));
	}

	// A complete sense, and the capacities filled exactly, are accepted.
	auto IsValid = [](const FEvoValidationSet& Set)
	{
		for (const FEvoValidationIssue& Issue : Validate(Set))
		{
			if (Issue.bError) { UE_LOG(LogEvoBuilder, Display, TEXT("    %s"), *Issue.ToString()); return false; }
		}
		return true;
	};
	FEvoValidationSet WithSense = Project.Duplicate();
	Sense(WithSense);
	const bool bSense = IsValid(WithSense);
	FEvoValidationSet Full = Project.Duplicate();
	Fill(Full.Genome->Genes, EvoMaxGenes);
	Fill(Full.Genome->Modules, EvoMaxModules);
	Fill(Full.Genome->Traits, EvoMaxTraits);
	const bool bLimit = IsValid(Full);
	UE_LOG(LogEvoBuilder, Display, TEXT("  %s a complete sense; %s exactly %d genes, %d modules and %d traits"), bSense ? TEXT("accepted") : TEXT("REFUSED "), bLimit ? TEXT("accepted") : TEXT("REFUSED "), EvoMaxGenes, EvoMaxModules, EvoMaxTraits);

	const bool bKept = KeepsEdits(Project.Parts, [](UEvoPartCatalog& K) -> FString& { return K.Parts[0].Notes; })
		&& KeepsEdits(Project.Fields, [](UEvoFieldSenseCatalog& K) -> FString& { return K.Entries[0].Notes; })
		&& KeepsEdits(Project.Paths, [](UEvoPathCatalog& K) -> FString& { return K.Paths[0].Title; });
	UE_LOG(LogEvoBuilder, Display, TEXT("  defaults received again: %s"), bKept ? TEXT("edits kept, second pass without any change") : TEXT("SOMETHING CHANGED"));

	const int32 Total = UE_ARRAY_COUNT(Cases);
	const bool bPassed = Refused == Total && bSense && bLimit && bKept;
	UE_LOG(LogEvoBuilder, Display, TEXT("Validation: %s (%d / %d counter-examples refused)"), bPassed ? TEXT("PASSED") : TEXT("FAILED"), Refused, Total);
	return bPassed ? 0 : 1;
}
