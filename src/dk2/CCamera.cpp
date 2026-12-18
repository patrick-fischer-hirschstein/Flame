//
// Created by DiaLight on 10.10.2024.
//
#include "dk2/CCamera.h"
#include "patches/micro_patches.h"
#include "patches/big_resolution_fix/extended_zoom.h"
#include "dk2_globals.h"
#include "dk2/math/q12_utils.h"


void dk2::CCamera::zoomRel_449CA0(Q12 delta) {
    if ((this->fD92 & 8) != 0 || this->endTime) return;
    Q12 min {.value = this->minZoomLevel };
    Q12 max {.value = this->maxZoomLevel - 1 };
    // extended_zoom already widens the limits of the game camera for every place that clamps the zoom
    if(patch::increase_zoom_level::enabled && !patch::extended_zoom::isOverridden(this->_mode)) {
        max.value += 50000;
        if(min.value > 2000) min.value -= 2000;
    }
    Q12 newCur = delta + this->curZoomLevel;
    this->curZoomLevel = newCur;
    if (newCur.value <= min.value)
        newCur = min;
    if (newCur.value >= max.value) {
        newCur = max;
    } else if (newCur.value <= min.value) {
        newCur = min;
    }
    this->curZoomLevel = newCur;
}

// adds camera config loaded from Data/editor/GlobalVariables.kwd
int dk2::CCamera::fun_449A30(uint8_t *a2_config) {
    auto *src = (My_sub_56F850 *) a2_config;
    uint8_t cameraId = src->gap_96[0];
    if (cameraId == 0 || cameraId >= 0x13) return cameraId;
    My_sub_56F850 config = *src;
    if ((uint32_t) MyResources_instance.video_settings.machine_spec_level < 5) {
        // slow machines get one third of the zoom range
        int zoomRange = (int) config.field_7C_maxZoomLevel - (int) config.field_78_minZoomLevel;
        config.f20 = 1;
        config.field_7C_maxZoomLevel = config.field_78_minZoomLevel + zoomRange / 3;
    }
    patch::extended_zoom::patchCameraConfig(cameraId, config);
    this->My_sub_56F850_arr_x22[cameraId] = config;
    return cameraId;
}
