// The game's pages of libntr's settings screen (simulator/sim_settings.hpp): games, saves,
// gameplay, the Gear, cheats and debugging. Touch- and pad-friendly (simulator/sim_ui.hpp).
#include <nitro.h>
#include <simulator/sim.h>
#include <simulator/sim_carts.h>
#include <simulator/sim_companion.h>
#include <simulator/sim_files.h>
#include <simulator/sim_gui.hpp>
#include <simulator/sim_settings.hpp>
#include <simulator/sim_ui.hpp>

#include <SDL2/SDL.h>

#include <cctype>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>

#include "port/autosave.h"
#include "port/camera_tilt_angle.h"
#include "port/gameplay_options.h"
#include "port/gba_slot.h"
#ifdef GEN5_BATTLES
#include "constants/species.h"
#include "gen5_screens.h"
#include "port/gen5_battle.h"
#include "port/gen5_rom.h"
#endif
#include "port/nuzlocke_mode.h"
#include "port/randomizer.h"
#include "port/save_slots.h"
#include "port/save_sync.h"
#include "port/save_version.h"
#include "port/settings_text.h"
#include "port/text_case.h"
#include "port/training_rules.h"
#include "port/sim_config_prj.h"
#include "port/stuck_report.h"
#include "port/soft_reset.h"

extern "C" {
extern const unsigned char AtkinsonHyperlegible_Regular_ttf[];
extern const unsigned int AtkinsonHyperlegible_Regular_ttf_size;
extern const unsigned char AtkinsonHyperlegible_Bold_ttf[];
extern const unsigned int AtkinsonHyperlegible_Bold_ttf_size;
}

using namespace SIM::UI;

void SaveEditor_Draw(); // gui_save_editor.cpp

// Only this one: the hack's header needs the game's headers, which this file doesn't see
extern "C" BOOL FollowingHack_IsActive(void);

