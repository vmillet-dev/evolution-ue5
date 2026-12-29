// Evolution — the options.

#include "UI/EvoOptionsPageWidget.h"
#include "UI/EvoIdButton.h"
#include "UI/EvoKeys.h"
#include "Narrative/EvoNames.h"
#include "UI/EvoPortraitDisc.h"
#include "Narrative/EvoTell.h"
#include "UI/EvoTrack.h"
#include "UI/EvoUIStyle.h"
#include "Game/EvoGameInstance.h"
#include "Core/EvoOptions.h"
#include "Game/EvoPhotoSubsystem.h"
#include "Game/EvoPlayerController.h"
#include "UI/EvoPortraitSubsystem.h"
#include "Planet/EvoGlobePainter.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"

#define LOCTEXT_NAMESPACE "EvoOptionsPage"

namespace EvoOptionTable
{
	using V = FEvoOptionValues;
	struct FOption
	{
		const TCHAR* Name;
		int32 Tab;
		int32 Count;
		bool bSwitch;
		int32 (*Get)(const V&);
		void (*Set)(V&, int32);
	};
	static const int32 Rates[] = { 60, 120, 144, 0 }, Minutes[] = { 2, 5, 10 }, Scales[] = { 90, 100 };
	template <int32 N> static int32 PlaceOf(const int32 (&List)[N], int32 Value) { for (int32 I = 0; I < N; ++I) { if (List[I] == Value) { return I; } } return INDEX_NONE; }

	/** The language is kept by the engine: read and changed apart. */
	static const FOption All[] =
	{
		{ TEXT("Quality"), UEvoOptionsPageWidget::Image, 3, false, [](const V& O) { return int32(O.Quality); }, [](V& O, int32 I) { O.Quality = EEvoQuality(I); } },
		{ TEXT("Window"), UEvoOptionsPageWidget::Image, 3, false, [](const V& O) { return int32(O.Window); }, [](V& O, int32 I) { O.Window = EEvoWindow(I); } },
		{ TEXT("Rate"), UEvoOptionsPageWidget::Image, 4, false, [](const V& O) { return PlaceOf(Rates, O.FramesPerSecond); }, [](V& O, int32 I) { O.FramesPerSecond = Rates[I]; } },
		{ TEXT("Grass"), UEvoOptionsPageWidget::Image, 3, false, [](const V& O) { return int32(O.Grass); }, [](V& O, int32 I) { O.Grass = EEvoGrass(I); } },
		{ TEXT("Edges"), UEvoOptionsPageWidget::Keys, 2, true, [](const V& O) { return int32(O.bEdges); }, [](V& O, int32 I) { O.bEdges = I > 0; } },
		{ TEXT("Language"), UEvoOptionsPageWidget::Game, 2, false, nullptr, nullptr },
		{ TEXT("StopTime"), UEvoOptionsPageWidget::Game, 2, true, [](const V& O) { return int32(O.bStopTime); }, [](V& O, int32 I) { O.bStopTime = I > 0; } },
		{ TEXT("Keep"), UEvoOptionsPageWidget::Game, 3, false, [](const V& O) { return PlaceOf(Minutes, O.KeepMinutes); }, [](V& O, int32 I) { O.KeepMinutes = Minutes[I]; } },
		{ TEXT("Hints"), UEvoOptionsPageWidget::Game, 2, true, [](const V& O) { return int32(O.bHints); }, [](V& O, int32 I) { O.bHints = I > 0; } },
		{ TEXT("Confirm"), UEvoOptionsPageWidget::Game, 2, true, [](const V& O) { return int32(O.bConfirm); }, [](V& O, int32 I) { O.bConfirm = I > 0; } },
		{ TEXT("Told"), UEvoOptionsPageWidget::Game, 3, false, [](const V& O) { return int32(O.Told); }, [](V& O, int32 I) { O.Told = EEvoTold(I); } },
		{ TEXT("TextSize"), UEvoOptionsPageWidget::Reading, 2, false, [](const V& O) { return int32(O.bLargeText); }, [](V& O, int32 I) { O.bLargeText = I > 0; } },
		{ TEXT("Scale"), UEvoOptionsPageWidget::Reading, 2, false, [](const V& O) { return PlaceOf(Scales, O.InterfaceScale); }, [](V& O, int32 I) { O.InterfaceScale = Scales[I]; } },
		{ TEXT("Calm"), UEvoOptionsPageWidget::Reading, 2, true, [](const V& O) { return int32(O.bCalm); }, [](V& O, int32 I) { O.bCalm = I > 0; } },
		{ TEXT("Contrast"), UEvoOptionsPageWidget::Reading, 2, true, [](const V& O) { return int32(O.bContrast); }, [](V& O, int32 I) { O.bContrast = I > 0; } },
	};
	static const FOption* Find(FName Name) { for (const FOption& One : All) { if (Name == One.Name) { return &One; } } return nullptr; }
	static FText Pace(float Slider) { return Slider < 0.35f ? LOCTEXT("PaceSlow", "gently") : Slider > 0.65f ? LOCTEXT("PaceFast", "quickly") : LOCTEXT("PaceNormal", "at the usual pace"); }
}

