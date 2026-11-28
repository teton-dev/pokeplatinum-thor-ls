// BW2's party list for the Gen 4 games: the shared bridge. See gen5_party.h
#include "gen5_party.h"

#include <stdio.h>
#include <string.h>

#include "gen5_screens.h"

static Gen5Party sParty;
static struct Party *sGameParty;
static struct Bag *sGameBag;
static BOOL sActive;

BOOL Gen5PartyScreen_IsActive(void)
{
    return sActive;
}

BOOL Gen5PartyScreen_Begin(const Gen5PartyRequest *request)
{
    if (sActive || !Gen5Screens_On()) {
        return FALSE;
    }
    const int count = Gen5Game_PartyCount(request->party);
    if (count < 1 || count > GEN5_PARTY_MAX) {
        return FALSE;
    }
    const BOOL giving = request->mode == GEN5_PARTY_GIVE_ITEM || request->mode == GEN5_PARTY_GIVE_FROM_BAG;
    if (giving && (request->item == 0 || Gen5Game_IsMail(request->item))) {
        return FALSE;
    }

    memset(&sParty, 0, sizeof(sParty));
    sParty.partyCount = count;
    for (int i = 0; i < count; i++) {
        Gen5Game_PokemonToGen5(request->party, i, &sParty.party[i]);
        // Mail is the game's: its message is in the Pokémon, which BW2's list would drop on taking it
        if (Gen5Game_IsMail(sParty.party[i].heldItem)) {
            printf("Gen 5: the party list leaves a party with mail to the game's own menu\n");
            return FALSE;
        }
    }
    Gen5Game_Player(&sParty.player);
    sParty.mode = request->mode;
    sParty.cursor = request->cursor >= 0 && request->cursor < count ? request->cursor : 0;
    sParty.item = giving ? request->item : 0;
    sParty.hmCheck = request->mode == GEN5_PARTY_FIELD || request->mode == GEN5_PARTY_GIVE_FROM_BAG
        ? request->hmCheck
        : NULL;
    memcpy(sParty.hmFree, request->hmFree, sizeof(sParty.hmFree));

    if (!Gen5_PartyBegin(&sParty, Gen5Rom_Dir())) {
        printf("Gen 5: the party list couldn't start\n");
        return FALSE;
    }
    sGameParty = request->party;
    sGameBag = request->bag;
    Gen5Game_SetVBlank(TRUE);
    sActive = TRUE;
    return TRUE;
}

BOOL Gen5PartyScreen_Main(void)
{
    Gen5Game_SetInput();
    Gen5_SetWidescreen(1.0f);
    return !Gen5_BattleFrame();
}

// The held items as the list left them, moved through the game's bag: every item a Pokémon no longer holds goes into
// the bag first, then every item it holds now comes out of it (so an item moved between two Pokémon, or swapped for
// the one given, passes through the bag). A change the bag can't take back (no room) is undone
static void ApplyHeldItems(void)
{
    BOOL undone[GEN5_PARTY_MAX] = { FALSE };
    for (int i = 0; i < sParty.partyCount; i++) {
        const unsigned before = sParty.party[i].heldItem;
        if (sParty.heldAfter[i] != before && before != 0 && !Gen5Game_BagAddItem(sGameBag, before)) {
            printf("Gen 5: no room in the bag for item %u: Pokemon %d keeps it\n", before, i);
            undone[i] = TRUE;
        }
    }
    for (int i = 0; i < sParty.partyCount; i++) {
        const unsigned before = sParty.party[i].heldItem;
        const unsigned after = sParty.heldAfter[i];
        if (after == before || undone[i]) {
            continue;
        }
        if (after != 0 && !Gen5Game_BagRemoveItem(sGameBag, after)) {
            // Not in the bag (the list can't give what it wasn't handed): as it was
            printf("Gen 5: item %u isn't in the bag: Pokemon %d keeps item %u\n", after, i, before);
            if (before != 0) {
                Gen5Game_BagRemoveItem(sGameBag, before);
            }
            continue;
        }
        Gen5Game_SetHeldItem(sGameParty, i, after);
    }
}

// The party's new order: the game's party permuted into it with swaps (order is a permutation, gen5.h)
static void ApplyOrder(void)
{
    int current[GEN5_PARTY_MAX];
    for (int i = 0; i < sParty.partyCount; i++) {
        current[i] = i;
    }
    for (int i = 0; i < sParty.partyCount; i++) {
        int from = i;
        while (from < sParty.partyCount && current[from] != sParty.order[i]) {
            from++;
        }
        if (from >= sParty.partyCount) {
            return; // Not a permutation: Gen5_PartyEnd makes one, so this isn't reached
        }
        if (from != i) {
            Gen5Game_SwapPartySlots(sGameParty, i, from);
            const int moved = current[i];
            current[i] = current[from];
            current[from] = moved;
        }
    }
}

void Gen5PartyScreen_End(Gen5PartyOutcome *outcome)
{
    Gen5Game_SetVBlank(FALSE);
    outcome->result = Gen5_PartyEnd(&sParty);
    outcome->picked = sParty.picked;
    outcome->fieldMove = sParty.fieldMove;
    sActive = FALSE;
    Gen5Game_RestoreDisplay();
    if (outcome->result == GEN5_PARTY_FAILED) {
        return;
    }
    // By the Pokémon's original slots first, then the order
    ApplyHeldItems();
    for (int i = 0; i < sParty.partyCount; i++) {
        if (sParty.hpAfter[i] != sParty.party[i].hp) {
            Gen5Game_SetHP(sGameParty, i, sParty.hpAfter[i]);
        }
    }
    ApplyOrder();
    sGameParty = NULL;
    sGameBag = NULL;
}
