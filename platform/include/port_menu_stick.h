#ifndef PORT_MENU_STICK_H
#define PORT_MENU_STICK_H

// How menus read the left stick. The GameCube's needs 0.7 of the game's range, where a stick at its
// very edge gives 0.75 and one pushed a little off the axis less than 0.7: its pad had an octagonal
// gate to push into. On a round stick, a headset controller's above all, most of a push is over
// before the menu moves, and a slanted one never moves it. Here half a push is enough, the stronger
// axis wins, and a held direction repeats sooner than the game's 0.6 s but slower than its 20 rows a
// second, until it has been held for a while. The Original experience keeps the game's reading.

namespace PortMenuStick {

enum Way : unsigned char { kWay_None, kWay_Up, kWay_Right, kWay_Down, kWay_Left };

// In the game's range: 0.3 is the stick a little under half way out.
constexpr float kPress = 0.3f;
constexpr float kRelease = 0.2f;
// A held direction gives way to the other axis only when that is clearly the stronger.
constexpr float kTurn = 1.4f;

// The direction the stick (x right, y up) asks for, after `held`.
constexpr Way Read(Way held, float x, float y) {
  const float ax = x < 0.f ? -x : x;
  const float ay = y < 0.f ? -y : y;
  const Way along = x < 0.f ? kWay_Left : kWay_Right;
  const Way upright = y < 0.f ? kWay_Down : kWay_Up;
  if (held == along && ax > kRelease && ay < kTurn * ax) {
    return held;
  }
  if (held == upright && ay > kRelease && ax < kTurn * ay) {
    return held;
  }
  if (ax <= kPress && ay <= kPress) {
    return kWay_None;
  }
  return ax > ay ? along : upright;
}

// Seconds until a held direction moves again: `steps` is how often it already has since it was
// pushed, the first move included.
constexpr float RepeatDelay(int steps) { return steps <= 1 ? 0.35f : steps <= 12 ? 0.11f : 0.05f; }

// The same for a slider of `steps`: a few steps one can count, then the rest within a second.
constexpr float StepDelay(int step, float steps) {
  return step <= 1 ? 0.3f : step <= 7 ? 0.09f : steps > 20.f ? 1.f / steps : 0.05f;
}

} // namespace PortMenuStick

#endif // PORT_MENU_STICK_H
