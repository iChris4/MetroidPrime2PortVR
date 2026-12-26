#include "MetroidPrime/CPortTitleVrOptions.hpp"

#ifdef TARGET_PC
#include "MetroidPrime/CAnimData.hpp"
#include "MetroidPrime/CModelData.hpp"
#include "MetroidPrime/CPortVrOption.hpp"
#include "MetroidPrime/CStateManager.hpp"
#include "MetroidPrime/ScriptObjects/CScriptFrontEndDataNetwork.hpp"
#include "MetroidPrime/ScriptObjects/CScriptGuiFrontEndScreen.hpp"
#include "MetroidPrime/ScriptObjects/CScriptGuiMenu.hpp"
#include "MetroidPrime/ScriptObjects/CScriptGuiSlider.hpp"
#include "MetroidPrime/ScriptObjects/CScriptPlatform.hpp"
#include "MetroidPrime/ScriptObjects/CScriptSound.hpp"
#include "MetroidPrime/ScriptObjects/CScriptTextPane.hpp"

#include "Kyoto/Audio/CSfxManager.hpp"
#include "Kyoto/Basics/CBasics.hpp"
#include "Kyoto/Graphics/CGraphics.hpp"
#include "Kyoto/Graphics/CModelFlags.hpp"
#include "Kyoto/Input/CFinalInput.hpp"
#include "Kyoto/Math/CMath.hpp"
#include "MetaRender/CCubeRenderer.hpp"

#include "vr/openxr_integration.h"

#include <algorithm>
#include <cmath>

using namespace PortVr;

namespace {
const float kFade = 0.15f; // seconds, of the box and the sentence
// The sentence, in the title's units from the middle of the menu: under the bar with its title.
const float kHelpTop = 10.1f;
const float kHelpWidth = 27.f;
const float kHelpHeight = 1.8f;
const float kHelpPixels = 20.f; // of the font, to a unit

// The objects of one class that the connections of another lead to.
template < typename T >
std::vector< T* > Targets(CStateManager& mgr, const CEntity& from, EScriptObjectState state,
                          EScriptObjectMessage msg = kSM_None) {
  std::vector< T* > out;
  const rstl::vector< TUniqueId > ids(from.FindConnectedObjects(mgr, state, msg));
  for (int i = 0; i < ids.size(); ++i) {
    if (T* target = dynamic_cast< T* >(mgr.ObjectById(ids[i]))) {
      out.push_back(target);
    }
  }
  return out;
}

template < typename T >
T* Target(CStateManager& mgr, const CEntity& from, EScriptObjectState state,
          EScriptObjectMessage msg = kSM_None) {
  const std::vector< T* > targets = Targets< T >(mgr, from, state, msg);
  return targets.empty() ? nullptr : targets.front();
}

// One of `count` directions evenly all round, the first toward the player, the last away.
CVector3f Direction(int index, int count) {
  const float y = (2.f * float(index) + 1.f) / float(count) - 1.f;
  const float across = std::sqrt(std::max(0.f, 1.f - y * y));
  const float turn = 2.39996323f * float(index);
  return CVector3f(across * std::sin(turn), y, across * std::cos(turn));
}

CColor White(float alpha) { return CColor(1.f, 1.f, 1.f, alpha); }
} // namespace

struct CPortTitleVrOptions::SNode {
  CScriptFrontEndDataNetwork* network = nullptr;
  std::unique_ptr< CPortVrOption > value; // an option
  std::optional< size_t > restores;       // the page a Restore Defaults is for
  std::unique_ptr< CScriptTextPane > name;
  CVector3f direction = CVector3f::Zero(); // from its group
  CVector3f at = CVector3f::Zero();
  float alpha = 0.f;

  bool IsGroup() const { return !value && !restores; }
};

CPortTitleVrOptions::CPortTitleVrOptions(CScriptFrontEndDataNetwork& root) : mRoot(root) {}

CPortTitleVrOptions::~CPortTitleVrOptions() {
  if (mSlideHandle) {
    CSfxManager::SfxStop(mSlideHandle);
  }
}

