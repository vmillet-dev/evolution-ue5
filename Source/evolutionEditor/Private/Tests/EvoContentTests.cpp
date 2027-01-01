// Evolution — the data assets of the game make sense, and a copy made wrong on purpose is refused where it is wrong.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AssetRegistry/AssetRegistryModule.h"
#include "Core/EvoInputConfig.h"
#include "Creatures/EvoCreatureVisualSet.h"
#include "Ecology/EvoFoodResource.h"
#include "Editor.h"
#include "EditorValidatorSubsystem.h"
#include "Engine/DataAsset.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Misc/AutomationTest.h"
#include "Misc/DataValidation.h"
#include "Objectives/EvoObjective.h"
#include "Planet/EvoFloraSet.h"
#include "Planet/EvoLensSet.h"
#include "Powers/EvoPowerDefinition.h"
#include "PropertyEditorUtils.h"
#include "Research/EvoResearchTree.h"
#include "Simulation/EvoChronicleDefinition.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "UObject/UObjectIterator.h"

namespace EvoContentTests
{
	/** An asset, the field its fault must name, and how to make it. */
	struct FCase
	{
		const TCHAR* Name;
		const TCHAR* Asset;
		const TCHAR* Field;
		void (*Break)(UObject&);
	};

	template <typename T>
	T& As(UObject& Object) { return *CastChecked<T>(&Object); }
	UEvoLevelDefinition& Level(UObject& Object) { return As<UEvoLevelDefinition>(Object); }
	UEvoSimulationConfig& World(UObject& Object) { return As<UEvoSimulationConfig>(Object); }
	UEvoPowerDefinition& Power(UObject& Object) { return As<UEvoPowerDefinition>(Object); }
	UEvoResearchTree& Tree(UObject& Object) { return As<UEvoResearchTree>(Object); }
	/** A copy keeps the objects made inside it: changing them never touches the asset. */
	template <typename T>
	T& Action(UObject& Object) { return *Power(Object).FindAction<T>(); }

	const TCHAR* Challenge = TEXT("/Game/Data/Levels/DA_Challenge_Glaciation");
	const TCHAR* Sandbox = TEXT("/Game/Data/Levels/DA_Level_Prototype");
	const TCHAR* Rules = TEXT("/Game/Data/DA_SimulationConfig");
	const TCHAR* Research = TEXT("/Game/Data/DA_ResearchTree");
	const TCHAR* Chronicle = TEXT("/Game/Data/DA_Chronicle");
	const TCHAR* Lenses = TEXT("/Game/UI/DA_Lenses");
	const TCHAR* Reef = TEXT("/Game/Data/Powers/DA_Tool_Reef");
	const TCHAR* Bless = TEXT("/Game/Data/Powers/DA_Power_Bless");
	const TCHAR* Raise = TEXT("/Game/Data/Powers/DA_Power_Raise");

