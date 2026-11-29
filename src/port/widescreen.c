// Widescreen overworld (experimental); see include/port/widescreen.h
#include "port/widescreen.h"
#include "port/enhanced_graphics.h"
#include "port/widescreen_layers.h"

#include <nitro.h>
#include <string.h>
#include <simulator/config/sim_config.h>
#include <simulator/sim.h>

#include "constants/overworld_weather.h"

#include "field/field_system.h"
#include "field/field_system_sub2_t.h"
#include "overlay005/map_name_popup.h"
#include "overlay005/ov5_021D5EB8.h"
#include "overlay005/encounter_effect_core.h"
#include "overlay006/hm_cut_in.h"
#include "applications/bag/application.h"
#include "applications/journal_display/journal_controller.h"
#include "applications/naming_screen.h"
#include "applications/options_menu.h"
#include "applications/pokedex/pokedex_main.h"
#include "applications/rowan_intro/main.h"
#include "applications/title_screen.h"
#include "applications/trainer_case/main.h"
#include "main_menu/application_template.h"
#include "applications/party_menu/main.h"
#include "applications/pc_boxes/box_app_manager.h"
#include "constdata/const_020F410C.h"
#include "applications/town_map/main.h"
#include "port/debug_field.h"
#include "port/gear_data.h"
#include "battle/battle_display.h"
#include "battle/battle_system.h"
#include "battle/healthbox.h"
#include "sprite.h"
#include "sprite_system.h"
#ifdef GEN5_BATTLES
#include "port/gen5_battle.h"
#include "gen5_screens.h"
#include "port/gen5_summary.h"
#endif

#include "bg_window.h"
#include "evolution.h"
#include "camera.h"
#include "start_menu.h"

// The field camera's projection as last computed, and its widening
static const Camera *sFieldCamera = NULL;
static float sFieldRatio = 1.0f;

// The field map is running with no sub-screen open (its camera exists then)
static FieldSystem *ShownFieldSystem(void)
{
    FieldSystem *fieldSystem = DEBUG_GetFieldSystem();
    if (fieldSystem == NULL || fieldSystem->processManager == NULL || fieldSystem->processManager->child != NULL
        || !fieldSystem->runningFieldMap || fieldSystem->camera == NULL) {
        return NULL;
    }
    return fieldSystem;
}

// How the weather's 2D layers go wide: its sprites (rain, snow, sand, ash, hail) repeated across
// the sides, the 4:3 picture wrapping around, and its BG2 picture (fog, sand, clouds, the
// forests' light) drawn across the whole width from its tilemap, which scrolls and repeats.
// FALSE: the scene stays 4:3 (Flash's darkness, a circle of windows drawn line by line)
static BOOL WeatherLayers(FieldSystem *fieldSystem, u8 *objWrap, u8 *wideBgs, u8 *mirrorBgs)
{
    *objWrap = 0;
    *wideBgs = 0;
    *mirrorBgs = 0;
    // An HM's cut-in: its band is BG3 behind a window (its rings mirrored across the sides), and the
    // wind particles and Pokemon that cross it (sprites) continue to the edges
    if (HMCutIn_PortIsPlaying()) {
        *wideBgs |= 1 << 3;
        *mirrorBgs |= 1 << 3;
        *objWrap |= 0x0F;
    }
    // A Gym Leader's encounter effect: its banner is BG3 (mirrored across the sides); the bars that slide across
    // (sprites of priority 1 to 3) continue to the edges, the leader's sprite (priority 0) stays where it is
    if (EncounterEffect_PortGymLeaderPlaying()) {
        *wideBgs |= 1 << 3;
        *mirrorBgs |= 1 << 3;
        *objWrap |= 0x0E;
    }
    if (fieldSystem->unk_04 == NULL || fieldSystem->unk_04->unk_0C == NULL) {
        return TRUE;
    }
    const u32 weather = ov5_021D5FE0(fieldSystem->unk_04->unk_0C);
    if (weather == OVERWORLD_WEATHER_DARK_FLASH) {
        return FALSE;
    }
    BOOL sprites, bg2;
    ov5_PortWeatherLayers(weather, &sprites, &bg2);
    // Not while the start menu is open: its icons are sprites too, at the right of the 4:3 screen
    if (sprites && !StartMenu_PortIsOpen(fieldSystem)) {
        *objWrap |= 0x0F;
    }
    if (bg2) {
        *wideBgs |= 1 << 2;
    }
    return TRUE;
}

