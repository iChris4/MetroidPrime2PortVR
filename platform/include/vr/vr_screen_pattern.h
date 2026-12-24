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
} // namespace PortVr
