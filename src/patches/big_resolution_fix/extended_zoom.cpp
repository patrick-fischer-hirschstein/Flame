//
// Extended camera zoom range of the game camera
//
// The zoom limits of every camera mode are part of the camera records in
// Data/editor/GlobalVariables.kwd. The record of the game camera (id 3) has
//   min zoom 0x4000 (4.0 tiles), max zoom 0xD000 (13.0 tiles)
// The well known hex fix for more zoom writes 40 1F 00 00 F0 49 02 00 at file offset 0x2834:
//   min zoom 8000 (~1.95 tiles), max zoom 150000 (~36.6 tiles)
//
// This patch applies the same values in memory when the record is loaded, so the data file
// stays untouched and every place of the game that clamps the zoom level
// (CCamera::zoomRel_449CA0, CCamera::fun_449C30, CCamera::sub_44ACE0) sees the same limits.
//

#include "extended_zoom.h"
#include "dk2/My_sub_56F850.h"
#include "patches/logging.h"
#include <tools/flame_config.h>


bool patch::extended_zoom::enabled = true;

namespace {

    flame_config::define_flame_option<int> o_zoomMin(
        "flame:hires:zoom-min", flame_config::OG_Config,
        "Closest zoom level of the game camera in 1/4096 tiles\n"
        "Overrides the value from Data/editor/GlobalVariables.kwd (16384) if it is lower\n"
        "0 keeps the value of the data file\n",
        8000
    );
    flame_config::define_flame_option<int> o_zoomMax(
        "flame:hires:zoom-max", flame_config::OG_Config,
        "Farthest zoom level of the game camera in 1/4096 tiles\n"
        "Overrides the value from Data/editor/GlobalVariables.kwd (53248) if it is higher\n"
        "150000 is the value of the well known GlobalVariables.kwd hex fix\n"
        "0 keeps the value of the data file\n",
        150000
    );

    constexpr uint8_t GameCameraId = 3;

    bool g_overridden = false;

}

void patch::extended_zoom::patchCameraConfig(uint8_t cameraId, dk2::My_sub_56F850 &config) {
    if (cameraId != GameCameraId) return;
    g_overridden = false;
    if (!enabled) return;
    int zoomMin = *o_zoomMin;
    int zoomMax = *o_zoomMax;
    uint32_t fileMin = config.field_78_minZoomLevel;
    uint32_t fileMax = config.field_7C_maxZoomLevel;
    if (zoomMin > 0 && (uint32_t) zoomMin < config.field_78_minZoomLevel) {
        config.field_78_minZoomLevel = (uint32_t) zoomMin;
        g_overridden = true;
    }
    if (zoomMax > 0 && (uint32_t) zoomMax > config.field_7C_maxZoomLevel) {
        config.field_7C_maxZoomLevel = (uint32_t) zoomMax;
        g_overridden = true;
    }
    if (g_overridden) {
        patch::log::dbg("game camera zoom range %d..%d -> %d..%d",
                        fileMin, fileMax, config.field_78_minZoomLevel, config.field_7C_maxZoomLevel);
    }
}

bool patch::extended_zoom::isOverridden(uint32_t cameraMode) {
    return enabled && g_overridden && cameraMode == GameCameraId;
}
