// Evolution — the animals drawn with a whole skin each, made of pieces that they share.

#include "Creatures/EvoSkinCrowd.h"
#include "Algo/Find.h"
#include "Async/ParallelFor.h"
#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Core/EvoTypes.h"
#include "Creatures/EvoCreatureLook.h"
#include "Creatures/EvoCreatureSkeleton.h"
#include "Engine/SkeletalMesh.h"
#include "Genetics/EvoGenome.h"
#include "Planet/EvoPlanet.h"
#if WITH_EDITOR
#include "SkinnedAssetCompiler.h"
#endif

namespace EvoSkinCrowdPrivate
{
	/** Where .\Tools\Models.ps1 puts the pieces. */
	const TCHAR* const Folder = TEXT("/Game/Meshes/Animals");
	/** The engine places an animal again once it has gone this far (share of its reach), turned this much (radians) or grown this much (share of its size). */
	constexpr float LeapShare = 0.15f, LeapTurn = 0.25f, LeapGrowth = 0.05f;
	/** Rows whose bones a thread writes at a time: some pieces are worn by a hundred times more animals than others. */
	constexpr int32 BlockSize = 64;

	const FString& Pick(const TArray<FString>& From, uint32 Number) { return From[Number % From.Num()]; }
}

// ------------------------------------------------------------------------------------------------ One animal

void FEvoSkinWearer::Pose(const FEvoSkeletonPose& Posed, const FEvoBodyPlan& Body, const FTransform& BodyToPlanet, float Girth, const FEvoBodyExtent& Extent, uint32 Frame)
{
	using namespace EvoSkinCrowdPrivate;
	// The animal fills the limits of its pieces, whatever its size.
	const double Unit = FMath::Max(FMath::Max3(Extent.Ahead, Extent.Behind, 1.f) / EvoMannequin::HalfLength, FMath::Max(Extent.Side / EvoMannequin::HalfWidth, Extent.Top / EvoMannequin::Height));
	const double Was = Stand.GetScale3D().X, Reach = Unit * EvoMannequin::HalfLength;
	bLeapt = Was <= 0. || FMath::Abs(Unit / Was - 1.) > LeapGrowth || FVector::DistSquared(Stand.GetLocation(), BodyToPlanet.GetLocation()) > FMath::Square(LeapShare * Reach)
		|| Stand.GetRotation().AngularDistance(BodyToPlanet.GetRotation()) > LeapTurn;
	if (bLeapt)
	{
		Stand = FTransform(BodyToPlanet.GetRotation(), BodyToPlanet.GetLocation(), FVector(Unit));
	}
	LastFrame = Frame;
	Skin.Build(Posed, Body, Plan, Girth, BodyToPlanet.GetRelativeTransform(Stand));
}

// ------------------------------------------------------------------------------------------------ The models

void FEvoSkinCrowd::Clear()
{
	Wearers.Reset();
	for (FEvoSkinPiece& Piece : Pieces)
	{
		if (Piece.Mesh)
		{
			Piece.Mesh->DestroyComponent();
		}
	}
	Pieces.Reset();
	Models.Reset();
	for (TArray<FString>* Family : { &Trunks, &Tails, &Heads, &Limbs, &Feet, &Ears })
	{
		Family->Reset();
	}
	bLooked = false;
}

