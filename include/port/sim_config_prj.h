#ifndef SIM_CONFIG_PRJ_H
#define SIM_CONFIG_PRJ_H

#include <nitro/types.h>

#include "port/gear_data.h" // GearDiscovery

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    BOOL enable60fps; // When true, unlock the framerate to 60fps
    BOOL enable60fpsSpeedFix; // When enabled, fixes things in the game that run at double speed due to being at 60fps
    BOOL enable60fpsEverywhere; // 60 Hz logic everywhere, not only on the overworld (see port/frame_rate.h)
    BOOL drawEveryFrame; // draw the in-between DS frames of 30 Hz scenes too (see port/frame_rate.h)
    BOOL instantText; // see port/speed_up.h
    BOOL instantBars;
    BOOL pokemonNamesNormalCase; // PokemonNamesNormalCase: port-common's port/text_case.h (off by default)
    BOOL hmFree; // field moves without HMs: see port/hm_free.h
    BOOL hmNoBadges; // field moves without their badges: see port/hm_free.h
    int levelCap; // LevelCap: PortLevelCap (port/training_rules.h): no battle EXP past the next boss's level
    BOOL lessGrinding; // LessGrinding: twice the battle EXP (port/training_rules.h)
    BOOL repelPrompt;  // "Use another Repel?" (port/repel_prompt.h)
    BOOL expShareAll;  // the whole party gets EXP, Gen 6 style (port/cheats.h)
    int cameraTilt; // Overworld camera: 0 standard, 1 slightly lower, 2 lower (port/camera_tilt.h)
    BOOL infiniteTMs; // TMs aren't used up or sold (port/infinite_tm.h)
    BOOL followerPokemon; // the party's first Pokemon walks behind the player (port/follower.h)
    BOOL gen5Screens; // the party screen and the Pokemon summary in Black 2 and White 2's own (gen5/game/gen5_screens.h); implies infiniteTMs
    BOOL gen5Battles; // wild battles in Black 2 and White 2's engine, with their ROM imported (port/gen5_battle.h)
    int clockOffsetMinutes; // the game's clock runs this far ahead of the device's (SIM_SetClockOffset)
    BOOL nuzlocke;          // Nuzlocke helper (port/nuzlocke.h)
    BOOL nuzlockeDupes;     // dupes clause
    BOOL nuzlockeShiny;     // shiny clause
    BOOL nuzlockeToPC;      // fainted Pokemon go to the PC after the battle
	BOOL enableAsserts; //Should asserts cause a communication error?
    BOOL breakDebuggerOnGfAssert; // When true, break the debugger when a GF_ASSERT fails

	// Cheats section
	BOOL walkThroughWalls; // When enabled, allows the player to walk through walls
    BOOL disableRandomEncounters; // When enabled, all random encounters are turned off
    BOOL runFromTrainerBattles; // When enabled, allows running away from trainer battles
    int shinyOdds;      // wild Pokemon and eggs shiny 1 in this many (0: the game's odds); port/cheats.h
    int expPercent;     // EXP from battles, percent (100: normal)
    BOOL alwaysCatch;   // every Poke Ball catches
    BOOL infinitePP;    // the player's moves don't use PP
    BOOL alwaysEscape;  // running from wild Pokemon always works
    BOOL fastEggs;      // eggs hatch after a few steps
    BOOL anyTM;         // any Pokemon can learn any TM or HM

    // Saves section
    int saveSlot; // Save slot in use, 1-based (slot 1 is the original save.bin)
    BOOL autosave; // Save automatically while exploring, when it is safe to
    int autosaveMinutes; // How often autosave runs
    BOOL autosaveOnExit; // Also save when the app is closed or sent to the background

    // Gear section (companion UI on the lower display)
    BOOL gearEnabled;
    int gearDiscovery; // GEAR_DISCOVERY_*: how much the Gear reveals
    BOOL gearBattleControls; // in battles the Gear takes the whole lower screen and has the battle menu

    // GBA slot section (port/gba_slot.h)
    int gbaSlotGame; // GBA_SLOT_*: the GBA game in the DS's GBA slot
} SIM_Config_prj_type;

void SIM_Config_prj_LoadDefaults(SIM_Config_prj_type * aConfig);
BOOL SIM_Config_prj_LoadConfigFile(SIM_Config_prj_type * aConfig);
void SIM_Config_prj_SaveConfigFile(SIM_Config_prj_type * aConfig);
void SIM_Config_prj_init();
SIM_Config_prj_type * SIM_Config_prj_GetConfig();

#ifdef __cplusplus
}
#endif

#endif