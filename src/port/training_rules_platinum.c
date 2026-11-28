// Platinum's side of the training rules (port/training_rules_game.h; port-common's port/training_rules.h holds the
// decisions and docs/thor/dev/training-rules.md the design). Game thread.
#include "port/training_rules_game.h"

#include <nitro.h>
#include <stdio.h>

#include "constants/pokemon.h"

#include "field/field_system.h"
#include "generated/trainer_classes.h"
#include "item.h"
#include "party.h"
#include "pc_boxes.h"
#include "pokemon.h"
#include "port/debug_field.h"
#include "port/nuzlocke_mode.h"
#include "port/nuzlocke_mode_game.h"
#include "port/sim_config_prj.h"
#include "port/training_rules.h"
#include "savedata.h"
#include "savedata/save_table.h"

int Gear_LevelCap(void);
int Gear_LevelCapLow(void);

// --- EXP and the level cap ------------------------------------------------------------------------------------------

int TrainingRules_LevelCap(void)
{
    const SIM_Config_prj_type *config = SIM_Config_prj_GetConfig();
    const int setting = config != NULL ? config->levelCap : PORT_LEVEL_CAP_OFF;
    // The boss table is read only for the cap that is on
    const int highest = setting == PORT_LEVEL_CAP_STANDARD ? Gear_LevelCap() : 0;
    const int lowest = setting == PORT_LEVEL_CAP_HARD ? Gear_LevelCapLow() : 0;
    return PortTraining_LevelCap(setting, highest, lowest, NuzlockeMode_LevelCap());
}

u32 TrainingRules_ScaleExp(Pokemon *mon, u32 exp)
{
    const SIM_Config_prj_type *config = SIM_Config_prj_GetConfig();
    const u32 scaled = PortTraining_ScaleExp(config != NULL && config->lessGrinding, exp);
    if (scaled == exp) {
        return exp;
    }
    const u32 current = Pokemon_GetValue(mon, MON_DATA_EXPERIENCE, NULL);
    const u32 maxExp = Pokemon_GetSpeciesBaseExpAt(Pokemon_GetValue(mon, MON_DATA_SPECIES, NULL), MAX_POKEMON_LEVEL);
    if (current >= maxExp) {
        return exp;
    }
    return scaled < maxExp - current ? scaled : maxExp - current;
}

u32 TrainingRules_CapExp(Pokemon *mon, u32 exp)
{
    if (exp == 0) {
        return exp;
    }
    const int cap = TrainingRules_LevelCap();
    if (cap <= 0) {
        return exp;
    }
    const u32 current = Pokemon_GetValue(mon, MON_DATA_EXPERIENCE, NULL);
    const u32 capExp = Pokemon_GetSpeciesBaseExpAt(Pokemon_GetValue(mon, MON_DATA_SPECIES, NULL), cap);
    if (current >= capExp) {
        return 0;
    }
    return exp < capExp - current ? exp : capExp - current;
}

// --- IVs and EVs ----------------------------------------------------------------------------------------------------

static BOOL sBuildingTrainerParty;

static int OwnerOfClass(int trainerClass)
{
    switch (trainerClass) {
    case TRAINER_CLASS_RIVAL:
        return PORT_IV_OWNER_RIVAL;
    case TRAINER_CLASS_LEADER_ROARK:
    case TRAINER_CLASS_LEADER_GARDENIA:
    case TRAINER_CLASS_LEADER_FANTINA:
    case TRAINER_CLASS_LEADER_MAYLENE:
    case TRAINER_CLASS_LEADER_WAKE:
    case TRAINER_CLASS_LEADER_BYRON:
    case TRAINER_CLASS_LEADER_CANDICE:
    case TRAINER_CLASS_LEADER_VOLKNER:
        return PORT_IV_OWNER_GYM_LEADER;
    case TRAINER_CLASS_ELITE_FOUR_AARON:
    case TRAINER_CLASS_ELITE_FOUR_BERTHA:
    case TRAINER_CLASS_ELITE_FOUR_FLINT:
    case TRAINER_CLASS_ELITE_FOUR_LUCIAN:
        return PORT_IV_OWNER_ELITE_FOUR;
    case TRAINER_CLASS_CHAMPION_CYNTHIA:
        return PORT_IV_OWNER_CHAMPION;
    default:
        return PORT_IV_OWNER_TRAINER;
    }
}

// The six IVs and, with No EVs, the six EVs of a Pokemon, as an owner's under the rules. TRUE if anything changed
static BOOL ApplyToBoxMon(BoxPokemon *boxMon, int owner)
{
    if (!BoxPokemon_GetValue(boxMon, MON_DATA_SPECIES_EXISTS, NULL)) {
        return FALSE;
    }
    const int ivMode = TrainingRules_IVMode();
    const BOOL noEVs = TrainingRules_NoEVs();
    BOOL changed = FALSE;
    const BOOL reencrypt = BoxPokemon_EnterDecryptionContext(boxMon);
    for (int i = 0; i < STAT_MAX; i++) {
        const int iv = (int)BoxPokemon_GetValue(boxMon, MON_DATA_HP_IV + i, NULL);
        const u8 wanted = (u8)PortTraining_IV(ivMode, owner, iv);
        if (wanted != iv) {
            BoxPokemon_SetValue(boxMon, MON_DATA_HP_IV + i, &wanted);
            changed = TRUE;
        }
        if (noEVs && BoxPokemon_GetValue(boxMon, MON_DATA_HP_EV + i, NULL) != 0) {
            const u8 zero = 0;
            BoxPokemon_SetValue(boxMon, MON_DATA_HP_EV + i, &zero);
            changed = TRUE;
        }
    }
    BoxPokemon_ExitDecryptionContext(boxMon, reencrypt);
    return changed;
}

