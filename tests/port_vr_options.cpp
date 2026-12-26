// SPDX-License-Identifier: MIT
// The pause menu's VR Settings (platform/include/vr/vr_options.h) against the VR menu: every option
// finds its row there, moves as it does, and goes back to the default.
#include "vr/vr_options.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>

namespace {

using namespace PortVr;
using namespace PortVr::VrOptions;

void Check(bool condition, const char* option, const char* what) {
  if (!condition) {
    std::fprintf(stderr, "vr options: %s: %s\n", option, what);
    std::abort();
  }
}

std::string Row(const Option& option, const PortVrSettings& v, const VrMenu::View& view) {
  VrMenu::State row;
  Check(FindRow(option, v, view, row), option.title, "not in the VR menu");
  return VrMenu::BuildRows(row, v, view)[row.selected].value;
}

// A title goes on two lines of the list, broken at a space.
bool Fits(const std::string& title) {
  constexpr size_t kLine = 14;
  if (title.size() <= kLine) {
    return true;
  }
  for (size_t at = title.find(' '); at != std::string::npos; at = title.find(' ', at + 1)) {
    if (at <= kLine && title.size() - at - 1 <= kLine) {
      return true;
    }
  }
  return false;
}

void CheckPages(bool standalone) {
  VrMenu::View view;
  view.standalone = standalone;
  const PortVrSettings defaults{};
  std::set<std::string> titles;
  for (size_t page = 0; page < kPages.size(); ++page) {
    const List list = Options(page, standalone);
    Check(list.count > 0 && list.count < list.options.size(), kPages[page].title, "how many");
    PortVrSettings all{};
    for (size_t i = 0; i < list.count; ++i) {
      const Option& option = *list.options[i];
      Check(titles.insert(option.title).second, option.title, "twice");
      Check(Fits(option.title), option.title, "too long for the list");
      Check(std::strlen(option.help) > 0 && std::strlen(option.help) < 90, option.title, "its sentence");
      if (option.kind == Kind::Action) {
        Check(option.action != Do::Nothing, option.title, "does nothing");
        Check(option.row[0] == '\0' || !Row(option, defaults, view).empty(), option.title, "its row");
        continue;
      }

      // The default is one of its positions, and every position reads differently, here and in the
      // VR menu.
      PortVrSettings v{};
      const Level first = LevelOf(option, v, view);
      Check(first.last >= 1 && first.last < 400 && first.at >= 0 && first.at <= first.last, option.title,
            "its positions");
      Move(option, v, view, -first.last);
      std::set<std::string> texts, rows;
      for (int at = 0; at <= first.last; ++at) {
        const Level level = LevelOf(option, v, view);
        Check(level.at == at && level.last == first.last, option.title, "a step is not one position");
        Check(texts.insert(ValueText(option, v, view)).second, option.title, "two positions read the same");
        Check(rows.insert(Row(option, v, view)).second, option.title, "the VR menu reads the same");
        Move(option, v, view, 1);
      }
      Check(LevelOf(option, v, view).at == first.last, option.title, "past its end");

      // Restore Defaults puts back this option and nothing else.
      option.reset(v, defaults);
      Check(Row(option, v, view) == Row(option, defaults, view), option.title, "not restored");
      Move(option, all, view, first.at == first.last ? -1 : 1);
    }
    Check(!(all == defaults), kPages[page].title, "nothing changed");
    PortVrSettings restored = all;
    Restore(page, standalone, restored);
    for (size_t i = 0; i < list.count; ++i) {
      if (list.options[i]->kind != Kind::Action) {
        Check(Row(*list.options[i], restored, view) == Row(*list.options[i], defaults, view),
              list.options[i]->title, "not restored with its page");
      }
    }
  }
}

} // namespace

int main() {
  CheckPages(false);
  CheckPages(true);

  // Names and rows that mean the same: a wrong order would swap them silently.
  VrMenu::View view;
  const auto option = [](size_t page, const char* title) -> const Option& {
    for (const Option& candidate : kPages[page].options) {
      if (std::strcmp(candidate.title, title) == 0) {
        return candidate;
      }
    }
    std::abort();
  };
  const auto says = [&](const Option& which, int at, const char* name, const char* row) {
    PortVrSettings v{};
    Move(which, v, view, at - LevelOf(which, v, view).at);
    Check(ValueText(which, v, view) == name, which.title, name);
    Check(Row(which, v, view) == row, which.title, row);
  };
  says(option(0, "Walking Direction"), 0, "Hand", "CONTROLLER");
  says(option(0, "Walking Direction"), 1, "Head", "HEADSET");
  says(option(0, "Snap Turn"), 1, "On", "ON");
  says(option(0, "Snap Turn Angle"), 3, "90 degrees", "90");
  says(option(1, "Cannon Hand"), 0, "Left", "OFF");
  says(option(1, "Cannon Hand"), 1, "Right", "ON");
  says(option(1, "Rumble Hands"), 0, "Split", "SPLIT");
  says(option(1, "Rumble Hands"), 1, "Both", "BOTH");
  says(option(1, "Rumble Hands"), 2, "Left", "LEFT");
  says(option(1, "Rumble Hands"), 3, "Right", "RIGHT");
  says(option(4, "Refresh Rate"), 0, "Default", "DEFAULT");
  says(option(4, "Refresh Rate"), 4, "120 Hz", "120 HZ");
  view.standalone = true;
  says(option(4, "Processor Speed"), 3, "Saving", "POWER SAVINGS");
  return 0;
}
