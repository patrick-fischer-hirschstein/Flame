//
// Hor+ camera for high resolutions.
// Ported from dk2hires (camfix.c) by TheMorpheus407, MIT license
// https://github.com/TheMorpheus407/dk2hires
//
// Original behaviour (CPCEngineInterface::updateCameraState):
//  - game camera: the focal length is a fixed 320 * lens factor (designed for a 640 pixel wide
//    screen) while the camera distance is scaled with 640 / screen width. The wider the screen
//    the closer the camera gets and the wider the view angle becomes:
//    ~77 deg horizontal at 1024 pixels, ~143 deg at 3840 pixels. This is the "extremely zoomed
//    in" look starting with 1920x1080.
//  - cinematic camera: focal length = screen width / (2 tan(fov/2)), i.e. a fixed horizontal
//    field of view. On 16:9 the top and bottom get cut off (Vert-).
//
// Fix (Hor+, reference is the picture at 1024x768, the height is configurable):
//  - game camera, if screen height > reference height: camera distance as with the reference
//    width (4:3 of the reference height), focal length times screen height / reference height.
//    Vertically you see exactly the same as at 1024x768, horizontally more the wider the
//    screen is. Pixels stay square.
//  - cinematic camera, if the screen is wider than 4:3: the field of view refers to the 4:3
//    width of the current height, so it is Hor+ too.
//

#include "hires_camera.h"
#include <tools/flame_config.h>


bool patch::hires_camera::enabled = true;

namespace {

    flame_config::define_flame_option<int> o_cameraRefHeight(
        "flame:hires:camera-ref-height", flame_config::OG_Config,
        "High resolution camera fix (Hor+)\n"
        "Above this screen height the game camera shows vertically the same area\n"
        "as at <ref-height * 4/3>x<ref-height> and more to the sides on wider screens.\n"
        "Without the fix the camera gets closer the wider the screen is\n"
        "768 is the picture of 1024x768. 0 disables the fix\n",
        768
    );

    constexpr uint32_t FocalBaseQ12 = 320 << 12;  // 0x140000
    bool frontEndCamera = false;

    uint32_t refHeight() {
        if (!patch::hires_camera::enabled) return 0;
        int value = *o_cameraRefHeight;
        if (value <= 0) return 0;
        if (value < 240) value = 240;
        return (uint32_t) value;
    }

}

void patch::hires_camera::setFrontEnd(bool frontEnd) { frontEndCamera = frontEnd; }

uint32_t patch::hires_camera::gameCameraDistWidth(uint32_t screenWidth, uint32_t screenHeight) {
    uint32_t ref = refHeight();
    if (frontEndCamera) return screenWidth;
    if (ref != 0 && screenHeight > ref) return (ref * 4 + 1) / 3;
    return screenWidth;
}

uint32_t patch::hires_camera::gameCameraFocalBaseQ12(uint32_t screenWidth, uint32_t screenHeight) {
    uint32_t ref = refHeight();
    if (frontEndCamera) {
        // The front end scales the lens of its camera with screen width / 640 itself: the picture
        // is the one of 640x480 at any 4:3 resolution. Wider screens keep the vertical view of
        // 4:3 and show more of the hall to the sides
        uint32_t width43 = (screenHeight * 4 + 1) / 3;
        if (ref == 0 || screenWidth <= width43) return FocalBaseQ12;
        return (uint32_t) (((uint64_t) FocalBaseQ12 * width43 + screenWidth / 2) / screenWidth);
    }
    if (ref != 0 && screenHeight > ref) {
        return (uint32_t) (((uint64_t) FocalBaseQ12 * screenHeight + ref / 2) / ref);
    }
    return FocalBaseQ12;
}

uint32_t patch::hires_camera::cinematicCameraWidth(uint32_t screenWidth, uint32_t screenHeight) {
    if (refHeight() == 0) return screenWidth;
    if (screenHeight != 0 && (uint64_t) screenWidth * 3 > (uint64_t) screenHeight * 4) {
        return (screenHeight * 4 + 1) / 3;
    }
    return screenWidth;
}