std::unique_ptr< CPortTitleVrOptions > CPortTitleVrOptions::Read(CScriptFrontEndDataNetwork& root,
                                                                 CStateManager& mgr) {
  std::unique_ptr< CPortTitleVrOptions > out(new CPortTitleVrOptions(root));
  // All but the first page, the television's.
  const rstl::vector< TUniqueId > pages(CScriptGuiFrontEndScreen::PortResetPages(mgr));
  for (int i = 1; i < pages.size(); ++i) {
    for (int j = 0; j < root.mNodes.size(); ++j) {
      const SDataNetworkNode& page = root.mNodes[j];
      if (page.GetId() != pages[i]) {
        continue;
      }
      for (int k = 0; k < page.mChildren.size(); ++k) {
        const CScriptFrontEndDataNetwork* option =
            root.mNodes[page.mChildren[k]].GetConstNetwork(mgr);
        if (out->ReadOption(mgr, *option) && !out->mOptionNetwork) {
          out->mOptionNetwork = option->PortCopy(mgr);
        }
      }
      // The pages' menu stands behind each of the save slots, and those are in Options.
      const int above = page.mParent > 0 ? root.mNodes[page.mParent].mParent : -1;
      if (out->mOptions != -1 || above <= 0 || !root.mNodes[above].mIsProxy) {
        continue;
      }
      const SDataNetworkNode& slot = root.mNodes[above];
      out->mOptions = slot.mParent;
      out->mGroupNetwork = root.mNodes[slot.mParent].GetConstNetwork(mgr)->PortCopy(mgr);
      if (CScriptTextPane* title = Target< CScriptTextPane >(mgr, *slot.GetConstNetwork(mgr),
                                                             kSS_Approach, kSM_Decrement)) {
        out->mTitle = title->GetUniqueId();
        out->mTitleText = title->TextSupport().GetText();
      }
    }
  }
  for (const SPart* part :
       {&out->mName, &out->mChoiceBox, &out->mChoiceValue, &out->mArrows[0], &out->mArrows[1],
        &out->mGreyArrows[0], &out->mGreyArrows[1], &out->mNumberBox, &out->mNumberValue,
        &out->mSlider, &out->mDefault}) {
    if (part->id == kInvalidUniqueId) {
      return nullptr;
    }
  }
  if (!out->mGroupNetwork || !out->mOptionNetwork) {
    return nullptr;
  }
  return out;
}

// One of the game's own options: true when it has a box like the others. What it is made of is
// noted from the first choice and the first number.
bool CPortTitleVrOptions::ReadOption(CStateManager& mgr, const CScriptFrontEndDataNetwork& option) {
  const CScriptPlatform* hanger = Target< CScriptPlatform >(mgr, option, kSS_Connect, kSM_Attach);
  const CEntity* opening = Target< CEntity >(mgr, option, kSS_ResistedDamage);
  if (hanger == nullptr || opening == nullptr) {
    return false;
  }
  CScriptTextPane* name = Target< CScriptTextPane >(mgr, *hanger, kSS_Play, kSM_Activate);
  const CScriptPlatform* box = Target< CScriptPlatform >(mgr, *hanger, kSS_Play, kSM_Activate);
  CScriptTextPane* value =
      box != nullptr ? Target< CScriptTextPane >(mgr, *box, kSS_Play, kSM_Activate) : nullptr;
  if (name == nullptr || value == nullptr) {
    return false;
  }
  const auto part = [&](const CActor* actor) {
    SPart out;
    if (actor != nullptr) {
      out.id = actor->GetUniqueId();
      out.from = actor->GetTransform();
      out.from.SetTranslation(actor->GetTranslation() - hanger->GetTranslation());
    }
    return out;
  };
  const auto sound = [&](const CEntity& from, EScriptObjectState state) {
    const CScriptSound* target = Target< CScriptSound >(mgr, from, state, kSM_Play);
    return target != nullptr ? target->GetUniqueId() : kInvalidUniqueId;
  };

  if (const CScriptGuiMenu* menu = Target< CScriptGuiMenu >(mgr, *opening, kSS_Zero)) {
    const std::vector< CEntity* > choices = Targets< CEntity >(mgr, *menu, kSS_Connect, kSM_Attach);
    if (mName.id != kInvalidUniqueId || choices.size() < 2) {
      return mName.id != kInvalidUniqueId;
    }
    // Chosen, the first choice puts up the grey arrow on the left and the last the one on the
    // right; when they are not, they put the white ones up.
    for (int side = 0; side < 2; ++side) {
      const CEntity& end = side == 0 ? *choices.front() : *choices.back();
      const auto arrow = [&](EScriptObjectState state) -> const CActor* {
        for (const CActor* actor : Targets< CActor >(mgr, end, state, kSM_Activate)) {
          if (actor->HasModelData()) {
            return actor;
          }
        }
        return nullptr;
      };
      mGreyArrows[side] = part(arrow(kSS_InternalState1));
      mArrows[side] = part(arrow(kSS_InternalState11));
    }
    mName = part(name);
    mChoiceBox = part(box);
    mChoiceValue = part(value);
    mOpenSound = sound(*opening, kSS_Zero);
    mCloseSound = sound(*menu, kSS_PressB);
    mChangeSound = sound(*menu, kSS_Footstep);
    // In the disc's language, as in the pause menu; the names only this port has are English.
    mNo = name->PortString("No");
    mYes = name->PortString("Yes");
    mRestoreName = name->PortString("Restore Defaults");
    return true;
  }
  if (const CScriptGuiSlider* slider = Target< CScriptGuiSlider >(mgr, *opening, kSS_Zero)) {
    if (mSlider.id == kInvalidUniqueId) {
      mNumberBox = part(box);
      mNumberValue = part(value);
      mSlider = part(Target< CScriptPlatform >(mgr, *slider, kSS_Play, kSM_Activate));
      mDefault = part(Target< CScriptPlatform >(mgr, *slider, kSS_Play, kSM_Deactivate));
      mSlideSfx = slider->PortSlideSfx();
      mSlideVolume = slider->PortSlideSfxVolume();
    }
    return true;
  }
  return false;
}

