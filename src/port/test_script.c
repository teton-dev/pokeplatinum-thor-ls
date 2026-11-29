// Scripted test runs; see include/port/test_script.h and tests/README.md
#include "port/following_hack.h"
#include "port/test_script.h"

#include <nitro.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL2/SDL.h>
#include <simulator/sim.h>
#include <simulator/sim_test_shot.h>

#include "field/field_system.h"
#include "applications/party_menu/main.h"
#include "field_move_tasks.h"
#include "field_system.h"
#include "field_overworld_state.h"
#include "game_options.h"
#include "clear_game.h"
#include "save_player.h"
#include "field_task.h"
#include "player_avatar.h"
#include "port/debug_field.h"
#include "port/frame_rate.h"
#include "port/port_game.h"
#include "gui_createmon_utils.h"
#include "gui_mapjump_utils.h"
#include "script_manager.h"
#include "applications/town_map/main.h"
#include "item_use_functions.h"
#include "unk_0203D1B8.h"
#include "move_reminder_data.h"
#include "field_transition.h"
#include "enc_effects.h"
#include "overlay005/daycare.h"
#include "overlay005/encounter_effect.h"
#include "bag.h"
#include "constants/charcode.h"
#include "constants/heap.h"
#include "savedata.h"
#include "party.h"
#include "pc_boxes.h"
#include "applications/pc_boxes/pokemon_storage_session.h"
#include "pokemon.h"
#include "savedata/save_table.h"
#include "string_gf.h"
#include "pokedex.h"
#include "hardware_palette.h"
#include "item_use_pokemon.h"
#include "port/nuzlocke.h"
#include "port/rom_patches.h"

// libntr's settings screen (simulator/sim_settings.hpp, C++)
void SIM_Settings_Open(const char *page);
BOOL SIM_Prj_CartWarning(const char *dir, char *text, int textSize);
#include "port/nuzlocke_mode.h"
#include "port/sim_config_prj.h"
#include "port/training_rules.h"
#include "port/training_rules_game.h"
#ifdef GEN5_BATTLES
#include "port/gen5_battle.h"
#include "port/gen5_rom.h"
#endif

#define MAX_COMMANDS 1024
#define DEFAULT_TIMEOUT 3000 // Frames: 100 s on the overworld, where Docker's software 3D runs at about 30 a second
#define SHOT_PAUSE_MS 1500 // How long a shot keeps the game still, for the harness to take it
#define FREE_FRAMES 20 // The player counts as free once free this many frames in a row (events start a frame late)
#define WALK_TIMEOUT 600 // Frames a walk may push without reaching a new tile before it's taken for blocked

// A field task that runs the credits sequence as a script command does, and ends when it has
static BOOL HallOfFameTask(FieldTask *task)
{
    int *state = FieldTask_GetState(task);
    if (*state == 0) {
        ClearGame(task);
        (*state)++;
        return FALSE;
    }
    return TRUE;
}

// A field task that opens the Move Reminder or a move tutor as their script commands do (app reminder, app tutor),
// then logs what it handed back and frees it, as the script's CheckLearned... command does
static struct {
    int slot;
    u16 move; // 0: the Move Reminder; else a tutor teaching it
} sTestReminder;

static void LogReminderMoves(Pokemon *mon)
{
    printf("[test] app: moves %u %u %u %u\n", (unsigned)Pokemon_GetValue(mon, MON_DATA_MOVE1, NULL),
        (unsigned)Pokemon_GetValue(mon, MON_DATA_MOVE2, NULL), (unsigned)Pokemon_GetValue(mon, MON_DATA_MOVE3, NULL),
        (unsigned)Pokemon_GetValue(mon, MON_DATA_MOVE4, NULL));
}

static BOOL MoveReminderTask(FieldTask *task)
{
    // As the script does it: FadeScreenOut, the menu, CheckLearned..., ReturnToField, FadeScreenIn
    static MoveReminderData *sData;
    FieldSystem *fieldSystem = FieldTask_GetFieldSystem(task);
    int *state = FieldTask_GetState(task);
    Pokemon *mon = Party_GetPokemonBySlotIndex(SaveData_GetParty(fieldSystem->saveData), sTestReminder.slot);
    switch (*state) {
    case 0:
        LogReminderMoves(mon);
        FieldTransition_FadeOut(task);
        break;
    case 1: {
        u16 *moves;
        if (sTestReminder.move == 0) {
            moves = MoveReminderData_GetMoves(mon, HEAP_ID_FIELD3);
        } else {
            moves = Heap_Alloc(HEAP_ID_FIELD3, 2 * sizeof(u16));
            moves[0] = sTestReminder.move;
            moves[1] = LEVEL_UP_MOVESET_TERMINATOR;
        }
        sData = FieldSystem_OpenMoveReminderMenuForMon(fieldSystem, sTestReminder.move == 0, mon, moves);
        break;
    }
    case 2:
        if (FieldSystem_IsRunningApplication(fieldSystem)) {
            return FALSE;
        }
        printf("[test] app: reminder ended: keepOldMove %u moveSlot %u\n", sData->keepOldMove, sData->moveSlot);
        LogReminderMoves(mon);
        MoveReminderData_Free(sData);
        sData = NULL;
        FieldTransition_StartMapAndFadeIn(task);
        break;
    default:
        return TRUE;
    }
    (*state)++;
    return FALSE;
}

enum TestOp {
    OP_PRESS,
    OP_HOLD,
    OP_WAIT,
    OP_TOUCH,
    OP_WALK,
    OP_UNTIL,
    OP_MASH,
    OP_PACE,
    OP_SAVE,
    OP_GEN5_IMPORT,
    OP_GEN5_BATTLE,
    OP_HALL_OF_FAME,
    OP_GEN5_SETTING,
    OP_BATTLE_STYLE,
    OP_NUZLOCKE,
    OP_TRAINING,
    OP_WILD,
    OP_JUMP,
    OP_FLY,
    OP_SCRIPT,
    OP_APP,
    OP_LEADER,
    OP_ITEM,
    OP_GIVE,
    OP_EGG,
    OP_RELEASE,
    OP_LEAD,
    OP_FAINT,
    OP_DEX,
    OP_USE,
    OP_OBJPAL,
    OP_LEARN,
    OP_TEACH,
    OP_PARTY,
    OP_TRAINER,
    OP_FOLLOWER_BALL,
    OP_SHOT,
    OP_LOG,
    OP_SETTINGS,
    OP_FAST_FORWARD,
    OP_CARTNAME,
    OP_EXIT,
};

// What until and mash wait for: the events, the player free on the overworld, or a map
enum TestCondition {
    COND_FREE = TEST_EVENT_COUNT,
    COND_MAP,
    COND_NONE, // mash ... for N: just the frames
};

typedef struct TestCommand {
    enum TestOp op;
    int line;
    u16 keys;
    int frames;
    int x, y;
    int condition;
    BOOL touch; // mash touches (x, y) rather than pressing keys
    u16 keys2; // pace: the way back
    int map;
    int timeout;
    char text[96];
} TestCommand;

static struct {
    BOOL loaded;
    BOOL active;
    TestCommand commands[MAX_COMMANDS];
    int count;
    int current;
    u32 frame;
    u32 commandStart; // The frame the current command started
    Uint64 commandStartMs; // And when, in SDL_GetTicks64's milliseconds
    u32 lastWaitEnd; // The frame the last until or mash ... until was met: events count from there
    BOOL started; // The current command has been started
    BOOL failed;
    Uint64 pauseUntil; // SDL_GetTicks64's milliseconds
    BOOL pausing; // A shot's pause is on
    u32 presentMs; // Test mode's TestModePresentMs, while a pause shows every frame
    u32 eventFrames[TEST_EVENT_COUNT]; // The frame each event last happened, plus one
    u16 touchX, touchY;
    BOOL touching;
    int freeFrames; // Frames in a row the player has been free on the overworld
    int walkX, walkZ, walkMap; // Where a walk started
    int walkLastX, walkLastZ; // The tile the walk was last on
    int walkStuck; // Frames the walk has pushed, free, without reaching a new tile
    Uint64 walkStuckMs; // Since when
} sTest;

static const struct {
    const char *name;
    u16 mask;
} sKeyNames[] = {
    { "A", PAD_BUTTON_A },
    { "B", PAD_BUTTON_B },
    { "X", PAD_BUTTON_X },
    { "Y", PAD_BUTTON_Y },
    { "L", PAD_BUTTON_L },
    { "R", PAD_BUTTON_R },
    { "START", PAD_BUTTON_START },
    { "SELECT", PAD_BUTTON_SELECT },
    { "UP", PAD_KEY_UP },
    { "DOWN", PAD_KEY_DOWN },
    { "LEFT", PAD_KEY_LEFT },
    { "RIGHT", PAD_KEY_RIGHT },
};

static const char *sConditionNames[] = {
    [TEST_EVENT_MENU] = "menu",
    [TEST_EVENT_NAMING_SCREEN] = "naming",
    [TEST_EVENT_BATTLE] = "battle",
    [TEST_EVENT_BATTLE_COMMAND] = "command",
    [COND_FREE] = "free",
    [COND_MAP] = "map",
    [COND_NONE] = "end",
};