	const FCase Cases[] = {
		// Flora
		{ TEXT("Forêt sans arbres dans la chaleur"), TEXT("/Game/Data/DA_Flora"), TEXT("Types (trees of a forest at 24 degrees)"), [](UObject& O) { As<UEvoFloraSet>(O).Types.RemoveAll([](const FEvoFloraType& Type) { return Type.Name == TEXT("PalmTree"); }); } },
		{ TEXT("Tapis d'herbe au plafond, où l'herbe mangée ne se voit plus"), TEXT("/Game/Data/DA_Flora"), TEXT("GroundCover (grass of a plain)"), [](UObject& O) { for (FEvoGroundCoverType& Type : As<UEvoFloraSet>(O).GroundCover) { Type.ItemsPerCell = 5000.f; } } },
		{ TEXT("Plante à trois modèles entiers et un seul mangé"), TEXT("/Game/Data/DA_Flora"), TEXT("Eaten"), [](UObject& O) { FEvoFloraType& Type = *As<UEvoFloraSet>(O).Types.FindByPredicate([](const FEvoFloraType& One) { return One.Name == TEXT("GrainEars"); }); Type.Eaten = { Type.Mesh }; } },
		{ TEXT("Aliment qui n'a pas de modèle mangé"), TEXT("/Game/Data/DA_Flora"), TEXT("Eaten"), [](UObject& O) { As<UEvoFloraSet>(O).Types.FindByPredicate([](const FEvoFloraType& One) { return One.Name == TEXT("Browse"); })->Eaten.Empty(); } },
		{ TEXT("Plante qui a un modèle mangé sans que rien ne dise quand le montrer"), TEXT("/Game/Data/DA_Flora"), TEXT("Types[0].Eaten"), [](UObject& O) { FEvoFloraType& Type = As<UEvoFloraSet>(O).Types[0]; Type.Eaten = Type.Variants; Type.Eaten.Add(Type.Mesh); } },
		{ TEXT("Arbre qui porte un fruit que rien ne fait pendre"), TEXT("/Game/Data/DA_Flora"), TEXT("Types[0].Fruit"), [](UObject& O) { FEvoFloraType& Type = As<UEvoFloraSet>(O).Types[0]; Type.Fruit = Type.Mesh; } },
		// Powers
		{ TEXT("a tool that plants an unknown plant"), Reef, TEXT("Planting"), [](UObject& O) { Action<UEvoAction_Plant>(O).Planting = TEXT("Nowhere"); } },
		{ TEXT("a tool that plants nothing"), Reef, TEXT("Planting"), [](UObject& O) { Action<UEvoAction_Plant>(O).Planting = NAME_None; } },
		{ TEXT("a blessing on an unknown gene"), Bless, TEXT("Gene"), [](UObject& O) { Action<UEvoAction_Blessing>(O).Gene = TEXT("Nowhere"); } },
		{ TEXT("a power without a name"), Raise, TEXT("DisplayName"), [](UObject& O) { Power(O).DisplayName = FText::GetEmpty(); } },
		{ TEXT("a power that does nothing"), Raise, TEXT("Actions"), [](UObject& O) { Power(O).Actions.Reset(); } },
		{ TEXT("an empty place among the actions"), Raise, TEXT("Actions[1]"), [](UObject& O) { Power(O).Actions.SetNum(1); Power(O).Actions.Add(nullptr); } },
		{ TEXT("a stroke applied at every frame"), Raise, TEXT("RepeatInterval"), [](UObject& O) { Power(O).RepeatInterval = 0.f; } },
		{ TEXT("a tool that lights an unknown map"), Raise, TEXT("Lens"), [](UObject& O) { Power(O).Lens = TEXT("Nowhere"); } },
		{ TEXT("a tool that shows a scent it does not lay"), Raise, TEXT("Lens"), [](UObject& O) { Power(O).Lens = TEXT("Scent"); } },
		// Foods, factors, rules of the world
		{ TEXT("a food nobody can digest"), Rules, TEXT("DigestionTrait"), [](UObject& O) { World(O).FoodResources[0]->DigestionTrait = NAME_None; World(O).FoodResources[0]->DefaultDigestion = 0.f; } },
		{ TEXT("a digestion that no body has"), Rules, TEXT("DigestionTrait"), [](UObject& O) { World(O).FoodResources[0]->DigestionTrait = TEXT("Nowhere"); } },
		{ TEXT("two foods with the same name"), Rules, TEXT("FoodResources[1].Id"), [](UObject& O) { World(O).FoodResources[1]->Id = World(O).FoodResources[0]->Id; } },
		{ TEXT("an empty place among the foods"), Rules, TEXT("FoodResources["), [](UObject& O) { World(O).FoodResources.Add(nullptr); } },
		{ TEXT("a food that falls before it rises"), Rules, TEXT("Drivers[0]"), [](UObject& O) { UEvoFoodResource* Grown = World(O).FoodResources.FindByPredicate([](const UEvoFoodResource* F) { return F->Source == EEvoFoodSource::Produced && !F->Drivers.IsEmpty(); })->Get(); Grown->Drivers[0].ZeroAbove = Grown->Drivers[0].ZeroBelow - 1.f; } },
		{ TEXT("a factor too cold above its heat"), Rules, TEXT("LowLimit"), [](UObject& O) { UEvoEnvironmentFactor& Factor = *World(O).EnvironmentFactors[0]; Factor.bHasLowLimit = Factor.bHasHighLimit = true; Factor.LowLimit = Factor.HighLimit + 1.f; } },
		{ TEXT("a limit moved by an unknown gene"), Rules, TEXT("LowLimitGenes[0].Gene"), [](UObject& O) { World(O).EnvironmentFactors[0]->LowLimitGenes[0].Gene = TEXT("Nowhere"); } },
		{ TEXT("a scent too many"), Rules, TEXT("Fields.Scent.Channels"), [](UObject& O) { World(O).Fields.Scent.Channels.SetNum(20); } },
		// Species and their looks
		{ TEXT("an archetype without a look"), TEXT("/Game/Data/Creatures/DA_Archetype_Herbivore"), TEXT("Visuals"), [](UObject& O) { As<UEvoSpeciesArchetype>(O).Visuals = nullptr; } },
		{ TEXT("a founder with an unknown gene"), TEXT("/Game/Data/Creatures/DA_Archetype_Herbivore"), TEXT("FounderGenes"), [](UObject& O) { As<UEvoSpeciesArchetype>(O).FounderGenes.Add(TEXT("Nowhere"), 0.5f); } },
		{ TEXT("a part hung on nothing"), TEXT("/Game/Data/Creatures/DA_Visuals_Herbivore"), TEXT("Parent"), [](UObject& O) { As<UEvoCreatureVisualSet>(O).Parts[0].Parent = TEXT("Nowhere"); } },
		{ TEXT("a size that follows an unknown gene"), TEXT("/Game/Data/Creatures/DA_Visuals_Herbivore"), TEXT("SizeGene"), [](UObject& O) { As<UEvoCreatureVisualSet>(O).SizeGene = TEXT("Nowhere"); } },
		// Levels
		{ TEXT("a challenge without a goal"), Challenge, TEXT("Objectives"), [](UObject& O) { Level(O).Objectives.Reset(); } },
		{ TEXT("a challenge on another planet each time"), Challenge, TEXT("Seed"), [](UObject& O) { Level(O).Seed = 0; } },
		{ TEXT("a tool nobody can pay"), Challenge, TEXT("Powers["), [](UObject& O) { Level(O).MaxEnergy = Level(O).StartingEnergy = 1.f; } },
		{ TEXT("a tool given twice"), Challenge, TEXT("Palette["), [](UObject& O) { const TObjectPtr<UEvoPowerDefinition> Tool = Level(O).Powers[0]; Level(O).Palette.Add(Tool); } },
		{ TEXT("a tool without a pictogram"), Challenge, TEXT("Powers[0]"), [](UObject& O) { Level(O).Powers[0] = DuplicateObject(Level(O).Powers[0].Get(), GetTransientPackage()); Level(O).Powers[0]->Icon = nullptr; } },
		{ TEXT("a goal without words"), Challenge, TEXT("Description"), [](UObject& O) { Level(O).Objectives[0]->Description = FText::GetEmpty(); } },
		{ TEXT("a genome whose genes have shifted"), Sandbox, TEXT("InitialSpecies[0].Genome.Genes["), [](UObject& O) { Level(O).InitialSpecies[0].Genome.Genes[0] = 5.f; } },
		{ TEXT("a hint for a goal that does not exist"), Sandbox, TEXT("Hints["), [](UObject& O) { FEvoTutorialHint Hint; Hint.Text = FText::AsCultureInvariant(TEXT("x")); Hint.ObjectiveIndex = 99; Level(O).Hints.Add(Hint); } },
		{ TEXT("two starts with the same name"), Sandbox, TEXT("Starts[1].Id"), [](UObject& O) { Level(O).Starts[1].Id = Level(O).Starts[0].Id; } },
		// Catalogues
		{ TEXT("a node that opens an unknown gene"), Research, TEXT("Genes[0]"), [](UObject& O) { Tree(O).Nodes[0].Genes = { TEXT("Nowhere") }; } },
		{ TEXT("nodes that wait for each other"), Research, TEXT("Requires"), [](UObject& O) { Tree(O).Nodes[0].Requires = { Tree(O).Nodes[1].Id }; Tree(O).Nodes[1].Requires = { Tree(O).Nodes[0].Id }; } },
		{ TEXT("a node after one that does not exist"), Research, TEXT("Requires"), [](UObject& O) { Tree(O).Nodes[0].Requires = { TEXT("Nowhere") }; } },
		{ TEXT("a node with an unknown pictogram"), Research, TEXT("Sign"), [](UObject& O) { Tree(O).Nodes[0].Sign = TEXT("Nowhere"); } },
		{ TEXT("a first that waits for nothing"), Chronicle, TEXT("Firsts[0].Rule"), [](UObject& O) { As<UEvoChronicleDefinition>(O).Firsts[0].Rule = FEvoWorldRule(); } },
		{ TEXT("an era after one that does not exist"), Chronicle, TEXT("Eras[0].After"), [](UObject& O) { As<UEvoChronicleDefinition>(O).Eras[0].After = TEXT("Nowhere"); } },
		{ TEXT("two lenses for the same map"), Lenses, TEXT("Lenses[1].Id"), [](UObject& O) { UEvoLensSet& Set = As<UEvoLensSet>(O); Set.Lenses[1].Id = Set.Lenses[0].Id; } },
		{ TEXT("an action nobody bound"), TEXT("/Game/Data/Input/DA_InputConfig"), TEXT("Cancel"), [](UObject& O) { As<UEvoInputConfig>(O).Cancel = nullptr; } },
	};
}