CPortTitleVrOptions::SNode* CPortTitleVrOptions::NodeAt(int node) const {
  const int at = node - mFirst;
  return mFirst != -1 && at >= 0 && at < int(mNodes.size()) ? mNodes[at].get() : nullptr;
}

CScriptFrontEndDataNetwork* CPortTitleVrOptions::NetworkOf(int node) const {
  const SNode* mine = NodeAt(node);
  return mine != nullptr ? mine->network : nullptr;
}

int CPortTitleVrOptions::AddNode(CStateManager& mgr, int parent,
                                 CScriptFrontEndDataNetwork& network, const rstl::wstring& name,
                                 const CVector3f& direction) {
  const int index = mRoot.mNodes.size();
  std::unique_ptr< SNode > mine(new SNode);
  mine->network = &network;
  mine->direction = direction;
  if (const CScriptTextPane* pane = dynamic_cast< CScriptTextPane* >(mgr.ObjectById(mName.id))) {
    mine->name = pane->PortCopy();
    mine->name->TextSupport().SetText(name);
  }
  mNodes.push_back(std::move(mine));

  SDataNetworkNode node(kInvalidUniqueId, index, parent, false, false);
  node.SetPos(mRoot.mNodes[parent].GetPos() + network.GetConnectionRadius() * direction);
  node.SetRenderPos(node.GetPos());
  mRoot.mNodes.push_back(node);
  rstl::vector< int >& siblings = mRoot.mNodes[parent].mChildren;
  siblings.reserve(siblings.size() + 1);
  siblings.push_back(index);
  return index;
}