bool FEvoSkinCrowd::Prepare(AEvoPlanet& Planet)
{
	using namespace EvoSkinCrowdPrivate;
	if (bLooked)
	{
		return IsReady();
	}
	bLooked = true;
	TArray<FAssetData> Found;
	IAssetRegistry::GetChecked().ScanPathsSynchronous({ Folder });
	IAssetRegistry::GetChecked().GetAssetsByPath(Folder, Found);
	Found.Sort([](const FAssetData& A, const FAssetData& B) { return A.AssetName.LexicalLess(B.AssetName); });
	TArray<USkinnedAsset*> Loaded;
	const TPair<const TCHAR*, TArray<FString>*> Families[] = { { TEXT("Trunk"), &Trunks }, { TEXT("Tail"), &Tails }, { TEXT("Head"), &Heads }, { TEXT("Limb"), &Limbs }, { TEXT("End"), &Feet }, { TEXT("Cap"), nullptr },
		{ TEXT("Sense"), &Ears } };
	for (const FAssetData& One : Found)
	{
		// SK_Trunk_Plain_Quarter: its family, its kind, its version.
		TArray<FString> Words;
		One.AssetName.ToString().ParseIntoArray(Words, TEXT("_"));
		const auto* Family = Algo::FindByPredicate(Families, [&Words](const auto& Each) { return Words.Num() > 2 && Words[1] == Each.Key; });
		if (!Family || One.AssetClassPath != USkeletalMesh::StaticClass()->GetClassPathName())
		{
			continue;
		}
		if (Family->Value)
		{
			Family->Value->AddUnique(Words[2]);
		}
		Loaded.Add(CastChecked<USkeletalMesh>(One.GetAsset()));
	}
#if WITH_EDITOR
	// How many bones each one needs is only known once it is built.
	FSkinnedAssetCompilingManager::Get().FinishCompilation(Loaded);
#endif
	for (USkinnedAsset* Model : Loaded)
	{
		Models.Add(Model->GetName().RightChop(3), Pieces.Num());
		FEvoSkinPiece& Piece = Pieces.AddDefaulted_GetRef();
		Piece.Binding = MakeShared<const FEvoSkinBinding>(*CastChecked<USkeletalMesh>(Model));
		EvoMannequin::SetLimits(*CastChecked<USkeletalMesh>(Model));
		UInstancedSkinnedMeshComponent* Mesh = NewObject<UInstancedSkinnedMeshComponent>(&Planet, NAME_None, RF_Transient);
		Piece.Mesh = Mesh;
		Mesh->SetupAttachment(Planet.GetRootComponent());
		Mesh->SetSkinnedAssetAndUpdate(Model);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetGenerateOverlapEvents(false);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetAffectDynamicIndirectLighting(false);
		Mesh->SetAffectDistanceFieldLighting(false);
		// Its bones are never those of the still body, however far it is.
		Mesh->SetAnimationMinScreenSize(-1.f);
		Mesh->SetNumCustomDataFloats(3);
		Piece.Bones = UAnimRuntimeTransformProviderData::CreateAnimRuntimeTransformProviderData(Mesh);
		Mesh->SetTransformProvider(Piece.Bones);
		Mesh->RegisterComponent();
	}
	if (Trunks.IsEmpty() || Tails.IsEmpty() || Heads.IsEmpty() || Limbs.IsEmpty() || Feet.IsEmpty() || Ears.IsEmpty())
	{
		UE_LOG(LogEvolution, Warning, TEXT("Pieces of animals are missing in %s: run .\\Tools\\Models.ps1 once."), Folder);
		Clear();
		bLooked = true;
	}
	return IsReady();
}

// ------------------------------------------------------------------------------------------------ Dressing

USkeletalMesh* FEvoSkinCrowd::GetModel(const FString& Name) const
{
	const int32* Index = Models.Find(Name);
	return Index ? Cast<USkeletalMesh>(Pieces[*Index].Mesh->GetSkinnedAsset()) : nullptr;
}

void FEvoSkinCrowd::PutEars(FEvoSkinWearer& Wearer, const FString& Head, const FString& Ear, int32 Place)
{
	for (const bool bLeft : { true, false })
	{
		const FString Name = TEXT("Sense_") + Ear + (bLeft ? TEXT("_L") : TEXT("_R"));
		const USkeletalMesh* const On = GetModel(Head);
		const USkeletalMesh* const Sense = GetModel(Name);
		if (FMatrix3x4 Seat; On && Sense && FEvoSkinBinding::FindSeat(*On, *Sense, Place, bLeft, Seat))
		{
			PutOn(Wearer, Name, INDEX_NONE, 0, Seat);
		}
	}
}

