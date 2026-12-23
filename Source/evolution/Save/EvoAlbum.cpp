// Evolution — the photographs of the player.

#include "Save/EvoAlbum.h"
#include "Save/EvoPack.h"
#include "Save/EvoSaveSubsystem.h"
#include "Core/EvoSettings.h"
#include "Core/EvoTypes.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"

#define LOCTEXT_NAMESPACE "EvoAlbum"

namespace EvoPhotoFile
{
	/** At the head of a photograph: sizes of what follows (card, small picture, whole picture), and their print. */
	struct FPhotoHead
	{
		uint32 Mark = 0x48505645u; // "EVPH"
		uint32 Format = 1;
		uint32 CardSize = 0, SmallSize = 0, WholeSize = 0;
		uint32 Print = 0;
		uint32 Spare = 0;
		/** Of everything above. */
		uint32 HeadPrint = 0;
	};
	static_assert(sizeof(EvoPhotoFile::FPhotoHead) == 32, "a head of 32 bytes");

	static uint32 PrintOf(const FPhotoHead& Head) { return EvoStore::Print(TConstArrayView<uint8>(reinterpret_cast<const uint8*>(&Head), sizeof(EvoPhotoFile::FPhotoHead) - sizeof(uint32))); }

	static bool ReadHead(const TArray<uint8>& Bytes, FPhotoHead& Out)
	{
		if (Bytes.Num() < int32(sizeof(EvoPhotoFile::FPhotoHead))) { return false; }
		FMemory::Memcpy(&Out, Bytes.GetData(), sizeof(EvoPhotoFile::FPhotoHead));
		return Out.Mark == FPhotoHead().Mark && Out.HeadPrint == PrintOf(Out) && Out.CardSize < 65536u && Out.SmallSize < 64u << 20 && Out.WholeSize < 64u << 20;
	}

	static TArray<uint8> Compress(const TArray<FColor>& Pixels, int32 Width, int32 Height, int32 Quality)
	{
		TArray64<uint8> Out;
		if (Pixels.Num() != Width * Height || !FImageUtils::CompressImage(Out, TEXT("jpg"), FImageView(Pixels.GetData(), Width, Height), Quality)) { return TArray<uint8>(); }
		return TArray<uint8>(Out);
	}

	/** The mean of the pixels each of its own covers. */
	static TArray<FColor> Shrink(const TArray<FColor>& Pixels, int32 Width, int32 Height, int32 W, int32 H)
	{
		TArray<FColor> Small;
		Small.SetNumUninitialized(W * H);
		for (int32 Y = 0; Y < H; ++Y)
		{
			const int32 Y0 = int64(Y) * Height / H, Y1 = FMath::Max<int32>(Y0 + 1, int64(Y + 1) * Height / H);
			for (int32 X = 0; X < W; ++X)
			{
				const int32 X0 = int64(X) * Width / W, X1 = FMath::Max<int32>(X0 + 1, int64(X + 1) * Width / W);
				int32 R = 0, G = 0, B = 0, N = 0;
				for (int32 V = Y0; V < Y1; ++V) { for (int32 U = X0; U < X1; ++U) { const FColor& C = Pixels[V * Width + U]; R += C.R; G += C.G; B += C.B; ++N; } }
				Small[Y * W + X] = FColor(uint8(R / N), uint8(G / N), uint8(B / N), 255);
			}
		}
		return Small;
	}

	static bool ReadCard(const FString& Path, FEvoPhotoCard& Out)
	{
		TArray<uint8> Bytes;
		EvoPhotoFile::FPhotoHead Head;
		if (!EvoStore::ReadHead(Path, sizeof(EvoPhotoFile::FPhotoHead), Bytes) || !ReadHead(Bytes, Head) || !EvoStore::ReadHead(Path, sizeof(EvoPhotoFile::FPhotoHead) + Head.CardSize, Bytes) || Bytes.Num() != int32(sizeof(EvoPhotoFile::FPhotoHead) + Head.CardSize)) { return false; }
		return EvoPack::Unpack(TArray<uint8>(Bytes.GetData() + sizeof(EvoPhotoFile::FPhotoHead), Head.CardSize), Out) && Out.Number > 0;
	}