// A shot's picture, written by libntr from the next frame it presents (simulator/sim_test_shot.h) into the folder the
// harness names in POKEPLATINUM_TEST_SHOTS, as NAME.png. Without it (another harness) the harness takes its own.
// FALSE: none requested.
static BOOL RequestShot(const char *name)
{
    const char *dir = getenv("POKEPLATINUM_TEST_SHOTS");
    if (dir == NULL || dir[0] == '\0' || name[0] == '\0') {
        return FALSE;
    }
    // A script's word: letters, digits, '-' and '_' only, so the file stays in that folder
    for (const char *c = name; *c != '\0'; c++) {
        if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == '-'
                || *c == '_')) {
            printf("[test] shot %s: not a file name (letters, digits, - and _)\n", name);
            return FALSE;
        }
    }
    char path[512];
    if (snprintf(path, sizeof(path), "%s/%s.png", dir, name) >= (int)sizeof(path)) {
        return FALSE;
    }
    SIM_TestShotRequest(path);
    return TRUE;
}

static void Fail(const TestCommand *command, const char *why)
{
    printf("[test] FAIL line %d: %s\n", command != NULL ? command->line : 0, why);
    FieldSystem *fieldSystem = DEBUG_GetFieldSystem();
    if (fieldSystem != NULL && fieldSystem->location != NULL && fieldSystem->playerAvatar != NULL) {
        printf("[test] the player is on map %d at (%d, %d)\n", (int)fieldSystem->location->mapHeaderID,
            PlayerAvatar_GetXPos(fieldSystem->playerAvatar), PlayerAvatar_GetZPos(fieldSystem->playerAvatar));
    }
    RequestShot("failure"); // taken at the next frame shown: the pause after it keeps showing frames
    printf("[test] shot failure\n");
    fflush(stdout);
    sTest.failed = TRUE;
    sTest.pauseUntil = SDL_GetTicks64() + SHOT_PAUSE_MS + 1000;
}

static BOOL ParseKeys(const char *word, u16 *out)
{
    char copy[64];
    snprintf(copy, sizeof(copy), "%s", word);
    *out = 0;
    for (char *key = strtok(copy, "+"); key != NULL; key = strtok(NULL, "+")) {
        int i;
        for (i = 0; i < (int)NELEMS(sKeyNames); i++) {
            if (strcmp(key, sKeyNames[i].name) == 0) {
                *out |= sKeyNames[i].mask;
                break;
            }
        }
        if (i == (int)NELEMS(sKeyNames)) {
            return FALSE;
        }
    }
    return *out != 0;
}

// "until" CONDITION [ARG] [timeout N], from words[0]; returns FALSE if it can't be read
static BOOL ParseCondition(char **words, int count, TestCommand *command)
{
    if (count < 1) {
        return FALSE;
    }
    command->condition = -1;
    for (int i = 0; i < (int)NELEMS(sConditionNames); i++) {
        if (strcmp(words[0], sConditionNames[i]) == 0) {
            command->condition = i;
        }
    }
    int next = 1;
    if (command->condition == COND_MAP) {
        if (count < 2) {
            return FALSE;
        }
        command->map = atoi(words[1]);
        next = 2;
    }
    command->timeout = DEFAULT_TIMEOUT;
    if (next + 1 < count && strcmp(words[next], "timeout") == 0) {
        command->timeout = atoi(words[next + 1]);
    }
    return command->condition >= 0;
}

