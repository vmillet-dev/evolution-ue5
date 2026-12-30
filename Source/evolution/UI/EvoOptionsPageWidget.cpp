// Evolution — the options.

#include "UI/EvoOptionsPageWidget.h"
#include "UI/Kit/EvoLayout.h"
#include "UI/Kit/EvoRows.h"
#include "UI/Kit/EvoIdButton.h"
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
#include "Core/EvoInputSettings.h"
#include "Planet/EvoGlobePainter.h"
#include "Simulation/EvoSimulation.h"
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
	/** What a line of the page changes, by the name written on the line (UEvoOptionRow::Option). */
	struct FOption
	{
		const TCHAR* Name;
		int32 (*Get)(const UEvoOptions&);
		void (*Set)(UEvoOptions&, int32);
	};
	static const int32 Rates[] = { 60, 120, 144, 0 }, Minutes[] = { 2, 5, 10 }, Scales[] = { 90, 100 };
	template <int32 N> static int32 PlaceOf(const int32 (&List)[N], int32 Value) { for (int32 I = 0; I < N; ++I) { if (List[I] == Value) { return I; } } return INDEX_NONE; }
#define EVO_KEPT(OptionName, Read, Write) { TEXT(OptionName), [](const UEvoOptions& O) { const FEvoOptionValues& V = O.GetKept(); return int32(Read); }, [](UEvoOptions& O, int32 I) { O.Change([I](FEvoOptionValues& V) { Write; }); } }

	/** The language is kept by the engine too: read and changed apart. */
	static const FOption All[] =
	{
		{ TEXT("Quality"), [](const UEvoOptions& O) { return int32(O.GetQuality()); }, [](UEvoOptions& O, int32 I) { O.SetQuality(EEvoQuality(I)); } },
		{ TEXT("Window"), [](const UEvoOptions& O) { return int32(O.GetWindow()); }, [](UEvoOptions& O, int32 I) { O.SetWindow(EEvoWindow(I)); } },
		{ TEXT("Rate"), [](const UEvoOptions& O) { return PlaceOf(Rates, O.GetFrames()); }, [](UEvoOptions& O, int32 I) { O.SetFrames(Rates[I]); } },
		{ TEXT("Language"), nullptr, nullptr },
		EVO_KEPT("Grass", V.Grass, V.Grass = EEvoGrass(I)),
		EVO_KEPT("Edges", V.bEdges, V.bEdges = I > 0),
		EVO_KEPT("StopTime", V.bStopTime, V.bStopTime = I > 0),
		EVO_KEPT("Keep", PlaceOf(Minutes, V.KeepMinutes), V.KeepMinutes = Minutes[I]),
		EVO_KEPT("Hints", V.bHints, V.bHints = I > 0),
		EVO_KEPT("Confirm", V.bConfirm, V.bConfirm = I > 0),
		EVO_KEPT("Told", V.Told, V.Told = EEvoTold(I)),
		EVO_KEPT("TextSize", V.bLargeText, V.bLargeText = I > 0),
		EVO_KEPT("Scale", PlaceOf(Scales, V.InterfaceScale), V.InterfaceScale = Scales[I]),
		EVO_KEPT("Calm", V.bCalm, V.bCalm = I > 0),
		EVO_KEPT("Contrast", V.bContrast, V.bContrast = I > 0),
	};
#undef EVO_KEPT
	static const FOption* Find(FName Name) { for (const FOption& One : All) { if (Name == One.Name) { return &One; } } return nullptr; }
	static FText Pace(float Slider) { return Slider < 0.35f ? LOCTEXT("PaceSlow", "gently") : Slider > 0.65f ? LOCTEXT("PaceFast", "quickly") : LOCTEXT("PaceNormal", "at the usual pace"); }
}

void UEvoOptionsPageWidget::DeclareLayout(FEvoLayoutReader& Layout)
{
	Layout.Rows(GET_MEMBER_NAME_CHECKED(ThisClass, TabPart), NumTabs, TabRows);
	Layout.Rows(GET_MEMBER_NAME_CHECKED(ThisClass, PageArea), NumTabs, Pages);
	Layout.Rows(GET_MEMBER_NAME_CHECKED(ThisClass, SwatchPart), NumSwatches, Swatches);
}

void UEvoOptionsPageWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	EvoRows::Find(KeyPart, KeyRows);
	EvoRows::Find(PageArea, OptionRows);
}

