// How menus read the left stick (port_menu_stick.h).
#include "port_menu_stick.h"

#include <cstdio>
#include <cstdlib>
#include <initializer_list>

using namespace PortMenuStick;

namespace {

void Check(bool ok, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "port_menu_stick: %s\n", what);
    std::abort();
  }
}

// PADClamp and the game's scale: what a round stick, pushed (x, y) out of 1, reads in the game.
struct Reading {
  float x, y;
};
Reading Game(float x, float y) {
  const auto cut = [](float v) {
    const float raw = 100.f * v;
    const float size = raw < 0.f ? -raw : raw;
    const float left = size > 15.f ? size - 15.f : 0.f;
    return raw < 0.f ? -left : left;
  };
  float gx = cut(x);
  float gy = cut(y);
  const float ax = gx < 0.f ? -gx : gx;
  const float ay = gy < 0.f ? -gy : gy;
  const float reach = 40.f * ay <= 40.f * ax ? 40.f * ax + 32.f * ay : 40.f * ay + 32.f * ax;
  if (reach > 40.f * 72.f) {
    gx *= 40.f * 72.f / reach;
    gy *= 40.f * 72.f / reach;
  }
  return {gx / 96.f, gy / 96.f};
}

Way Push(Way held, float x, float y) {
  const Reading r = Game(x, y);
  return Read(held, r.x, r.y);
}

} // namespace

int main() {
  // The stick at rest, and the four ways.
  Check(Push(kWay_None, 0.f, 0.f) == kWay_None, "at rest");
  Check(Push(kWay_None, 0.f, 1.f) == kWay_Up, "up");
  Check(Push(kWay_None, 0.f, -1.f) == kWay_Down, "down");
  Check(Push(kWay_None, 1.f, 0.f) == kWay_Right, "right");
  Check(Push(kWay_None, -1.f, 0.f) == kWay_Left, "left");

  // Half a push is enough, a resting thumb is not.
  Check(Push(kWay_None, 0.f, -0.5f) == kWay_Down, "half a push");
  Check(Push(kWay_None, 0.f, -0.35f) == kWay_None, "a resting thumb");

  // A slanted push, which the game's own reading misses altogether.
  const Reading slant = Game(0.5f, -0.866f);
  Check(slant.y > -0.7f && slant.x < 0.7f, "the game misses 30 degrees off the axis");
  Check(Push(kWay_None, 0.5f, -0.866f) == kWay_Down, "30 degrees off the axis");
  Check(Push(kWay_None, 0.866f, -0.5f) == kWay_Right, "30 degrees off the other axis");

  // Held, it stays until clearly let go: no flicker at the edge.
  Check(Push(kWay_Down, 0.f, -0.38f) == kWay_Down, "held a little lower");
  Check(Push(kWay_Down, 0.f, -0.3f) == kWay_None, "let go");
  // Or until the stick clearly turns to the other axis, or over to the other side.
  Check(Push(kWay_Down, 0.72f, -0.69f) == kWay_Down, "about diagonal keeps the direction");
  Check(Push(kWay_Down, 0.95f, -0.3f) == kWay_Right, "turned");
  Check(Push(kWay_Down, 0.f, 1.f) == kWay_Up, "over to the other side");
  Check(Push(kWay_Left, 1.f, 0.f) == kWay_Right, "over to the other side, across");

  // The repeats: a pause a tap stays within, rows one can read, then the game's own pace.
  Check(RepeatDelay(1) >= 0.3f && RepeatDelay(1) < 0.6f, "the first repeat");
  Check(RepeatDelay(2) > 0.08f && RepeatDelay(12) > 0.08f, "rows one can read");
  Check(RepeatDelay(13) == 0.05f, "a long list");
  float held = 0.f;
  int rows = 0;
  while (held < 1.f) {
    held += RepeatDelay(++rows);
  }
  Check(rows >= 6 && rows <= 8, "about seven rows in a second");

  // A slider: from end to end in about two seconds, however many steps.
  for (const float steps : {20.f, 60.f, 118.f}) {
    float time = 0.f;
    for (int step = 1; step < int(steps); ++step) {
      time += StepDelay(step, steps);
    }
    Check(time > 1.f && time < 2.f, "a slider from end to end");
  }
  return 0;
}
