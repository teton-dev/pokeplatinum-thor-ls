#include "overlay005/map_name_popup.h"

#include <nitro.h>

#include "constants/field_base_tiles.h"
#include "constants/heap.h"

#include "field/field_system.h"
#include "field/field_system_sub2_t.h"

#include "bg_window.h"
#include "graphics.h"
#include "heap.h"
#include "map_header.h"
#include "map_header_util.h"
#include "message.h"
#include "string_gf.h"
#include "sys_task.h"
#include "sys_task_manager.h"
#include "text.h"

#ifdef SDK_PORT
#include "../port/charcode_convert.h"
#include "font.h"
#include "port/nuzlocke_toast.h"
#endif

#define POPUP_WIDTH_TILES  17
#define POPUP_HEIGHT_TILES 5
#define POPUP_SIZE_TILES   (POPUP_WIDTH_TILES * POPUP_HEIGHT_TILES)

enum MapNamePopUpState {
    MAP_NAME_POPUP_STATE_END,
    MAP_NAME_POPUP_STATE_SLIDE_IN,
    MAP_NAME_POPUP_STATE_SLIDE_OUT,
    MAP_NAME_POPUP_STATE_WAIT
};

static void MapNamePopUp_CreateWindow(MapNamePopUp *mapPopUp);
static void MapNamePopUp_LoadAreaGfx(MapNamePopUp *mapPopUp, u8 bgLayer, u16 tileStart, u8 plttOffset, u8 unused);
static void MapNamePopUp_Reset(MapNamePopUp *mapPopUp);
static void MapNamePopUp_SetBgConfig(MapNamePopUp *mapPopUp, BgConfig *bgConfig);
static void SysTask_MapNamePopUpWindow(SysTask *task, void *data);
static void MapNamePopUp_DrawWindowFrame(MapNamePopUp *mapPopUp, Window *window, s32 strWidth);
static void MapNamePopUp_StartSlideOut(MapNamePopUp *mapPopUp);
static void MapNamePopUp_PrintMapName(MapNamePopUp *mapPopUp, Window *window, const String *string);

#ifdef SDK_PORT
// Nuzlocke mode: the area's catch status in a second toast at the top right (port/nuzlocke_toast.h), in the free right
// part of this window, so it slides with the name's
#define PORT_TOAST_PLTT 9 // the signpost's palette: it loads its own each time, and the pop-up is gone by then
#define PORT_TOAST_TOP  4 // level with the name's box
#define PORT_TOAST_H    34

static int PortToastTextWidth(const char *text, void *context)
{
    charcode_t chars[24];
    CharCode_FromAscii(text, chars, 24);
    String_CopyChars(context, chars);
    return Font_CalcStringWidth(FONT_SYSTEM, context, 0);
}

static NuzlockeToast sPortToast;

// The area's toast into sPortToast. FALSE: nothing to show here
static BOOL PortBuildNuzlockeToast(u16 location)
{
    String *string = String_Init(24, HEAP_ID_FIELD1);
    const BOOL built = NuzlockeToast_Build(&sPortToast, location, PORT_TOAST_TOP, PORT_TOAST_H, PortToastTextWidth, string);
    String_Free(string);
    return built;
}

// sPortToast into a window, its pixels moved dx
static void PortBlitNuzlockeToast(Window *window, int dx)
{
    const int right = sPortToast.left + sPortToast.width;
    for (int y = 0; y < NUZLOCKE_TOAST_HEIGHT; y++) {
        for (int x = sPortToast.left, end; x < right; x = end) {
            const u8 color = sPortToast.pixels[y][x];
            for (end = x + 1; end < right && sPortToast.pixels[y][end] == color; end++) {
            }
            if (color != 0) {
                Window_FillRectWithColor(window, color, dx + x, y, end - x, 1);
            }
        }
    }
    String *string = String_Init(24, HEAP_ID_FIELD1);
    for (int i = 0; i < 2; i++) {
        const NuzlockeToastText *word = &sPortToast.words[i];
        PortToastTextWidth(word->text, string);
        Text_AddPrinterWithParamsAndColor(window, FONT_SYSTEM, string, dx + word->x, word->y,
            TEXT_SPEED_NO_TRANSFER, TEXT_COLOR(word->color, NUZLOCKE_TOAST_SHADOW_COLOR, 0), NULL);
    }
    String_Free(string);
}