void UEvoOptionsPageWidget::NativeConstruct()
{
	for (int32 I = 0; I < NumTabs; ++I)
	{
		TabRows[I]->Button->Id = I;
		TabRows[I]->Button->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleTab);
	}
	for (UEvoOptionRow* Row : OptionRows)
	{
		if (!EvoOptionTable::Find(Row->Option)) { UE_LOG(LogEvolution, Error, TEXT("Options: \"%s\" stands on the page and changes nothing (EvoOptionTable)"), *Row->Option.ToString()); }
		Row->OnAnswered.AddUniqueDynamic(this, &ThisClass::HandleAnswer);
	}
	for (int32 I = 0; I < KeyRows.Num(); ++I)
	{
		KeyRows[I]->Button->Id = I;
		KeyRows[I]->Button->OnPicked.AddUniqueDynamic(this, &ThisClass::HandleKey);
	}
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

UWidget* UEvoOptionsPageWidget::GetFirstFocus() const { return TabRows.IsValidIndex(Tab) ? TabRows[Tab] : nullptr; }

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
	if (One->Get) { return One->Get(UEvoOptions::Get()); }
	const UEvoGameInstance* Instance = GetGameInstance<UEvoGameInstance>();
	return Instance && Instance->GetLanguage() == TEXT("fr") ? 0 : 1;
}

bool UEvoOptionsPageWidget::Set(const UObject* WorldContext, FName Option, int32 Index)
{
	if (Option == TEXT("Palette") && Index >= 0 && Index < 4) { UEvoOptions::Get().Change([Index](FEvoOptionValues& Values) { Values.Palette = EEvoPalette(Index); }); return true; }
	const EvoOptionTable::FOption* One = EvoOptionTable::Find(Option);
	if (!One || Index < 0) { return false; }
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (One->Set) { One->Set(UEvoOptions::Get(), Index); }
	else if (UEvoGameInstance* Instance = World ? World->GetGameInstance<UEvoGameInstance>() : nullptr) { Instance->SetLanguage(Index == 0 ? TEXT("fr") : TEXT("en")); }
	return true;
}

bool UEvoOptionsPageWidget::Choose(FName Option, int32 Index)
{
	if (!Set(this, Option, Index)) { return false; }
	Said = FText::GetEmpty();
	// What the choice changes is seen once the image has settled.
	if (Tab == Image) { AskPreview(0.7f); }
	RefreshNow();
	return true;
}

TArray<TObjectPtr<UEvoOptionRow>> UEvoOptionsPageWidget::GetTabOptions() const
{
	TArray<TObjectPtr<UEvoOptionRow>> Out;
	EvoRows::Find(Pages[Tab], Out);
	return Out;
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
	UEvoOptions* First = NewObject<UEvoOptions>();
	First->SetToDefaults();
	for (const UEvoOptionRow* Row : GetTabOptions()) { if (const EvoOptionTable::FOption* One = EvoOptionTable::Find(Row->Option); One && One->Set) { One->Set(UEvoOptions::Get(), One->Get(*First)); } }
	if (Tab == Reading) { Set(this, TEXT("Palette"), 0); }
	bool bWritten = true;
	if (Tab == Keys)
	{
		UEvoOptions::Get().Change([First](FEvoOptionValues& Values) { Values.Turning = First->GetKept().Turning; Values.Zooming = First->GetKept().Zooming; });
		UEvoInputSettings* Mine = UEvoInputSettings::Get(this);
		bWritten = !Mine || Mine->ResetKeys();
	}
	Said = bWritten ? LOCTEXT("Reset", "This tab is as it was at the start.") : LOCTEXT("ResetNotWritten", "The disk refuses to write: the former keys will be back when the game starts again.");
	if (Tab == Image) { AskPreview(0.7f); }
	RefreshNow();
}

// ------------------------------------------------------------------------------------------------ Keys

void UEvoOptionsPageWidget::HandleKey(int32 Index) { Listen(KeyRows[Index]->Action); }

void UEvoOptionsPageWidget::Listen(FName Action)
{
	Listening = Listening == Action ? NAME_None : Action;
	if (Listening.IsNone()) { EndListening(); RefreshNow(); return; }
	Said = FText::Format(LOCTEXT("Press", "Press a key for “{0}”. {1} leaves it as it is."), UEvoInputSettings::Get(this)->Does(Action), UEvoInputSettings::Name(EKeys::Escape));
	// The next key is heard here first, wherever it goes afterwards.
	if (!HasFocusInside()) { TakeFocus(); }
	RefreshNow();
}