// The nodes of VR Settings. A node's number is greater than its group's: the network tells by it
// whether it goes in or out.
void CPortTitleVrOptions::Add(CStateManager& mgr) {
  mFirst = mRoot.mNodes.size();
  const size_t pages = VrOptions::kPages.size();
  int count = 1 + int(pages);
  for (size_t page = 0; page < pages; ++page) {
    count += 1 + int(VrOptions::Options(page, CPortVrOption::Standalone()).count);
  }
  mRoot.mNodes.reserve(mFirst + count);

  // Where the slots and Multiplayer leave the most room.
  const CVector3f free = CVector3f(-0.3f, -0.7f, 0.65f).AsNormalized();
  const int group = AddNode(mgr, mOptions, *mGroupNetwork,
                            CPortVrOption::Wide("VR Settings", true), free);
  std::vector< int > groups;
  for (size_t page = 0; page < pages; ++page) {
    groups.push_back(AddNode(mgr, group, *mGroupNetwork,
                             CPortVrOption::Wide(VrOptions::kPages[page].title, true),
                             Direction(int(page), int(pages))));
  }
  for (size_t page = 0; page < pages; ++page) {
    const VrOptions::List list = VrOptions::Options(page, CPortVrOption::Standalone());
    const int children = int(list.count) + 1;
    for (size_t i = 0; i < list.count; ++i) {
      const VrOptions::Option& option = *list.options[i];
      NodeAt(AddNode(mgr, groups[page], *mOptionNetwork, CPortVrOption::Wide(option.title, true),
                     Direction(int(i), children)))
          ->value.reset(new CPortVrOption(option));
    }
    NodeAt(AddNode(mgr, groups[page], *mOptionNetwork, mRestoreName,
                   Direction(children - 1, children)))
        ->restores = page;
  }

  if (const CScriptTextPane* pane =
          dynamic_cast< CScriptTextPane* >(mgr.ObjectById(mChoiceValue.id))) {
    mValueText = pane->PortCopy();
    mHelpText = pane->PortCopy(kHelpWidth, kHelpHeight, int(kHelpPixels * kHelpWidth),
                               int(kHelpPixels * kHelpHeight));
    mHelpText->TextSupport().SetWordWrap(true);
  }
}

// A group's nodes all round it, the first in front: it may have moved a long way since they were
// put there, and the network keeps no more than their distance.
void CPortTitleVrOptions::LayOut(int group) {
  const SDataNetworkNode& up = mRoot.mNodes[group];
  for (int i = 0; i < up.mChildren.size(); ++i) {
    const SNode& mine = *NodeAt(up.mChildren[i]);
    SDataNetworkNode& node = mRoot.mNodes[up.mChildren[i]];
    node.SetPos(up.GetPos() + mGroupNetwork->GetConnectionRadius() *
                                  mRoot.mOrientation.Transform(mine.direction));
    node.SetRenderPos(node.GetPos());
    node.SetVelocity(CVector3f::Zero());
    node.SetX38(CVector3f::Zero());
  }
}

bool CPortTitleVrOptions::Press(int node, CStateManager& mgr) {
  const SNode& mine = *NodeAt(node);
  if (mine.IsGroup()) {
    LayOut(node);
    return false;
  }
  if (mine.value) {
    mine.value->Open();
    if (mine.value->Act()) {
      return true;
    }
  }
  mRestores = false;
  mPrevious = mNext = CRepeatState();
  mBox = SBox{node};
  mRoot.SetLocked(true, mgr);
  Play(mgr, mOpenSound);
  return true;
}

void CPortTitleVrOptions::Close(CStateManager& mgr, bool keep) {
  const SNode& mine = *NodeAt(mBox->node);
  if (mine.value) {
    mine.value->Finish(keep);
  } else if (keep && mRestores) {
    CPortVrOption::Restore(*mine.restores);
  }
  Slide(mgr, false);
  Play(mgr, mCloseSound);
  mBox->closing = true;
}

void CPortTitleVrOptions::Play(CStateManager& mgr, TUniqueId sound) const {
  if (sound != kInvalidUniqueId) {
    mgr.SendScriptMsg(sound, mRoot.GetUniqueId(), kSM_Play);
  }
}

void CPortTitleVrOptions::Slide(CStateManager& mgr, bool moving) {
  if (moving && !mSlideHandle) {
    mSlideHandle = CSfxManager::SfxStart(mSlideSfx, mSlideVolume, 63, mgr.GetNextAreaId().value,
                                         true, true);
  } else if (!moving && mSlideHandle) {
    CSfxManager::SfxStop(mSlideHandle);
    mSlideHandle = CSfxHandle();
  }
}