static void PortLoadToastPalette(void)
{
    DC_FlushRange(sPortToast.palette, sizeof(sPortToast.palette));
    GX_LoadBGPltt(sPortToast.palette, PLTT_OFFSET(PORT_TOAST_PLTT), sizeof(sPortToast.palette));
}

// After the name is printed (printing copies the window, which puts its own palette back on all its tiles)
static void PortDrawNuzlockeToast(MapNamePopUp *mapPopUp)
{
    if (PortBuildNuzlockeToast((u16)mapPopUp->entryID)) {
        PortBlitNuzlockeToast(&mapPopUp->window, NUZLOCKE_TOAST_TILE_X * 8);
        Window_CopyToVRAM(&mapPopUp->window);
        Bg_ChangeTilemapRectPalette(mapPopUp->bgConfig, BG_LAYER_MAIN_3, NUZLOCKE_TOAST_TILE_X, 0, NUZLOCKE_TOAST_WIDTH / 8,
            NUZLOCKE_TOAST_HEIGHT / 8, PORT_TOAST_PLTT);
        Bg_CopyTilemapBufferToVRAM(mapPopUp->bgConfig, BG_LAYER_MAIN_3);
        PortLoadToastPalette();
    }
}

// The held toasts' windows use the pop-up graphic's tile range, free while the menu is open (the sliding pop-up's own
// window shares its tiles with the start menu's)
#define PORT_PIN_NAME_TILE   BASE_TILE_MAP_TRANSITION_DROPDOWN
#define PORT_PIN_STATUS_TILE (PORT_PIN_NAME_TILE + POPUP_SIZE_TILES)
#define PORT_PIN_NAME_LEFT   4 // the name box's left pixel: the status box under it starts there too

void MapNamePopUp_PortPin(MapNamePopUp *mapPopUp, int mapHeaderID, int row)
{
    MapNamePopUp_PortUnpin(mapPopUp);
    // A sliding pop-up goes first: it scrolls the whole layer
    if (mapPopUp->task != NULL) {
        MapNamePopUp_Hide(mapPopUp);
    }
    const u32 textID = MapHeader_GetMapLabelTextID(mapHeaderID);
    if (textID == 0) {
        return;
    }
    const u32 windowID = MapHeader_GetMapLabelWindowID(mapHeaderID);
    mapPopUp->windowID = windowID != 0 ? windowID - 1 : 0;
    mapPopUp->entryID = textID;
    mapPopUp->portRow = row;
    mapPopUp->portPinned = TRUE;

    Window_Add(mapPopUp->bgConfig, &mapPopUp->portName, BG_LAYER_MAIN_3, 0, row, POPUP_WIDTH_TILES, POPUP_HEIGHT_TILES, 7,
        PORT_PIN_NAME_TILE);
    const u32 strWidth = MapHeader_LoadString(mapPopUp->msgLoader, mapPopUp->entryID, mapPopUp->string);
    MapNamePopUp_DrawWindowFrame(mapPopUp, &mapPopUp->portName, strWidth);
    MapNamePopUp_PrintMapName(mapPopUp, &mapPopUp->portName, mapPopUp->string);

    mapPopUp->portHasStatus = PortBuildNuzlockeToast((u16)textID);
    if (mapPopUp->portHasStatus) {
        const int room = NUZLOCKE_TOAST_WIDTH - sPortToast.width;
        const int left = room < PORT_PIN_NAME_LEFT ? room : PORT_PIN_NAME_LEFT;
        mapPopUp->portStatusLeft = left;
        mapPopUp->portStatusWidth = sPortToast.width;
        Window_Add(mapPopUp->bgConfig, &mapPopUp->portStatus, BG_LAYER_MAIN_3, 0, row + POPUP_HEIGHT_TILES,
            NUZLOCKE_TOAST_WIDTH / 8, NUZLOCKE_TOAST_HEIGHT / 8, PORT_TOAST_PLTT, PORT_PIN_STATUS_TILE);
        Window_FillTilemap(&mapPopUp->portStatus, 0);
        PortBlitNuzlockeToast(&mapPopUp->portStatus, left - sPortToast.left);
        Window_CopyToVRAM(&mapPopUp->portStatus);
        PortLoadToastPalette();
    }
}