TArray<FName> UEvoOptionsPageWidget::GetOptions(int32 InTab)
{
	TArray<FName> Out;
	for (const EvoOptionTable::FOption& One : EvoOptionTable::All) { if (One.Tab == InTab) { Out.Add(One.Name); } }
	return Out;
}

int32 UEvoOptionsPageWidget::GetNumChoices(FName Option) { const EvoOptionTable::FOption* One = EvoOptionTable::Find(Option); return One ? One->Count : 0; }

void UEvoOptionsPageWidget::NativeConstruct()
{
	for (int32 I = 0; I < NumTabs; ++I) { if (auto* One = Named<UEvoIdButton>(TEXT("OptionTab"), I)) { One->Id = I; One->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleTab); } }
	for (int32 I = 0; I < UE_ARRAY_COUNT(EvoOptionTable::All); ++I)
	{
		const EvoOptionTable::FOption& Option = EvoOptionTable::All[I];
		for (int32 C = 0; C < (Option.bSwitch ? 1 : Option.Count); ++C) { if (auto* One = Named<UEvoIdButton>(Option.Name, C)) { One->Id = 10 * I + C; One->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleChoice); } }
	}
	for (int32 I = 0; I < NumKeys; ++I) { if (auto* One = Named<UEvoIdButton>(TEXT("KeyButton"), I)) { One->Id = I; One->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleKey); } }
	ResetButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleReset);
	PaletteButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandlePalette);
	TurningTrack->OnMoved.AddUniqueDynamic(this, &ThisClass::HandleTurning);
	ZoomingTrack->OnMoved.AddUniqueDynamic(this, &ThisClass::HandleZooming);
	Super::NativeConstruct();
}

void UEvoOptionsPageWidget::OnOpened()
{
	Said = FText::GetEmpty();
	PreviewTexture = nullptr;
	FramesSince = 0.;
	ShowTab(Tab);
}

void UEvoOptionsPageWidget::OnClosed()
{
	EndListening();
	ShowColours(false);
	PreviewTexture = nullptr;
}

bool UEvoOptionsPageWidget::GoBack()
{
	if (Listening.IsNone()) { return false; }
	EndListening();
	RefreshNow();
	return true;
}

void UEvoOptionsPageWidget::ShowTab(int32 InTab)
{
	EndListening();
	Tab = FMath::Clamp(InTab, 0, NumTabs - 1);
	Said = FText::GetEmpty();
	ShowColours(Tab == Image);
	if (Tab == Image) { AskPreview(0.3f); } else { PreviewAt = 0.; }
	RefreshNow();
}

void UEvoOptionsPageWidget::ShowColours(bool bShown) const { if (AEvoPlayerController* Player = GetEvoController()) { Player->ShowColoursBehindPause(bShown); } }

void UEvoOptionsPageWidget::AskPreview(float Wait) { PreviewAt = FPlatformTime::Seconds() + Wait; }

// ------------------------------------------------------------------------------------------------ Choices

int32 UEvoOptionsPageWidget::GetChoice(FName Option) const
{
	if (Option == TEXT("Palette")) { return int32(UEvoOptions::Values().Palette); }
	const EvoOptionTable::FOption* One = EvoOptionTable::Find(Option);
	if (!One) { return INDEX_NONE; }
	if (One->Get) { return One->Get(UEvoOptions::Values()); }
	const UEvoGameInstance* Instance = GetGameInstance<UEvoGameInstance>();
	return Instance && Instance->GetLanguage() == TEXT("fr") ? 0 : 1;
}

bool UEvoOptionsPageWidget::Set(const UObject* WorldContext, FName Option, int32 Index)
{
	if (Option == TEXT("Palette") && Index >= 0 && Index < 4) { UEvoOptions::Get().Change([Index](FEvoOptionValues& Values) { Values.Palette = EEvoPalette(Index); }); return true; }
	const EvoOptionTable::FOption* One = EvoOptionTable::Find(Option);
	if (!One || Index < 0 || Index >= One->Count) { return false; }
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (One->Set) { UEvoOptions::Get().Change([One, Index](FEvoOptionValues& Values) { One->Set(Values, Index); }); }
	else if (UEvoGameInstance* Instance = World ? World->GetGameInstance<UEvoGameInstance>() : nullptr) { Instance->SetLanguage(Index == 0 ? TEXT("fr") : TEXT("en")); }
	return true;
}