static BOOL ParseLine(char *text, int line, TestCommand *command)
{
    char *words[8];
    int count = 0;
    char *rest = NULL;

    memset(command, 0, sizeof(*command));
    command->line = line;

    // log and shot keep the rest of the line
    char *space = strchr(text, ' ');
    if (space != NULL) {
        rest = space + 1;
    }
    char copy[256];
    snprintf(copy, sizeof(copy), "%s", text);
    for (char *word = strtok(copy, " \t"); word != NULL && count < 8; word = strtok(NULL, " \t")) {
        words[count++] = word;
    }
    if (count == 0) {
        return FALSE;
    }

    if (strcmp(words[0], "press") == 0 && count >= 2) {
        command->op = OP_PRESS;
        command->frames = count >= 3 ? atoi(words[2]) : 2;
        return ParseKeys(words[1], &command->keys);
    } else if (strcmp(words[0], "hold") == 0 && count >= 3) {
        command->op = OP_HOLD;
        command->frames = atoi(words[2]);
        return ParseKeys(words[1], &command->keys);
    } else if (strcmp(words[0], "wait") == 0 && count >= 2) {
        command->op = OP_WAIT;
        command->frames = atoi(words[1]);
        return TRUE;
    } else if (strcmp(words[0], "touch") == 0 && count >= 3) {
        command->op = OP_TOUCH;
        command->x = atoi(words[1]);
        command->y = atoi(words[2]);
        command->frames = count >= 4 ? atoi(words[3]) : 3;
        return TRUE;
    } else if (strcmp(words[0], "walk") == 0 && count >= 2) {
        // walk UP|DOWN|LEFT|RIGHT [tiles]
        command->op = OP_WALK;
        command->frames = count >= 3 ? atoi(words[2]) : 1;
        return ParseKeys(words[1], &command->keys)
            && (command->keys & ~(PAD_KEY_UP | PAD_KEY_DOWN | PAD_KEY_LEFT | PAD_KEY_RIGHT)) == 0;
    } else if (strcmp(words[0], "until") == 0) {
        command->op = OP_UNTIL;
        return ParseCondition(words + 1, count - 1, command);
    } else if (strcmp(words[0], "mash") == 0 && count >= 3) {
        // mash [KEYS] [touch X Y], until CONDITION [timeout N] or for N frames
        command->op = OP_MASH;
        int next = 1;
        if (strcmp(words[next], "touch") != 0) {
            if (!ParseKeys(words[next], &command->keys)) {
                return FALSE;
            }
            next++;
        }
        if (next + 2 < count && strcmp(words[next], "touch") == 0) {
            command->touch = TRUE;
            command->x = atoi(words[next + 1]);
            command->y = atoi(words[next + 2]);
            next += 3;
        }
        if (next >= count) {
            return FALSE;
        }
        if (strcmp(words[next], "for") == 0 && next + 1 < count) {
            command->condition = COND_NONE;
            command->timeout = atoi(words[next + 1]);
            return TRUE;
        }
        return strcmp(words[next], "until") == 0 && ParseCondition(words + next + 1, count - next - 1, command);
    } else if (strcmp(words[0], "pace") == 0 && count >= 5) {
        // pace DIR DIR until CONDITION [timeout N]: walks one way and back (two tiles each) while the player is free,
        // as in tall grass until a wild Pokémon appears
        command->op = OP_PACE;
        return ParseKeys(words[1], &command->keys) && ParseKeys(words[2], &command->keys2)
            && strcmp(words[3], "until") == 0 && ParseCondition(words + 4, count - 4, command);
    } else if ((strcmp(words[0], "item") == 0 || strcmp(words[0], "give") == 0) && count >= 3) {
        // item ITEM COUNT: into the bag; give SPECIES LEVEL: a new Pokémon into the party (port/gui_createmon_utils)
        command->op = strcmp(words[0], "item") == 0 ? OP_ITEM : OP_GIVE;
        command->x = atoi(words[1]);
        command->y = atoi(words[2]);
        return TRUE;
    } else if (strcmp(words[0], "objpal") == 0) {
        // objpal: logs which OBJ palette slots hold colors, on the main and the sub screen (to find free ones)
        command->op = OP_OBJPAL;
        return TRUE;
    } else if (strcmp(words[0], "use") == 0 && count >= 3) {
        // use ITEM SLOT: a medicine (or Rare Candy) on the party member in SLOT, as the party menu checks and applies it
        command->op = OP_USE;
        command->x = atoi(words[1]);
        command->y = atoi(words[2]);
        return TRUE;
    } else if (strcmp(words[0], "egg") == 0 && count >= 2) {
        // egg SPECIES [hatch]: an egg of SPECIES into the party, as the script command that gives one makes it; hatch:
        // the party's first egg hatches at once, as the field's step count does it
        command->op = OP_EGG;
        command->x = atoi(words[1]);
        command->y = count >= 3 && strcmp(words[2], "hatch") == 0;
        return TRUE;
    } else if (strcmp(words[0], "release") == 0 && count >= 2) {
        // release SLOT: the party Pokemon in SLOT leaves the party (to make room for give)
        command->op = OP_RELEASE;
        command->x = atoi(words[1]);
        return TRUE;
    } else if (strcmp(words[0], "lead") == 0 && count >= 2) {
        // lead SLOT: the party member in SLOT (0 to 5) to the front
        command->op = OP_LEAD;
        command->x = atoi(words[1]);
        return TRUE;
    } else if (strcmp(words[0], "faint") == 0 && count >= 2) {
        // faint SLOT: the party member in SLOT to 0 HP, as a battle's party update writes it
        command->op = OP_FAINT;
        command->x = atoi(words[1]);
        return TRUE;
    } else if (strcmp(words[0], "dex") == 0) {
        // dex: the Pokedex, as Prof. Rowan gives it
        command->op = OP_DEX;
        return TRUE;
    } else if (strcmp(words[0], "learn") == 0 && count >= 2) {
        // learn MOVE: the lead's first move becomes MOVE (a move's number, 127 is Waterfall), with its PP full
        command->op = OP_LEARN;
        command->x = atoi(words[1]);
        return TRUE;
    } else if (strcmp(words[0], "teach") == 0 && count >= 3) {
        // teach MOVE SLOT: the party's first Pokemon knows MOVE in move slot SLOT (a field move to try in the party)
        command->op = OP_TEACH;
        command->x = atoi(words[1]);
        command->y = atoi(words[2]);
        return TRUE;
    } else if (strcmp(words[0], "spread") == 0 && count == 3) {
        // spread SLOT BITS: the party's Pokemon in SLOT has IVs of 30, or 31 where BITS has the stat's bit (HP, Attack,
        // Defense, Speed, Sp. Atk, Sp. Def), for Hidden Power's type
        command->op = OP_TEACH;
        command->x = atoi(words[2]);
        command->y = -4;
        command->frames = atoi(words[1]);
        return TRUE;
    } else if (strcmp(words[0], "hold") == 0 && count == 2) {
        // hold ITEM: the party's first Pokemon holds ITEM
        command->op = OP_TEACH;
        command->x = atoi(words[1]);
        command->y = -1;
        return TRUE;
    } else if (strcmp(words[0], "ability") == 0 && count == 2) {
        // ability ABILITY: the party's first Pokemon has ABILITY (25: Wonder Guard)
        command->op = OP_TEACH;
        command->x = atoi(words[1]);
        command->y = -2;
        return TRUE;
    } else if (strcmp(words[0], "weather") == 0 && count == 2) {
        // weather N: the overworld's weather (OVERWORLD_WEATHER_*: 2 rain, 5 snow, 10 sandstorm, 1001 sun), which the
        // next battle starts in
        command->op = OP_TEACH;
        command->x = atoi(words[1]);
        command->y = -3;
        return TRUE;
    } else if (strcmp(words[0], "trainer") == 0 && count >= 2) {
        // A battle against trainer ID (Platinum's trainer numbers), as its encounter starts it, once the player is free
        command->op = OP_TRAINER;
        command->x = atoi(words[1]);
        command->y = count >= 3 && strcmp(words[2], "double") == 0; // trainer N double: a double battle against N twice
        command->condition = COND_FREE;
        command->timeout = DEFAULT_TIMEOUT;
        return TRUE;
    } else if (strcmp(words[0], "trainers") == 0 && count >= 3) {
        // trainers A B [PARTNER]: a double battle against trainers A and B, as when both see the player, beside the
        // partner trainer PARTNER (Cheryl 608, Riley 609...) if given, once the player is free
        command->op = OP_TRAINER;
        command->x = atoi(words[1]);
        command->y = -atoi(words[2]);
        command->map = count >= 4 ? atoi(words[3]) : 0;
        command->condition = COND_FREE;
        command->timeout = DEFAULT_TIMEOUT;
        return TRUE;
    } else if (strcmp(words[0], "party") == 0) {
        // Logs the party (species, level, ball, OT ID, HP) and the Pokémon in the PC, for the checks
        command->op = OP_PARTY;
        return TRUE;
    } else if (strcmp(words[0], "script") == 0 && count >= 2) {
        // script ID: runs the field script ID (2018: a Pokemon Center's PC), once the player is free
        command->op = OP_SCRIPT;
        command->x = atoi(words[1]);
        command->condition = COND_FREE;
        command->timeout = DEFAULT_TIMEOUT;
        return TRUE;
    } else if (strcmp(words[0], "leader") == 0 && count >= 2) {
        // leader N: the Gym Leader encounter effect N (0: Roark, 1: Gardenia...) plays, once the player is free
        command->op = OP_LEADER;
        command->x = atoi(words[1]);
        command->condition = COND_FREE;
        command->timeout = DEFAULT_TIMEOUT;
        return TRUE;
    } else if (strcmp(words[0], "app") == 0 && count >= 2) {
        // app bag|journal|townmap|flymap|party: opens that application over the overworld, once the player is free (leave it
        // with B, as the player would); app reminder SLOT: the Move Reminder for SLOT; app tutor SLOT MOVE: a move tutor
        // teaching MOVE (both as their script commands open them; logged when they end)
        if (count >= 3 && (strcmp(words[1], "reminder") == 0 || (strcmp(words[1], "tutor") == 0 && count >= 4))) {
            command->op = OP_APP;
            command->x = 10;
            command->y = atoi(words[2]);
            command->frames = strcmp(words[1], "tutor") == 0 ? atoi(words[3]) : 0;
            command->condition = COND_FREE;
            command->timeout = DEFAULT_TIMEOUT;
            return command->frames >= 0;
        }
        command->op = OP_APP;
        command->x = strcmp(words[1], "bag") == 0 ? 1 : strcmp(words[1], "journal") == 0 ? 2
            : strcmp(words[1], "townmap") == 0 ? 3 : strcmp(words[1], "flymap") == 0 ? 4 : strcmp(words[1], "party") == 0 ? 5 : strcmp(words[1], "summary") == 0 ? 6 : strcmp(words[1], "pc") == 0 ? 7 : strcmp(words[1], "party-field") == 0 ? 8 : strcmp(words[1], "party-give") == 0 ? 9 : 0;
        command->condition = COND_FREE;
        command->timeout = DEFAULT_TIMEOUT;
        return command->x != 0;
    } else if (strcmp(words[0], "jump") == 0 && count >= 4) {
        // jump MAP X Z: to map header MAP at (X, Z), as Settings' map jump does, once the player is free
        command->op = OP_JUMP;
        command->map = atoi(words[1]);
        command->x = atoi(words[2]);
        command->y = atoi(words[3]);
        command->condition = COND_FREE;
        command->timeout = DEFAULT_TIMEOUT;
        return TRUE;
    } else if (strcmp(words[0], "fly") == 0 && count >= 4) {
        // fly MAP X Z [SLOT]: Fly as the town map's choice starts it (the HM cut-in with party member SLOT, default the first, then the
        // landing), to the fly destination at map header MAP's tile (X, Z), once the player is free
        command->op = OP_FLY;
        command->map = atoi(words[1]);
        command->x = atoi(words[2]);
        command->y = atoi(words[3]);
        command->frames = count >= 5 ? atoi(words[4]) : 0;
        command->condition = COND_FREE;
        command->timeout = DEFAULT_TIMEOUT;
        return TRUE;
    } else if ((strcmp(words[0], "wild") == 0 || strcmp(words[0], "static") == 0) && count >= 3) {
        // wild SPECIES LEVEL: met as in tall grass (the field's own wild encounter), once the player is free;
        // static SPECIES LEVEL: a scripted encounter, as a legendary's script starts it
        command->op = OP_WILD;
        command->map = strcmp(words[0], "static") == 0;
        command->x = atoi(words[1]);
        command->y = atoi(words[2]);
        command->frames = count >= 4 && strcmp(words[3], "shiny") == 0; // wild SPECIES LEVEL shiny
        command->condition = COND_FREE;
        command->timeout = DEFAULT_TIMEOUT;
        return TRUE;
    } else if (strcmp(words[0], "tutorial") == 0) {
        // tutorial: the catching tutorial (Route 202's), once the player is free
        command->op = OP_WILD;
        command->map = 6;
        command->condition = COND_FREE;
        command->timeout = DEFAULT_TIMEOUT;
        return TRUE;
    } else if ((strcmp(words[0], "legendary") == 0 || strcmp(words[0], "giratina") == 0
                   || strcmp(words[0], "roamer") == 0) && count >= 3) {
        // legendary SPECIES LEVEL: a legendary's scripted encounter; giratina SPECIES LEVEL: Giratina's in the
        // Distortion World (its Origin Forme); roamer SPECIES LEVEL: a roaming Pokémon's encounter
        command->op = OP_WILD;
        command->map = strcmp(words[0], "legendary") == 0 ? 3 : strcmp(words[0], "giratina") == 0 ? 4 : 5;
        command->x = atoi(words[1]);
        command->y = atoi(words[2]);
        command->condition = COND_FREE;
        command->timeout = DEFAULT_TIMEOUT;
        return TRUE;
    } else if (strcmp(words[0], "safari") == 0 && count >= 3) {
        // safari SPECIES LEVEL [BALLS]: a Safari Zone encounter (30 balls unless given), once the player is free
        command->op = OP_WILD;
        command->map = 2;
        command->x = atoi(words[1]);
        command->y = atoi(words[2]);
        command->frames = count >= 4 ? atoi(words[3]) : 30;
        command->condition = COND_FREE;
        command->timeout = DEFAULT_TIMEOUT;
        return TRUE;
    } else if (strcmp(words[0], "gen5-screens") == 0 && count >= 2) {
        // gen5-screens on|off: Settings > Gameplay > Gen 5 screens
        command->op = OP_GEN5_SETTING;
        command->x = 1;
        command->frames = strcmp(words[1], "on") == 0;
        return strcmp(words[1], "on") == 0 || strcmp(words[1], "off") == 0;
    } else if (strcmp(words[0], "gen5-battles") == 0 && count >= 2) {
        // gen5-battles on|off: Settings > Gameplay > Gen 5 battles
        command->op = OP_GEN5_SETTING;
        command->frames = strcmp(words[1], "on") == 0;
        return strcmp(words[1], "on") == 0 || strcmp(words[1], "off") == 0;
    } else if (strcmp(words[0], "battle-style") == 0 && count >= 2) {
        // battle-style set|shift: the save's Battle Style option (Settings > Options in the game)
        command->op = OP_BATTLE_STYLE;
        command->frames = strcmp(words[1], "set") == 0;
        return strcmp(words[1], "set") == 0 || strcmp(words[1], "shift") == 0;
    } else if (strcmp(words[0], "nuzlocke") == 0 && count >= 2) {
        // nuzlocke simple|normal|hard|off, nuzlocke crit on|off: as Settings > Gameplay > Nuzlocke mode does (the
        // warning taken as accepted); nuzlocke state: logs the save's mode. Once the player is free.
        static const char *const kLevels[] = { "off", "simple", "normal", "hard" };
        command->op = OP_NUZLOCKE;
        command->condition = COND_FREE;
        command->timeout = DEFAULT_TIMEOUT;
        for (int i = 0; i < NUZLOCKE_LEVEL_COUNT; i++) {
            if (strcmp(words[1], kLevels[i]) == 0) {
                command->x = i;
                return TRUE;
            }
        }
        if (strcmp(words[1], "crit") == 0 && count >= 3) {
            command->x = strcmp(words[2], "on") == 0 ? 11 : 10;
            return strcmp(words[2], "on") == 0 || strcmp(words[2], "off") == 0;
        }
        command->x = 20;
        return strcmp(words[1], "state") == 0;
    } else if (strcmp(words[0], "training") == 0 && count >= 2) {
        // The training rules (port/training_rules.h), as Settings > Gameplay and Challenges set them (the warning taken
        // as accepted): training noevs on|off, training ivs off|0|15|31|adaptive (the save's), training cap
        // off|standard|hard, training grind on|off (the settings'); training state logs them. Once the player is free
        static const char *const kIVModes[] = { "off", "0", "15", "31", "adaptive" };
        static const char *const kCaps[] = { "off", "standard", "hard" };
        command->op = OP_TRAINING;
        command->condition = COND_FREE;
        command->timeout = DEFAULT_TIMEOUT;
        if (strcmp(words[1], "state") == 0) {
            command->x = 0;
            return TRUE;
        }
        if (count < 3) {
            return FALSE;
        }
        const BOOL on = strcmp(words[2], "on") == 0;
        if (strcmp(words[1], "noevs") == 0 || strcmp(words[1], "grind") == 0) {
            command->x = words[1][0] == 'n' ? 1 : 4;
            command->y = on;
            return on || strcmp(words[2], "off") == 0;
        }
        const BOOL ivs = strcmp(words[1], "ivs") == 0;
        const char *const *names = ivs ? kIVModes : kCaps;
        const int nameCount = ivs ? PORT_IV_MODE_COUNT : PORT_LEVEL_CAP_COUNT;
        command->x = ivs ? 2 : 3;
        for (int i = 0; i < nameCount; i++) {
            if (strcmp(words[2], names[i]) == 0) {
                command->y = i;
                return ivs || strcmp(words[1], "cap") == 0;
            }
        }
        return FALSE;
    } else if (strcmp(words[0], "gen5-import") == 0) {
        // Imports the Black 2 / White 2 ROM in POKEPLATINUM_GEN5_ROM, as the settings do, and waits for it
        command->op = OP_GEN5_IMPORT;
        command->timeout = DEFAULT_TIMEOUT * 20;
        return TRUE;
    } else if (strcmp(words[0], "gen5-battle") == 0 && count >= 3) {
        // A debug wild battle against SPECIES at LEVEL in the Gen 5 engine, once the player is free
        command->op = OP_GEN5_BATTLE;
        command->x = atoi(words[1]);
        command->y = atoi(words[2]);
        command->condition = COND_FREE;
        command->timeout = DEFAULT_TIMEOUT;
        return TRUE;
    } else if (strcmp(words[0], "hall-of-fame") == 0) {
        // The credits sequence as the Champion's room starts it (the Hall of Fame screen, the save), once free
        command->op = OP_HALL_OF_FAME;
        command->condition = COND_FREE;
        command->timeout = DEFAULT_TIMEOUT;
        return TRUE;
    } else if (strcmp(words[0], "follower-ball") == 0 && count >= 2) {
        // Following Renegade Platinum: the follower comes out of its ball (0) or goes back (1), as its scripts do
        command->op = OP_FOLLOWER_BALL;
        command->x = atoi(words[1]);
        return TRUE;
    } else if (strcmp(words[0], "save") == 0) {
        command->op = OP_SAVE;
        command->condition = COND_FREE;
        command->timeout = DEFAULT_TIMEOUT;
        return TRUE;
    } else if ((strcmp(words[0], "shot") == 0 || strcmp(words[0], "stillshot") == 0) && rest != NULL) {
        // shot NAME: a screenshot while the game runs on; stillshot NAME: one with the game stopped, to catch the frames
        // of a short effect one at a time (wait N frames between the shots)
        command->op = OP_SHOT;
        command->frames = words[0][0] == 's' && words[0][1] == 't' ? 1 : 0;
        snprintf(command->text, sizeof(command->text), "%s", rest);
        return TRUE;
    } else if (strcmp(words[0], "cartname") == 0 && rest != NULL) {
        // cartname DIR: what the game picker calls the game extracted in DIR, and its warning (rom_patches.c)
        command->op = OP_CARTNAME;
        snprintf(command->text, sizeof(command->text), "%s", rest);
        return TRUE;
    } else if (strcmp(words[0], "fastforward") == 0 && count >= 2) {
        // fastforward on|off: fast-forward switched on or off, as its button does (SIM_SetFastForward); the enhanced
        // graphics are left out while it runs (libntr_fast_forward.patch)
        command->op = OP_FAST_FORWARD;
        command->frames = strcmp(words[1], "on") == 0;
        return TRUE;
    } else if (strcmp(words[0], "settings") == 0) {
        // settings [PAGE]: opens the settings (on PAGE), as the back button does. The game waits while they are
        // open, and so does this script: with SIM_NATIVE_SETTINGS=1 their own scripted events
        // (SIM_NATIVE_SETTINGS_EVENTS, ending with "close") drive the native menus
        command->op = OP_SETTINGS;
        snprintf(command->text, sizeof(command->text), "%s", rest != NULL ? rest : "");
        return TRUE;
    } else if (strcmp(words[0], "log") == 0 && rest != NULL) {
        command->op = OP_LOG;
        snprintf(command->text, sizeof(command->text), "%s", rest);
        return TRUE;
    } else if (strcmp(words[0], "exit") == 0) {
        command->op = OP_EXIT;
        command->frames = count >= 2 ? atoi(words[1]) : 0;
        return TRUE;
    }
    return FALSE;
}


