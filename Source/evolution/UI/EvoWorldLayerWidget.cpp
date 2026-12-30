// Evolution — what the interface draws over the world and ties to it.

#include "UI/EvoWorldLayerWidget.h"
#include "UI/EvoAimWidget.h"
#include "UI/EvoAnimalCardWidget.h"
#include "UI/EvoEdgeCardWidget.h"
#include "UI/EvoHerdSubsystem.h"
#include "UI/EvoLabCardWidget.h"
#include "UI/EvoMarksWidget.h"
#include "UI/EvoNewsSubsystem.h"
#include "UI/EvoPlaceCardWidget.h"
#include "UI/EvoProjector.h"
#include "UI/EvoStakesCardWidget.h"
#include "UI/EvoUIStyle.h"
#include "UI/EvoYearCardWidget.h"
#include "Creatures/EvoCreatureRendererComponent.h"
#include "Game/EvoPlayerController.h"
#include "Narrative/EvoNames.h"
#include "Narrative/EvoTell.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Planet/EvoPlanet.h"
#include "Powers/EvoPowerAction.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Powers/EvoPowerWords.h"
#include "Simulation/EvoHexGrid.h"
#include "Simulation/EvoSimulation.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "EvoUI"

void UEvoWorldLayerWidget::DeclareLayout(FEvoLayoutReader& Layout)
{
	Layout.OnCanvas({ GET_MEMBER_NAME_CHECKED(ThisClass, AnimalCard), GET_MEMBER_NAME_CHECKED(ThisClass, StakesCard), GET_MEMBER_NAME_CHECKED(ThisClass, LabCard),
		GET_MEMBER_NAME_CHECKED(ThisClass, PlaceCard), GET_MEMBER_NAME_CHECKED(ThisClass, EdgeCard), GET_MEMBER_NAME_CHECKED(ThisClass, YearCard),
		GET_MEMBER_NAME_CHECKED(ThisClass, AxisHandle), GET_MEMBER_NAME_CHECKED(ThisClass, AxisPill) });
}

void UEvoWorldLayerWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Rest.Read({ EdgeCard, YearCard });
}

void UEvoWorldLayerWidget::NativeConstruct()
{
	AxisHandle->OnDragged.AddUniqueDynamic(this, &ThisClass::HandleAxis);
	EdgeCard->OnPressed.AddUniqueDynamic(this, &ThisClass::HandleEdge);
	for (UWidget* Piece : TArray<UWidget*>{ AxisHandle, AxisPill }) { ShowAs(Piece, false); }
	Super::NativeConstruct();
}

int32 UEvoWorldLayerWidget::GetHerdAt(const FVector2D& Mouse) const { return Marks->GetHerdAt(Mouse); }
int32 UEvoWorldLayerWidget::GetNewsAt(const FVector2D& Mouse) const { return Signs->GetHerdAt(Mouse); }

TOptional<double> UEvoWorldLayerWidget::GetYearLeft() const
{
	if (!YearCard->HasAppeared())
	{
		return {};
	}
	return GetCachedGeometry().GetLocalSize().X + Rest.Of(YearCard).X - YearCard->GetDesiredSize().X;
}

void UEvoWorldLayerWidget::Update(FEvoLayerState&& InState, float InDeltaTime)
{
	State = MoveTemp(InState);
	// Watching: nothing of the game stays on the screen.
	for (UWidget* Piece : TArray<UWidget*>{ TopVeil, Aim, Marks, Signs }) { ShowAs(Piece, !State.bObserving, ESlateVisibility::HitTestInvisible); }
	const AEvoPlayerController* Controller = GetEvoController();
	const UEvoSimulation* Simulation = GetSimulation();
	TArray<FEvoAimLine> Lines;
	if (Controller && Controller->GetPlanet() && Controller->GetPlanet()->GetGrid() && Simulation && Simulation->HasWorld())
	{
		const FEvoProjector View(*Controller, GetCachedGeometry());
		UpdateAim(View, InDeltaTime, Lines);
		UpdateAnimal(View, InDeltaTime, Lines);
		UpdatePlace(View, InDeltaTime, Lines);
		UpdateMarks(View, InDeltaTime);
		UpdateSigns(View, Lines);
	}
	Aim->SetLines(MoveTemp(Lines));
}

bool UEvoWorldLayerWidget::LocateGround(const FEvoProjector& View, const FVector3f& Direction, int32 Cell, TConstArrayView<FBox2D> Edges, FVector2D& Out) const
{
	const AEvoPlanet* Planet = GetEvoController()->GetPlanet();
	const FVector World = Planet->GetActorTransform().TransformPosition(FVector(Direction) * Planet->GetGroundOrWaterRadius(FVector(Direction), GetSimulation()->GetGrid().FindNearestCell(Direction, Cell)));
	// On the very rim of the planet a place is seen from its side: it counts as hidden.
	const FBox2D Room(FVector2D(12., 96.), FVector2D(View.GetSize().X - 12., State.TrayTop - 8.));
	if (((World - Planet->GetPlanetCenter()).GetSafeNormal() | (View.GetCamera() - World).GetSafeNormal()) <= 0.08 || !View.Project(World, Out) || !Room.IsInside(Out)) { return false; }
	const FBox2D Whole(Out - FVector2D(44., 108.), Out + FVector2D(44., 4.));
	return !Edges.ContainsByPredicate([&Whole](const FBox2D& Edge) { return Edge.Intersect(Whole); });
}

