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
  const ShellVertex first = WorldShellVertex(0, 24, 0.f);
  const ShellVertex last = WorldShellVertex(24, 24, 0.f);
  Check(Near(first.x, last.x) && Near(first.y, last.y) && Near(first.z, last.z), "it closes");
  Check(Near(first.y, 1.f) && Near(first.z, 0.f) && Near(first.below, 0.f), "level ahead");
  Check(Near(WorldShellVertex(6, 24, 0.f).x, 1.f), "a quarter turn is to the right");
  Check(Near(WorldShellVertex(3, 24, -kShellBottom).z, 1.f) &&
            Near(WorldShellVertex(3, 24, kShellBottom).z, -1.f),
        "from straight up to straight down");
  const float repeats = ShellRepeatsAround(1.f / kTvPictureWidth) * 2.f * 3.14159265f;
  Check(Near(repeats, std::round(repeats)) && repeats > 4.f && repeats < 6.f, "whole repeats");
  // Between the vertices the pattern hardly bends: a line of the finest one (the Echo Visor's, half
  // a degree each) stays level along a face.
  const ShellVertex a = WorldShellVertex(0, 96, 0.5235988f);
  const ShellVertex b = WorldShellVertex(1, 96, 0.5235988f);
  const float mx = 0.5f * (a.x + b.x);
  const float my = 0.5f * (a.y + b.y);
  const float mz = 0.5f * (a.z + b.z);
  Check(std::abs(-std::atan2(mz, std::sqrt(mx * mx + my * my)) - a.below) < 0.0006f, "level lines");

  // The sweeping bars: always one in every sixty degrees, and the end of a sweep is the start of
  // the next bar's.
  float top = 0.f;
  float bottom = 0.f;
  float next = 0.f;
  Check(ShellSweepBar(1, 0.f, 0.1f, top, bottom) && Near(bottom, -kShellBottom / 3.f) &&
            Near(bottom - top, 0.1f),
        "a bar's edges");
  Check(ShellSweepBar(0, 1.f, 0.1f, top, next) && Near(next, bottom), "no jump between sweeps");
  Check(!ShellSweepBar(0, 0.f, 0.1f, top, bottom), "gone past straight up");
  Check(!ShellSweepBar(kShellBars, 0.2f, 0.1f, top, bottom), "gone past straight down");
  Check(ShellSweepBar(kShellBars, 0.05f, 0.1f, top, bottom) && bottom > kShellBottom,
        "sticking out at the bottom");

  // Only the shell's cells around a direction: none that a point of the cone lies in may be missing,
  // also straight up, where the cells meet, and across the first one.
  const float directions[][3] = {{0.f, 1.f, 0.f},      {0.f, 0.f, 1.f},   {0.1f, -0.995f, 0.f},
                                 {-0.6f, 0.f, -0.8f}, {-0.02f, 0.9998f, 0.f}};
  for (const auto& d : directions) {
    ShellCone cone{d[0], d[1], d[2], 0.4f};
    int drawn = 0;
    bool whole = true;
    for (int ring = 0; ring < 24; ++ring) {
      for (int side = 0; side < 96; ++side) {
        const float height = 2.f * kShellBottom / 24.f;
        const float above = height * static_cast< float >(ring) - kShellBottom;
        const bool in = ShellCellInCone(cone, side, 96, above + 0.5f * height, height);
        drawn += in;
        for (int i = 0; i < 25; ++i) {
          const ShellVertex v = WorldShellVertex(4 * side + i % 5, 4 * 96,
                                                 above + height * static_cast< float >(i / 5) / 4.f);
          whole = whole && (in || v.x * cone.x + v.y * cone.y + v.z * cone.z < std::cos(0.4f));
        }
      }
    }
    Check(whole, "every cell the cone reaches");
    Check(drawn > 0 && drawn < 96 * 24 / 4, "and few beside them");
    cone.halfAngle = 4.f;
    Check(ShellCellInCone(cone, 0, 96, -1.5f, 0.1f) && ShellCellInCone(cone, 48, 96, 1.5f, 0.1f),
          "all of them for a cone that takes in everything");
  }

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
