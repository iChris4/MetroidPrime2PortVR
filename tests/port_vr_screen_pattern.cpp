// SPDX-License-Identifier: MIT
#include "vr/vr_screen_pattern.h"

#include <cstdio>
#include <cstdlib>
#include <limits>

static void Check(bool value, const char* what) {
  if (!value) {
    std::fprintf(stderr, "screen pattern: %s\n", what);
    std::abort();
  }
}
static bool Near(float a, float b) { return std::abs(a - b) < 1.e-4f; }

int main() {
  using namespace PortVr;
  using Eyes = std::array< std::array< float, 4 >, 2 >;
  float across = 0.f;
  float down = 0.f;

  const float halfHeight = 27.5f * 3.14159265f / 180.f;
  const float halfWidth = std::atan(std::tan(halfHeight) * 4.f / 3.f);
  const std::array< float, 4 > tv = {-halfWidth, halfWidth, halfHeight, -halfHeight};
  Check(ScreenPatternScale(Eyes{tv, tv}, across, down) && Near(across, 1.f) && Near(down, 1.f),
        "an eye that sees what the TV shows leaves the pattern alone");

  // A Quest 3's eyes, wider outward than inward and further down than up.
  const Eyes quest = {{{-0.942f, 0.698f, 0.768f, -0.942f}, {-0.698f, 0.942f, 0.768f, -0.942f}}};
  Check(ScreenPatternScale(quest, across, down), "a headset's eyes are usable");
  const float width = std::tan(0.942f) + std::tan(0.698f);
  const float height = std::tan(0.768f) + std::tan(0.942f);
  Check(Near(across * width, kTvPictureWidth) && Near(down * height, kTvPictureHeight),
        "a part of the picture covers the TV's angle");
  Check(across < 1.f && down < 0.5f, "a headset needs a finer pattern");

  across = down = 7.f;
  const float bad = std::numeric_limits< float >::quiet_NaN();
  Check(!ScreenPatternScale(Eyes{}, across, down), "no view");
  Check(!ScreenPatternScale(Eyes{tv, std::array< float, 4 >{bad, bad, bad, bad}}, across, down),
        "one broken eye");
  Check(across == 7.f && down == 7.f, "the caller's values stay when there is no answer");

  // The shell: the first and the last side meet, up is up, and the pattern closes after a turn.
  const ShellVertex first = WorldShellVertex(0, 24, 6, 12);
  const ShellVertex last = WorldShellVertex(24, 24, 6, 12);
  Check(Near(first.x, last.x) && Near(first.y, last.y) && Near(first.z, last.z), "it closes");
  Check(Near(first.y, 1.f) && Near(first.z, 0.f) && Near(first.below, 0.f), "level ahead");
  Check(Near(WorldShellVertex(6, 24, 6, 12).x, 1.f), "a quarter turn is to the right");
  Check(Near(WorldShellVertex(3, 24, 0, 12).z, 1.f) && Near(WorldShellVertex(3, 24, 12, 12).z, -1.f),
        "from straight up to straight down");
  const float repeats = ShellRepeatsAround(1.f / kTvPictureWidth) * 2.f * 3.14159265f;
  Check(Near(repeats, std::round(repeats)) && repeats > 4.f && repeats < 6.f, "whole repeats");
  // Between the vertices the pattern hardly bends: a line of the finest one (the Echo Visor's, half
  // a degree each) stays level along a face.
  const ShellVertex a = WorldShellVertex(0, 72, 16, 24);
  const ShellVertex b = WorldShellVertex(1, 72, 16, 24);
  const float mx = 0.5f * (a.x + b.x);
  const float my = 0.5f * (a.y + b.y);
  const float mz = 0.5f * (a.z + b.z);
  Check(std::abs(-std::atan2(mz, std::sqrt(mx * mx + my * my)) - a.below) < 0.0006f, "level lines");

  // The horizon in a leaning head's picture: head tilted 30 degrees to the right, its right points
  // down and the horizon's right goes up in the picture.
  float x = 1.f;
  float y = 0.f;
  HorizonToPicture(0.f, 1.f, x, y);
  Check(Near(x, 1.f) && Near(y, 0.f), "an upright head");
  HorizonToPicture(-0.5f, 0.8660254f, x, y);
  Check(Near(x, 0.8660254f) && Near(y, -0.5f), "a tilted head");
  HorizonToPicture(0.f, 0.f, x, y);
  Check(Near(x, 0.8660254f) && Near(y, -0.5f), "no horizon straight up");
}
