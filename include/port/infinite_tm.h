#ifndef POKEPLATINUM_PORT_INFINITE_TM_H
#define POKEPLATINUM_PORT_INFINITE_TM_H

// Infinite TM uses (Settings > Gameplay): a TM isn't used up when it teaches a move, the shops don't buy TMs
// ("Oh no, I can't buy that.") and the bag doesn't count them. HMs are as they were.

#include <nitro/types.h>

#ifdef __cplusplus
extern "C" {
#endif

// TRUE when the item is a TM (not an HM) and the setting is on, or Gen 5 screens are (gen5/game/gen5_screens.h)
BOOL InfiniteTM_Applies(u16 item);

#ifdef __cplusplus
}
#endif

#endif
