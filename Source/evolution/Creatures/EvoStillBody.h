// Evolution — body of an animal joined into one skin, for its pictures in the interface.

#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;
class UStaticMesh;

/** One section of the spine: an ellipse around the point it stands at. */
struct FEvoSpineRing
{
	FVector3f Centre = FVector3f::ZeroVector;
	/** Towards the flank and towards the back, one unit long. */
	FVector3f Side = FVector3f::RightVector;
	FVector3f Up = FVector3f::UpVector;
	float RadiusSide = 1.f;
	float RadiusUp = 1.f;
	/** Share of the colour of the body, 1 at its lightest. */
	float Shade = 1.f;
};

/** Haunch or shoulder: an ellipsoid. */
struct FEvoStillMass
{
	FVector3f Centre = FVector3f::ZeroVector;
	FQuat4f Rotation = FQuat4f::Identity;
	FVector3f Radius = FVector3f::OneVector;
	float Shade = 1.f;
};

/** Bone of a limb: two spheres and what lies between them. */
struct FEvoStillLimb
{
	FVector3f A = FVector3f::ZeroVector;
	FVector3f B = FVector3f::ZeroVector;
	float RadiusA = 1.f;
	float RadiusB = 1.f;
	/** Shade at both ends: a thigh leaves the flank with the shade of the body. */
	float ShadeA = 1.f;
	float ShadeB = 1.f;
};

/** What a body is made of, in its own frame: soles at the origin, looking along X. */
struct FEvoStillShape
{
	TArray<FEvoSpineRing> Spine;
	TArray<FEvoStillMass> Masses;
	TArray<FEvoStillLimb> Limbs;

	bool IsEmpty() const { return Spine.Num() < 3; }
	void Reset() { Spine.Reset(); Masses.Reset(); Limbs.Reset(); }
};

/** The skin, ready for the graphics card. */
struct FEvoStillSkin
{
	TArray<FVector3f> Positions;
	TArray<FVector3f> Normals;
	/** Read by M_CreatureSkin like the pieces made in Blender: red = skin, green = shade. */
	TArray<FColor> Colours;
	TArray<uint32> Indices;
	FBox3f Bounds = FBox3f(ForceInit);
	/** Time it took. */
	float Milliseconds = 0.f;
};

/**
 * In the world a body is a string of beads, haunches and bones that overlap: cheap, and round enough from the camera of the player. Large and still,
 * the beads show as rings and the limbs as those of a puppet. A picture is taken once: it can afford the same volumes melted into one surface.
 * Two volumes melt only where they make a hollow, so nothing swells along the back and nothing grows between two legs side by side.
 */
namespace EvoStillBody
{
	/** Any thread (spreads its work over the others). Detail: steps along the longest side of the body. */
	EVOLUTION_API bool BuildSkin(const FEvoStillShape& Shape, int32 Detail, FEvoStillSkin& Out);

	/** Game thread. */
	EVOLUTION_API UStaticMesh* MakeMesh(const FEvoStillSkin& Skin, UMaterialInterface* Material, UObject* Outer);
}
