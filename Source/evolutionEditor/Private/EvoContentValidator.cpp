// Evolution — what no data asset can see alone.

#include "EvoContentValidator.h"
#include "Core/EvoDataCheck.h"
#include "Core/EvoSettings.h"
#include "Engine/DataAsset.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Objectives/EvoObjective.h"
#include "Powers/EvoPowerDefinition.h"
#include "PropertyEditorUtils.h"
#include "Simulation/EvoLevelDefinition.h"
#include "UObject/PropertyIterator.h"

namespace EvoContentPrivate
{
	/** The names a property offers in the editor, as its list shows them. */
	const TSet<FName>& FindOptions(const FString& Function)
	{
		// Of one validation to the next: the lists are short, and an asset that changes one is validated right after.
		static TMap<FString, TSet<FName>> Known;
		static uint64 Frame = 0;
		if (Frame != GFrameCounter)
		{
			Known.Reset();
			Frame = GFrameCounter;
		}
		if (const TSet<FName>* Found = Known.Find(Function))
		{
			return *Found;
		}
		TArray<UObject*> Containers;
		FString Path = Function;
		TArray<FString> Options;
		PropertyEditorUtils::GetPropertyOptions(Containers, Path, Options, nullptr);
		TSet<FName>& Out = Known.Add(Function);
		Algo::Transform(Options, Out, [](const FString& Option) { return FName(*Option); });
		return Out;
	}

	/** The function that gives those names, on the property itself or on the list or the map that holds it (empty: any name will do). */
	FString FindOptionsFunction(const FNameProperty& Property)
	{
		if (const FMapProperty* Map = Property.GetOwner<FMapProperty>())
		{
			return Map->GetMetaData(Map->KeyProp == &Property ? TEXT("GetKeyOptions") : TEXT("GetValueOptions"));
		}
		return (Property.GetOwnerProperty() ? *Property.GetOwnerProperty() : Property).GetMetaData(TEXT("GetOptions"));
	}

	class FFaults
	{
	public:
		FFaults(const UObject& Asset, TArray<FText>& InOut) : Name(Asset.GetName()), Out(InOut) {}

		void Must(bool bOK, const FString& Field, const FString& Value, const FString& Expected)
		{
			if (!bOK)
			{
				Out.Add(FText::AsCultureInvariant(FString::Printf(TEXT("%s, %s = %s: expected %s"), *Name, *Field, *Value, *Expected)));
			}
		}
		void Must(bool bOK, const FString& Field, float Value, const FString& Expected) { Must(bOK, Field, FString::SanitizeFloat(Value), Expected); }

		/** What an object made inside the asset says of itself, at its place. */
		void Inner(const UObject& Object, const FString& Where)
		{
			FDataValidationContext Context;
			Object.IsDataValid(Context);
			for (const FDataValidationContext::FIssue& Issue : Context.GetIssues())
			{
				Out.Add(FText::AsCultureInvariant(FString::Printf(TEXT("%s, %s: %s"), *Name, *Where, *Issue.Message.ToString())));
			}
		}

	private:
		const FString Name;
		TArray<FText>& Out;
	};

	void CheckHolds(const UObject& Object, const UObject& Asset, const FString& Where, FFaults& Faults)
	{
		for (TPropertyValueIterator<FProperty> It(Object.GetClass(), &Object); It; ++It)
		{
			const FProperty* Property = It.Key();
			if (Property->HasAnyPropertyFlags(CPF_Transient))
			{
				continue;
			}
			const FString Field = Where + It.GetPropertyPathDebugString();
			if (const FNameProperty* AsName = CastField<FNameProperty>(Property))
			{
				const FName Value = AsName->GetPropertyValue(It.Value());
				const FString Options = Value.IsNone() ? FString() : FindOptionsFunction(*AsName);
				Faults.Must(Options.IsEmpty() || FindOptions(Options).Contains(Value), Field, Value.ToString(), TEXT("one of the names its list offers (") + Options + TEXT(")"));
			}
			else if (const FObjectProperty* AsObject = CastField<FObjectProperty>(Property))
			{
				const UObject* Value = AsObject->GetObjectPropertyValue(It.Value());
				Faults.Must(Value || !Property->GetOwner<FArrayProperty>(), Field, TEXT("None"), TEXT("something, or one place less in the list"));
				if (Value && Property->HasAnyPropertyFlags(CPF_InstancedReference) && Value->IsIn(&Asset))
				{
					Faults.Inner(*Value, Field);
					CheckHolds(*Value, Asset, Field + TEXT("."), Faults);
				}
			}
		}
	}