// A battle in Black 2 and White 2's engine is shown: its arena is 3D, and its camera is widened
// as the field camera is (Gen5_SetWidescreen, from port/gen5_battle.c)
static BOOL Gen5BattleShown(void)
{
#ifdef GEN5_BATTLES
    return Gen5Battle_IsShown();
#else
    return FALSE;
#endif
}

static BOOL Gen5SummaryShown(void)
{
#ifdef GEN5_BATTLES
    return Gen5Summary_IsActive();
#else
    return FALSE;
#endif
}

// After a catch in BW2's engine: Platinum's Pokedex entry and naming screen, run by the battle's process
static BOOL Gen5PostBattleScreenShown(void)
{
#ifdef GEN5_BATTLES
    return Gen5Battle_PostBattleScreenShown();
#else
    return FALSE;
#endif
}

static BOOL Gen5MoveBgShown(void)
{
#ifdef GEN5_BATTLES
    return Gen5Battle_MoveBgShown();
#else
    return FALSE;
#endif
}

// A full-screen 2D application that fills the wide screen is running over the overworld: the Bag, the party screen, the Journal (also
// the page that opens on loading a save), the Town Map (and the Fly map), the naming screen, and the Pokedex entry and
// naming screen after a catch in BW2's engine (run by the battle's process). They are drawn for 256 pixels; their
// layers' edge columns continue across the sides, so the backgrounds reach the edges of the window and the
// contents (text, lists, the map) stay in the 4:3 middle
// The layers of the wide application whose sides repeat a pixel column of the picture (its background's stripes)
static u8 sStripeBgs;
// and the column they repeat (0 to 1 across the picture)
static float sStripeColumn = 255.0f / 256.0f;

static BOOL WideApplication(u8 *edgeBgs, u8 *edgeMirrorBgs)
{
    sStripeBgs = 0;
    sStripeColumn = 255.0f / 256.0f;
    *edgeBgs = 0x0F;
    *edgeMirrorBgs = 0;
    if (Evolution_PortShown()) {
        // The evolution scene (after a battle in either engine, after a trade): its backdrop (BG3) is a dome of
        // colour, symmetrical, whose rightmost columns are dark: both sides repeat a column near its left edge
        // (mirrored, it showed a seam; its tilemap's other half isn't part of the picture)
        sStripeBgs = 1 << 3;
        sStripeColumn = 2.5f / 256.0f;
        return TRUE;
    }
    if (Gen5PostBattleScreenShown()) {
        return TRUE;
    }
    FieldSystem *fieldSystem = DEBUG_GetFieldSystem();
    if (fieldSystem == NULL || fieldSystem->processManager == NULL || fieldSystem->processManager->child == NULL) {
        return FALSE;
    }
    const OverlayFunc init = fieldSystem->processManager->child->template.init;
    if (init == gPokemonPartyAppTemplate.init) {
        // Only its panels in the 4:3 middle; the background's stripes (BG3) continue evenly to each side by repeating its
        // edge columns, so nothing that moves with the cursor is copied there
        *edgeBgs = 1 << 3;
        sStripeBgs = 1 << 3;
        return TRUE;
    }
    // The Pokedex (its backdrop BG3), the Trainer Card (its paper, BG1) and the options (BG2, the gray of its title
    // bar): the backdrop alone continues, the panels and text stay in the 4:3 middle
    if (init == (OverlayFunc)PokedexMain_Init) {
        *edgeBgs = 1 << 3;
        return TRUE;
    }
    if (init == TrainerCaseApp_Init) {
        // (the paper's right edge column is dark: both sides repeat a column near its left edge)
        *edgeBgs = 1 << 1;
        sStripeBgs = 1 << 1;
        sStripeColumn = 2.5f / 256.0f;
        return TRUE;
    }
    if (init == OptionsMenu_Init) {
        *edgeBgs = 1 << 2;
        return TRUE;
    }
    return init == gBagApplicationTemplate.init || init == (OverlayFunc)JournalController_Init
        || init == TownMap_Init || init == BoxAppMan_Init
        || init == gPokemonSummaryScreenApp.init || init == gNamingScreenAppTemplate.init;
}

