// Evolution — whole animal.

#include "UI/EvoFigure.h"
#include "Materials/MaterialInstanceDynamic.h"

void UEvoFigure::SynchronizeProperties()
{
	if (!Body && FigureMaterial)
	{
		Body = UMaterialInstanceDynamic::Create(FigureMaterial, this);
		FSlateBrush NewBrush = GetBrush();
		NewBrush.SetResourceObject(Body);
		SetBrush(NewBrush);
	}
	Super::SynchronizeProperties();
}

void UEvoFigure::ShowSpecies(int32 SpeciesId)
{
	UEvoPortraitSubsystem* Portraits = UEvoPortraitSubsystem::Get(this);
	Show(Portraits ? Portraits->GetPicture(Picture, SpeciesId) : nullptr);
}

void UEvoFigure::ShowCreature(int32 CreatureId)
{
	UEvoPortraitSubsystem* Portraits = UEvoPortraitSubsystem::Get(this);
	Show(Portraits && CreatureId != INDEX_NONE ? Portraits->GetPicture(Picture, INDEX_NONE, CreatureId) : nullptr);
}

void UEvoFigure::ShowForm(const FEvoForm& Form, float Scale)
{
	UEvoPortraitSubsystem* Portraits = UEvoPortraitSubsystem::Get(this);
	Show(Portraits ? Portraits->GetFormPicture(Picture, Form, Scale) : nullptr);
}

void UEvoFigure::SetGone(bool bInGone)
{
	if (bGone == bInGone || !Body) { return; }
	bGone = bInGone;
	Body->SetScalarParameterValue(TEXT("Gone"), bGone ? 1.f : 0.f);
}

void UEvoFigure::Show(UTexture* InPicture)
{
	if (!Body || InPicture == Shown) { return; }
	Shown = InPicture;
	Body->SetScalarParameterValue(TEXT("Shown"), Shown ? 1.f : 0.f);
	if (!Shown) { return; }
	Body->SetTextureParameterValue(TEXT("Picture"), Shown);
	FEvoPictureStand Stand;
	const UEvoPortraitSubsystem* Portraits = UEvoPortraitSubsystem::Get(this);
	const bool bStands = Portraits && Portraits->FindStand(Shown, Stand) && Picture != EEvoPicture::Figure;
	Body->SetScalarParameterValue(TEXT("Shadow"), bStands ? Shadow : 0.f);
	Body->SetVectorParameterValue(TEXT("Stand"), FLinearColor(Stand.Sole.X, Stand.Sole.Y, Stand.HalfWidth, 0.f));
}