void MapNamePopUp_PortUnpin(MapNamePopUp *mapPopUp)
{
    if (!mapPopUp->portPinned) {
        return;
    }
    mapPopUp->portPinned = FALSE;
    Window_ClearAndCopyToVRAM(&mapPopUp->portName);
    Window_Remove(&mapPopUp->portName);
    if (mapPopUp->portHasStatus) {
        mapPopUp->portHasStatus = FALSE;
        Window_ClearAndCopyToVRAM(&mapPopUp->portStatus);
        Window_Remove(&mapPopUp->portStatus);
    }
}
#endif

static void MapNamePopUp_LoadPalette(void *src, u16 size, u16 offset)
{
    DC_FlushRange(src, PLTT_OFFSET(size));
    GX_LoadBGPltt(src, PLTT_OFFSET(offset), PLTT_OFFSET(size));
}

static void MapNamePopUp_CreateWindow(MapNamePopUp *mapPopUp)
{
    Window_Add(mapPopUp->bgConfig, &mapPopUp->window, BG_LAYER_MAIN_3, 0, 0, 32, 5, 7, BASE_TILE_MESSAGE_WINDOW - (32 * 5));
}

static void MapNamePopUp_LoadAreaGfx(MapNamePopUp *mapPopUp, u8 bgLayer, u16 tileStart, u8 plttOffset, u8 unused)
{

    NNSG2dPaletteData *paletteData;
    u8 narcMemberIdx = mapPopUp->windowID * 2;

    mapPopUp->tiles = Graphics_GetCharData(NARC_INDEX_ARC__AREA_WIN_GRA, narcMemberIdx, FALSE, &mapPopUp->charData, HEAP_ID_FIELD1);
    Bg_LoadTiles(mapPopUp->bgConfig, bgLayer, mapPopUp->charData->pRawData, mapPopUp->charData->szByte, tileStart);
    void *ptr = Graphics_GetPlttData(NARC_INDEX_ARC__AREA_WIN_GRA, narcMemberIdx + 1, &paletteData, HEAP_ID_FIELD1);

    MapNamePopUp_LoadPalette(paletteData->pRawData, 1, plttOffset);
    Heap_Free(ptr);
}

static void MapNamePopUp_DrawWindowFrame(MapNamePopUp *mapPopUp, Window *window, s32 strWidth)
{
    int marginSize = ((strWidth + 8) / 8 * 8) - strWidth;
    int leftMargin = marginSize / 2;

    u8 spareTile;
    if (8 <= (4 + leftMargin)) {
        spareTile = 0;
    } else {
        spareTile = (((8 - (4 + leftMargin)) * 2) + 8 - 1) / 8;
    }

    int width = strWidth;

    int xOffset;
    if (width <= 0) {
        xOffset = 0;
    } else {
        int strWidthTiles = ((width + 8) / 8) + spareTile;
        xOffset = ((strWidthTiles * 8) + 8 - strWidth) / 2;
    }

    mapPopUp->xOffset = (8 - 4) + xOffset;

    MapNamePopUp_LoadAreaGfx(mapPopUp, BG_LAYER_MAIN_3, BASE_TILE_MAP_TRANSITION_DROPDOWN, 7, 0);
    Window_FillTilemap(window, 0);

    for (int i = 0; i < POPUP_SIZE_TILES; i++) {
        Window_BlitBitmapRect(window, mapPopUp->charData->pRawData, i * 8, 0, 8, 8, (i % POPUP_WIDTH_TILES) * 8, (i / POPUP_WIDTH_TILES) * 8, 8, 8);
    }

    Window_CopyToVRAM(window);
    Heap_Free(mapPopUp->tiles);
}

