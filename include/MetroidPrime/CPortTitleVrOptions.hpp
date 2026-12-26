#ifndef _CPORTTITLEVROPTIONS
#define _CPORTTITLEVROPTIONS

#ifdef TARGET_PC
#include "GuiSys/CRepeatState.hpp"
#include "Kyoto/Audio/CSfxHandle.hpp"
#include "Kyoto/Math/CTransform4f.hpp"
#include "Kyoto/Math/CVector3f.hpp"
#include "MetroidPrime/TGameTypes.hpp"
#include "rstl/string.hpp"

#include <memory>
#include <optional>
#include <vector>

class CFinalInput;
class CScriptFrontEndDataNetwork;
class CScriptTextPane;
class CStateManager;

// PrimedGun Echoes: VR Settings in the title's Options, beside the save slots, while the headset
// runs: the same groups and options as in the pause menu (vr/vr_options.h).
//
// The title's menus are objects of its level, several for each node with its name, value and box,
// and the level has nearly as many objects as the game can hold. So these nodes have none: the root
// of the network has them in its list, where it lays them out, turns and opens them as the others,
// and what stands at them is drawn here, with the font, the box, the arrows and the slider the
// level has for the game's own options.
class CPortTitleVrOptions {
public:
  // What the level has, when it is loaded and nothing in it has moved yet. Null without options.
  static std::unique_ptr< CPortTitleVrOptions > Read(CScriptFrontEndDataNetwork& root,
                                                     CStateManager& mgr);
  ~CPortTitleVrOptions();

  const CScriptFrontEndDataNetwork* Root() const { return &mRoot; }
  // How a node of its own behaves; a node of the level's has an object for it.
  CScriptFrontEndDataNetwork* NetworkOf(int node) const;
  // A press on the node. False when it is a group, now laid out for the network to open.
  bool Press(int node, CStateManager& mgr);
  // `input` is null while the save screen has it.
  void Think(float dt, CStateManager& mgr, const CFinalInput* input);
  // The network has moved its nodes for this tick.
  void Place(float dt, CStateManager& mgr);
  // The names and the open option, for the menu's depth.
  void Draw(const CStateManager& mgr) const;
  // What the option does, on the screen itself.
  void DrawHelp(const CStateManager& mgr) const;

private:
  struct SNode;
  // Something of the level's, drawn at one of these nodes: which, and from where the node is.
  struct SPart {
    TUniqueId id = kInvalidUniqueId;
    CTransform4f from = CTransform4f::Identity();
  };
  struct SBox {
    int node = 0;
    float shown = 0.f;
    bool closing = false;
  };

  explicit CPortTitleVrOptions(CScriptFrontEndDataNetwork& root);
  bool ReadOption(CStateManager& mgr, const CScriptFrontEndDataNetwork& option);
  void Add(CStateManager& mgr);
  int AddNode(CStateManager& mgr, int parent, CScriptFrontEndDataNetwork& network,
              const rstl::wstring& name, const CVector3f& direction);
  SNode* NodeAt(int node) const;
  void LayOut(int group);
  int HelpedNode() const;
  void UpdateHelp(float dt, CStateManager& mgr);
  void UpdateBox(float dt, CStateManager& mgr, const CFinalInput* input);
  void Close(CStateManager& mgr, bool keep);
  void Slide(CStateManager& mgr, bool moving);
  void Pose(CStateManager& mgr, const SPart& part, float share) const;
  void Play(CStateManager& mgr, TUniqueId sound) const;
  void DrawPart(const CStateManager& mgr, const SPart& part, const CVector3f& at,
                float alpha) const;
  void DrawBox(const CStateManager& mgr) const;

  CScriptFrontEndDataNetwork& mRoot;
  int mOptions = -1; // the node of the title's Options
  std::unique_ptr< CScriptFrontEndDataNetwork > mGroupNetwork;
  std::unique_ptr< CScriptFrontEndDataNetwork > mOptionNetwork;

  // The level's: a name beside its node, the box with a choice's value and arrows (left, right),
  // the one with a number's slider.
  SPart mName, mChoiceBox, mChoiceValue, mArrows[2], mGreyArrows[2];
  SPart mNumberBox, mNumberValue, mSlider, mDefault;
  TUniqueId mTitle = kInvalidUniqueId; // "Options", over the menu
  TUniqueId mOpenSound = kInvalidUniqueId;
  TUniqueId mCloseSound = kInvalidUniqueId;
  TUniqueId mChangeSound = kInvalidUniqueId;
  ushort mSlideSfx = 0;
  int mSlideVolume = 0;
  rstl::wstring mTitleText, mNo, mYes, mRestoreName;

  int mFirst = -1; // of these nodes in the network's list
  std::vector< std::unique_ptr< SNode > > mNodes;
  std::unique_ptr< CScriptTextPane > mValueText;
  std::unique_ptr< CScriptTextPane > mHelpText;
  int mHelpNode = -1;
  float mHelpShown = 0.f;
  bool mTitleIsOurs = false;
  std::optional< SBox > mBox;
  bool mRestores = false; // Yes in Restore Defaults
  CRepeatState mPrevious, mNext;
  CSfxHandle mSlideHandle;
};
#endif

#endif // _CPORTTITLEVROPTIONS