	static FText Say(const EvoStore::FResult& Result)
	{
		return Result.bFull ? LOCTEXT("DiskFull", "The disk is full: the photograph could not be kept.") : LOCTEXT("DiskRefused", "The disk refused the photograph.");
	}
}


UEvoAlbumSubsystem* UEvoAlbumSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* Instance = World ? World->GetGameInstance() : nullptr;
	return Instance ? Instance->GetSubsystem<UEvoAlbumSubsystem>() : nullptr;
}

void UEvoAlbumSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const auto* Saves = Collection.InitializeDependency<UEvoSaveSubsystem>();
	// A scripted run takes its pictures beside its own saves, never among those of the player.
	Folder = UEvoProjectSettings::IsScriptedRun() ? FPaths::GetPath(Saves->GetFolder()) / FPaths::GetCleanFilename(Saves->GetFolder()).Replace(TEXT("Planets"), TEXT("Photos")) : FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Photos"));
	Disk = MakeUnique<UE::Tasks::FPipe>(TEXT("EvoAlbum"));
	Finished = MakeShared<TQueue<TFunction<void()>, EQueueMode::Mpsc>>();
	ClearScriptFolder();
	Reopen();
}

void UEvoAlbumSubsystem::Deinitialize()
{
	Settle();
	Disk.Reset();
	ClearScriptFolder();
	Super::Deinitialize();
}

void UEvoAlbumSubsystem::ClearScriptFolder() const
{
	// Removed whole only for a scripted run, and by its exact name.
	const FString Name = FPaths::GetCleanFilename(Folder);
	if (!UEvoProjectSettings::IsScriptedRun() || !Name.StartsWith(TEXT("EvoScript")) || !Name.EndsWith(TEXT("Photos")) || Name.Len() != 9 + 8 + 6 || FPaths::GetCleanFilename(FPaths::GetPath(Folder)) != TEXT("SaveGames")) { return; }
	IFileManager::Get().DeleteDirectory(*Folder, false, true);
}

void UEvoAlbumSubsystem::Settle()
{
	if (Disk) { Disk->WaitUntilEmpty(); }
	for (auto& Pair : Coming) { Pair.Value.Wait(); }
	TFunction<void()> Next;
	while (Finished && Finished->Dequeue(Next)) { Next(); }
}

void UEvoAlbumSubsystem::Reopen()
{
	Settle();
	Photos.Reset();
	Coming.Reset();
	Loaded.Reset();
	Textures.Reset();
	Greatest = 0;
	// Heads only: a full album is read in a few milliseconds, by another thread.
	Disk->Launch(TEXT("Read the album"), [Folder = Folder, Done = Finished, Self = TWeakObjectPtr<UEvoAlbumSubsystem>(this)]
	{
		TArray<FString> Names;
		IFileManager::Get().FindFiles(Names, *(Folder / TEXT("*.evo")), true, false);
		TArray<FEvoPhotoCard> Read;
		int32 Most = 0;
		for (const FString& Name : Names)
		{
			Most = FMath::Max(Most, FCString::Atoi(*Name));
			FEvoPhotoCard Card;
			// A file that cannot be read stays where it is: nobody is sure it is lost.
			if (EvoPhotoFile::ReadCard(Folder / Name, Card)) { Read.Add(MoveTemp(Card)); }
		}
		Read.Sort([](const FEvoPhotoCard& A, const FEvoPhotoCard& B) { return A.Number > B.Number; });
		Done->Enqueue([Self, Read = MoveTemp(Read), Most]() mutable { if (Self.IsValid()) { Self->Photos = MoveTemp(Read); Self->Greatest = FMath::Max(Self->Greatest, Most); } });
	});
}

TArray<int32> UEvoAlbumSubsystem::FindOf(int64 GameId, int32 Creature) const
{
	TArray<int32> Out;
	for (const FEvoPhotoCard& P : Photos) { if (Creature != INDEX_NONE && P.Creature == Creature && P.GameId == GameId) { Out.Add(P.Number); } }
	return Out;
}

