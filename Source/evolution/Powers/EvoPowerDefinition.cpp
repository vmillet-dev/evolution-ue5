// Evolution — where a tool lives in the interface.

#include "Powers/EvoPowerDefinition.h"
#include "Core/EvoDataCheck.h"
#include "Planet/EvoLensSet.h"

EEvoToolFamily UEvoPowerDefinition::GetFamily() const
{
	if (Family != EEvoToolFamily::Auto) { return Family; }
	const auto* Zone = FindAction<UEvoAction_ExperimentZone>();
	if ((Zone && Zone->bAdjustable) || FindAction<UEvoAction_PairedRelease>()) { return EEvoToolFamily::Laboratory; }
	if (FindAction<UEvoAction_Blessing>() || FindAction<UEvoAction_MutationBoost>() || FindAction<UEvoAction_Feed>()
		|| (Zone && Zone->HuntingFactor < 1.f)) { return EEvoToolFamily::Protection; }
	if (bRequiresConfirmation || Zone || FindAction<UEvoAction_Epidemic>() || FindAction<UEvoAction_Cull>() || FindAction<UEvoAction_Impact>())
	{
		return EEvoToolFamily::Disturbance;
	}
	if (FindAction<UEvoAction_FieldEmission>()) { return EEvoToolFamily::Laboratory; }
	if (FindAction<UEvoAction_ModifyAltitude>() || FindAction<UEvoAction_Sculpt>() || FindAction<UEvoAction_SeaLevel>() || FindAction<UEvoAction_PaintGround>()) { return EEvoToolFamily::Terrain; }
	if (FindAction<UEvoAction_ModifyHumidity>() || FindAction<UEvoAction_ModifyTemperature>() || FindAction<UEvoAction_SetClimate>() || FindAction<UEvoAction_ModifyFactor>()
		|| FindAction<UEvoAction_SetSky>() || FindAction<UEvoAction_SetWind>() || FindAction<UEvoAction_SetWeather>()) { return EEvoToolFamily::Climate; }
	if (FindAction<UEvoAction_AddPlants>() || FindAction<UEvoAction_Plant>() || FindAction<UEvoAction_GrowTrees>() || FindAction<UEvoAction_ModifyFertility>()) { return EEvoToolFamily::Vegetation; }
	if (FindAction<UEvoAction_IntroduceSpecies>()) { return EEvoToolFamily::Wildlife; }
	return EEvoToolFamily::Disturbance;
}

EEvoShelf UEvoPowerDefinition::GetShelf() const
{
	if (EvoShelf::IsFamily(Shelf)) { return Shelf; }
	switch (GetFamily())
	{
	case EEvoToolFamily::Terrain: return EEvoShelf::Land;
	case EEvoToolFamily::Vegetation: return EEvoShelf::Plants;
	case EEvoToolFamily::Climate: return EEvoShelf::Climate;
	case EEvoToolFamily::Wildlife:
	case EEvoToolFamily::Protection: return EEvoShelf::Animals;
	case EEvoToolFamily::Disturbance: return EEvoShelf::Wonders;
	default: return EEvoShelf::Lab;
	}
}

FName UEvoPowerDefinition::GetLens() const
{
	const auto* Emission = FindAction<UEvoAction_FieldEmission>();
	return Emission && Emission->Kind == EEvoFieldEmission::Scent && !Lens.IsNone() ? FName(*(TEXT("Scent.") + Emission->ScentChannel.ToString())) : Lens;
}

bool UEvoPowerDefinition::HasBrushForce() const
{
	return UsesSharedBrush() && !Actions.ContainsByPredicate([](const UEvoPowerAction* Action) { return Action && Action->AimsAtValue(); });
}

bool UEvoPowerDefinition::IsGlobalTool() const
{
	return Actions.ContainsByPredicate([](const UEvoPowerAction* Action) { return Action && Action->IsGlobal(); });
}

#if WITH_EDITOR
TArray<FName> UEvoPowerDefinition::GetLensOptions()
{
	TArray<FName> Out = { TEXT("Scent") };
	Algo::Transform(UEvoLensSet::Get().Lenses, Out, &FEvoLensDefinition::Id);
	return Out;
}

EDataValidationResult UEvoPowerDefinition::IsDataValid(FDataValidationContext& Context) const
{
	FEvoDataCheck Check(*this, Context);
	Check.Filled(DisplayName, TEXT("DisplayName"));
	Check.Must(!Actions.IsEmpty(), TEXT("Actions"), TEXT("empty"), TEXT("what it does"));
	Check.Must(Cost >= 0.f, TEXT("Cost"), Cost, TEXT("0 or more"));
	Check.Must(!bContinuous || RepeatInterval >= 0.05f, TEXT("RepeatInterval"), RepeatInterval, TEXT("0.05 seconds or more: it would apply at every frame"));
	Check.Must(GetLens().IsNone() || UEvoLensSet::Get().Find(GetLens()), TEXT("Lens"), GetLens().ToString(), TEXT("a map of DA_Lenses (\"Scent\" only for a tool that lays one)"));
	return Check.GetResult(Super::IsDataValid(Context));
}
#endif
