// Evolution — names of the animals.

#include "UI/EvoNames.h"

namespace
{
	uint32 Mix(uint32 X)
	{
		X ^= X >> 16; X *= 0x7feb352dU; X ^= X >> 15; X *= 0x846ca68bU; X ^= X >> 16;
		return X;
	}

	/** Pieces that mean something else, in French or in English: another draw is made. */
	bool IsUnfit(const FString& Name)
	{
		static const TCHAR* Unfit[] = { TEXT("caca"), TEXT("pipi"), TEXT("kaka"), TEXT("zizi"), TEXT("popo"), TEXT("nono"), TEXT("bobo"), TEXT("dodo"), TEXT("pute"), TEXT("puta"), TEXT("cona"), TEXT("cone"), TEXT("coni"), TEXT("cul"), TEXT("sex"),
			TEXT("anus"), TEXT("ano"), TEXT("nazi"), TEXT("negr"), TEXT("nega"), TEXT("niga"), TEXT("nigo"), TEXT("kike"), TEXT("piko"), TEXT("tit"), TEXT("dil"), TEXT("fag"), TEXT("rapo"), TEXT("viol"), TEXT("mori"), TEXT("mora"), TEXT("tue"),
			TEXT("pede"), TEXT("pedo"), TEXT("sida"), TEXT("mito"), TEXT("lolo"), TEXT("nene"), TEXT("bite"), TEXT("bita"), TEXT("kuta"), TEXT("sala"), TEXT("sale"), TEXT("kona"), TEXT("koni"), TEXT("homo"), TEXT("hiti"), TEXT("sima"), TEXT("osama") };
		const FString Low = Name.ToLower();
		for (const TCHAR* Piece : Unfit) { if (Low.Contains(Piece)) { return true; } }
		return false;
	}
}

FText EvoNames::Of(int32 CreatureId)
{
	if (CreatureId < 0) { return FText::GetEmpty(); }
	static const TCHAR* Starts[] = { TEXT("B"), TEXT("D"), TEXT("F"), TEXT("G"), TEXT("H"), TEXT("J"), TEXT("K"), TEXT("L"), TEXT("M"), TEXT("N"), TEXT("P"), TEXT("R"), TEXT("S"), TEXT("T"), TEXT("V"), TEXT("Z"), TEXT("Br"), TEXT("Fl"), TEXT("Tr"), TEXT("Sh") };
	static const TCHAR* Vowels[] = { TEXT("a"), TEXT("e"), TEXT("i"), TEXT("o"), TEXT("u") };
	static const TCHAR* Middles[] = { TEXT("l"), TEXT("m"), TEXT("n"), TEXT("r"), TEXT("v"), TEXT("b"), TEXT("d"), TEXT("k"), TEXT("s"), TEXT("t"), TEXT("lm"), TEXT("rn"), TEXT("rv"), TEXT("ld"), TEXT("nd"), TEXT("sk") };
	static const TCHAR* Ends[] = { TEXT("a"), TEXT("o"), TEXT("i"), TEXT("e"), TEXT("u"), TEXT("a"), TEXT("o"), TEXT("ia"), TEXT("io"), TEXT("an"), TEXT("el"), TEXT("is") };
	FString Name;
	for (uint32 Try = 0; Try < 16; ++Try)
	{
		uint32 Seed = Mix(uint32(CreatureId) * 2654435761U + 0x9E3779B9U * (Try + 1));
		auto Pick = [&Seed](auto& From) { const uint32 Count = UE_ARRAY_COUNT(From), At = Seed % Count; Seed = Mix(Seed + 0x51ED27U); return FString(From[At]); };
		// Some begin with a vowel, most have two syllables, a few three.
		const uint32 Shape = Seed % 10;
		Seed = Mix(Seed);
		Name = Shape < 2 ? Pick(Vowels).ToUpper() : Pick(Starts) + Pick(Vowels);
		Name += Pick(Middles);
		if (Shape == 9 || Shape == 1) { Name += Pick(Vowels) + Pick(Middles).Left(1); }
		Name += Pick(Ends);
		if (!IsUnfit(Name)) { break; }
	}
	return FText::AsCultureInvariant(Name);
}
