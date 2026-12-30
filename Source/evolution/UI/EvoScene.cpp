// Evolution — an animal framed for a scene of the interface.

#include "UI/EvoScene.h"
#include "Core/EvoOptions.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Planet/EvoPhotoSubsystem.h"
#include "Creatures/EvoCreatureRendererComponent.h"
#include "Simulation/EvoHexGrid.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoSimulation.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"

namespace
{
	/** How many others stand between it and a camera that looks that way. */
	int32 CountBefore(const AEvoPlanet& Planet, const FEvoCreature& Subject, const FVector& Feet, const FVector& Away, float Distance, float Half)
	{
		const UEvoSimulation* Simulation = Planet.GetSimulation();
		const FEvoHexGrid& Grid = Simulation->GetGrid();
		const float Near = FMath::Cos(3.f * Grid.GetMeanCellAngle());
		int32 Count = 0;
		for (const FEvoCreature& C : Simulation->GetCreatures())
		{
			FVector There;
			if (!C.bAlive || C.Id == Subject.Id || (Grid.GetCellCenter(C.Cell) | Grid.GetCellCenter(Subject.Cell)) < Near || !Planet.GetCreatureLocation(C.Id, There)) { continue; }
			const FVector From = There - Feet;
			const double Nearer = -(From | Away);
			Count += Nearer > 0.3 * Half && Nearer < Distance && (From + Nearer * Away).Size() < 0.9 * Half;
		}
		return Count;
	}
}

bool FEvoScene::Look(const APlayerController& Player, int32 Creature, bool bFirst)
{
	const AEvoPlanet* Planet = AEvoPlanet::Find(&Player);
	AEvoOrbitCameraPawn* Camera = Player.GetPawn<AEvoOrbitCameraPawn>();
	const UEvoSimulation* Simulation = Planet ? Planet->GetSimulation() : nullptr;
	const FEvoCreature* Subject = Simulation ? Simulation->FindCreature(Creature) : nullptr;
	FVector Feet, Heading;
	float Ahead = 0.f, Behind = 0.f, Top = 0.f;
	if (!Camera || !Subject || !Planet->GetCreatureLocation(Creature, Feet) || !Planet->GetCreatureRenderer()->GetCreatureReach(Creature, Ahead, Behind, Top) || !Planet->GetCreatureRenderer()->GetCreatureHeading(Creature, Heading)) { return false; }
	const FVector Up = (Feet - Planet->GetPlanetCenter()).GetSafeNormal(), Across = FVector::CrossProduct(Up, Heading);
	// What the camera sees at a distance of one, on the screen of now.
	int32 Wide = 0, Tall = 0;
	Player.GetViewportSize(Wide, Tall);
	const FMinimalViewInfo Seen = Player.PlayerCameraManager->GetCameraCacheView();
	const FRotationMatrix Axes(Seen.Rotation);
	const FVector Point = Seen.Location + 100. * Axes.GetScaledAxis(EAxis::X);
	FVector2D Middle, Beside;
	if (Wide <= 0 || Tall <= 0 || !Player.ProjectWorldLocationToScreen(Point, Middle) || !Player.ProjectWorldLocationToScreen(Point + 10. * Axes.GetScaledAxis(EAxis::Y), Beside)) { return false; }
	const double Pixels = FMath::Max(10. * (Beside.X - Middle.X), 1.), Across1 = Wide / Pixels, High1 = Tall / Pixels;
	auto Away = [&](double Side, double Towards) { return FVector(-Towards * Heading - Side * FMath::Sqrt(1. - Towards * Towards) * Across); };
	AEvoOrbitCameraPawn::FCloseUp View;
	View.Distance = float(FMath::Max(0.87 * (Ahead + Behind) / (Width * Across1), Top / (Height * High1)));
	View.Clear = 0.5f * FMath::Max(Ahead + Behind, Top);
	if (bFirst)
	{
		int32 Least = MAX_int32;
		for (const double Towards : { 0.5, 0.2, 0.75 })
		{
			for (const double Side : { 1., -1. })
			{
				const int32 Count = CountBefore(*Planet, *Subject, Feet, Away(Side, Towards), View.Distance, 0.5f * (Ahead + Behind));
				if (Count < Least) { Least = Count; Flank = Side; Facing = Towards; }
			}
		}
	}
	View.Aside = FVector2D((0.5 - Stand.X) * Across1 + 0.5 * Flank * FMath::Sqrt(1. - Facing * Facing) * (Ahead - Behind) / View.Distance, 0.45 * Top / View.Distance - (0.5 - Stand.Y) * High1);
	View.Away = Away(Flank, Facing);
	if (const UEvoPhotoSubsystem* Photos = bFirst ? UEvoPhotoSubsystem::Get(&Player) : nullptr)
	{
		const float Seconds = UEvoOptions::Values().bCalm ? 0.f : 0.9f;
		const FVector Right = FVector::CrossProduct(Up, View.Away);
		// From behind the camera, raised and shifted to the left; in the evening, low and from the side.
		if (Light == ELight::Evening) { Photos->HoldLight(0.3 * Up + 0.15 * View.Away - 0.95 * Right, Seconds); }
		else if (Light == ELight::Day || Photos->IsDark(Up)) { Photos->HoldLight(Up - 0.45 * View.Away - 0.6 * Right, Seconds); }
	}
	Camera->FollowClose(Creature, View);
	return true;
}

void FEvoScene::End(const APlayerController& Player)
{
	if (AEvoOrbitCameraPawn* Camera = Player.GetPawn<AEvoOrbitCameraPawn>())
	{
		Camera->EndClose();
	}
	if (const UEvoPhotoSubsystem* Photos = UEvoPhotoSubsystem::Get(&Player)) { Photos->EndLight(UEvoOptions::Values().bCalm ? 0.f : 0.9f); }
}