bool UEvoWorldLayerWidget::LocateAnimal(const FEvoProjector& View, int32 CreatureId, FVector2D& OutBody, float& OutReach) const
{
	const AEvoPlayerController* Controller = GetEvoController();
	const AEvoPlanet* Planet = Controller ? Controller->GetPlanet() : nullptr;
	FVector Feet;
	float Half = 1.f, Middle = 1.f;
	if (!Planet || !View.IsReady() || !Planet->GetCreatureLocation(CreatureId, Feet) || !Planet->GetCreatureRenderer()->GetCreatureSize(CreatureId, Half, Middle)) { return false; }
	const FVector Up = (Feet - Planet->GetPlanetCenter()).GetSafeNormal(), Body = Feet + Up * Middle;
	const FVector Side = FRotationMatrix(Controller->PlayerCameraManager->GetCameraRotation()).GetUnitAxis(EAxis::Y);
	FVector2D End;
	if ((Up | (View.GetCamera() - Feet)) <= 0. || !View.Project(Body, OutBody) || !View.Project(Body + Side * Half, End)) { return false; }
	OutReach = float(FVector2D::Distance(OutBody, End));
	return true;
}

int32 UEvoWorldLayerWidget::FindAnimal(int32 Cell) const
{
	const TOptional<FVector2D>& Mouse = State.Mouse;
	const AEvoPlayerController* Controller = GetEvoController();
	const UEvoSimulation* Simulation = GetSimulation();
	if (!Mouse.IsSet() || !Controller || !Simulation || !Simulation->HasWorld() || !Simulation->GetGrid().IsValidCell(Cell)) { return INDEX_NONE; }
	const FEvoProjector View(*Controller, GetCachedGeometry());
	const FVector2D Point = GetCachedGeometry().AbsoluteToLocal(*Mouse);
	const FEvoHexGrid& Grid = Simulation->GetGrid();
	// Seen at an angle, the ground under the mouse lies behind the animal.
	const FVector3f Under = Grid.GetCellCenter(Cell);
	const float Close = FMath::Cos(4.f * Grid.GetMeanCellAngle());
	int32 Best = INDEX_NONE;
	double Nearest = 1.;
	for (const FEvoCreature& C : Simulation->GetCreatures())
	{
		FVector2D Body;
		float Reach = 0.f;
		if (!C.bAlive || (Grid.GetCellCenter(C.Cell) | Under) < Close || !LocateAnimal(View, C.Id, Body, Reach)) { continue; }
		// In lengths of its own body; a small one still answers a little around it.
		const double Away = FVector2D::Distance(Body, Point) / FMath::Max(Reach * 1.1f, 18.f);
		if (Away < Nearest) { Nearest = Away; Best = C.Id; }
	}
	return Best;
}

bool UEvoWorldLayerWidget::ReadWorld(const FVector2D& Mouse, bool bOnWorld, FEvoTip& OutTip, FGeometry& OutAnchor)
{
	AEvoPlayerController* Controller = GetEvoController();
	const UEvoSimulation* Simulation = GetSimulation();
	const bool bFree = Simulation && bOnWorld && !Controller->GetSelectedPower() && !State.bPage;
	HotHerd = bFree ? Marks->GetHerdAt(Mouse) : INDEX_NONE;
	HotNews = bFree && HotHerd == INDEX_NONE ? Signs->GetHerdAt(Mouse) : INDEX_NONE;
	if (!bFree || HotHerd != INDEX_NONE || HotNews != INDEX_NONE) { HotAnimal = INDEX_NONE; }
	else if (const double Now = FPlatformTime::Seconds(); Now >= NextLook)
	{
		NextLook = Now + 0.12;
		HotAnimal = FindAnimal(Controller->GetHoveredCell());
	}
	Controller->CurrentMouseCursor = HotHerd != INDEX_NONE || HotNews != INDEX_NONE || HotAnimal != INDEX_NONE ? EMouseCursor::Hand : Controller->DefaultMouseCursor.GetValue();
	const FGeometry& Geometry = GetCachedGeometry();
	auto Anchor = [&](const FBox2D& Zone) { OutAnchor = Geometry.MakeChild(FVector2f(Zone.GetSize()), FSlateLayoutTransform(FVector2f(Zone.Min))); };
	if (HotHerd != INDEX_NONE)
	{
		const FEvoHerdMark* Mark = Marks->GetMarks().FindByPredicate([this](const FEvoHerdMark& M) { return M.Herd == HotHerd; });
		const TConstArrayView<FEvoHerd> Herds = UEvoHerdSubsystem::Get(this)->GetHerds(State.Species);
		if (!Mark || !Herds.IsValidIndex(HotHerd)) { return false; }
		OutTip.Title = EvoTell::Place(*Simulation, Herds[HotHerd].Cell);
		Anchor(Mark->Pill);
		return true;
	}
	if (HotNews != INDEX_NONE)
	{
		const FEvoHerdMark* Mark = Signs->GetMarks().FindByPredicate([this](const FEvoHerdMark& M) { return M.Herd == HotNews; });
		const FEvoNews* One = UEvoNewsSubsystem::Get(this)->Find(HotNews);
		if (!Mark || !One) { return false; }
		OutTip.Title = One->Title;
		OutTip.Body = One->Line;
		Anchor(Mark->Pill);
		return true;
	}
	const FEvoCreature* C = Simulation ? Simulation->FindCreature(HotAnimal) : nullptr;
	FVector2D Body;
	float Reach = 0.f;
	if (!C || HotAnimal == Controller->GetSelectedCreature() || !LocateAnimal(FEvoProjector(*Controller, Geometry), HotAnimal, Body, Reach)) { return false; }
	OutTip.Title = FText::Format(LOCTEXT("AnimalTip", "{0} · {1}"), EvoNames::Of(HotAnimal), EvoTell::Who(*Simulation, *C));
	const FVector2D Around(FMath::Max(Reach, 14.f), FMath::Max(Reach * 0.9f, 14.f));
	Anchor(FBox2D(Body - Around, Body + Around));
	return true;
}

// ------------------------------------------------------------------------------------------------ Zone of the tool in hand

