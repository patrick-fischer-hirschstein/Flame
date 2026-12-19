//
// Hor+ camera for high resolutions.
// Ported from dk2hires (camfix.c) by TheMorpheus407, MIT license
// https://github.com/TheMorpheus407/dk2hires
//

#ifndef FLAME_HIRES_CAMERA_H
#define FLAME_HIRES_CAMERA_H

#include <cstdint>

namespace patch::hires_camera {

    extern bool enabled;

    // Game camera: screen width the camera distance formula (640 / width) refers to.
    // original: real screen width
    uint32_t gameCameraDistWidth(uint32_t screenWidth, uint32_t screenHeight);

    // Game camera: focal length base in Q12 fixed point.
    // original: constant 320 (0x140000)
    uint32_t gameCameraFocalBaseQ12(uint32_t screenWidth, uint32_t screenHeight);

    // The front end (main menu) is running: the game camera fix does not apply to its hall, only
    // wide screens are corrected
    void setFrontEnd(bool frontEnd);

    // Cinematic camera (camera paths): screen width the horizontal field of view refers to.
    // original: real screen width
    uint32_t cinematicCameraWidth(uint32_t screenWidth, uint32_t screenHeight);

}

#endif // FLAME_HIRES_CAMERA_H
