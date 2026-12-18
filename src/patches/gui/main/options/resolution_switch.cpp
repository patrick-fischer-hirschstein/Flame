//
// Extended list of game resolutions in Options -> Graphics of the main menu
//
#include "resolution_switch.h"

#include <Windows.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <dk2/button/CButton.h>
#include <dk2/components/CFrontEndComponent.h>
#include <dk2/gui/RenderButtonTextInfo.h>
#include <dk2/gui/main/main_layout.h>
#include <dk2_functions.h>
#include <dk2_globals.h>
#include <patches/big_resolution_fix/screen_resolution.h>
#include <patches/logging.h>
#include <tools/flame_config.h>

bool patch::resolution_switch::enabled = true;

namespace {

    flame_config::define_flame_option<bool> o_extraResolutions(
        "flame:hires:menu-resolutions", flame_config::OG_Config,
        "Offer more game resolutions in Options -> Graphics of the main menu\n"
        "Adds the resolution of the desktop and smaller common resolutions with the same aspect ratio\n"
        "The selected resolution is stored in flame:game-res\n",
        true
    );

    typedef std::pair<uint32_t, uint32_t> Res;

    const int ResolutionBtnId = 124;
    const size_t MaxExtraResolutions = 16;

    // the original resolution ids. see MyVideoSettings::textIdToResolutionId
    struct ClassicRes {
        uint32_t w, h;
        uint32_t textId;
    };
    const ClassicRes classicRes[7] = {
        {400, 300, 1451},
        {512, 384, 1452},
        {640, 480, 1453},
        {800, 600, 1454},
        {1024, 768, 1550},
        {1280, 1024, 1455},
        {1600, 1200, 1456},
    };

    const Res commonRes[] = {
        // 16:9
        {1280, 720}, {1366, 768}, {1600, 900}, {1920, 1080}, {2560, 1440}, {3200, 1800}, {3840, 2160}, {5120, 2880},
        // 16:10
        {1280, 800}, {1440, 900}, {1680, 1050}, {1920, 1200}, {2560, 1600}, {3840, 2400},
        // 21:9
        {2560, 1080}, {3440, 1440}, {3840, 1600}, {5120, 2160},
        // 32:9
        {3840, 1080}, {5120, 1440},
        // 4:3
        {1280, 960}, {1400, 1050}, {1920, 1440}, {2048, 1536}, {2880, 2160},
    };

    bool isClassic(uint32_t w, uint32_t h) {
        for (auto &res : classicRes) {
            if (res.w == w && res.h == h) return true;
        }
        return false;
    }

    Res getDesktopResolution() {
        DEVMODEA mode;
        memset(&mode, 0, sizeof(mode));
        mode.dmSize = sizeof(mode);
        if (EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, &mode) && mode.dmPelsWidth && mode.dmPelsHeight) {
            return {mode.dmPelsWidth, mode.dmPelsHeight};
        }
        return {(uint32_t) GetSystemMetrics(SM_CXSCREEN), (uint32_t) GetSystemMetrics(SM_CYSCREEN)};
    }

    void addUnique(std::vector<Res> &list, Res res) {
        if (res.first < 640 || res.second < 480) return;
        if (isClassic(res.first, res.second)) return;
        if (std::find(list.begin(), list.end(), res) != list.end()) return;
        list.push_back(res);
    }

    std::vector<Res> collectExtraResolutions() {
        std::vector<Res> list;
        if (!patch::resolution_switch::enabled || !*o_extraResolutions) return list;
        // the desktop resolution is taken once at start, before the game changes anything
        Res desktop = getDesktopResolution();
        if (desktop.first >= 640 && desktop.second >= 480) {
            addUnique(list, desktop);
            for (auto &res : commonRes) {
                if (res.first > desktop.first || res.second > desktop.second) continue;
                // same aspect ratio as the desktop. tolerance is 2%
                int64_t lhs = (int64_t) res.first * desktop.second;
                int64_t rhs = (int64_t) res.second * desktop.first;
                int64_t diff = lhs > rhs ? lhs - rhs : rhs - lhs;
                if (diff * 50 > rhs) continue;
                addUnique(list, res);
            }
        }
        std::sort(list.begin(), list.end());
        if (list.size() > MaxExtraResolutions) {  // keep the biggest ones
            list.erase(list.begin(), list.end() - MaxExtraResolutions);
        }
        return list;
    }

    struct MenuEntry {
        uint32_t w, h;
        int slot;  // prerendered text of the resolution button
        int classicId;  // -1 for extra resolutions
    };

    struct ExtraSlot {
        Res res;
        int slot;
    };

    std::vector<ExtraSlot> g_extraSlots;  // filled when the button texts are prerendered
    int g_classicFirstSlot = 0;
    std::vector<MenuEntry> g_menu;
    int g_selected = -1;

    bool isModeAvailable(uint32_t w, uint32_t h) {
        // 00557AF0 is declared with wrong argument types. it is (ddIdx, width, height, bitsPerPixel)
        return dk2::sub_557AF0(
            dk2::MyWindow_instance.selected_dd_idx, (int) w, (int) h,
            (dk2::MyVideoSettings *) (uintptr_t) dk2::MyResources_instance.video_settings.display_bitnes
        ) != 0;
    }

    void buildMenu(dk2::CFrontEndComponent *front) {
        g_menu.clear();
        for (int id = 0; id < 7; ++id) {
            if (!front->gap601B[id]) continue;  // the mode is not supported by the display driver
            g_menu.push_back({classicRes[id].w, classicRes[id].h, g_classicFirstSlot + id, id});
        }
        for (auto &extra : g_extraSlots) {
            if (!isModeAvailable(extra.res.first, extra.res.second)) continue;
            g_menu.push_back({extra.res.first, extra.res.second, extra.slot, -1});
        }
        std::sort(g_menu.begin(), g_menu.end(), [](const MenuEntry &a, const MenuEntry &b) {
            if (a.w != b.w) return a.w < b.w;
            return a.h < b.h;
        });
    }

    void select(dk2::CFrontEndComponent *front, int idx) {
        dk2::CButton *btn = front->findBtnBySomeId(ResolutionBtnId, MWID_Graphics);
        if (btn == nullptr) return;
        const MenuEntry &entry = g_menu[idx];
        g_selected = idx;
        btn->f30_arg = (uint32_t *) (uintptr_t) entry.slot;
        btn->f67_clickHandler_arg2 = entry.slot;
        if (entry.classicId >= 0) {
            btn->f2C_textId = classicRes[entry.classicId].textId;
            front->resolutionId = (uint8_t) entry.classicId;
        }
    }

    bool isActive() {
        return patch::resolution_switch::enabled && !g_extraSlots.empty() && g_selected >= 0 && !g_menu.empty();
    }

    void handleClick(int btnId, int slot, dk2::CFrontEndComponent *front, int step) {
        if (slot < 0 || slot >= 30) return;
        if (!front->arr_x16x30_hovered[0][slot]) return;
        int count = (int) g_menu.size();
        select(front, (g_selected + step + count) % count);
    }

}