// The opening's template (game_opening/ov77_021D25B0.c; main.c declares it the same way)
extern const ApplicationManagerTemplate gOpeningCutsceneAppTemplate;
BOOL GameOpening_PortPastLogo(ApplicationManager *appMan);

// The main loop's own screens, off the field map (Main_PortRunningApp): which of their BG layers fill the sides. Found
// by trying each layer on the shots (docs/thor/dev/widescreen.md)
static BOOL MainScreenLayers(u8 *wideBgs, u8 *edgeBgs)
{
    const ApplicationManager *app = Main_PortRunningApp();
    if (app == NULL) {
        return FALSE;
    }
    const OverlayFunc init = app->template.init;
    if (init == gOpeningCutsceneAppTemplate.init) {
        switch (app->procState) {
        case 1:
            // The copyright and Game Freak's logo: the backdrop's (BG3) red edges continue to the screen's
            *edgeBgs = 1 << 3;
            return TRUE;
        case 2:
            // The city the player runs through and the bands the starters cross: their layers scroll and repeat,
            // drawn across the whole width from their tilemaps. Before them the Pokemon logo stays 4:3: it is on
            // black, and its bubbles (3D) left pieces at the sides of a wide scene
            if (!GameOpening_PortPastLogo((ApplicationManager *)app)) {
                return FALSE;
            }
            *wideBgs = (1 << 1) | (1 << 2) | (1 << 3);
            return TRUE;
        default:
            return FALSE;
        }
    }
    if (init == gTitleScreenAppTemplate.init) {
        // The white frame with its red trim (BG1) continues; the logo stays (its tilemap holds other pictures past
        // the screen: not drawn wide)
        *edgeBgs = 1 << 1;
        return TRUE;
    }
    if (init == gMainMenuAppTemplate.init) {
        // CONTINUE, NEW GAME...: its blue is the backdrop colour, which a wide scene shows across the sides by itself
        return TRUE;
    }
    if (init == RowanIntro_Init) {
        // The yellow backdrop (BG3); the text box and the menus stay in the middle
        *edgeBgs = 1 << 3;
        return TRUE;
    }
    return FALSE;
}

