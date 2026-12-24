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
// stays put in the world. A vertex of its rings of `sides` faces, on the unit sphere (x right of y,
// z up), and where it lies in radians: `around` clockwise from +y seen from above, `below` the
// horizon.
inline constexpr float kShellBottom = 1.5707963f; // straight down; -kShellBottom: straight up

struct ShellVertex {
  float x, y, z;
  float around, below;
};

inline ShellVertex WorldShellVertex(int side, int sides, float below) {
  const float around =
      4.f * kShellBottom * static_cast< float >(side) / static_cast< float >(sides);
  const float level = std::cos(below);
  return {std::sin(around) * level, std::cos(around) * level, -std::sin(below), around, below};
}

// Repeats per radian around the shell: as close to `perRadian` as the pattern can come and still
// meet itself after a full turn.
inline float ShellRepeatsAround(float perRadian) {
  const float turn = 4.f * kShellBottom;
  const float repeats = std::round(perRadian * turn);
  return (repeats > 1.f ? repeats : 1.f) / turn;
}

// The part of the shell around one direction, for what only shows there: `x`, `y`, `z` a unit vector
// and half the angle it takes in, in radians. Every cell with a point in it counts (and some beside
// it): one of `sides` around and `height` radians high, `side` cells from the first one, its middle
// `below` the horizon.
struct ShellCone {
  float x, y, z;
  float halfAngle;
};

inline bool ShellCellInCone(const ShellCone& cone, int side, int sides, float below, float height) {
  const float width = 4.f * kShellBottom / static_cast< float >(sides);
  const float reach = cone.halfAngle + 0.5f * std::sqrt(width * width + height * height);
  if (reach >= 2.f * kShellBottom) {
    return true;
  }
  const ShellVertex middle = WorldShellVertex(2 * side + 1, 2 * sides, below);
  return middle.x * cone.x + middle.y * cone.y + middle.z * cone.z >= std::cos(reach);
}

// A bar that sweeps down the TV's picture over and over, on the shell: a bar every sixty degrees,
// the height of the TV's picture, each one sweeping as far as the next, so they never jump. Bar
// `index` (0 to kShellBars) for `phase`, 0 to 1 through a sweep, and `height` in radians: its edges,
// in radians below the horizon. False when none of it is on the shell; one that sticks out at an
// end is to be cut there.
inline constexpr int kShellBars = 3;

inline bool ShellSweepBar(int index, float phase, float height, float& top, float& bottom) {
  bottom = (static_cast< float >(index) + phase) * (2.f * kShellBottom / kShellBars) - kShellBottom;
  top = bottom - height;
  return top < kShellBottom && bottom > -kShellBottom;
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
