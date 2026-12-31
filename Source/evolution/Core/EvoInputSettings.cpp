// Evolution — the keys of the player.

#include "Core/EvoInputSettings.h"
#include "Core/EvoTypes.h"
#include "Algo/Find.h"
#include "Blueprint/UserWidget.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputDeveloperSettings.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"

#define LOCTEXT_NAMESPACE "EvoKeys"

UEvoInputSettings* UEvoInputSettings::Get(const UObject* Context)
{
	const UUserWidget* Widget = Cast<UUserWidget>(Context);
	const UWorld* World = Context ? Context->GetWorld() : nullptr;
	const ULocalPlayer* Player = Widget && Widget->GetOwningLocalPlayer() ? Widget->GetOwningLocalPlayer() : World ? World->GetFirstLocalPlayerFromController() : nullptr;
	const auto* Subsystem = Player ? Player->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	return Subsystem ? Subsystem->GetUserSettings<UEvoInputSettings>() : nullptr;
}

const FPlayerKeyMapping* UEvoInputSettings::FindMapping(FName Action, EPlayerMappableKeySlot Slot) const
{
	const UEnhancedPlayerMappableKeyProfile* Keys = GetActiveKeyProfile();
	const FKeyMappingRow* Row = Keys ? Keys->GetPlayerMappingRows().Find(Action) : nullptr;
	return Row ? Algo::FindByPredicate(Row->Mappings, [Slot](const FPlayerKeyMapping& One) { return One.GetSlot() == Slot; }) : nullptr;
}

FKey UEvoInputSettings::GetKey(FName Action) const
{
	const FPlayerKeyMapping* Found = FindMapping(Action);
	return Found ? Found->GetCurrentKey() : EKeys::Invalid;
}

FText UEvoInputSettings::Does(FName Action) const
{
	const FPlayerKeyMapping* Found = FindMapping(Action);
	return Found ? Found->GetDisplayName() : FText::GetEmpty();
}

TArray<FName> UEvoInputSettings::GetActions() const
{
	TArray<FName> Out;
	if (const UEnhancedPlayerMappableKeyProfile* Profile = GetActiveKeyProfile()) { Profile->GetPlayerMappingRows().GetKeys(Out); }
	return Out;
}

FText UEvoInputSettings::Word(const UObject* Context, FName Action)
{
	const UEvoInputSettings* Mine = Get(Context);
	return Mine ? Name(Mine->GetKey(Action)) : FText::GetEmpty();
}

FText UEvoInputSettings::Name(const FKey& Key)
{
	if (Key == EKeys::SpaceBar) { return LOCTEXT("Space", "Space"); }
	if (Key == EKeys::Tab) { return LOCTEXT("Tab", "Tab"); }
	if (Key == EKeys::Escape) { return LOCTEXT("Escape", "Esc"); }
	if (Key == EKeys::Equals || Key == EKeys::Add) { return FText::AsCultureInvariant(TEXT("+")); }
	if (Key == EKeys::Hyphen || Key == EKeys::Subtract) { return FText::AsCultureInvariant(TEXT("\u2212")); }
	return Key.GetDisplayName(false);
}

bool UEvoInputSettings::IsFree(const FKey& Key)
{
	if (!Key.IsValid() || Key.IsMouseButton() || Key.IsGamepadKey() || Key.IsModifierKey() || Key.IsAxis1D() || Key.IsAxis2D() || Key.IsTouch()) { return false; }
	static const FKey Kept[] = { EKeys::Escape, EKeys::Up, EKeys::Down, EKeys::Left, EKeys::Right, EKeys::F11, EKeys::Tilde, EKeys::Enter,
		EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine, EKeys::Zero,
		EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive, EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine, EKeys::NumPadZero };
	for (const FKey& One : Kept) { if (Key == One) { return false; } }
	return true;
}

// ------------------------------------------------------------------------------------------------ Changing a key

bool UEvoInputSettings::Give(FName Action, EPlayerMappableKeySlot Slot, const FKey& Key)
{
	FMapPlayerKeyArgs What;
	What.MappingName = Action;
	What.Slot = Slot;
	What.NewKey = Key;
	FGameplayTagContainer Reasons;
	MapPlayerKey(What, Reasons);
	const FPlayerKeyMapping* Now = FindMapping(Action, Slot);
	const bool bGiven = Reasons.IsEmpty() && Now && Now->GetCurrentKey() == Key;
	if (!bGiven)
	{
		UE_LOG(LogEvolution, Warning, TEXT("Keys: %s cannot be given to %s %s"), *Key.ToString(), *Action.ToString(), *Reasons.ToStringSimple());
	}
	return bGiven;
}

