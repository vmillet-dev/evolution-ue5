// Evolution — the keys of the game.

#include "UI/EvoKeys.h"
#include "Core/EvoInputConfig.h"
#include "Core/EvoOptions.h"
#include "InputAction.h"
#include "InputMappingContext.h"

#define LOCTEXT_NAMESPACE "EvoKeys"

const TArray<EvoKeys::FAction>& EvoKeys::GetAll()
{
	// Texts are read again at each call of Does: the language can change meanwhile.
	static const TArray<FAction> All =
	{
		{ TEXT("TogglePause"), LOCTEXT("StopTime", "Stop time"), EKeys::SpaceBar, &UEvoInputConfig::TogglePause },
		{ TEXT("NextHerd"), LOCTEXT("NextHerd", "Next herd"), EKeys::Tab, &UEvoInputConfig::NextHerd },
		{ TEXT("Follow"), LOCTEXT("Follow", "Follow the animal"), EKeys::F, &UEvoInputConfig::Follow },
		{ TEXT("CycleHeatmap"), LOCTEXT("NextLens", "Next lens"), EKeys::H, &UEvoInputConfig::CycleHeatmap },
		{ TEXT("Book"), LOCTEXT("OpenBook", "Open the book"), EKeys::L, &UEvoInputConfig::Book },
		{ TEXT("Undo"), LOCTEXT("Undo", "Undo a gesture"), EKeys::Z, &UEvoInputConfig::Undo },
		{ TEXT("Observe"), LOCTEXT("Observe", "Watch without the interface"), EKeys::P, &UEvoInputConfig::Observe },
		{ TEXT("SpeedUp"), LOCTEXT("Faster", "Faster"), EKeys::Equals, &UEvoInputConfig::SpeedUp },
		{ TEXT("SpeedDown"), LOCTEXT("Slower", "Slower"), EKeys::Hyphen, &UEvoInputConfig::SpeedDown },
	};
	return All;
}

const EvoKeys::FAction* EvoKeys::Find(FName Id) { return GetAll().FindByPredicate([Id](const FAction& A) { return A.Id == Id; }); }

FKey EvoKeys::Get(FName Id)
{
	const FEvoKeyChoice* Chosen = UEvoOptions::Values().Keys.FindByPredicate([Id](const FEvoKeyChoice& C) { return C.Action == Id; });
	const FAction* Action = Find(Id);
	return Chosen && Chosen->Key.IsValid() ? Chosen->Key : Action ? Action->Preset : EKeys::Invalid;
}

FText EvoKeys::Word(FName Id) { return Name(Get(Id)); }

FText EvoKeys::Name(const FKey& Key)
{
	if (Key == EKeys::SpaceBar) { return LOCTEXT("Space", "Space"); }
	if (Key == EKeys::Tab) { return LOCTEXT("Tab", "Tab"); }
	if (Key == EKeys::Escape) { return LOCTEXT("Escape", "Esc"); }
	if (Key == EKeys::Equals || Key == EKeys::Add) { return FText::AsCultureInvariant(TEXT("+")); }
	if (Key == EKeys::Hyphen || Key == EKeys::Subtract) { return FText::AsCultureInvariant(TEXT("\u2212")); }
	return Key.GetDisplayName(false);
}

bool EvoKeys::IsFree(const FKey& Key)
{
	if (!Key.IsValid() || Key.IsMouseButton() || Key.IsGamepadKey() || Key.IsModifierKey() || Key.IsAxis1D() || Key.IsAxis2D() || Key.IsTouch()) { return false; }
	static const FKey Kept[] = { EKeys::Escape, EKeys::Up, EKeys::Down, EKeys::Left, EKeys::Right, EKeys::F11, EKeys::Tilde, EKeys::Enter,
		EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine, EKeys::Zero,
		EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive, EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine, EKeys::NumPadZero };
	for (const FKey& One : Kept) { if (Key == One) { return false; } }
	return true;
}

FText EvoKeys::Change(FName Id, const FKey& Key)
{
	const FAction* Action = Find(Id);
	if (!Action) { return FText::GetEmpty(); }
	if (!IsFree(Key)) { return FText::Format(LOCTEXT("Taken", "{0} keeps its place: it already has its use in the game."), Name(Key)); }
	const FKey Before = Get(Id);
	if (Before == Key) { return FText::GetEmpty(); }
	const FAction* Other = GetAll().FindByPredicate([&Key, Id](const FAction& A) { return A.Id != Id && Get(A.Id) == Key; });
	UEvoOptions::Get().Change([&](FEvoOptionValues& V)
	{
		auto Put = [&V](const FAction& What, const FKey& To)
		{
			V.Keys.RemoveAll([&What](const FEvoKeyChoice& C) { return C.Action == What.Id; });
			// Only what differs from the first day is written.
			if (To != What.Preset) { V.Keys.Add({ What.Id, To }); }
		};
		Put(*Action, Key);
		if (Other) { Put(*Other, Before); }
	});
	return Other ? FText::Format(LOCTEXT("Swapped", "{0} was for “{1}”, which takes {2} in exchange."), Name(Key), Other->Does, Name(Before)) : FText::GetEmpty();
}

UInputMappingContext* EvoKeys::MakeContext(UObject* Outer, const UEvoInputConfig& Config)
{
	if (!Config.MappingContext) { return nullptr; }
	UInputMappingContext* Out = DuplicateObject<UInputMappingContext>(Config.MappingContext, Outer);
	for (const FAction& Action : GetAll())
	{
		const UInputAction* Bound = Config.*(Action.Bound);
		if (!Bound || Get(Action.Id) == Action.Preset) { continue; }
		// Every key the project gave it leaves with the first one (the numeric pad too).
		Out->UnmapAllKeysFromAction(Bound);
		Out->MapKey(Bound, Get(Action.Id));
	}
	return Out;
}

#undef LOCTEXT_NAMESPACE
