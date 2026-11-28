// BW2's Summary for the Gen 4 games: the shared bridge. See gen5_summary.h
#include "gen5_summary.h"

#include <stdio.h>
#include <string.h>

#include "gen5_screens.h"

static Gen5Summary sSummary;
static BOOL sActive;

BOOL Gen5SummaryScreen_IsActive(void)
{
    return sActive;
}

// A move the game won't let be forgotten (its HMs) that BW2's screen would
static BOOL KnowsHMOnlyGameRefuses(const Gen5SummaryRequest *request)
{
    for (int i = 0; i < request->count; i++) {
        for (int slot = 0; slot < 4; slot++) {
            const unsigned move = request->mons[i].moves[slot];
            if (move != 0 && Gen5Game_IsHM(move) && !Gen5_MoveIsHM(move)) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

BOOL Gen5SummaryScreen_Begin(const Gen5SummaryRequest *request)
{
    if (sActive || !Gen5Screens_On() || request->count < 1 || request->count > GEN5_PARTY_MAX) {
        return FALSE;
    }
    if (request->forgetMove && request->move != 0 && KnowsHMOnlyGameRefuses(request)) {
        printf("Gen 5: the Pokemon knows an HM only the game refuses to forget: the game's own summary\n");
        return FALSE;
    }

    memset(&sSummary, 0, sizeof(sSummary));
    Gen5Game_Player(&sSummary.player);
    memcpy(sSummary.party, request->mons, sizeof(request->mons[0]) * request->count);
    sSummary.partyCount = request->count;
    sSummary.index = request->index >= 0 && request->index < request->count ? request->index : 0;
    if (request->forgetMove) {
        sSummary.mode = GEN5_SUMMARY_FORGET_MOVE;
        sSummary.move = request->move;
    }
    if (!Gen5_SummaryBegin(&sSummary, Gen5Rom_Dir())) {
        printf("Gen 5: the summary screen couldn't start\n");
        return FALSE;
    }
    Gen5Game_SetVBlank(TRUE);
    // BW2's Summary shadows are off for now: the polygon ID rule hides them, and without it their overlapping quads
    // stack into a black blob (Platinum's docs/thor/dev/plan.md, "Later")
    sActive = TRUE;
    return TRUE;
}

BOOL Gen5SummaryScreen_Main(void)
{
    Gen5Game_SetInput();
    Gen5_SetWidescreen(1.0f);
    return !Gen5_BattleFrame();
}

void Gen5SummaryScreen_End(Gen5SummaryOutcome *outcome)
{
    Gen5Game_SetVBlank(FALSE);
    outcome->result = Gen5_SummaryEnd(&sSummary);
    sActive = FALSE;
    // BW2's Summary puts the top screen on the sub engine; give the screens back to the game's own layout, or the app
    // that opened it (the bag after a TM, the PC) comes back with its screens reversed
    Gen5Game_RestoreDisplay();
    outcome->index = outcome->result == GEN5_SUMMARY_FAILED ? -1 : sSummary.index;
    // Only a FORGET result names a slot: BW2 leaves `slot` 0 on BACK, which read as "forget the first move"
    outcome->forgetSlot = outcome->result == GEN5_SUMMARY_FORGET && sSummary.slot >= 0 && sSummary.slot < 4
        ? sSummary.slot
        : -1;
}