static void Load(void)
{
    sTest.loaded = TRUE;
    const char *path = getenv("POKEPLATINUM_TEST_SCRIPT");
    if (path == NULL || path[0] == '\0') {
        return;
    }
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        printf("[test] FAIL can't open %s\n", path);
        TestScript_ExitExpected();
        exit(1);
    }

    char line[256];
    int number = 0;
    while (fgets(line, sizeof(line), file) != NULL) {
        number++;
        line[strcspn(line, "\r\n")] = '\0';
        char *text = line + strspn(line, " \t");
        if (text[0] == '\0' || text[0] == '#') {
            continue;
        }
        if (sTest.count == MAX_COMMANDS || !ParseLine(text, number, &sTest.commands[sTest.count])) {
            printf("[test] FAIL %s:%d: can't read \"%s\"\n", path, number, text);
            TestScript_ExitExpected();
            exit(1);
        }
        sTest.count++;
    }
    fclose(file);
    sTest.active = TRUE;
#if defined(SDK_BUILD_LINUX) && !defined(SDK_BUILD_ANDROID)
    TestScript_InstallCrashHandlers();
#endif
    printf("[test] running %s (%d commands)\n", path, sTest.count);
    fflush(stdout);
}

static BOOL ConditionMet(const TestCommand *command)
{
    if (command->condition < TEST_EVENT_COUNT) {
        // An event counts once: since the last wait for something ended
        return sTest.eventFrames[command->condition] > sTest.lastWaitEnd;
    }
    if (command->condition == COND_FREE) {
        return sTest.freeFrames >= FREE_FRAMES;
    }
    FieldSystem *fieldSystem = DEBUG_GetFieldSystem();
    return fieldSystem != NULL && fieldSystem->location != NULL
        && fieldSystem->location->mapHeaderID == command->map && sTest.freeFrames >= FREE_FRAMES;
}

// A shot's pause: the game runs at about its real speed and shows every frame, so that the window has the frame the
// script is at when the harness takes it (test mode shows one every TestModePresentMs and runs thousands between)
// A wait times out after its frames, and as long in real time as they take at the DS's 30 a second: scenes that wait
// for music or a sound effect to end wait in real time (libntr plays them from its audio callback), while test mode
// runs frames as fast as it can
static BOOL TimedOut(int frames, int limit, Uint64 sinceMs)
{
    return frames >= limit && SDL_GetTicks64() - sinceMs >= (Uint64)limit * 1000 / 30;
}

static BOOL Paused(void)
{
    SIM_config_type *config = SIM_GetConfigPtr();
    if (SDL_GetTicks64() < sTest.pauseUntil) {
        if (!sTest.pausing) {
            sTest.pausing = TRUE;
            sTest.presentMs = config->testModePresentMs;
            config->testModePresentMs = 1;
        }
        SDL_Delay(16);
        return TRUE;
    }
    if (sTest.pausing) {
        sTest.pausing = FALSE;
        config->testModePresentMs = sTest.presentMs;
    }
    return FALSE;
}

static void Next(void)
{
    sTest.current++;
    sTest.started = FALSE;
}