const std::vector<std::pair<uint32_t, uint32_t>> &patch::resolution_switch::getExtraResolutions() {
    static std::vector<Res> list = collectExtraResolutions();
    return list;
}

int patch::resolution_switch::appendButtonTexts(dk2::RenderButtonTextInfo *infos, int count, int maxCount, int firstSlot) {
    g_extraSlots.clear();
    g_menu.clear();
    g_selected = -1;
    g_classicFirstSlot = firstSlot;
    if (!enabled) return count;
    for (int i = 0; i < count; ++i) {
        if (infos[i].btnId == 0) return count;  // the list is terminated early. appended texts would be ignored
    }
    std::vector<Res> list = getExtraResolutions();
    // the configured resolutions can be anything. offer them too
    for (auto &res : patch::screen_resolution::getRequestedResolutions()) addUnique(list, res);
    std::sort(list.begin(), list.end());
    for (auto &res : list) {
        if (count >= maxCount) break;
        if (firstSlot + count >= 30) break;  // CFrontEndComponent has 30 prerender slots per window
        wchar_t text[32];
        wsprintfW(text, L"%ux%u", res.first, res.second);
        dk2::RenderButtonTextInfo &info = infos[count];
        memset(&info, 0, sizeof(info));
        if (!dk2::UniToMb_convert(text, (uint8_t *) info.mbstr, sizeof(info.mbstr))) continue;
        info.btnId = ResolutionBtnId;
        g_extraSlots.push_back({res, firstSlot + count});
        count++;
    }
    return count;
}

void patch::resolution_switch::onGraphicsOptionsOpen(dk2::CFrontEndComponent *front) {
    g_selected = -1;
    if (!enabled || g_extraSlots.empty()) return;
    buildMenu(front);
    if (g_menu.empty()) return;

    uint32_t width = (uint32_t) dk2::MyResources_instance.video_settings.display_width;
    uint32_t height = (uint32_t) dk2::MyResources_instance.video_settings.display_height;
    patch::screen_resolution::getGameResolution(width, height);
    int selected = -1;
    for (int i = 0; i < (int) g_menu.size(); ++i) {
        if (g_menu[i].w == width && g_menu[i].h == height) selected = i;
    }
    if (selected < 0) {  // keep what the game selected
        for (int i = 0; i < (int) g_menu.size(); ++i) {
            if (g_menu[i].classicId == front->resolutionId) selected = i;
        }
    }
    if (selected < 0) selected = 0;
    select(front, selected);
}

void patch::resolution_switch::onGraphicsOptionsApply(dk2::CFrontEndComponent *front) {
    if (!isActive()) return;
    const MenuEntry &entry = g_menu[g_selected];
    dk2::MyVideoSettings &settings = dk2::MyResources_instance.video_settings;
    settings.setScreenProps(
        (int) entry.w, (int) entry.h, settings.display_bitnes,
        (uint32_t) settings.isWindowed, 0, (uint32_t) front->hardware3d
    );
    patch::screen_resolution::setGameResolution(entry.w, entry.h);
    // the main menu loop does not save the config by itself
    if (flame_config::changed()) flame_config::save();
    patch::log::dbg("game resolution set to %ux%u", entry.w, entry.h);
}

void __cdecl patch::resolution_switch::handleLeftClick(int btnId, int slot, dk2::CFrontEndComponent *front) {
    if (!isActive()) {
        dk2::ResolutionBtn_handleLeftClick_54C2A0(btnId, slot, front);
        return;
    }
    handleClick(btnId, slot, front, 1);
}

void __cdecl patch::resolution_switch::handleRightClick(int btnId, int slot, dk2::CFrontEndComponent *front) {
    if (!isActive()) {
        dk2::ResolutionBtn_handleRightClick_54C3F0(btnId, slot, front);
        return;
    }
    handleClick(btnId, slot, front, -1);
}
