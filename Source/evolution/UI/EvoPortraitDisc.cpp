// Evolution — round portrait.

#include "UI/EvoPortraitDisc.h"
#include "UI/EvoUIStyle.h"
#include "Creatures/EvoPortraitSubsystem.h"
#include "Materials/MaterialInstanceDynamic.h"

void UEvoPortraitDisc::SynchronizeProperties()
{
	if (!Disc && DiscMaterial)
	{
		const UEvoUIStyle& Style = UEvoUIStyle::Get();
		Disc = UMaterialInstanceDynamic::Create(DiscMaterial, this);
		Disc->SetVectorParameterValue(TEXT("Light"), Style.PortraitLight);
		Disc->SetVectorParameterValue(TEXT("Dark"), Style.PortraitDark);
	}
	if (Disc)
	{
		Disc->SetScalarParameterValue(TEXT("Size"), Diameter);
		Disc->SetScalarParameterValue(TEXT("RingWidth"), RingWidth);
		Disc->SetScalarParameterValue(TEXT("Gap"), Gap);
		ApplyRing();
		FSlateBrush NewBrush = GetBrush();
		NewBrush.SetResourceObject(Disc);
		NewBrush.ImageSize = FVector2D(Diameter, Diameter);
		SetBrush(NewBrush);
	}
	Super::SynchronizeProperties();
}

void UEvoPortraitDisc::ApplyRing()
{
	if (!Disc) { return; }
	const UEvoUIStyle& Style = UEvoUIStyle::Get();
	Disc->SetVectorParameterValue(TEXT("Ring"), bDanger ? Style.Ember : bChosen ? Style.Ivory : Style.PortraitRing);
}

void UEvoPortraitDisc::SetDanger(bool bInDanger)
{
	if (bDanger == bInDanger) { return; }
	bDanger = bInDanger;
	ApplyRing();
}

void UEvoPortraitDisc::SetChosen(bool bInChosen)
{
	if (bChosen == bInChosen) { return; }
	bChosen = bInChosen;
	ApplyRing();
}

void UEvoPortraitDisc::ShowSpecies(int32 SpeciesId)
{
	UEvoPortraitSubsystem* Portraits = UEvoPortraitSubsystem::Get(this);
	Show(Portraits ? Portraits->GetSpeciesPortrait(SpeciesId) : nullptr);
}

void UEvoPortraitDisc::ShowCreature(int32 CreatureId)
{
	UEvoPortraitSubsystem* Portraits = UEvoPortraitSubsystem::Get(this);
	Show(Portraits ? Portraits->GetCreaturePortrait(CreatureId) : nullptr);
}

void UEvoPortraitDisc::ShowForm(const FEvoForm& Form)
{
	UEvoPortraitSubsystem* Portraits = UEvoPortraitSubsystem::Get(this);
	Show(Portraits ? Portraits->GetFormPicture(EEvoPicture::Head, Form) : nullptr);
}

void UEvoPortraitDisc::SetGone(bool bInGone)
{
	if (bGone == bInGone || !Disc) { return; }
	bGone = bInGone;
	Disc->SetScalarParameterValue(TEXT("Gone"), bGone ? 1.f : 0.f);
}

void UEvoPortraitDisc::Show(UTexture* Picture)
{
	if (Picture == Shown || !Disc) { return; }
	Shown = Picture;
	if (Picture) { Disc->SetTextureParameterValue(TEXT("Picture"), Picture); }
	Disc->SetScalarParameterValue(TEXT("Shown"), Picture ? 1.f : 0.f);
}
