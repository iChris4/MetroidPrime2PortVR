// SPDX-License-Identifier: MIT
#pragma once

#include <array>
#include <cmath>

// The game sizes some full-screen details as a part of the picture: the Echo Visor's scan lines and
// the width of its outlines. One eye's picture takes in far more of the view than the TV's, so the
// same part of it looks more than twice as coarse. No game types here:
// tests/port_vr_screen_pattern.cpp checks it.
namespace PortVr {
inline constexpr float kTvPictureHeight = 1.0411341f;              // 2 * tan(55 degrees / 2)
inline constexpr float kTvPictureWidth = kTvPictureHeight * 4.f / 3.f;

// What to multiply a part of the picture by, so that it covers the angle it covers on the TV. One
// answer for both eyes: they must show the same pattern. `fov` holds each eye's left, right, up and
// down angles in radians. False when an eye has no usable view.
inline bool ScreenPatternScale(const std::array< std::array< float, 4 >, 2 >& fov, float& across,
                               float& down) {
  float width = 0.f;
  float height = 0.f;
  for (const auto& eye : fov) {
    const float eyeWidth = std::tan(eye[1]) - std::tan(eye[0]);
    const float eyeHeight = std::tan(eye[2]) - std::tan(eye[3]);
    if (!(eyeWidth > 0.1f && eyeWidth < 100.f && eyeHeight > 0.1f && eyeHeight < 100.f)) {
      return false;
    }
    width += 0.5f * eyeWidth;
    height += 0.5f * eyeHeight;
  }
  across = kTvPictureWidth / width;
  down = kTvPictureHeight / height;
  return true;
}

// Such a pattern laid across the picture turns with the head. Laid on a sphere around the viewer it
// stays put in the world: a grid of `sides` by `rings` faces, seen from inside, pole to pole. The
// vertex on the unit sphere (x right of y, z up), and where it lies in radians: `around` clockwise
// from +y seen from above, `below` the horizon.
struct ShellVertex {
  float x, y, z;
  float around, below;
};

inline ShellVertex WorldShellVertex(int side, int sides, int ring, int rings) {
  const float pi = 3.14159265f;
  const float around = 2.f * pi * static_cast< float >(side) / static_cast< float >(sides);
  const float below = pi * (static_cast< float >(ring) / static_cast< float >(rings) - 0.5f);
  const float level = std::cos(below);
  return {std::sin(around) * level, std::cos(around) * level, -std::sin(below), around, below};
}

// Repeats per radian around the shell: as close to `perRadian` as the pattern can come and still
// meet itself after a full turn.
inline float ShellRepeatsAround(float perRadian) {
  const float turn = 2.f * 3.14159265f;
  const float repeats = std::round(perRadian * turn);
  return (repeats > 1.f ? repeats : 1.f) / turn;
}

// A direction given along the horizon (x right, y down) as it lies in the picture of a head that
// leans to the side. `rightZ` and `upZ`: how far the head's own right and up point up.
inline void HorizonToPicture(float rightZ, float upZ, float& x, float& y) {
  const float length = std::sqrt(rightZ * rightZ + upZ * upZ);
  if (!(length > 0.001f)) {
    return; // straight up or down: no horizon to go by
  }
  const float s = rightZ / length;
  const float c = upZ / length;
  const float across = c * x - s * y;
  y = s * x + c * y;
  x = across;
}
} // namespace PortVr