EEvoKeyAnswer UEvoInputSettings::Take(FName Action, const FKey& Key, FName& OutSwappedWith)
{
	OutSwappedWith = NAME_None;
	const FPlayerKeyMapping* Mine = FindMapping(Action);
	if (!Mine)
	{
		return EEvoKeyAnswer::NoSuchAction;
	}
	const FKey Before = Mine->GetCurrentKey();
	if (Before == Key)
	{
		return EEvoKeyAnswer::Same;
	}
	if (!IsFree(Key))
	{
		return EEvoKeyAnswer::NotFree;
	}

	struct FStep
	{
		FName Action;
		EPlayerMappableKeySlot Slot;
		FKey From;
		FKey To;
	};
	TArray<FStep> Steps;
	for (const FName Other : GetActions())
	{
		if (Other == Action)
		{
			continue;
		}
		for (const FPlayerKeyMapping& Mapping : FindMappingsInRow(Other))
		{
			if (Mapping.GetCurrentKey() != Key)
			{
				continue;
			}
			// Its first key goes to the other in exchange; a second one (the numeric pad) is only given up.
			const bool bFirstKey = Mapping.GetSlot() == EPlayerMappableKeySlot::First;
			Steps.Add({ Other, Mapping.GetSlot(), Key, bFirstKey ? Before : EKeys::Invalid });
			if (bFirstKey)
			{
				OutSwappedWith = Other;
			}
		}
	}
	Steps.Add({ Action, EPlayerMappableKeySlot::First, Before, Key });

	for (int32 Index = 0; Index < Steps.Num(); ++Index)
	{
		if (Give(Steps[Index].Action, Steps[Index].Slot, Steps[Index].To))
		{
			continue;
		}
		// Half an exchange would leave two actions on one key.
		for (int32 Undone = Index - 1; Undone >= 0; --Undone)
		{
			Give(Steps[Undone].Action, Steps[Undone].Slot, Steps[Undone].From);
		}
		OutSwappedWith = NAME_None;
		return EEvoKeyAnswer::Refused;
	}
	return EEvoKeyAnswer::Kept;
}

FEvoKeyChange UEvoInputSettings::Change(FName Action, const FKey& Key)
{
	FEvoKeyChange Out;
	const FKey Before = GetKey(Action);
	FName SwappedWith;
	Out.Answer = Take(Action, Key, SwappedWith);
	switch (Out.Answer)
	{
	case EEvoKeyAnswer::NotFree:
		Out.Said = FText::Format(LOCTEXT("Taken", "{0} keeps its place: it already has its use in the game."), Name(Key));
		return Out;
	case EEvoKeyAnswer::Refused:
		Out.Said = FText::Format(LOCTEXT("Refused", "{0} could not be given to “{1}”. Nothing has changed."), Name(Key), Does(Action));
		return Out;
	case EEvoKeyAnswer::Kept:
		break;
	default:
		return Out;
	}

	// Chosen now: what was chosen in another age no longer counts.
	FormerKeys.RemoveAll([Action, SwappedWith](const FEvoKeyChoice& One) { return One.Action == Action || One.Action == SwappedWith; });
	if (!WriteAndForgetFormer())
	{
		Out.Answer = EEvoKeyAnswer::NotWritten;
		Out.Said = LOCTEXT("NotWritten", "The disk refuses to write: this key will be forgotten when the game closes.");
	}
	else if (!SwappedWith.IsNone())
	{
		Out.Said = FText::Format(LOCTEXT("Swapped", "{0} was for “{1}”, which takes {2} in exchange."), Name(Key), Does(SwappedWith), Name(Before));
	}
	return Out;
}

bool UEvoInputSettings::ResetKeys()
{
	FGameplayTagContainer Reasons;
	ResetKeyProfileIdToDefault(GetActiveKeyProfileId(), Reasons);
	if (!Reasons.IsEmpty())
	{
		UE_LOG(LogEvolution, Warning, TEXT("Keys: they cannot be those of the first day again %s"), *Reasons.ToStringSimple());
		return false;
	}
	FormerKeys.Reset();
	bFormerKeysCopied = true;
	return WriteAndForgetFormer();
}

// ------------------------------------------------------------------------------------------------ The file, and the keys of before