void UEvoAlbumSubsystem::Add(FEvoPhotoCard Card, TArray<FColor>&& Picture, TArray<FColor>&& Postcard, TFunction<void(const FEvoPhotoCard*, const FText&)> Done)
{
	if (IsFull()) { Done(nullptr, FText::Format(LOCTEXT("Full", "The album holds {0} photographs: take some away first."), MaxPhotos)); return; }
	Card.Number = ++Greatest;
	Card.TakenAt = FDateTime::UtcNow();
	const FString Title = FPaths::MakeValidFileName(Card.Title.ToString(), TEXT(' ')).Left(60).TrimStartAndEnd();
	Card.Postcard = FString::Printf(TEXT("%04d %s.jpg"), Card.Number, *Title);
	++Writing;
	Disk->Launch(TEXT("Keep a photograph"), [Card, Picture = MoveTemp(Picture), Postcard = MoveTemp(Postcard), Folder = Folder, Path = PathOf(Card.Number), Queue = Finished, Self = TWeakObjectPtr<UEvoAlbumSubsystem>(this), Done = MoveTemp(Done)]
	{
		constexpr int32 SmallWidth = 480;
		const int32 W = FMath::Min(SmallWidth, Card.Width), H = FMath::Max(1, FMath::RoundToInt(float(Card.Height) * W / FMath::Max(Card.Width, 1)));
		const TArray<uint8> Sheet = EvoPack::Pack(Card), Whole = EvoPhotoFile::Compress(Picture, Card.Width, Card.Height, 90), Front = EvoPhotoFile::Compress(Postcard, Card.Width, Card.Height, 93);
		const TArray<uint8> Small = Picture.Num() == Card.Width * Card.Height ? EvoPhotoFile::Compress(EvoPhotoFile::Shrink(Picture, Card.Width, Card.Height, W, H), W, H, 86) : TArray<uint8>();
		EvoStore::FResult Result;
		if (!Whole.IsEmpty() && !Small.IsEmpty() && !Front.IsEmpty())
		{
			EvoPhotoFile::FPhotoHead Head;
			Head.CardSize = Sheet.Num();
			Head.SmallSize = Small.Num();
			Head.WholeSize = Whole.Num();
			Head.Print = EvoStore::Print(Whole, EvoStore::Print(Small, EvoStore::Print(Sheet)));
			Head.HeadPrint = EvoPhotoFile::PrintOf(Head);
			const TConstArrayView<uint8> Blocks[] = { TConstArrayView<uint8>(reinterpret_cast<const uint8*>(&Head), sizeof(Head)), Sheet, Small, Whole };
			// The postcard first: a photograph of the album always has its own.
			const TConstArrayView<uint8> Single[] = { Front };
			Result = EvoStore::WriteNew(Folder, Folder / Card.Postcard, Single);
			if (Result) { Result = EvoStore::WriteNew(Folder, Path, Blocks); if (!Result) { EvoStore::Remove(Folder, Folder / Card.Postcard); } }
		}
		Queue->Enqueue([Self, Card, Result, Done]
		{
			if (!Self.IsValid()) { return; }
			--Self->Writing;
			if (Result) { Self->Photos.Insert(Card, 0); UE_LOG(LogEvolution, Log, TEXT("Album: photograph %04d kept (%d x %d)"), Card.Number, Card.Width, Card.Height); }
			Done(Result ? &Self->Photos[0] : nullptr, Result ? FText::GetEmpty() : EvoPhotoFile::Say(Result));
		});
	});
}

bool UEvoAlbumSubsystem::Delete(int32 Number)
{
	const FEvoPhotoCard* Found = Find(Number);
	if (!Found) { return false; }
	const FEvoPhotoCard Card = *Found;
	Settle();
	// The card first: without it the postcard is only a picture of the player.
	if (!EvoStore::Remove(Folder, PathOf(Number))) { return false; }
	EvoStore::Remove(Folder, Folder / Card.Postcard);
	Photos.RemoveAll([Number](const FEvoPhotoCard& P) { return P.Number == Number; });
	for (const bool bWhole : { false, true }) { Loaded.Remove(KeyOf(Number, bWhole)); Textures.Remove(KeyOf(Number, bWhole)); Coming.Remove(KeyOf(Number, bWhole)); }
	return true;
}