// The slider and the mark of the default are animations from one end to the other
// (CScriptGuiSlider::UpdatePlatforms). The game's own option poses them again when it is open.
void CPortTitleVrOptions::Pose(CStateManager& mgr, const SPart& part, float share) const {
  CScriptPlatform* platform = dynamic_cast< CScriptPlatform* >(mgr.ObjectById(part.id));
  if (platform == nullptr || !platform->HasAnimation()) {
    return;
  }
  CAnimData* anim = platform->AnimationData();
  anim->SetPhase(0.f);
  anim->SetPlaybackRate(1.f);
  platform->UpdateAnimation(share * anim->GetAnimationDuration(anim->GetCurrentAnimation()), mgr,
                            true);
  anim->PreRender();
}

void CPortTitleVrOptions::Think(float dt, CStateManager& mgr, const CFinalInput* input) {
  const bool running = OpenXRIsRunning();
  if (mFirst == -1) {
    if (!running) {
      return;
    }
    Add(mgr);
  }
  mGroupNetwork->SetActive(running);
  mOptionNetwork->SetActive(running);

  const bool ours = NodeAt(mRoot.mCurIndex) != nullptr;
  if (ours != mTitleIsOurs) {
    mTitleIsOurs = ours;
    if (CScriptTextPane* title = dynamic_cast< CScriptTextPane* >(mgr.ObjectById(mTitle))) {
      title->TextSupport().SetText(ours ? CPortVrOption::Wide("VR Settings") : mTitleText);
    }
  }
  if (mBox) {
    UpdateBox(dt, mgr, input);
  }
  UpdateHelp(dt, mgr);
}

void CPortTitleVrOptions::UpdateBox(float dt, CStateManager& mgr, const CFinalInput* input) {
  // The network stays locked until the box is gone, so no press is for both. Something else in the
  // level may have put the menu back to its start.
  mBox->shown = CMath::Clamp(0.f, mBox->shown + (mBox->closing ? -dt : dt) / kFade, 1.f);
  if (mBox->closing ? mBox->shown == 0.f : mRoot.mNodes[mBox->node].mParent != mRoot.mCurIndex) {
    Slide(mgr, false);
    mBox.reset();
    mRoot.SetLocked(false, mgr);
    return;
  }
  const SNode& mine = *NodeAt(mBox->node);
  const bool number = mine.value && mine.value->Of().kind == VrOptions::Kind::Number;
  if (!mBox->closing && input != nullptr) {
    const bool left = input->DLALeft() || input->DDPLeft();
    const bool right = input->DLARight() || input->DDPRight();
    if (input->PA() || input->PB()) {
      Close(mgr, input->PA());
    } else if (number) {
      Slide(mgr, mine.value->Step(dt, (right ? 1 : 0) - (left ? 1 : 0)));
    } else {
      const bool previous = mPrevious.Update(dt, left);
      const bool next = mNext.Update(dt, right);
      const int last = mine.value ? mine.value->Last() : 1;
      const int before = mine.value ? mine.value->At() : mRestores ? 1 : 0;
      const int at = CMath::Clamp(0, before + (next ? 1 : 0) - (previous ? 1 : 0), last);
      if (at != before) {
        if (mine.value) {
          mine.value->Set(at);
        } else {
          mRestores = at != 0;
        }
        Play(mgr, mChangeSound);
      }
    }
  }
  if (mValueText) {
    mValueText->TextSupport().SetText(mine.value  ? CPortVrOption::Wide(mine.value->Text())
                                      : mRestores ? mYes
                                                  : mNo);
  }
  if (number) {
    Pose(mgr, mSlider, mine.value->Share(mine.value->At()));
    Pose(mgr, mDefault, mine.value->Share(mine.value->Default()));
  }
}

// The option that is open or would be.
int CPortTitleVrOptions::HelpedNode() const {
  if (mBox) {
    return mBox->node;
  }
  const SDataNetworkNode& current = mRoot.mNodes[mRoot.mCurIndex];
  if (mRoot.mTransitionState != CScriptFrontEndDataNetwork::kTS_Idle ||
      current.GetSelectedChild() == -1) {
    return -1;
  }
  const int node = current.mChildren[current.GetSelectedChild()];
  const SNode* mine = NodeAt(node);
  return mine != nullptr && !mine->IsGroup() ? node : -1;
}

