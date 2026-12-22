// Evolution — where a tool lives in the interface.

#include "Powers/EvoPowerDefinition.h"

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

bool UEvoPowerDefinition::IsGlobalTool() const
{
	return Actions.ContainsByPredicate([](const UEvoPowerAction* Action) { return Action && Action->IsGlobal(); });
}