bool UEvoInputSettings::Write()
{
	const FString& Slot = GetDefault<UEnhancedInputDeveloperSettings>()->InputSettingsSaveSlotName;
	TArray<uint8> Bytes;
	TArray<uint8> Again;
	// The engine does not tell a disk that refuses from one that writes: the file is read again.
	const bool bWritten = UGameplayStatics::SaveGameToMemory(this, Bytes) && UGameplayStatics::SaveDataToSlot(Bytes, Slot, 0)
		&& UGameplayStatics::LoadDataFromSlot(Again, Slot, 0) && Again == Bytes;
	if (!bWritten)
	{
		UE_LOG(LogEvolution, Error, TEXT("Keys: the disk did not write %s, they last until the game closes"), *Slot);
	}
	return bWritten;
}

void UEvoInputSettings::SaveSettings()
{
	Write();
}

bool UEvoInputSettings::WriteAndForgetFormer()
{
	if (!Write())
	{
		return false;
	}
	if (bFormerKeysCopied && !UEvoOptions::Values().Keys.IsEmpty())
	{
		UEvoOptions::Get().Change([](FEvoOptionValues& Values) { Values.Keys.Reset(); });
	}
	return true;
}

bool UEvoInputSettings::RegisterInputMappingContext(const UInputMappingContext* Context)
{
	const bool bRegistered = Super::RegisterInputMappingContext(Context);
	if (bRegistered)
	{
		AdoptFormerKeys();
	}
	return bRegistered;
}

void UEvoInputSettings::AdoptFormerKeys()
{
	bool bChanged = false;
	if (!bFormerKeysCopied)
	{
		FormerKeys = UEvoOptions::Values().Keys;
		bFormerKeysCopied = true;
		bChanged = !FormerKeys.IsEmpty();
	}
	// Changed by the player since: the later choice wins. Looked at before the exchanges below, which change other keys than the one asked for.
	TSet<FName> ChangedSince;
	TSet<FKey> ChosenKeys;
	if (!FormerKeys.IsEmpty())
	{
		for (FName Action : GetActions())
		{
			for (const FPlayerKeyMapping& Mapping : FindMappingsInRow(Action))
			{
				if (!Mapping.IsCustomized()) { continue; }
				ChosenKeys.Add(Mapping.GetCurrentKey());
				if (Mapping.GetSlot() == EPlayerMappableKeySlot::First)
				{
					ChangedSince.Add(Action);
				}
			}
		}
	}
	for (int32 Index = 0; Index < FormerKeys.Num();)
	{
		const FEvoKeyChoice One = FormerKeys[Index];
		bool bSettled = ChangedSince.Contains(One.Action);
		// An action arriving late must wait while another owns the key by choice.
		if (!bSettled && !ChosenKeys.Contains(One.Key))
		{
			FName SwappedWith;
			const EEvoKeyAnswer Answer = Take(One.Action, One.Key, SwappedWith);
			bSettled = Answer == EEvoKeyAnswer::Kept || Answer == EEvoKeyAnswer::Same;
			if (!bSettled)
			{
				UE_LOG(LogEvolution, Display, TEXT("Keys: %s, chosen for %s, waits: %s"), *One.Key.ToString(), *One.Action.ToString(),
					Answer == EEvoKeyAnswer::NoSuchAction ? TEXT("no action of that name yet") : TEXT("it cannot be given"));
			}
		}
		if (bSettled)
		{
			FormerKeys.RemoveAt(Index);
			bChanged = true;
		}
		else
		{
			++Index;
		}
	}
	// Also when nothing changed: a disk that refused last time may write now.
	if (bChanged || !UEvoOptions::Values().Keys.IsEmpty())
	{
		WriteAndForgetFormer();
	}
}

#if WITH_EDITOR
TArray<FName> UEvoInputSettings::GetActionNames()
{
	TArray<FName> Out;
	for (const FDefaultContextSetting& Setting : GetDefault<UEnhancedInputDeveloperSettings>()->DefaultMappingContexts)
	{
		const UInputMappingContext* Keys = Setting.InputMappingContext.LoadSynchronous();
		for (const FEnhancedActionKeyMapping& Mapping : Keys ? Keys->GetMappings() : TArray<FEnhancedActionKeyMapping>())
		{
			if (Mapping.IsPlayerMappable())
			{
				Out.AddUnique(Mapping.GetMappingName());
			}
		}
	}
	return Out;
}
#endif

#undef LOCTEXT_NAMESPACE
