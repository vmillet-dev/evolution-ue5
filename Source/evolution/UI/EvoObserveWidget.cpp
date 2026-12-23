// Evolution — watching without the interface, and keeping a picture of it.

#include "UI/EvoObserveWidget.h"
#include "UI/EvoEndTell.h"
#include "UI/EvoKeys.h"
#include "UI/EvoNames.h"
#include "UI/EvoPageWidget.h"
#include "UI/EvoProjector.h"
#include "UI/EvoTell.h"
#include "UI/EvoTrack.h"
#include "UI/EvoUIStyle.h"
#include "Core/EvoOptions.h"
#include "Core/EvoOrbitCameraPawn.h"
#include "Core/EvoPhotoSubsystem.h"
#include "Core/EvoPlayerController.h"
#include "Creatures/EvoCreatureRendererComponent.h"
#include "Planet/EvoHexGrid.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoSkyEnvironment.h"
#include "Save/EvoAlbum.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "Rendering/DrawElements.h"
#include "Slate/WidgetRenderer.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "EvoObserve"

namespace
{
	/** Under the words of a photograph, and of its postcard: the lower part of it goes into the night. */
	const FVector2f PostcardFade[] = { { 0.f, 0.f }, { 0.52f, 0.f }, { 1.f, 0.82f } };
	const FLinearColor PostcardNight = FLinearColor::FromSRGBColor(FColor(6, 16, 19));
	/** Shares of the height of the picture: left and bottom margins, the two lines. */
	constexpr float PostcardMargin = 0.052f, PostcardTitle = 0.086f, PostcardLine = 0.031f;
}

void UEvoObserveWidget::NativeConstruct()
{
	FreeButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleFree);
	WideButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleWide);
	SquareButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleSquare);
	ShootButton->OnClicked.AddUniqueDynamic(this, &ThisClass::Shoot);
	TimeButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleTime);
	LeaveButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleLeave);
	AlbumButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleAlbum);
	LightTrack->OnMoved.AddUniqueDynamic(this, &ThisClass::HandleLight);
	const FVector2f Stops[] = { { 0.f, 0.f }, { 0.55f, 0.55f }, { 1.f, 0.88f } };
	if (!ShadeTexture) { ShadeTexture = UEvoPageWidget::MakeFade(PostcardNight, Stops); }
	FSlateBrush Dark = Shade->GetBrush();
	Dark.SetResourceObject(ShadeTexture);
	Shade->SetBrush(Dark);
	SetVisibility(ESlateVisibility::Collapsed);
	Super::NativeConstruct();
}

// ------------------------------------------------------------------------------------------------ In and out

void UEvoObserveWidget::Enter()
{
	bOn = true;
	Hour = -1.f;
	Said = FText::GetEmpty();
	SaidAt = -1.e9;
	LastMouse.Reset();
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	SetWorldBare(true);
	Wake();
	RefreshNow();
}

void UEvoObserveWidget::SetWorldBare(bool bBare)
{
	AEvoPlayerController* Player = GetEvoController();
	const AEvoPlanet* Planet = Player ? Player->GetPlanet() : nullptr;
	if (!Planet) { return; }
	if (Planet->GetCreatureRenderer()) { Planet->GetCreatureRenderer()->SetBare(bBare); }
	if (bBare) { LensBefore = Player->GetHeatmap(); }
	if (LensBefore > 0) { Player->SetHeatmap(bBare ? 0 : LensBefore); }
}

void UEvoObserveWidget::Leave()
{
	if (!bOn) { return; }
	bOn = false;
	SetVisibility(ESlateVisibility::Collapsed);
	SetWorldBare(false);
	// The hour of the game comes back.
	if (AEvoSkyEnvironment* Sky = Hour >= 0.f ? GetSky() : nullptr) { Sky->HoldSun(FVector::ZeroVector, UEvoOptions::Values().bCalm ? 0.f : 0.5f); }
	Hour = -1.f;
	if (AEvoPlayerController* Player = GetEvoController()) { Player->CurrentMouseCursor = EMouseCursor::Default; }
}

void UEvoObserveWidget::Wake()
{
	Moved = FPlatformTime::Seconds();
	bAsleep = false;
	Controls->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (AEvoPlayerController* Player = GetEvoController()) { Player->CurrentMouseCursor = EMouseCursor::Default; }
}