void CPortTitleVrOptions::UpdateHelp(float dt, CStateManager& mgr) {
  const int node = HelpedNode();
  if (node == mHelpNode) {
    mHelpShown = std::min(1.f, mHelpShown + dt / kFade);
    return;
  }
  mHelpShown = std::max(0.f, mHelpShown - dt / kFade);
  if (mHelpShown > 0.f) {
    return;
  }
  mHelpNode = node;
  if (node == -1 || !mHelpText) {
    return;
  }
  const SNode& mine = *NodeAt(node);
  std::string help = mine.value ? mine.value->Help() : VrOptions::kRestoreHelp;
  const size_t at = help.find("{A}");
  if (at != std::string::npos) {
    help.replace(at, 3,
                 CBasics::Stringize("&image=SI,0.6,1.0,%8.8X;", mRoot.mHotDotAButtonTexture));
  }
  mHelpText->TextSupport().SetText(CPortVrOption::Wide(help));
}

// As the network places the objects at its own nodes (CScriptFrontEndDataNetwork::UpdateTransition).
void CPortTitleVrOptions::Place(float dt, CStateManager& mgr) {
  if (mFirst == -1) {
    return;
  }
  const bool fromBefore = mRoot.mTransitionState == CScriptFrontEndDataNetwork::kTS_Shrink ||
                          (mRoot.mTransitionState == CScriptFrontEndDataNetwork::kTS_Move &&
                           mRoot.mTransitionForward == 1);
  const CVector3f center =
      mRoot.mNodes[fromBefore ? mRoot.mPrevIndex : mRoot.mCurIndex].GetRenderPos();
  const CTransform4f turned = mRoot.mOrientation.BuildTransform4f();
  const float alpha = mRoot.GetModelFlags().GetColorRef().GetAlpha();
  const SDataNetworkNode& current = mRoot.mNodes[mRoot.mCurIndex];
  const int chosen =
      current.GetSelectedChild() != -1 ? current.mChildren[current.GetSelectedChild()] : -1;
  for (size_t i = 0; i < mNodes.size(); ++i) {
    const int index = mFirst + int(i);
    const SDataNetworkNode& node = mRoot.mNodes[index];
    SNode& mine = *mNodes[i];
    mine.alpha = node.x60 * alpha;
    mine.at = mRoot.GetTranslation() + turned.TransposeRotate(node.GetRenderPos() - center);
    if (!mine.name || mine.alpha <= 0.f) {
      continue;
    }
    const bool selected = index == mRoot.mCurIndex || index == chosen;
    CColor color = selected ? mRoot.mSelectedColor
                            : CColor::Lerp(mRoot.mUnselectedMinColor, mRoot.mUnselectedMaxColor,
                                           node.x5c);
    float light = mine.alpha;
    if (!selected && !mine.IsGroup()) {
      // Up to a dozen names: those behind leave the ones in front readable, as in the pause menu.
      light *= CMath::Clamp(0.f, 3.f * node.x5c - 0.9f, 1.f);
    }
    mine.name->SetTransform(CTransform4f::Translate(mine.at + mName.from.GetTranslation()));
    mine.name->SetModelColor(color.WithAlphaModulatedBy(light));
    mine.name->SetRenderScale(selected ? 1.0625f : 1.f);
    mine.name->Think(dt, mgr);
    mine.name->PreRender(mgr);
  }
  if (mBox && mValueText) {
    const SNode& mine = *NodeAt(mBox->node);
    const bool number = mine.value && mine.value->Of().kind == VrOptions::Kind::Number;
    const SPart& value = number ? mNumberValue : mChoiceValue;
    mValueText->SetTransform(CTransform4f::Translate(mine.at + value.from.GetTranslation()));
    mValueText->SetModelColor(White(mBox->shown * mine.alpha));
    mValueText->PreRender(mgr);
  }
  if (mHelpText && mHelpShown > 0.f) {
    mHelpText->SetTransform(CTransform4f::Translate(mRoot.GetTranslation() +
                                                    CVector3f(0.f, -0.2f, kHelpTop)));
    mHelpText->SetModelColor(White(mHelpShown * alpha));
    mHelpText->PreRender(mgr);
  }
}

