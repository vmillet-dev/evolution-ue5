// Evolution — the keys of the player.

#include "Core/EvoInputSettings.h"
#include "Core/EvoOptions.h"
#include "Core/EvoProfile.h"
#include "Core/EvoTypes.h"
#include "Blueprint/UserWidget.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"

#define LOCTEXT_NAMESPACE "EvoKeys"

UEvoInputSettings* UEvoInputSettings::Get(const UObject* Context)
{
	const UUserWidget* Widget = Cast<UUserWidget>(Context);
	const UWorld* World = Context ? Context->GetWorld() : nullptr;
	const ULocalPlayer* Player = Widget && Widget->GetOwningLocalPlayer() ? Widget->GetOwningLocalPlayer() : World ? World->GetFirstLocalPlayerFromController() : nullptr;
	const auto* Subsystem = Player ? Player->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	return Subsystem ? Subsystem->GetUserSettings<UEvoInputSettings>() : nullptr;
}

FKey UEvoInputSettings::GetKey(FName Action) const
{
	const FPlayerKeyMapping* Found = FindCurrentMappingForSlot(Action, EPlayerMappableKeySlot::First);
	return Found ? Found->GetCurrentKey() : EKeys::Invalid;
}

FText UEvoInputSettings::Does(FName Action) const
{
	const FPlayerKeyMapping* Found = FindCurrentMappingForSlot(Action, EPlayerMappableKeySlot::First);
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

void UEvoInputSettings::Give(FName Action, EPlayerMappableKeySlot Slot, const FKey& Key)
{
	FMapPlayerKeyArgs What;
	What.MappingName = Action;
	What.Slot = Slot;
	What.NewKey = Key;
	FGameplayTagContainer Refused;
	MapPlayerKey(What, Refused);
	if (!Refused.IsEmpty()) { UE_LOG(LogEvolution, Error, TEXT("%s cannot be given to %s: %s"), *Key.ToString(), *Action.ToString(), *Refused.ToStringSimple()); }
}

FText UEvoInputSettings::Change(FName Action, const FKey& Key)
{
	const FKey Before = GetKey(Action);
	if (!Before.IsValid() || Before == Key) { return FText::GetEmpty(); }
	if (!IsFree(Key)) { return FText::Format(LOCTEXT("Taken", "{0} keeps its place: it already has its use in the game."), Name(Key)); }
	FText Said;
	for (const FName Other : GetActions())
	{
		if (Other == Action) { continue; }
		for (const FPlayerKeyMapping& Mapping : TSet<FPlayerKeyMapping>(FindMappingsInRow(Other)))
		{
			if (Mapping.GetCurrentKey() != Key) { continue; }
			// Its first key goes to the other in exchange; a second one (the numeric pad) is only given up.
			const bool bFirst = Mapping.GetSlot() == EPlayerMappableKeySlot::First;
			Give(Other, Mapping.GetSlot(), bFirst ? Before : EKeys::Invalid);
			if (bFirst) { Said = FText::Format(LOCTEXT("Swapped", "{0} was for “{1}”, which takes {2} in exchange."), Name(Key), Does(Other), Name(Before)); }
		}
	}
	Give(Action, EPlayerMappableKeySlot::First, Key);
	SaveSettings();
	return Said;
}

void UEvoInputSettings::ResetKeys()
{
	FGameplayTagContainer Refused;
	ResetKeyProfileIdToDefault(GetActiveKeyProfileId(), Refused);
	SaveSettings();
}

bool UEvoInputSettings::RegisterInputMappingContext(const UInputMappingContext* Context)
{
	const bool bDone = Super::RegisterInputMappingContext(Context);
	if (!bDone) { return false; }
	if (!FEvoProfile::IsPlayer())
	{
		FGameplayTagContainer Refused;
		ResetKeyProfileIdToDefault(GetActiveKeyProfileId(), Refused);
	}
	else if (!UEvoOptions::Values().Keys.IsEmpty())
	{
		// Chosen before Enhanced Input kept them.
		const TArray<FEvoKeyChoice> Old = UEvoOptions::Values().Keys;
		for (const FEvoKeyChoice& One : Old) { if (One.Key.IsValid() && GetKey(One.Action).IsValid()) { Give(One.Action, EPlayerMappableKeySlot::First, One.Key); } }
		SaveSettings();
		UEvoOptions::Get().Change([](FEvoOptionValues& Values) { Values.Keys.Reset(); });
	}
	return true;
}

void UEvoInputSettings::SaveSettings() { if (FEvoProfile::IsPlayer()) { Super::SaveSettings(); } }
void UEvoInputSettings::AsyncSaveSettings() { if (FEvoProfile::IsPlayer()) { Super::AsyncSaveSettings(); } }

#undef LOCTEXT_NAMESPACE