static void MapNamePopUp_Reset(MapNamePopUp *mapPopUp)
{
    mapPopUp->isInited = FALSE;
    mapPopUp->state = MAP_NAME_POPUP_STATE_END;
    mapPopUp->task = NULL;
    mapPopUp->yOffset = 0;
    mapPopUp->timer = 0;
    mapPopUp->shouldSlideIn = FALSE;
    mapPopUp->entryID = 0;
    mapPopUp->bgConfig = NULL;
}

static void MapNamePopUp_SetBgConfig(MapNamePopUp *mapPopUp, BgConfig *bgConfig)
{
    MapNamePopUp_Reset(mapPopUp);
    mapPopUp->bgConfig = bgConfig;
}

static void SysTask_MapNamePopUpWindow(SysTask *task, void *data)
{
    u32 strWidth;
    MapNamePopUp *mapPopUp = data;

    switch (mapPopUp->state) {
    case MAP_NAME_POPUP_STATE_SLIDE_IN:
        mapPopUp->yOffset -= 4;

        if (mapPopUp->yOffset < 0) {
            mapPopUp->yOffset = 0;
        }

        Bg_SetOffset(mapPopUp->bgConfig, BG_LAYER_MAIN_3, BG_OFFSET_UPDATE_SET_Y, mapPopUp->yOffset);

        if (mapPopUp->yOffset == 0) {
            mapPopUp->timer = 0;
            mapPopUp->state = MAP_NAME_POPUP_STATE_WAIT;
        }

        break;
    case MAP_NAME_POPUP_STATE_WAIT:
        mapPopUp->timer++;

        if (mapPopUp->timer >= 60) {
            mapPopUp->timer = 0;
            mapPopUp->state = MAP_NAME_POPUP_STATE_SLIDE_OUT;
        }

        break;
    case MAP_NAME_POPUP_STATE_SLIDE_OUT:
        mapPopUp->yOffset += 4;

        if (mapPopUp->yOffset > 38) {
            mapPopUp->yOffset = 38;
        }

        Bg_SetOffset(mapPopUp->bgConfig, BG_LAYER_MAIN_3, BG_OFFSET_UPDATE_SET_Y, mapPopUp->yOffset);

        if (mapPopUp->yOffset == 38) {
            if (mapPopUp->shouldSlideIn) {
                mapPopUp->shouldSlideIn = FALSE;

                strWidth = MapHeader_LoadString(mapPopUp->msgLoader, mapPopUp->entryID, mapPopUp->string);

                MapNamePopUp_DrawWindowFrame(mapPopUp, &mapPopUp->window, strWidth);
                MapNamePopUp_PrintMapName(mapPopUp, &mapPopUp->window, mapPopUp->string);
#ifdef SDK_PORT
                PortDrawNuzlockeToast(mapPopUp);
#endif
                mapPopUp->state = MAP_NAME_POPUP_STATE_SLIDE_IN;
            } else {
                MapNamePopUp_Hide(mapPopUp);
                return;
            }
        }

        break;
    case MAP_NAME_POPUP_STATE_END:
    default:
        break;
    }
}

static void MapNamePopUp_PrintMapName(MapNamePopUp *mapPopUp, Window *window, const String *string)
{
    TextColor color = TEXT_COLOR(3, 2, 0);
    Text_AddPrinterWithParamsAndColor(window, FONT_SYSTEM, string, mapPopUp->xOffset, 8 * 2, TEXT_SPEED_INSTANT, color, NULL);
}

static void MapNamePopUp_StartSlideOut(MapNamePopUp *mapPopUp)
{
    mapPopUp->state = MAP_NAME_POPUP_STATE_SLIDE_OUT;
    mapPopUp->timer = 0;
}

MapNamePopUp *MapNamePopUp_Create(BgConfig *bgConfig)
{
    MapNamePopUp *mapPopUp = Heap_Alloc(HEAP_ID_FIELD1, sizeof(MapNamePopUp));
    mapPopUp->string = String_Init(22, HEAP_ID_FIELD1);

    MapNamePopUp_SetBgConfig(mapPopUp, bgConfig);
    MapNamePopUp_CreateWindow(mapPopUp);
#ifdef SDK_PORT
    mapPopUp->portPinned = FALSE;
    mapPopUp->portHasStatus = FALSE;
#endif

    mapPopUp->msgLoader = MessageLoader_Init(MSG_LOADER_LOAD_ON_DEMAND, NARC_INDEX_MSGDATA__PL_MSG, TEXT_BANK_LOCATION_NAMES, HEAP_ID_FIELD1);
    return mapPopUp;
}

