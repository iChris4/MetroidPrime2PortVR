// SPDX-License-Identifier: MIT
//
// PrimedGun: what a click of the right stick does in play on the VR controllers, as the VR menu's
// CONTROL > RIGHT STICK CLICK sets it: it opens the map (the default), whose way out it is too, or the
// quick panel of visors, map and pause (vr_wrist_visor.h). Held for a second it sets the height either
// way. A custom controller layout has a Map control of its own and keeps the panel on its other one.
//
// Without the near-head gesture the panel is the only way to the visors, so while that is off the
// click opens the panel, whatever the setting.
//
// No game or OpenXR types here: tests/port_vr_stick_click.cpp checks it. The same code in both
// PrimedGun forks, under each fork's own license line.

#pragma once

#include <cctype>
#include <cstdint>
#include <string>

namespace PortVr::StickClick {

enum class Mode : uint8_t { Map, Panel };

inline bool OpensMap(Mode mode, bool visor_gesture, bool custom_layout) {
    return mode == Mode::Map && visor_gesture && !custom_layout;
}

inline Mode Next(Mode mode) { return mode == Mode::Map ? Mode::Panel : Mode::Map; }

inline const char* MenuText(Mode mode) { return mode == Mode::Map ? "MAP" : "QUICK PANEL"; }

// The settings file's value.
inline const char* SettingName(Mode mode) { return mode == Mode::Map ? "map" : "panel"; }

inline bool Parse(const std::string& value, Mode& out) {
    std::string name;
    for (char c : value) {
        if (!std::isspace(static_cast<unsigned char>(c))) {
            name += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
    }
    if (name == "map") out = Mode::Map;
    else if (name == "panel") out = Mode::Panel;
    else return false;
    return true;
}

} // namespace PortVr::StickClick