// The HP box end cap (5x33, RGB, pure white is transparent): the enemy's box gets it at its left end, the player's
// mirrored at its right end, when the sides of a wide Platinum battle show the backdrop
static const u8 sCapImage[5 * 33 * 3] = {
    0xFF, 0xFF, 0xFF, 0xD8, 0xD8, 0xD8, 0xD8, 0xD8, 0xD8, 0xD8, 0xD8, 0xD8, 0xD8, 0xD8, 0xD8,
    0xD8, 0xD8, 0xD8, 0xD8, 0xD8, 0xD8, 0x68, 0x70, 0x58, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28,
    0xD8, 0xD8, 0xD8, 0x68, 0x70, 0x58, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28,
    0xD8, 0xD8, 0xD8, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0xA8, 0xA8, 0x90, 0xA8, 0xA8, 0x90,
    0xD8, 0xD8, 0xD8, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0xA8, 0xA8, 0x90, 0xA8, 0xA8, 0x90,
    0xD8, 0xD8, 0xD8, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0xA8, 0xA8, 0x90, 0xA8, 0xA8, 0x90,
    0xD8, 0xD8, 0xD8, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0xA8, 0xA8, 0x90, 0xA8, 0xA8, 0x90,
    0xD8, 0xD8, 0xD8, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0xA8, 0xA8, 0x90, 0xA8, 0xA8, 0x90,
    0xD8, 0xD8, 0xD8, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0xA8, 0xA8, 0x90, 0xA8, 0xA8, 0x90,
    0xD8, 0xD8, 0xD8, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0xA8, 0xA8, 0x90, 0xA8, 0xA8, 0x90,
    0xD8, 0xD8, 0xD8, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0xA8, 0xA8, 0x90, 0xA8, 0xA8, 0x90,
    0xD8, 0xD8, 0xD8, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0xA8, 0xA8, 0x90, 0xA8, 0xA8, 0x90,
    0xD8, 0xD8, 0xD8, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0xA8, 0xA8, 0x90, 0xA8, 0xA8, 0x90,
    0xD8, 0xD8, 0xD8, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0xA8, 0xA8, 0x90, 0xA8, 0xA8, 0x90,
    0xD8, 0xD8, 0xD8, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0xA8, 0xA8, 0x90, 0xA8, 0xA8, 0x90,
    0xD8, 0xD8, 0xD8, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0xA8, 0xA8, 0x90, 0xA8, 0xA8, 0x90,
    0xD8, 0xD8, 0xD8, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0xA8, 0xA8, 0x90, 0xA8, 0xA8, 0x90,
    0xD8, 0xD8, 0xD8, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0xA8, 0xA8, 0x90, 0xA8, 0xA8, 0x90,
    0xD8, 0xD8, 0xD8, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0xA8, 0xA8, 0x90, 0xA8, 0xA8, 0x90,
    0xD8, 0xD8, 0xD8, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0xA8, 0xA8, 0x90, 0xA8, 0xA8, 0x90,
    0xD8, 0xD8, 0xD8, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0xA8, 0xA8, 0x90, 0xA8, 0xA8, 0x90,
    0xD8, 0xD8, 0xD8, 0x60, 0x48, 0x38, 0x60, 0x48, 0x38, 0x60, 0x48, 0x38, 0x60, 0x48, 0x38,
    0xD8, 0xD8, 0xD8, 0x60, 0x48, 0x38, 0x60, 0x48, 0x38, 0x60, 0x48, 0x38, 0x60, 0x48, 0x38,
    0xD8, 0xD8, 0xD8, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28,
    0xD8, 0xD8, 0xD8, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28,
    0xD8, 0xD8, 0xD8, 0x60, 0x48, 0x38, 0x60, 0x48, 0x38, 0x60, 0x48, 0x38, 0x60, 0x48, 0x38,
    0xD8, 0xD8, 0xD8, 0x60, 0x48, 0x38, 0x60, 0x48, 0x38, 0x60, 0x48, 0x38, 0x60, 0x48, 0x38,
    0xD8, 0xD8, 0xD8, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0xA8, 0xA8, 0x90, 0xA8, 0xA8, 0x90,
    0xD8, 0xD8, 0xD8, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0xA8, 0xA8, 0x90, 0xA8, 0xA8, 0x90,
    0xD8, 0xD8, 0xD8, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0xA8, 0xA8, 0x90, 0xA8, 0xA8, 0x90,
    0xD8, 0xD8, 0xD8, 0x68, 0x70, 0x58, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28,
    0xD8, 0xD8, 0xD8, 0xD8, 0xD8, 0xD8, 0x68, 0x70, 0x58, 0x28, 0x30, 0x28, 0x28, 0x30, 0x28,
    0xFF, 0xFF, 0xFF, 0xD8, 0xD8, 0xD8, 0xD8, 0xD8, 0xD8, 0xD8, 0xD8, 0xD8, 0xD8, 0xD8, 0xD8
};

#define CAP_WIDTH  5
#define CAP_HEIGHT 33

