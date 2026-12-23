// Evolution — checks of the observation and of the album (scripted runs only: they write in a folder of their own).

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
#include "Core/EvoOrbitCameraPawn.h"
#include "Core/EvoPlayerController.h"
#include "Core/EvoSettings.h"
#include "Core/EvoTypes.h"
#include "Creatures/EvoCreatureRendererComponent.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoSkyEnvironment.h"
#include "Save/EvoAlbum.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoNames.h"
#include "UI/EvoObserveWidget.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "ImageUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"

namespace EvoPhotoTests
{
	static float SunBefore = 0.f;
	static int32 LensBefore = 0;
	static int32 Expected = 0;

	static AEvoSkyEnvironment* SkyOf(UWorld* World) { for (TActorIterator<AEvoSkyEnvironment> It(World); It; ++It) { return *It; } return nullptr; }

	static double MeanGap(const TArrayView64<const FColor>& A, const TArrayView64<const FColor>& B, int64 From, int64 To)
	{
		double Sum = 0.;
		for (int64 I = From; I < To; ++I) { Sum += FMath::Abs(A[I].R - B[I].R) + FMath::Abs(A[I].G - B[I].G) + FMath::Abs(A[I].B - B[I].B); }
		return To > From ? Sum / (3. * (To - From)) : 0.;
	}

