// Camera tilt for the overworld (Platinum's field camera); see include/port/camera_tilt.h and port-common's
// port/camera_tilt_angle.h
#include "port/camera_tilt.h"

#include <nitro.h>

#include "field/field_system.h"
#include "port/camera_tilt_angle.h"
#include "port/sim_config_prj.h"

#include "camera.h"

static BOOL sTilted = FALSE;
static CameraAngle sSavedAngle;

void CameraTilt_Apply(FieldSystem *fieldSystem)
{
    sTilted = FALSE;
    const SIM_Config_prj_type *config = SIM_Config_prj_GetConfig();
    if (config == NULL || fieldSystem == NULL || fieldSystem->camera == NULL
        || Camera_PortGetActive() != fieldSystem->camera
        || fieldSystem->camera->projection != CAMERA_PROJECTION_PERSPECTIVE) {
        return;
    }

    sSavedAngle = Camera_GetAngle(fieldSystem->camera);
    const u16 pitch = PortCameraTilt_PitchDelta(config->cameraTilt, sSavedAngle.x, sSavedAngle.y);
    if (pitch == 0) {
        return;
    }
    CameraAngle delta = { pitch, 0, 0, 0 };
    Camera_AdjustAngleAroundTarget(&delta, fieldSystem->camera);
    sTilted = TRUE;
}

void CameraTilt_Restore(FieldSystem *fieldSystem)
{
    if (sTilted && fieldSystem != NULL && fieldSystem->camera != NULL) {
        Camera_SetAngleAroundTarget(&sSavedAngle, fieldSystem->camera);
    }
    sTilted = FALSE;
}
