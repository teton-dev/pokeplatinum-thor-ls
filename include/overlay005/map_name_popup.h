#ifndef POKEPLATINUM_MAP_NAME_POPUP_H
#define POKEPLATINUM_MAP_NAME_POPUP_H

#include "field/field_system_decl.h"

#include "bg_window.h"
#include "message.h"
#include "string_gf.h"
#include "sys_task_manager.h"

typedef struct MapNamePopUp {
    BOOL isInited;
    u8 state;
    SysTask *task;
    s32 yOffset;
    u16 timer;
    BOOL shouldSlideIn;
    u32 entryID;
    BgConfig *bgConfig;
    Window window;
    u8 xOffset;
    u8 windowID;
    NNSG2dCharacterData *charData;
    void *tiles;
    MessageLoader *msgLoader;
    String *string;
#ifdef SDK_PORT
    // Held on screen while the start menu is open (MapNamePopUp_PortPin): the name's box, and under it Nuzlocke
    // mode's catch status
    Window portName;
    Window portStatus;
    BOOL portPinned;
    BOOL portHasStatus;
    u8 portRow; // the name box's tile row
    u8 portStatusLeft; // the status toast's pixels on the 256 wide picture
    u8 portStatusWidth;
#endif
} MapNamePopUp;

MapNamePopUp *MapNamePopUp_Create(BgConfig *bgConfig);
void MapNamePopUp_Destroy(MapNamePopUp *mapPopUp);
void MapNamePopUp_Show(MapNamePopUp *mapPopUp, s32 mapLabelTextID, s32 mapLabelWindowID);
void MapNamePopUp_Hide(MapNamePopUp *mapPopUp);
void FieldSystem_RequestLocationName(FieldSystem *fieldSystem);

#ifdef SDK_PORT
// The map's name and catch status, still, from tile row `row` at the left; until MapNamePopUp_PortUnpin
void MapNamePopUp_PortPin(MapNamePopUp *mapPopUp, int mapHeaderID, int row);
void MapNamePopUp_PortUnpin(MapNamePopUp *mapPopUp);
#endif

#endif // POKEPLATINUM_MAP_NAME_POPUP_H
