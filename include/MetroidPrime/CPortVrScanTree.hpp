#ifndef _CPORTVRSCANTREE
#define _CPORTVRSCANTREE

#ifdef TARGET_PC
#include "rstl/string.hpp"

#include <string>

// PrimedGun Echoes: the headset's options (vr/vr_options.h) in the pause menu's tree, under Options:
// CScanTree::PortAddVrSettings adds them. A choice is a node like the game's own menus and a number
// one like its sliders, so the pause screen draws and turns them as it does those. This is what it
// asks of them besides; the game's own nodes have none.
class CPortVrOptionNode {
public:
  virtual ~CPortVrOptionNode() {}
  // What it does, for the line under the tree. "{A}" is the A button.
  virtual std::string Help() const = 0;
  // A press on the node: true when that was all, with nothing to open.
  virtual bool Press() { return false; }
  // The player is done with it: it stays as set, or goes back to what it was.
  virtual void Finish(bool keep) = 0;
  // A slider with the stick held to a side (-1, 1) or not (0): true while it moves.
  virtual bool Step(float dt, int way) { return false; }
  // What a slider reads.
  virtual rstl::wstring ValueText() const { return rstl::wstring(); }
};
#endif

#endif // _CPORTVRSCANTREE
