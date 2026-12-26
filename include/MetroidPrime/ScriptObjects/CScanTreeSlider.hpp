#ifndef _CSCANTREESLIDER
#define _CSCANTREESLIDER

#include "MetroidPrime/ScriptObjects/CScanTreeNode.hpp"

class CInputStream;

// Class, method, enum and member names are guessed.
class CScanTreeSlider : public CScanTreeNode {
public:
  enum ESetting {
    kS_ScreenBrightness = 0,
    kS_ScreenPositionX = 1,
    kS_ScreenPositionY = 2,
    kS_ScreenStretch = 3,
    kS_SfxVolume = 4,
    kS_MusicVolume = 5,
    kS_HudAlpha = 6,
    kS_HelmetAlpha = 7
  };

  CScanTreeSlider(int id, const SLdrTransform& transform, CAssetId nameStringTable,
                  const rstl::string& nameStringName, ESetting setting);

  // CScanTreeNode
  ~CScanTreeSlider();
  ENodeType GetNodeType() const;

  SCAN_TREE_VIRTUAL float GetNormalizedDefaultValue() const;
  SCAN_TREE_VIRTUAL float GetNormalizedValue() const;
  SCAN_TREE_VIRTUAL void SetNormalizedValue(float value);
  SCAN_TREE_VIRTUAL float GetSavedNormalizedValue() const;
  SCAN_TREE_VIRTUAL void RestoreSavedValue();
  SCAN_TREE_VIRTUAL void SaveValue();
  SCAN_TREE_VIRTUAL void ApplyNormalizedValue();
  SCAN_TREE_VIRTUAL void RefreshNormalizedValue();
  void SetOptionValue(int value);
  int GetDefaultOptionValue() const;
  int GetOptionValue() const;
  int GetMaxOptionValue() const;
  int GetMinOptionValue() const;

private:
  float mNormalizedValue;
  float mSavedNormalizedValue;
  ESetting mSetting;
};
CHECK_SIZEOF(CScanTreeSlider, 0x70)

// Guessed loader name.
CScanTreeSlider* LoadScanTreeSlider(int* id, CInputStream& input);

#endif // _CSCANTREESLIDER
