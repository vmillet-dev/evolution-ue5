// Evolution — the numbers of an expressed body, found by name.

#include "Charter/EvoBodyQuantities.h"
#include "Genetics/EvoGenomeConfig.h"
#include "UObject/UnrealType.h"

namespace EvoBodyPrivate
{
	struct FPhysiology
	{
		FName Name;
		int32 Preference;
		float (*Get)(const FEvoPhenotype&);
	};

	static const TArray<FPhysiology>& GetPhysiology()
	{
#define EVO_PHYSIOLOGY(Field, Preference) { TEXT(#Field), Preference, [](const FEvoPhenotype& P) { return static_cast<float>(P.Field); } }
		static const TArray<FPhysiology> List = {
			EVO_PHYSIOLOGY(BodyMass, 0), EVO_PHYSIOLOGY(MaxEnergy, 1), EVO_PHYSIOLOGY(BaseBurn, -1), EVO_PHYSIOLOGY(MoveBurn, -1),
			EVO_PHYSIOLOGY(Speed, 1), EVO_PHYSIOLOGY(BaseSpeed, 1), EVO_PHYSIOLOGY(EatRate, 1), EVO_PHYSIOLOGY(VisionRings, 1),
			EVO_PHYSIOLOGY(MaturityAge, -1), EVO_PHYSIOLOGY(Lifespan, 1), EVO_PHYSIOLOGY(ReproCooldown, -1), EVO_PHYSIOLOGY(LitterSize, 1),
			EVO_PHYSIOLOGY(Defense, 1), EVO_PHYSIOLOGY(Sociability, 0), EVO_PHYSIOLOGY(Caution, 0), EVO_PHYSIOLOGY(Aggression, 0),
			EVO_PHYSIOLOGY(Fins, 1), EVO_PHYSIOLOGY(Resistance, 1), EVO_PHYSIOLOGY(Perception, 1), EVO_PHYSIOLOGY(Climbing, 1) };
#undef EVO_PHYSIOLOGY
		return List;
	}

	/** Length of the axis over the height of the back: long and low bodies are above, tall ones below. */
	static float GetElongation(const FEvoBodyPlan& B) { return B.TotalLength / FMath::Max(1.f, B.HipHeight + 1.f); }

	static bool ReadPlan(FName Quantity, const FEvoBodyPlan& Body, float& Out)
	{
		const FProperty* Property = FEvoBodyPlan::StaticStruct()->FindPropertyByName(Quantity);
		if (!Property) { return false; }
		if (const FFloatProperty* Float = CastField<FFloatProperty>(Property)) { Out = Float->GetPropertyValue_InContainer(&Body); return true; }
		if (const FIntProperty* Int = CastField<FIntProperty>(Property)) { Out = static_cast<float>(Int->GetPropertyValue_InContainer(&Body)); return true; }
		if (const FEnumProperty* Enum = CastField<FEnumProperty>(Property)) { Out = static_cast<float>(Enum->GetUnderlyingProperty()->GetSignedIntPropertyValue(Enum->ContainerPtrToValuePtr<void>(&Body))); return true; }
		return false;
	}
}

bool EvoBody::Read(FName Quantity, const UEvoGenomeConfig& Config, const FEvoGenome& Genome, const FEvoPhenotype& Phenotype, float& OutValue)
{
	using namespace EvoBodyPrivate;
	OutValue = 0.f;
	if (Quantity.IsNone()) { return false; }
	if (Quantity == TEXT("Elongation")) { OutValue = GetElongation(Phenotype.Body); return true; }
	if (const FPhysiology* Found = GetPhysiology().FindByPredicate([Quantity](const FPhysiology& P) { return P.Name == Quantity; }))
	{
		OutValue = Found->Get(Phenotype);
		return true;
	}
	if (ReadPlan(Quantity, Phenotype.Body, OutValue)) { return true; }
	FString Kind, Id;
	if (!Quantity.ToString().Split(TEXT("."), &Kind, &Id)) { return false; }
	if (Kind == TEXT("Trait"))
	{
		const int32 Index = Config.FindTrait(*Id);
		OutValue = Phenotype.GetTrait(Index);
		return Index != INDEX_NONE;
	}
	if (Kind == TEXT("Module"))
	{
		const int32 Index = Config.FindModule(*Id);
		OutValue = static_cast<float>(Genome.GetModule(Index));
		return Index != INDEX_NONE;
	}
	if (Kind == TEXT("Gene"))
	{
		const int32 Index = Config.FindGene(*Id);
		OutValue = Genome.Get(Index);
		return Index != INDEX_NONE;
	}
	return false;
}

