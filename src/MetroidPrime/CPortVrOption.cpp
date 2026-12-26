#include "MetroidPrime/CPortVrOption.hpp"

#ifdef TARGET_PC
#include "Kyoto/Audio/CSfxManager.hpp"
#include "MetroidPrime/SFX/UI.h"
#include "MetroidPrime/SFX/UI2.h"
#include "MetroidPrime/SFX/UI3.h"

#include "port_menu_stick.h"
#include "vr/openxr_integration.h"

#include <algorithm>
#include <cmath>

using namespace PortVr;

namespace {
VrMenu::View MenuView() {
  VrMenu::View view;
#if defined(__ANDROID__)
  view.standalone = true;
#endif
  return view;
}
} // namespace

bool CPortVrOption::Standalone() { return MenuView().standalone; }

rstl::wstring CPortVrOption::Wide(const std::string& text, bool twoLines) {
  std::wstring wide(text.begin(), text.end());
  if (twoLines && wide.size() > 10) {
    const auto lines = [&](size_t at) { return std::max(at, wide.size() - at - 1); };
    size_t best = std::wstring::npos;
    for (size_t at = wide.find(L' '); at != std::wstring::npos; at = wide.find(L' ', at + 1)) {
      if (best == std::wstring::npos || lines(at) < lines(best)) {
        best = at;
      }
    }
    if (best != std::wstring::npos) {
      wide[best] = L'\n';
      wide.insert(0, L"&line-spacing=75;");
    }
  }
  return rstl::wstring(wide.c_str()); // a copy: wstring_l only points at a literal
}

std::string CPortVrOption::Help() const {
  return mOption.settles ? std::string(mOption.help) + " {A} sets it." : mOption.help;
}

// Counting a number's steps takes a while, and it is asked for in every frame.
const VrOptions::Level& CPortVrOption::Now() const {
  const PortVrSettings settings = GetVrSettings();
  if (!mLevel || !(settings == mSeen)) {
    mSeen = settings;
    mLevel = VrOptions::LevelOf(mOption, mSeen, MenuView());
  }
  return *mLevel;
}

int CPortVrOption::Default() const {
  if (!mDefault) {
    mDefault = VrOptions::LevelOf(mOption, PortVrSettings{}, MenuView()).at;
  }
  return *mDefault;
}

float CPortVrOption::Share(int position) const {
  return Last() > 0 ? float(position) / float(Last()) : 0.f;
}

std::string CPortVrOption::Text() const {
  const VrMenu::View view = MenuView();
  PortVrSettings settings = GetVrSettings();
  VrOptions::Move(mOption, settings, view, At() - Now().at);
  return VrOptions::ValueText(mOption, settings, view);
}

void CPortVrOption::Move(int position) {
  PortVrSettings settings = GetVrSettings();
  VrOptions::Move(mOption, settings, MenuView(), position - Now().at);
  SetVrSettings(settings);
}

void CPortVrOption::Set(int position) {
  position = std::clamp(position, 0, Last());
  if (mOption.settles) {
    mPending = position;
    if (position == Now().at) {
      mPending.reset();
    }
  } else {
    Move(position);
  }
}

bool CPortVrOption::Act() {
  if (mOption.kind != VrOptions::Kind::Action) {
    return false;
  }
  if (mOption.action == VrOptions::Do::CalibrateHeight) {
    OpenXRRequestHeightCalibration();
  } else if (mOption.action == VrOptions::Do::Recenter) {
    OpenXRRequestRecenter();
  }
  CSfxManager::SfxStart(SFXui_x_default_00_oneshot, 0x3c, 0x3f);
  return true;
}

void CPortVrOption::Open() {
  mPending.reset();
  mBefore = GetVrSettings();
  mWay = 0;
  mMoving = 0.f;
}

void CPortVrOption::Finish(bool keep) {
  if (keep && mPending) {
    Move(*mPending);
  } else if (!keep) {
    PortVrSettings settings = GetVrSettings();
    mOption.reset(settings, mBefore);
    SetVrSettings(settings);
  }
  mPending.reset();
}

bool CPortVrOption::Step(float dt, int way) {
  mMoving = std::max(mMoving - dt, 0.f);
  if (way != mWay) {
    mWay = way;
    mSteps = 0;
    mWait = 0.f;
  } else {
    mWait -= dt;
  }
  int steps = 0;
  while (way != 0 && mWait <= 0.f) {
    mWait += PortMenuStick::StepDelay(++mSteps, float(Last()));
    ++steps;
  }
  const int before = At();
  if (steps != 0) {
    Set(before + way * steps);
  }
  if (At() != before) {
    mMoving = 0.1f;
  }
  return mMoving > 0.f;
}

void CPortVrOption::Restore(size_t page) {
  PortVrSettings settings = GetVrSettings();
  VrOptions::Restore(page, MenuView().standalone, settings);
  SetVrSettings(settings);
  CSfxManager::SfxStart(SFXui_x_default_00_oneshot, 0x3c, 0x3f);
}
#endif