void CPortTitleVrOptions::DrawPart(const CStateManager& mgr, const SPart& part, const CVector3f& at,
                                   float alpha) const {
  const CActor* actor = dynamic_cast< const CActor* >(mgr.GetObjectById(part.id));
  if (actor == nullptr || !actor->HasModelData()) {
    return;
  }
  CTransform4f xf = part.from;
  xf.SetTranslation(at + part.from.GetTranslation());
  actor->GetModelData()->Render(CModelData::kWM_Normal, xf, nullptr,
                                CModelFlags::AlphaBlended(alpha).DepthCompareUpdate(false, false));
}

void CPortTitleVrOptions::DrawBox(const CStateManager& mgr) const {
  const SNode& mine = *NodeAt(mBox->node);
  const float alpha = mBox->shown * mine.alpha;
  if (mine.value && mine.value->Of().kind == VrOptions::Kind::Number) {
    DrawPart(mgr, mNumberBox, mine.at, alpha);
    DrawPart(mgr, mDefault, mine.at, alpha);
    DrawPart(mgr, mSlider, mine.at, alpha);
  } else {
    const int at = mine.value ? mine.value->At() : mRestores ? 1 : 0;
    const int last = mine.value ? mine.value->Last() : 1;
    DrawPart(mgr, mChoiceBox, mine.at, alpha);
    DrawPart(mgr, at > 0 ? mArrows[0] : mGreyArrows[0], mine.at, alpha);
    DrawPart(mgr, at < last ? mArrows[1] : mGreyArrows[1], mine.at, alpha);
  }
  // An arrow's material leaves its alpha test on, which would cut the soft edges of what follows.
  CGraphics::SetAlphaCompare(kAF_Always, 0, kAO_And, kAF_Always, 0);
  if (mValueText && alpha > 0.f) {
    mValueText->Render(mgr);
  }
}

void CPortTitleVrOptions::Draw(const CStateManager& mgr) const {
  std::vector< const SNode* > shown;
  for (const std::unique_ptr< SNode >& node : mNodes) {
    if (node->name && node->alpha > 0.f && node->network->GetActive()) {
      shown.push_back(node.get());
    }
  }
  const SNode* open = mBox ? NodeAt(mBox->node) : nullptr;
  std::sort(shown.begin(), shown.end(), [&](const SNode* a, const SNode* b) {
    if ((a == open) != (b == open)) {
      return b == open; // in front of everything, with its box
    }
    return a->at.GetY() > b->at.GetY();
  });
  for (const SNode* node : shown) {
    if (node == open) {
      CGraphics::SetCullMode(kCM_Front);
      DrawBox(mgr);
      CGraphics::SetCullMode(kCM_None);
    }
    node->name->Render(mgr);
  }
}

void CPortTitleVrOptions::DrawHelp(const CStateManager& mgr) const {
  if (!mHelpText || mHelpNode == -1 || mHelpShown <= 0.f) {
    return;
  }
  // On a band that darkens the bright picture behind it, softly at its ends.
  const float alpha = 0.55f * mHelpShown * mRoot.GetModelFlags().GetColorRef().GetAlpha();
  const CVector3f top = mRoot.GetTranslation() + CVector3f(0.f, 0.f, kHelpTop + 0.35f);
  const float height = kHelpHeight + 0.5f;
  const float across[4] = {-0.62f * kHelpWidth, -0.42f * kHelpWidth, 0.42f * kHelpWidth,
                           0.62f * kHelpWidth};
  gpRender->SetDepthReadWrite(false, false);
  gpRender->SetBlendMode_AlphaBlended();
  CGraphics::SetTevOp(kTS_Stage0, CGraphics::kEnvPassthru);
  CGraphics::SetTevOp(kTS_Stage1, CGraphics::kEnvPassthru);
  CGraphics::SetModelMatrix(CTransform4f::Identity());
  CGraphics::StreamBegin(kP_TriangleStrip);
  for (int i = 0; i < 4; ++i) {
    CGraphics::StreamColor(CColor(0.f, 0.f, 0.f, i == 0 || i == 3 ? 0.f : alpha));
    CGraphics::StreamVertex(top + CVector3f(across[i], 0.f, 0.f));
    CGraphics::StreamVertex(top + CVector3f(across[i], 0.f, -height));
  }
  CGraphics::StreamEnd();
  mHelpText->Render(mgr);
}
#endif
