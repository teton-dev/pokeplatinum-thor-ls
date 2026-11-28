// BW2's party list in place of Platinum's party menu: Platinum's adapter of the shared bridge (gen5/game/gen5_party.h)
// and of the Gen 5 screens' game contract (gen5/game/gen5_game.h). See include/port/gen5_party.h
#include "port/gen5_party.h"

#include <nitro.h>
#include <stdio.h>
#include <string.h>

#include "constants/heap.h"
#include "constants/moves.h"

#include "applications/party_menu/defs.h"
#include "bag.h"
#include "charcode_convert.h"
#include "field/field_system.h"
#include "field_move_tasks.h"
#include "gen5_party.h"
#include "gen5_screens.h"
#include "gx_layers.h"
#include "item.h"
#include "party.h"
#include "pokemon.h"
#include "port/hm_free.h"
#include "port/sim_config_prj.h"
#include "save_player.h"
#include "savedata.h"
#include "system.h"
#include "trainer_info.h"
#include "unk_02054884.h"

// gen5_battle.c
void Gen5_TextToGen5(const charcode_t *src, int srcLength, unsigned short *dest, int destLength);
void Gen5_PokemonToGen5(Pokemon *mon, Gen5Pokemon *dest);

// --- The Gen 5 screens' game contract (gen5_game.h) ---------------------------------------------

BOOL Gen5Game_ScreensSetting(void)
{
    const SIM_Config_prj_type *config = SIM_Config_prj_GetConfig();
    return config != NULL && config->gen5Screens;
}

BOOL Gen5Game_InfiniteTMsSetting(void)
{
    const SIM_Config_prj_type *config = SIM_Config_prj_GetConfig();
    return config != NULL && config->infiniteTMs;
}

void Gen5Game_Player(Gen5Player *dest)
{
    TrainerInfo *trainerInfo = SaveData_GetTrainerInfo(SaveData_Ptr());
    Gen5_TextToGen5(TrainerInfo_Name(trainerInfo), TRAINER_NAME_LEN + 1, dest->name, 8);
    dest->id = TrainerInfo_ID(trainerInfo);
    dest->gender = TrainerInfo_Gender(trainerInfo);
}

int Gen5Game_PartyCount(struct Party *party)
{
    return Party_GetCurrentCount(party);
}

void Gen5Game_PokemonToGen5(struct Party *party, int slot, Gen5Pokemon *dest)
{
    Gen5_PokemonToGen5(Party_GetPokemonBySlotIndex(party, slot), dest);
}

BOOL Gen5Game_IsMail(unsigned item)
{
    return Item_IsMail(item);
}

BOOL Gen5Game_IsHM(unsigned move)
{
    return move <= 0xFFFF && Item_IsHMMove((u16)move);
}

void Gen5Game_SwapPartySlots(struct Party *party, int slotA, int slotB)
{
    Party_SwapSlots(party, slotA, slotB);
}

static FieldSystem *sFieldSystem; // The party menu's, while the Gen 5 list runs from it

void Gen5Game_SetHeldItem(struct Party *party, int slot, unsigned item)
{
    Pokemon *mon = Party_GetPokemonBySlotIndex(party, slot);
    u32 value = item;
    Pokemon_SetValue(mon, MON_DATA_HELD_ITEM, &value);
    // As Platinum's own give and take do: Arceus's plate sets its type, the Griseous Orb Giratina's form (but in the
    // Distortion World, where Giratina stays Origin Forme)
    Pokemon_SetArceusForm(mon);
    if (sFieldSystem == NULL || sFieldSystem->location->mapHeaderID < MAP_HEADER_DISTORTION_WORLD_1F
        || sFieldSystem->location->mapHeaderID > MAP_HEADER_DISTORTION_WORLD_TURNBACK_CAVE_ROOM) {
        Pokemon_SetGiratinaFormByHeldItem(mon);
    }
}

void Gen5Game_SetHP(struct Party *party, int slot, unsigned hp)
{
    u32 value = hp;
    Pokemon_SetValue(Party_GetPokemonBySlotIndex(party, slot), MON_DATA_HP, &value);
}

BOOL Gen5Game_BagAddItem(struct Bag *bag, unsigned item)
{
    return Bag_TryAddItem(bag, item, 1, HEAP_ID_FIELD2);
}