void UEvoWorldLayerWidget::DrawRing(const FEvoProjector& View, TArray<FEvoAimLine>& Lines, int32 Cell, float Radius, const FLinearColor& Colour, bool bDotted, FBox2D& OutZone)
{
	const AEvoPlanet* Planet = GetEvoController()->GetPlanet();
	const FEvoHexGrid* Grid = Planet->GetGrid();
	if (RingsUsed >= UE_ARRAY_COUNT(Rings) || !Grid || !Grid->IsValidCell(Cell)) { return; }
	FRing& Ring = Rings[RingsUsed++];
	const FTransform& Place = Planet->GetActorTransform();
	if (Ring.Cell != Cell || Ring.Radius != Radius || Ring.Surface != Planet->GetSurfaceVersion())
	{
		Ring.Cell = Cell;
		Ring.Radius = Radius;
		Ring.Surface = Planet->GetSurfaceVersion();
		// A circle on the ground, following its hills: closed, one point more than its sides.
		const FVector Up(Grid->GetCellCenter(Cell));
		FVector Side, Ahead;
		Up.FindBestAxisVectors(Side, Ahead);
		const float Angle = Radius * Grid->GetMeanCellAngle();
		const int32 Sides = FMath::Clamp(FMath::RoundToInt(32.f + 32.f * Radius), 48, 224);
		Ring.Points.Reset(Sides + 1);
		int32 Near = Cell;
		for (int32 I = 0; I <= Sides; ++I)
		{
			const float Turn = 2.f * UE_PI * (I % Sides) / Sides;
			const FVector Direction = Up * FMath::Cos(Angle) + (Side * FMath::Cos(Turn) + Ahead * FMath::Sin(Turn)) * FMath::Sin(Angle);
			Near = Grid->FindNearestCell(FVector3f(Direction), Near);
			Ring.Points.Add(Place.TransformPosition(Direction * (Planet->GetGroundOrWaterRadius(Direction, Near) + 0.002 * Planet->PlanetRadius)));
		}
	}
	// Hidden behind the planet, a part of the circle is not drawn.
	const FVector Middle = Planet->GetPlanetCenter();
	FEvoAimLine Part;
	Part.Colour = Colour;
	Part.Thickness = bDotted ? 1.5f : 2.f;
	Part.Dash = bDotted ? 3.f : 0.f;
	Part.Gap = bDotted ? 7.f : 0.f;
	for (const FVector& Point : Ring.Points)
	{
		FVector2D On;
		if (((Point - Middle) | (View.GetCamera() - Point)) > 0. && View.Project(Point, On))
		{
			Part.Points.Add(FVector2f(On));
			OutZone += On;
		}
		else if (Part.Points.Num() > 0) { Lines.Add(Part); Part.Points.Reset(); }
	}
	if (Part.Points.Num() > 1) { Lines.Add(MoveTemp(Part)); }
}

void UEvoWorldLayerWidget::PlaceBeside(UEvoUserWidget* Card, const FBox2D& Zone, const FVector2D& Screen, float InDeltaTime, TArray<FEvoAimLine>& Lines, const FVector2D* Body)
{
	const FVector2D Size = Card->GetDesiredSize();
	if (Size.X < 1. || !Zone.bIsValid) { return; }
	constexpr double Away = 100., Edge = 24.;
	constexpr double Top = 104.;
	const double Centre = Zone.GetCenter().Y;
	// Above the tray, and above the advice or the answer it would cover.
	const FBox2D& Said = State.Words;
	auto Lowest = [&](double X)
	{
		const bool bOverWords = Said.bIsValid && X < Said.Max.X + 12. && X + Size.X > Said.Min.X - 12.;
		return FMath::Max(Top, FMath::Min(State.TrayTop - 16., bOverWords ? Said.Min.Y - 12. : Screen.Y) - Size.Y);
	};
	// What is already there keeps its place: this card goes above or under it, or to the other side.
	TArray<FBox2D> Kept;
	for (const FBox2D& Piece : State.Kept) { Kept.Add(Piece.ExpandBy(12.)); }
	if (EdgeCard->HasAppeared()) { Kept.Add(RectOf(EdgeCard).ExpandBy(12.)); }
	auto Hits = [&](const FVector2D& At) { return Kept.ContainsByPredicate([&](const FBox2D& Other) { return Other.Intersect(FBox2D(At, At + Size)); }); };
	auto Spot = [&](bool bLeftSide)
	{
		FVector2D At(bLeftSide ? Zone.Min.X - Away - Size.X : Zone.Max.X + Away, 0.);
		At.X = FMath::Clamp(At.X, Edge, FMath::Max(Edge, Screen.X - Edge - Size.X));
		const double Bottom = Lowest(At.X);
		const double Wish = FMath::Clamp(Centre - FMath::Min(136., Size.Y * 0.5), Top, Bottom);
		At.Y = Wish;
		if (!Hits(At)) { return At; }
		// The free height closest to the wish.
		double Best = TNumericLimits<double>::Max();
		for (const FBox2D& Other : Kept)
		{
			for (const double Y : { Other.Min.Y - Size.Y - 1., Other.Max.Y + 1. })
			{
				if (Y >= Top && Y <= Bottom && FMath::Abs(Y - Wish) < FMath::Abs(Best - Wish) && !Hits(FVector2D(At.X, Y))) { Best = Y; }
			}
		}
		if (Best <= Bottom) { At.Y = Best; }
		return At;
	};
	auto Fits = [&](bool bLeftSide, const FVector2D& At) { return (bLeftSide ? Zone.Min.X - Away - Size.X >= Edge : Zone.Max.X + Away + Size.X <= Screen.X - Edge) && !Hits(At); };
	const FVector2D Right = Spot(false), Left = Spot(true);
	// On the right at first; the side changes only when there is no room left on it.
	const bool bNew = Card->GetRenderOpacity() <= 0.05f;
	if (bNew) { bCardOnLeft = false; }
	if (!Fits(bCardOnLeft, bCardOnLeft ? Left : Right) && Fits(!bCardOnLeft, bCardOnLeft ? Right : Left)) { bCardOnLeft = !bCardOnLeft; }
	const FVector2D Wanted = bCardOnLeft ? Left : Right;
	// It follows the zone without jumping from cell to cell; it appears where it must be.
	const FVector2D Place = bNew ? Wanted : FMath::Vector2DInterpTo(EvoCanvas::GetPlace(Card), Wanted, InDeltaTime, 14.f);
	EvoCanvas::Move(Card, Place);
	const FLinearColor Ink = UEvoUIStyle::WithAlpha(UEvoUIStyle::Get().Ivory, Card->GetRenderOpacity());
	if (Body)
	{
		// From the animal at an angle, then straight to the card at the height of its title.
		const double Way = bCardOnLeft ? -1. : 1., End = bCardOnLeft ? Place.X + Size.X : Place.X, Level = Place.Y + FMath::Min(94., Size.Y * 0.5);
		const double Turn = Body->X + Way * FMath::Clamp(FMath::Abs(Level - Body->Y) * 1.1, 18., FMath::Max(18., Way * (End - Body->X) - 24.));
		const FVector2D Elbow(Turn, Level), Leave = *Body + (Elbow - *Body).GetSafeNormal() * 13.;
		if (Way * (End - Body->X) < 30.) { return; }
		FEvoAimLine& Thread = Lines.AddDefaulted_GetRef();
		Thread.Points = { FVector2f(Leave), FVector2f(Elbow), FVector2f(End, Level) };
		Thread.Colour = Ink;
		return;
	}
	// A thread from the edge of the zone to the card, when they stand apart.
	const double Y = FMath::Clamp(Centre, Place.Y + 24., Place.Y + Size.Y - 24.);
	const FVector2D From(bCardOnLeft ? Zone.Min.X : Zone.Max.X, Centre), To(bCardOnLeft ? Place.X + Size.X : Place.X, Y);
	if (bCardOnLeft ? To.X < From.X - 8. : To.X > From.X + 8.)
	{
		FEvoAimLine& Thread = Lines.AddDefaulted_GetRef();
		Thread.Points = { FVector2f(From), FVector2f(To) };
		Thread.Colour = Ink;
	}
}