void UEvoOptionsPageWidget::EndListening()
{
	if (Listening.IsNone()) { return; }
	Listening = NAME_None;
	Said = FText::GetEmpty();
}

void UEvoOptionsPageWidget::Hear(const FKey& Key)
{
	if (Listening.IsNone()) { return; }
	// Ctrl or Shift alone: the key they go with is on its way.
	if (Key.IsModifierKey()) { return; }
	const FName Action = Listening;
	EndListening();
	if (Key != EKeys::Escape && Key != EKeys::Virtual_Gamepad_Back.GetVirtualKey()) { Said = UEvoInputSettings::Get(this)->Change(Action, Key).Said; }
	RefreshNow();
}

FReply UEvoOptionsPageWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Listening.IsNone()) { return Super::NativeOnPreviewKeyDown(Geometry, Event); }
	Hear(Event.GetKey());
	return FReply::Handled();
}

// ------------------------------------------------------------------------------------------------ What is shown

void UEvoOptionsPageWidget::Refresh()
{
	if (!IsOpen()) { return; }
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	const FEvoOptionValues& Values = UEvoOptions::Values();
	for (int32 I = 0; I < NumTabs; ++I)
	{
		SetShown(Pages[I], I == Tab);
		TabRows[I]->SetChosen(I == Tab);
	}
	for (UEvoOptionRow* Row : GetTabOptions())
	{
		Row->SetAnswer(GetChoice(Row->Option));
		if (Row->Option == TEXT("Quality"))
		{
			const EEvoQuality Quality = UEvoOptions::Get().GetQuality();
			Row->SetNote(Quality == EEvoQuality::Light ? LOCTEXT("NoteLight", "Fewer pixels and simpler shadows, the same colours")
				: Quality == EEvoQuality::Balanced ? LOCTEXT("NoteBalanced", "Lighter shadows and reflections") : LOCTEXT("NoteBeautiful", "Everything the game can draw"));
		}
	}
	SetText(SaidText, !Said.IsEmpty() ? Said : Tab == Keys ? LOCTEXT("HowKeys", "Click on a key to change it. The faded ones are fixed.") : FText::GetEmpty());
	EvoKit::SetTone(SaidText, Said.IsEmpty() ? EEvoTone::Quiet : EEvoTone::Glacier);

	if (Tab == Image)
	{
		SetText(FramesText, FramesNow > 0.f ? FText::Format(LOCTEXT("About", "About {0} frames per second"), FMath::RoundToInt32(FramesNow)) : LOCTEXT("Counting", "Counting the frames"));
	}
	else if (Tab == Keys)
	{
		const UEvoInputSettings* Mine = UEvoInputSettings::Get(this);
		for (UEvoKeyRow* Row : KeyRows)
		{
			SetText(Row->DoesText, Mine ? Mine->Does(Row->Action) : FText::GetEmpty());
			Row->ShowKey(UEvoInputSettings::Word(this, Row->Action), Listening == Row->Action);
		}
		TurningTrack->SetValue(Values.Turning);
		ZoomingTrack->SetValue(Values.Zooming);
		SetText(TurningWord, EvoOptionTable::Pace(Values.Turning));
		SetText(ZoomingWord, EvoOptionTable::Pace(Values.Zooming));
	}
	else if (Tab == Reading)
	{
		// An animal of the world behind the page; the species it belongs to, in four colours.
		const UEvoSimulation* Simulation = GetSimulation();
		const FEvoCreature* One = Simulation && Simulation->HasWorld() ? Simulation->GetCreatures().FindByPredicate([](const FEvoCreature& C) { return C.bAlive; }) : nullptr;
		SetShown(SampleDisc, One != nullptr);
		if (One) { SampleDisc->ShowCreature(One->Id); }
		SetText(SampleName, One ? EvoNames::Of(One->Id) : LOCTEXT("SampleNobody", "Evolution"));
		SetText(SampleLine, One ? FText::Format(LOCTEXT("Sample", "{0}. The words of the game are this size."), EvoTell::Doing(*Simulation, *One)) : LOCTEXT("SampleAlone", "The words of the game are this size."));
		static const float Hues[NumSwatches] = { 0.93f, 0.42f, 0.62f, 0.02f };
		for (int32 I = 0; I < NumSwatches; ++I)
		{
			UEvoPortraitDisc* Disc = Swatches[I];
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