	/** Genes and modules are kept by their place in DA_Genome: a gene added in the middle shifts those of every genome written in an asset. */
	void CheckGenome(const FEvoGenome& Genome, const FString& Field, FFaults& Faults)
	{
		const UEvoGenomeConfig& Config = *UEvoProjectSettings::LoadRequired(UEvoProjectSettings::Get().GenomeConfig);
		for (int32 Gene = 0; Gene < Config.NumGenes(); ++Gene)
		{
			const FEvoGeneDefinition& One = Config.Genes[Gene];
			Faults.Must(Genome.Genes[Gene] >= One.MinValue && Genome.Genes[Gene] <= One.MaxValue, Field + TEXT(".Genes[") + One.Id.ToString() + TEXT("]"), Genome.Genes[Gene], FString::Printf(TEXT("%g to %g (DA_Genome)"), One.MinValue, One.MaxValue));
		}
		for (int32 Module = 0; Module < Config.NumModules(); ++Module)
		{
			const FEvoModuleDefinition& One = Config.Modules[Module];
			const int32 Level = Genome.GetModule(Module);
			Faults.Must(Level >= One.MinLevel && Level <= One.MaxLevel, Field + TEXT(".Modules[") + One.Id.ToString() + TEXT("]"), Level, FString::Printf(TEXT("%d to %d (DA_Genome)"), One.MinLevel, One.MaxLevel));
		}
	}

