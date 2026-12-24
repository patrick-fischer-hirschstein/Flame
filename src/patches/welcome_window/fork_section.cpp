//
// Settings tab with the options that this fork adds to Flame
//
// The options are also in "All options", with the names of the config file. Here they are sorted by topic
//
#include "fork_section.h"
#include "imgui.h"
#include "options_section.h"
#include <cstdio>
#include <string>

namespace {

    enum Kind {
        Check,  // bool
        Range,  // int that is always used
        RangeOrOff,  // int, 0 switches it off
    };

    struct Item {
        const char *title;  // starts a new group if it is set
        const char *path;
        const char *label;
        Kind kind;
        int min = 0;
        int max = 0;
        const char *format = "%d";
    };

    // the window is only 400 pixels wide
    constexpr Item Items[] = {
        {"Picture", "flame:hires:camera-ref-height", "Widescreen camera", RangeOrOff, 480, 2160, "height %d"},
        {nullptr, "flame:hires:menu-fullres", "Main menu in the game resolution", Check},
        {nullptr, "flame:hires:menu-resolutions", "More resolutions in the main menu", Check},
        {"HUD and text", "flame:hires:font-scale", "Scaled fonts", RangeOrOff, 50, 200, "%d %%"},
        {nullptr, "flame:hires:hud-fixes", "HUD fixes for wide screens", Check},
        {nullptr, "flame:desktop-quit-text", "\"Quit to Desktop\" in the end game menu", Check},
        {"Textures", "flame:hires:upscaled-textures", "Use the sharper textures", Check},
        {nullptr, "flame:hires:calm-water", "Sharp and calm water (with bump mapping)", Check},
        {nullptr, "flame:hires:calm-lava", "Calm lava (with bump mapping)", Check},
        {nullptr, "flame:hires:export-hud-textures", "Export the HUD textures", Check},
        {nullptr, "flame:hires:export-full-textures", "Export the 128x128 textures", Check},
        {"Controls", "flame:menu-escape", "Escape goes back in the main menu", Check},
        {nullptr, "flame:scroll-speed", "Scroll speed", Range, 10, 400, "%d %%"},
        {nullptr, "flame:hires:zoom-min", "Closest zoom", RangeOrOff, 4000, 16384},
        {nullptr, "flame:hires:zoom-max", "Farthest zoom", RangeOrOff, 53248, 300000},
    };

    OptionsSection::option_t *find(OptionsSection &options, const Item &item) {
        auto it = options._options.find(item.path);
        if (it == options._options.end()) return nullptr;
        flame_config::value_type type = item.kind == Check ? flame_config::VT_Boolean : flame_config::VT_Int;
        return it->second->value.ty == type ? it->second : nullptr;
    }

    // returns true if the value was changed
    bool renderValue(const Item &item, OptionsSection::option_t &option) {
        if (item.kind == Check) return ImGui::Checkbox(item.label, &option.value.bool_value);

        int &value = option.value.int_value;
        bool changed = false;
        if (item.kind == RangeOrOff) {
            bool isOn = value > 0;
            if (ImGui::Checkbox(item.label, &isOn)) {
                // goes back to the saved value, so that nothing is lost by switching it off and on
                int saved = option.opt->value.int_value;
                value = !isOn ? 0 : saved > 0 ? saved : option.opt->defaultValue.int_value;
                changed = true;
            }
            if (value <= 0) return changed;
        } else {
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(item.label);
        }
        ImGui::SameLine(190);
        ImGui::SetNextItemWidth(130);
        // a value of the config file may be outside of the range, it stays until the slider is moved
        if (ImGui::SliderInt("##value", &value, item.min, item.max, item.format, ImGuiSliderFlags_AlwaysClamp)) changed = true;
        return changed;
    }

}

bool fork_section::isChanged(OptionsSection &options) {
    for (const Item &item : Items) {
        const OptionsSection::option_t *option = find(options, item);
        if (option != nullptr && !(option->value == option->opt->value)) return true;
    }
    return false;
}

void fork_section::render(OptionsSection &options) {
    bool changed = false;
    for (const Item &item : Items) {
        if (item.title != nullptr) ImGui::SeparatorText(item.title);
        OptionsSection::option_t *option = find(options, item);
        if (option == nullptr) continue;
        ImGui::PushID(item.path);
        ImGui::BeginGroup();
        if (renderValue(item, *option)) changed = true;
        ImGui::EndGroup();
        std::string help = std::string(option->opt->help) + "\nIn config.toml: " + item.path;
        Tooltip(help.c_str());
        if (!(option->value == option->opt->defaultValue)) {
            ImGui::SameLine();
            if (ImGui::SmallButton("D")) {
                option->value = option->opt->defaultValue;
                changed = true;
            }
            Tooltip("Click: reset to default");
        }
        ImGui::PopID();
    }
    if (changed) options.update_changes();
}