BOOL Gen5Game_BagRemoveItem(struct Bag *bag, unsigned item)
{
    return Bag_TryRemoveItem(bag, item, 1, HEAP_ID_FIELD2);
}

static void VBlank(void *data)
{
    (void)data;
    Gen5_BattleVBlank();
}

void Gen5Game_SetVBlank(BOOL gen5)
{
    SetVBlankCallback(gen5 ? VBlank : NULL, NULL);
}

void Gen5Game_SetInput(void)
{
    Gen5_SetInput(gSystem.heldKeysRaw, gSystem.touchHeld, gSystem.touchX, gSystem.touchY);
}

void Gen5Game_RestoreDisplay(void)
{
    // BW2's screens put the top screen on the sub engine (GX_DISP_SELECT_SUB_MAIN): back to Platinum's layout, or the
    // app that comes next (the bag) has its screens reversed
    GXLayers_SwapDisplay();
}

// --- The party menu's hook ---------------------------------------------------------------------

static const FieldMoveContext *sMoveContext;

// BW2's field move kinds (enum Gen5FieldMove) as Platinum's; -1: Platinum has none
static const int sPlatinumMove[GEN5_FIELD_MOVE_COUNT] = {
    [GEN5_FIELD_MOVE_CUT] = FIELD_MOVE_CUT,
    [GEN5_FIELD_MOVE_SURF] = FIELD_MOVE_SURF,
    [GEN5_FIELD_MOVE_WATERFALL] = FIELD_MOVE_WATERFALL,
    [GEN5_FIELD_MOVE_STRENGTH] = FIELD_MOVE_STRENGTH,
    [GEN5_FIELD_MOVE_FLY] = FIELD_MOVE_FLY,
    [GEN5_FIELD_MOVE_FLASH] = FIELD_MOVE_FLASH,
    [GEN5_FIELD_MOVE_TELEPORT] = FIELD_MOVE_TELEPORT,
    [GEN5_FIELD_MOVE_DIG] = FIELD_MOVE_DIG,
    [GEN5_FIELD_MOVE_SWEET_SCENT] = FIELD_MOVE_SWEET_SCENT,
    [GEN5_FIELD_MOVE_CHATTER] = FIELD_MOVE_CHATTER,
    [GEN5_FIELD_MOVE_DIVE] = -1,
    [GEN5_FIELD_MOVE_MILK_DRINK] = -1,
    [GEN5_FIELD_MOVE_SOFTBOILED] = -1,
    [GEN5_FIELD_MOVE_ROCK_SMASH] = FIELD_MOVE_ROCK_SMASH,
    [GEN5_FIELD_MOVE_DEFOG] = FIELD_MOVE_DEFOG,
    [GEN5_FIELD_MOVE_ROCK_CLIMB] = FIELD_MOVE_ROCK_CLIMB,
    [GEN5_FIELD_MOVE_WHIRLPOOL] = -1,
    [GEN5_FIELD_MOVE_HEADBUTT] = -1,
};

// Whether the move can be used here: Platinum's own check of it, whose answers (0 yes, 1 not here, 2 badge, 3 partner,
// 4 already surfing) are the ones BW2's list takes
static int HMCheck(int kind)
{
    if (sMoveContext == NULL || kind < 0 || kind >= GEN5_FIELD_MOVE_COUNT || sPlatinumMove[kind] < 0) {
        return 1;
    }
    FieldMoveErrContext check = (FieldMoveErrContext)FieldMove_GetTaskOrError(FIELD_MOVE_ERROR, sPlatinumMove[kind]);
    return check != NULL ? (int)check(sMoveContext) : 1;
}