void UEvoWorldLayerWidget::DrawAxis(const FEvoProjector& View, TArray<FEvoAimLine>& Lines)
{
	const AEvoPlayerController* Controller = GetEvoController();
	const AEvoPlanet* Planet = Controller->GetPlanet();
	const UEvoSimulation* Simulation = GetSimulation();
	const auto* Sky = Controller->GetSelectedPower()->FindAction<UEvoAction_SetSky>();
	const FVector Middle = Planet->GetPlanetCenter(), Towards = View.GetCamera() - Middle;
	const double Distance = Towards.Size(), Radius = Planet->PlanetRadius;
	FVector2D Rim;
	const FVector Front = Towards.GetSafeNormal(), Axis = Planet->GetActorTransform().TransformVectorNoScale(FVector(Simulation->GetWorldFields().SunAxis));
	// Edge of the planet as the camera sees it, whatever the height.
	const FVector Across = (Axis - Front * (Axis | Front)).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	const FVector Edge = Middle + Front * (Radius * Radius / Distance) + Across * (Radius * FMath::Sqrt(FMath::Max(0., 1. - FMath::Square(Radius / Distance))));
	if (Distance <= Radius || !View.Project(Middle, AxisMiddle) || !View.Project(Edge, Rim) || Rim.Equals(AxisMiddle, 1.)) { return; }
	const double Size = FVector2D::Distance(Rim, AxisMiddle);
	AxisUp = (Rim - AxisMiddle).GetSafeNormal();
	float Tilt = 0.f, Day = 0.f, Year = 0.f;
	Sky->GetTargets(*Simulation, Tilt, Day, Year);
	const FVector2D Way = AxisUp.GetRotated(Tilt);
	const FLinearColor& Ivory = UEvoUIStyle::Get().Ivory;
	auto Draw = [&](const FVector2D& Direction, double From, double To, bool bDotted)
	{
		FEvoAimLine& Part = Lines.AddDefaulted_GetRef();
		Part.Points = { FVector2f(AxisMiddle + Direction * Size * From), FVector2f(AxisMiddle + Direction * Size * To) };
		Part.Colour = Ivory;
		Part.Thickness = bDotted ? 1.5f : 2.f;
		if (bDotted) { Part.Dash = 3.f; Part.Gap = 7.f; }
	};
	// Straight up, a year without seasons; tilted, the axis being prepared, and the equator that goes with it.
	Draw(AxisUp, 0.92, 1.24, true);
	Draw(Way, 1.06, 1.24, false);
	Draw(-Way, 1.02, 1.2, false);
	const FVector Turned = FQuat(Front, FMath::DegreesToRadians(-Tilt)).RotateVector(Across);
	const FVector East = FVector::CrossProduct(Turned, Front).GetSafeNormal();
	const FVector South = FVector::CrossProduct(Turned, East).GetSafeNormal();
	FEvoAimLine Equator;
	Equator.Colour = Ivory;
	Equator.Thickness = 1.5f;
	Equator.Dash = 2.f;
	Equator.Gap = 7.f;
	// The equator of an axis seen from its side is a line: leaned a little towards the eye, it reads as a circle.
	for (int32 I = 0; I <= 96; ++I)
	{
		const double Turn = 2. * UE_DOUBLE_PI * I / 96.;
		const FVector Direction = (East * FMath::Cos(Turn) + (South * FMath::Cos(0.42) + Turned * FMath::Sin(0.42)) * FMath::Sin(Turn)).GetSafeNormal();
		FVector2D On;
		if (View.Project(Middle + Direction * Radius * 1.004, On)) { Equator.Points.Add(FVector2f(On)); }
	}
	Lines.Add(MoveTemp(Equator));

	const FVector2D End = AxisMiddle + Way * Size * 1.06, Screen = View.GetSize();
	const bool bReach = End.X > 40. && End.X < Screen.X - 40. && End.Y > 40. && End.Y < Screen.Y - 300.;
	ShowAs(AxisHandle, bReach, ESlateVisibility::Visible);
	ShowAs(AxisPill, bReach, ESlateVisibility::HitTestInvisible);
	EvoCanvas::Move(AxisHandle, End);
	SetText(AxisText, EvoPowerWords::Degrees(Tilt));
	// On the side where there is room before the year ahead.
	const double Wide = AxisPill->GetDesiredSize().X, Free = GetYearLeft().Get(Screen.X) - 16.;
	EvoCanvas::Move(AxisPill, End + FVector2D(End.X + 34. + Wide <= Free ? 34. : -34. - Wide, 20.));
}

