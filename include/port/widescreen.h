#ifndef POKEPLATINUM_PORT_WIDESCREEN_H
#define POKEPLATINUM_PORT_WIDESCREEN_H

// Widescreen (Settings > Display > Widescreen, libntr's setting). While the field map is shown, libntr draws the 3D
// scene as wide as the top display and the field camera's projection is widened to match, so more of the map shows on
// the sides; the weather's 2D layers fill them too, and the field's floating windows (the start menu, the save window)
// go to the wide screen's edges. Battles (Platinum's and BW2's), the opening, the title, the main menu, Prof. Rowan and
// the full-screen applications fill the sides as the tables in src/port/widescreen.c say; docs/thor/dev/widescreen.md
// lists them and the screens that stay 4:3.

#include <nitro/types.h>

#include "field/field_system_decl.h"

#include "camera.h"

#ifdef __cplusplus
extern "C" {
#endif

// The innermost application the main loop runs (src/main.c): which screen is up when the field isn't (the title screen,
// the opening, Prof. Rowan's introduction), by its template's init, and its step (procState: the opening's scene)
#include "overlay_manager.h"
const ApplicationManager *Main_PortRunningApp(void);

// Once per main loop iteration: tells libntr whether this scene may be wide
void Widescreen_Update(void);

// Platinum's battles: how far (DS pixels) a Pokemon in a double battle's slot stands from where the 4:3 screen puts it,
// so the pairs are spaced out more on a wide screen; 0 for a single battle or without widescreen
int Widescreen_BattleSpreadX(int battlerType);

// Camera_ComputeProjectionMatrix: the aspect ratio to project the camera with
fx32 Widescreen_AspectRatio(const Camera *camera, fx32 aspectRatio);

// The field map's 3D rendering is about to start: widens or narrows the field camera's
// projection when libntr's wide state changed
void Widescreen_BeforeFieldRender(FieldSystem *fieldSystem);

#ifdef __cplusplus
}
#endif

#endif // POKEPLATINUM_PORT_WIDESCREEN_H