void UEvoObserveWidget::Watch(const TOptional<FVector2D>& Mouse, bool bTurning)
{
	if (!bOn || !Mouse.IsSet()) { return; }
	// Turning the planet is part of the show: the controls do not come back for that.
	const bool bMoved = LastMouse.IsSet() && FVector2D::DistSquared(*LastMouse, *Mouse) > 9.;
	if (bMoved && !bTurning) { Wake(); }
	if (!LastMouse.IsSet() || bMoved) { LastMouse = Mouse; }
}

bool UEvoObserveWidget::CoversPoint(const FVector2D& ScreenPoint) const
{
	if (!bOn || bAsleep) { return false; }
	for (const UWidget* Piece : { FramePart.Get(), LightPart.Get(), static_cast<UWidget*>(ShootButton.Get()), static_cast<UWidget*>(LeaveButton.Get()), KeptPart.Get() }) { if (IsUnder(Piece, ScreenPoint)) { return true; } }
	return false;
}

// ------------------------------------------------------------------------------------------------ The frame, the hour, time

FBox2D UEvoObserveWidget::GetFrameBox(const FVector2D& Size) const
{
	if (Framing == EEvoFraming::Free) { return FBox2D(FVector2D::ZeroVector, Size); }
	// Above the controls.
	const FBox2D Room(FVector2D(100., 100.), FVector2D(Size.X - 100., Size.Y - 210.));
	const double Shape = Framing == EEvoFraming::Square ? 1. : 16. / 9., High = FMath::Min(Room.GetSize().Y, Room.GetSize().X / Shape);
	const FVector2D Half(0.5 * High * Shape, 0.5 * High);
	return FBox2D(Room.GetCenter() - Half, Room.GetCenter() + Half);
}

void UEvoObserveWidget::SetFraming(EEvoFraming InFraming)
{
	Framing = InFraming;
	Wake();
	RefreshNow();
}

AEvoSkyEnvironment* UEvoObserveWidget::GetSky() const { for (TActorIterator<AEvoSkyEnvironment> It(GetWorld()); It; ++It) { return *It; } return nullptr; }

FVector UEvoObserveWidget::GetPlace() const
{
	const AEvoPlayerController* Player = GetEvoController();
	const AEvoOrbitCameraPawn* Camera = Player ? Player->GetCameraPawn() : nullptr;
	return Camera ? Camera->GetFocusDirection() : FVector::UpVector;
}

void UEvoObserveWidget::SetHour(float InHour)
{
	AEvoSkyEnvironment* Sky = GetSky();
	if (!Sky) { return; }
	Hour = InHour < 0.f ? -1.f : FMath::Clamp(InHour, 0.f, 23.99f);
	if (Hour < 0.f) { Sky->HoldSun(FVector::ZeroVector); }
	else { Sky->HoldHour(GetPlace(), Hour); }
	Wake();
	RefreshNow();
}

float UEvoObserveWidget::GetHour() const { const AEvoSkyEnvironment* Sky = GetSky(); return Hour >= 0.f ? Hour : Sky ? Sky->GetHourAt(GetPlace()) : 12.f; }

void UEvoObserveWidget::HandleTime()
{
	if (UEvoSimulationSubsystem* Simulation = GetSimulation()) { Simulation->TogglePause(); }
	Wake();
	RefreshNow();
}

FText UEvoObserveWidget::SayHour(float H, bool bShort)
{
	H = FMath::Fmod(H + 24.f, 24.f);
	if (H < 4.5f || H >= 21.f) { return bShort ? LOCTEXT("Night", "night") : LOCTEXT("AtNight", "at night"); }
	if (H < 6.5f) { return bShort ? LOCTEXT("Dawn", "dawn") : LOCTEXT("AtDawn", "at dawn"); }
	if (H < 9.f) { return bShort ? LOCTEXT("EarlyMorning", "early morning") : LOCTEXT("InEarlyMorning", "in the early morning"); }
	if (H < 11.5f) { return bShort ? LOCTEXT("Morning", "morning") : LOCTEXT("InMorning", "in the morning"); }
	if (H < 13.f) { return bShort ? LOCTEXT("Noon", "noon") : LOCTEXT("AtNoon", "at noon"); }
	if (H < 17.f) { return bShort ? LOCTEXT("Afternoon", "afternoon") : LOCTEXT("InAfternoon", "in the afternoon"); }
	if (H < 19.f) { return bShort ? LOCTEXT("Evening", "evening") : LOCTEXT("InEvening", "in the evening"); }
	return bShort ? LOCTEXT("Dusk", "dusk") : LOCTEXT("AtDusk", "at dusk");
}

