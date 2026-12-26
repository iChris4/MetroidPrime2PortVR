// SPDX-License-Identifier: MIT
// PrimedGun: what a click of the right stick opens (platform/include/vr/vr_stick_click.h): the map only
// where the visors have another way than the quick panel, and the settings file's names.
#include "vr/vr_stick_click.h"

#include "vr/vr_settings.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

using namespace PortVr;
using StickClick::Mode;

void Check(bool condition, const char* what) {
  if (!condition) {
    std::fprintf(stderr, "vr stick click: %s\n", what);
    std::abort();
  }
}

} // namespace

int main() {
  PortVrSettings s{};
  Check(s.right_stick_click == Mode::Map, "the map is the default");
  s.xr_dpad_enabled = true;
  Check(StickClickOpensMap(s), "the map");
  s.xr_dpad_enabled = false;
  Check(!StickClickOpensMap(s), "without the gesture the panel is the way to the visors");
  s.xr_dpad_enabled = true;
  s.custom_layout_enabled = true;
  Check(!StickClickOpensMap(s), "a custom layout has its own Map control");
  s.custom_layout_enabled = false;
  s.right_stick_click = Mode::Panel;
  Check(!StickClickOpensMap(s), "the panel");

  for (const Mode mode : {Mode::Map, Mode::Panel}) {
    Mode read = StickClick::Next(mode);
    Check(read != mode && StickClick::Next(read) == mode, "the menu goes through both");
    Check(std::strcmp(StickClick::MenuText(mode), StickClick::MenuText(read)) != 0, "and names them");
    Check(StickClick::Parse(StickClick::SettingName(mode), read) && read == mode, "a name reads back");
  }
  Mode kept = Mode::Panel;
  Check(StickClick::Parse(" Map ", kept) && kept == Mode::Map, "spaces and capitals");
  Check(!StickClick::Parse("wheel", kept) && kept == Mode::Map, "an unknown name changes nothing");
  return 0;
}
