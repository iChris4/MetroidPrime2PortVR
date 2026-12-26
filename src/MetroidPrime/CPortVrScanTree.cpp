#include "MetroidPrime/CPortVrScanTree.hpp"

#ifdef TARGET_PC
#include "MetroidPrime/CPortVrOption.hpp"
#include "MetroidPrime/CScanTree.hpp"
#include "MetroidPrime/ScriptLoader/Structs/SLdrEditorProperties.hpp"
#include "MetroidPrime/ScriptObjects/CScanTreeCategory.hpp"
#include "MetroidPrime/ScriptObjects/CScanTreeMenu.hpp"
#include "MetroidPrime/ScriptObjects/CScanTreeSlider.hpp"

#include "vr/openxr_integration.h"

#include <cmath>

namespace {
using namespace PortVr;
using VrOptions::Option;

// "Restore Defaults", "No" and "Yes" are the game's own names, in the disc's language.
const char* const kRestoreDefaults = "Restore Defaults";
const char* const kNo = "No";
const char* const kYes = "Yes";

class CGroup : public CScanTreeCategory {
public:
  CGroup(int id, const rstl::vector< int >& children, const SLdrTransform& xf, CAssetId names,
         const char* name)
  : CScanTreeCategory(id, children, xf, names, rstl::string_l("Options")), mName(name) {}

  rstl::wstring GetName() const override { return CPortVrOption::Wide(mName, true); }

private:
  const char* mName;
};

// A choice, or something to do.
class CChoice : public CScanTreeMenu, public CPortVrOptionNode {
public:
  CChoice(int id, const SLdrTransform& xf, CAssetId names, const Option& option)
  : CScanTreeMenu(id, xf, names, rstl::string_l("Options"), kS_PortVr, names, rstl::string(), 0,
                  rstl::string(), 0, rstl::string(), 0, rstl::string(), 0)
  , mValue(option) {}

  CPortVrOptionNode* PortVrOption() override { return this; }
  rstl::wstring GetName() const override {
    return CPortVrOption::Wide(mValue.Of().title, true);
  }
  int GetOptionCount() const override { return mValue.Last() + 1; }
  rstl::wstring GetOptionName(int index) const override {
    return CPortVrOption::Wide(mValue.Of().names[static_cast< size_t >(index)]);
  }
  int GetCurrentOptionIndex() const override { return mValue.At(); }
  void ApplyOption(int index) override { mValue.Set(index); }
  void ApplySelectedOption() override {} // Finish has put it back

  std::string Help() const override { return mValue.Help(); }
  bool Press() override {
    mValue.Open();
    return mValue.Act();
  }
  void Finish(bool keep) override { mValue.Finish(keep); }

private:
  CPortVrOption mValue;
};

// A number.
class CNumber : public CScanTreeSlider, public CPortVrOptionNode {
public:
  CNumber(int id, const SLdrTransform& xf, CAssetId names, const Option& option)
  : CScanTreeSlider(id, xf, names, rstl::string_l("Options"), kS_HudAlpha), mValue(option) {}

  CPortVrOptionNode* PortVrOption() override { return this; }
  rstl::wstring GetName() const override {
    return CPortVrOption::Wide(mValue.Of().title, true);
  }
  float GetNormalizedDefaultValue() const override { return mValue.Share(mValue.Default()); }
  float GetNormalizedValue() const override { return mValue.Share(mValue.At()); }
  void SetNormalizedValue(float value) override { mWanted = value; } // the pointer's
  void ApplyNormalizedValue() override {
    mValue.Set(int(std::lround(mWanted * float(mValue.Last()))));
  }
  float GetSavedNormalizedValue() const override { return mSaved; }
  void SaveValue() override { mSaved = GetNormalizedValue(); }
  void RestoreSavedValue() override {} // Finish has put it back
  void RefreshNormalizedValue() override {}