namespace {

void SaveConfig()
{
    SIM_Config_prj_SaveConfigFile(SIM_Config_prj_GetConfig());
}

bool ConfigToggle(const char *label, const char *help, BOOL *value, bool enabled = true)
{
    bool on = *value != FALSE;
    if (Toggle(label, help, &on, enabled)) {
        *value = on ? TRUE : FALSE;
        SaveConfig();
        return true;
    }
    return false;
}

// --- EVs and IVs, per save (port-common's port/training_rules.h; kept in Nuzlocke mode's record) ------------------

int sTrainingWarnNoEVs = -1; // a change waiting for the warning to be accepted (-1: none)
int sTrainingWarnIVMode = 0;

void RequestTrainingRules(bool noEVs, int ivMode)
{
    // Turning an option on (or changing Fixed IVs' value) rewrites the Pokemon the player has: warn first
    if (PortTraining_LocksIVsEVs(noEVs ? TRUE : FALSE, ivMode)) {
        sTrainingWarnNoEVs = noEVs ? 1 : 0;
        sTrainingWarnIVMode = ivMode;
    } else {
        TrainingRules_Request(noEVs ? TRUE : FALSE, ivMode);
    }
}

void DrawTrainingRules()
{
    Section(PORT_SETTINGS_SECTION_EVS_IVS);
    NuzlockeModeView view;
    NuzlockeMode_GetView(&view);
    if (!view.hasSave) {
        sTrainingWarnNoEVs = -1;
        Note(PORT_SETTINGS_EVS_IVS_NO_SAVE);
        return;
    }
    if (sTrainingWarnNoEVs >= 0) {
        Panel(PORT_SETTINGS_EVS_IVS_WARNING_TITLE, PORT_SETTINGS_EVS_IVS_WARNING);
        const int pressed = ButtonPair(PORT_SETTINGS_EVS_IVS_APPLY, PORT_SETTINGS_EVS_IVS_CANCEL, true);
        if (pressed == 1) {
            TrainingRules_Request(sTrainingWarnNoEVs != 0 ? TRUE : FALSE, sTrainingWarnIVMode);
        }
        if (pressed != 0) {
            sTrainingWarnNoEVs = -1;
        }
        return;
    }
    const bool enabled = view.trainingLocked == FALSE;
    if (!enabled) {
        Note(PORT_SETTINGS_EVS_IVS_LOCKED);
    }
    bool noEVs = view.noEVs != FALSE;
    if (Toggle(PORT_SETTINGS_NO_EVS, PORT_SETTINGS_NO_EVS_HELP, &noEVs, enabled)) {
        RequestTrainingRules(noEVs, view.ivMode);
    }
    static const char *const kIVModes[PORT_IV_MODE_COUNT] = { PORT_SETTINGS_FIXED_IVS_OFF, PORT_SETTINGS_FIXED_IVS_0,
        PORT_SETTINGS_FIXED_IVS_15, PORT_SETTINGS_FIXED_IVS_31, PORT_SETTINGS_FIXED_IVS_ADAPTIVE };
    int ivMode = view.ivMode < PORT_IV_MODE_COUNT ? view.ivMode : PORT_IV_MODE_OFF;
    if (Choice(PORT_SETTINGS_FIXED_IVS, PORT_SETTINGS_FIXED_IVS_HELP, &ivMode, kIVModes, PORT_IV_MODE_COUNT, enabled)) {
        RequestTrainingRules(view.noEVs != FALSE, ivMode);
    }
}

// --- Nuzlocke mode (port/nuzlocke_mode.h) ----------------------------------------------------

int sNuzlockeWarnLevel = 0; // a level waiting for the rules to be accepted
double sNuzlockeOffUntil = 0.0;

const char *NuzlockeRules(int level)
{
    switch (level) {
    case NUZLOCKE_SIMPLE:
        return "All IVs are 15. No EXP past the next gym leader's strongest Pokemon. A fainted Pokemon is gone for "
               "good. No items in battle but Poke Balls; trainers use none. The battle style is always SET. Catches "
               "must be nicknamed. Whiting out ends the run for good on this save.";
    case NUZLOCKE_NORMAL:
        return "Simple's rules, and: once you have Poke Balls, only the first Pokemon you meet in each area can be "
               "caught (that species again if it got away), and nothing there after a catch. Shiny Pokemon always can.";
    case NUZLOCKE_HARD:
        return "Normal's rules, and: if that first Pokemon gets away, the area is failed. The level cap is the next "
               "gym leader's weakest Pokemon. Static encounters (legendaries too) count as the area's one. No crit "
               "guard.";
    }
    return "";
}

// A level in one line, under the Level choice (its "i" has the full rules)
const char *NuzlockeSummary(int level)
{
    switch (level) {
    case NUZLOCKE_SIMPLE:
        return "Level cap, no battle items, fainted is gone.";
    case NUZLOCKE_NORMAL:
        return "Simple, plus one catch per area.";
    case NUZLOCKE_HARD:
        return "Normal, plus failed areas and a stricter cap.";
    }
    return "";
}

// Everything a level asks, for the warning before it turns on (Normal and Hard build on the levels below)
std::string NuzlockeAllRules(int level)
{
    std::string rules = NuzlockeRules(NUZLOCKE_SIMPLE);
    for (int i = NUZLOCKE_NORMAL; i <= level; i++) {
        const char *more = NuzlockeRules(i);
        std::string extra = strchr(more, ':') + 2; // without "Simple's rules, and: "
        extra[0] = (char)toupper((unsigned char)extra[0]);
        rules += "\n\n" + extra;
    }
    return rules;
}

void DrawNuzlockeMode()
{
    Section("Nuzlocke mode");
    NuzlockeModeView view;
    NuzlockeMode_GetView(&view);
    if (!view.hasSave) {
        Note("Load or start a game to set this.");
        return;
    }
    if (view.storageError) {
        Status("The Nuzlocke record couldn't be written to the save.", true);
    }
    if (view.dropped) {
        Note("This save left its Nuzlocke run; it can't restart one.");
        return;
    }
    if (sNuzlockeWarnLevel != 0) {
        std::string title = std::string("Nuzlocke mode: ") + NuzlockeMode_LevelName(sNuzlockeWarnLevel);
        Panel(title.c_str(), NuzlockeAllRules(sNuzlockeWarnLevel).c_str());
        Note("Turning it off later, or whiting out, ends it on this save for good.");
        const int pressed = ButtonPair("Turn it on", "Cancel", true);
        if (pressed == 1) {
            NuzlockeMode_RequestLevel(sNuzlockeWarnLevel);
        }
        if (pressed != 0) {
            sNuzlockeWarnLevel = 0;
        }
        return;
    }
    static const char *const kLevels[] = { "Off", "Simple", "Normal", "Hard" };
    int level = view.level;
    if (level == NUZLOCKE_OFF) {
        if (Choice("Nuzlocke mode", "This save only. The rules show before it turns on.",
                &level, kLevels, NUZLOCKE_LEVEL_COUNT) && level != NUZLOCKE_OFF) {
            sNuzlockeWarnLevel = level;
        }
        return;
    }
    int choice = level - 1;
    NextInfo(NuzlockeAllRules(level).c_str());
    if (Choice("Level", NuzlockeSummary(level), &choice, kLevels + 1, NUZLOCKE_LEVEL_COUNT - 1)) {
        NuzlockeMode_RequestLevel(choice + 1);
    }
    bool guard = view.critGuard != FALSE;
    if (Toggle("Crit guard", "No critical hits (except always-crit moves). Not on Hard.", &guard,
            level != NUZLOCKE_HARD)) {
        NuzlockeMode_RequestCritGuard(guard ? TRUE : FALSE);
    }
    const double now = ImGui::GetTime();
    const bool confirming = now < sNuzlockeOffUntil;
    if (Button(confirming ? "Tap again: it can't be turned on again###nuzOff" : "Turn Nuzlocke mode off###nuzOff",
            "Ends this save's Nuzlocke run for good.", confirming)) {
        if (confirming) {
            NuzlockeMode_RequestLevel(NUZLOCKE_OFF);
            sNuzlockeOffUntil = 0.0;
        } else {
            sNuzlockeOffUntil = now + 4.0;
        }
    }
}

// --- Games -----------------------------------------------------------------------------------

std::string sGamesMessage;
int sConfirmSwitch = -1;
Uint64 sConfirmUntil = 0;

void LogSaved(BOOL saved, void *)
{
    sGamesMessage = saved ? "Log saved." : "";
}

void GameAdded(BOOL ok, const char *id)
{
    (void)id;
    sGamesMessage = ok ? "Added. Choose it below to switch to it." : "";
}

Uint64 sResetConfirmUntil = 0;

// A soft reset, as with L+R+Start+Select (tap twice)
void DrawReset(Uint64 now)
{
    const bool allowed = SoftReset_Allowed() != FALSE;
    const bool confirming = allowed && now < sResetConfirmUntil;
    const char *help = !allowed  ? "Not while saving or linked."
        : confirming             ? "Anything unsaved is lost."
                                 : "Back to the title and your last save, like L+R+Start+Select. Nothing is saved.";
    if (Button(confirming ? "Tap again to reset###reset" : "Reset to the title screen###reset", help, confirming, allowed)) {
        if (confirming) {
            sResetConfirmUntil = 0;
            SoftReset_Request();
            SIM::Settings::Close();
        } else {
            sResetConfirmUntil = now + 4000;
        }
    }
}

#ifdef GEN5_BATTLES
// --- Gen 5 battles: the Black 2 or White 2 ROM (port/gen5_rom.h) ---------------------------------

void OnGen5RomPicked(const char *path, void *)
{
    if (path != nullptr) {
#ifdef SDK_BUILD_ANDROID
        // The picker's copy in the app's folder: no need to keep it
        Gen5Rom_Import(path, TRUE);
#else
        Gen5Rom_Import(path, FALSE);
#endif
    }
}

void DrawGen5Rom()
{
    Gen5Rom_Update();
    const enum Gen5RomState state = Gen5Rom_State();
    const char *game = Gen5Rom_GameName();
    Section("Black 2 or White 2");
    if (game != nullptr) {
        std::string title = std::string("Pokemon ") + game + " (USA)";
        Card(title.c_str(), "Battle files kept by the app (about 270 MB).", true);
    }
    if (state == GEN5_ROM_IMPORTING) {
        Status(Gen5Rom_Status());
    } else if (state == GEN5_ROM_FAILED) {
        Status(Gen5Rom_Status(), true);
    } else if (state == GEN5_ROM_READY) {
        Note(Gen5Rom_Status());
    }
    const bool busy = state == GEN5_ROM_IMPORTING || SIM_Files_IsBusy() != FALSE;
    if (game == nullptr
        && Button("Add Black 2 or White 2",
            "Your own unpatched USA dump. Its files are extracted once; the ROM isn't kept.",
            false, !busy)) {
        SIM_Files_PickToOpen("Black 2 or White 2 (.nds)", ".nds,.*", OnGen5RomPicked, nullptr);
    }
    if (game != nullptr && Button("Remove it", "Deletes the extracted files.", false, !busy)) {
        Gen5Rom_Remove();
    }
}
#endif

void DrawGames()
{
    SIM_Cart carts[SIM_CARTS_MAX];
    int count = SIM_Carts_List(carts);
    const SIM_Cart *current = SIM_Carts_Current();
    const Uint64 now = SDL_GetTicks64();
    if (now > sConfirmUntil) {
        sConfirmSwitch = -1;
    }

    DrawReset(now);
    Section("Your games");

    for (int i = 0; i < count; i++) {
        ImGui::PushID(i);
        const bool playing = strcmp(carts[i].id, current->id) == 0;
        std::string subtitle;
        if (playing) {
            subtitle = "Playing now";
        } else if (sConfirmSwitch == i) {
            subtitle = "Tap again: saves, restarts and switches";
        } else {
            subtitle = "Tap to switch";
        }
        if (carts[i].info[0] != '\0') {
            subtitle += std::string(". ") + carts[i].info;
        }
        if (strstr(carts[i].name, "(modified)") != nullptr) {
            subtitle += ". Eterna doesn't recognise its changes: parts may not work";
        }
        if (Card(carts[i].name, subtitle.c_str(), playing) && !playing) {
            if (sConfirmSwitch == i) {
                SIM_Carts_SwitchTo(carts[i].id);
            } else {
                sConfirmSwitch = i;
                sConfirmUntil = now + 4000;
            }
        }
        ImGui::PopID();
    }
    Status(sGamesMessage.c_str());

    // In an app with a game picker of its own (SinjohDS), games are added there
    if (!SIM::Settings::HasLauncher()
        && Button("Add a game", "A hack like Renegade Platinum, from your ROM and its patches.")) {
        sGamesMessage.clear();
        SIM_Carts_Add(GameAdded);
    }
    // A randomized game: what became what
    const char *log = Randomizer_LogPath();
    if (log != nullptr && Button("Save the randomizer's log", "Every starter, wild Pokemon and trainer team it changed. Spoilers!",
                                 false, SIM_Files_IsBusy() == FALSE)) {
        std::string name = std::string(current->name) + " log.txt";
        SIM_Files_SaveCopy("Save the randomizer's log", log, name.c_str(), LogSaved, nullptr);
    }
    bool ask = SIM_Carts_AskAtLaunch() != FALSE;
    if (Toggle("Choose the game when the app starts", "Only with more than one game installed.", &ask)) {
        SIM_Carts_SetAskAtLaunch(ask ? TRUE : FALSE);
    }
    Note("Saves are per game, settings shared. Switching saves first when it can.");
}

// --- Saves -----------------------------------------------------------------------------------

std::string sSavesStatus;
bool sSavesError = false;
int sSelectedSlot = -1;
int sImportSlot = -1;

void SetSavesStatus(const std::string &text, bool error)
{
    sSavesStatus = text;
    sSavesError = error;
}

void OnImportPicked(const char *path, void *)
{
    if (path == nullptr || sImportSlot < 0) {
        SetSavesStatus("", false);
        return;
    }
    char err[128] = "";
    if (SaveSlots_Import(sImportSlot, path, err, sizeof(err))) {
        char text[96];
        snprintf(text, sizeof(text), "Imported into slot %d.", sImportSlot + 1);
        SetSavesStatus(text, false);
    } else {
        SetSavesStatus(std::string("Import failed: ") + err, true);
    }
#ifdef SDK_BUILD_ANDROID
    // The picker made a private copy for us
    remove(path);
#endif
    sImportSlot = -1;
}

void OnExportDone(BOOL saved, void *)
{
    if (saved) {
        SetSavesStatus("Save exported.", false);
    } else {
        SetSavesStatus("", false);
    }
}

void ExportSlot(int slot)
{
    // Padded to a full 512 KB image (what emulators expect) in a temporary file, then the
    // player chooses where it goes
    const char *tempPath = "export.sav";
    char err[128] = "";
    if (!SaveSlots_Export(slot, tempPath, err, sizeof(err))) {
        SetSavesStatus(std::string("Export failed: ") + err, true);
        return;
    }
    SaveSlotInfo info;
    SaveSlots_GetInfo(slot, &info);
    char name[64];
    if (info.hasSummary && info.name[0] != '\0') {
        snprintf(name, sizeof(name), "Pokemon Platinum - %s (slot %d).sav", info.name, slot + 1);
    } else {
        snprintf(name, sizeof(name), "Pokemon Platinum (slot %d).sav", slot + 1);
    }
    SIM_Files_SaveCopy("Export save", tempPath, name, OnExportDone, nullptr);
}

// --- Save sync -------------------------------------------------------------------------------

// A word on the slot's sync for its card, or nullptr
const char *SyncStateText(int slot)
{
    SaveSyncSlot sync;
    SaveSync_GetSlot(slot, &sync);
    switch (sync.state) {
    case SAVE_SYNC_IN_STEP:
        return "Synced";
    case SAVE_SYNC_SENDING:
        return "Sending to the sync folder";
    case SAVE_SYNC_NEWER_THERE:
        return "A newer save is waiting: it loads on the main menu";
    case SAVE_SYNC_ARRIVING:
        return "A newer save is arriving";
    case SAVE_SYNC_CONFLICT:
        return "Saved on two devices: choose one below";
    case SAVE_SYNC_ERROR:
        return "Couldn't sync";
    default:
        return nullptr;
    }
}

// The other device's save of the slot, when it differs: which to keep
void DrawSlotSync(int slot, bool atMenu)
{
    SaveSyncSlot sync;
    SaveSync_GetSlot(slot, &sync);
    if (sync.state != SAVE_SYNC_CONFLICT && sync.state != SAVE_SYNC_NEWER_THERE) {
        return;
    }
    char text[256];
    if (sync.thereName[0] != '\0') {
        snprintf(text, sizeof(text), "%s saved this slot %s: %s, %d:%02d played, %d badge%s.", sync.thereDevice,
            sync.thereSavedAt[0] != '\0' ? sync.thereSavedAt : "too", sync.thereName, sync.thereHours,
            sync.thereMinutes, sync.thereBadges, sync.thereBadges == 1 ? "" : "s");
    } else {
        snprintf(text, sizeof(text), "%s saved this slot too.", sync.thereDevice);
    }
    Note(text);
    char label[96];
    snprintf(label, sizeof(label), "Use %s's save", sync.thereDevice);
    if (Button(label, atMenu ? "Loads it here; this one is kept as .bak."
                             : "From the main menu only (Games > Reset).",
            sync.state == SAVE_SYNC_CONFLICT, atMenu)) {
        char err[160] = "";
        if (SaveSync_Resolve(slot, FALSE, err, sizeof(err))) {
            SetSavesStatus(slot == SaveSlots_Current() ? "It loads when you close the settings." : "Loaded.", false);
        } else {
            SetSavesStatus(err, true);
        }
    }
    if (sync.state == SAVE_SYNC_CONFLICT && Button("Keep this device's save", "The other device loads it on its main menu.")) {
        char err[160] = "";
        if (SaveSync_Resolve(slot, TRUE, err, sizeof(err))) {
            SetSavesStatus("Kept this one. The other device gets it next.", false);
        } else {
            SetSavesStatus(err, true);
        }
    }
}

void OnSyncFolderPicked(const char *path, void *)
{
    if (path == nullptr) {
        return;
    }
    SaveSync_SetFolder(path);
    SaveSync_CheckNow();
}

void DrawSync()
{
    Section("Sync with your other devices");
    Note("Saves travel through a folder your devices share (Syncthing, network share, cloud drive), and load on "
         "the other one's main menu.");
    const char *folder = SaveSync_Folder();
    const bool busy = SIM_Files_IsBusy() != FALSE;
    if (folder[0] == '\0') {
        if (Button("Choose the sync folder", "The same folder on every device.",
                true, !busy)) {
            SIM_Files_PickFolderPath("Choose the sync folder", OnSyncFolderPicked, nullptr);
        }
    } else {
        bool on = SaveSync_Enabled() != FALSE;
        if (Toggle("Sync saves", nullptr, &on)) {
            SaveSync_SetEnabled(on ? TRUE : FALSE);
            SaveSync_CheckNow();
        }
        char gameFolder[1200];
        SaveSync_GameFolder(gameFolder, sizeof(gameFolder));
        std::string where = std::string("This game's saves go in ") + gameFolder;
        Note(where.c_str());
        if (Button("Choose another folder", nullptr, false, !busy)) {
            SIM_Files_PickFolderPath("Choose the sync folder", OnSyncFolderPicked, nullptr);
        }
    }
    if (!SIM_Files_HasStorageAccess()) {
        if (Button("Allow access to the folder", "Turn on \"All files access\" for this app, then come back.", folder[0] != '\0')) {
            SIM_Files_RequestStorageAccess();
        }
    }
    Status(SaveSync_LastEvent());
    char device[96];
    snprintf(device, sizeof(device), "This device shows as \"%s\".", SIM_DeviceName());
    Note(device);
}

void DrawSaves()
{
    SIM_Config_prj_type *config = SIM_Config_prj_GetConfig();
    const int current = SaveSlots_Current();
    if (sSelectedSlot < 0) {
        sSelectedSlot = current;
    }

    Note("Each slot is a separate game (L / R on the main menu).");
    for (int slot = 0; slot < SAVE_SLOT_COUNT; slot++) {
        SaveSlotInfo info;
        SaveSlots_GetInfo(slot, &info);
        char title[64];
        char subtitle[128];
        if (!info.hasData) {
            snprintf(title, sizeof(title), "Slot %d: empty", slot + 1);
            snprintf(subtitle, sizeof(subtitle), "%s", slot == current ? "In use" : "");
        } else if (info.hasSummary) {
            snprintf(title, sizeof(title), "Slot %d: %s", slot + 1, info.name);
            snprintf(subtitle, sizeof(subtitle), "%s%d:%02d played, %d badge%s%s%s", slot == current ? "In use. " : "",
                info.hours, info.minutes, info.badges, info.badges == 1 ? "" : "s",
                info.savedAt[0] != '\0' ? ", saved " : "", info.savedAt);
        } else {
            snprintf(title, sizeof(title), "Slot %d: saved game", slot + 1);
            snprintf(subtitle, sizeof(subtitle), "%sDetails after first load", slot == current ? "In use. " : "");
        }
        if (info.hasData && SaveVersion_Count() > 0) {
            const size_t used = strlen(subtitle);
            snprintf(subtitle + used, sizeof(subtitle) - used, "%s%s", used > 0 ? ". " : "",
                SaveVersion_Name(SaveVersion_ForSlot(slot)));
        }
        const char *sync = SyncStateText(slot);
        if (sync != nullptr) {
            const size_t used = strlen(subtitle);
            snprintf(subtitle + used, sizeof(subtitle) - used, "%s%s", used > 0 ? ". " : "", sync);
        }
        ImGui::PushID(slot);
        if (Card(title, subtitle, slot == sSelectedSlot)) {
            sSelectedSlot = slot;
            sSavesStatus.clear();
        }
        ImGui::PopID();
    }

    // What to do with the selected slot
    const int slot = sSelectedSlot;
    const bool busy = SIM_Files_IsBusy() != FALSE;
    const bool atMenu = SaveSlots_IsMainMenuActive() != FALSE;
    char label[64];
    snprintf(label, sizeof(label), "Slot %d", slot + 1);
    Section(label);
    if (slot != current) {
        if (Button("Use this slot", atMenu ? "Loads on the main menu." : "From the main menu only (or L / R there).", false, atMenu)) {
            SaveSlots_RequestSwitch(slot);
        }
    }
    const bool inUse = SaveSlots_IsInUse(slot) != FALSE;
    if (Button("Import a save", inUse ? "In use: go to the main menu first."
                                      : "A .sav or .dsv from an emulator or device. The old one is kept as .bak.",
            false, !busy && !inUse)) {
        sImportSlot = slot;
        sSavesStatus.clear();
        SIM_Files_PickToOpen("Import save (.sav / .dsv)", ".sav,.dsv,.bin,.*", OnImportPicked, nullptr);
    }
    SaveSlotInfo info;
    SaveSlots_GetInfo(slot, &info);
    if (Button("Export this save", "A 512 KB .sav that emulators load as is.", false,
            !busy && info.hasData)) {
        sSavesStatus.clear();
        ExportSlot(slot);
    }
    // Renegade Platinum's Complete / Classic: the version this save is played in
    const int versions = SaveVersion_Count();
    if (versions > 0 && info.hasData) {
        const char *names[SIM_CART_VERSIONS_MAX];
        for (int i = 0; i < versions; i++) {
            names[i] = SaveVersion_Name(i);
        }
        int version = SaveVersion_ForSlot(slot);
        if (Choice("Version", inUse ? "In use: go to the main menu first."
                                    : "Change only for a save imported from the other version. Pokemon you have "
                                      "don't change.",
                &version, names, versions, !inUse)) {
            SaveVersion_SetForSlot(slot, version);
            char text[96];
            snprintf(text, sizeof(text), "Slot %d now plays %s.", slot + 1, SaveVersion_Name(version));
            SetSavesStatus(text, false);
        }
    }
    DrawSlotSync(slot, atMenu);
    Status(sSavesStatus.c_str(), sSavesError);

    DrawSync();

    Section("Autosave");
    ConfigToggle("Save automatically", "Every few minutes while exploring.", &config->autosave);
    int minutes = config->autosaveMinutes;
    if (Stepper("Every", nullptr, &minutes, 1, 30, 1, "%d min", config->autosave != FALSE)) {
        config->autosaveMinutes = minutes;
        SaveConfig();
    }
    ConfigToggle("Save when leaving the app", "When closed or sent to the background.", &config->autosaveOnExit);
    Note("Autosave waits until you stand still where SAVE works, after your first own save.");

    const char *reason = nullptr;
    const bool canSave = Autosave_CanSaveNow(&reason) != FALSE;
    std::string help = canSave ? std::string("The same as the menu's SAVE.")
                               : std::string("Not right now: ") + (reason != nullptr ? reason : "the game can't save here");
    if (Button("Save now", help.c_str(), false, canSave)) {
        if (Autosave_SaveNow("Saved")) {
            SetSavesStatus("Saved.", false);
        } else {
            SetSavesStatus("The game could not be saved.", true);
        }
    }
}

// --- Gameplay --------------------------------------------------------------------------------

// The game's clock: hours and days ahead of the device's (night, a weekday's event, a
// time-of-day evolution or encounter without changing the device's clock)
void DrawClock()
{
    SIM_Config_prj_type *config = SIM_Config_prj_GetConfig();
    Section(PORT_SETTINGS_SECTION_CLOCK);
    int days = 0;
    int hours = 0;
    PortClock_Split(config->clockOffsetMinutes, &days, &hours);
    bool changed = Stepper(PORT_SETTINGS_CLOCK_HOURS, nullptr, &hours, -PORT_CLOCK_MAX_HOURS, PORT_CLOCK_MAX_HOURS, 1,
        "%+d h");
    changed |= Stepper(PORT_SETTINGS_CLOCK_DAYS, nullptr, &days, 0, PORT_CLOCK_MAX_DAYS, 1,
        days == 1 ? "%d day" : "%d days");
    if (changed) {
        config->clockOffsetMinutes = PortClock_Join(days, hours);
        SIM_SetClockOffset((long long)config->clockOffsetMinutes * 60);
        SaveConfig();
    }

    // What the game sees now
    char text[96];
    PortClock_Describe(text, sizeof(text), SIM_GetClockOffset());
    Note(text);
}

void DrawGameplay()
{
    SIM_Config_prj_type *config = SIM_Config_prj_GetConfig();
    Section(PORT_SETTINGS_SECTION_TEXT);
    ConfigToggle(PORT_SETTINGS_INSTANT_TEXT, PORT_SETTINGS_INSTANT_TEXT_HELP, &config->instantText);
    ConfigToggle(PORT_SETTINGS_INSTANT_BARS, PORT_SETTINGS_INSTANT_BARS_HELP, &config->instantBars);
    // Pokemon names in normal case (port-common's port/text_case.h): greyed out, and off, for a ROM hack's text
    const bool vanillaText = TextCase_Available() != FALSE;
    BOOL nameCase = vanillaText ? config->pokemonNamesNormalCase : FALSE;
    NextInfo(vanillaText ? PORT_SETTINGS_NAME_CASE_INFO : "");
    ConfigToggle(PORT_SETTINGS_NAME_CASE, vanillaText ? PORT_SETTINGS_NAME_CASE_HELP : PORT_SETTINGS_NAME_CASE_HACK_HELP,
        vanillaText ? &config->pokemonNamesNormalCase : &nameCase, vanillaText);

    Section(PORT_SETTINGS_SECTION_HELPERS);
    NextInfo(PORT_SETTINGS_HM_FREE_INFO("Cut, Fly, Surf, Strength, Rock Smash, Waterfall, Rock Climb and Defog"));
    ConfigToggle(PORT_SETTINGS_HM_FREE, PORT_SETTINGS_HM_FREE_HELP, &config->hmFree);
    ConfigToggle(PORT_SETTINGS_REPEL_PROMPT, PORT_SETTINGS_REPEL_PROMPT_HELP, &config->repelPrompt);
    ConfigToggle(PORT_SETTINGS_EXP_SHARE_ALL, PORT_SETTINGS_EXP_SHARE_ALL_HELP, &config->expShareAll);
    ConfigToggle(PORT_SETTINGS_LESS_GRINDING, PORT_SETTINGS_LESS_GRINDING_HELP, &config->lessGrinding);
#ifdef GEN5_BATTLES
    // Greyed out and on while the Gen 5 screens imply it (gen5/game/gen5_screens_ui.cpp)
    Gen5Screens_DrawInfiniteTMToggle(&config->infiniteTMs, SaveConfig);
#else
    ConfigToggle("Infinite TM uses", "TMs aren't used up. Shops won't buy them; the bag hides their count.", &config->infiniteTMs);
#endif
    Section("Following Pokemon");
    // Following Platinum (in Renegade Platinum or on its own) has followers of its own: this is off then
    const bool hackFollowers = FollowingHack_IsActive() != FALSE;
    BOOL followers = hackFollowers ? FALSE : config->followerPokemon;
    if (hackFollowers) {
        ConfigToggle("Following Pokemon", "Following Platinum's own followers are used instead.",
            &followers, false);
    } else {
        NextInfo("Your first Pokemon that can battle follows you; talk to it to hear its cry. It returns to its "
                 "ball on a bike, while surfing and with a partner. Species without a Platinum overworld sprite "
                 "walk as their party icon.");
        ConfigToggle("Following Pokemon", "Your lead Pokemon walks behind you, as in HeartGold.", &config->followerPokemon);
    }
    DrawTrainingRules();
    DrawClock();
}

// --- Battles: Gen 5 battles and their ROM ------------------------------------------------------

#ifdef GEN5_BATTLES
void DrawBattles()
{
    SIM_Config_prj_type *config = SIM_Config_prj_GetConfig();
    Section("Gen 5 battles");
    NextInfo("Black 2 and White 2's 3D arenas, moving camera, animated Pokemon and Gen 5 rules, keeping your "
             "party, bag, results and catches.\n\nSo far: wild Pokemon (grass, caves, water) and single route "
             "trainers, with Platinum's AI. Double battles, Gym Leaders and the rival stay in Platinum's battles.");
    ConfigToggle("Gen 5 battles", "Black 2 and White 2's battle engine. Needs the ROM below. Experimental.", &config->gen5Battles, Gen5Rom_GameName() != nullptr);
    // Turning it on warns that TMs become infinite first (gen5/game/gen5_screens_ui.cpp, shared with HGSS)
    Gen5Screens_DrawToggle(&config->gen5Screens, SaveConfig);
    NextInfo("The ground, trees and buildings around you, turned to face your opponent. Gym Leaders, Team Galactic "
             "and the Elite Four get backdrops of their own.");
    DrawGen5Rom();
    Section("Try it");
    if (Button("Wild battle in the Gen 5 engine", "A Lv. 5 Bidoof vs. your lead. Close settings to see it.",
            false, Gen5Rom_GameName() != nullptr)) {
        Gen5Battle_StartDebug(SPECIES_BIDOOF, 5);
    }
}
#endif

// --- Challenges: Nuzlocke mode and the level cap -----------------------------------------------

bool ConfigChoice(const char *label, const char *help, int *setting, const int *values, const char *const *labels,
    int count);

void DrawChallenges()
{
    SIM_Config_prj_type *config = SIM_Config_prj_GetConfig();
    DrawNuzlockeMode();
    Section(PORT_SETTINGS_SECTION_LEVEL_CAP);
    static const int kCapValues[PORT_LEVEL_CAP_COUNT] = { PORT_LEVEL_CAP_OFF, PORT_LEVEL_CAP_STANDARD,
        PORT_LEVEL_CAP_HARD };
    static const char *const kCapLabels[PORT_LEVEL_CAP_COUNT] = { PORT_SETTINGS_LEVEL_CAP_OFF,
        PORT_SETTINGS_LEVEL_CAP_STANDARD, PORT_SETTINGS_LEVEL_CAP_HARD };
    ConfigChoice(PORT_SETTINGS_LEVEL_CAP, PORT_SETTINGS_LEVEL_CAP_HELP, &config->levelCap, kCapValues, kCapLabels,
        PORT_LEVEL_CAP_COUNT);
}

// --- Display: the frame rate (after libntr's own settings there) --------------------------------

bool ConfigChoice(const char *label, const char *help, int *setting, const int *values, const char *const *labels,
    int count);

// Display: Camera tilt, right after libntr's Widescreen (SIM::Settings::AddDisplayViewOptions)
void DrawCameraTilt()
{
    SIM_Config_prj_type *config = SIM_Config_prj_GetConfig();
    static const int kTiltValues[PORT_CAMERA_TILT_LEVELS] = { 0, 1, 2 };
    static const char *const kTiltLabels[PORT_CAMERA_TILT_LEVELS] = { PORT_SETTINGS_CAMERA_TILT_STANDARD,
        PORT_SETTINGS_CAMERA_TILT_SLIGHTLY, PORT_SETTINGS_CAMERA_TILT_LOWER };
    ConfigChoice(PORT_SETTINGS_CAMERA_TILT, PORT_SETTINGS_CAMERA_TILT_HELP, &config->cameraTilt, kTiltValues,
        kTiltLabels, PORT_CAMERA_TILT_LEVELS);
}

void DrawFrameRate()
{
    SIM_Config_prj_type *config = SIM_Config_prj_GetConfig();
    Section(PORT_SETTINGS_SECTION_FRAME_RATE);
    ConfigToggle(PORT_SETTINGS_60FPS, PORT_SETTINGS_60FPS_HELP, &config->enable60fps);
    const bool fps60 = config->enable60fps != FALSE;
    ConfigToggle(PORT_SETTINGS_60FPS_SPEED, PORT_SETTINGS_60FPS_SPEED_HELP, &config->enable60fpsSpeedFix, fps60);
    ConfigToggle(PORT_SETTINGS_60FPS_EVERYWHERE, PORT_SETTINGS_60FPS_EVERYWHERE_HELP, &config->enable60fpsEverywhere,
        fps60);
    Section("Drawing");
    ConfigToggle(PORT_SETTINGS_DRAW_EVERY_FRAME, PORT_SETTINGS_DRAW_EVERY_FRAME_HELP, &config->drawEveryFrame);
}

// --- Gear ------------------------------------------------------------------------------------

void DrawGear()
{
    SIM_Config_prj_type *config = SIM_Config_prj_GetConfig();
    if (ConfigToggle("Show the Gear", "Lower screen: battle info, party, encounters, trainer.",
            &config->gearEnabled)) {
        if (!config->gearEnabled) {
            SIM_Companion_SetFullScreen(FALSE);
        }
    }
    static const char *const kLevels[] = { "Vanilla", "Guide", "Everything" };
    static const char *const kHelp[] = {
        "Only what the game itself shows.",
        "Adds encounters, matchups, damage % and turn order; unseen species hidden.",
        "Also IVs/EVs, exact damage and speed, and foes' full teams and sets.",
    };
    int level = config->gearDiscovery;
    if (level < 0 || level > 2) {
        level = GEAR_DISCOVERY_GUIDE;
    }
    if (Choice("What it reveals", kHelp[level], &level, kLevels, 3, config->gearEnabled != FALSE)) {
        config->gearDiscovery = level;
        SaveConfig();
    }
    ConfigToggle("Battle menu on the Gear", "Fight, Bag, Pokemon, Run and moves with matchups on the lower screen.",
        &config->gearBattleControls, config->gearEnabled != FALSE);
    Note("Full / Split (or L3) sizes the Gear.");
}

// --- Cheats ----------------------------------------------------------------------------------

// An int setting picked from a few values
bool ConfigChoice(const char *label, const char *help, int *setting, const int *values, const char *const *labels,
    int count)
{
    int index = 0;
    for (int i = 0; i < count; i++) {
        if (values[i] == *setting) {
            index = i;
        }
    }
    if (Choice(label, help, &index, labels, count)) {
        *setting = values[index];
        SaveConfig();
        return true;
    }
    return false;
}

void DrawCheats()
{
    SIM_Config_prj_type *config = SIM_Config_prj_GetConfig();

    Section("Field moves");
    ConfigToggle("Field moves without badges", "Use them before their badges. Can break story order.",
        &config->hmNoBadges);

    Section("Exploring");
    ConfigToggle("Walk through walls", nullptr, &config->walkThroughWalls);
    ConfigToggle("No wild encounters", "None in grass, caves or water.",
        &config->disableRandomEncounters);
    ConfigToggle("Eggs hatch in a few steps", "Applies to Eggs in your party.", &config->fastEggs);

    Section("Battles");
    static const int kExpValues[] = { 100, 150, 200, 300, 500 };
    static const char *const kExpLabels[] = { "1x", "1.5x", "2x", "3x", "5x" };
    ConfigChoice("EXP from battles", "On top of the game's own bonuses.",
        &config->expPercent, kExpValues, kExpLabels, 5);
    ConfigToggle("Every Poke Ball catches", "The first ball always works.",
        &config->alwaysCatch);
    ConfigToggle("Moves don't use PP", "Your Pokemon never run out of PP.", &config->infinitePP);
    ConfigToggle("Always get away", "Escape wild Pokemon, even when trapped.",
        &config->alwaysEscape);
    ConfigToggle("Run from trainer battles", nullptr, &config->runFromTrainerBattles);

    Section("Pokemon");
    static const int kShinyValues[] = { 0, 1024, 256, 64, 1 };
    static const char *const kShinyLabels[] = { "Normal", "1/1024", "1/256", "1/64", "Always" };
    ConfigChoice("Shiny odds", "Wild Pokemon and Eggs. Normal is 1 in 8192.",
        &config->shinyOdds, kShinyValues, kShinyLabels, 5);
    ConfigToggle("Any Pokemon learns any TM or HM", "Every Pokemon, every TM and HM.", &config->anyTM);
}

// --- GBA slot --------------------------------------------------------------------------------

std::string sGBAStatus;
bool sGBAError = false;

void OnGBASavePicked(const char *path, void *)
{
    if (path == nullptr) {
        return;
    }
    char message[200] = "";
    if (GBASlot_ImportSave(path, message, sizeof(message))) {
        sGBAStatus = message[0] != '\0' ? message : "Save inserted.";
        sGBAError = false;
    } else {
        sGBAStatus = message;
        sGBAError = true;
    }
#ifdef SDK_BUILD_ANDROID
    // The picker made a private copy for us
    remove(path);
#endif
}

void OnGBASaveExported(BOOL saved, void *)
{
    sGBAStatus = saved ? "Save exported." : "";
    sGBAError = false;
}

void DrawGBASlot()
{
    Note("With a Gen 3 game in the slot, some of its Pokemon appear in grass (after the National Pokedex), and "
         "Migrate from... sends Pokemon from its save to Pal Park.");

    Section("Game in the slot");
    const int game = GBASlot_Game();
    BeginTiles("gba_games", 3);
    for (int i = 0; i < GBA_SLOT_GAME_COUNT; i++) {
        if (Tile(GBASlot_GameName(i), nullptr, game == i)) {
            if (i != game) {
                GBASlot_SetGame(i);
                sGBAStatus.clear();
            }
        }
    }
    EndTiles();

    Section("Its save");
    const bool busy = SIM_Files_IsBusy() != FALSE;
    const bool hasSave = GBASlot_HasSave() != FALSE;
    if (hasSave) {
        GBASlotSummary summary;
        GBASlot_GetSummary(&summary);
        char title[64];
        char subtitle[160];
        if (summary.valid) {
            snprintf(title, sizeof(title), "%s, ID %05u", summary.name[0] != '\0' ? summary.name : "Player",
                (unsigned)summary.trainerID);
            snprintf(subtitle, sizeof(subtitle), "%u:%02u played. %u in the party, %u in the PC boxes.",
                (unsigned)summary.hours, (unsigned)summary.minutes, (unsigned)summary.partyCount,
                (unsigned)summary.boxedCount);
            if (game != GBA_SLOT_NONE && summary.family != GBA_SLOT_NONE) {
                const bool matches = (summary.family == GBA_SLOT_RUBY && (game == GBA_SLOT_RUBY || game == GBA_SLOT_SAPPHIRE))
                    || (summary.family == GBA_SLOT_FIRERED && (game == GBA_SLOT_FIRERED || game == GBA_SLOT_LEAFGREEN))
                    || (summary.family == GBA_SLOT_EMERALD && game == GBA_SLOT_EMERALD);
                if (!matches) {
                    snprintf(subtitle, sizeof(subtitle), "%s save, not %s's: choose %s above, or another save.",
                        summary.family == GBA_SLOT_RUBY ? "A Ruby or Sapphire" : summary.family == GBA_SLOT_FIRERED
                            ? "A FireRed or LeafGreen" : "An Emerald",
                        GBASlot_GameName(game), summary.family == GBA_SLOT_RUBY ? "Ruby or Sapphire"
                            : summary.family == GBA_SLOT_FIRERED ? "FireRed or LeafGreen" : "Emerald");
                }
            }
        } else if (game == GBA_SLOT_NONE) {
            snprintf(title, sizeof(title), "A GBA save");
            snprintf(subtitle, sizeof(subtitle), "Choose its game above.");
        } else {
            snprintf(title, sizeof(title), "A GBA save");
            snprintf(subtitle, sizeof(subtitle), "No saved game in it that Platinum can read.");
        }
        Card(title, subtitle);
    } else {
        Note("No save: dual-slot Pokemon appear, but nothing to migrate.");
    }

    if (Button(hasSave ? "Choose another save" : "Choose a save",
            "A GBA emulator's .sav. Platinum uses a copy of it.",
            !hasSave, !busy)) {
        sGBAStatus.clear();
        SIM_Files_PickToOpen("GBA save (.sav)", ".sav,.srm,.fla,.*", OnGBASavePicked, nullptr);
    }
    if (hasSave) {
        if (Button("Export the save", "Migrating removes Pokemon from it. Export to keep playing it.", false, !busy)) {
            sGBAStatus.clear();
            char name[64];
            snprintf(name, sizeof(name), "Pokemon %s.sav", game != GBA_SLOT_NONE ? GBASlot_GameName(game) : "GBA");
            SIM_Files_SaveCopy("Export GBA save", GBASlot_SavePath(), name, OnGBASaveExported, nullptr);
        }
        if (Button("Take the save out", nullptr, false, !busy)) {
            GBASlot_RemoveSave();
            sGBAStatus = "Save taken out.";
            sGBAError = false;
        }
    }
    Status(sGBAStatus.c_str(), sGBAError);
    Note("Migrate from... needs the National Pokedex and a GBA game in the same language.");
}

// --- Debugging (on the Advanced page) --------------------------------------------------------

void DrawDebug()
{
    SIM_Config_prj_type *config = SIM_Config_prj_GetConfig();
    Section("Stuck?");
    {
        const char *report = StuckReport_Text();
        Note(report[0] != '\0' ? report : "The player is free (or was held for less than 10 seconds).");
    }
    Section("Game checks");
    ConfigToggle("Check the game's assertions", "Report failed GF_ASSERTs as a communication error.",
        &config->enableAsserts);
    ConfigToggle("Stop in the debugger on a failed check", nullptr, &config->breakDebuggerOnGfAssert);
    char text[96];
    snprintf(text, sizeof(text), "pokeplatinum %s", SIM_GetProjectGitHash());
    Note(text);
}

} // namespace

