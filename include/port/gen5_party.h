#ifndef POKEPLATINUM_PORT_GEN5_PARTY_H
#define POKEPLATINUM_PORT_GEN5_PARTY_H

// Black 2 and White 2's party list in place of Platinum's party menu (Settings > Battles > Gen 5 screens), Platinum's
// adapter of the shared bridge (gen5/game/gen5_party.h; teton-dev fork, docs/thor/dev/gen5-screens.md). Built with
// GEN5_BATTLES.

#include <nitro/types.h>

#include "overlay_manager.h"

BOOL Gen5Party_Begin(ApplicationManager *appMan); // TRUE: the Gen 5 list runs; Main and Exit go to it
BOOL Gen5Party_Main(ApplicationManager *appMan); // TRUE when the list is done
void Gen5Party_Exit(ApplicationManager *appMan);

#endif // POKEPLATINUM_PORT_GEN5_PARTY_H
