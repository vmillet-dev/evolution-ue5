// Evolution — how an animal chooses a place: what it brings to the choice, what it perceives of each place, what each one is worth to it, and why it went.

#pragma once

#include "CoreMinimal.h"
#include "Core/EvoTypes.h"
#include "Simulation/EvoLifeTypes.h"

/** What an animal brings to a choice of place: its body, its state and the rules of its kind. Worked out once per decision. */
struct FEvoChooser
{
	/** What a unit of each food is worth to this body: where it grows, then pulled out of the ground from the layer above (0: not eaten). */
	float FoodWeight[EvoMaxFoods] = {};
	float ExtractWeight[EvoMaxFoods] = {};
	/** Layers its body gives access to, and the one it is in. */
	TArray<uint8, TInlineAllocator<EvoLayerCount>> Layers;
	uint8 Layer = 0;
	/** Share of its reserve that is empty. */
	float Hunger = 0.f;
	/** Weight of one hunter seen somewhere (0: it fears nobody). */
	float Fear = 0.f;
	/** It fears hunters, and one is here. */
	bool bThreatened = false;
	bool bEatsMeat = false;
	bool bHunting = false;
	/** Adult, rested and fed: a mate is worth looking for. */
	bool bSeeking = false;

	// ---- Weights of its kind, in the unit of a score
	float PreyAttraction = 0.f;
	/** Of its own kind. */
	float HerdAttraction = 0.f;
	float CrowdPenalty = 0.f;
	/** Per cell to walk, then for another layer. */
	float DistancePenalty = 0.f;
	float LayerChangePenalty = 0.f;
};

/** What an animal perceives of one layer of one cell. Facts only: EvoDecision::Weigh says what they are worth to it. A sense to come changes what is written here, and nothing else. */
struct FEvoPlace
{
	int32 Cell = INDEX_NONE;
	uint8 Layer = 0;
	/** Cells away, and the first one on the way. */
	int32 Ring = 0;
	int32 FirstStep = INDEX_NONE;
	/** All there is to eat, each food at what it is worth to this body. */
	float Food = 0.f;
	/** How hard its heat, its drought or its height would be on this body. */
	float Hardship = 0.f;
	int32 Hunters = 0;
	/** Animals in that layer, itself left out. */
	int32 Others = 0;
	int32 Prey = 0;
	/** How much neighbours hinder each other there (1, but in an experiment zone). */
	float Rivalry = 1.f;
	/** One of its own kind, or better: one that would be its mate. */
	bool bCompany = false;
	bool bMate = false;
};

/** What a place is worth to an animal, term by term and in the same unit: what draws it is positive, what holds it back negative. */
struct FEvoWorth
{
	float Food = 0.f;
	float Company = 0.f;
	float Hardship = 0.f;
	float Distance = 0.f;
	float Fear = 0.f;
	/** The luck of the draw: two places nearly as good are not always told apart. */
	float Luck = 0.f;
	float Prey = 0.f;
	float Crowd = 0.f;
	float LayerChange = 0.f;
	/** Sum of the terms. */
	float Total = 0.f;
};

/** A choice with its reasons, as they were when it was made. */
struct FEvoDecision
{
	FEvoPlace Place;
	FEvoWorth Worth;
	/** Where the animal stood, looked at in the same way. */
	FEvoPlace Here;
	FEvoWorth HereWorth;
	EEvoIntention Intention = EEvoIntention::None;
	/** Places compared: never more than the cells of its view times the layers open to it. */
	int32 Compared = 0;
	double Time = 0.;

	bool Leaves() const { return Place.Cell != Here.Cell || Place.Layer != Here.Layer; }
	/** It goes to another cell where its own kind is. */
	bool Joins() const { return Worth.Company > 0.f && Place.Cell != Here.Cell; }
};

/** The judgement of an animal: no world, no draw, no memory. */
namespace EvoDecision
{
	/** Several times per animal and per decision: kept inline. Luck is drawn by the caller, whether the place is good or not. */
	FORCEINLINE FEvoWorth Weigh(const FEvoChooser& Who, const FEvoPlace& Place, float Luck)
	{
		FEvoWorth Out;
		Out.Food = Place.Food * (0.8f + 0.5f * Who.Hunger);
		Out.Company = Place.bMate ? Who.HerdAttraction + 2.f * Who.CrowdPenalty : Place.bCompany ? Who.HerdAttraction : 0.f;
		Out.Hardship = -Place.Hardship;
		Out.Distance = -Who.DistancePenalty * Place.Ring;
		Out.Fear = -Who.Fear * Place.Hunters;
		Out.Luck = Luck;
		if (Who.bEatsMeat)
		{
			// Beyond three, more prey make a place no better. Only other hunters are in its way.
			Out.Prey = Who.bHunting ? Who.PreyAttraction * FMath::Min(Place.Prey, 3) : 0.f;
			Out.Crowd = -Who.CrowdPenalty * Place.Hunters * Place.Rivalry;
		}
		else
		{
			Out.Crowd = -Who.CrowdPenalty * Place.Others * Place.Rivalry;
		}
		Out.LayerChange = Place.Layer != Who.Layer ? -Who.LayerChangePenalty : 0.f;
		// This order is part of every game already played: another one rounds otherwise.
		Out.Total = Out.Food + Out.Company + Out.Hardship + Out.Distance + Out.Fear + Out.Luck + Out.Prey + Out.Crowd + Out.LayerChange;
		return Out;
	}

	/** The main reason of a choice, in one word. */
	EVOLUTION_API EEvoIntention Explain(const FEvoChooser& Who, const FEvoDecision& Choice);
}
