// Evolution — a body without its animal.

#include "Creatures/EvoForm.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"

uint32 FEvoForm::GetKey() const
{
	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes);
	FObjectAndNameAsStringProxyArchive Archive(Writer, false);
	int32 Kind = Archetype;
	Archive << Kind;
	FEvoGenome::StaticStruct()->SerializeItem(Archive, const_cast<FEvoGenome*>(&Genome), nullptr);
	return FCrc::MemCrc32(Bytes.GetData(), Bytes.Num());
}
