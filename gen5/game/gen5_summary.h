#ifndef GEN5_GAME_GEN5_SUMMARY_H
#define GEN5_GAME_GEN5_SUMMARY_H

// Black 2 and White 2's Summary in place of the Gen 4 game's own (Settings > Battles > Gen 5 screens), the part both
// games share: it runs the screen on the Pokémon the game hands it and says how it ended. Each game's Summary hook
// (Platinum src/port/gen5_summary.c, HGSS lib/port/gen5_summary.c) decides which of its requests BW2's screen can do,
// converts the Pokémon (a party, a single Pokémon, a box Pokémon: each game's own types) and turns the outcome into its
// own arguments. The Summary BW2's party list opens is the list's own (gen5_party.h), not this.

#include "gen5_game.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Gen5SummaryRequest {
    Gen5Pokemon mons[GEN5_PARTY_MAX]; // Converted by the game
    int count; // 1 to GEN5_PARTY_MAX
    int index; // The Pokémon shown first
    BOOL forgetMove; // Choose a move to forget for `move` (else just look)
    unsigned move;
} Gen5SummaryRequest;

typedef struct Gen5SummaryOutcome {
    enum Gen5SummaryResult result;
    int index; // The Pokémon shown last
    int forgetSlot; // GEN5_SUMMARY_FORGET: the move slot (0 to 3) chosen to forget; else -1
} Gen5SummaryOutcome;

// TRUE: BW2's Summary runs (the frames go to Gen5SummaryScreen_Main until it returns TRUE, then Gen5SummaryScreen_End).
// FALSE: the game's own Summary should run (the screens are off, no ROM, a request BW2's can't do, or it couldn't start).
// A move-forgetting request is refused when a Pokémon knows one of the game's HMs that BW2 doesn't count as one
// (Platinum's and HGSS's Rock Smash, Rock Climb...): BW2's screen would let it be forgotten
BOOL Gen5SummaryScreen_Begin(const Gen5SummaryRequest *request);
BOOL Gen5SummaryScreen_IsActive(void);
BOOL Gen5SummaryScreen_Main(void); // TRUE when the screen is done
// Gives the screens back to the game's layout and says how it ended
void Gen5SummaryScreen_End(Gen5SummaryOutcome *outcome);

#ifdef __cplusplus
}
#endif

#endif // GEN5_GAME_GEN5_SUMMARY_H