// ------------------------------------------------------------------------------------------------ Who, where, when

void UEvoObserveWidget::FindSubject()
{
	const AEvoPlayerController* Player = GetEvoController();
	const AEvoPlanet* Planet = Player ? Player->GetPlanet() : nullptr;
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	Subject = INDEX_NONE;
	if (!Planet || !Simulation || !Simulation->HasWorld()) { return; }
	const FVector2D Size = GetCachedGeometry().GetLocalSize();
	const FEvoProjector View(*Player, GetCachedGeometry());
	if (!View.IsReady() || Size.X < 1.) { return; }
	const FBox2D Box = GetFrameBox(Size);
	const FEvoHexGrid& Grid = Simulation->GetGrid();
	const FVector3f Under(Planet->GetActorTransform().InverseTransformVectorNoScale(GetPlace()));
	// Beyond the horizon of the planet, or so far that nobody would know it.
	const float Close = FMath::Cos(12.f * Grid.GetMeanCellAngle());
	double Best = 1.e9;
	for (const FEvoCreature& C : Simulation->GetCreatures())
	{
		FVector Feet;
		FVector2D On, Side;
		float Half = 0.f, Middle = 0.f;
		if (!C.bAlive || (Grid.GetCellCenter(C.Cell) | Under) < Close || !Planet->GetCreatureLocation(C.Id, Feet) || !Planet->GetCreatureRenderer()->GetCreatureSize(C.Id, Half, Middle)) { continue; }
		const FVector Up = (Feet - Planet->GetPlanetCenter()).GetSafeNormal(), Body = Feet + Middle * Up;
		if (((View.GetCamera() - Body).GetSafeNormal() | Up) < 0.02 || !View.Project(Body, On) || !View.Project(Body + Middle * Up, Side) || !Box.IsInside(On)) { continue; }
		// Large enough to be recognised: a fortieth of the picture.
		const double Reach = FVector2D::Distance(On, Side) * Half / FMath::Max(Middle, 1.f);
		if (Reach < Box.GetSize().Y / 40.) { continue; }
		const double Away = FVector2D::Distance(On, Box.GetCenter()) / Box.GetSize().Y - 0.35 * FMath::Min(Reach / Box.GetSize().Y, 1.) - (C.Id == Player->GetSelectedCreature() ? 10. : 0.);
		if (Away < Best) { Best = Away; Subject = C.Id; }
	}
}

