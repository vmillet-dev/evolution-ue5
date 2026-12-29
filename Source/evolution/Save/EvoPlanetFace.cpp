// Evolution — what a planet looks like.

#include "Save/EvoPlanetFace.h"
#include "Planet/EvoGlobePainter.h"
#include "Simulation/EvoHexGrid.h"

void FEvoPlanetFace::SetGlobe(const FEvoGlobeSource& Source)
{
	if (!Source.IsSet()) { return; }
	Subdivisions = Source.Grid->GetSubdivisions();
	Cells.SetNumUninitialized(5 * Source.Ground.Num());
	for (int32 I = 0; I < Source.Ground.Num(); ++I)
	{
		const FColor Seen = Source.Ground[I].ToFColor(true);
		const int16 High = int16(FMath::RoundToInt(32767.f * FMath::Clamp(Source.Altitudes[I], -1.f, 1.f)));
		uint8* At = &Cells[5 * I];
		At[0] = Seen.R;
		At[1] = Seen.G;
		At[2] = Seen.B;
		At[3] = uint8(uint16(High) & 0xFF);
		At[4] = uint8(uint16(High) >> 8);
	}
}

bool FEvoPlanetFace::GetGlobe(FEvoGlobeSource& Out, const TSharedPtr<const FEvoHexGrid>& Near) const
{
	if (!HasGlobe() || Subdivisions > 64) { return false; }
	if (Near && Near->GetSubdivisions() == Subdivisions) { Out.Grid = Near; }
	else
	{
		const TSharedPtr<FEvoHexGrid> Own = MakeShared<FEvoHexGrid>();
		Own->Generate(Subdivisions);
		Out.Grid = Own;
	}
	const int32 N = Out.Grid->Num();
	if (Cells.Num() != 5 * N) { return false; }
	Out.Ground.SetNumUninitialized(N);
	Out.Altitudes.SetNumUninitialized(N);
	for (int32 I = 0; I < N; ++I)
	{
		const uint8* At = &Cells[5 * I];
		Out.Ground[I] = FLinearColor(FColor(At[0], At[1], At[2]));
		Out.Altitudes[I] = float(int16(uint16(At[3]) | uint16(At[4]) << 8)) / 32767.f;
	}
	return true;
}