	void CheckLevel(const UEvoLevelDefinition& Level, FFaults& Faults)
	{
		for (int32 Index = 0; Index < Level.InitialSpecies.Num(); ++Index)
		{
			const FString Field = FString::Printf(TEXT("InitialSpecies[%d]"), Index);
			Faults.Must(Level.InitialSpecies[Index].Count >= 1, Field + TEXT(".Count"), Level.InitialSpecies[Index].Count, TEXT("1 animal or more"));
			CheckGenome(Level.InitialSpecies[Index].Genome, Field + TEXT(".Genome"), Faults);
		}
		if (Level.bIsBackgroundLevel)
		{
			// Only a picture behind the menu: nobody plays it.
			return;
		}
		Faults.Must(!Level.Title.IsEmpty(), TEXT("Title"), TEXT("empty"), TEXT("a text for the player"));
		Faults.Must(!Level.Description.IsEmpty(), TEXT("Description"), TEXT("empty"), TEXT("a text for the player"));

		// ---- Tools: each one once, shown to the player, and within reach of the energy
		Faults.Must(!Level.bUseDivineEnergy || (Level.MaxEnergy > 0.f && Level.StartingEnergy >= 0.f && Level.StartingEnergy <= Level.MaxEnergy), TEXT("StartingEnergy"), Level.StartingEnergy, TEXT("0 to MaxEnergy, itself above 0"));
		TSet<const UEvoPowerDefinition*> Tools;
		for (const TPair<const TCHAR*, const TArray<TObjectPtr<UEvoPowerDefinition>>*>& List : { TPair<const TCHAR*, const TArray<TObjectPtr<UEvoPowerDefinition>>*>(TEXT("Powers"), &Level.Powers), TPair<const TCHAR*, const TArray<TObjectPtr<UEvoPowerDefinition>>*>(TEXT("Palette"), &Level.Palette) })
		{
			for (int32 Index = 0; Index < List.Value->Num(); ++Index)
			{
				const UEvoPowerDefinition* Tool = (*List.Value)[Index];
				if (!Tool)
				{
					continue;
				}
				const FString Field = FString::Printf(TEXT("%s[%d]"), List.Key, Index);
				bool bTwice = false;
				Tools.Add(Tool, &bTwice);
				Faults.Must(!bTwice, Field, Tool->GetName(), TEXT("a tool that is not already in Powers or Palette"));
				Faults.Must(Tool->Icon && !Tool->Description.IsEmpty(), Field, Tool->GetName(), TEXT("a tool with an Icon and a Description: the player chooses it by them"));
				const bool bFree = !Level.bUseDivineEnergy || (Level.bFreeEditing && Tool->IsEditingTool());
				Faults.Must(bFree || Tool->Cost <= Level.MaxEnergy, Field, FString::Printf(TEXT("%s, %g energy"), *Tool->GetName(), Tool->Cost), FString::Printf(TEXT("a tool the player can pay: MaxEnergy is %g"), Level.MaxEnergy));
			}
		}

		// ---- Words and places of the tutorial and of the starts
		for (int32 Index = 0; Index < Level.Hints.Num(); ++Index)
		{
			const FEvoTutorialHint& Hint = Level.Hints[Index];
			Faults.Must(!Hint.Text.IsEmpty(), FEvoDataCheck::At(TEXT("Hints"), Index, TEXT("Text")), TEXT("empty"), TEXT("a text for the player"));
			Faults.Must(Hint.ObjectiveIndex >= -1 && Hint.ObjectiveIndex < Level.Objectives.Num(), FEvoDataCheck::At(TEXT("Hints"), Index, TEXT("ObjectiveIndex")), Hint.ObjectiveIndex, FString::Printf(TEXT("-1, or 0 to %d: it would never be shown"), Level.Objectives.Num() - 1));
		}
		TSet<FName> Starts;
		for (int32 Index = 0; Index < Level.Starts.Num(); ++Index)
		{
			const FEvoStartWorld& Start = Level.Starts[Index];
			Faults.Must(!Start.Id.IsNone() && !Starts.Contains(Start.Id), FEvoDataCheck::At(TEXT("Starts"), Index, TEXT("Id")), Start.Id.ToString(), TEXT("a stable name, used only once"));
			Faults.Must(!Start.Name.IsEmpty(), FEvoDataCheck::At(TEXT("Starts"), Index, TEXT("Name")), TEXT("empty"), TEXT("a text for the player"));
			Starts.Add(Start.Id);
		}

		if (Level.Challenge.bEnabled)
		{
			Faults.Must(!Level.Objectives.IsEmpty(), TEXT("Objectives"), TEXT("empty"), TEXT("a goal: this challenge would be won at once"));
			Faults.Must(Level.Seed != 0, TEXT("Seed"), Level.Seed, TEXT("a fixed seed: the results of a challenge are compared on the same planet"));
		}
	}
}

bool UEvoContentValidator::CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InObject, FDataValidationContext& InContext) const
{
	// The data assets whose rules the game's module writes.
	return InObject && InObject->IsA<UDataAsset>() && InObject->GetClass()->GetOutermost() == UEvoLevelDefinition::StaticClass()->GetOutermost();
}

EDataValidationResult UEvoContentValidator::ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context)
{
	TArray<FText> Found;
	EvoContentPrivate::FFaults Faults(*InAsset, Found);
	EvoContentPrivate::CheckHolds(*InAsset, *InAsset, FString(), Faults);
	if (const UEvoLevelDefinition* Level = Cast<UEvoLevelDefinition>(InAsset))
	{
		EvoContentPrivate::CheckLevel(*Level, Faults);
	}
	for (const FText& Fault : Found)
	{
		AssetFails(InAsset, Fault);
	}
	if (GetValidationResult() != EDataValidationResult::Invalid)
	{
		AssetPasses(InAsset);
	}
	return GetValidationResult();
}