// Field moves without HMs: the moves nobody knows that a Pokemon does for the party (Fly anywhere, the others where
// they can be used right now), as Platinum's own list does it
static void LendHMFreeMoves(Party *party, Gen5PartyRequest *request)
{
    static const struct {
        u16 move;
        int fieldMove;
    } hmMoves[] = {
        { MOVE_FLY, FIELD_MOVE_FLY }, { MOVE_SURF, FIELD_MOVE_SURF }, { MOVE_CUT, FIELD_MOVE_CUT },
        { MOVE_STRENGTH, FIELD_MOVE_STRENGTH }, { MOVE_ROCK_SMASH, FIELD_MOVE_ROCK_SMASH },
        { MOVE_WATERFALL, FIELD_MOVE_WATERFALL }, { MOVE_ROCK_CLIMB, FIELD_MOVE_ROCK_CLIMB },
        { MOVE_DEFOG, FIELD_MOVE_DEFOG },
    };
    const int count = Party_GetCurrentCount(party);
    int lent[GEN5_PARTY_MAX] = { 0 };
    for (int i = 0; i < (int)NELEMS(hmMoves); i++) {
        if (hmMoves[i].move != MOVE_FLY && (sMoveContext->usableMoves & (1 << hmMoves[i].fieldMove)) == 0) {
            continue;
        }
        if (Party_HasMonWithMove(party, hmMoves[i].move) != PARTY_SLOT_NONE) {
            continue;
        }
        const int slot = HmFree_SubstituteSlot(party, hmMoves[i].move);
        if (slot >= 0 && slot < count && slot < GEN5_PARTY_MAX && lent[slot] < 4) {
            request->hmFree[slot][lent[slot]++] = hmMoves[i].move;
        }
    }
}

BOOL Gen5Party_Begin(ApplicationManager *appMan)
{
    PartyMenu *args = ApplicationManager_Args(appMan);

    // What the Gen 5 list does: the start menu's party, picking a Pokemon, and giving an item from the bag. The other
    // modes (using items and TMs, contests, the Battle Frontier...) stay Platinum's
    if (args->type != PARTY_MENU_TYPE_BASIC) {
        return FALSE;
    }
    Gen5PartyRequest request;
    memset(&request, 0, sizeof(request));
    switch (args->mode) {
    case PARTY_MENU_MODE_FIELD:
        request.mode = GEN5_PARTY_FIELD;
        break;
    case PARTY_MENU_MODE_SELECT_NO_PROMPT:
        request.mode = GEN5_PARTY_SELECT;
        break;
    case PARTY_MENU_MODE_GIVE_ITEM:
        request.mode = GEN5_PARTY_GIVE_ITEM;
        break;
    case PARTY_MENU_MODE_GIVE_ITEM_DONE:
        request.mode = GEN5_PARTY_GIVE_FROM_BAG;
        break;
    default:
        return FALSE;
    }
    request.party = args->party;
    request.bag = args->bag;
    request.cursor = args->selectedMonSlot;
    sFieldSystem = args->fieldSystem;
    request.item = args->usedItemID;
    sMoveContext = request.mode == GEN5_PARTY_FIELD || request.mode == GEN5_PARTY_GIVE_FROM_BAG
        ? args->fieldMoveContext
        : NULL;
    if (sMoveContext != NULL) {
        request.hmCheck = HMCheck;
        if (HmFree_Enabled()) {
            LendHMFreeMoves(args->party, &request);
        }
    }
    return Gen5PartyScreen_Begin(&request);
}

BOOL Gen5Party_Main(ApplicationManager *appMan)
{
    (void)appMan;
    return Gen5PartyScreen_Main();
}

void Gen5Party_Exit(ApplicationManager *appMan)
{
    PartyMenu *args = ApplicationManager_Args(appMan);
    Gen5PartyOutcome outcome;

    Gen5PartyScreen_End(&outcome);
    if (args->mode == PARTY_MENU_MODE_GIVE_ITEM_DONE) {
        // As Platinum's own list goes on as the field list once the item is given
        args->mode = PARTY_MENU_MODE_FIELD;
    }
    args->menuSelectionResult = PARTY_MENU_EXIT_CODE_DONE;
    switch (outcome.result) {
    case GEN5_PARTY_GIVE_ITEM_REQUEST:
        // The start menu opens Platinum's bag for the item, then reopens the party (PARTY_MENU_MODE_GIVE_ITEM_DONE)
        args->menuSelectionResult = PARTY_MENU_EXIT_CODE_GIVE_ITEM;
        args->selectedMonSlot = outcome.picked;
        return;
    case GEN5_PARTY_FIELD_MOVE:
        if (sPlatinumMove[outcome.fieldMove] >= 0) {
            // The start menu then runs the move for the Pokemon (as it does for Platinum's list)
            args->menuSelectionResult = PARTY_MENU_EXIT_CODE_CUT + sPlatinumMove[outcome.fieldMove];
            args->selectedMonSlot = outcome.picked;
            return;
        }
        break;
    default:
        break;
    }
    // The slot, as Platinum's list reports a pick (7: cancelled)
    args->selectedMonSlot = outcome.result == GEN5_PARTY_PICKED ? outcome.picked : 7;
}