BEGIN_DEFINE_SPEC(FEvoContentSpec, "Evolution.Rapide.Contenu", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	/** Every error the editor finds when this asset is saved, one per line. */
	static FString GetFaults(UObject& Asset)
	{
		FDataValidationContext Context;
		GEditor->GetEditorSubsystem<UEditorValidatorSubsystem>()->IsObjectValidWithContext(&Asset, Context);
		TArray<FText> Warnings, Errors;
		Context.SplitIssues(Warnings, Errors);
		return FString::JoinBy(Errors, TEXT("\n"), [](const FText& Error) { return Error.ToString(); });
	}
END_DEFINE_SPEC(FEvoContentSpec)

void FEvoContentSpec::Define()
{
	It(TEXT("Chaque asset de données du jeu est cohérent"), [this]()
	{
		TArray<FAssetData> Found;
		FARFilter Filter;
		Filter.PackagePaths = { TEXT("/Game") };
		Filter.bRecursivePaths = Filter.bRecursiveClasses = true;
		Filter.ClassPaths = { UDataAsset::StaticClass()->GetClassPathName() };
		IAssetRegistry& Registry = FAssetRegistryModule::GetRegistry();
		Registry.SearchAllAssets(true);
		Registry.GetAssets(Filter, Found);
		for (const FAssetData& One : Found)
		{
			UObject* Asset = One.GetAsset();
			if (TestNotNull(One.PackageName.ToString(), Asset))
			{
				TestEqual(One.PackageName.ToString(), GetFaults(*Asset), FString());
			}
		}
		TestGreaterThan(TEXT("Assets contrôlés"), Found.Num(), 50);
		AddInfo(FString::Printf(TEXT("%d assets contrôlés"), Found.Num()));
	});

	It(TEXT("Une copie fausse est refusée : le message nomme l'asset, le champ et ce qui est attendu"), [this]()
	{
		using namespace EvoContentTests;
		for (const FCase& Case : Cases)
		{
			UObject* Asset = LoadObject<UObject>(nullptr, *FString::Printf(TEXT("%s.%s"), Case.Asset, *FPaths::GetBaseFilename(Case.Asset)));
			if (!TestNotNull(Case.Asset, Asset))
			{
				continue;
			}
			UObject* Copy = DuplicateObject(Asset, GetTransientPackage(), Asset->GetFName());
			Case.Break(*Copy);
			TArray<FString> Faults;
			GetFaults(*Copy).ParseIntoArrayLines(Faults);
			const FString* Named = Faults.FindByPredicate([&Case, Asset](const FString& Fault) { return Fault.Contains(Asset->GetName()) && Fault.Contains(Case.Field) && Fault.Contains(TEXT("expected")); });
			TestTrue(FString::Printf(TEXT("%s : faute attendue sur %s, trouvé \"%s\""), Case.Name, Case.Field, *FString::Join(Faults, TEXT(" | "))), Named != nullptr);
		}
	});

	It(TEXT("Chaque liste de noms offerte par l'éditeur se remplit"), [this]()
	{
		int32 Named = 0;
		for (TObjectIterator<UStruct> It; It; ++It)
		{
			if (It->GetOutermost() != UEvoLevelDefinition::StaticClass()->GetOutermost())
			{
				continue;
			}
			for (TFieldIterator<FProperty> Property(*It, EFieldIteratorFlags::ExcludeSuper); Property; ++Property)
			{
				for (const TCHAR* Key : { TEXT("GetOptions"), TEXT("GetKeyOptions") })
				{
					FString Path = Property->GetMetaData(Key);
					if (Path.IsEmpty())
					{
						continue;
					}
					++Named;
					TArray<UObject*> Containers;
					TArray<FString> Options;
					PropertyEditorUtils::GetPropertyOptions(Containers, Path, Options, nullptr);
					TestTrue(FString::Printf(TEXT("%s, offert à %s, donne des noms"), *Path, *Property->GetFullName()), !Options.IsEmpty() && !Options.Contains(TEXT("None")));
				}
			}
		}
		TestGreaterThan(TEXT("Propriétés qui offrent une liste"), Named, 50);
	});
}

#endif