// The healthboxes' end caps in a wide Platinum battle. Their sprite positions are the boxes' centres: the enemy's
// box (116 wide, 33 high) reaches 58 to the left of its position, the player's (128 wide, 42 high with the EXP bar)
// 64 to the right. The boxes slide in and out, so the caps follow them
static void UpdateHealthboxCaps(BOOL wideBattle)
{
    SIM_WideStamp stamps[8];
    memset(stamps, 0, sizeof(stamps));
    int count = 0;
    BattleSystem *battleSys = Gear_ActiveBattleSystem();
    if (wideBattle && battleSys != NULL) {
        const int battlers = BattleSystem_GetMaxBattlers(battleSys);
        for (int i = 0; i < battlers && count < 8; i++) {
            BattlerData *battlerData = BattleSystem_GetBattlerData(battleSys, i);
            HealthBox *healthbox = battlerData != NULL ? BattlerData_GetHealthBox(battlerData) : NULL;
            if (healthbox == NULL || healthbox->mainSprite == NULL || healthbox->mainSprite->sprite == NULL
                || !Sprite_GetDrawFlag(healthbox->mainSprite->sprite)) {
                continue;
            }
            const VecFx32 *position = Sprite_GetPosition(healthbox->mainSprite->sprite);
            const int x = position->x >> FX32_SHIFT;
            const int y = position->y >> FX32_SHIFT;
            switch (healthbox->type) {
            case HEALTHBOX_TYPE_ENEMY_SOLO:
            case HEALTHBOX_TYPE_ENEMY_SLOT_1:
            case HEALTHBOX_TYPE_ENEMY_SLOT_2:
                // a double battle's first enemy box is 6 pixels wider (its position is 64, the second's 58)
                stamps[count].x = x - (healthbox->type == HEALTHBOX_TYPE_ENEMY_SLOT_1 ? 64 : 58) - CAP_WIDTH;
                stamps[count].y = y - 16;
                stamps[count].height = CAP_HEIGHT;
                stamps[count].flipX = 0;
                count++;
                break;
            case HEALTHBOX_TYPE_PLAYER_SOLO:
                stamps[count].x = x + 64;
                stamps[count].y = y - 21;
                stamps[count].height = 42;
                stamps[count].extraTop = 1; // the player's HP band is a row lower
                stamps[count].flipX = 1;
                count++;
                break;
            case HEALTHBOX_TYPE_PLAYER_SLOT_1:
            case HEALTHBOX_TYPE_PLAYER_SLOT_2:
                stamps[count].x = x + 64;
                stamps[count].y = y - 16;
                stamps[count].height = CAP_HEIGHT;
                stamps[count].flipX = 1;
                count++;
                break;
            default:
                break;
            }
        }
    }
    SIM_SetWidescreenStampImage(sCapImage, CAP_WIDTH, CAP_HEIGHT);
    SIM_SetWidescreenStamps(3, stamps, count);
}

// The field's windows layer (BG3) for Widescreen_AddFloatingWindows: the start menu's icons and cursor (sprites) move
// with the windows on the right while it is open
static void AddFloatingWindows(WideLayers *layers, FieldSystem *fieldSystem)
{
    BgConfig *bgConfig = fieldSystem->bgConfig;
    if (bgConfig == NULL) {
        return;
    }
    const Background *bg = &bgConfig->bgs[BG_LAYER_MAIN_3];
    if (bg->tilemapBuffer == NULL || bg->xOffset != 0 || bg->yOffset != 0) {
        return;
    }
    int widthTiles = bg->screenSize == BG_SCREEN_SIZE_512x256 || bg->screenSize == BG_SCREEN_SIZE_512x512 ? 64 : 32;
    const u16 *tilemap = bg->tilemapBuffer;
    // The held area toasts are placed by AddAreaToasts: left out of the windows found here (the first 32x32 block of
    // either width is the screen)
    static u16 sWithoutToasts[32 * 24];
    const MapNamePopUp *popUp = fieldSystem->unk_04 != NULL ? fieldSystem->unk_04->mapPopup : NULL;
    if (popUp != NULL && popUp->portPinned) {
        memcpy(sWithoutToasts, tilemap, sizeof(sWithoutToasts));
        for (int row = popUp->portRow; row < popUp->portRow + 2 * WIDE_TOAST_HEIGHT / 8 && row < 24; row++) {
            memset(&sWithoutToasts[row * 32], 0, WIDE_NAME_TOAST_WIDTH / 8 * sizeof(u16));
        }
        tilemap = sWithoutToasts;
        widthTiles = 32;
    }
    Widescreen_AddFloatingWindows(layers, tilemap, widthTiles, BG_LAYER_MAIN_3,
        StartMenu_PortIsOpen(fieldSystem) ? 0x0F : 0);
}

// The start menu's left pixel in the 4:3 picture, with its frame (StartMenu_InitMenu's window at tile 20)
#define START_MENU_LEFT 152
// The name box's right pixel
#define NAME_BOX_RIGHT  134

