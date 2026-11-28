// The Pokemon summary screen in BW2's own: Platinum's adapter of the shared bridge (gen5/game/gen5_summary.h). See
// include/port/gen5_summary.h
#include "port/gen5_summary.h"

#include <nitro.h>
#include <string.h>

#include "constants/moves.h"

#include "applications/pokemon_summary_screen/main.h"

#include "gen5.h"
#include "gen5_summary.h"
#include "party.h"
#include "pokemon.h"

// gen5_battle.c
void Gen5_PokemonToGen5(Pokemon *mon, Gen5Pokemon *dest);

BOOL Gen5Summary_IsActive(void)
{
    return Gen5SummaryScreen_IsActive();
}

BOOL Gen5Summary_Begin(ApplicationManager *appMan)
{
    PokemonSummary *args = ApplicationManager_Args(appMan);
    Gen5SummaryRequest request;

    // What BW2's screen can do for now: a Pokemon or a party, to look at or to choose a move to forget. The Poffin,
    // contest condition and box Pokemon cases stay Platinum's
    if ((args->mode != SUMMARY_MODE_NORMAL && args->mode != SUMMARY_MODE_SELECT_MOVE)
        || (args->dataType != SUMMARY_DATA_PARTY_MON && args->dataType != SUMMARY_DATA_MON)) {
        return FALSE;
    }

    memset(&request, 0, sizeof(request));
    if (args->dataType == SUMMARY_DATA_MON) {
        Gen5_PokemonToGen5(args->monData, &request.mons[0]);
        request.count = 1;
    } else if (args->monMax == 1) {
        // One Pokemon of the party (the move reminder's, the tutor's): its slot comes back as it went
        Gen5_PokemonToGen5(Party_GetPokemonBySlotIndex(args->monData, args->monIndex), &request.mons[0]);
        request.count = 1;
    } else {
        request.count = Party_GetCurrentCount(args->monData);
        if (request.count > GEN5_PARTY_MAX) {
            request.count = GEN5_PARTY_MAX;
        }
        for (int i = 0; i < request.count; i++) {
            Gen5_PokemonToGen5(Party_GetPokemonBySlotIndex(args->monData, i), &request.mons[i]);
        }
        request.index = args->monIndex;
    }
    if (args->mode == SUMMARY_MODE_SELECT_MOVE) {
        request.forgetMove = TRUE;
        request.move = args->move;
    }
    return Gen5SummaryScreen_Begin(&request);
}

BOOL Gen5Summary_Main(ApplicationManager *appMan)
{
    (void)appMan;
    return Gen5SummaryScreen_Main();
}

void Gen5Summary_Exit(ApplicationManager *appMan)
{
    PokemonSummary *args = ApplicationManager_Args(appMan);
    Gen5SummaryOutcome outcome;

    Gen5SummaryScreen_End(&outcome);
    if (outcome.result == GEN5_SUMMARY_FAILED) {
        return;
    }
    // The Pokemon shown last, as the party menu's cursor goes back to it (a one-Pokemon summary keeps its slot)
    if (args->dataType == SUMMARY_DATA_PARTY_MON && args->monMax != 1) {
        args->monIndex = outcome.index;
    }
    if (args->mode == SUMMARY_MODE_SELECT_MOVE) {
        // As Platinum's own screen: the slot, or LEARNED_MOVES_MAX for none
        args->selectedMoveSlot = outcome.forgetSlot >= 0 ? outcome.forgetSlot : LEARNED_MOVES_MAX;
        args->returnMode = outcome.forgetSlot >= 0 ? SUMMARY_RETURN_SELECT : SUMMARY_RETURN_CANCEL;
    }
}
