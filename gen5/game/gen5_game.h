#ifndef GEN5_GAME_GEN5_GAME_H
#define GEN5_GAME_GEN5_GAME_H

// The game side of the Gen 5 screens, shared by the Gen 4 games (teton-dev fork; docs/thor/dev/gen5-screens.md).
// gen5/game/ is compiled into each game (not into the bw2_-prefixed Gen 5 library): it sees only gen5/api/gen5.h
// and this contract, which each game implements in a thin adapter (Platinum src/port/gen5_party.c, HGSS
// lib/port/gen5_party.c). Party and Bag are each game's own types (both games name them so).

#include <nitro/types.h>

#include "gen5.h"

#ifdef __cplusplus
extern "C" {
#endif

struct Party;
struct Bag;

// Settings (each game keeps its own settings file)
BOOL Gen5Game_ScreensSetting(void); // Settings > Battles > Gen 5 screens
BOOL Gen5Game_InfiniteTMsSetting(void); // Settings > Gameplay > Infinite TM uses, as the player set it

// The game's data, as the Gen 5 code takes it
void Gen5Game_Player(Gen5Player *dest);
int Gen5Game_PartyCount(struct Party *party);
void Gen5Game_PokemonToGen5(struct Party *party, int slot, Gen5Pokemon *dest);
BOOL Gen5Game_IsMail(unsigned item);
BOOL Gen5Game_IsHM(unsigned move); // The game's HMs: moves its Summary won't let be forgotten for a new one

// What the Gen 5 party list changed, applied to the game's own
void Gen5Game_SwapPartySlots(struct Party *party, int slotA, int slotB);
void Gen5Game_SetHeldItem(struct Party *party, int slot, unsigned item);
void Gen5Game_SetHP(struct Party *party, int slot, unsigned hp);
BOOL Gen5Game_BagAddItem(struct Bag *bag, unsigned item); // One of the item; FALSE: no room
BOOL Gen5Game_BagRemoveItem(struct Bag *bag, unsigned item); // One of the item; FALSE: the bag has none

// The frame loop while a Gen 5 screen runs in place of the game's
void Gen5Game_SetVBlank(BOOL gen5); // TRUE: the VBlank runs Gen5_BattleVBlank; FALSE: the game's own again
void Gen5Game_SetInput(void); // Gen5_SetInput with this frame's keys and touch
void Gen5Game_RestoreDisplay(void); // The screens' order as the game had it (BW2's screens put the top on the sub engine)

// Each game's gen5_rom.cpp (port/gen5_rom.h, port_gen5_rom.h: the same API in both)
const char *Gen5Rom_GameName(void);
const char *Gen5Rom_Dir(void);

#ifdef __cplusplus
}
#endif

#endif // GEN5_GAME_GEN5_GAME_H