void FEvoSkinCrowd::PutOn(FEvoSkinWearer& Wearer, const FString& Model, int32 Limb, int32 Place, const TOptional<FMatrix3x4>& Seat)
{
	const int32* Index = Models.Find(Model);
	if (!Index)
	{
		return;
	}
	FEvoSkinPiece& Piece = Pieces[*Index];
	Wearer.Worn.Add({ *Index, Piece.Rows.Num() });
	FEvoSkinPiece::FRow& Row = Piece.Rows.AddDefaulted_GetRef();
	Row.Wearer = &Wearer;
	Row.Limb = Limb;
	Row.Place = Place;
	Row.Seat = Seat;
	Row.Track = Piece.Bones->AllocateTrack(EPreviousBoneTransformUpdateMode::DuplicateCurrentToPrevious).Index;
	Row.Id = Piece.Mesh->AddInstance(FTransform::Identity, Row.Track);
	Piece.Mesh->SetCustomData(Row.Id, MakeArrayView(&Wearer.Coat.R, 3));
}

void FEvoSkinCrowd::TakeOff(FEvoSkinWearer& Wearer)
{
	for (const FEvoSkinWearer::FWorn& Worn : Wearer.Worn)
	{
		FEvoSkinPiece& Piece = Pieces[Worn.Piece];
		Piece.Mesh->RemoveInstance(Piece.Rows[Worn.Row].Id);
		// The engine loses the bones of a track given back before they are sent, and stops there once the piece goes.
		Piece.Bones->SubmitChanges();
		Piece.Bones->DeallocateTrack(Piece.Rows[Worn.Row].Track);
		Piece.Rows.RemoveAtSwap(Worn.Row, EAllowShrinking::No);
		if (Piece.Rows.IsValidIndex(Worn.Row))
		{
			// The last one has taken its row.
			for (FEvoSkinWearer::FWorn& Other : Piece.Rows[Worn.Row].Wearer->Worn)
			{
				if (Other.Piece == Worn.Piece && Other.Row == Piece.Rows.Num())
				{
					Other.Row = Worn.Row;
				}
			}
		}
	}
	Wearer.Worn.Reset();
}

FEvoSkinWearer& FEvoSkinCrowd::Dress(int32 Id, int32 Lineage, const FEvoBodyPlan& Body, const FLinearColor& Coat)
{
	using namespace EvoSkinCrowdPrivate;
	if (TUniquePtr<FEvoSkinWearer>* Known = Wearers.Find(Id))
	{
		if ((*Known)->Plan.Suits(Body) && (*Known)->Coat == Coat)
		{
			return **Known;
		}
		TakeOff(**Known);
	}
	FEvoSkinWearer& Wearer = *Wearers.Add(Id, MakeUnique<FEvoSkinWearer>(Body, Coat));
	const FEvoSkinPlan& Plan = Wearer.Plan;
	// Its kind of trunk, of head, of feet is that of its lineage, until its genes choose them (lot A4).
	const uint32 Kind = MurmurFinalize32(static_cast<uint32>(Lineage) + 1u);
	const FString Foot = Pick(Feet, Kind >> 16), Limb = Pick(Limbs, Kind >> 12), Version = Plan.Squeeze > 0.7f ? TEXT("") : Plan.Squeeze > 0.35f ? TEXT("_Half") : TEXT("_Quarter");
	PutOn(Wearer, TEXT("Tail_") + Pick(Tails, Kind >> 4));
	// Its skin is open where its ears come. Not all the ways to wear them have theirs (DA_BlenderModels): on a whole head they are planted.
	const FString Head = TEXT("Head_") + Pick(Heads, Kind >> 8), Open = Head + TEXT("_At0");
	PutOn(Wearer, Models.Contains(Open) ? Open : Head);
	PutEars(Wearer, Head, Pick(Ears, Kind >> 20), 0);
	for (int32 Pair = 0; Pair < Plan.Places.Num(); ++Pair)
	{
		for (int32 Left = 0; Left < 2; ++Left)
		{
			const TCHAR* const Side = Left ? TEXT("_L") : TEXT("_R");
			PutOn(Wearer, TEXT("Limb_") + Limb + Side, 2 * Pair + Left, Plan.Places[Pair]);
			PutOn(Wearer, TEXT("End_") + Foot + Side, 2 * Pair + Left, Plan.Places[Pair]);
		}
	}
	// A trunk whose empty places are closed beforehand needs no cap there. Not all the ways to stand have theirs (DA_BlenderModels).
	FString InUse;
	for (int32 Place = 0; Place < EvoMannequin::NumPlaces; ++Place)
	{
		if (!Plan.IsFree(Place))
		{
			InUse.AppendInt(Place);
		}
	}
	const FString Trunk = TEXT("Trunk_") + Pick(Trunks, Kind) + Version, Closed = Trunk + TEXT("_At") + InUse;
	if (Models.Contains(Closed))
	{
		PutOn(Wearer, Closed);
		return Wearer;
	}
	PutOn(Wearer, Trunk);
	for (int32 Place = 0; Place < EvoMannequin::NumPlaces; ++Place)
	{
		if (Plan.IsFree(Place))
		{
			PutOn(Wearer, TEXT("Cap_Plain") + Version + TEXT("_L"), INDEX_NONE, Place);
			PutOn(Wearer, TEXT("Cap_Plain") + Version + TEXT("_R"), INDEX_NONE, Place);
		}
	}
	return Wearer;
}

