// Evolution — what a body gets out of each food is worked out once and kept: whatever setting changes during a game, what is kept is what would be worked out now.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Core/EvoSettings.h"
#include "Ecology/EvoFoodResource.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationCVars.h"
#include "Simulation/EvoSimulationLab.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "UObject/Package.h"

BEGIN_DEFINE_SPEC(FEvoMealSpec, "Evolution.Rapide.Repas", EvoTest::Quick)
	/** A number, a switch or a name of a list, in an object the rules of the meals may read. */
	struct FSetting
	{
		FString Name;
		const FProperty* Property = nullptr;
		void* Value = nullptr;
	};

	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;
	/** The sandbox on copies of its data: nothing of the editor is changed. */
	TStrongObjectPtr<UEvoLevelDefinition> Level;

	UEvoSimulation& Sim() const { return Game->Simulation(); }

	/** The same planet on its first day, every animal alive, one step later: their meals are worked out. */
	void StartAgain()
	{
		Game.Reset();
		Game = MakeUnique<FEvoTestGame>();
		FEvoGameSetup Setup;
		Setup.Seed = EvoTest::Seed;
		Game->Start(Level.Get(), Setup);
		FEvoSimulationLab(Sim()).StepCreatures(1);
	}

	static void List(const UStruct& Type, void* Container, const FString& Name, TArray<FSetting>& Out)
	{
		for (TFieldIterator<FProperty> It(&Type); It; ++It)
		{
			void* Value = It->ContainerPtrToValuePtr<void>(Container);
			const FString Full = Name + TEXT(".") + It->GetName();
			if (const FStructProperty* Inner = CastField<FStructProperty>(*It))
			{
				List(*Inner->Struct, Value, Full, Out);
			}
			else if (It->IsA<FNumericProperty>() || It->IsA<FBoolProperty>() || It->IsA<FEnumProperty>())
			{
				Out.Add({ Full, *It, Value });
			}
		}
	}

	/** Every setting of the foods and of the kinds of animals, and the least a meal must pay. */
	TArray<FSetting> ListSettings() const
	{
		TArray<FSetting> Out;
		UEvoSimulationConfig& Config = *Sim().GetConfig();
		for (UEvoFoodResource* Food : Config.FoodResources)
		{
			List(*Food->GetClass(), Food, Food->Id.ToString(), Out);
		}
		for (UEvoSpeciesArchetype* Kind : Config.Archetypes)
		{
			List(*Kind->GetClass(), Kind, Kind->GetName(), Out);
		}
		Out.Add({ TEXT("MinFoodIntake"), UEvoSimulationConfig::StaticClass()->FindPropertyByName(TEXT("MinFoodIntake")), &Config.MinFoodIntake });
		return Out;
	}

	/** Another value than the one it has. */
	static void Change(const FSetting& Setting)
	{
		if (const FBoolProperty* Switch = CastField<FBoolProperty>(Setting.Property))
		{
			Switch->SetPropertyValue(Setting.Value, !Switch->GetPropertyValue(Setting.Value));
			return;
		}
		const FEnumProperty* Named = CastField<FEnumProperty>(Setting.Property);
		const FNumericProperty* Number = Named ? Named->GetUnderlyingProperty() : CastField<FNumericProperty>(Setting.Property);
		if (Number->IsFloatingPoint())
		{
			Number->SetFloatingPointPropertyValue(Setting.Value, 1.7 * Number->GetFloatingPointPropertyValue(Setting.Value) + 0.13);
		}
		else
		{
			Number->SetIntPropertyValue(Setting.Value, Number->GetSignedIntPropertyValue(Setting.Value) == 0 ? int64(1) : int64(0));
		}
	}

	/** The first animal whose next decision would read other meals than those worked out now. Empty: none. */
	FString FindStale() const
	{
		for (const FEvoCreature& C : Sim().GetCreatures())
		{
			const TConstArrayView<FEvoMeal> Meals = FEvoSimulationLab(Sim()).GetMeals(C.Id);
			for (int32 Food = 0; Food < Sim().GetNumFoods(); ++Food)
			{
				FEvoFoodAccess Now;
				const bool bEaten = Sim().EvaluateFoodAccess(C.Phenotype, C.Archetype, Food, INDEX_NONE, static_cast<uint8>(Sim().GetFood(Food)->Layer), Now);
				const FEvoMeal& Kept = Meals[Food];
				if (Kept.bEaten != bEaten || Kept.Worth != Now.Worth || Kept.Floor != Now.Floor || Kept.RateScale != Now.RateScale || Kept.Handling != Now.Handling || Kept.Digestion != Now.Digestion || Kept.DietScale != Now.DietScale)
				{
					return FString::Printf(TEXT("animal %d, %s : %.4f gardé, %.4f aujourd'hui"), C.Id, *Sim().GetFood(Food)->Id.ToString(), Kept.Worth, Now.Worth);
				}
			}
		}
		return FString();
	}
