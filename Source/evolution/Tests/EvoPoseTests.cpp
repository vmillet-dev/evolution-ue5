// Evolution — the pose of a body: extreme bodies hold together, their whole skin too, damaged poses are refused, and the names of the forms only read.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Async/ParallelFor.h"
#include "Creatures/EvoCreatureLook.h"
#include "Creatures/EvoCreatureVisualSet.h"
#include "Creatures/EvoSkinCrowd.h"
#include "Engine/SkeletalMesh.h"
#include "Charter/EvoBodyQuantities.h"
#include "Charter/EvoFormCatalog.h"
#include "Engine/World.h"
#include "Genetics/EvoBodyGraph.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Planet/EvoPlanet.h"
#include "Simulation/EvoSimulation.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Tests/EvoTestPose.h"
#if WITH_EDITOR
#include "Rendering/SkeletalMeshLODModel.h"
#include "Rendering/SkeletalMeshModel.h"
#endif
#include <limits>

BEGIN_DEFINE_SPEC(FEvoPoseSpec, "Evolution.Creatures.Poses", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;

	UEvoSimulation& Sim() const { return Game->Simulation(); }
	const UEvoGenomeConfig& Config() const { return *Sim().GetGenomeConfig(); }

	/** Body number Index: at the limits of every gene, drawn at random, after many strong mutations, extreme for one gene, or for its lengths only. */
	FEvoGenome MakeExtreme(int32 Index, FString& OutKind) const
	{
		static const TCHAR* Kinds[] = { TEXT("tous les gènes aux limites"), TEXT("gènes au hasard"), TEXT("longue suite de mutations"), TEXT("un gène à sa limite"), TEXT("longueurs aux limites") };
		const int32 Kind = Index % UE_ARRAY_COUNT(Kinds);
		OutKind = Kinds[Kind];
		const UEvoGenomeConfig& C = Config();
		FRandomStream Random(int32(HashCombine(GetTypeHash(7), GetTypeHash(Index * 7919 + 13))));
		FEvoGenome G = C.MakeDefaultGenome();
		auto Limit = [&](int32 Gene) { G.Genes[Gene] = Random.FRand() < 0.5f ? C.Genes[Gene].MinValue : C.Genes[Gene].MaxValue; };
		auto Level = [&](int32 M, bool bLimit) { const FEvoModuleDefinition& D = C.Modules[M]; G.SetModule(M, bLimit ? (Random.FRand() < 0.5f ? D.MinLevel : D.MaxLevel) : Random.RandRange(D.MinLevel, D.MaxLevel)); };
		if (Kind == 0) { for (int32 I = 0; I < C.NumGenes(); ++I) { Limit(I); } for (int32 M = 0; M < C.NumModules(); ++M) { Level(M, true); } }
		else if (Kind == 1) { for (int32 I = 0; I < C.NumGenes(); ++I) { G.Genes[I] = Random.FRandRange(C.Genes[I].MinValue, C.Genes[I].MaxValue); } for (int32 M = 0; M < C.NumModules(); ++M) { Level(M, false); } }
		else if (Kind == 2) { for (int32 Left = Random.RandRange(1, 120); Left > 0; --Left) { G = C.Mutate(G, Random, 4.f); } }
		else if (Kind == 3) { Limit(Random.RandRange(0, C.NumGenes() - 1)); Level(Random.RandRange(0, C.NumModules() - 1), true); }
		else
		{
			for (const FName Length : { C.BodyPlan.BodyLengthTrait, C.BodyPlan.NeckLengthTrait, C.BodyPlan.TailLengthTrait, C.BodyPlan.LegLengthTrait }) { Limit(C.FindGene(Length)); }
			for (const FName Module : { C.LegsModule, C.BodyPlan.TailModule }) { Level(C.FindModule(Module), false); }
		}
		C.Sanitize(G);
		return G;
	}

	/** One pose of a body, and its skin in the space of the pieces it wears. */
	struct FSkinned
	{
		FString Name;
		const FEvoSkeletonPose& Pose;
		const FEvoSkinWearer& Wearer;
	};
	/** Five hundred extreme bodies in all that they do. */
	void LookAtSkins(TFunctionRef<void(const FSkinned&)> Look)
	{
		const UEvoCreatureVisualSet& Set = *Sim().GetArchetype(0)->Visuals;
		FEvoCreatureLook Measures;
		Measures.Read(Set, Config());
		for (int32 I = 0; I < 500; ++I)
		{
			FString Kind;
			const FEvoGenome Genome = MakeExtreme(I, Kind);
			const FEvoPhenotype P = Sim().ComputePhenotype(Genome, 0);
			for (int32 Action = 0; Action < static_cast<int32>(EvoProbe::EAction::Count); ++Action)
			{
				for (const float Cycle : { 0.f, 0.35f, 0.7f })
				{
					FEvoSkeletonInput In = EvoProbe::MakeInput(Set, Config(), Genome, P, static_cast<EvoProbe::EAction>(Action), Cycle, true);
					In.SpineStep = 0.15f;
					FEvoSkeletonPose Pose;
					EvoSkeleton::Build(Set.Skeleton, In, Pose);
					FEvoSkinWearer Wearer(P.Body);
					Wearer.Pose(Pose, P.Body, FTransform::Identity, Set.Skeleton.GirthScale, Measures.Measure(P.Body, 1.f), 1);
					Look({ FString::Printf(TEXT("le corps n° %d (%s), %s, cycle %.2f"), I, *Kind, EvoProbe::GetActionName(static_cast<EvoProbe::EAction>(Action)), Cycle), Pose, Wearer });
				}
			}
		}
	}

#if WITH_EDITOR
	/** What a model made in Blender puts on an animal: its skin and the roots of its locks, as the graphics card moves them. What a vertex holds: evo_piece.py, put. */
	struct FHide
	{
		struct FPoint
		{
			FVector3f At, Normal;
			uint16 Bones[MAX_TOTAL_INFLUENCES];
			float Weights[MAX_TOTAL_INFLUENCES];
			bool bCovered;
		};
		TArray<FPoint> Skin, Roots;
		TArray<FIntVector> Triangles;
		/** Where it ends, and another piece goes on. */
		TArray<int32> Rim;
		FString Name;

		explicit FHide(const USkeletalMesh& Mesh) : Name(Mesh.GetName())
		{
			const FSkeletalMeshLODModel& Model = Mesh.GetImportedModel()->LODModels[0];
			// A vertex is there several times, once for each place it has in the drawing of the coat.
			TMap<FIntVector, int32> Known;
			TArray<int32> Same;
			for (const FSkelMeshSection& Section : Model.Sections)
			{
				for (const FSoftSkinVertex& From : Section.SoftVertices)
				{
					const int32 Matter = FMath::RoundToInt32(From.UVs[1].X * 5.f);
					FPoint Point = { From.Position, FVector3f(From.TangentZ) };
					for (int32 K = 0; K < MAX_TOTAL_INFLUENCES; ++K)
					{
						Point.Bones[K] = Section.BoneMap[From.InfluenceBones[K]];
						Point.Weights[K] = From.InfluenceWeights[K] / static_cast<float>(MAX_uint16);
					}
					Point.bCovered = From.UVs[2].X > 0.5f;
					if (Matter == 1 && From.UVs[1].Y < 0.01f) { Roots.Add(Point); }
					int32& Index = Same.Add_GetRef(INDEX_NONE);
					if (Matter == 0)
					{
						Index = Known.FindOrAdd(FIntVector(FMath::RoundToInt32(From.Position.X * 500.f), FMath::RoundToInt32(From.Position.Y * 500.f), FMath::RoundToInt32(From.Position.Z * 500.f)), Skin.Num());
						if (Index == Skin.Num()) { Skin.Add(Point); }
					}
				}
			}
			for (int32 Index = 0; Index + 2 < Model.IndexBuffer.Num(); Index += 3)
			{
				const FIntVector T(Same[Model.IndexBuffer[Index]], Same[Model.IndexBuffer[Index + 1]], Same[Model.IndexBuffer[Index + 2]]);
				if (T.X != INDEX_NONE) { Triangles.Add(T); }
			}
			// Each collar goes on under its neighbour: without those margins, the only ones that touch an open edge, the skin ends where the next piece begins.
			const TArray<int32> Ends = FindEdge();
			const TSet<int32> Hidden(Ends);
			Triangles.RemoveAll([&Hidden](const FIntVector& T) { return Hidden.Contains(T.X) || Hidden.Contains(T.Y) || Hidden.Contains(T.Z); });
			Rim = FindEdge();
			// Turned the way of their normals, whichever way the importer winds them.
			for (FIntVector& T : Triangles)
			{
				const FVector3f Face = (Skin[T.Y].At - Skin[T.X].At) ^ (Skin[T.Z].At - Skin[T.X].At);
				if ((Face | (Skin[T.X].Normal + Skin[T.Y].Normal + Skin[T.Z].Normal)) < 0.f) { Swap(T.Y, T.Z); }
			}
		}

		TArray<int32> FindEdge() const
		{
			TMap<FIntPoint, int32> Edges;
			for (const FIntVector& T : Triangles)
			{
				for (int32 K = 0; K < 3; ++K) { ++Edges.FindOrAdd(FIntPoint(FMath::Min(T[K], T[(K + 1) % 3]), FMath::Max(T[K], T[(K + 1) % 3]))); }
			}
			TSet<int32> Out;
			for (const auto& [Edge, Count] : Edges) { if (Count == 1) { Out.Append({ Edge.X, Edge.Y }); } }
			return Out.Array();
		}

		static void Carry(const TArray<FPoint>& Points, const TArray<FMatrix3x4>& Bones, TArray<FVector3f>& OutAt)
		{
			OutAt.SetNumUninitialized(Points.Num());
			for (int32 Index = 0; Index < Points.Num(); ++Index)
			{
				const FPoint& Point = Points[Index];
				float M[3][4] = {};
				for (int32 K = 0; K < MAX_TOTAL_INFLUENCES; ++K)
				{
					for (int32 N = 0; N < 12 && Point.Weights[K] > 0.f; ++N) { M[N / 4][N % 4] += Point.Weights[K] * Bones[Point.Bones[K]].M[N / 4][N % 4]; }
				}
				for (int32 Row = 0; Row < 3; ++Row) { OutAt[Index][Row] = M[Row][0] * Point.At.X + M[Row][1] * Point.At.Y + M[Row][2] * Point.At.Z + M[Row][3]; }
			}
		}
	};

	/** One piece on an animal, in one pose. */
	struct FMoved
	{
		const FHide* Hide = nullptr;
		TArray<FVector3f> At, Roots;

		/** Ajar: how much the mouth is open and the eyes closed (0 to 1). */
		void Move(const FEvoSkinPiece& Piece, const FEvoSkinPiece::FRow& Row, const FEvoSkinPose& Pose, float Ajar)
		{
			const FReferenceSkeleton& Skeleton = Piece.Mesh->GetSkinnedAsset()->GetRefSkeleton();
			TArray<FMatrix3x4> Bones;
			Bones.SetNumZeroed(Skeleton.GetNum());
			Piece.Binding->Write(Pose, Row.Limb, Row.Place, Bones, Row.Seat.GetPtrOrNull());
			for (int32 Bone = 0; Bone < Bones.Num() && Ajar > 0.f; ++Bone)
			{
				const FString Name = Skeleton.GetBoneName(Bone).ToString();
				const float Turn = Name == TEXT("jaw") ? 25.f : Name.StartsWith(TEXT("lid")) ? (Name.EndsWith(TEXT("0")) ? 35.f : -15.f) : 0.f;
				if (Turn == 0.f) { continue; }
				// Around the hinge of the jaw, or the middle of the eye: the nose, or the edge of the lid, goes down.
				const FTransform& Rest = Skeleton.GetRefBonePose()[Bone];
				const FVector Hinge = Rest.GetLocation();
				const FTransform Around = FTransform(-Hinge) * FTransform(FQuat(Name == TEXT("jaw") ? FVector::RightVector : Rest.GetUnitAxis(EAxis::Y), FMath::DegreesToRadians(Turn * Ajar))) * FTransform(Hinge);
				const FMatrix44f Turned(FTransform3f(Around).ToMatrixWithScale());
				const FMatrix3x4 Was = Bones[Bone];
				for (int32 R = 0; R < 3; ++R)
				{
					for (int32 C = 0; C < 4; ++C) { Bones[Bone].M[R][C] = Was.M[R][0] * Turned.M[C][0] + Was.M[R][1] * Turned.M[C][1] + Was.M[R][2] * Turned.M[C][2] + (C == 3 ? Was.M[R][3] : 0.f); }
				}
			}
			FHide::Carry(Hide->Skin, Bones, At);
			FHide::Carry(Hide->Roots, Bones, Roots);
		}
	};

	/** What is wrong with a skin made of pieces side by side: points of an edge that meet no neighbour, widest gap between two that meet, and how much of what must be covered
	 *  is far from any lock. Body: radius of the trunk. */
	struct FSeams
	{
		int32 Open = 0;
		float Gap = 0.f;
		int32 Skin = 0, Bare = 0;

		FSeams(const TArray<FMoved>& Pieces, float Body)
		{
			auto Cell = [](const FVector3f& P, float Size) { return FIntVector(FMath::FloorToInt32(P.X / Size), FMath::FloorToInt32(P.Y / Size), FMath::FloorToInt32(P.Z / Size)); };
			auto Around = [&Cell](const auto& Map, const FVector3f& P, float Size, auto&& Do)
			{
				const FIntVector At = Cell(P, Size);
				for (int32 K = 0; K < 27; ++K) { if (const auto* Found = Map.Find(At + FIntVector(K % 3 - 1, K / 3 % 3 - 1, K / 9 - 1))) { for (const auto& One : *Found) { Do(One); } } }
			};
			constexpr float Near = 0.5f;
			const float Far = 0.5f * Body;
			TMap<FIntVector, TArray<TPair<int32, FVector3f>>> Edges, Roots;
			for (int32 I = 0; I < Pieces.Num(); ++I)
			{
				for (const int32 Point : Pieces[I].Hide->Rim) { Edges.FindOrAdd(Cell(Pieces[I].At[Point], Near)).Add({ I, Pieces[I].At[Point] }); }
				for (const FVector3f& Root : Pieces[I].Roots) { Roots.FindOrAdd(Cell(Root, Far)).Add({ I, Root }); }
			}
			FCriticalSection Lock;
			ParallelFor(Pieces.Num(), [&](int32 I)
			{
				const FMoved& Piece = Pieces[I];
				int32 Alone = 0, Num = 0, Naked = 0;
				float Widest = 0.f;
				for (const int32 Point : Piece.Hide->Rim)
				{
					float Nearest = Near;
					Around(Edges, Piece.At[Point], Near, [&](const TPair<int32, FVector3f>& One) { if (One.Key != I) { Nearest = FMath::Min(Nearest, FVector3f::Dist(One.Value, Piece.At[Point])); } });
					Alone += Nearest >= Near;
					Widest = FMath::Max(Widest, Nearest);
				}
				for (int32 Point = 0; Point < Piece.At.Num(); Point += 5)
				{
					if (!Piece.Hide->Skin[Point].bCovered) { continue; }
					bool bNear = false;
					Around(Roots, Piece.At[Point], Far, [&](const TPair<int32, FVector3f>& One) { bNear |= FVector3f::DistSquared(One.Value, Piece.At[Point]) < Far * Far; });
					++Num;
					Naked += !bNear;
				}
				FScopeLock Guard(&Lock);
				Open += Alone;
				Gap = FMath::Max(Gap, Widest);
				Skin += Num;
				Bare += Naked;
			});
		}
	};

	/** Share of an animal, looked at from six sides, where its skin shows its inside: some of it is turned inside out, or there is a hole. OutWhere: the piece that shows the most. */
	static float FindInside(const TArray<FMoved>& Pieces, FString& OutWhere)
	{
		FBox3f Box(ForceInit);
		for (const FMoved& Piece : Pieces) { for (const FVector3f& P : Piece.At) { Box += P; } }
		constexpr int32 Side = 200;
		const float Cell = Box.GetSize().GetMax() / Side;
		/** What is the nearest to whoever looks, from one end of an axis and from the other. */
		struct FSpot { float High = -UE_BIG_NUMBER, Low = UE_BIG_NUMBER; int16 HighPiece = INDEX_NONE, LowPiece = INDEX_NONE; bool bHighInside = false, bLowInside = false; };
		TArray<FSpot> Spots[3];
		ParallelFor(3, [&](int32 Axis)
		{
			const int32 U = (Axis + 1) % 3, V = (Axis + 2) % 3;
			Spots[Axis].SetNum(Side * Side);
			for (int32 I = 0; I < Pieces.Num(); ++I)
			{
				for (const FIntVector& T : Pieces[I].Hide->Triangles)
				{
					FVector3f P[3];
					for (int32 K = 0; K < 3; ++K) { P[K] = (Pieces[I].At[T[K]] - Box.Min) / Cell; }
					const float Area = (P[1][U] - P[0][U]) * (P[2][V] - P[0][V]) - (P[1][V] - P[0][V]) * (P[2][U] - P[0][U]);
					if (FMath::Abs(Area) < 1e-6f) { continue; }
					auto First = [&P](int32 K) { return FMath::Max(FMath::CeilToInt32(FMath::Min3(P[0][K], P[1][K], P[2][K]) - 0.5f), 0); };
					auto Last = [&P](int32 K) { return FMath::Min(FMath::FloorToInt32(FMath::Max3(P[0][K], P[1][K], P[2][K]) - 0.5f), Side - 1); };
					for (int32 Y = First(V); Y <= Last(V); ++Y)
					{
						for (int32 X = First(U); X <= Last(U); ++X)
						{
							const float B = ((X + 0.5f - P[0][U]) * (P[2][V] - P[0][V]) - (Y + 0.5f - P[0][V]) * (P[2][U] - P[0][U])) / Area;
							const float C = ((P[1][U] - P[0][U]) * (Y + 0.5f - P[0][V]) - (P[1][V] - P[0][V]) * (X + 0.5f - P[0][U])) / Area;
							if (B < 0.f || C < 0.f || B + C > 1.f) { continue; }
							const float Depth = P[0][Axis] + B * (P[1][Axis] - P[0][Axis]) + C * (P[2][Axis] - P[0][Axis]);
							FSpot& Spot = Spots[Axis][Y * Side + X];
							if (Depth > Spot.High) { Spot.High = Depth; Spot.HighPiece = static_cast<int16>(I); Spot.bHighInside = Area < 0.f; }
							if (Depth < Spot.Low) { Spot.Low = Depth; Spot.LowPiece = static_cast<int16>(I); Spot.bLowInside = Area > 0.f; }
						}
					}
				}
			}
		});
		int32 Seen = 0, Inside = 0;
		TMap<int32, int32> By;
		for (const TArray<FSpot>& Way : Spots)
		{
			for (const FSpot& Spot : Way)
			{
				if (Spot.HighPiece == INDEX_NONE) { continue; }
				Seen += 2;
				Inside += Spot.bHighInside + Spot.bLowInside;
				if (Spot.bHighInside) { ++By.FindOrAdd(Spot.HighPiece); }
				if (Spot.bLowInside) { ++By.FindOrAdd(Spot.LowPiece); }
			}
		}
		By.ValueSort(TGreater<int32>());
		OutWhere = By.IsEmpty() ? FString() : Pieces[By.begin()->Key].Hide->Name;
		return static_cast<float>(Inside) / FMath::Max(Seen, 1);
	}

	/** A body at random with that many pairs of limbs, each on its own: anywhere along the trunk, from a bud to a whole limb. */
	FEvoGenome MakeLimbs(int32 Index, int32 Pairs) const
	{
		FString Kind;
		FEvoGenome G = MakeExtreme(5 * Index + 1, Kind);
		FRandomStream Random(Index * 7919 + 5);
		G.BodyGraph = EvoBodyGraph::MakeLegacy(Config().BodyGraph, Pairs, true, false);
		for (int32 I = 0; I < G.BodyGraph.NumPairs; ++I)
		{
			FEvoAppendageGene& Pair = G.BodyGraph.Pairs[I];
			EvoBodyGraph::PlaceOnTrunk(G.BodyGraph, Pair, Random.FRandRange(-0.45f, 0.45f));
			Pair.Growth = Random.FRand() < 0.3f ? Random.FRandRange(0.05f, 1.f) : 1.f;
			Pair.Robustness = Random.FRand();
		}
		Config().Sanitize(G);
		return G;
	}
#endif

	/** What is wrong with the numbers of a body (empty: nothing). */
	FString FindBadNumber(const FEvoGenome& Genome, const FEvoPhenotype& P) const
	{
		for (const TConstArrayView<FName> Names : { TConstArrayView<FName>(EvoBody::GetBodyPlanNames()), EvoBody::GetPhysiologyNames() })
		{
			for (const FName Name : Names)
			{
				float Value = 0.f;
				EvoBody::Read(Name, Config(), Genome, P, Value);
				if (!FMath::IsFinite(Value) || FMath::Abs(Value) > 1e6f) { return FString::Printf(TEXT("%s vaut %g"), *Name.ToString(), Value); }
			}
		}
		if (P.BodyMass <= 0.f || P.BaseBurn <= 0.f || P.MaxEnergy <= 0.f || P.Speed <= 0.f || P.Lifespan <= 0.f || P.LitterSize < 1) { return TEXT("une capacité vitale est nulle ou négative"); }
		return P.Body.LegPairs > Config().Complexity.MaxAppendagePairs ? TEXT("plus de paires que permis") : FString();
	}
END_DEFINE_SPEC(FEvoPoseSpec)

void FEvoPoseSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
		Game->Start();
	});

	It(TEXT("Cinq cents corps extrêmes tiennent ensemble dans tous leurs gestes, sous toutes les apparences"), [this]()
	{
		for (int32 I = 0; I < 500; ++I)
		{
			FString Kind;
			const FEvoGenome Genome = MakeExtreme(I, Kind);
			for (int32 A = 0; A < Sim().GetNumArchetypes(); ++A)
			{
				const UEvoSpeciesArchetype* Archetype = Sim().GetArchetype(A);
				if (!Archetype || !Archetype->Visuals) { continue; }
				const FEvoPhenotype P = Sim().ComputePhenotype(Genome, A);
				TArray<FString> Errors = EvoProbe::CheckBody(*Archetype->Visuals, Config(), Genome, P).Errors;
				if (const FString Bad = FindBadNumber(Genome, P); !Bad.IsEmpty()) { Errors.Insert(Bad, 0); }
				if (!Errors.IsEmpty()) { AddError(FString::Printf(TEXT("Corps n° %d (%s), apparence %s : %s"), I, *Kind, *Archetype->Id.ToString(), *FString::Join(Errors, TEXT(" ; ")))); }
				if (ExecutionInfo.GetErrorTotal() >= 10) { return; }
			}
		}
	});

	It(TEXT("Le contrôle des poses accepte un corps sain et refuse chaque dommage"), [this]()
	{
		const UEvoCreatureVisualSet& Look = *Sim().GetArchetype(0)->Visuals;
		const FEvoGenome Genome = Config().MakeDefaultGenome();
		const FEvoSkeletonInput In = EvoProbe::MakeInput(Look, Config(), Genome, Sim().ComputePhenotype(Genome, 0), EvoProbe::EAction::Rest, 0.f, true);
		FEvoSkeletonPose Sound;
		EvoSkeleton::Build(Look.Skeleton, In, Sound);
		auto CountErrors = [&](const FEvoSkeletonPose& Pose, int32 MaxPieces) { EvoProbe::FPoseReport Report; EvoProbe::CheckPose(Look.Skeleton, In, Pose, EvoProbe::EAction::Rest, MaxPieces, Report); return Report.Errors.Num(); };
		const int32 Pieces = Config().Complexity.MaxBeadsNear;
		TestEqual(TEXT("Défauts d'un corps sain"), CountErrors(Sound, Pieces), 0);
		TestGreaterThan(TEXT("Défauts du même avec une pièce de trop"), CountErrors(Sound, Sound.Beads.Num() - 1), 0);

		using EPiece = EEvoSkeletonPiece;
		auto First = [](FEvoSkeletonPose& Pose, EPiece Piece) -> FEvoSkeletonBead& { return *Pose.Beads.FindByPredicate([Piece](const FEvoSkeletonBead& B) { return B.Piece == Piece; }); };
		const FVector Far(0., 0., 3. * In.Scale * Look.Skeleton.GirthScale);
		struct FDamage { const TCHAR* Name; TFunction<void(FEvoSkeletonPose&)> Do; };
		const FDamage Damages[] = {
			{ TEXT("un nombre non fini"), [&](auto& P) { First(P, EPiece::Segment).Center.X = std::numeric_limits<double>::quiet_NaN(); } },
			{ TEXT("une rotation non normée"), [&](auto& P) { First(P, EPiece::Foot).Rotation = FQuat(1., 1., 1., 1.); } },
			{ TEXT("une pièce plate"), [&](auto& P) { First(P, EPiece::Limb).Extent.Y = 0.; } },
			{ TEXT("un pied manquant"), [&](auto& P) { P.Beads.RemoveAt(P.Beads.IndexOfByPredicate([](const FEvoSkeletonBead& B) { return B.Piece == EPiece::Foot; })); } },
			{ TEXT("deux têtes"), [&](auto& P) { const FEvoSkeletonBead Head = First(P, EPiece::Head); P.Beads.Add(Head); } },
			{ TEXT("des pattes loin du tronc"), [&](auto& P) { for (FEvoSkeletonBead& B : P.Beads) { if (B.Piece == EPiece::Limb) { B.Center += Far; } } } },
			{ TEXT("un genou cassé"), [&](auto& P) { int32 Limb = 0; for (FEvoSkeletonBead& B : P.Beads) { if (B.Piece == EPiece::Limb && Limb++ % 2) { B.Center += 0.5 * Far; } } } },
			{ TEXT("une tête loin du cou"), [&](auto& P) { P.Head.Origin += Far; } },
			{ TEXT("un côté différent de l'autre"), [&](auto& P) { First(P, EPiece::Foot).Center.X += 0.1 * Far.Z; } } };
		for (const FDamage& Damage : Damages)
		{
			FEvoSkeletonPose Pose = Sound;
			Damage.Do(Pose);
			TestGreaterThan(FString::Printf(TEXT("Défauts vus avec %s"), Damage.Name), CountErrors(Pose, Pieces), 0);
		}
	});

	Describe(TEXT("La peau entière"), [this]()
	{
		It(TEXT("n'écrase et n'étire aucun morceau du tronc plus que les autres, garde de quoi fermer un corps sans queue, et emmène ses membres quand il s'enfonce"), [this]()
		{
			float Least = 1.f, Flat = UE_BIG_NUMBER;
			double Farthest = 0.;
			FString Who, Whose, Whom;
			LookAtSkins([&](const FSkinned& One)
			{
				float Short = UE_BIG_NUMBER, Long = 0.f;
				for (int32 Bone = EvoMannequin::TailBones; Bone < EvoMannequin::TailBones + EvoMannequin::TrunkBones; ++Bone)
				{
					const FMatrix3x4& M = One.Wearer.Skin.Spine[Bone];
					const float Along = FVector3f(M.M[0][0], M.M[1][0], M.M[2][0]).Size();
					Short = FMath::Min(Short, Along);
					Long = FMath::Max(Long, Along);
				}
				if (Short / Long < Least) { Least = Short / Long; Who = One.Name; }
				// Without any length the skin of a tail is a disc, as wide as its widest part.
				for (int32 Bone = 0; Bone < EvoMannequin::TailBones; ++Bone)
				{
					const FMatrix3x4& M = One.Wearer.Skin.Spine[Bone];
					if (const float Along = FVector3f(M.M[0][0], M.M[1][0], M.M[2][0]).Size() / Long; Along < Flat) { Flat = Along; Whose = One.Name; }
				}
				for (const FEvoLimbMark& Mark : One.Pose.Marks)
				{
					double Away = UE_BIG_NUMBER;
					for (const FEvoSkeletonBead& Bead : MakeArrayView(One.Pose.Beads).Slice(One.Pose.SpineFirst, One.Pose.SpineNum)) { Away = FMath::Min(Away, FVector::Dist(Bead.Center, Mark.Root) / Bead.Extent.GetMax()); }
					if (Away > Farthest) { Farthest = Away; Whom = One.Name; }
				}
			});
			TestTrue(FString::Printf(TEXT("Au pire, %s : le tronc est %.1f fois plus étiré à un endroit qu'à un autre"), *Who, 1.f / FMath::Max(Least, 1e-6f)), Least > 0.04f);
			TestTrue(FString::Printf(TEXT("Au pire, %s : sa queue a %.3f fois l'étirement de son tronc"), *Whose, Flat), Flat > 0.01f);
			TestTrue(FString::Printf(TEXT("Au pire, %s : un membre part à %.2f rayon de la colonne"), *Whom, Farthest), Farthest < 1.5);
		});

		It(TEXT("tient tout entière dans les limites de ses pièces : aucune ne disparaît tant qu'une partie de l'animal se voit"), [this]()
		{
			const FBox Limits = EvoMannequin::GetLimits();
			FBox Taken(ForceInit);
			double Most = 0.;
			FString Who;
			LookAtSkins([&](const FSkinned& One)
			{
				for (const FEvoSkeletonBead& Bead : One.Pose.Beads)
				{
					const FVector At = One.Wearer.Stand.InverseTransformPosition(Bead.Center);
					Taken += At;
					if (const double Out = FMath::Sqrt(Limits.ComputeSquaredDistanceToPoint(At)); Out > Most) { Most = Out; Who = One.Name; }
				}
			});
			AddInfo(FString::Printf(TEXT("Place prise par tous : %s, pour des limites de %s"), *Taken.ToString(), *Limits.ToString()));
			TestTrue(FString::Printf(TEXT("Au pire, %s sort des limites de %.0f %% de sa longueur"), *Who, 100. * Most / (2. * EvoMannequin::HalfLength)), Most <= 0.);
		});

		It(TEXT("pose un membre sur les os de la place où il est : le tronc et lui y arrivent au même point"), [this]()
		{
			// The still body has all the bones that a piece may have, under the same names.
			const USkeletalMesh* Still = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Meshes/Animals/SK_Mannequin.SK_Mannequin"));
			if (!TestNotNull(TEXT("SK_Mannequin"), Still)) { return; }
			const FEvoSkinBinding Binding(*Still);
			TArray<int32> Spine;
			for (int32 Bone = 0; Bone < EvoMannequin::SpineBones; ++Bone) { Spine.Add(Still->GetRefSkeleton().FindBoneIndex(*FString::Printf(TEXT("spine_%d"), Bone))); }
			if (!TestFalse(TEXT("Un os de la colonne manque"), Spine.Contains(INDEX_NONE))) { return; }
			TArray<FMatrix3x4> Trunk, Limb;
			Trunk.SetNumZeroed(Still->GetRefSkeleton().GetNum());
			Limb.SetNumZeroed(Trunk.Num());
			auto Carry = [](const FMatrix3x4& M, const FVector3f& P) { return FVector3f(M.M[0][0] * P.X + M.M[0][1] * P.Y + M.M[0][2] * P.Z + M.M[0][3], M.M[1][0] * P.X + M.M[1][1] * P.Y + M.M[1][2] * P.Z + M.M[1][3], M.M[2][0] * P.X + M.M[2][1] * P.Y + M.M[2][2] * P.Z + M.M[2][3]); };
			float Worst = 0.f;
			int32 Num = 0;
			LookAtSkins([&](const FSkinned& One)
			{
				for (const int32 Place : One.Wearer.Plan.Places)
				{
					Binding.Write(One.Wearer.Skin, 0, 0, Trunk);
					Binding.Write(One.Wearer.Skin, 0, Place, Limb);
					// Where a limb leaves the flank, on the bones around the first place; then the same spot of the trunk, two bones further for each place.
					const FVector3f Flank(EvoMannequin::Gap, 45.f, -15.f), There = Flank + FVector3f(EvoMannequin::BonesPerPlace * Place * EvoMannequin::Gap, 0.f, 0.f);
					for (int32 Bone = EvoMannequin::TailBones; Bone < EvoMannequin::TailBones + 3; ++Bone)
					{
						Worst = FMath::Max(Worst, FVector3f::Dist(Carry(Limb[Spine[Bone]], Flank), Carry(Trunk[Spine[Bone + EvoMannequin::BonesPerPlace * Place]], There)));
						++Num;
					}
				}
			});
			TestTrue(TEXT("Des membres sont regardés"), Num > 1000);
			TestTrue(FString::Printf(TEXT("Un membre et son tronc s'écartent de %.4f cm au plus"), Worst), Worst < 0.01f);
		});

#if WITH_EDITOR
		It(TEXT("reste fermée, à l'endroit et couverte de ses mèches : cent animaux au hasard, de zéro à huit paires de membres, dans tous leurs gestes"), [this]()
		{
			AEvoPlanet* Planet = Game->GetWorld()->SpawnActor<AEvoPlanet>(LoadClass<AEvoPlanet>(nullptr, TEXT("/Game/Blueprints/BP_Planet.BP_Planet_C")));
			FEvoSkinCrowd Crowd;
			if (!TestNotNull(TEXT("La planète"), Planet)) { return; }
			if (!Crowd.Prepare(*Planet)) { AddInfo(TEXT("Sans pièces d'animaux, rien à regarder : lancer .\\Tools\\Models.ps1 une fois.")); return; }
			TArray<TUniquePtr<FHide>> Hides;
			for (const FEvoSkinPiece& Piece : Crowd.GetPieces()) { Hides.Add(MakeUnique<FHide>(*CastChecked<USkeletalMesh>(Piece.Mesh->GetSkinnedAsset()))); }

			struct FWorst { int32 Animals = 0, Open = 0; float Gap = 0.f, Inside = 0.f; double Skin = 0., Bare = 0.; FString Who; };
			FWorst Found[EvoMannequin::NumPlaces + 1];
			TSet<int32> Seen;
			const UEvoCreatureVisualSet& Set = *Sim().GetArchetype(0)->Visuals;
			FEvoCreatureLook Measures;
			Measures.Read(Set, Config());
			for (int32 Animal = 0; Animal < 100; ++Animal)
			{
				const FEvoGenome Genome = MakeLimbs(Animal, Animal % (EvoMannequin::NumPlaces + 1));
				const FEvoPhenotype P = Sim().ComputePhenotype(Genome, 0);
				FEvoSkinWearer& Wearer = Crowd.Dress(Animal, Animal * 7919 + 1, P.Body, FLinearColor::Gray);
				FWorst& Mine = Found[Wearer.Plan.Places.Num()];
				++Mine.Animals;
				for (int32 Pose = 0; Pose < 3 * static_cast<int32>(EvoProbe::EAction::Count); ++Pose)
				{
					FEvoSkeletonInput In = EvoProbe::MakeInput(Set, Config(), Genome, P, static_cast<EvoProbe::EAction>(Pose / 3), 0.35f * (Pose % 3), true);
					In.SpineStep = 0.15f;
					FEvoSkeletonPose Posed;
					EvoSkeleton::Build(Set.Skeleton, In, Posed);
					Wearer.Pose(Posed, P.Body, FTransform::Identity, Set.Skeleton.GirthScale, Measures.Measure(P.Body, 1.f), 1);
					TArray<FMoved> Moved;
					Moved.SetNum(Wearer.Worn.Num());
					ParallelFor(Moved.Num(), [&](int32 Index)
					{
						const FEvoSkinPiece& Piece = Crowd.GetPieces()[Wearer.Worn[Index].Piece];
						Moved[Index].Hide = Hides[Wearer.Worn[Index].Piece].Get();
						// Its mouth opens and its eyes close too, as no gesture of the game does yet.
						Moved[Index].Move(Piece, Piece.Rows[Wearer.Worn[Index].Row], Wearer.Skin, 0.5f * (Pose % 3));
					});
					const float Body_ = 0.5f * (Wearer.Skin.Spine[EvoMannequin::TailBones + 8].M[1][1] + Wearer.Skin.Spine[EvoMannequin::TailBones + 8].M[2][2]) * EvoMannequin::BodyRadius;
					const FSeams Seams(Moved, Body_);
					Mine.Open += Seams.Open;
					Mine.Gap = FMath::Max(Mine.Gap, Seams.Gap);
					FString Where;
					if (const float Inside = FindInside(Moved, Where); Inside > Mine.Inside) { Mine.Inside = Inside; Mine.Who = FString::Printf(TEXT("l'animal %d, %s, %s"), Animal, EvoProbe::GetActionName(static_cast<EvoProbe::EAction>(Pose / 3)), *Where); }
					Mine.Skin += Seams.Skin;
					Mine.Bare += Seams.Bare;
				}
				for (const FEvoSkinWearer::FWorn& Worn : Wearer.Worn) { Seen.Add(Worn.Piece); }
			}
			for (int32 Pairs = 0; Pairs <= EvoMannequin::NumPlaces; ++Pairs)
			{
				const FWorst& One = Found[Pairs];
				if (!One.Animals) { continue; }
				AddInfo(FString::Printf(TEXT("%d paires, %d animaux : écart aux raccords %.4f cm au plus, %.2f %% de peau vue à l'envers au pire (%s), %.2f %% de peau loin d'une mèche"), Pairs, One.Animals, One.Gap, 100.f * One.Inside, *One.Who, 100. * One.Bare / One.Skin));
				TestEqual(FString::Printf(TEXT("%d paires : points d'un bord sans voisin"), Pairs), One.Open, 0);
				TestTrue(FString::Printf(TEXT("%d paires : 2 %% au plus de peau vue à l'envers (%.2f %%)"), Pairs, 100.f * One.Inside), One.Inside < 0.02f);
				TestTrue(FString::Printf(TEXT("%d paires : aucune plaque de peau nue (%.2f %%)"), Pairs, 100. * One.Bare / One.Skin), One.Bare < 0.01 * One.Skin);
			}
			AddInfo(FString::Printf(TEXT("%d modèles portés sur %d"), Seen.Num(), Crowd.GetPieces().Num()));
			Crowd.Clear();
		});
#endif

		It(TEXT("donne à chaque paire de membres une place à elle, dans l'ordre du corps, là où elle quitte le tronc"), [this]()
		{
			for (int32 I = 0; I < 500; ++I)
			{
				FString Kind;
				const FEvoBodyPlan Body = Sim().ComputePhenotype(MakeExtreme(I, Kind), 0).Body;
				const FEvoSkinPlan Plan(Body);
				const int32 Legs = Body.bLegPlaces ? Body.NumLegs : Body.LegPairs;
				if (!TestEqual(FString::Printf(TEXT("Corps n° %d (%s) : paires habillées"), I, *Kind), Plan.Places.Num(), FMath::Min(Legs + FMath::Min(Body.NumStubs, FEvoBodyPlan::MaxStubs), EvoMannequin::NumPlaces))) { return; }
				for (int32 A = 0; A < Plan.Places.Num(); ++A)
				{
					for (int32 B = 0; B < Plan.Places.Num(); ++B)
					{
						if (A == B) { continue; }
						const float Before = Plan.Share[EvoMannequin::BonesPerPlace * Plan.Places[A] + 1], After = Plan.Share[EvoMannequin::BonesPerPlace * Plan.Places[B] + 1];
						if (!TestTrue(FString::Printf(TEXT("Corps n° %d (%s) : deux paires à la même place"), I, *Kind), Plan.Places[A] != Plan.Places[B] && Before != After)
							|| !TestEqual(FString::Printf(TEXT("Corps n° %d (%s) : l'ordre des places est celui du corps"), I, *Kind), Plan.Places[A] < Plan.Places[B], Before < After)) { return; }
					}
				}
			}
			// Back at an earlier moment, an animal may get the number of another one: with the skin of that one, it would have holes where the other had limbs.
			const FEvoBodyPlan Ordinary = Sim().ComputePhenotype(Config().MakeDefaultGenome(), 0).Body;
			int32 Alike = 0;
			for (int32 I = 0; I < 500; ++I)
			{
				FString Kind;
				const FEvoBodyPlan Body = Sim().ComputePhenotype(MakeExtreme(I, Kind), 0).Body;
				const FEvoSkinPlan Own(Body), Other(Ordinary);
				TestTrue(FString::Printf(TEXT("Corps n° %d (%s) : son plan lui va"), I, *Kind), Own.Suits(Body));
				Alike += Other.Suits(Body) && Other.Places != Own.Places;
			}
			TestEqual(TEXT("Corps à qui irait le plan d'un quadrupède, sans avoir ses pattes"), Alike, 0);
			// An ordinary quadruped: its shoulders and its hips, where its genes say.
			const FEvoSkinPlan Plan(Ordinary);
			if (!TestEqual(TEXT("Un quadrupède a deux paires"), Plan.Places.Num(), 2)) { return; }
			TestTrue(TEXT("Il est debout comme les troncs fermés d'avance (DA_BlenderModels), les épaules devant"), Plan.Places[0] == 6 && Plan.Places[1] == 1);
			for (int32 Pair = 0; Pair < 2; ++Pair)
			{
				TestNearlyEqual(FString::Printf(TEXT("Paire %d : où elle quitte le tronc"), Pair + 1), Plan.Share[EvoMannequin::BonesPerPlace * Plan.Places[Pair] + 1], 0.5f + (Ordinary.bLegPlaces ? Ordinary.LegPlace[Pair] : Pair ? -0.34f : 0.34f), 0.01f);
			}
		});
	});

	Describe(TEXT("Les noms des formes"), [this]()
	{
		It(TEXT("parlent de pattes revenues seulement après une vraie histoire"), [this]()
		{
			const UEvoFormCatalog* Catalog = Config().FormCatalog.LoadSynchronous();
			const FName Regained = TEXT("LegsRegained");
			if (!TestTrue(TEXT("Le catalogue connaît les pattes revenues"), Catalog && Catalog->Find(Regained))) { return; }
			FEvoGenome Walker = Config().MakeDefaultGenome(), Crawler = Walker;
			Walker.SetModule(Config().FindModule(Config().LegsModule), 2);
			Crawler.SetModule(Config().FindModule(Config().LegsModule), 0);
			const FEvoPhenotype WalkerBody = Sim().ComputePhenotype(Walker, 0), CrawlerBody = Sim().ComputePhenotype(Crawler, 0);
			const FEvoFormSubject W{ &Walker, &WalkerBody }, C{ &Crawler, &CrawlerBody };
			auto Named = [&](const FEvoFormSubject& Who, const TArray<FEvoFormSubject>& Ancestors) { return EvoForms::Classify(*Catalog, Config(), Who, Ancestors).Contains(Regained); };
			TestTrue(TEXT("Perdues puis retrouvées"), Named(W, { W, C }));
			TestFalse(TEXT("Jamais perdues"), Named(W, { W, W }));
			TestFalse(TEXT("Les toutes premières"), Named(W, { C, C }));
			TestFalse(TEXT("Un corps sans pattes"), Named(C, { W, C }));
			TestFalse(TEXT("Sans histoire connue"), Named(W, {}));
			for (const FEvoFormRule& Rule : Catalog->Rules) { if (Rule.bDraft) { TestFalse(FString::Printf(TEXT("La forme « %s », encore au brouillon, est donnée"), *Rule.Id.ToString()), EvoForms::Classify(*Catalog, Config(), W).Contains(Rule.Id)); } }
		});

		It(TEXT("ne changent rien au monde qu'ils décrivent"), [this]()
		{
			const UEvoFormCatalog* Catalog = Config().FormCatalog.LoadSynchronous();
			int32 Given = 0;
			uint32 Ends[2] = {};
			for (const bool bNames : { true, false })
			{
				FEvoTestGame One;
				One.StartFree(8919);
				for (int32 Turn = 0; Turn < 30; ++Turn)
				{
					One.Simulation().RunFor(10.f);
					if (bNames) { for (const FEvoCreature& C : One.Simulation().GetCreatures()) { Given += EvoForms::Classify(*Catalog, Config(), { &C.Genome, &C.Phenotype }).Num(); } }
				}
				Ends[bNames] = One.Simulation().ComputeStateChecksum();
			}
			TestGreaterThan(TEXT("Noms donnés en cinq minutes"), Given, 0);
			TestEqual(TEXT("État du monde avec les noms, contre le même sans eux"), Ends[1], Ends[0]);
		});
	});

	AfterEach([this]()
	{
		Game.Reset();
		Profile.Reset();
	});
}

#endif
