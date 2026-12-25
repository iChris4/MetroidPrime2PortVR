// SPDX-License-Identifier: MIT
//
// PrimedGun Echoes: the Rezbit virus's reboot on the VR controllers: both triggers and the A button
// (X with the cannon in the left hand), on foot and in Morph Ball. In a custom layout the two
// triggers are whatever locks and shoots.
//
// The game's own combination is L + R + B, and B is also its jump: made on the pad, it made Samus
// jump. So the pad does not carry this one. VrPadUpdate tells the game about it
// (PortVr::VrRezbitReboot, which CHintState's kBHT_TriggersAndB reads), and keeps the third button
// from what it does otherwise, a jump or a bomb, while a trigger is held with it and until it is let
// go, since the reboot is over before the hand is.
//
// HTC Vive wands and Windows Mixed Reality controllers have no A: there, or when a custom layout
// already locks or shoots with it, the third button is the jump control.
//
// No game or OpenXR types here: tests/port_vr_rezbit_reboot.cpp checks it.

#pragma once

#include "vr/openxr_controller_snapshot.h"
#include "vr/vr_controller_layout.h"
#include "vr/vr_settings.h"

#include <array>

namespace PortVr::RezbitReboot {

// How far a trigger is in when it starts to count for holding the third button back: less than a
// press, so that all three squeezed at once do not jump first.
constexpr float kTriggerTouched = 0.1f;

// The three controls, in the custom layout's numbering (vr_controller_layout.h) in both layouts.
struct Controls {
    int lock = 0;
    int shoot = 0;
    int button = 0;
    bool button_jumps = false; // it is also (one of) the layout's jump controls
};

// `has_primary`: the cannon hand's controller has an A / X button.
inline Controls Bindings(const PortVrSettings& settings, bool has_primary) noexcept {
    constexpr int kHand = ControllerLayout::ControlsPerHand;
    const int weapon = settings.use_right_hand ? 1 : 0;
    const int look = settings.directional_movement_use_right_stick ? 0 : 1;
    const int primary = weapon * kHand + 1;

    Controls controls;
    int jump = 0;
    int jump_extra = 0;
    if (settings.custom_layout_enabled) {
        controls.lock = settings.custom_lock;
        controls.shoot = settings.custom_shoot;
        jump = settings.custom_jump != 0 ? settings.custom_jump : settings.custom_jump_extra;
        jump_extra = settings.custom_jump_extra;
    } else {
        controls.lock = (1 - weapon) * kHand + 3; // the off trigger
        controls.shoot = weapon * kHand + 3;      // the weapon trigger
        jump = JumpControl::UsesStick(settings.jump_control) ? look * kHand + 8 : primary; // look stick up
        jump_extra = JumpControl::UsesButton(settings.jump_control) ? primary : 0;
    }
    const bool taken = primary == controls.lock || primary == controls.shoot;
    controls.button = has_primary && !taken ? primary : jump;
    controls.button_jumps = controls.button == jump || controls.button == jump_extra;
    return controls;
}

struct Output {
    bool reboot = false;    // all three are held
    bool held_back = false; // the third button is the reboot's, not its own action's
};

class Tracker {
public:
    void Reset() noexcept { m_held_back = false; }

    // `infected`: the virus is in and the player has the controls.
    Output Update(bool infected, const std::array<OpenXRControllerState, 2>& hands,
                  const Controls& controls, const ControllerLayout::Thresholds& thresholds) noexcept {
        const bool button = ControllerLayout::Pressed(hands, controls.button, thresholds);
        if (!button) {
            m_held_back = false;
        } else if (infected && (ControllerLayout::Value(hands, controls.lock) > kTriggerTouched ||
                                ControllerLayout::Value(hands, controls.shoot) > kTriggerTouched)) {
            m_held_back = true;
        }
        Output out;
        out.reboot = infected && button && ControllerLayout::Pressed(hands, controls.lock, thresholds) &&
                     ControllerLayout::Pressed(hands, controls.shoot, thresholds);
        out.held_back = m_held_back;
        return out;
    }

private:
    bool m_held_back = false;
};

} // namespace PortVr::RezbitReboot