UTexture2D* UEvoAlbumSubsystem::GetPicture(int32 Number, bool bWhole)
{
	const uint32 Key = KeyOf(Number, bWhole);
	if (FLoaded* There = Loaded.Find(Key)) { There->Asked = FPlatformTime::Seconds(); return There->Texture.Get(); }
	if (Coming.Contains(Key) || !Find(Number)) { return nullptr; }
	Coming.Add(Key, UE::Tasks::Launch(TEXT("Read a photograph"), [Path = PathOf(Number), bWhole]
	{
		TSharedPtr<FPicture> Out = MakeShared<FPicture>();
		TArray<uint8> Bytes;
		EvoPhotoFile::FPhotoHead Head;
		const bool bRead = EvoStore::ReadHead(Path, sizeof(EvoPhotoFile::FPhotoHead), Bytes) && EvoPhotoFile::ReadHead(Bytes, Head) && (bWhole ? EvoStore::Read(Path, Bytes) : EvoStore::ReadHead(Path, sizeof(EvoPhotoFile::FPhotoHead) + Head.CardSize + Head.SmallSize, Bytes));
		const int64 From = int64(sizeof(EvoPhotoFile::FPhotoHead)) + Head.CardSize + (bWhole ? Head.SmallSize : 0), Size = bWhole ? Head.WholeSize : Head.SmallSize;
		FImage Image;
		if (bRead && Bytes.Num() >= From + Size && FImageUtils::DecompressImage(Bytes.GetData() + From, Size, Image))
		{
			Image.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
			Out->Width = Image.SizeX;
			Out->Height = Image.SizeY;
			const TArrayView64<const FColor> Pixels = Image.AsBGRA8();
			Out->Pixels.Append(Pixels.GetData(), int32(Pixels.Num()));
		}
		return Out;
	}));
	return nullptr;
}

void UEvoAlbumSubsystem::Tick(float DeltaTime)
{
	TFunction<void()> Next;
	while (Finished->Dequeue(Next)) { Next(); }
	for (auto It = Coming.CreateIterator(); It; ++It)
	{
		if (!It->Value.IsCompleted()) { continue; }
		const uint32 Key = It->Key;
		const TSharedPtr<FPicture> Read = It->Value.GetResult();
		It.RemoveCurrent();
		FLoaded& There = Loaded.Add(Key);
		There.Asked = FPlatformTime::Seconds();
		UTexture2D* Texture = Read.IsValid() && Read->Width > 0 ? UTexture2D::CreateTransient(Read->Width, Read->Height, PF_B8G8R8A8) : nullptr;
		if (Texture)
		{
			Texture->SRGB = true;
			Texture->Filter = TF_Bilinear;
			Texture->AddressX = Texture->AddressY = TA_Clamp;
			Texture->NeverStream = true;
			void* Data = Texture->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
			FMemory::Memcpy(Data, Read->Pixels.GetData(), Read->Pixels.Num() * sizeof(FColor));
			Texture->GetPlatformData()->Mips[0].BulkData.Unlock();
			Texture->UpdateResource();
			Textures.Add(Key, Texture);
			There.Texture = Texture;
		}
		// One at each frame: a page full of them comes little by little.
		break;
	}
	// Those that nobody looks at any more: a few whole ones, a page or two of small ones.
	int32 Whole = 0;
	for (const auto& Pair : Loaded) { Whole += Pair.Key & 1u; }
	if (Whole > 4 || Loaded.Num() - Whole > 40)
	{
		uint32 Oldest = 0;
		double Asked = DBL_MAX;
		for (const auto& Pair : Loaded) { if (((Pair.Key & 1u) != 0) == (Whole > 4) && Pair.Value.Asked < Asked) { Asked = Pair.Value.Asked; Oldest = Pair.Key; } }
		if (FPlatformTime::Seconds() - Asked > 2.) { Loaded.Remove(Oldest); Textures.Remove(Oldest); }
	}
}

void UEvoAlbumSubsystem::OpenFolder() const
{
	if (UEvoProjectSettings::IsScriptedRun()) { return; }
	IFileManager::Get().MakeDirectory(*Folder, true);
	FPlatformProcess::ExploreFolder(*Folder);
}

#undef LOCTEXT_NAMESPACE