bool UEvoOptionsPageWidget::Choose(FName Option, int32 Index)
{
	const EvoOptionTable::FOption* One = EvoOptionTable::Find(Option);
	if (!One || !Set(this, Option, Index)) { return false; }
	Said = FText::GetEmpty();
	// What the choice changes is seen once the image has settled.
	if (One->Tab == Image) { AskPreview(0.7f); }
	RefreshNow();
	return true;
}

void UEvoOptionsPageWidget::HandleChoice(int32 Code)
{
	const int32 Which = Code / 10;
	if (Which < 0 || Which >= UE_ARRAY_COUNT(EvoOptionTable::All)) { return; }
	const EvoOptionTable::FOption& Option = EvoOptionTable::All[Which];
	Choose(Option.Name, Option.bSwitch ? 1 - GetChoice(Option.Name) : Code % 10);
}

void UEvoOptionsPageWidget::HandlePalette()
{
	UEvoOptions::Get().Change([](FEvoOptionValues& Values) { Values.Palette = EEvoPalette((int32(Values.Palette) + 1) % 4); });
	RefreshNow();
}

void UEvoOptionsPageWidget::HandleTurning(float Value) { UEvoOptions::Get().Change([Value](FEvoOptionValues& Values) { Values.Turning = Value; }); RefreshNow(); }
void UEvoOptionsPageWidget::HandleZooming(float Value) { UEvoOptions::Get().Change([Value](FEvoOptionValues& Values) { Values.Zooming = Value; }); RefreshNow(); }

void UEvoOptionsPageWidget::HandleReset()
{
	EndListening();
	const int32 Which = Tab;
	UEvoOptions::Get().Change([Which](FEvoOptionValues& Values)
	{
		const FEvoOptionValues First;
		for (const EvoOptionTable::FOption& One : EvoOptionTable::All) { if (One.Tab == Which && One.Set) { One.Set(Values, One.Get(First)); } }
		if (Which == Keys) { Values.Keys.Reset(); Values.Turning = First.Turning; Values.Zooming = First.Zooming; }
		if (Which == Reading) { Values.Palette = First.Palette; }
	});
	Said = LOCTEXT("Reset", "This tab is as it was at the start.");
	if (Tab == Image) { AskPreview(0.7f); }
	RefreshNow();
}

// ------------------------------------------------------------------------------------------------ Keys

void UEvoOptionsPageWidget::HandleKey(int32 Index) { if (EvoKeys::GetAll().IsValidIndex(Index)) { Listen(EvoKeys::GetAll()[Index].Id); } }

void UEvoOptionsPageWidget::Listen(FName Action)
{
	Listening = Listening == Action ? NAME_None : Action;
	if (Listening.IsNone()) { EndListening(); RefreshNow(); return; }
	Said = FText::Format(LOCTEXT("Press", "Press a key for “{0}”. {1} leaves it as it is."), EvoKeys::Find(Action)->Does, EvoKeys::Name(EKeys::Escape));
	SetIsFocusable(true);
	SetKeyboardFocus();
	RefreshNow();
}

void UEvoOptionsPageWidget::EndListening()
{
	if (Listening.IsNone()) { return; }
	Listening = NAME_None;
	Said = FText::GetEmpty();
	// Escape and the other keys go back to the game, or to the menu that holds this page.
	if (IsInMenu()) { SetKeyboardFocus(); } else if (FSlateApplication::IsInitialized()) { FSlateApplication::Get().SetAllUserFocusToGameViewport(); }
}

void UEvoOptionsPageWidget::Hear(const FKey& Key)
{
	if (Listening.IsNone()) { return; }
	// Ctrl or Shift alone: the key they go with is on its way.
	if (Key.IsModifierKey()) { return; }
	const FName Action = Listening;
	EndListening();
	if (Key != EKeys::Escape) { Said = EvoKeys::Change(Action, Key); }
	RefreshNow();
}

FReply UEvoOptionsPageWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Listening.IsNone()) { return Super::NativeOnPreviewKeyDown(Geometry, Event); }
	Hear(Event.GetKey());
	return FReply::Handled();
}

// ------------------------------------------------------------------------------------------------ What is shown

