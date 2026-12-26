#include "GuiSys/CRepeatState.hpp"
#ifdef TARGET_PC
#include "port_overlay.h"
#include "port_menu_stick.h"
#endif

CRepeatState::CRepeatState() : mTimer(0.f) {}

const bool CRepeatState::Update(float dt, bool pressed) {
#ifdef TARGET_PC
  // Port: sooner than the game's 0.6 s, and rows one can read (port_menu_stick.h).
  if (!PortOverlay::OriginalExperience()) {
    if (!pressed) {
      mTimer = 0.f;
      mPortSteps = 0;
      return false;
    }
    mTimer -= dt;
    if (mPortSteps != 0 && mTimer > 0.f) {
      return false;
    }
    mTimer = PortMenuStick::RepeatDelay(++mPortSteps);
    return true;
  }
#endif
  bool repeat = false;
  if (mTimer == 0.f) {
    if (pressed) {
      mTimer = 0.6f;
      repeat = true;
    }
  } else {
    if (pressed) {
      mTimer -= dt;
      if (mTimer <= 0.f) {
        mTimer = 0.05f;
        repeat = true;
      }
    } else {
      mTimer = 0.f;
    }
  }

  return repeat;
}
