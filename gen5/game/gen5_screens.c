// Settings > Battles > Gen 5 screens: the rules both Gen 4 games follow. See gen5_screens.h
#include "gen5_screens.h"

#include <stddef.h>

#include "gen5_game.h"
#include "gen5_party.h"
#include "gen5_summary.h"

BOOL Gen5Screens_On(void)
{
    return Gen5Game_ScreensSetting() && Gen5Rom_GameName() != NULL;
}

BOOL Gen5Screens_InfiniteTMs(void)
{
    return Gen5Game_InfiniteTMsSetting() || Gen5Screens_On();
}

BOOL Gen5Screens_PartyWide(Gen5ScreensWide *wide)
{
    if (!Gen5PartyScreen_IsActive() && !Gen5SummaryScreen_IsActive()) {
        return FALSE;
    }
    // The same layers for the party list and BW2's Summary (inside the list, or opened by the game's own entries).
    // The top screen's grid backdrop (BG3) scrolls a pixel every few frames, so its edge columns change and continued
    // sides would flicker (as BW2's Summary did): it is drawn across the sides from its tilemap, which repeats. The
    // other layers' edges continue; the plates, text and Pokémon stay in the 4:3 middle
    wide->wideBgs = 1 << 3;
    wide->edgeBgs = (1 << 0) | (1 << 1) | (1 << 2);
    wide->edgeMirrorBgs = 0;
    wide->scale3D = TRUE;
    return TRUE;
}
