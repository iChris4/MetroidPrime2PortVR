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
}