void UEvoObserveWidget::Refresh()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const AEvoPlayerController* Player = GetEvoController();
	const AEvoPlanet* Planet = Player ? Player->GetPlanet() : nullptr;
	if (!bOn || !Simulation || !Simulation->HasWorld() || !Planet) { return; }
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	FindSubject();
	const FEvoCreature* Who = Simulation->FindCreature(Subject);
	const int32 Cell = Who ? Who->Cell : Simulation->GetGrid().FindNearestCell(FVector3f(Planet->GetActorTransform().InverseTransformVectorNoScale(GetPlace())));
	const FText Place = EvoTell::Place(*Simulation, Cell), When = EvoTell::When(*Simulation, Simulation->GetSimTime(), Cell);
	const float Now = GetHour();
	// A postcard: the name large, the place under it, nothing else. Without anybody, the place is its name.
	Title = FText::Format(LOCTEXT("Title", "{0}, {1}"), Who ? EvoNames::Of(Who->Id) : Place, SayHour(Now, false));
	Line = Who ? FText::Format(LOCTEXT("Line", "{0}, {1}"), Place, When) : EvoTell::Capital(When);
	SetText(TitleText, Title);
	SetText(LineText, Line);
	SetText(LightText, SayHour(Now, true));
	if (!LightTrack->HasMouseCapture()) { LightTrack->SetValue(Now / 24.f); }
	TimeSign->SetBrushFromTexture(Style.FindSign(Simulation->IsPaused() ? TEXT("Play") : TEXT("Pause")));
	TimeSign->SetDesiredSizeOverride(FVector2D(30.));
	SetText(LeaveKeyText, EvoKeys::Name(EKeys::Escape));
	for (const TPair<EEvoFraming, const TCHAR*>& One : { TPair<EEvoFraming, const TCHAR*>(EEvoFraming::Free, TEXT("Free")), TPair<EEvoFraming, const TCHAR*>(EEvoFraming::Wide, TEXT("Wide")), TPair<EEvoFraming, const TCHAR*>(EEvoFraming::Square, TEXT("Square")) })
	{
		const bool bChosen = One.Key == Framing;
		if (UTextBlock* Text = Named<UTextBlock>(*(FString(One.Value) + TEXT("Text")))) { Text->SetColorAndOpacity(FSlateColor(bChosen ? Style.Ivory : Style.Quiet)); }
		if (UImage* Mark = Named<UImage>(*(FString(One.Value) + TEXT("Mark")))) { Mark->SetVisibility(bChosen ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden); }
	}
	// What became of the last one, for a few seconds.
	const bool bSaid = FPlatformTime::Seconds() - SaidAt < 5.;
	SetShown(KeptPart, bSaid);
	if (!bSaid) { return; }
	SetText(KeptText, Said);
	UEvoAlbumSubsystem* Album = UEvoAlbumSubsystem::Get(this);
	UTexture2D* Picture = Album && LastPhoto > 0 ? Album->GetPicture(LastPhoto, false) : nullptr;
	SetShown(KeptPicture, Picture != nullptr);
	SetShown(AlbumButton, LastPhoto > 0);
	if (Picture)
	{
		KeptPicture->SetBrushFromTexture(Picture);
		KeptPicture->SetDesiredSizeOverride(FVector2D(56. * Picture->GetSizeX() / FMath::Max(Picture->GetSizeY(), 1), 56.));
	}
}

void UEvoObserveWidget::NativeTick(const FGeometry& Geometry, float InDeltaTime)
{
	Super::NativeTick(Geometry, InDeltaTime);
	if (!bOn) { return; }
	const double Now = FPlatformTime::Seconds();
	// The camera goes round the planet: the hour chosen stays that of the place on the screen.
	if (AEvoSkyEnvironment* Sky = Hour >= 0.f ? GetSky() : nullptr) { Sky->HoldHour(GetPlace(), Hour); }
	const bool bBusy = LightTrack->HasMouseCapture() || bShooting;
	if (bBusy) { Moved = Now; }
	const float Awake = float(Now - Moved), Fade = UEvoOptions::Values().bCalm ? (Awake < SleepAfter ? 1.f : 0.f) : 1.f - FMath::SmoothStep(0.f, 0.4f, Awake - SleepAfter);
	Controls->SetRenderOpacity(Fade);
	if (Fade <= 0.f && !bAsleep)
	{
		// The mouse leaves with the rest. Hidden, not only transparent: thin outlines do not fade.
		bAsleep = true;
		Controls->SetVisibility(ESlateVisibility::Hidden);
		if (AEvoPlayerController* Player = GetEvoController()) { Player->CurrentMouseCursor = EMouseCursor::None; }
	}
	const FBox2D Box = GetFrameBox(Geometry.GetLocalSize());
	if (UCanvasPanelSlot* Frame = Cast<UCanvasPanelSlot>(Caption->Slot))
	{
		// Inside the frame, above the controls when it is the whole screen.
		Frame->SetPosition(FVector2D(Box.Min.X + 38., FMath::Min(Box.Max.Y - 34., Geometry.GetLocalSize().Y - 190.)));
		Frame->SetSize(FVector2D(FMath::Max(200., Box.GetSize().X - 76.), 130.));
	}
	const float Light = 1.f - FMath::Clamp(float(Now - Lit) / 0.35f, 0.f, 1.f);
	Flash->SetRenderOpacity(UEvoOptions::Values().bCalm ? 0.f : 0.85f * Light * Light);
}