// Its stats again after new IVs or EVs. Platinum's recalculation adds the change in max HP to the current HP, which
// goes to 0 or below when the max drops further than the HP left (the game never lowers a max otherwise): a living
// Pokemon keeps its HP, at most the new max (as HGSS's recalculation does), and never faints from this
static void RecalcStats(Pokemon *mon)
{
    const u32 hpBefore = Pokemon_GetValue(mon, MON_DATA_HP, NULL);
    const u32 maxBefore = Pokemon_GetValue(mon, MON_DATA_MAX_HP, NULL);
    Pokemon_CalcLevelAndStats(mon);
    const u32 maxAfter = Pokemon_GetValue(mon, MON_DATA_MAX_HP, NULL);
    if (hpBefore != 0 && maxAfter < maxBefore) {
        u32 hp = hpBefore < maxAfter ? hpBefore : maxAfter;
        hp = hp != 0 ? hp : 1;
        Pokemon_SetValue(mon, MON_DATA_HP, &hp);
    }
}

static int ApplyToParty(Party *party, int owner)
{
    int changed = 0;
    for (int i = 0; i < Party_GetCurrentCount(party); i++) {
        Pokemon *mon = Party_GetPokemonBySlotIndex(party, i);
        if (ApplyToBoxMon(Pokemon_GetBoxPokemon(mon), owner)) {
            RecalcStats(mon);
            changed++;
        }
    }
    return changed;
}

void TrainingRules_OnMonCreated(BoxPokemon *boxMon)
{
    if (!sBuildingTrainerParty && TrainingRules_IVMode() != PORT_IV_MODE_OFF) {
        ApplyToBoxMon(boxMon, PORT_IV_OWNER_PLAYER);
    }
}

void TrainingRules_BeginTrainerParty(void)
{
    sBuildingTrainerParty = TRUE;
}

void TrainingRules_ApplyToTrainerParty(Party *party, int trainerClass)
{
    sBuildingTrainerParty = FALSE;
    if (!TrainingRules_LocksIVsEVs()) {
        return;
    }
    const int owner = OwnerOfClass(trainerClass);
    ApplyToParty(party, owner);
    if (Party_GetCurrentCount(party) > 0) {
        Pokemon *mon = Party_GetPokemonBySlotIndex(party, 0);
        printf("Training rules: trainer class %d (owner %d), its first Pokemon's IVs %u/%u/%u/%u/%u/%u, EVs %u\n",
            trainerClass, owner, (unsigned)Pokemon_GetValue(mon, MON_DATA_HP_IV, NULL), (unsigned)Pokemon_GetValue(mon, MON_DATA_HP_IV + 1, NULL),
            (unsigned)Pokemon_GetValue(mon, MON_DATA_HP_IV + 2, NULL), (unsigned)Pokemon_GetValue(mon, MON_DATA_HP_IV + 3, NULL),
            (unsigned)Pokemon_GetValue(mon, MON_DATA_HP_IV + 4, NULL), (unsigned)Pokemon_GetValue(mon, MON_DATA_HP_IV + 5, NULL),
            (unsigned)(Pokemon_GetValue(mon, MON_DATA_HP_EV, NULL) + Pokemon_GetValue(mon, MON_DATA_ATK_EV, NULL)
                + Pokemon_GetValue(mon, MON_DATA_DEF_EV, NULL) + Pokemon_GetValue(mon, MON_DATA_SPEED_EV, NULL)
                + Pokemon_GetValue(mon, MON_DATA_SPATK_EV, NULL) + Pokemon_GetValue(mon, MON_DATA_SPDEF_EV, NULL)));
    }
}

static SaveData *RunningSave(void)
{
    FieldSystem *fieldSystem = DEBUG_GetFieldSystem();
    return fieldSystem != NULL ? fieldSystem->saveData : NULL;
}

void TrainingRules_ApplyToPlayerParty(Party *party)
{
    if (party != NULL && TrainingRules_LocksIVsEVs()) {
        ApplyToParty(party, PORT_IV_OWNER_PLAYER);
    }
}

void NuzlockeModeGame_ApplyTrainingRules(void)
{
    SaveData *saveData = RunningSave();
    if (saveData == NULL) {
        return;
    }
    const int party = ApplyToParty(SaveData_GetParty(saveData), PORT_IV_OWNER_PLAYER);
    int boxed = 0;
    PCBoxes *boxes = SaveData_GetPCBoxes(saveData);
    for (u32 box = 0; box < MAX_PC_BOXES; box++) {
        for (u32 slot = 0; slot < MAX_MONS_PER_BOX; slot++) {
            boxed += ApplyToBoxMon(PCBoxes_GetBoxMonAt(boxes, box, slot), PORT_IV_OWNER_PLAYER) ? 1 : 0;
        }
    }
    if (boxed > 0) {
        SaveData_SetFullSaveRequired(); // the PC is saved apart from the rest (as the save editor marks it)
    }
    printf("Training rules: No EVs %s, Fixed IVs %d: %d party and %d PC Pokemon changed\n",
        TrainingRules_NoEVs() ? "on" : "off", TrainingRules_IVMode(), party, boxed);
}

BOOL TrainingRules_RefusesItem(u16 item, int heapID)
{
    if (!TrainingRules_NoEVs()) {
        return FALSE;
    }
    // Vitamins (and a ROM hack's EV items) raise an EV; the EV-lowering berries are left alone (there are none to lower)
    for (int i = 0; i < STAT_MAX; i++) {
        if (Item_LoadParam(item, ITEM_PARAM_GIVE_HP_EVS + i, heapID) && Item_LoadParam(item, ITEM_PARAM_HP_EVS + i, heapID) > 0) {
            return TRUE;
        }
    }
    return FALSE;
}