void MapNamePopUp_Destroy(MapNamePopUp *mapPopUp)
{
#ifdef SDK_PORT
    MapNamePopUp_PortUnpin(mapPopUp);
#endif
    MessageLoader_Free(mapPopUp->msgLoader);
    Window_Remove(&mapPopUp->window);
    String_Free(mapPopUp->string);
    Heap_Free(mapPopUp);

    mapPopUp = NULL;
}

void MapNamePopUp_Show(MapNamePopUp *mapPopUp, s32 mapLabelTextID, s32 mapLabelWindowID)
{
    u32 strWidth;

    mapPopUp->entryID = mapLabelTextID;

    if (mapPopUp->isInited == FALSE) {
        mapPopUp->isInited = TRUE;

        Bg_SetOffset(mapPopUp->bgConfig, BG_LAYER_MAIN_3, BG_OFFSET_UPDATE_SET_Y, 38);

        mapPopUp->yOffset = 38;
        mapPopUp->task = SysTask_Start(SysTask_MapNamePopUpWindow, mapPopUp, 0);
        mapPopUp->state = MAP_NAME_POPUP_STATE_SLIDE_IN;

        strWidth = MapHeader_LoadString(mapPopUp->msgLoader, mapPopUp->entryID, mapPopUp->string);
        mapPopUp->windowID = mapLabelWindowID;

        MapNamePopUp_DrawWindowFrame(mapPopUp, &mapPopUp->window, strWidth);
        MapNamePopUp_PrintMapName(mapPopUp, &mapPopUp->window, mapPopUp->string);
#ifdef SDK_PORT
        PortDrawNuzlockeToast(mapPopUp);
#endif
    } else {
        switch (mapPopUp->state) {
        case MAP_NAME_POPUP_STATE_SLIDE_IN:
        case MAP_NAME_POPUP_STATE_WAIT:
            MapNamePopUp_StartSlideOut(mapPopUp);
            mapPopUp->shouldSlideIn = TRUE;
            mapPopUp->windowID = mapLabelWindowID;
            break;
        case MAP_NAME_POPUP_STATE_SLIDE_OUT:
            mapPopUp->shouldSlideIn = TRUE;
            mapPopUp->windowID = mapLabelWindowID;
            break;
        case MAP_NAME_POPUP_STATE_END:
        default:
            GF_ASSERT(FALSE);
            break;
        }
    }
}

void MapNamePopUp_Hide(MapNamePopUp *mapPopUp)
{
    if (mapPopUp->task != NULL) {
        SysTask_Done(mapPopUp->task);
    }

    Window_ClearAndCopyToVRAM(&mapPopUp->window);
    Bg_SetOffset(mapPopUp->bgConfig, BG_LAYER_MAIN_3, BG_OFFSET_UPDATE_SET_Y, 0);

    BgConfig *bgConfig = mapPopUp->bgConfig;
    MapNamePopUp_SetBgConfig(mapPopUp, bgConfig);
}

void FieldSystem_RequestLocationName(FieldSystem *fieldSystem)
{
    if (MapHeader_GetMapLabelWindowID(fieldSystem->location->mapHeaderID) == 0) {
        return;
    }

    if (!MapHeader_IsBuilding(fieldSystem->location->mapHeaderID)) {
        u32 mapLabelTextID = MapHeader_GetMapLabelTextID(fieldSystem->location->mapHeaderID);
        u32 mapLabelWindowID = MapHeader_GetMapLabelWindowID(fieldSystem->location->mapHeaderID);

        if (mapLabelWindowID != 0) {
            mapLabelWindowID--;
        }

        MapNamePopUp_Show(fieldSystem->unk_04->mapPopup, mapLabelTextID, mapLabelWindowID);
    }
}