int32 UEvoObserveWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	// The tree is already drawn: these come over it, so no piece of it may stand on a corner.
	const int32 Top = Super::NativePaint(Args, Geometry, Cull, Out, Layer, Style, bParentEnabled);
	const float Seen = bOn && !bAsleep ? Controls->GetRenderOpacity() * GetRenderOpacity() : 0.f;
	if (Seen <= 0.f) { return Top; }
	// Four corners: what the picture takes.
	FBox2D Box = GetFrameBox(Geometry.GetLocalSize());
	if (Framing == EEvoFraming::Free) { Box = Box.ExpandBy(-16.); }
	constexpr double Arm = 60.;
	const FLinearColor Ink = UEvoUIStyle::WithAlpha(UEvoUIStyle::Get().Ivory, 0.95f * Seen);
	for (const FVector2D& Sign : { FVector2D(-1., -1.), FVector2D(1., -1.), FVector2D(1., 1.), FVector2D(-1., 1.) })
	{
		const FVector2D Corner = Box.GetCenter() + Sign * Box.GetExtent();
		FSlateDrawElement::MakeLines(Out, Top + 1, Geometry.ToPaintGeometry(), { Corner - FVector2D(Sign.X * Arm, 0.), Corner, Corner - FVector2D(0., Sign.Y * Arm) }, ESlateDrawEffect::None, Ink, true, 2.5f);
	}
	return Top + 1;
}

// ------------------------------------------------------------------------------------------------ The photograph

bool UEvoObserveWidget::Print(const TArray<FColor>& Picture, int32 Width, int32 Height, const FText& InTitle, const FText& InLine, TArray<FColor>& Out)
{
	if (Picture.Num() != Width * Height || Width < 16 || Height < 16) { return false; }
	UTexture2D* Front = UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8);
	if (!Front) { return false; }
	Front->SRGB = true;
	Front->NeverStream = true;
	void* Data = Front->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
	FMemory::Memcpy(Data, Picture.GetData(), Picture.Num() * sizeof(FColor));
	Front->GetPlatformData()->Mips[0].BulkData.Unlock();
	Front->UpdateResource();
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	FSlateBrush Whole, Night;
	Whole.SetResourceObject(Front);
	Whole.ImageSize = FVector2D(Width, Height);
	Night.SetResourceObject(UEvoPageWidget::MakeFade(PostcardNight, PostcardFade));
	// On a square picture, the name keeps to its width.
	const float Side = PostcardMargin * Height, Room = Width - 2.f * Side;
	const TSharedRef<SWidget> Card = SNew(SOverlay)
		+ SOverlay::Slot()[SNew(SImage).Image(&Whole)]
		+ SOverlay::Slot()[SNew(SImage).Image(&Night)]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(Side, Side)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[SNew(SBox).MaxDesiredWidth(Room)[SNew(STextBlock).Text(InTitle).Font(Style.MakeFont(PostcardTitle * Height)).ColorAndOpacity(Style.Ivory).AutoWrapText(true).LineHeightPercentage(0.9f)]]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.012f * Height, 0.f, 0.f)[SNew(SBox).MaxDesiredWidth(Room)[SNew(STextBlock).Text(InLine).Font(Style.MakeFont(PostcardLine * Height)).ColorAndOpacity(Style.Ivory).AutoWrapText(true)]]
		];
	// Slate writes the colours of a picture itself, as on the screen; the target must not turn them a second time (the one the renderer makes does).
	UTextureRenderTarget2D* Target = NewObject<UTextureRenderTarget2D>(GetTransientPackage());
	Target->ClearColor = FLinearColor::Black;
	Target->InitCustomFormat(Width, Height, PF_B8G8R8A8, true);
	Target->UpdateResourceImmediate(true);
	FWidgetRenderer Renderer(true);
	Renderer.DrawWidget(Target, Card, FVector2D(Width, Height), 0.f, false);
	FTextureRenderTargetResource* Resource = Target->GameThread_GetRenderTargetResource();
	FReadSurfaceDataFlags Flags(RCM_UNorm);
	Flags.SetLinearToGamma(false);
	if (!Resource || !Resource->ReadPixels(Out, Flags) || Out.Num() != Width * Height) { return false; }
	for (FColor& One : Out) { One.A = 255; }
	return true;
}