void UEvoWorldLayerWidget::HandleAxis(FVector2D ScreenPoint)
{
	const AEvoPlayerController* Controller = GetEvoController();
	const UEvoPowerDefinition* Tool = Controller ? Controller->GetSelectedPower() : nullptr;
	auto* Sky = Tool ? Tool->FindAction<UEvoAction_SetSky>() : nullptr;
	const FVector2D Arm = GetCachedGeometry().AbsoluteToLocal(ScreenPoint) - AxisMiddle;
	if (!Sky || Arm.IsNearlyZero()) { return; }
	const double Turn = FMath::RadiansToDegrees(FMath::Atan2(FVector2D::CrossProduct(AxisUp, Arm), AxisUp | Arm));
	Sky->ChangeSetting(GetPowers(), 0, FMath::Clamp(FMath::RoundToFloat(float(Turn)), 0.f, Sky->MaxTilt));
	GetPowers()->TouchSettings();
	YearCard->RefreshNow();
	OnAxisMoved.ExecuteIfBound();
}

void UEvoWorldLayerWidget::UpdateAim(const FEvoProjector& View, float InDeltaTime, TArray<FEvoAimLine>& Lines)
{
	const AEvoPlayerController* Controller = GetEvoController();
	const UEvoPowerSubsystem* Powers = GetPowers();
	const UEvoPowerDefinition* Tool = Powers && !State.bPage && !Controller->IsPauseMenuOpen() ? Controller->GetSelectedPower() : nullptr;
	const bool bGlobal = Tool && Tool->IsGlobalTool(), bSky = Tool && Tool->FindAction<UEvoAction_SetSky>();
	const bool bPlaced = Tool && Controller->GetPlacedCell() != INDEX_NONE;
	const int32 Cell = Tool && !bGlobal && Controller->HasStakes() ? Controller->GetAimCell() : INDEX_NONE;
	const FEvoStakes* Stakes = Tool && Controller->HasStakes() ? &Controller->GetStakes() : nullptr;
	// The sea says what it does only once another level is chosen.
	const bool bTells = Stakes && !bPlaced && !bSky && (bGlobal ? !Stakes->Cells.IsEmpty() : Cell != INDEX_NONE);
	LabCard->Appear(bPlaced);
	YearCard->Appear(bSky);
	bool bInView = true;
	if (bTells && ToldStakes != Controller->GetStakesSerial())
	{
		ToldStakes = Controller->GetStakesSerial();
		StakesCard->Tell(*Stakes, Controller->IsAwaitingConfirmation() ? Controller->GetWarning() : FText::GetEmpty());
	}

	RingsUsed = 0;
	if (View.IsReady() && (bSky || Cell != INDEX_NONE))
	{
		const UEvoUIStyle& Style = UEvoUIStyle::Get();
		if (bSky) { DrawAxis(View, Lines); }
		else
		{
			const FLinearColor Ink = Controller->IsAwaitingConfirmation() ? Style.Ember : Style.Ivory;
			const float Radius = FMath::Max(0.f, Tool->UsesSharedBrush() ? Powers->GetBrush(Tool).Radius : Tool->RadiusCells) + 0.5f;
			FBox2D Zone(ForceInit), Inside(ForceInit);
			DrawRing(View, Lines, Cell, Radius, Ink, bPlaced, Zone);
			// Turned to the other side of the planet: nothing to stand beside.
			bInView = Zone.bIsValid;
			if (Tool->HasBrushForce() && Radius >= 1.4f)
			{
				// Where the effect is whole, and where it is half gone.
				const float Core = Radius * (1.f - Powers->GetBrush(Tool).Softness);
				if (Core > 0.5f && Core < Radius - 0.3f) { DrawRing(View, Lines, Cell, Core, UEvoUIStyle::WithAlpha(Ink, 0.8f), true, Inside); }
				if (Core < Radius - 0.6f) { DrawRing(View, Lines, Cell, 0.5f * (Core + Radius), UEvoUIStyle::WithAlpha(Ink, 0.8f), true, Inside); }
			}
			if (Powers->FirstSite != INDEX_NONE) { DrawRing(View, Lines, Powers->FirstSite, 0.5f, Style.Glacier, false, Inside); }
			if (bPlaced) { PlaceBeside(LabCard, Zone, View.GetSize(), InDeltaTime, Lines); }
			else if (bTells) { PlaceBeside(StakesCard, Zone, View.GetSize(), InDeltaTime, Lines); }
		}
	}
	StakesCard->Appear(bTells && bInView);
	if (!bSky)
	{
		ShowAs(AxisHandle, false);
		ShowAs(AxisPill, false);
	}
	if (bGlobal && bTells)
	{
		// No zone to stand beside: always at the right, above the small planet.
		EvoCanvas::Move(StakesCard, FVector2D(View.GetSize().X - GlobalStakesPlace.X - StakesCard->GetDesiredSize().X, GlobalStakesPlace.Y));
	}
}

// ------------------------------------------------------------------------------------------------ Animals

