// Evolution — a planet painted on a globe.

#include "UI/EvoGlobeDisc.h"
#include "UI/EvoUIStyle.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"

void UEvoGlobeDisc::SynchronizeProperties()
{
	Dress();
	Super::SynchronizeProperties();
}

void UEvoGlobeDisc::Dress()
{
	if (!GlobeMaterial) { return; }
	if (!Skin || Skin->Parent != GlobeMaterial) { Skin = UMaterialInstanceDynamic::Create(GlobeMaterial, this); }
	const float Size = Diameter + 2.f * (RingWidth > 0.f ? RingWidth + Gap : 1.f);
	Skin->SetScalarParameterValue(TEXT("Size"), Size);
	Skin->SetScalarParameterValue(TEXT("Radius"), 0.5f * Diameter);
	Skin->SetScalarParameterValue(TEXT("RingWidth"), RingWidth);
	Skin->SetVectorParameterValue(TEXT("Back"), FLinearColor::Transparent);
	Skin->SetVectorParameterValue(TEXT("Ring"), RingWidth > 0.f ? RingColour : FLinearColor::Transparent);
	Skin->SetScalarParameterValue(TEXT("Ready"), Map ? 1.f : 0.f);
	if (Map) { Skin->SetTextureParameterValue(TEXT("Map"), Map); }
	FSlateBrush Now = GetBrush();
	Now.SetResourceObject(Skin);
	Now.ImageSize = FVector2D(Size, Size);
	SetBrush(Now);
	SetView(Longitude, Latitude);
}

void UEvoGlobeDisc::SetMap(UTexture2D* InMap)
{
	if (Map == InMap) { return; }
	Map = InMap;
	if (!Skin) { return; }
	Skin->SetScalarParameterValue(TEXT("Ready"), Map ? 1.f : 0.f);
	if (Map) { Skin->SetTextureParameterValue(TEXT("Map"), Map); }
}

void UEvoGlobeDisc::SetDiameter(float InDiameter)
{
	if (Diameter == InDiameter) { return; }
	Diameter = InDiameter;
	Dress();
}

void UEvoGlobeDisc::SetRing(float Width, float InGap, const FLinearColor& Colour)
{
	if (RingWidth == Width && Gap == InGap && RingColour == Colour) { return; }
	RingWidth = Width;
	Gap = InGap;
	RingColour = Colour;
	Dress();
}

void UEvoGlobeDisc::SetView(float InLongitude, float InLatitude)
{
	Longitude = InLongitude;
	Latitude = InLatitude;
	if (!Skin) { return; }
	const FVector Front = FRotator(Latitude, Longitude, 0.f).Vector(), Up = FRotationMatrix(FRotator(Latitude, Longitude, 0.f)).GetUnitAxis(EAxis::Z), Right = FVector::CrossProduct(Front, Up);
	Skin->SetVectorParameterValue(TEXT("Front"), FLinearColor(Front));
	Skin->SetVectorParameterValue(TEXT("Right"), FLinearColor(Right));
	Skin->SetVectorParameterValue(TEXT("Up"), FLinearColor(Up));
}