int32 EvoBody::GetPreference(FName Quantity)
{
	using namespace EvoBodyPrivate;
	if (const FPhysiology* Found = GetPhysiology().FindByPredicate([Quantity](const FPhysiology& P) { return P.Name == Quantity; })) { return Found->Preference; }
	static const TMap<FName, int32> Plan = {
		{ TEXT("GroundGait"), 1 }, { TEXT("BurrowGait"), 1 }, { TEXT("SwimGait"), 1 }, { TEXT("Grip"), 1 }, { TEXT("GrazeEase"), 1 }, { TEXT("Balance"), 1 },
		{ TEXT("MoveCost"), -1 }, { TEXT("LoadPenalty"), -1 } };
	return Plan.FindRef(Quantity);
}

TConstArrayView<FName> EvoBody::GetPhysiologyNames()
{
	static const TArray<FName> Names = []()
	{
		TArray<FName> Out;
		for (const EvoBodyPrivate::FPhysiology& P : EvoBodyPrivate::GetPhysiology()) { Out.Add(P.Name); }
		return Out;
	}();
	return Names;
}

const TArray<FName>& EvoBody::GetBodyPlanNames()
{
	static const TArray<FName> Names = []()
	{
		TArray<FName> Out;
		for (TFieldIterator<FProperty> It(FEvoBodyPlan::StaticStruct()); It; ++It) { Out.Add(It->GetFName()); }
		return Out;
	}();
	return Names;
}

FEvoUpkeep EvoBody::ComputeUpkeep(const FEvoComplexityBudget& Budget, const UEvoGenomeConfig& Config, const FEvoGenome& Genome, const FEvoPhenotype& Phenotype)
{
	FEvoUpkeep Out;
	const FEvoBodyPlan& B = Phenotype.Body;
	// Both sides of every pair, two bones per leg: hip, knee and ankle.
	const int32 Limbs = 2 * B.LegPairs;
	Out.Tissue = Budget.TissueCost * Config.BodyPlan.LegVolume * Limbs * B.LegLength * B.Girth * B.Girth;
	Out.Joints = Budget.JointCost * Limbs * (Budget.MaxLimbBones + 1);
	float ModuleShare = 0.f, Structure = 1.f;
	for (int32 I = 0; I < Config.NumGenes(); ++I) { Structure += Config.Genes[I].EnergyCost * Genome.Genes[I]; }
	for (int32 I = 0; I < Config.NumModules(); ++I)
	{
		const FEvoModuleDefinition& Module = Config.Modules[I];
		const int32 Level = Genome.GetModule(I);
		ModuleShare += Module.EnergyCostPerLevel * FMath::Max(0, Level - Module.MinLevel);
		// Legs are tissue and joints above; every other structure present is an organ.
		if (Module.Id != Config.LegsModule && Module.Id != Config.BodyPlan.TailModule && Level > 0) { Out.Organs += Budget.OrganCost * Level; }
	}
	// The basal burn already multiplies these shares: what the modules of this body pay, in energy per second.
	Out.AlreadyPaid = Phenotype.BaseBurn * ModuleShare / FMath::Max(Structure + ModuleShare, KINDA_SMALL_NUMBER);
	return Out;
}