void UEvoWorldLayerWidget::UpdateAnimal(const FEvoProjector& View, float InDeltaTime, TArray<FEvoAimLine>& Lines)
{
	AEvoPlayerController* Controller = GetEvoController();
	const AEvoPlanet* Planet = Controller->GetPlanet();
	const UEvoSimulation* Simulation = GetSimulation();
	const int32 Selected = Controller->GetSelectedCreature();
	const FEvoCreature* Animal = Simulation->FindCreature(Selected);
	if (Selected != INDEX_NONE && !Animal)
	{
		// It has just died: its card closes, and the game says why.
		const FEvoLifeRegistry& Life = Simulation->GetLifeRegistry();
		const int32 Entry = Life.Find(Selected);
		const FText Cause = Entry != INDEX_NONE ? Simulation->GetDeathCauseName(Life.Causes[Entry]) : FText::GetEmpty();
		// Also when the camera was still on its way: an empty meadow says nothing by itself.
		const FText Who = EvoNames::Of(Selected);
		Controller->ShowStatus(Cause.IsEmpty() ? FText::Format(LOCTEXT("AnimalDied", "{0} has just died."), Who) : FText::Format(LOCTEXT("AnimalDiedOf", "{0} has just died. Cause: {1}."), Who, Cause), 6.f);
		Controller->SelectCreature(INDEX_NONE);
	}
	if (const int32 Id = Animal ? Selected : INDEX_NONE; Id != INDEX_NONE && Id != Met.Id)
	{
		Met = FMet();
		Met.Id = Id;
		OnMet.ExecuteIfBound(Animal);
	}
	else if (!Animal && Met.Id != INDEX_NONE && !AnimalCard->IsVisible())
	{
		Met = FMet();
		OnMet.ExecuteIfBound(nullptr);
	}
	if (Met.Id == INDEX_NONE) { AnimalCard->Appear(false); return; }

	// ---- Where it stands; for one that has just died, where it stood
	FVector Feet;
	if (Planet->GetCreatureLocation(Met.Id, Feet))
	{
		Met.Feet = Feet;
		Planet->GetCreatureRenderer()->GetCreatureSize(Met.Id, Met.HalfLength, Met.Middle);
	}
	const FVector Up = (Met.Feet - Planet->GetPlanetCenter()).GetSafeNormal();
	const FVector2D Screen = View.GetSize();
	FVector2D Body = FVector2D::ZeroVector, Top;
	const bool bFront = View.IsReady() && (Up | (View.GetCamera() - Met.Feet)) > 0. && View.Project(Met.Feet + Up * Met.Middle, Body) && View.Project(Met.Feet + Up * (2. * Met.Middle), Top);
	const bool bInside = bFront && Body.X > 0. && Body.X < Screen.X && Body.Y > 0. && Body.Y < State.LineTop;
	// On the way to it, the card waits for the camera to arrive.
	const AEvoOrbitCameraPawn* Camera = Controller->GetCameraPawn();
	Met.bSeen |= bInside && !(Camera && Camera->IsFlying());
	Met.Unseen = bInside ? 0.f : Met.Unseen + (Controller->IsPauseMenuOpen() ? 0.f : InDeltaTime);
	// It has walked out of the frame: the card stays a moment at the edge, on its side. Behind the planet, it closes.
	const float Patience = !Met.bSeen ? 8.f : bFront ? 5.f : 1.2f;
	if (Animal && Met.Unseen > Patience && Controller->GetFollowedCreature() != Met.Id) { Controller->SelectCreature(INDEX_NONE); }
	AnimalCard->Show(Animal && bFront && Met.bSeen && !State.bObserving && !State.bPage && !Controller->GetSelectedPower() ? Met.Id : INDEX_NONE);
	if (!bFront) { return; }

	// ---- A ring at its feet, a dot on its body, a thread to its card
	const float Fade = AnimalCard->IsVisible() ? AnimalCard->GetRenderOpacity() : 0.f;
	const FLinearColor Ink = UEvoUIStyle::WithAlpha(UEvoUIStyle::Get().Ivory, Animal && !State.bPage ? 1.f : Fade), Thin = UEvoUIStyle::WithAlpha(Ink, Fade);
	FVector Side, Ahead;
	Up.FindBestAxisVectors(Side, Ahead);
	const FVector Across = FRotationMatrix(Controller->PlayerCameraManager->GetCameraRotation()).GetUnitAxis(EAxis::Y);
	FVector2D Edge;
	const double Radius = Met.HalfLength * 1.25, Pixels = View.Project(Met.Feet + Across * Radius, Edge) ? FVector2D::Distance(Body, Edge) : 0.;
	const double Wide = Radius * FMath::Max(1., 16. / FMath::Max(Pixels, 0.5));
	FBox2D Zone(ForceInit);
	FEvoAimLine Ring;
	Ring.Colour = Ink;
	for (int32 I = 0; I <= 56; ++I)
	{
		const double Turn = 2. * UE_DOUBLE_PI * (I % 56) / 56.;
		FVector2D On;
		if (View.Project(Met.Feet + (Side * FMath::Cos(Turn) + Ahead * FMath::Sin(Turn)) * Wide, On)) { Ring.Points.Add(FVector2f(On)); Zone += On; }
	}
	Lines.Add(MoveTemp(Ring));
	Zone += Top;
	if (!AnimalCard->IsVisible()) { return; }
	if (!bInside)
	{
		Body = FVector2D(FMath::Clamp(Body.X, 0., Screen.X), FMath::Clamp(Body.Y, 0., State.LineTop));
		PlaceBeside(AnimalCard, FBox2D(Body, Body), Screen, InDeltaTime, Lines, &Body);
		return;
	}
	PlaceBeside(AnimalCard, Zone, Screen, InDeltaTime, Lines, &Body);
	Lines.Add(MakeCircle(Body, 13., Thin, 1.5f));
	FEvoAimLine& Dot = Lines.AddDefaulted_GetRef();
	Dot.Points = { FVector2f(Body) };
	Dot.Colour = Thin;
	Dot.Disc = 5.f;
}

