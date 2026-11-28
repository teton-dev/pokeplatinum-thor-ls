#ifndef GEN5_GAME_GEN5_SCREENS_H
#define GEN5_GAME_GEN5_SCREENS_H

// Settings > Battles > Gen 5 screens, for both Gen 4 games: Black 2 and White 2's party screen (and Summary) in place
// of the game's (gen5_party.h). BW2 never uses up a TM, so with it on TMs are infinite (Infinite TM uses is implied).

#include <nitro/types.h>

#ifdef __cplusplus
extern "C" {
#endif

// The setting is on and a BW2 ROM is imported: the Gen 5 screens run. The one rule for everything that depends on it
BOOL Gen5Screens_On(void);
// TMs are not used up: Infinite TM uses, or implied by the Gen 5 screens
BOOL Gen5Screens_InfiniteTMs(void);

// Widescreen: the layers of a Gen 5 screen while one is shown (each game's widescreen.c hands them to libntr).
// BW2's screens draw their top screen on the sub engine (libntr_wide_subtop.patch)
typedef struct Gen5ScreensWide {
    u8 wideBgs; // Drawn across the sides from their tilemap (the scrolling grid backdrop, which repeats seamlessly)
    u8 edgeBgs; // Their edge columns continued
    u8 edgeMirrorBgs; // Their edge mirrored
    BOOL scale3D; // Its 3D sprites (the Pokémon) kept in the 4:3 middle
} Gen5ScreensWide;

// TRUE and the layers while the Gen 5 party screen runs (or the Summary inside it), or BW2's Summary opened by the
// game's own entries (gen5_summary.h)
BOOL Gen5Screens_PartyWide(Gen5ScreensWide *wide);

#ifdef __cplusplus
}

// The settings pages' parts, drawn with libntr's SIM::UI (both the ImGui page and the recorded native one)
// The "Gen 5 screens" toggle; turning it on first shows what it means for TMs, with Turn on / Cancel
void Gen5Screens_DrawToggle(BOOL *setting, void (*save)(void));
// The "Infinite TM uses" toggle: shown on and greyed out while the Gen 5 screens imply it (the player's own value is
// kept for when they are off)
void Gen5Screens_DrawInfiniteTMToggle(BOOL *infiniteTMs, void (*save)(void));
#endif

#endif // GEN5_GAME_GEN5_SCREENS_H