// ------------------------------------------------------------------------------------------------ Each frame

void FEvoSkinCrowd::Write(uint32 Frame)
{
	using namespace EvoSkinCrowdPrivate;
	TRACE_CPUPROFILER_EVENT_SCOPE(Evo_WriteSkins);
	for (auto It = Wearers.CreateIterator(); It; ++It)
	{
		FEvoSkinWearer& Wearer = *It->Value;
		if (Wearer.LastFrame != Frame)
		{
			// Dead, out of sight or drawn otherwise.
			TakeOff(Wearer);
			It.RemoveCurrent();
			continue;
		}
		if (Wearer.bLeapt)
		{
			for (const FEvoSkinWearer::FWorn& Worn : Wearer.Worn)
			{
				Pieces[Worn.Piece].Mesh->SetInstanceTransform(Pieces[Worn.Piece].Rows[Worn.Row].Id, Wearer.Stand);
			}
		}
	}
	// Room for the bones of each row, a piece a thread: the engine keeps one list a piece. Then the bones, by blocks of rows.
	Blocks.Reset();
	for (int32 Index = 0; Index < Pieces.Num(); ++Index)
	{
		Pieces[Index].Room.SetNumUninitialized(Pieces[Index].Rows.Num(), EAllowShrinking::No);
		for (int32 First = 0; First < Pieces[Index].Rows.Num(); First += BlockSize)
		{
			Blocks.Add({ Index, First });
		}
	}
	ParallelFor(Pieces.Num(), [this](int32 Index)
	{
		FEvoSkinPiece& Piece = Pieces[Index];
		for (int32 Row = 0; Row < Piece.Rows.Num(); ++Row)
		{
			// A leap is not a movement: where it was is then said to be where it is.
			const bool bLeapt = Piece.Rows[Row].Wearer->bLeapt;
			Piece.Room[Row] = Piece.Bones->UpdateTrack(Piece.Rows[Row].Track, bLeapt ? EPreviousBoneTransformUpdateMode::DuplicateCurrentToPrevious : EPreviousBoneTransformUpdateMode::None).Current;
		}
	});
	ParallelFor(Blocks.Num(), [this, Frame](int32 Index)
	{
		const FEvoSkinPiece& Piece = Pieces[Blocks[Index].X];
		for (int32 Row = Blocks[Index].Y; Row < FMath::Min(Blocks[Index].Y + BlockSize, Piece.Rows.Num()); ++Row)
		{
			Piece.Room[Row]->SetRevisionNumber(Frame);
			Piece.Binding->Write(Piece.Rows[Row].Wearer->Skin, Piece.Rows[Row].Limb, Piece.Rows[Row].Place, Piece.Room[Row]->GetTransforms(), Piece.Rows[Row].Seat.GetPtrOrNull());
		}
	});
	for (FEvoSkinPiece& Piece : Pieces)
	{
		if (Piece.Rows.Num())
		{
			Piece.Mesh->MarkTransformProviderDirty();
		}
	}
}