FEvoAimLine UEvoWorldLayerWidget::MakeCircle(const FVector2D& Centre, double Radius, const FLinearColor& Colour, float Thickness)
{
	FEvoAimLine Out;
	Out.Colour = Colour;
	Out.Thickness = Thickness;
	constexpr int32 Sides = 40;
	for (int32 I = 0; I <= Sides; ++I) { const double Turn = 2. * UE_DOUBLE_PI * (I % Sides) / Sides; Out.Points.Add(FVector2f(Centre + FVector2D(FMath::Cos(Turn), FMath::Sin(Turn)) * Radius)); }
	return Out;
}

void UEvoWorldLayerWidget::UpdateMarks(const FEvoProjector& View, float InDeltaTime)
{
	const AEvoPlayerController* Controller = GetEvoController();
	const AEvoPlanet* Planet = Controller->GetPlanet();
	const FEvoHexGrid& Grid = GetSimulation()->GetGrid();
	const UEvoHerdSubsystem* All = UEvoHerdSubsystem::Get(this);
	TArray<FEvoHerdMark> List;
	TArray<FVector2D> Dots;
	TArray<FBox2D> Kept;
	int32 Hidden = 0;
	bool bBehind = true;
	EdgeHerd = INDEX_NONE;
	if (MarkedSpecies != State.Species) { MarkedSpecies = State.Species; MarkPlaces.Reset(); }
	// Beside an animal, its card is the subject.
	if (State.Species != INDEX_NONE && Controller->GetSelectedCreature() == INDEX_NONE && All && View.IsReady())
	{
		const FTransform& Globe = Planet->GetActorTransform();
		const FVector Centre = Planet->GetPlanetCenter();
		// Under a piece of the edges or a card, a mark could not be read: this herd counts as hidden.
		if (EdgeCard->HasAppeared()) { Kept.Add(RectOf(EdgeCard)); }
		auto Locate = [&](const FVector3f& Direction, int32 Cell, FVector2D& On) { return LocateGround(View, Direction, Cell, State.Edges, On); };
		const FVector3f Towards = FVector3f(Globe.InverseTransformVectorNoScale((View.GetCamera() - Centre).GetSafeNormal()));
		const TConstArrayView<FEvoHerd> Herds = All->GetHerds(State.Species);
		const float Smooth = 1.f - FMath::Exp(-5.f * InDeltaTime);
		TArray<FVector3f> Places;
		for (int32 I = 0; I < Herds.Num(); ++I)
		{
			// The mark glides from where this herd was seen last.
			FVector3f Place = Herds[I].Middle;
			float Best = FMath::Cos(5.f * Grid.GetMeanCellAngle());
			for (const FVector3f& Before : MarkPlaces)
			{
				if (const float Near = Before | Herds[I].Middle; Near > Best) { Best = Near; Place = FMath::Lerp(Before, Herds[I].Middle, Smooth).GetSafeNormal(); }
			}
			Places.Add(Place);
			FVector2D On;
			if (!Locate(Place, Herds[I].Cell, On))
			{
				Hidden += Herds[I].Count;
				bBehind &= (Place | Towards) < 0.f;
				if (EdgeHerd == INDEX_NONE) { EdgeHerd = I; }
			}
			else if (List.Num() < MaxMarks || I == State.Herd)
			{
				FEvoHerdMark& Mark = List.AddDefaulted_GetRef();
				Mark.Foot = On;
				Mark.Number = FText::AsNumber(Herds[I].Count);
				Mark.Herd = I;
				Mark.bChosen = I == State.Herd;
				Mark.Stem = Mark.bChosen ? 60.f : 34.f;
			}
			else { Dots.Add(On); }
		}
		MarkPlaces = MoveTemp(Places);
		for (const TPair<int32, TArray<FEvoHerd>>& Item : All->GetAll())
		{
			FVector2D On;
			if (Item.Key != State.Species) { for (const FEvoHerd& Herd : Item.Value) { if (Locate(Herd.Middle, Herd.Cell, On)) { Dots.Add(On); } } }
		}
		if (EdgeHerd != INDEX_NONE)
		{
			// The way to the largest of those out of sight. Right behind the planet either side leads there: the card stays where it is.
			const FVector Way = Globe.TransformVectorNoScale(FVector(Herds[EdgeHerd].Middle));
			const double Aside = Way | FRotationMatrix(Controller->PlayerCameraManager->GetCameraRotation()).GetUnitAxis(EAxis::Y);
			if (FMath::Abs(Aside) > 0.15 || !EdgeCard->HasAppeared()) { bEdgeLeft = Aside < 0.; }
			PlaceEdgeCard();
		}
	}
	EdgeCard->Tell(State.Species, Hidden, bBehind, bEdgeLeft);
	Marks->SetMarks(State.Species, MoveTemp(List), MoveTemp(Dots), MoveTemp(Kept));
}

void UEvoWorldLayerWidget::PlaceEdgeCard()
{
	// The designer has put it on the right edge; on the left, it stands as far from the other one.
	FVector2D Place = Rest.Of(EdgeCard);
	if (UCanvasPanelSlot* Frame = Cast<UCanvasPanelSlot>(EdgeCard->Slot))
	{
		Frame->SetAnchors(FAnchors(bEdgeLeft ? 0.f : 1.f, 0.f));
		Frame->SetAlignment(FVector2D(bEdgeLeft ? 0. : 1., 0.));
	}
	const FBox2D& Thread = State.Thread;
	if (bEdgeLeft)
	{
		Place.X = -Place.X;
	}
	else if (Thread.bIsValid && Thread.GetSize().Y > 1.)
	{
		// Above the news.
		Place.Y = Thread.Min.Y - 12. - EdgeCard->GetDesiredSize().Y;
	}
	EvoCanvas::Move(EdgeCard, Place);
}

// ------------------------------------------------------------------------------------------------ Places and news

