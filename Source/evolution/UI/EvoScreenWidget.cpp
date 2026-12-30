// Evolution — a screen that can be walked through without a mouse.

#include "UI/EvoScreenWidget.h"
#include "Framework/Application/SlateApplication.h"
#include "Slate/SObjectWidget.h"

namespace
{
	/** The first piece that can have the keys, in the order of the tree. */
	TSharedPtr<SWidget> FirstOf(SWidget& Piece, bool bItself = true)
	{
		if (!Piece.GetVisibility().IsVisible() || !Piece.IsEnabled()) { return nullptr; }
		if (bItself && Piece.SupportsKeyboardFocus()) { return Piece.AsShared(); }
		FChildren* Children = Piece.GetChildren();
		for (int32 I = 0; I < Children->Num(); ++I) { if (TSharedPtr<SWidget> Found = FirstOf(Children->GetChildAt(I).Get())) { return Found; } }
		return nullptr;
	}

	uint32 GetPlayer() { return FSlateApplication::Get().GetUserIndexForKeyboard(); }
}

UEvoScreenWidget::UEvoScreenWidget(const FObjectInitializer& Initializer)
	: Super(Initializer)
{
	SetIsFocusable(true);
}

void UEvoScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// The arrows stay in this screen, whatever shows behind it. (Another rule can be chosen in the designer, under Navigation.)
	if (Navigation) { return; }
	SetAllNavigationRules(EUINavigationRule::Stop, NAME_None);
	SetNavigationRuleBase(EUINavigation::Next, EUINavigationRule::Wrap);
	SetNavigationRuleBase(EUINavigation::Previous, EUINavigationRule::Wrap);
}

void UEvoScreenWidget::FreeFocus()
{
	if (FSlateApplication::IsInitialized()) { FSlateApplication::Get().SetAllUserFocusToGameViewport(); }
}

void UEvoScreenWidget::TakeFocus(bool bWalking, const TWeakPtr<SWidget>& Piece)
{
	if (!FSlateApplication::IsInitialized()) { return; }
	if (UEvoScreenWidget* Front = GetFront()) { Front->TakeFocus(bWalking, Piece); return; }
	TSharedPtr<SWidget> To = FindIn(Piece.Pin());
	if (!To) { To = FindFocus(); }
	if (!To) { To = GetCachedWidget(); }
	if (To) { FSlateApplication::Get().SetUserFocus(GetPlayer(), To, bWalking ? EFocusCause::Navigation : EFocusCause::SetDirectly); }
}

TSharedPtr<SWidget> UEvoScreenWidget::FindIn(const TSharedPtr<SWidget>& Piece) const
{
	const TSharedPtr<SWidget> Own = GetCachedWidget();
	const TSharedPtr<SWidget> Found = Piece ? FirstOf(*Piece, Piece != Own) : nullptr;
	FWidgetPath Path;
	return Found && FSlateApplication::Get().GeneratePathToWidgetUnchecked(Found.ToSharedRef(), Path) && Path.ContainsWidget(Own.Get()) ? Found : nullptr;
}

TSharedPtr<SWidget> UEvoScreenWidget::FindFocus() const
{
	if (TSharedPtr<SWidget> Last = FindIn(LastFocus.Pin())) { return Last; }
	const UWidget* First = GetFirstFocus();
	// A row says itself which of its pieces comes first.
	if (const UUserWidget* Row = Cast<UUserWidget>(First); Row && Row->GetDesiredFocusWidget()) { First = Row->GetDesiredFocusWidget(); }
	if (TSharedPtr<SWidget> Wanted = First ? FindIn(First->GetCachedWidget()) : nullptr) { return Wanted; }
	return FindIn(GetCachedWidget());
}

FReply UEvoScreenWidget::NativeOnFocusReceived(const FGeometry& Geometry, const FFocusEvent& Event)
{
	// Whoever gives the keys to a screen, a click beside its pieces included, gives them to one of these.
	const UEvoScreenWidget* Front = GetFront();
	const TSharedPtr<SWidget> Piece = Front ? Front->FindFocus() : FindFocus();
	return Piece ? FReply::Handled().SetUserFocus(Piece.ToSharedRef(), Event.GetCause()) : Super::NativeOnFocusReceived(Geometry, Event);
}

void UEvoScreenWidget::NativeOnFocusChanging(const FWeakWidgetPath& Before, const FWidgetPath& Now, const FFocusEvent& Event)
{
	Super::NativeOnFocusChanging(Before, Now, Event);
	static const FName Holder(TEXT("SObjectWidget"));
	for (int32 I = Now.IsValid() ? Now.Widgets.Num() - 2 : INDEX_NONE; I >= 0; --I)
	{
		const TSharedRef<SWidget>& One = Now.Widgets[I].Widget;
		const UUserWidget* Screen = One->GetType() == Holder ? StaticCastSharedRef<SObjectWidget>(One)->GetWidgetObject() : nullptr;
		if (!Screen || !Screen->IsA<UEvoScreenWidget>()) { continue; }
		// What belongs to a page open in this menu is remembered by that page.
		if (Screen == this) { LastFocus = Now.GetLastWidget(); }
		return;
	}
}

FReply UEvoScreenWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	// A direction that no piece has taken: the one that had the keys went away with what it did. Another one gets them.
	if (FSlateApplication::Get().GetNavigationDirectionFromKey(Event) != EUINavigation::Invalid)
	{
		TakeFocus(true);
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(Geometry, Event);
}
