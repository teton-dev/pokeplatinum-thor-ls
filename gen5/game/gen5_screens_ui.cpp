// The settings pages' parts of Settings > Battles > Gen 5 screens, shared by both games. See gen5_screens.h
#include <simulator/sim_ui.hpp>

#include "gen5_game.h"
#include "gen5_screens.h"

using namespace SIM::UI;

namespace {

// Gen 5 screens was asked to turn on: its warning shows in place of the toggle until answered
bool sWarning = false;

} // namespace

void Gen5Screens_DrawToggle(BOOL *setting, void (*save)(void))
{
    const bool romReady = Gen5Rom_GameName() != nullptr;
    if (sWarning && romReady && !*setting) {
        Panel("Gen 5 screens: TMs become infinite",
            "Black 2 and White 2 never use up a TM, so Gen 5 screens make TMs infinite too. Your own setting returns "
            "when they're off.");
        const int pressed = ButtonPair("Turn it on", "Cancel", true);
        if (pressed == 1) {
            *setting = TRUE;
            save();
        }
        if (pressed != 0) {
            sWarning = false;
        }
        return;
    }
    sWarning = false;
    bool on = *setting != FALSE;
    NextInfo("The party screen and the Summary it opens, in Black 2 and White 2's design (centred on widescreen). "
        "Giving an item opens your bag and comes back.\n\nMail, using items on a Pokemon and the PC keep the game's "
        "own screens, and you can't rename from the new ones.");
    if (Toggle("Gen 5 screens", "BW2's party and summary screens; TMs become infinite. Needs the ROM below. "
            "Experimental.", &on, romReady)) {
        if (on) {
            sWarning = true; // Not on yet: the warning asks first
        } else {
            *setting = FALSE;
            save();
        }
    }
}

void Gen5Screens_DrawInfiniteTMToggle(BOOL *infiniteTMs, void (*save)(void))
{
    if (Gen5Screens_On()) {
        bool on = true;
        Toggle("Infinite TM uses", "Held on by Gen 5 screens (Settings > Battles).", &on, false);
        return;
    }
    bool on = *infiniteTMs != FALSE;
    if (Toggle("Infinite TM uses", "TMs aren't used up. Shops won't buy them; the bag hides their count.", &on)) {
        *infiniteTMs = on ? TRUE : FALSE;
        save();
    }
}