void UEvoWorldLayerWidget::UpdatePlace(const FEvoProjector& View, float InDeltaTime, TArray<FEvoAimLine>& Lines)
{
	const AEvoPlayerController* Controller = GetEvoController();
	const AEvoPlanet* Planet = Controller->GetPlanet();
	const int32 Cell = State.bGround && View.IsReady() && !Controller->IsPauseMenuOpen() ? Controller->GetHoveredCell() : INDEX_NONE;
	if (Cell == INDEX_NONE)
	{
		PlaceSince = 0.;
		PlaceCard->Tell(INDEX_NONE);
		return;
	}
	if (!State.Mouse.IsSet()) { return; }
	const FVector2D On(GetCachedGeometry().AbsoluteToLocal(*State.Mouse));
	const double Now = FPlatformTime::Seconds();
	if (PlaceSince == 0.) { PlaceSince = Now; }
	constexpr double Around = 26.;
	Lines.Add(MakeCircle(On, Around, UEvoUIStyle::Get().Ivory, 2.f));
	// Crossing the planet opens nothing: the mouse has to stay a moment. Then the card goes with it.
	if (Now - PlaceSince < 0.25) { return; }
	PlaceCard->Tell(Cell);
	PlaceBeside(PlaceCard, FBox2D(On - FVector2D(Around), On + FVector2D(Around)), View.GetSize(), InDeltaTime, Lines);
}

void UEvoWorldLayerWidget::UpdateSigns(const FEvoProjector& View, TArray<FEvoAimLine>& Lines)
{
	const UEvoNewsSubsystem* All = UEvoNewsSubsystem::Get(this);
	const AEvoPlayerController* Controller = GetEvoController();
	const AEvoPlanet* Planet = Controller->GetPlanet();
	const FEvoHexGrid& Grid = GetSimulation()->GetGrid();
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	TArray<FEvoHerdMark> List;
	TArray<FBox2D> Kept;
	// Beside an animal or with a tool in hand, the subject is there.
	if (All && View.IsReady() && State.bNews && !Controller->GetSelectedPower() && Controller->GetSelectedCreature() == INDEX_NONE)
	{
		auto Plant = [&](const FEvoNews& One)
		{
			FVector2D On;
			if (!Grid.IsValidCell(One.Cell)) { return; }
			const FVector3f End = Grid.GetCellCenter(One.Cell);
			if (Grid.IsValidCell(One.From) && One.From != One.Cell)
			{
				// The way they went: a dotted arc a little above the ground, an arrow before its end.
				constexpr int32 Steps = 28;
				const FVector3f Start = Grid.GetCellCenter(One.From);
				const float Angle = FMath::Acos(FMath::Clamp(Start | End, -1.f, 1.f)), Sine = FMath::Max(FMath::Sin(Angle), 1.e-3f);
				FEvoAimLine Part;
				Part.Colour = Style.Ivory;
				Part.Thickness = 3.f;
				Part.Dash = 4.f;
				Part.Gap = 10.f;
				FVector2D Foot;
				const bool bFoot = LocateGround(View, End, One.Cell, {}, Foot);
				bool bWhole = false;
				for (int32 I = 0; I <= Steps; ++I)
				{
					const float T = float(I) / Steps;
					const FVector3f Way = (Start * FMath::Sin((1.f - T) * Angle) + End * FMath::Sin(T * Angle)) / Sine;
					const FVector World = Planet->GetActorTransform().TransformPosition(FVector(Way) * Planet->GetGroundOrWaterRadius(FVector(Way), Grid.FindNearestCell(Way, One.Cell)) * (1. + 0.12 * Angle * FMath::Sin(T * UE_PI)));
					FVector2D Point;
					bWhole = ((World - Planet->GetPlanetCenter()).GetSafeNormal() | (View.GetCamera() - World).GetSafeNormal()) > 0. && View.Project(World, Point);
					// The point of the arrow touches the foot of the mark without covering it.
					if (bWhole && bFoot && FVector2D::Distance(Point, Foot) < 14.) { break; }
					if (bWhole) { Part.Points.Add(FVector2f(Point)); }
					else if (Part.Points.Num() > 1) { Lines.Add(Part); Part.Points.Reset(); }
					else { Part.Points.Reset(); }
				}
				if (bWhole && Part.Points.Num() > 2)
				{
					const FVector2f Tip = Part.Points.Last(), Ahead = (Tip - Part.Points.Last(2)).GetSafeNormal(), Aside(-Ahead.Y, Ahead.X);
					FEvoAimLine Head;
					Head.Colour = Style.Ivory;
					Head.Thickness = 3.f;
					Head.Points = { Tip - Ahead * 15.f + Aside * 10.f, Tip, Tip - Ahead * 15.f - Aside * 10.f };
					Lines.Add(MoveTemp(Head));
				}
				if (Part.Points.Num() > 1) { Lines.Add(MoveTemp(Part)); }
			}
			if (!LocateGround(View, End, One.Cell, State.Edges, On)) { return; }
			FEvoHerdMark& Mark = List.AddDefaulted_GetRef();
			Mark.Foot = On;
			Mark.Herd = One.Id;
			Mark.bDanger = One.bDanger;
			Mark.SpeciesId = One.SpeciesId;
			if (One.SpeciesId == INDEX_NONE) { Mark.Sign = Style.FindSign(One.Sign); }
			else if (One.Count > 0) { Mark.Number = FText::AsNumber(One.Count); }
		};
		if (const FEvoNews* Large = All->GetLarge()) { Plant(*Large); }
		for (const int32 Id : State.News) { if (const FEvoNews* One = All->Find(Id)) { Plant(*One); } }
		for (const FEvoHerdMark& Herd : Marks->GetMarks()) { Kept.Add(Herd.Pill); }
		if (EdgeCard->HasAppeared()) { Kept.Add(RectOf(EdgeCard)); }
	}
	Signs->SetMarks(INDEX_NONE, MoveTemp(List), {}, MoveTemp(Kept));
}

#undef LOCTEXT_NAMESPACE