// libntr's Link play page: where the link is used in this game
extern "C" const char *SIM_Prj_LinkPlayHint(void)
{
    return "In game: upstairs in a Pokemon Center. Middle counter: Union Room (talk to the other player to trade "
           "or battle). Right counter: Colosseum.";
}

void SIM_Prj_SettingsPages()
{
    // Most often changed first, the same pages and order in both games (port-common's port/settings_text.h): your
    // game (10-20), playing it (30-36), the device (libntr's Display 40, Sound 50, Controls 60), connections (libntr's
    // Link play 68, GBA slot 70), tools (80-90; libntr's Advanced 90)
    SIM::Settings::AddPage(PORT_SETTINGS_PAGE_GAMES,
        SIM::Settings::HasLauncher() ? "Reset to the title, switch games" : "Reset to the title, switch games, add a ROM hack",
        DrawGames, PORT_SETTINGS_ORDER_GAMES);
    SIM::Settings::AddPage(PORT_SETTINGS_PAGE_SAVES, PORT_SETTINGS_SUMMARY_SAVES, DrawSaves, PORT_SETTINGS_ORDER_SAVES);
    SIM::Settings::AddPage(PORT_SETTINGS_PAGE_GAMEPLAY,
        "Text speed, Pokemon names, field moves, Repel, Exp. Share, EXP, TMs, EVs and IVs, following Pokemon, clock",
        DrawGameplay,
        PORT_SETTINGS_ORDER_GAMEPLAY);
#ifdef GEN5_BATTLES
    SIM::Settings::AddPage(PORT_SETTINGS_PAGE_BATTLES, PORT_SETTINGS_SUMMARY_BATTLES, DrawBattles,
        PORT_SETTINGS_ORDER_BATTLES);
#endif
    SIM::Settings::AddPage(PORT_SETTINGS_PAGE_CHALLENGES, "Nuzlocke mode, level cap", DrawChallenges,
        PORT_SETTINGS_ORDER_CHALLENGES);
    SIM::Settings::AddPage(PORT_SETTINGS_PAGE_GEAR, "The lower-screen companion", DrawGear, PORT_SETTINGS_ORDER_GEAR);
    SIM::Settings::AddPage(PORT_SETTINGS_PAGE_DISPLAY, nullptr, DrawFrameRate, PORT_SETTINGS_ORDER_DISPLAY); // appended
    SIM::Settings::AddDisplayViewOptions(DrawCameraTilt);
    SIM::Settings::AddPage(PORT_SETTINGS_PAGE_GBA_SLOT, "Pal Park and dual-slot Pokemon from a GBA save", DrawGBASlot,
        PORT_SETTINGS_ORDER_GBA_SLOT);
    SIM::Settings::AddPage(PORT_SETTINGS_PAGE_CHEATS, "Shiny odds, EXP, catching, PP, walls, encounters", DrawCheats,
        PORT_SETTINGS_ORDER_CHEATS);
    SIM::Settings::AddPage(PORT_SETTINGS_PAGE_SAVE_EDITOR, "Pokemon, items, money, badges, legendary events",
        SaveEditor_Draw, PORT_SETTINGS_ORDER_SAVE_EDITOR);
    SIM::Settings::AddPage(PORT_SETTINGS_PAGE_ADVANCED, nullptr, DrawDebug, PORT_SETTINGS_ORDER_ADVANCED);
}

extern "C" void SIM_Prj_UIFont(const void **regular, int *regularSize, const void **bold, int *boldSize)
{
    *regular = AtkinsonHyperlegible_Regular_ttf;
    *regularSize = (int)AtkinsonHyperlegible_Regular_ttf_size;
    *bold = AtkinsonHyperlegible_Bold_ttf;
    *boldSize = (int)AtkinsonHyperlegible_Bold_ttf_size;
}