	static bool Check(UWorld* World, const TArray<FString>& Args, FString& Why)
	{
		const FString Mode = Args.IsEmpty() ? FString() : Args[0], First = Args.IsValidIndex(1) ? Args[1] : FString();
		AEvoPlayerController* Player = Cast<AEvoPlayerController>(World->GetFirstPlayerController());
		UEvoHUDWidget* HUD = Player ? Player->GetHUDWidget() : nullptr;
		UEvoSimulationSubsystem* Sim = UEvoSimulationSubsystem::Get(World);
		UEvoAlbumSubsystem* Album = UEvoAlbumSubsystem::Get(World);
		AEvoSkyEnvironment* Sky = SkyOf(World);
		if (!HUD || !Sim || !Album || !Sky) { Why = TEXT("no game"); return false; }
		auto Fail = [&Why](const FString& What) { Why += What + TEXT("; "); };
		UEvoObserveWidget* Observe = HUD->GetObserve();
		const FVector Place = Player->GetCameraPawn()->GetFocusDirection();
		const bool bBare = Player->GetPlanet()->GetCreatureRenderer()->IsBare();
		if (Mode == TEXT("before")) { SunBefore = Sky->GetSunAngle(); LensBefore = Player->GetHeatmap(); Expected = Album->GetPhotos().Num(); }
		else if (Mode == TEXT("awake") || Mode == TEXT("asleep"))
		{
			if (!HUD->IsObserving() || !Observe->IsOn()) { Fail(TEXT("nobody watches")); }
			if (!bBare || Player->GetHeatmap() != 0) { Fail(TEXT("a lens, a ring or a path is drawn on the world")); }
			if (Observe->IsAsleep() != (Mode == TEXT("asleep"))) { Fail(Observe->IsAsleep() ? TEXT("the controls are gone") : TEXT("the controls are there")); }
			if (Mode == TEXT("asleep") && Observe->GetWidgetFromName(TEXT("Controls"))->GetRenderOpacity() > 0.f) { Fail(TEXT("something is still drawn")); }
			if (Observe->GetTitle().IsEmpty() || Observe->GetLine().IsEmpty()) { Fail(TEXT("the postcard is blank")); }
			const FEvoCreature* Who = Sim->FindCreature(Observe->GetSubject());
			if (First == TEXT("animal") && !Who) { Fail(TEXT("nobody in the frame")); }
			if (Who && !Observe->GetTitle().ToString().StartsWith(EvoNames::Of(Who->Id).ToString())) { Fail(TEXT("it names somebody else")); }
			UE_LOG(LogEvolution, Display, TEXT("  watching: \"%s\" \"%s\", hour %.1f (%s), subject %d"), *Observe->GetTitle().ToString(), *Observe->GetLine().ToString(), Observe->GetHour(), *UEvoObserveWidget::SayHour(Observe->GetHour(), true).ToString(), Observe->GetSubject());
		}
		else if (Mode == TEXT("hour"))
		{
			// The light shown is that of the hour chosen: the sun stands where it should over that place. That of the simulation has not moved.
			const float Hour = FCString::Atof(*First), High = float(Sky->GetSunDirection() | Place);
			if (FMath::Abs(FMath::FindDeltaAngleDegrees(Sky->GetHourAt(Place) * 15.f, Hour * 15.f)) > 1.f) { Fail(FString::Printf(TEXT("the light is that of %.1f h"), Sky->GetHourAt(Place))); }
			if ((Hour > 10.f && Hour < 14.f && High < 0.1f) || ((Hour < 2.f || Hour > 22.f) && High > 0.35f)) { Fail(FString::Printf(TEXT("the sun stands at %.2f"), High)); }
			UE_LOG(LogEvolution, Display, TEXT("  hour: %.1f h asked, %.1f shown, the sun at %.2f over the place; %.1f degrees for the simulation"), Hour, Sky->GetHourAt(Place), High, Sim->GetSunAngle(true));
		}
		else if (Mode == TEXT("left"))
		{
			// Everything is back: the interface, and the sun of the simulation.
			if (HUD->IsObserving() || Observe->IsOn()) { Fail(TEXT("still watching")); }
			if ((First == TEXT("page")) != HUD->IsPageOpen()) { Fail(HUD->IsPageOpen() ? TEXT("a page is open") : TEXT("no page is open")); }
			if (bBare || Player->GetHeatmap() != LensBefore) { Fail(FString::Printf(TEXT("the lens is %d, not %d"), Player->GetHeatmap(), LensBefore)); }
			if (Sky->IsHeld() || FMath::Abs(FMath::FindDeltaAngleDegrees(Sky->GetSunAngle(), SunBefore)) > 0.5f) { Fail(FString::Printf(TEXT("the sun stands at %.1f, not at %.1f"), Sky->GetSunAngle(), SunBefore)); }
		}
		else if (Mode == TEXT("kept"))
		{
			// One more, both files on the disk, of the size of the frame, and nothing of the interface on it.
			++Expected;
			Album->Settle();
			const FEvoPhotoCard* Card = Album->GetPhotos().IsEmpty() ? nullptr : &Album->GetPhotos()[0];
			if (!Card || Album->GetPhotos().Num() != Expected || Card->Number != Observe->GetLastPhoto()) { Fail(FString::Printf(TEXT("%d photographs, %d expected (%s)"), Album->GetPhotos().Num(), Expected, *Observe->GetSaid().ToString())); Expected = Album->GetPhotos().Num(); return false; }
			const float Shape = float(Card->Width) / FMath::Max(Card->Height, 1);
			if (First == TEXT("square") ? FMath::Abs(Shape - 1.f) > 0.02f : First == TEXT("wide") ? FMath::Abs(Shape - 16.f / 9.f) > 0.02f : First == TEXT("free") && Card->Width < 1200) { Fail(FString::Printf(TEXT("%d x %d"), Card->Width, Card->Height)); }
			FImage Front;
			const FString Postcard = Album->GetFolder() / Card->Postcard;
			if (!FImageUtils::LoadImage(*Postcard, Front) || Front.SizeX != Card->Width || Front.SizeY != Card->Height) { Fail(TEXT("no postcard")); return false; }
			// Beside the captures of the run (Saved/UI/<run>), to be looked at.
			FString Script;
			FParse::Value(FCommandLine::Get(), TEXT("EvoScript="), Script);
			const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::GetPath(Script));
			if (Args.IsValidIndex(2) && Folder.StartsWith(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()))) { FImageUtils::SaveImageByExtension(*(Folder / Args[2] + TEXT(".png")), Front); }
			Front.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
			UTexture2D* Whole = nullptr;
			for (int32 Try = 0; Try < 200 && !Whole; ++Try) { Whole = Album->GetPicture(Card->Number, true); if (!Whole) { FPlatformProcess::Sleep(0.01f); Album->Tick(0.f); } }
			if (!Whole || Whole->GetSizeX() != Card->Width || Whole->GetSizeY() != Card->Height) { Fail(TEXT("no picture")); return false; }
			const FColor* Pixels = static_cast<const FColor*>(Whole->GetPlatformData()->Mips[0].BulkData.LockReadOnly());
			const TArrayView64<const FColor> Raw(Pixels, int64(Card->Width) * Card->Height), Printed = Front.AsBGRA8();
			// The upper third of the postcard is the picture itself; its lower left corner has words on it.
			const int64 Third = int64(Card->Width) * (Card->Height / 3);
			const double Same = Raw.IsEmpty() || !Pixels ? 255. : MeanGap(Raw, Printed, 0, Third);
			double Light = 0., Bright = 0., BrightRaw = 0.;
			int64 Corner = 0;
			for (int64 I = 0; Pixels && I < Raw.Num(); I += 37) { Light += (Raw[I].R + Raw[I].G + Raw[I].B) / 765.; }
			Light /= FMath::Max<int64>(Raw.Num() / 37, 1);
			for (int32 Y = int32(Card->Height * 0.8f); Pixels && Y < int32(Card->Height * 0.96f); ++Y)
			{
				for (int32 X = int32(Card->Height * 0.05f); X < Card->Width / 2; ++X, ++Corner)
				{
					const FColor &P = Printed[int64(Y) * Card->Width + X], &Q = Raw[int64(Y) * Card->Width + X];
					Bright += P.R > 215 && P.G > 215 && P.B > 215;
					BrightRaw += Q.R > 215 && Q.G > 215 && Q.B > 215;
				}
			}
			if (Pixels) { Whole->GetPlatformData()->Mips[0].BulkData.Unlock(); }
			if (Same > 5.) { Fail(FString::Printf(TEXT("the postcard is not that picture (%.1f)"), Same)); }
			if (Light < 0.02) { Fail(TEXT("the picture is black")); }
			if ((Bright - BrightRaw) / FMath::Max<int64>(Corner, 1) < 0.01) { Fail(FString::Printf(TEXT("the postcard says nothing (%.3f)"), (Bright - BrightRaw) / FMath::Max<int64>(Corner, 1))); }
			UE_LOG(LogEvolution, Display, TEXT("  photograph %04d: %d x %d, \"%s\" \"%s\", of %s, light %.2f, %.1f between picture and postcard"), Card->Number, Card->Width, Card->Height, *Card->Title.ToString(), *Card->Line.ToString(), *Card->PlanetName.ToString(), Light, Same);
		}
		else if (Mode == TEXT("again"))
		{
			// Read again from the disk: the same ones, in the same order.
			TArray<int32> Were;
			for (const FEvoPhotoCard& P : Album->GetPhotos()) { Were.Add(P.Number); }
			Album->Reopen();
			Album->Settle();
			TArray<int32> Are;
			for (const FEvoPhotoCard& P : Album->GetPhotos()) { Are.Add(P.Number); if (P.Title.IsEmpty() || P.Line.IsEmpty()) { Fail(TEXT("a card is blank")); } }
			if (Were != Are || Are.IsEmpty()) { Fail(FString::Printf(TEXT("%d photographs instead of %d"), Are.Num(), Were.Num())); }
			if (!Album->GetFolder().Contains(TEXT("EvoScript"))) { Fail(TEXT("a script writes in the album of the player")); }
		}
		else { Fail(TEXT("unknown check")); }
		return Why.IsEmpty();
	}

	static FAutoConsoleCommandWithWorldAndArgs CheckCommand(TEXT("evo.CheckPhoto"), TEXT("evo.CheckPhoto before|awake [animal]|asleep [animal]|hour <h>|kept [free|wide|square]|left [page]|again"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			FString Why;
			const bool bOK = World && UEvoProjectSettings::IsScriptedRun() && Check(World, Args, Why);
			if (!Why.IsEmpty()) { UE_LOG(LogEvolution, Warning, TEXT("  photo %s: %s"), Args.IsEmpty() ? TEXT("") : *Args[0], *Why); }
			UE_LOG(LogEvolution, Display, TEXT("evo.CheckPhoto %s: %s"), Args.IsEmpty() ? TEXT("") : *Args[0], bOK ? TEXT("PASSED") : TEXT("FAILED"));
		}));

	static FAutoConsoleCommandWithWorldAndArgs ObserveCommand(TEXT("evo.Observe"), TEXT("evo.Observe on|off|hour <h>|free|wide|square|shoot|wake: the gestures of the observation"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const AEvoPlayerController* Player = World ? Cast<AEvoPlayerController>(World->GetFirstPlayerController()) : nullptr;
			UEvoHUDWidget* HUD = Player ? Player->GetHUDWidget() : nullptr;
			if (!HUD || Args.IsEmpty()) { return; }
			UEvoObserveWidget* Observe = HUD->GetObserve();
			if (Args[0] == TEXT("on")) { if (!HUD->IsObserving()) { HUD->ToggleObservation(); } }
			else if (Args[0] == TEXT("off")) { HUD->LeaveObservation(); }
			else if (Args[0] == TEXT("hour")) { Observe->SetHour(Args.IsValidIndex(1) ? FCString::Atof(*Args[1]) : -1.f); }
			else if (Args[0] == TEXT("shoot")) { Observe->Shoot(); }
			else if (Args[0] == TEXT("wake")) { Observe->Wake(); }
			else { Observe->SetFraming(Args[0] == TEXT("free") ? EEvoFraming::Free : Args[0] == TEXT("square") ? EEvoFraming::Square : EEvoFraming::Wide); }
		}));
}
#endif