// The area name's pop-up and Nuzlocke mode's catch status, to the wide screen's edges. Held while the start menu is
// open: the name at the left edge, the status beside the menu where it fits between them, else under the name
static void AddAreaToasts(WideLayers *layers, FieldSystem *fieldSystem)
{
    const MapNamePopUp *popUp = fieldSystem->unk_04 != NULL ? fieldSystem->unk_04->mapPopup : NULL;
    const int side = Widescreen_SideWidth();
    if (popUp == NULL || side <= 0) {
        return;
    }
    if (!popUp->portPinned) {
        if (popUp->task != NULL) {
            Widescreen_AddAreaToasts(layers, BG_LAYER_MAIN_3);
        }
        return;
    }
    const u8 bgBit = 1 << BG_LAYER_MAIN_3;
    const int top = popUp->portRow * 8;
    Widescreen_AddShift(layers, 0, top, WIDE_NAME_TOAST_WIDTH, WIDE_TOAST_HEIGHT, -side, 0, bgBit, 0);
    if (!popUp->portHasStatus) {
        return;
    }
    int dx = START_MENU_LEFT - 2 + side - (popUp->portStatusLeft + popUp->portStatusWidth);
    int dy = -WIDE_TOAST_HEIGHT;
    if (popUp->portStatusLeft + dx < NAME_BOX_RIGHT - side + 2) {
        dx = -side;
        dy = 0;
    }
    Widescreen_AddShift(layers, 0, top + WIDE_TOAST_HEIGHT, WIDE_NAME_TOAST_WIDTH, WIDE_TOAST_HEIGHT, dx, dy, bgBit, 0);
}

void Widescreen_Update(void)
{
    // The stripes are a screen's own (WideApplication sets them): none unless it does this frame
    sStripeBgs = 0;
    sStripeColumn = 255.0f / 256.0f;
    FieldSystem *fieldSystem = ShownFieldSystem();
    u8 objWrap = 0;
    u8 wideBgs = 0;
    u8 mirrorBgs = 0;
    BOOL wideBattle = FALSE;
    BOOL wide = Gen5BattleShown();
    if (!wide && Gear_ActiveBattleSystem() == NULL && fieldSystem != NULL) {
        wide = WeatherLayers(fieldSystem, &objWrap, &wideBgs, &mirrorBgs);
    }
    u8 edgeBgs = Gen5BattleShown() ? (1 << 1) : 0;
    if (!wide && Gear_ActiveBattleSystem() != NULL) {
        // Platinum's battle: its backdrop (BG3) continued across the sides by its edge columns (not mirrored: the
        // bases the Pokémon stand on are part of it and would repeat); the HP boxes and text box stay as they are, in
        // the 4:3 middle
        wide = TRUE;
        wideBgs = 1 << 3;
        wideBattle = TRUE;
    }
    UpdateHealthboxCaps(wideBattle);
    u8 edgeMirrorBgs = 0;
    BOOL scale3D = FALSE;
#ifdef GEN5_BATTLES
    // BW2's party screen (Settings > Battles > Gen 5 screens): the layers it wants, shared with HGSS
    // (gen5/game/gen5_screens.c). Before WideApplication, which would take it for Platinum's party menu (the same
    // template)
    Gen5ScreensWide gen5Wide;
    if (!wide && Gen5Screens_PartyWide(&gen5Wide)) {
        wide = TRUE;
        scale3D = gen5Wide.scale3D;
        wideBgs = gen5Wide.wideBgs;
        edgeBgs = gen5Wide.edgeBgs;
        edgeMirrorBgs = gen5Wide.edgeMirrorBgs;
        sStripeBgs = 0;
    } else
#endif
    if (!wide && WideApplication(&edgeBgs, &edgeMirrorBgs)) {
        wide = TRUE;
        // A screen's 3D sprites (the PC's and Summary's Pokemon) are placed as 2D: libntr keeps them in the 4:3 middle
        scale3D = TRUE;
        if (Gen5SummaryShown()) {
            // BW2's Summary: its grid backdrop (BG3) scrolls, so its edge columns changed every frame and the sides
            // flickered (seen on the Thor); it is drawn across them from its tilemap instead, which repeats seamlessly
            wideBgs = 1 << 3;
            edgeBgs &= ~(1 << 3);
        }
    }
    if (!wide && fieldSystem == NULL && MainScreenLayers(&wideBgs, &edgeBgs)) {
        // The opening, the title screen, Prof. Rowan's introduction: their 3D (if any) placed for 4:3 is kept so
        wide = TRUE;
        scale3D = TRUE;
    }
    WideLayers layers = { 0 };
    // Platinum's battle draws its Pokemon as 3D quads for a 4:3 screen: narrowed so they keep their shape
    layers.scale3D = scale3D || wideBattle;
    layers.wideBgs = wideBgs;
    layers.objWrap = objWrap;
    layers.mirrorBgs = mirrorBgs;
    // BW2's text box (BG1) reaches the edges of the wide screen, its text staying in the middle; so do the ability
    // pop-up's bar and the full-screen moves' backgrounds (Waterfall's water: BG2 or BG3), whose sides mirror the
    // picture where they are patterns. Its HP gauges go a little into the sides
    if (Gen5BattleShown()) {
        edgeBgs |= (1 << 1) | (1 << 2) | (1 << 3);
        if (Gen5MoveBgShown()) {
            edgeMirrorBgs |= (1 << 3);
        }
        Widescreen_AddGen5GaugeShifts(&layers);
    }
    layers.edgeBgs = edgeBgs;
    layers.edgeMirrorBgs = edgeMirrorBgs;
    layers.stripeBgs = sStripeBgs;
    layers.stripeColumn = sStripeColumn;
    // and the party balls' bar, sprites of priority 0 (the Elite Four's and the Champion's encounter effect: its band's
    // halves, sprites of priority 2, reach the edges) that touch the picture's edges (the other priorities hold the
    // gauges, whose edge pixels would smear)
    layers.objEdge = Gen5BattleShown() ? 0x01 : (EncounterEffect_PortEliteFourPlaying() ? 0x04 : 0);
    // The field's floating windows (BG3: the save window, the start menu with its icons, Yes/No) to the wide screen's
    // edges
    if (fieldSystem != NULL && !Gen5BattleShown() && Gear_ActiveBattleSystem() == NULL) {
        AddFloatingWindows(&layers, fieldSystem);
        AddAreaToasts(&layers, fieldSystem);
    }
    Widescreen_ApplyLayers(wide, &layers);
    EnhancedGraphics_Update(!Gen5BattleShown() && Gear_ActiveBattleSystem() == NULL ? fieldSystem : NULL);
}

