// Evolution — two saves of a game compared value by value.

#include "Tests/EvoTestCompare.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Save/EvoSaveGame.h"
#include "Save/EvoSaveSubsystem.h"
#include "Tests/EvoTestGame.h"
#include "UObject/UnrealType.h"

namespace
{
	using EvoTest::EPart;

	/** Everything that is not named here belongs to the part of what holds it; at the top, to life. */
	const TMap<FName, EPart>& GetParts()
	{
		static const TMap<FName, EPart> Parts = []
		{
			TMap<FName, EPart> Out;
			for (const TCHAR* Name : { TEXT("DivineEnergy"), TEXT("UndoStack"), TEXT("RedoStack"), TEXT("PendingImpacts"), TEXT("ObjectiveIndex"), TEXT("ObjectiveStartTime"), TEXT("Research"),
				TEXT("Setup"), TEXT("Zones"), TEXT("Blessings"), TEXT("NextZoneId"), TEXT("BlessingsGranted"), TEXT("EstablishedSpeciesSeconds") })
			{
				Out.Add(Name, EPart::Rules);
			}
			for (const TCHAR* Name : { TEXT("Director"), TEXT("Journal"), TEXT("Events"), TEXT("NextEventId"), TEXT("ClimateEventDrift"), TEXT("Chronicle"), TEXT("NextSelectionReportTime"), TEXT("NextHistoryTime"),
				TEXT("KeyEvents"), TEXT("Specimens"), TEXT("AncestorForms"), TEXT("AncestorFormInterval"), TEXT("PopulationHistory"), TEXT("GeneHistory"), TEXT("HistorySampleInterval"), TEXT("SelectionReport"),
				TEXT("SelectionTally"), TEXT("AdaptationReference"), TEXT("AdaptationReferenceTime"), TEXT("AdaptationReferenceGeneration"), TEXT("RecentHighTime"), TEXT("RecentHighPopulation"), TEXT("RecentHighDeaths"),
				TEXT("bBoomInLastWindow"), TEXT("GenerationMilestonesReached"), TEXT("ColonizedBiomes") })
			{
				Out.Add(Name, EPart::Story);
			}
			return Out;
		}();
		return Parts;
	}

	struct FComparer
	{
		EPart Wanted;
		FString Found;

		/** False once a difference is found. */
		bool Struct(const UStruct* Type, const void* A, const void* B, EPart Part, const FString& Path)
		{
			for (TFieldIterator<FProperty> It(Type); It; ++It)
			{
				// The clock of the computer is not part of a game.
				if (It->GetFName() == TEXT("SavedAt")) { continue; }
				const EPart* Own = GetParts().Find(It->GetFName());
				for (int32 I = 0; I < It->ArrayDim; ++I)
				{
					const FString Name = Path + (Path.IsEmpty() ? TEXT("") : TEXT(".")) + It->GetName() + (It->ArrayDim > 1 ? FString::Printf(TEXT("[%d]"), I) : FString());
					if (!Value(*It, It->ContainerPtrToValuePtr<void>(A, I), It->ContainerPtrToValuePtr<void>(B, I), Own ? *Own : Part, Name)) { return false; }
				}
			}
			return true;
		}

		bool Value(const FProperty* Property, const void* A, const void* B, EPart Part, const FString& Path)
		{
			// A whole that is equal has no part that differs; but a part of another kind may hide in it, so only leaves are judged.
			if (Property->Identical(A, B, PPF_None)) { return true; }
			if (const FStructProperty* Inner = CastField<FStructProperty>(Property))
			{
				// Compared as one value by the engine (a text, a path...): nothing to go into.
				if (TFieldIterator<FProperty>(Inner->Struct)) { return Struct(Inner->Struct, A, B, Part, Path); }
			}
			else if (const FArrayProperty* Array = CastField<FArrayProperty>(Property))
			{
				FScriptArrayHelper First(Array, A), Second(Array, B);
				for (int32 I = 0; I < FMath::Min(First.Num(), Second.Num()); ++I)
				{
					if (!Value(Array->Inner, First.GetRawPtr(I), Second.GetRawPtr(I), Part, Path + FString::Printf(TEXT("[%d%s]"), I, *Identify(Array->Inner, First.GetRawPtr(I))))) { return false; }
				}
				if (First.Num() == Second.Num() || Part != Wanted) { return true; }
				Found = FString::Printf(TEXT("%s : %d éléments attendus, %d obtenus"), *Path, First.Num(), Second.Num());
				return false;
			}
			if (Part != Wanted) { return true; }
			FString Expected, Actual;
			Property->ExportTextItem_Direct(Expected, A, nullptr, nullptr, PPF_None);
			Property->ExportTextItem_Direct(Actual, B, nullptr, nullptr, PPF_None);
			// A text that says the same thing in the same words is the same, whatever it was made of.
			if (const FTextProperty* Text = CastField<FTextProperty>(Property); Text && Text->GetPropertyValue(A).ToString() == Text->GetPropertyValue(B).ToString()) { return true; }
			Found = FString::Printf(TEXT("%s : attendu %s, obtenu %s"), *Path, *Expected.Left(120), *Actual.Left(120));
			return false;
		}

		static FString Identify(const FProperty* Inner, const void* Element)
		{
			const FStructProperty* Type = CastField<FStructProperty>(Inner);
			const FIntProperty* Id = Type ? CastField<FIntProperty>(Type->Struct->FindPropertyByName(TEXT("Id"))) : nullptr;
			return Id ? FString::Printf(TEXT(", Id %d"), Id->GetPropertyValue_InContainer(Element)) : FString();
		}
	};
}

FString EvoTest::FindDifference(const UEvoSaveGame& Expected, const UEvoSaveGame& Actual, EPart Part)
{
	FComparer Comparer{ Part };
	Comparer.Struct(UEvoSaveGame::StaticClass(), &Expected, &Actual, EPart::Life, FString());
	return Comparer.Found;
}

UEvoSaveGame* EvoTest::WriteAndRead(const FEvoTestGame& Game)
{
	const TCHAR* Fault = TEXT("la partie n'a rien à garder");
	if (UEvoSaveGame* Taken = Game.Saves().Capture(Game.GetWorld()))
	{
		TArray<uint8> Bytes;
		Fault = TEXT("le monde ne s'écrit pas");
		if (UGameplayStatics::SaveGameToMemory(Taken, Bytes))
		{
			if (UEvoSaveGame* Read = Cast<UEvoSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes)))
			{
				return Read;
			}
			Fault = TEXT("le monde écrit ne se relit pas");
		}
	}
	if (FAutomationTestBase* Test = FAutomationTestFramework::Get().GetCurrentTest())
	{
		Test->AddError(FString::Printf(TEXT("Écrire puis relire la partie : %s"), Fault));
	}
	return NewObject<UEvoSaveGame>();
}

#endif
