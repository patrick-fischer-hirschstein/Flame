//
// Extended camera zoom range of the game camera
//

#ifndef FLAME_EXTENDED_ZOOM_H
#define FLAME_EXTENDED_ZOOM_H

#include <cstdint>

namespace dk2 {
    struct My_sub_56F850;
}

namespace patch::extended_zoom {

    extern bool enabled;

    // called for every camera record loaded from Data/editor/GlobalVariables.kwd
    void patchCameraConfig(uint8_t cameraId, dk2::My_sub_56F850 &config);

    // true if the zoom limits of this camera mode are overridden by patchCameraConfig
    bool isOverridden(uint32_t cameraMode);

}

#endif // FLAME_EXTENDED_ZOOM_H