static float WantedRatio(const Camera *camera)
{
    FieldSystem *fieldSystem = ShownFieldSystem();
    if (fieldSystem == NULL || camera != fieldSystem->camera || !SIM_IsWidescreenActive()) {
        return 1.0f;
    }
    return SIM_WidescreenRatio();
}

fx32 Widescreen_AspectRatio(const Camera *camera, fx32 aspectRatio)
{
    FieldSystem *fieldSystem = DEBUG_GetFieldSystem();
    if (fieldSystem == NULL || camera != fieldSystem->camera) {
        return aspectRatio;
    }
    const float ratio = WantedRatio(camera);
    sFieldCamera = camera;
    sFieldRatio = ratio;
    return ratio == 1.0f ? aspectRatio : (fx32)((float)aspectRatio * ratio);
}

void Widescreen_BeforeFieldRender(FieldSystem *fieldSystem)
{
    Camera *camera = fieldSystem->camera;
    // Only while the field camera is the one in use: the projection is global
    if (camera == NULL || Camera_PortGetActive() != camera) {
        return;
    }
    if (sFieldCamera != camera || sFieldRatio != WantedRatio(camera)) {
        Camera_ComputeProjectionMatrix(camera->projection, camera);
    }
}

int Widescreen_BattleSpreadX(int battlerType)
{
    if (!SIM_IsWidescreenActive()) {
        return 0;
    }

    // Slot 1 of each side is the one nearer the screen's edge... in the player's side the left one, in the enemy's the
    // right one: they move outward, the other slot of the pair the other way
    switch (battlerType) {
    case BATTLER_TYPE_PLAYER_SIDE_SLOT_1:
    case BATTLER_TYPE_ENEMY_SIDE_SLOT_2:
        return -14;
    case BATTLER_TYPE_PLAYER_SIDE_SLOT_2:
    case BATTLER_TYPE_ENEMY_SIDE_SLOT_1:
        return 14;
    }
    return 0;
}