void UEvoOptionsPageWidget::ShowChoice(FName Option, int32 Count, bool bSwitch, int32 Chosen)
{
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const FString Name = Option.ToString();
	if (bSwitch)
	{
		UBorder* Lane = Named<UBorder>(*(Name + TEXT("Lane")), 0);
		UBorder* Knob = Named<UBorder>(*(Name + TEXT("Knob")), 0);
		if (!Lane || !Knob) { return; }
		const bool bOn = Chosen > 0;
		Lane->SetBrush(UEvoUIStyle::MakeBox(bOn ? Style.Ivory : FLinearColor::Transparent, 16.f, bOn ? Style.Ivory : UEvoUIStyle::WithAlpha(Style.Ivory, 0.45f), 1.5f));
		Lane->SetHorizontalAlignment(bOn ? HAlign_Right : HAlign_Left);
		Knob->SetBrush(UEvoUIStyle::MakeBox(bOn ? Style.Night : Style.Ivory, 12.f));
		return;
	}
	for (int32 I = 0; I < Count; ++I)
	{
		const bool bOn = I == Chosen;
		if (UButton* Button = Named<UButton>(*Name, I))
		{
			FButtonStyle Look = Style.MakeButton(bOn ? EEvoButtonLook::Solid : EEvoButtonLook::Quiet, FMargin(20.f, 0.f));
			Button->SetStyle(Look);
		}
		if (UTextBlock* Word = Named<UTextBlock>(*(Name + TEXT("Text")), I)) { Word->SetColorAndOpacity(FSlateColor(bOn ? Style.Night : Style.Quiet)); }
	}
}

void UEvoOptionsPageWidget::Refresh()
{
	if (!IsOpen()) { return; }
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const FEvoOptionValues& Values = UEvoOptions::Values();
	for (int32 I = 0; I < NumTabs; ++I)
	{
		SetShown(Named<UWidget>(TEXT("OptionPage"), I), I == Tab);
		if (UTextBlock* Word = Named<UTextBlock>(TEXT("OptionTabText"), I)) { Word->SetColorAndOpacity(FSlateColor(I == Tab ? Style.Ivory : Style.Quiet)); }
		if (UWidget* Mark = Named<UWidget>(TEXT("OptionTabMark"), I)) { Mark->SetVisibility(I == Tab ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden); }
		if (UImage* Sign = Named<UImage>(TEXT("OptionTabSign"), I)) { Sign->SetColorAndOpacity(I == Tab ? Style.Ivory : Style.Quiet); }
	}
	for (const EvoOptionTable::FOption& One : EvoOptionTable::All) { if (One.Tab == Tab) { ShowChoice(One.Name, One.Count, One.bSwitch, GetChoice(One.Name)); } }
	SetText(SaidText, !Said.IsEmpty() ? Said : Tab == Keys ? LOCTEXT("HowKeys", "Click on a key to change it. The faded ones are fixed.") : FText::GetEmpty());
	SaidText->SetColorAndOpacity(FSlateColor(Said.IsEmpty() ? Style.Quiet : Style.Glacier));

	if (Tab == Image)
	{
		SetText(QualityNote, Values.Quality == EEvoQuality::Light ? LOCTEXT("NoteLight", "Fewer pixels and simpler shadows, the same colours")
			: Values.Quality == EEvoQuality::Balanced ? LOCTEXT("NoteBalanced", "Lighter shadows and reflections") : LOCTEXT("NoteBeautiful", "Everything the game can draw"));
		SetText(FramesText, FramesNow > 0.f ? FText::Format(LOCTEXT("About", "About {0} frames per second"), FMath::RoundToInt32(FramesNow)) : LOCTEXT("Counting", "Counting the frames"));
	}
	else if (Tab == Keys)
	{
		for (int32 I = 0; I < NumKeys && I < EvoKeys::GetAll().Num(); ++I)
		{
			const EvoKeys::FAction& Action = EvoKeys::GetAll()[I];
			const bool bWaits = Listening == Action.Id;
			SetText(Named<UTextBlock>(TEXT("KeyDoes"), I), Action.Does);
			SetText(Named<UTextBlock>(TEXT("KeyText"), I), bWaits ? FText::AsCultureInvariant(TEXT("\u2026")) : EvoKeys::Word(Action.Id));
			if (UButton* Cap = Named<UButton>(TEXT("KeyButton"), I))
			{
				FButtonStyle Look = Cap->GetStyle();
				Look.Normal = UEvoUIStyle::MakeBox(FLinearColor::Transparent, Style.ButtonRadius, bWaits ? Style.Glacier : UEvoUIStyle::WithAlpha(Style.Ivory, 0.45f), bWaits ? 2.f : 1.f);
				Cap->SetStyle(Look);
			}
		}
		TurningTrack->SetValue(Values.Turning);
		ZoomingTrack->SetValue(Values.Zooming);
		SetText(TurningWord, EvoOptionTable::Pace(Values.Turning));
		SetText(ZoomingWord, EvoOptionTable::Pace(Values.Zooming));
	}
	else if (Tab == Reading)
	{
		// An animal of the world behind the page; the species it belongs to, in four colours.
		const UEvoSimulationSubsystem* Simulation = GetSimulation();
		const FEvoCreature* One = Simulation && Simulation->HasWorld() ? Simulation->GetCreatures().FindByPredicate([](const FEvoCreature& C) { return C.bAlive; }) : nullptr;
		SetShown(SampleDisc, One != nullptr);
		if (One) { SampleDisc->ShowCreature(One->Id); }
		SetText(SampleName, One ? EvoNames::Of(One->Id) : LOCTEXT("SampleNobody", "Evolution"));
		SetText(SampleLine, One ? FText::Format(LOCTEXT("Sample", "{0}. The words of the game are this size."), EvoTell::Doing(*Simulation, *One)) : LOCTEXT("SampleAlone", "The words of the game are this size."));
		static const float Hues[NumSwatches] = { 0.93f, 0.42f, 0.62f, 0.02f };
		for (int32 I = 0; I < NumSwatches; ++I)
		{
			UEvoPortraitDisc* Disc = Named<UEvoPortraitDisc>(TEXT("Swatch"), I);
			if (!Disc) { continue; }
			SetShown(Disc, One != nullptr);
			if (!One) { continue; }
			FEvoForm Form(One->Archetype, One->Genome);
			Form.Genome.Hue = Hues[I];
			Disc->ShowForm(Form);
		}
		SetText(PaletteNote, Values.Palette == EEvoPalette::Natural ? LOCTEXT("PaletteNatural", "Their own colours") : Values.Palette == EEvoPalette::Protan ? LOCTEXT("PaletteProtan", "Without red (protanopia)")
			: Values.Palette == EEvoPalette::Deutan ? LOCTEXT("PaletteDeutan", "Without green (deuteranopia)") : LOCTEXT("PaletteTritan", "Without blue (tritanopia)"));
	}
}

void UEvoOptionsPageWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	if (!IsOpen()) { return; }
	const double Now = FPlatformTime::Seconds();
	if (FramesSince <= 0.) { FramesSince = Now; Frames = 0; }
	++Frames;
	if (Now - FramesSince >= 1.) { FramesNow = float(Frames / (Now - FramesSince)); FramesSince = Now; Frames = 0; }
	UEvoPhotoSubsystem* Photos = UEvoPhotoSubsystem::Get(this);
	if (Tab != Image || PreviewAt <= 0. || Now < PreviewAt || !Photos) { return; }
	TWeakObjectPtr<UEvoOptionsPageWidget> Self = this;
	const bool bAsked = Photos->TakeNow([Self](int32 Width, int32 Height, const TArray<FColor>& Pixels)
	{
		if (!Self.IsValid() || !Self->IsOpen() || Pixels.Num() != Width * Height) { return; }
		// A wide strip of what is seen: in the middle of the screen, or of the planet beside the menu.
		const bool bMenu = Self->IsInMenu();
		const int32 Wide = Width * (bMenu ? 48 : 62) / 100, High = FMath::Min(Height, Wide * 290 / 900), Left = FMath::Clamp(Width * (bMenu ? 68 : 50) / 100 - Wide / 2, 0, Width - Wide), Top = (Height - High) / 2;
		TArray<FColor> Strip;
		Strip.SetNumUninitialized(Wide * High);
		for (int32 Y = 0; Y < High; ++Y) { for (int32 X = 0; X < Wide; ++X) { FColor C = Pixels[(Top + Y) * Width + Left + X]; C.A = 255; Strip[Y * Wide + X] = C; } }
		Self->PreviewTexture = FEvoGlobePainter::MakeMap(Strip, Wide, High);
		FSlateBrush Brush = Self->Preview->GetBrush();
		Brush.SetResourceObject(Self->PreviewTexture);
		Self->Preview->SetBrush(Brush);
		Self->Preview->SetColorAndOpacity(FLinearColor::White);
	});
	PreviewAt = bAsked ? 0. : Now + 0.2;
}

#undef LOCTEXT_NAMESPACE
