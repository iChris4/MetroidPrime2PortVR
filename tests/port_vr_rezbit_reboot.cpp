// SPDX-License-Identifier: MIT
// PrimedGun Echoes: the Rezbit virus's reboot on the VR controllers
// (platform/include/vr/vr_rezbit_reboot.h): which three controls make it, that it takes all of
// them, and that its third button does not jump or drop a bomb meanwhile.

#include "vr/vr_rezbit_reboot.h"

#include <array>
#include <cstdio>
#include <cstdlib>

namespace {

using namespace PortVr;
using namespace PortVr::RezbitReboot;

void Check(bool condition, const char* what) {
  if (!condition) {
    std::fprintf(stderr, "vr rezbit reboot regression failed: %s\n", what);
    std::abort();
  }
}

constexpr int kLeftPrimary = 1;
constexpr int kLeftTrigger = 3;
constexpr int kRightPrimary = 17;
constexpr int kRightTrigger = 19;
constexpr int kRightGrip = 20;
constexpr int kLeftStickUp = 8;
constexpr int kRightStickUp = 24;

PortVrSettings DefaultLayout() {
  PortVrSettings settings;
  settings.custom_layout_enabled = false;
  settings.use_right_hand = true;
  settings.directional_movement_use_right_stick = false;
  settings.jump_control = JumpControl::Mode::Stick;
  return settings;
}

PortVrSettings CustomLayout() {
  PortVrSettings settings = DefaultLayout();
  settings.custom_layout_enabled = true;
  settings.custom_lock = kLeftTrigger;
  settings.custom_shoot = kRightTrigger;
  settings.custom_jump = kRightStickUp;
  settings.custom_jump_extra = 0;
  return settings;
}

bool Is(const Controls& controls, int lock, int shoot, int button, bool jumps) {
  return controls.lock == lock && controls.shoot == shoot && controls.button == button &&
         controls.button_jumps == jumps;
}

void TestBindings() {
  PortVrSettings settings = DefaultLayout();
  Check(Is(Bindings(settings, true), kLeftTrigger, kRightTrigger, kRightPrimary, false),
        "both triggers and A by default, where A does not jump");
  Check(Is(Bindings(settings, false), kLeftTrigger, kRightTrigger, kRightStickUp, true),
        "without an A, the jump on the look stick");
  settings.jump_control = JumpControl::Mode::Button;
  Check(Is(Bindings(settings, true), kLeftTrigger, kRightTrigger, kRightPrimary, true),
        "A is known to jump too");
  settings.jump_control = JumpControl::Mode::Both;
  Check(Is(Bindings(settings, true), kLeftTrigger, kRightTrigger, kRightPrimary, true),
        "and with both jumps");
  Check(Is(Bindings(settings, false), kLeftTrigger, kRightTrigger, kRightStickUp, true),
        "with both and no A, the stick");

  settings = DefaultLayout();
  settings.use_right_hand = false;
  Check(Is(Bindings(settings, true), kRightTrigger, kLeftTrigger, kLeftPrimary, false),
        "the cannon hand's X with the cannon in the left hand");
  settings.directional_movement_use_right_stick = true;
  Check(Is(Bindings(settings, false), kRightTrigger, kLeftTrigger, kLeftStickUp, true),
        "the look stick is the left one when the right one moves");

  settings = CustomLayout();
  Check(Is(Bindings(settings, true), kLeftTrigger, kRightTrigger, kRightPrimary, false),
        "a custom layout's lock and shoot, and A");
  settings.custom_jump_extra = kRightPrimary;
  Check(Is(Bindings(settings, true), kLeftTrigger, kRightTrigger, kRightPrimary, true),
        "a custom layout's second jump is a jump");
  settings.custom_shoot = kRightPrimary;
  settings.custom_jump_extra = 0;
  Check(Is(Bindings(settings, true), kLeftTrigger, kRightPrimary, kRightStickUp, true),
        "never the same button twice");
  settings.custom_jump = 0;
  settings.custom_jump_extra = kRightGrip;
  Check(Is(Bindings(settings, true), kLeftTrigger, kRightPrimary, kRightGrip, true),
        "the second jump when there is no first");
}

using Hands = std::array<OpenXRControllerState, 2>;

Hands Hold(float left_trigger, float right_trigger, bool a, float right_stick_y = 0.0f) {
  Hands hands{};
  hands[0].connected = hands[1].connected = true;
  hands[0].trigger_analog = hands[1].trigger_analog = true;
  hands[0].trigger_value = left_trigger;
  hands[1].trigger_value = right_trigger;
  hands[1].primary = a;
  hands[1].thumbstick_y = right_stick_y;
  return hands;
}

void TestTracker() {
  const Controls controls = Bindings(DefaultLayout(), true);
  const ControllerLayout::Thresholds thresholds;
  Tracker tracker;
  const auto step = [&](bool infected, const Hands& hands) {
    return tracker.Update(infected, hands, controls, thresholds);
  };

  Check(!step(true, Hold(1, 1, false)).reboot, "two triggers are not enough");
  Check(!step(true, Hold(1, 0, true)).reboot, "one trigger and A are not enough");
  Check(!step(true, Hold(0, 1, true)).reboot, "nor the other");
  Check(!step(true, Hold(0, 0, false)).held_back, "nothing held, nothing held back");

  Output out = step(true, Hold(0, 0, true));
  Check(!out.reboot && !out.held_back, "A alone keeps its own action");
  step(true, Hold(0, 0, false));

  // All at once, the triggers still on their way in.
  out = step(true, Hold(0.2f, 0, true));
  Check(!out.reboot && out.held_back, "A does nothing else once a trigger moves");
  out = step(true, Hold(1, 1, true));
  Check(out.reboot && out.held_back, "all three reboot, and A does nothing else");
  // The virus is out while the hand still holds everything.
  out = step(false, Hold(1, 1, true));
  Check(!out.reboot && out.held_back, "A stays held back after the reboot");
  out = step(false, Hold(0, 0, true));
  Check(out.held_back, "until it is let go");
  out = step(false, Hold(0, 0, false));
  Check(!out.held_back, "and then it is itself again");
  out = step(false, Hold(1, 1, true));
  Check(!out.reboot && !out.held_back, "without the virus nothing changes");

  step(false, Hold(0, 0, false));
  step(true, Hold(1, 0, true));
  tracker.Reset();
  Check(!step(false, Hold(0, 0, true)).held_back, "a reset forgets it");

  // The jump control's turn, on a controller without an A.
  const Controls stick = Bindings(DefaultLayout(), false);
  Tracker other;
  out = other.Update(true, Hold(1, 1, false, 1.0f), stick, thresholds);
  Check(out.reboot && out.held_back, "the stick pushed up reboots there");
}

} // namespace

int main() {
  TestBindings();
  TestTracker();
  std::puts("vr rezbit reboot: ok");
  return 0;
}