END_DEFINE_SPEC(FEvoMealSpec)

void FEvoMealSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Level.Reset(DuplicateObject<UEvoLevelDefinition>(EvoTest::FindLevel(EvoTest::Sandbox), GetTransientPackage()));
		UEvoSimulationConfig* Config = DuplicateObject<UEvoSimulationConfig>(Level->SimulationConfigOverride ? Level->SimulationConfigOverride.Get() : UEvoProjectSettings::LoadRequired(UEvoProjectSettings::Get().SimulationConfig), Level.Get());
		for (TObjectPtr<UEvoSpeciesArchetype>& Kind : Config->Archetypes)
		{
			Kind = DuplicateObject<UEvoSpeciesArchetype>(Kind, Config);
		}
		Level->SimulationConfigOverride = Config;
		StartAgain();
		TestTrue(TEXT("La partie est réglée par la copie"), Sim().GetConfig() == Config);
	});

	It(TEXT("Un réglage changé en pleine partie, puis remis, donne à chaque fois les repas calculés à l'instant"), [this]()
	{
		TestEqual(TEXT("Repas périmés avant tout changement"), FindStale(), FString());
		int32 Mattered = 0;
		const TArray<FSetting> Settings = ListSettings();
		TestTrue(FString::Printf(TEXT("Assez de réglages essayés (%d)"), Settings.Num()), Settings.Num() > 300);
		auto Read = [this]()
		{
			TArray<float> Out;
			for (const FEvoMeal& Meal : FEvoSimulationLab(Sim()).GetMeals(Sim().GetCreatures()[0].Id))
			{
				Out.Append({ Meal.bEaten ? 1.f : 0.f, Meal.Worth, Meal.Floor, Meal.RateScale, Meal.Handling });
			}
			return Out;
		};
		const TArray<float> First = Read();
		for (int32 I = 0; I < Settings.Num(); ++I)
		{
			// Some of these settings are hard on the animals, and they grow old.
			if (I % 25 == 24)
			{
				StartAgain();
			}
			FEvoSimulationLab Lab(Sim());
			const FSetting& Setting = Settings[I];
			TArray<uint8> Kept;
			Kept.SetNumUninitialized(Setting.Property->GetSize());
			Setting.Property->CopyCompleteValue(Kept.GetData(), Setting.Value);
			Change(Setting);
			Lab.StepCreatures(1);
			TestEqual(Setting.Name + TEXT(" changé, repas périmés"), FindStale(), FString());
			Mattered += Read() != First;
			Setting.Property->CopyCompleteValue(Setting.Value, Kept.GetData());
			Lab.StepCreatures(1);
			TestEqual(Setting.Name + TEXT(" remis, repas périmés"), FindStale(), FString());
			TestTrue(Setting.Name + TEXT(" remis, mêmes repas qu'au début"), Read() == First);
		}
		TestTrue(FString::Printf(TEXT("Assez de réglages comptent pour un repas (%d)"), Mattered), Mattered > 10);
	});

	It(TEXT("Une variable de la console agit au pas suivant, et le bilan annoncé la suit"), [this]()
	{
		IConsoleVariable& Metabolism = *EvoCVars::MetabolismScale.AsVariable();
		Sim().RunFor(Sim().GetStepDuration());
		const FEvoCreature& Animal = Sim().GetCreatures()[0];
		const float Before = Sim().EvaluatePerformance(Animal.Phenotype, Animal.Archetype, Animal.Cell).EnergyBurn;
		Metabolism.Set(3.f, ECVF_SetByConsole);
		TestEqual(TEXT("Dépense annoncée, temps arrêté"), Sim().EvaluatePerformance(Animal.Phenotype, Animal.Archetype, Animal.Cell).EnergyBurn, Before);
		Sim().RunFor(Sim().GetStepDuration());
		const FEvoCreature& Same = Sim().GetCreatures()[0];
		TestNearlyEqual(TEXT("Dépense annoncée au pas suivant, le triple"), Sim().EvaluatePerformance(Same.Phenotype, Same.Archetype, Same.Cell).EnergyBurn, 3.f * Before, 0.05f * Before);
	});

	AfterEach([this]()
	{
		Game.Reset();
		Level.Reset();
		Profile.Reset();
	});
}

#endif
