#ifndef _CPORTVROPTION
#define _CPORTVROPTION

#ifdef TARGET_PC
#include "rstl/string.hpp"

#include "vr/vr_options.h"

#include <optional>
#include <string>

// PrimedGun Echoes: one of the headset's options (vr/vr_options.h) as a menu of the game's shows
// and sets it: the pause menu (CPortVrScanTree) and the title's Options (CPortTitleVrOptions). It
// stands at a position from 0 to Last(). One that restarts something in the headset (`settles`) is
// only shown until the player is done with it.
class CPortVrOption {
public:
  typedef PortVr::VrOptions::Option Option;
  explicit CPortVrOption(const Option& option) : mOption(option) {}

  const Option& Of() const { return mOption; }
  // What it does, for a line of text. "{A}" is the A button.
  std::string Help() const;
  int Last() const { return Now().last; }
  int At() const { return mPending ? *mPending : Now().at; }
  int Default() const;
  // A position as a slider's.
  float Share(int position) const;
  std::string Text() const;

  void Set(int position);
  // For one that only does something: does it, and there is nothing to open. False for the others.
  bool Act();
  void Open();
  // The player is done with it: it stays as set, or goes back to what it was.
  void Finish(bool keep);
  // A number with the stick held to a side (-1, 1) or not (0): true while it moves.
  bool Step(float dt, int way);

  static bool Standalone();
  // A page's Restore Defaults.
  static void Restore(size_t page);
  // The names beside the nodes are two lines, as close as the game's: broken at the space nearest
  // the middle.
  static rstl::wstring Wide(const std::string& text, bool twoLines = false);

private:
  const PortVr::VrOptions::Level& Now() const;
  void Move(int position);

  const Option& mOption;
  std::optional< int > mPending;
  mutable std::optional< int > mDefault;
  mutable std::optional< PortVr::VrOptions::Level > mLevel;
  mutable PortVr::PortVrSettings mSeen;
  PortVr::PortVrSettings mBefore; // when it was opened
  int mWay = 0;                   // the side the stick is held to
  int mSteps = 0;                 // since then
  float mWait = 0.f;              // until the next
  float mMoving = 0.f;            // for a moment after each: a slider's sound
};
#endif

#endif // _CPORTVROPTION
