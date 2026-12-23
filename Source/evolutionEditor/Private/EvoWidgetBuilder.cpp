// Evolution — Widget Blueprints: the order in which their trees are made.

#include "EvoContentBuilder.h"

void FEvoContentBuilder::BuildWidgets()
{
	// The widgets read the style asset and its font; the pieces come first, the HUD and the menus are made of them.
	BuildStyle();
	BuildOutside();
	BuildGlass();
	BuildPages();
	BuildBook();
	BuildMoments();
	BuildHud();
	BuildMenus();
}