void UEvoObserveWidget::Shoot()
{
	UEvoPhotoSubsystem* Photos = UEvoPhotoSubsystem::Get(this);
	UEvoAlbumSubsystem* Album = UEvoAlbumSubsystem::Get(this);
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	if (!bOn || bShooting || !Photos || !Album || !Simulation || !Simulation->HasWorld()) { return; }
	auto Tell = [this](const FText& What) { Said = What; SaidAt = FPlatformTime::Seconds(); Wake(); RefreshNow(); };
	if (Album->IsFull()) { LastPhoto = 0; Tell(FText::Format(LOCTEXT("Full", "The album is full: {0} photographs. Take some away first."), UEvoAlbumSubsystem::MaxPhotos)); return; }
	RefreshNow();
	FEvoPhotoCard Card;
	Card.Title = Title;
	Card.Line = Line;
	Card.Hour = GetHour();
	Card.Seconds = Simulation->GetSimTime();
	Card.GameId = Simulation->GetSetup().GameId;
	if (const FEvoCreature* Who = Simulation->FindCreature(Subject))
	{
		const FEvoSpecies* Species = Simulation->FindSpecies(Who->SpeciesId);
		Card.Creature = Who->Id;
		Card.SpeciesId = Who->SpeciesId;
		Card.Species = Species ? Species->Name : FText::GetEmpty();
		Card.Cell = Who->Cell;
	}
	else if (const AEvoPlanet* Planet = GetEvoController()->GetPlanet()) { Card.Cell = Simulation->GetGrid().FindNearestCell(FVector3f(Planet->GetActorTransform().InverseTransformVectorNoScale(GetPlace()))); }
	if (const UEvoPlanetSubsystem* Planets = UEvoPlanetSubsystem::Get(this))
	{
		Card.Planet = Planets->GetCurrent() ? Planets->GetCurrent()->Id : 0;
		Card.PlanetName = Planets->GetNameOfNow(*Simulation);
	}
	const FVector2D Size = GetCachedGeometry().GetLocalSize();
	const FBox2D Box = GetFrameBox(Size);
	const FVector2D From = Box.Min / Size, To = Box.Max / Size;
	TWeakObjectPtr<UEvoObserveWidget> Self(this);
	bShooting = Photos->TakeNow([Self, Card, From, To](int32 Width, int32 Height, const TArray<FColor>& Pixels) mutable
	{
		UEvoObserveWidget* Here = Self.Get();
		if (!Here) { return; }
		const int32 X0 = FMath::Clamp(FMath::RoundToInt32(From.X * Width), 0, Width - 1), Y0 = FMath::Clamp(FMath::RoundToInt32(From.Y * Height), 0, Height - 1);
		const int32 W = FMath::Clamp(FMath::RoundToInt32(To.X * Width), X0 + 1, Width) - X0, H = FMath::Clamp(FMath::RoundToInt32(To.Y * Height), Y0 + 1, Height) - Y0;
		TArray<FColor> Picture, Front;
		if (Pixels.Num() == Width * Height)
		{
			Picture.SetNumUninitialized(W * H);
			for (int32 Y = 0; Y < H; ++Y) { FMemory::Memcpy(&Picture[Y * W], &Pixels[(Y0 + Y) * Width + X0], W * sizeof(FColor)); }
			for (FColor& One : Picture) { One.A = 255; }
		}
		Card.Width = W;
		Card.Height = H;
		UEvoAlbumSubsystem* Kept = UEvoAlbumSubsystem::Get(Here);
		Here->Lit = FPlatformTime::Seconds();
		auto End = [Self](const FEvoPhotoCard* Done, const FText& Why)
		{
			UEvoObserveWidget* There = Self.Get();
			if (!There) { return; }
			There->bShooting = false;
			There->LastPhoto = Done ? Done->Number : 0;
			There->Said = Done ? LOCTEXT("Kept", "Kept in your photographs") : Why;
			There->SaidAt = FPlatformTime::Seconds();
			There->Wake();
			There->RefreshNow();
		};
		if (!Kept || !Print(Picture, W, H, Card.Title, Card.Line, Front)) { End(nullptr, LOCTEXT("NoPicture", "No picture could be taken now.")); return; }
		Kept->Add(MoveTemp(Card), MoveTemp(Picture), MoveTemp(Front), End);
	});
	if (!bShooting) { LastPhoto = 0; Tell(LOCTEXT("NoPicture", "No picture could be taken now.")); }
}

#undef LOCTEXT_NAMESPACE
