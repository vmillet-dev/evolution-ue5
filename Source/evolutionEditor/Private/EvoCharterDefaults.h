// Evolution — default sheets of the charters, forms and reference paths.

#pragma once

#include "CoreMinimal.h"

class UEvoPartCatalog;
class UEvoFieldSenseCatalog;
class UEvoFormCatalog;
class UEvoPathCatalog;

/**
 * Each catalogue remembers the version of the defaults it received (DefaultsVersion). Upgrading adds the entries of newer
 * versions whose Id is missing and never touches an existing entry: what the owner wrote stays. To ship new sheets, raise
 * the version and add a block guarded by the previous one. Returns true when something changed: a second pass changes nothing.
 */
namespace EvoCharterDefaults
{
	bool Upgrade(UEvoPartCatalog& Catalog);
	bool Upgrade(UEvoFieldSenseCatalog& Catalog);
	bool Upgrade(UEvoFormCatalog& Catalog);
	bool Upgrade(UEvoPathCatalog& Catalog);
}