// Runs the script for this frame: the keys to hold
static u16 Step(void)
{
    sTest.touching = FALSE;
    if (sTest.failed) {
        if (!Paused()) {
            TestScript_ExitExpected();
            exit(1);
        }
        return 0;
    }
    if (Paused()) {
        return 0;
    }

    if (FrameRate_PlayerIsFreeOnOverworld()) {
        if (++sTest.freeFrames == FREE_FRAMES) {
            FieldSystem *fieldSystem = DEBUG_GetFieldSystem();
            printf("[test] free on map %d at (%d, %d)\n", (int)fieldSystem->location->mapHeaderID,
                PlayerAvatar_GetXPos(fieldSystem->playerAvatar), PlayerAvatar_GetZPos(fieldSystem->playerAvatar));
        }
    } else {
        sTest.freeFrames = 0;
    }

    while (sTest.current < sTest.count) {
        TestCommand *command = &sTest.commands[sTest.current];
        if (!sTest.started) {
            sTest.started = TRUE;
            sTest.commandStart = sTest.frame;
            sTest.commandStartMs = SDL_GetTicks64();
            if (command->op != OP_LOG && command->op != OP_SHOT) {
                printf("[test] %d (frame %u)\n", command->line, (unsigned)sTest.frame);
            }
        }
        const int elapsed = (int)(sTest.frame - sTest.commandStart);

        switch (command->op) {
        case OP_PRESS:
            // Held for its frames, then let go for two, so that the next press is a new one
            if (elapsed < command->frames) {
                return command->keys;
            }
            if (elapsed < command->frames + 2) {
                return 0;
            }
            Next();
            continue;
        case OP_HOLD:
            if (elapsed < command->frames) {
                return command->keys;
            }
            Next();
            continue;
        case OP_WAIT:
            if (elapsed < command->frames) {
                return 0;
            }
            Next();
            continue;
        case OP_TOUCH:
            if (elapsed < command->frames) {
                sTest.touching = TRUE;
                sTest.touchX = (u16)command->x;
                sTest.touchY = (u16)command->y;
                return 0;
            }
            if (elapsed < command->frames + 3) {
                return 0;
            }
            Next();
            continue;
        case OP_WALK: {
            // From where the player is free: held until it has moved the tiles, or a door or warp changed the map
            FieldSystem *fieldSystem = DEBUG_GetFieldSystem();
            if (elapsed == 0 || sTest.walkMap < 0) {
                if (sTest.freeFrames < FREE_FRAMES) {
                    // A message in the way (a tip after a step, someone talking): A until the player is free
                    if (TimedOut(elapsed, DEFAULT_TIMEOUT, sTest.commandStartMs)) {
                        Fail(command, "the player was never free to walk");
                    }
                    sTest.walkMap = -1;
                    return elapsed % 8 < 2 ? PAD_BUTTON_A : 0;
                }
                sTest.commandStart = sTest.frame; // The walk's own timeout starts once it walks
                sTest.commandStartMs = SDL_GetTicks64();
                sTest.walkMap = fieldSystem->location->mapHeaderID;
                sTest.walkX = sTest.walkLastX = PlayerAvatar_GetXPos(fieldSystem->playerAvatar);
                sTest.walkZ = sTest.walkLastZ = PlayerAvatar_GetZPos(fieldSystem->playerAvatar);
                sTest.walkStuck = 0;
                sTest.walkStuckMs = SDL_GetTicks64();
            }
            const int x = PlayerAvatar_GetXPos(fieldSystem->playerAvatar);
            const int z = PlayerAvatar_GetZPos(fieldSystem->playerAvatar);
            const int moved = abs(x - sTest.walkX) + abs(z - sTest.walkZ);
            if (moved >= command->frames || (int)fieldSystem->location->mapHeaderID != sTest.walkMap) {
                // The step may start an event a frame later: free counts again from here
                sTest.freeFrames = 0;
                Next();
                return 0;
            }
            if (!FrameRate_PlayerIsFreeOnOverworld()) {
                // A scene the step started (someone stops the player...): A through it, then on
                return elapsed % 8 < 2 ? PAD_BUTTON_A : 0;
            }
            if (x != sTest.walkLastX || z != sTest.walkLastZ) {
                sTest.walkLastX = x;
                sTest.walkLastZ = z;
                sTest.walkStuck = 0;
                sTest.walkStuckMs = SDL_GetTicks64();
            } else if (TimedOut(++sTest.walkStuck, WALK_TIMEOUT, sTest.walkStuckMs)) {
                Fail(command, "the walk is blocked");
                return 0;
            }
            return command->keys;
        }
        case OP_UNTIL:
        case OP_MASH:
        case OP_PACE:
            if (command->condition == COND_NONE && elapsed >= command->timeout) {
                Next();
                continue;
            }
            if (command->condition != COND_NONE && ConditionMet(command)) {
                printf("[test] %s after %d frames\n", sConditionNames[command->condition], elapsed);
                sTest.lastWaitEnd = sTest.frame;
                Next();
                continue;
            }
            if (command->condition != COND_NONE && TimedOut(elapsed, command->timeout, sTest.commandStartMs)) {
                char why[64];
                snprintf(why, sizeof(why), "no %s in %d frames", sConditionNames[command->condition], elapsed);
                Fail(command, why);
                return 0;
            }
            if (command->op == OP_PACE) {
                // About two tiles each way (a step takes 8 frames)
                return FrameRate_PlayerIsFreeOnOverworld() ? ((elapsed / 16) % 2 ? command->keys2 : command->keys) : 0;
            }
            // Mashing: pressed (or touched) for 2 frames out of 8. Waiting for the player to be free, only while
            // not: pressed on a free frame, A would talk to whatever is in front and start it all over again
            const BOOL waitsForFree = command->condition == COND_FREE || command->condition == COND_MAP;
            if (command->op == OP_MASH && elapsed % 8 < 2 && !(waitsForFree && FrameRate_PlayerIsFreeOnOverworld())) {
                if (command->touch) {
                    sTest.touching = TRUE;
                    sTest.touchX = (u16)command->x;
                    sTest.touchY = (u16)command->y;
                }
                return command->keys;
            }
            return 0;
        case OP_SAVE:
            if (!ConditionMet(command)) {
                if (TimedOut(elapsed, command->timeout, sTest.commandStartMs)) {
                    Fail(command, "the player was never free to save");
                }
                return 0;
            }
            if (!PortGame_Field_Save()) {
                Fail(command, "the save failed");
                return 0;
            }
            printf("[test] saved\n");
            Next();
            continue;
        case OP_GEN5_IMPORT: {
#ifdef GEN5_BATTLES
            if (elapsed == 0) {
                const char *rom = getenv("POKEPLATINUM_GEN5_ROM");
                if (rom == NULL || rom[0] == '\0') {
                    Fail(command, "no POKEPLATINUM_GEN5_ROM to import");
                    return 0;
                }
                Gen5Rom_Import(rom, FALSE);
                return 0;
            }
            Gen5Rom_Update();
            const enum Gen5RomState state = Gen5Rom_State();
            if (state == GEN5_ROM_IMPORTING) {
                if (elapsed % 300 == 0) {
                    printf("[test] %s\n", Gen5Rom_Status());
                }
                if (TimedOut(elapsed, command->timeout, sTest.commandStartMs)) {
                    Fail(command, "the import is taking too long");
                }
                return 0;
            }
            printf("[test] gen5: %s\n", Gen5Rom_Status());
            if (state != GEN5_ROM_READY) {
                Fail(command, "the import failed");
                return 0;
            }
            Next();
            continue;
#else
            Fail(command, "built without the Gen 5 code (-Dpokebw2)");
            return 0;
#endif
        }
        case OP_GEN5_BATTLE:
#ifdef GEN5_BATTLES
            if (!ConditionMet(command)) {
                if (TimedOut(elapsed, command->timeout, sTest.commandStartMs)) {
                    Fail(command, "the player was never free for the battle");
                }
                return 0;
            }
            if (!Gen5Battle_StartDebug(command->x, command->y)) {
                Fail(command, "the Gen 5 battle couldn't start (no BW2 ROM imported?)");
                return 0;
            }
            sTest.freeFrames = 0;
            Next();
            return 0;
#else
            Fail(command, "built without the Gen 5 code (-Dpokebw2)");
            return 0;
#endif
        case OP_SCRIPT:
            if (!ConditionMet(command)) {
                if (TimedOut(elapsed, command->timeout, sTest.commandStartMs)) {
                    Fail(command, "the player was never free for the script");
                }
                return 0;
            }
            ScriptManager_Set(DEBUG_GetFieldSystem(), command->x, NULL);
            sTest.freeFrames = 0;
            Next();
            return 0;
        case OP_LEADER: {
            if (!ConditionMet(command)) {
                if (TimedOut(elapsed, command->timeout, sTest.commandStartMs)) {
                    Fail(command, "the player was never free for the encounter effect");
                }
                return 0;
            }
            static BOOL sLeaderDone;
            EncounterEffect_Start(ENCEFF_CUTIN_LEADER_ROARK + command->x, DEBUG_GetFieldSystem(), &sLeaderDone);
            Next();
            return 0;
        }
        case OP_APP: {
            if (!ConditionMet(command)) {
                if (TimedOut(elapsed, command->timeout, sTest.commandStartMs)) {
                    Fail(command, "the player was never free for the application");
                }
                return 0;
            }
            FieldSystem *fieldSystem = DEBUG_GetFieldSystem();
            static ItemUseContext sItemUseCtx;
            if (command->x == 10) {
                sTestReminder.slot = command->y;
                sTestReminder.move = (u16)command->frames;
                FieldSystem_CreateTask(fieldSystem, MoveReminderTask, NULL);
            } else if (command->x == 1) {
                FieldSystem_OpenBag(fieldSystem, &sItemUseCtx);
            } else if (command->x == 2) {
                sub_0203D30C(fieldSystem, NULL);
            } else if (command->x == 9) {
                // The party as the bag opens it to give an item (Potion): pick the Pokemon to give it to
                static FieldMoveContext sGiveContext;
                FieldMoves_SetUsableMoves(fieldSystem, &sGiveContext);
                PartyMenu *partyMenu = Heap_Alloc(HEAP_ID_FIELD2, sizeof(PartyMenu));
                memset(partyMenu, 0, sizeof(PartyMenu));
                partyMenu->party = SaveData_GetParty(fieldSystem->saveData);
                partyMenu->bag = SaveData_GetBag(fieldSystem->saveData);
                partyMenu->mailbox = SaveData_GetMailbox(fieldSystem->saveData);
                partyMenu->options = SaveData_GetOptions(fieldSystem->saveData);
                partyMenu->fieldMoveContext = &sGiveContext;
                partyMenu->type = PARTY_MENU_TYPE_BASIC;
                partyMenu->mode = PARTY_MENU_MODE_GIVE_ITEM;
                partyMenu->usedItemID = ITEM_POTION;
                partyMenu->fieldSystem = fieldSystem;
                FieldSystem_StartChildProcess(fieldSystem, &gPokemonPartyAppTemplate, partyMenu);
            } else if (command->x == 8) {
                static FieldMoveContext sMoveContext;
                FieldMoves_SetUsableMoves(fieldSystem, &sMoveContext);
                FieldSystem_OpenPartyMenu(fieldSystem, &sMoveContext, 0);
            } else if (command->x == 7) {
                static PokemonStorageSession sPcSession;
                sPcSession.saveData = fieldSystem->saveData;
                sPcSession.boxMode = 0;
                FieldSystem_OpenPokemonStorage(fieldSystem, &sPcSession);
            } else if (command->x == 6) {
                FieldSystem_GetPartyMenuMonSummary(0, fieldSystem, 0);
            } else if (command->x == 5) {
                FieldSystem_OpenPartyMenu_SelectPokemon(0, fieldSystem);
            } else {
                TownMapContext *townMapCtx = Heap_Alloc(HEAP_ID_FIELD2, sizeof(TownMapContext));
                TownMapContext_Init(fieldSystem, townMapCtx, command->x == 3 ? TOWN_MAP_MODE_ITEM : TOWN_MAP_MODE_FLY);
                FieldSystem_OpenTownMap(fieldSystem, townMapCtx);
            }
            sTest.freeFrames = 0;
            Next();
            return 0;
        }
        case OP_JUMP:
            if (!ConditionMet(command)) {
                if (TimedOut(elapsed, command->timeout, sTest.commandStartMs)) {
                    Fail(command, "the player was never free for the jump");
                }
                return 0;
            }
            GUI_MapJump_JumpToMap(command->map, command->x, command->y);
            sTest.freeFrames = 0;
            Next();
            return 0;
        case OP_FLY:
            if (!ConditionMet(command)) {
                if (TimedOut(elapsed, command->timeout, sTest.commandStartMs)) {
                    Fail(command, "the player was never free for Fly");
                }
                return 0;
            }
            {
                FieldSystem *fieldSystem = DEBUG_GetFieldSystem();
                FlyContext *flyCtx = FlyContext_New(HEAP_ID_FIELD2, fieldSystem,
                    Party_GetPokemonBySlotIndex(SaveData_GetParty(SaveData_Ptr()), command->frames), command->map, command->x,
                    command->y);
                FieldSystem_CreateTask(fieldSystem, FieldMoves_FlyTask, flyCtx);
            }
            sTest.freeFrames = 0;
            Next();
            return 0;
        case OP_WILD:
            if (!ConditionMet(command)) {
                if (TimedOut(elapsed, command->timeout, sTest.commandStartMs)) {
                    Fail(command, "the player was never free for the encounter");
                }
                return 0;
            }
            if (!(command->map == 6 ? GUI_CreateMon_StartCatchingTutorial()
                    : command->map == 5 ? GUI_CreateMon_StartRoamerEncounter(command->x, command->y)
                    : command->map >= 3 ? GUI_CreateMon_StartLegendaryBattle(command->x, command->y, command->map - 2)
                    : command->map == 2 ? GUI_CreateMon_StartSafariEncounter(command->x, command->y, command->frames)
                    : command->map ? GUI_CreateMon_StartBattle(command->x, command->y, 0, 0)
                                   : GUI_CreateMon_StartWildEncounterShiny(command->x, command->y, command->frames))) {
                Fail(command, "the wild encounter couldn't start");
                return 0;
            }
            sTest.freeFrames = 0;
            Next();
            return 0;
        case OP_TRAINER:
            if (!ConditionMet(command)) {
                if (TimedOut(elapsed, command->timeout, sTest.commandStartMs)) {
                    Fail(command, "the player was never free for the battle");
                }
                return 0;
            }
            // y < 0: trainers A B [PARTNER] (y is -B, map the partner)
            if (!(command->y < 0 ? GUI_CreateMon_StartTrainerBattle(command->x, -command->y, command->map)
                                 : GUI_CreateMon_StartBattle(0, 0, command->x, command->y))) {
                Fail(command, "the trainer battle couldn't start");
                return 0;
            }
            sTest.freeFrames = 0;
            Next();
            return 0;
        case OP_FOLLOWER_BALL:
            FollowingHack_TestBall(DEBUG_GetFieldSystem(), command->x);
            Next();
            continue;
        case OP_ITEM:
            if (!Bag_TryAddItem(SaveData_GetBag(SaveData_Ptr()), command->x, command->y, HEAP_ID_APPLICATION)) {
                Fail(command, "no room in the bag");
                return 0;
            }
            printf("[test] item %d x%d\n", command->x, command->y);
            Next();
            continue;
        case OP_OBJPAL:
            for (int screen = 0; screen < 2; screen++) {
                const u16 *pltt = screen == 0 ? GetHardwareMainObjPaletteAddress() : GetHardwareSubObjPaletteAddress();
                char used[17];
                for (int slot = 0; slot < 16; slot++) {
                    int colors = 0;
                    for (int c = 1; c < 16; c++) {
                        colors += pltt[slot * 16 + c] != 0;
                    }
                    used[slot] = colors == 0 ? '.' : 'x';
                }
                used[16] = 0;
                printf("[test] OBJ palettes (%s): %s\n", screen == 0 ? "main" : "sub", used);
            }
            Next();
            continue;
        case OP_USE: {
            Party *party = SaveData_GetParty(SaveData_Ptr());
            if (command->y < 0 || command->y >= Party_GetCurrentCount(party)) {
                Fail(command, "no Pokemon in that slot");
                return 0;
            }
            Pokemon *mon = Party_GetPokemonBySlotIndex(party, command->y);
            if (Pokemon_CheckItemEffects(mon, command->x, 0, HEAP_ID_APPLICATION)) {
                Pokemon_ApplyItemEffects(mon, command->x, 0, 0, HEAP_ID_APPLICATION);
                printf("[test] item %d used on slot %d: level %u, HP %u\n", command->x, command->y,
                    (unsigned)Pokemon_GetValue(mon, MON_DATA_LEVEL, NULL), (unsigned)Pokemon_GetValue(mon, MON_DATA_HP, NULL));
            } else {
                printf("[test] item %d has no effect on slot %d\n", command->x, command->y);
            }
            Next();
            continue;
        }
        case OP_GIVE:
            if (!GUI_CreateMon_GenPokemon(command->x, command->y)) {
                Fail(command, "the party is full");
                return 0;
            }
            printf("[test] gave species %d at level %d\n", command->x, command->y);
            Next();
            continue;
        case OP_EGG: {
            SaveData *save = SaveData_Ptr();
            Party *party = SaveData_GetParty(save);
            if (Party_GetCurrentCount(party) >= MAX_PARTY_SIZE) {
                Fail(command, "the party is full");
                return 0;
            }
            Pokemon *egg = Pokemon_New(HEAP_ID_APPLICATION);
            Pokemon_Init(egg);
            Egg_CreateEgg(egg, command->x, 1, SaveData_GetTrainerInfo(save), 3, 0);
            if (command->y) {
                u32 cycles = 0; // the party's first egg to hatch is the one with no cycle left
                Pokemon_SetValue(egg, MON_DATA_FRIENDSHIP, &cycles);
            }
            Party_AddPokemon(party, egg);
            Heap_Free(egg);
            printf("[test] gave an egg of species %d\n", command->x);
            if (command->y) {
                GUI_CreateMon_StartEggHatch();
                printf("[test] the egg hatches\n");
            }
            Next();
            continue;
        }
        case OP_RELEASE: {
            Party *party = SaveData_GetParty(SaveData_Ptr());
            if (command->x < 0 || command->x >= Party_GetCurrentCount(party) || Party_GetCurrentCount(party) <= 1) {
                Fail(command, "no Pokemon in that slot, or it's the last one");
                return 0;
            }
            Party_RemovePokemonBySlotIndex(party, command->x);
            printf("[test] party slot %d released\n", command->x);
            Next();
            continue;
        }
        case OP_LEAD:
            Party_SwapSlots(SaveData_GetParty(SaveData_Ptr()), 0, command->x);
            printf("[test] party slot %d to the front\n", command->x);
            Next();
            continue;
        case OP_FAINT: {
            Party *party = SaveData_GetParty(SaveData_Ptr());
            if (command->x < 0 || command->x >= Party_GetCurrentCount(party)) {
                Fail(command, "no Pokemon in that slot");
                return 0;
            }
            u32 hp = 0;
            Pokemon_SetValue(Party_GetPokemonBySlotIndex(party, command->x), MON_DATA_HP, &hp);
            printf("[test] party slot %d fainted\n", command->x);
            Next();
            continue;
        }
        case OP_DEX:
            Pokedex_ObtainPokedex(SaveData_GetPokedex(SaveData_Ptr()));
            printf("[test] the Pokedex obtained\n");
            Next();
            continue;
        case OP_LEARN: {
            Pokemon *lead = Party_GetPokemonBySlotIndex(SaveData_GetParty(SaveData_Ptr()), 0);
            u32 move = command->x;
            Pokemon_SetValue(lead, MON_DATA_MOVE1, &move);
            u32 pp = Pokemon_GetValue(lead, MON_DATA_MOVE1_MAX_PP, NULL);
            Pokemon_SetValue(lead, MON_DATA_MOVE1_PP, &pp);
            printf("[test] the lead's first move is %d\n", command->x);
            Next();
            continue;
        }
        case OP_TEACH: {
            Pokemon *mon = Party_GetPokemonBySlotIndex(SaveData_GetParty(SaveData_Ptr()), 0);
            u32 move = command->x;
            u32 pp = 20;
            if (command->y == -4) {
                Pokemon *target = Party_GetPokemonBySlotIndex(SaveData_GetParty(SaveData_Ptr()), command->frames);
                for (int i = 0; i < 6; i++) {
                    u32 iv = 30 | (command->x >> i & 1);
                    Pokemon_SetValue(target, MON_DATA_HP_IV + i, &iv);
                }
                Pokemon_CalcLevelAndStats(target);
                printf("[test] slot %d has IV bits %d\n", command->frames, command->x);
                Next();
                continue;
            }
            if (command->y == -2) {
                Pokemon_SetValue(mon, MON_DATA_ABILITY, &move);
                printf("[test] the first Pokemon has ability %d\n", command->x);
                Next();
                continue;
            }
            if (command->y == -3) {
                FieldOverworldState_SetWeather(SaveData_GetFieldOverworldState(SaveData_Ptr()), (u16)command->x);
                printf("[test] the weather is %d\n", command->x);
                Next();
                continue;
            }
            if (command->y < 0) {
                Pokemon_SetValue(mon, MON_DATA_HELD_ITEM, &move);
                printf("[test] the first Pokemon holds item %d\n", command->x);
                Next();
                continue;
            }
            Pokemon_SetValue(mon, MON_DATA_MOVE1 + command->y, &move);
            Pokemon_SetValue(mon, MON_DATA_MOVE1_PP + command->y, &pp);
            printf("[test] taught move %d in slot %d\n", command->x, command->y);
            Next();
            continue;
        }
        case OP_PARTY: {
            SaveData *save = SaveData_Ptr();
            Party *party = SaveData_GetParty(save);
            for (int i = 0; i < Party_GetCurrentCount(party); i++) {
                Pokemon *mon = Party_GetPokemonBySlotIndex(party, i);
                printf("[test] party %d: species %u form %u item %u level %u ball %u OT %u HP %u/%u nickname %u\n", i,
                    (unsigned)Pokemon_GetValue(mon, MON_DATA_SPECIES, NULL), (unsigned)Pokemon_GetValue(mon, MON_DATA_FORM, NULL),
                    (unsigned)Pokemon_GetValue(mon, MON_DATA_HELD_ITEM, NULL),
                    (unsigned)Pokemon_GetValue(mon, MON_DATA_LEVEL, NULL),
                    (unsigned)Pokemon_GetValue(mon, MON_DATA_POKEBALL, NULL),
                    (unsigned)Pokemon_GetValue(mon, MON_DATA_OT_ID, NULL),
                    (unsigned)Pokemon_GetValue(mon, MON_DATA_HP, NULL),
                    (unsigned)Pokemon_GetValue(mon, MON_DATA_MAX_HP, NULL),
                    (unsigned)Pokemon_GetValue(mon, MON_DATA_HAS_NICKNAME, NULL));
                printf("[test] party %d: IVs %u/%u/%u/%u/%u/%u EXP %u%s\n", i,
                    (unsigned)Pokemon_GetValue(mon, MON_DATA_HP_IV, NULL), (unsigned)Pokemon_GetValue(mon, MON_DATA_ATK_IV, NULL),
                    (unsigned)Pokemon_GetValue(mon, MON_DATA_DEF_IV, NULL), (unsigned)Pokemon_GetValue(mon, MON_DATA_SPEED_IV, NULL),
                    (unsigned)Pokemon_GetValue(mon, MON_DATA_SPATK_IV, NULL), (unsigned)Pokemon_GetValue(mon, MON_DATA_SPDEF_IV, NULL),
                    (unsigned)Pokemon_GetValue(mon, MON_DATA_EXPERIENCE, NULL), NuzlockeMode_IsDead(mon) ? ", dead (Nuzlocke)" : "");
                printf("[test] party %d: EVs %u/%u/%u/%u/%u/%u\n", i,
                    (unsigned)Pokemon_GetValue(mon, MON_DATA_HP_EV, NULL), (unsigned)Pokemon_GetValue(mon, MON_DATA_ATK_EV, NULL),
                    (unsigned)Pokemon_GetValue(mon, MON_DATA_DEF_EV, NULL), (unsigned)Pokemon_GetValue(mon, MON_DATA_SPEED_EV, NULL),
                    (unsigned)Pokemon_GetValue(mon, MON_DATA_SPATK_EV, NULL), (unsigned)Pokemon_GetValue(mon, MON_DATA_SPDEF_EV, NULL));
                printf("[test] party %d: moves %u/%u %u/%u %u/%u %u/%u\n", i,
                    (unsigned)Pokemon_GetValue(mon, MON_DATA_MOVE1, NULL), (unsigned)Pokemon_GetValue(mon, MON_DATA_MOVE1_PP, NULL),
                    (unsigned)Pokemon_GetValue(mon, MON_DATA_MOVE2, NULL), (unsigned)Pokemon_GetValue(mon, MON_DATA_MOVE2_PP, NULL),
                    (unsigned)Pokemon_GetValue(mon, MON_DATA_MOVE3, NULL), (unsigned)Pokemon_GetValue(mon, MON_DATA_MOVE3_PP, NULL),
                    (unsigned)Pokemon_GetValue(mon, MON_DATA_MOVE4, NULL), (unsigned)Pokemon_GetValue(mon, MON_DATA_MOVE4_PP, NULL));
                // The name as saved (the raw u16 read) and as shown (the String read; Pokémon names in normal case),
                // letters only (others as '?')
                charcode_t saved[MON_NAME_LEN + 1];
                charcode_t shown[MON_NAME_LEN + 1];
                String *shownString = String_Init(MON_NAME_LEN + 1, HEAP_ID_SYSTEM);
                Pokemon_GetValue(mon, MON_DATA_NICKNAME, saved);
                Pokemon_GetValue(mon, MON_DATA_NICKNAME_STRING, shownString);
                String_ToChars(shownString, shown, NELEMS(shown));
                String_Free(shownString);
                char savedText[MON_NAME_LEN + 1], shownText[MON_NAME_LEN + 1];
                for (int pass = 0; pass < 2; pass++) {
                    const charcode_t *src = pass == 0 ? saved : shown;
                    char *dst = pass == 0 ? savedText : shownText;
                    int n = 0;
                    for (; n < MON_NAME_LEN && src[n] != CHAR_EOS; n++) {
                        const charcode_t c = src[n];
                        dst[n] = c >= 0x12B && c <= 0x144 ? (char)('A' + c - 0x12B) : c >= 0x145 && c <= 0x15E ? (char)('a' + c - 0x145) : '?';
                    }
                    dst[n] = '\0';
                }
                printf("[test] party %d: name saved %s shown %s\n", i, savedText, shownText);
            }
            Bag *bag = SaveData_GetBag(save);
            printf("[test] bag: %u Potions, %u Master Balls, %u Poke Balls, %u TM09s\n", (unsigned)Bag_GetItemQuantity(bag, 17, HEAP_ID_APPLICATION),
                (unsigned)Bag_GetItemQuantity(bag, 1, HEAP_ID_APPLICATION), (unsigned)Bag_GetItemQuantity(bag, 4,
                HEAP_ID_APPLICATION), (unsigned)Bag_GetItemQuantity(bag, 336, HEAP_ID_APPLICATION));
            PCBoxes *boxes = SaveData_GetPCBoxes(save);
            for (u32 box = 0; box < MAX_PC_BOXES; box++) {
                for (u32 slot = 0; slot < MAX_MONS_PER_BOX; slot++) {
                    BoxPokemon *boxMon = PCBoxes_GetBoxMonAt(boxes, box, slot);
                    if (BoxPokemon_GetValue(boxMon, MON_DATA_SPECIES_EXISTS, NULL)) {
                        printf("[test] box %u slot %u: species %u ball %u OT %u\n", box + 1, slot,
                            (unsigned)BoxPokemon_GetValue(boxMon, MON_DATA_SPECIES, NULL),
                            (unsigned)BoxPokemon_GetValue(boxMon, MON_DATA_POKEBALL, NULL),
                            (unsigned)BoxPokemon_GetValue(boxMon, MON_DATA_OT_ID, NULL));
                    }
                }
            }
            // Caught in the Pokédex, for each species in the party and boxes (logged above)
            Pokedex *pokedex = SaveData_GetPokedex(save);
            for (int i = 0; i < Party_GetCurrentCount(party); i++) {
                const u16 species = Pokemon_GetValue(Party_GetPokemonBySlotIndex(party, i), MON_DATA_SPECIES, NULL);
                printf("[test] Pokedex: species %u %s\n", species,
                    Pokedex_HasCaughtSpecies(pokedex, species) ? "caught" : "not caught");
            }
            Next();
            continue;
        }
        case OP_HALL_OF_FAME: {
            FieldSystem *fieldSystem = DEBUG_GetFieldSystem();
            if (!ConditionMet(command) || fieldSystem == NULL) {
                if (TimedOut(elapsed, command->timeout, sTest.commandStartMs)) {
                    Fail(command, "the player was never free for the Hall of Fame");
                }
                return 0;
            }
            FieldSystem_CreateTask(fieldSystem, HallOfFameTask, NULL);
            sTest.freeFrames = 0;
            Next();
            return 0;
        }
        case OP_GEN5_SETTING:
            if (command->x == 1) {
                SIM_Config_prj_GetConfig()->gen5Screens = command->frames;
                printf("[test] Gen 5 screens %s\n", command->frames ? "on" : "off");
                Next();
                continue;
            }
            SIM_Config_prj_GetConfig()->gen5Battles = command->frames;
            printf("[test] Gen 5 battles %s\n", command->frames ? "on" : "off");
            Next();
            continue;
        case OP_BATTLE_STYLE:
            Options_SetBattleStyle(SaveData_GetOptions(SaveData_Ptr()),
                command->frames ? OPTIONS_BATTLE_STYLE_SET : OPTIONS_BATTLE_STYLE_SHIFT);
            printf("[test] battle style %s\n", command->frames ? "set" : "shift");
            Next();
            continue;
        case OP_NUZLOCKE:
            if (!ConditionMet(command)) {
                if (TimedOut(elapsed, command->timeout, sTest.commandStartMs)) {
                    Fail(command, "the player was never free");
                }
                return 0;
            }
            // Requests are applied by NuzlockeMode_Update, at the end of this frame
            if (command->x < NUZLOCKE_LEVEL_COUNT) {
                NuzlockeMode_RequestLevel(command->x);
            } else if (command->x < 20) {
                NuzlockeMode_RequestCritGuard(command->x == 11);
            } else {
                u16 areaSpecies = 0;
                const u16 location = PortGame_Field_LocationName();
                const int area = NuzlockeMode_AreaState(location, &areaSpecies);
                printf("[test] nuzlocke: %s%s%s%s; area %u %s %u; cap %d\n", NuzlockeMode_LevelName(NuzlockeMode_Level()),
                    NuzlockeMode_CritGuard() ? ", crit guard" : "", NuzlockeMode_WasDropped() ? ", dropped" : "",
                    NuzlockeMode_BallsReceived() ? ", has had balls" : "", location,
                    area == NUZLOCKE_AREA_CAUGHT ? "caught" : area == NUZLOCKE_AREA_MISSED ? "missed" : "open",
                    areaSpecies, NuzlockeMode_LevelCap());
                // What the Gear shows (port-common's Nuzlocke API, fed by src/port/nuzlocke_gear.c)
                const NuzlockeRun *run = Nuzlocke_Get();
                const NuzlockeArea *gearArea = Nuzlocke_Area(location);
                printf("[test] gear nuzlocke: %s, catch rule %s, encounter %d, %d areas, this one %s; %d deaths\n",
                    Nuzlocke_Enabled() ? "shown" : "hidden", Nuzlocke_CatchRule() ? "on" : "off",
                    Nuzlocke_CurrentEncounter(), run->areaCount,
                    gearArea == NULL ? "open" : gearArea->result == NUZLOCKE_CAUGHT ? "caught" : "missed", run->deathCount);
                u16 statusSpecies = 0;
                static const char *const kStatus[] = { "none", "available", "limited", "failed", "caught" };
                const int status = Nuzlocke_AreaStatus(location, &statusSpecies);
                printf("[test] gear catch status: %s (species %u)\n", kStatus[status], statusSpecies);
                for (int i = 0; i < run->deathCount; i++) {
                    printf("[test] gear death: %s, species %u, Lv %u, location %u, dead %d\n", run->deaths[i].name,
                        run->deaths[i].species, run->deaths[i].level, run->deaths[i].location,
                        Nuzlocke_IsDead(run->deaths[i].personality));
                }
            }
            Next();
            continue;
        case OP_TRAINING: {
            if (!ConditionMet(command)) {
                if (TimedOut(elapsed, command->timeout, sTest.commandStartMs)) {
                    Fail(command, "the player was never free");
                }
                return 0;
            }
            SIM_Config_prj_type *config = SIM_Config_prj_GetConfig();
            NuzlockeModeView view;
            NuzlockeMode_GetView(&view);
            // The save's are applied by NuzlockeMode_Update, at the end of this frame
            if (command->x == 1) {
                TrainingRules_Request(command->y, view.ivMode);
            } else if (command->x == 2) {
                TrainingRules_Request(view.noEVs, command->y);
            } else if (command->x == 3) {
                config->levelCap = command->y;
            } else if (command->x == 4) {
                config->lessGrinding = command->y;
            } else {
                printf("[test] training: No EVs %s, Fixed IVs %d%s, level cap setting %d (cap %d), Less Grinding %s\n",
                    TrainingRules_NoEVs() ? "on" : "off", TrainingRules_IVMode(), view.trainingLocked ? " (locked)" : "",
                    config->levelCap, TrainingRules_LevelCap(), config->lessGrinding ? "on" : "off");
            }
            Next();
            continue;
        }
        case OP_SHOT:
            if (command->frames == 1) {
                // stillshot: every frame is shown for three frames, then the game stops on the one just drawn for as long as
                // the shot takes
                static u32 sStillPresentMs;
                SIM_config_type *config = SIM_GetConfigPtr();
                if (elapsed == 0) {
                    sStillPresentMs = config->testModePresentMs;
                    config->testModePresentMs = 1;
                }
                // The picture is the last frame shown before the stop (its third); a frame the game skips (drawn again
                // before it's shown) puts it off, for a few frames at most
                if (elapsed == 2) {
                    RequestShot(command->text);
                }
                if (elapsed < 3 || (SIM_TestShotPending() && elapsed < 12)) {
                    return 0;
                }
                printf("[test] shot %s\n", command->text);
                fflush(stdout);
                const Uint64 until = SDL_GetTicks64() + SHOT_PAUSE_MS;
                while (SDL_GetTicks64() < until) {
                    SDL_Delay(16);
                }
                config->testModePresentMs = sStillPresentMs;
                Next();
                return 0;
            }
            // The picture is the next frame shown (RequestShot), while the game runs on without input
            RequestShot(command->text);
            printf("[test] shot %s\n", command->text);
            fflush(stdout);
            sTest.pauseUntil = SDL_GetTicks64() + SHOT_PAUSE_MS;
            Next();
            return 0;
        case OP_CARTNAME: {
            char name[96];
            char warning[512];
            RomPatches_DescribeRom(command->text, name, sizeof(name));
            const BOOL warned = SIM_Prj_CartWarning(command->text, warning, sizeof(warning));
            printf("[test] cartname %s: %s%s%s\n", command->text, name, warned ? "; warning: " : "",
                warned ? warning : "");
            Next();
            continue;
        }
        case OP_FAST_FORWARD:
            printf("[test] fastforward %s\n", command->frames ? "on" : "off");
            SIM_SetFastForward(command->frames ? TRUE : FALSE);
            Next();
            continue;
        case OP_SETTINGS:
            printf("[test] settings %s\n", command->text);
            SIM_Settings_Open(command->text[0] != '\0' ? command->text : NULL);
            Next();
            continue;
        case OP_LOG:
            printf("[test] %s\n", command->text);
            Next();
            continue;
        case OP_EXIT:
            printf("[test] %s\n", command->frames == 0 ? "PASS" : "exit");
            fflush(stdout);
            TestScript_ExitExpected();
            exit(command->frames);
        }
    }

    printf("[test] PASS (end of script)\n");
    fflush(stdout);
    TestScript_ExitExpected();
    exit(0);
}

u16 TestScript_Keys(void)
{
    if (!sTest.loaded) {
        Load();
    }
    if (!sTest.active) {
        return 0;
    }
    sTest.frame++;
    if (sTest.frame % 120 == 0 && sTest.current < sTest.count) {
        printf("[test] frame %u at %.1f s: line %d, free for %d frames\n", (unsigned)sTest.frame,
            SDL_GetTicks64() / 1000.0, sTest.commands[sTest.current].line, sTest.freeFrames);
    }
    const u16 keys = Step();
    fflush(stdout);
    return keys;
}

BOOL TestScript_Touch(u16 *x, u16 *y)
{
    if (!sTest.active || !sTest.touching) {
        return FALSE;
    }
    *x = sTest.touchX;
    *y = sTest.touchY;
    return TRUE;
}

void TestScript_OnEvent(enum TestScriptEvent event)
{
    if (!sTest.active) {
        return;
    }
    sTest.eventFrames[event] = sTest.frame + 1;
    printf("[test] event %s\n", sConditionNames[event]);
}