  std::string Help() const override { return mValue.Help(); }
  bool Press() override {
    mValue.Open();
    return false;
  }
  void Finish(bool keep) override { mValue.Finish(keep); }
  bool Step(float dt, int way) override { return mValue.Step(dt, way); }
  rstl::wstring ValueText() const override { return CPortVrOption::Wide(mValue.Text()); }

private:
  CPortVrOption mValue;
  float mWanted = 0.f;
  float mSaved = 0.f;
};

// A page's Restore Defaults, No and Yes as the game's own.
class CRestore : public CScanTreeMenu, public CPortVrOptionNode {
public:
  CRestore(int id, const SLdrTransform& xf, CAssetId names, size_t page)
  : CScanTreeMenu(id, xf, names, rstl::string_l(kRestoreDefaults), kS_PortVr, names,
                  rstl::string_l(kNo), 0, rstl::string_l(kYes), 1, rstl::string(), 0,
                  rstl::string(), 0)
  , mPage(page) {}

  CPortVrOptionNode* PortVrOption() override { return this; }
  int GetCurrentOptionIndex() const override { return mYes ? 1 : 0; }
  void ApplyOption(int index) override { mYes = index == 1; }

  std::string Help() const override { return VrOptions::kRestoreHelp; }
  void Finish(bool keep) override {
    if (keep && mYes) {
      CPortVrOption::Restore(mPage);
    }
    mYes = false;
  }

private:
  size_t mPage;
  bool mYes = false;
};
} // namespace

rstl::rc_ptr< CScanTreeCategory > CScanTree::PortFindCategory(int parent, const char* name) const {
  if (parent >= 0 && parent < mNodes.size() &&
      mNodes[parent]->GetNodeType() == CScanTreeNode::kNT_Category) {
    const rstl::rc_ptr< CScanTreeCategory > category(mNodes[parent]);
    for (int i = 0; i < category->GetChildCount(); ++i) {
      const rstl::rc_ptr< CScanTreeNode > child = mNodes[category->GetChild(i)];
      if (child->GetNodeType() == CScanTreeNode::kNT_Category &&
          child->GetNameStringName() == name) {
        return rstl::rc_ptr< CScanTreeCategory >(child);
      }
    }
  }
  return rstl::rc_ptr< CScanTreeCategory >();
}

// The tree as the disc has it, changed for the port before it is laid out.
void CScanTree::PortAddVrSettings() {
  const rstl::rc_ptr< CScanTreeCategory > options = PortFindCategory(mRootNode, "Options");
  if (options.IsNull()) {
    return;
  }
  // Display holds the picture's brightness, place and width on a television's tube: the GameCube's
  // video output, which nothing reads here.
  const rstl::rc_ptr< CScanTreeCategory > display = PortFindCategory(options->GetId(), "Display");
  if (!display.IsNull()) {
    display->SetVisible(false);
  }
  if (!OpenXRIsRunning()) {
    return;
  }

  const CAssetId names = options->PortNameTable();
  const SLdrTransform xf;
  const bool standalone = CPortVrOption::Standalone();
  int count = 1;
  for (size_t page = 0; page < VrOptions::kPages.size(); ++page) {
    count += 2 + int(VrOptions::Options(page, standalone).count);
  }
  mNodes.reserve(mNodes.size() + count);

  // A node's number is its place in the list.
  const auto add = [&](CScanTreeNode* node) { AddNode(node); };
  const auto next = [&] { return int(mNodes.size()); };
  rstl::vector< int > pages;
  for (size_t page = 0; page < VrOptions::kPages.size(); ++page) {
    const VrOptions::List list = VrOptions::Options(page, standalone);
    rstl::vector< int > children;
    for (size_t i = 0; i < list.count; ++i) {
      const Option& option = *list.options[i];
      children.push_back(next());
      if (option.kind == VrOptions::Kind::Number) {
        add(rs_new CNumber(next(), xf, names, option));
      } else {
        add(rs_new CChoice(next(), xf, names, option));
      }
    }
    children.push_back(next());
    add(rs_new CRestore(next(), xf, names, page));
    pages.push_back(next());
    add(rs_new CGroup(next(), children, xf, names, VrOptions::kPages[page].title));
  }
  options->PortAddChild(next());
  add(rs_new CGroup(next(), pages, xf, names, "VR Settings"));
}
#endif
