#include "MetroidPrime/CInGameGuiManager.hpp"

#include "GuiSys/CGuiFrame.hpp"
#include "GuiSys/CGuiCamera.hpp"
#include "GuiSys/CGuiFrameLoader.hpp"
#include "GuiSys/CGuiHeadWidget.hpp"
#include "GuiSys/CGuiWidgetDrawParms.hpp"
#include "Kyoto/CDependencyGroup.hpp"
#include "Kyoto/CFrameDelayedKiller.hpp"
#include "Kyoto/CResFactory.hpp"
#include "Kyoto/Audio/CSfxManager.hpp"
#include "Kyoto/Audio/CStreamAudioManager.hpp"
#include "Kyoto/Graphics/CGraphics.hpp"
#include "Kyoto/Graphics/CModel.hpp"
#include "Kyoto/Input/IController.hpp"
#include "Kyoto/CSimplePool.hpp"
#include "MetroidPrime/CAutoMapper.hpp"
#include "MetroidPrime/CArchitectureQueue.hpp"
#include "MetroidPrime/Decode.hpp"
#include "MetroidPrime/CCameraManager.hpp"
#include "MetroidPrime/Cameras/CFirstPersonCamera.hpp"
#include "MetroidPrime/TCastTo.hpp"
#include "MetroidPrime/CGameGlobalObjects.hpp"
#include "MetroidPrime/CMain.hpp"
#include "MetroidPrime/CGameArea.hpp"
#include "MetroidPrime/CWorld.hpp"
#include "MetroidPrime/CInGameQuitScreen.hpp"
#include "MetroidPrime/CMessageScreen.hpp"
#include "MetroidPrime/CPauseScreen.hpp"
#include "MetroidPrime/CPauseScreenBlur.hpp"
#include "MetroidPrime/CStateManager.hpp"
#include "MetroidPrime/Player/CGameState.hpp"
#include "MetroidPrime/Player/CGameMode.hpp"
#include "MetroidPrime/Player/CPlayer.hpp"
#include "MetroidPrime/Player/CPlayerGun.hpp"
#include "MetroidPrime/Tweaks/CTweakGui.hpp"
#include "MetroidPrime/Tweaks/CTweakAutoMapper.hpp"
#include "MetaRender/CCubeRenderer.hpp"
#include "MetroidPrime/CTurretHud.hpp"
#include "MetroidPrime/HUD/CSamusHud.hpp"
#include "MetroidPrime/Player/CPlayerVisor.hpp"
#include "MetroidPrime/Player/CSamusFaceReflection.hpp"
#include "rstl/algorithm.hpp"
#include "rstl/math.hpp"

#include <limits.h>
#ifdef TARGET_PC
#include "port_entry.h"
#include "port_freecam.h"
#include "port_third_person.h"
#include "port_overlay.h"
#include "port_game_ui.h"
#include "port_skip_prompt.h"
#include "port_pointer.h"
#include "GuiSys/CGuiModel.hpp"
#include "vr/vr_helmet.h"
#include "vr/vr_host.h"
#include "vr/vr_pad.h"
#include "vr/vr_view.h"
#include <algorithm>
#include <aurora/gfx.h>
#include <float.h>
#endif
#include "MetroidPrime/SFX/UI.h"

static const char* const skInGameGuiDGRPs[] = {
    "InGameGui_DGRP", "grappleArm_DGRP", "Bomb_DGRP", "Common_DGRP", "Ice_DGRP", "Phazon_DGRP",
    "Plasma_DGRP", "Power_DGRP", "Wave_DGRP", "BallTransition_DGRP", "SamusFace_DGRP",
    "SamusBallCMDL_DGRP"};

static float skMapScreenCameraOffset = 2.f;
static uint skInGameTextureReloadPriority = 0;

struct SDumpableTextureInfo {
  CAssetId mId;
  int mScore;
  TToken< CTexture > mToken;

  SDumpableTextureInfo(int score, CAssetId id, TToken< CTexture >& token)
  : mId(id), mScore(score), mToken(token) {}
};

struct CTextureScoreGreaterThan {
  bool operator()(const SDumpableTextureInfo& a, const SDumpableTextureInfo& b) const {
    return a.mScore < b.mScore;
  }
};

CInGameGuiManager::CInGameGuiManager(const CStateManager& mgr, CGuiFrameLoader& hud,
                                     CGuiFrameLoader& memo, CGuiFrameLoader* helmet,
                                     CGuiFrameLoader* darkMask, int playerIndex)
: mPlayerIndex(playerIndex)
, mIsSinglePlayer(mgr.GetViewportLayoutIndex() == 0)
, mDeathDot(gpSimplePool->GetObj("TXTR_DeathDot"))
, mFaceplateDecoration(mgr, playerIndex)
, mPlayerVisor(rs_new CPlayerVisor(mgr, playerIndex))
, mSamusHud(rs_new CSamusHud(mgr, hud, memo, helmet, playerIndex))
, mAutoMapper(mIsSinglePlayer ? rs_new CAutoMapper(mgr, playerIndex) : nullptr)
, mSamusReflection(nullptr)
, mPauseScreenBlur(rs_new CPauseScreenBlur())
, mQuitScreen(nullptr)
, mMessageScreen(nullptr)
, mPauseScreen(nullptr)
, mTurretHud(nullptr)
, mPauseGameHudMessage(kInvalidAssetId)
, mPauseGameHudTime(0.f)
, mPauseScreenDGRPs(LockPauseScreenDependencies())
, mPrevState(kIGGS_Zero)
, mNextState(kIGGS_Zero)
, mHelmetVisMode(gpTweakGui->GetHelmetVisMode())
, mEnableTargetingManager(gpTweakGui->GetEnableTargetingManager())
, mEnableAutoMapper(gpTweakGui->GetEnableAutoMapper())
, mHudVisMode(gpTweakGui->GetHudVisMode())
, mEnablePlayerVisor(gpTweakGui->GetEnablePlayerVisor())
, mAutoMapperRotation(CQuaternion::NoRotation())
, mAutoMapperOffset(CVector3f::Zero())
, mCameraRotation(CQuaternion::NoRotation())
, mCameraOffset(CVector3f::Zero())
, mMapCameraTransform(CTransform4f::Identity())
, mVisorStaticAlpha(mgr.GetPlayer(playerIndex)->GetVisorStaticAlpha())
, mDarkOuterMask(nullptr)
, mLoaded(false)
, mPlayerAlive(true)
, mDeferTransition(false) {
  mDeathDot.Lock();
  if (gpGameState->GetGameMode().GetGameModeType() == 'SNGL') {
    mInGameGuiDGRPs.reserve(12);
    for (uint i = 0; i < 12; ++i) {
      TToken< CDependencyGroup > token = gpSimplePool->GetObj(skInGameGuiDGRPs[i]);
      token.Lock();
      mInGameGuiDGRPs.push_back(token);
    }
  }
  if (darkMask != nullptr) {
    mDarkMaskFrame = rstl::auto_ptr< CGuiFrame >(darkMask->CreateFrame());
  }
}

bool CInGameGuiManager::CheckDGRPLoadComplete() {
  for (TPauseScreenDGRPs::iterator it = mPauseScreenDGRPs.begin();
       it != mPauseScreenDGRPs.end(); ++it) {
    if (!it->IsLoaded()) {
      return false;
    }
  }
  for (rstl::vector< TToken< CDependencyGroup > >::iterator it = mInGameGuiDGRPs.begin();
       it != mInGameGuiDGRPs.end(); ++it) {
    if (!it->IsLoaded()) {
      return false;
    }
  }
  return true;
}

bool CInGameGuiManager::CheckLoadComplete(const CStateManager& mgr) {
  if (mLoaded) {
    return true;
  }
  if (!CheckDGRPLoadComplete()) {
    return false;
  }
  if (mDarkMaskFrame.get() != nullptr) {
    if (!mDarkMaskFrame->GetIsFinishedLoading()) {
      return false;
    }
    mDarkOuterMask = mDarkMaskFrame->FindWidget("model_dark_outermask");
  }
  if (mAutoMapper.null()) {
    CGuiWidget* mapWidget = mSamusHud->GetLoadedHudFrame()->FindWidget(rstl::string_l("model_automapper"));
    if (mapWidget) {
      mapWidget->SetVisibility(false, kTM_Children);
    }
  }
  if ((!mAutoMapper.null() && !mAutoMapper->CheckLoadComplete()) ||
      !mSamusHud->CheckLoadComplete(mgr) || !mDeathDot.TryCache()) {
    return false;
  }

  if (!mAutoMapper.null()) {
    CGuiWidget* root = mSamusHud->GetAutomapperRoot();
    CGuiCamera* camera = mSamusHud->GetHudCamera();
    if (root && camera) {
      CTransform4f rotation = root->GetWorldTransform();
      rotation.Orthonormalize();
      mAutoMapperRotation = CQuaternion::FromMatrix(rotation);
      mAutoMapperOffset = root->GetWorldTransform().GetTranslation();
      mCameraRotation = CQuaternion::NoRotation();
      mCameraOffset = camera->GetWorldTransform().GetTranslation() +
                      CVector3f(0.f, skMapScreenCameraOffset, gpTweakAutoMapper->GetCamVerticalOffset());
      mMapCameraTransform = CTransform4f(mCameraRotation.BuildTransform(), mCameraOffset);
    }
  }
  InitializeDumpableARAMTextures();
  mLoaded = true;
  return true;
}

bool CInGameGuiManager::GetIsGameDraw() const {
  return mPauseScreenBlur->IsGameDraw();
}

void CInGameGuiManager::PrepareScanDisplay(const CStateManager& mgr, int playerIndex) {
  if (!mSamusHud.null()) {
    mSamusHud->PrepareScanDisplay(mgr, playerIndex);
  }
}

void CInGameGuiManager::PreDraw(CStateManager& mgr, bool cameraActive) {
  if (!mSamusReflection.null() && cameraActive) {
    mSamusReflection->PreDraw(mgr);
  }
}

void CInGameGuiManager::DrawDarkVisorMask(const CStateManager& mgr) const {
  if (mDarkOuterMask != nullptr) {
    CGraphics::SetDepthRange(1.f / 512.f, 1.f / 256.f);
#ifdef TARGET_PC
    // Port: the HUD camera scales the lens with the HUD scale (CSamusHud::Draw), so the mask that
    // keeps the visor's highlight inside the lens scales with it.
    AuroraSetStereoDrawRoute(AURORA_STEREO_ROUTE_HEAD_LOCKED);
    PortOverlay::SetHudScalingActive(PortOverlay::HudScale() != PortOverlay::kHudScaleMax);
#endif
    // The HUD frame's camera (not its root, whose Draw draws nothing), then the outer mask under it.
    mSamusHud->GetLoadedHudFrame()->GetFrameCamera()->Draw(CGuiWidgetDrawParms::Default());
    mDarkOuterMask->Draw(CGuiWidgetDrawParms::Default());
#ifdef TARGET_PC
    PortOverlay::SetHudScalingActive(false);
    AuroraSetStereoDrawRoute(AURORA_STEREO_ROUTE_WORLD);
#endif
  }
}

void CInGameGuiManager::DrawScanVisor(float time, const CStateManager& mgr, const CColor& sweepColor,
                                      const CColor& inactiveColor, const CColor& inactiveExternalColor,
                                      const CColor* palette, int paletteSize,
                                      const CVector3f& direction) const {
  if (!mPlayerVisor.null()) {
#ifdef TARGET_PC
    // Trilogy (rs5mp2_p): the scan visor has no rectangular window, the lens round the pointer
    // takes its place (CPlayerVisor::DrawScanEffect), so the whole view is the "inside".
    const CViewport& viewport = CGraphics::GetViewport();
    const CVector2i size =
        port::entry::IsTrilogy(port::entry::CurrentDiscVersion())
            ? CVector2i(viewport.mWidth, viewport.mHeight)
            : mPlayerVisor->GetScanWindowViewportSize(mgr);
#else
    const CVector2i size = mPlayerVisor->GetScanWindowViewportSize(mgr);
#endif
    gpRender->DrawScanVisor(time, float(size.GetX()), float(size.GetY()), sweepColor, inactiveColor,
                             inactiveExternalColor, palette, paletteSize, direction);
  }
}

#ifdef TARGET_PC
namespace {
// Port: project the minimap mask model's bounds to GUI pixels (padded for fat fingers) and publish
// them, right after the model is drawn so the HUD camera's matrices are still current.
void PortPublishMinimapRect(const CGuiWidget* widget, const CTransform4f& world) {
  CAABox box = CAABox::MakeNullBox();
  const CGuiModel* guiModel = static_cast< const CGuiModel* >(widget);
  float x0 = FLT_MAX, y0 = FLT_MAX, x1 = -FLT_MAX, y1 = -FLT_MAX;
  bool ok = guiModel->PortGetBounds(box);
  for (int i = 0; ok && i < 8; ++i) {
    float gx, gy;
    if (!PortGuiHit::Project(world, box.GetPoint(i), gx, gy)) {
      ok = false;
      break;
    }
    x0 = std::min(x0, gx);
    x1 = std::max(x1, gx);
    y0 = std::min(y0, gy);
    y1 = std::max(y1, gy);
  }
  const float padX = 0.15f * (x1 - x0);
  const float padY = 0.15f * (y1 - y0);
  PortMinimap::SetRect(ok, x0 - padX, y0 - padY, x1 + padX, y1 + padY);
}
} // namespace

#endif
void CInGameGuiManager::Draw(const CStateManager& mgr) const {
#ifdef TARGET_PC
  // The minimap rect is published whole when the draw ends (readers on other threads).
  struct MinimapFrameScope {
    MinimapFrameScope() { PortMinimap::BeginFrame(); }
    ~MinimapFrameScope() { PortMinimap::EndFrame(); }
  } minimapFrameScope;
#endif
  const bool notInCine = !mgr.GetCameraManager(mPlayerIndex)->IsInCinematicCamera();
  float staticAlpha = 0.f;
  const CPlayer& player = *mgr.GetPlayer(mPlayerIndex);
  const float deathTime = player.GetDeathTime();
  if (player.GetMorphballTransitionState() == CPlayer::kMS_Unmorphed && deathTime > 0.f) {
    staticAlpha = CMath::Clamp(0.f, deathTime / 0.75f, 1.f);
  }
  const bool inTurret = player.IsInTurret();
#ifdef TARGET_PC
  // MP1's frame interpolation (HUD and 2D): draw the HUD lag/bob blended to the presented time;
  // the tick state is restored when the draw ends.
  struct HudLagScope {
    const CSamusHud* hud;
    ~HudLagScope() {
      if (hud != nullptr) {
        hud->PortPresentHudLag(false);
      }
    }
  } hudLagScope = {mSamusHud.get()};
  if (hudLagScope.hud != nullptr) {
    // The Echo and Dark visors' reticles follow the world camera, which keeps this tick's
    // rotation while mouse look is free.
    const CPlayerState::EPlayerVisor visor = mgr.GetPlayerState(mPlayerIndex)->GetActiveVisor(mgr);
    const bool reticleVisor = visor == CPlayerState::kPV_Echo || visor == CPlayerState::kPV_Dark;
    hudLagScope.hud->PortPresentHudLag(
        true, reticleVisor && CCameraManager::PortLookIsFree(mgr, mPlayerIndex));
  }
#endif
#ifdef TARGET_PC
  // PortVr: while a message box or a menu blurs the live world in the headset
  // (CPauseScreenBlur::PortVrLiveWorld), the visor and the HUD keep being drawn under the blur, as
  // the TV's frozen copy holds them, and the head-locked HUD dissolves out as the blur comes up
  // (and back in as it lifts) rather than staying blurred in front of the eyes.
  const bool vrLiveWorld = mPauseScreenBlur->PortVrLiveWorld();
  const bool vrHudUnderBlur = mPauseScreenBlur->PortVrHudUnderBlur();
  const float vrHudFade = vrLiveWorld ? 1.f - mPauseScreenBlur->GetBlurAmt() : 1.f;
#endif
#ifdef TARGET_PC
  const auto drawHelmet = [&] {
    // Port: MP2_NO_HELMET=1 / F1 > HUD draws the world without the helmet frame. The non-PC body is
    // repeated rather than wrapped, so the matching build's bytes for it do not change.
    if (!PortOverlay::HideHelmet() && !PortFreeCam::Active() && !PortThirdPerson::Active() && !(mPlayerIndex == 0 && PortVr::VrHideHelmet())) {
      CGraphics::SetDepthRange(1.f / 512.f, 1.f / 256.f);
      // PortVr: the helmet frame is drawn in its GUI camera's space: head-locked.
      const PortVr::VrHelmetDrawScope vrHelmet(mSamusHud->PortHelmetFrame());
      mSamusHud->DrawHelmet(mgr, 0.f);
    }
  };
  const bool vrScanHands = mPlayerIndex == 0 && PortVr::VrLateScanViewmodels(mgr);
  // PortVr: the scan visor's hands are drawn last, over a cleared depth. The full helmet view goes
  // round them, so it waits for them (under a menu's blur it stays with the rest of the picture).
  const bool vrHelmetLast = vrScanHands && !vrLiveWorld && mPauseScreenBlur->IsGameDraw() &&
                            mHelmetVisMode != 0 && notInCine && PortVr::VrHelmetFull();
#endif
  if (mPauseScreenBlur->IsGameDraw()) {
    if (mHelmetVisMode != 0 && notInCine) {
#ifdef TARGET_PC
      if (!vrHelmetLast) {
        drawHelmet();
      }
#else
      CGraphics::SetDepthRange(1.f / 512.f, 1.f / 256.f);
      mSamusHud->DrawHelmet(mgr, 0.f);
#endif
    }
#ifdef TARGET_PC
    if (!PortFreeCam::Active() && vrHudFade >= 1.f)
#endif
    if (mgr.GetPlayer(mPlayerIndex)->GetMorphballTransitionState() == CPlayer::kMS_Unmorphed) {
      mSamusHud->GetTargetingManager().Draw(mgr, true);
    }
#ifdef TARGET_PC
    // PortVr: the visor, the faceplate and the HUD are drawn in the GUI camera's own space, so the
    // headset keeps them in front of the head; the reticle above stays in the world (CSamusHud::Draw
    // routes its own reticle draw the same way). The scan window's and the visors' orthographic
    // draws are laid on a plane in front of the head spanning the same angles as the HUD camera's
    // view, at the depth of the HUD's body (its widgets sit about twenty units from the camera).
    AuroraSetStereoDrawRoute(AURORA_STEREO_ROUTE_HEAD_LOCKED);
    if (const CGuiFrame* vrHudFrame = mSamusHud->GetLoadedHudFrame()) {
      const CGuiCamera* vrHudCamera = vrHudFrame->GetFrameCamera();
      if (vrHudCamera != nullptr && vrHudCamera->GetDrawTanHalfWidth() > 0.f) {
        static const float kHudBodyDepth = 20.f;
        float hudOffsetX = 0.f;
        float hudOffsetY = 0.f;
        PortVr::VrHeadLockedOffsets(vrHudCamera->GetDrawTanHalfWidth(), vrHudCamera->GetDrawTanHalfHeight(),
                                    kHudBodyDepth, hudOffsetX, hudOffsetY);
        AuroraSetStereoHeadLockedPlane(vrHudCamera->GetDrawTanHalfWidth(),
                                       vrHudCamera->GetDrawTanHalfHeight(), kHudBodyDepth, hudOffsetX,
                                       hudOffsetY);
        PortVr::VrNoteHeadLockedPlane(vrHudCamera->GetDrawTanHalfWidth(),
                                      vrHudCamera->GetDrawTanHalfHeight(), kHudBodyDepth, hudOffsetX,
                                      hudOffsetY);
      }
    }
#endif
    CGraphics::SetDepthRange(1.f / 64.f, 1.f / 32.f);
    const CPlayer::EPlayerMorphBallState morphState =
        mgr.GetPlayer(mPlayerIndex)->GetMorphballTransitionState();
#ifdef TARGET_PC
    const bool drawVisor = !inTurret && notInCine &&
                           (mPrevState == kIGGS_InGame || mNextState == kIGGS_InGame ||
                            morphState == CPlayer::kMS_Morphed || vrHudUnderBlur);
#else
    const bool drawVisor = !inTurret && notInCine &&
                           (mPrevState == kIGGS_InGame || mNextState == kIGGS_InGame ||
                            morphState == CPlayer::kMS_Morphed);
#endif
    const bool targeting = morphState != CPlayer::kMS_Morphed;
    if (inTurret && !mTurretHud.null()) {
      mTurretHud->Draw();
      mSamusHud->DrawHudMemo();
    }
    if (drawVisor) {
      if (mgr.GetPlayer(mPlayerIndex)->GetCameraState() == CPlayer::kCS_FirstPerson) {
        mFaceplateDecoration.Draw(mgr);
      }
      mPlayerVisor->Draw(mgr, nullptr);
    }
#ifdef TARGET_PC
    // Port: no face on the visor glass behind her (third person).
    if (!PortThirdPerson::Active())
#endif
    if (!mSamusReflection.null()) {
      mSamusReflection->Draw(mgr);
    }
    if (drawVisor) {
      CGraphics::SetDepthRange(1.f / 512.f, 1.f / 256.f);
      if (staticAlpha > 0.f) {
        CCameraFilterPass::DrawFilter(CCameraFilterPass::kFT_Blend,
                                      CCameraFilterPass::kFS_RandomStatic,
                                      CColor::White().WithAlphaOf(staticAlpha), nullptr, 1.f);
      }
#ifdef TARGET_PC
      // Port: the free camera draws no HUD.
      if (!PortFreeCam::Active() && vrHudFade > 0.f) {
        mSamusHud->Draw(mgr, mVisorStaticAlpha * (1.f - staticAlpha) * vrHudFade, 1, true,
                        targeting && vrHudFade >= 1.f);
        mSamusHud->DrawHudMemo();
      }
#else
      mSamusHud->Draw(mgr, mVisorStaticAlpha * (1.f - staticAlpha), 1, true, targeting);
      mSamusHud->DrawHudMemo();
#endif
    }
#ifdef TARGET_PC
    AuroraSetStereoDrawRoute(AURORA_STEREO_ROUTE_WORLD);
    // PortVr: the wrist visor display, after the visor's own draws, in the world (tracked hand).
    if (mPlayerIndex == 0) {
      // The quick panel is drawn with the world hands, or after scan magnification.
    }
#endif
  }

  const bool preDrawBlur =
      (InGameGuiStates::IsGameplayState(mPrevState) &&
       InGameGuiStates::IsGameplayState(mNextState)) ||
      mPrevState == kIGGS_MapScreen || mNextState == kIGGS_MapScreen;
  if (preDrawBlur) {
    mPauseScreenBlur->Draw(mgr);
  }
  if (!mAutoMapper.null() && notInCine &&
      (!inTurret || mPrevState == kIGGS_MapScreen || mNextState == kIGGS_MapScreen) &&
      (mPauseScreenBlur->IsGameDraw() || mPrevState == kIGGS_MapScreen ||
       mNextState == kIGGS_MapScreen) && mgr.GetPendingDockArea() == kInvalidAreaId) {
#ifdef TARGET_PC
    // PortVr: the minimap is drawn in the HUD frame camera's space: head-locked, or on the morph
    // ball HUD's screen with it (CSamusHud::Draw), where it keeps its place in the ball's layout.
    if (PortVrMapInView()) {
      // The map screen in the headset: on the held screen (the 3D map comes later).
      AuroraSetStereoDrawRoute(AURORA_STEREO_ROUTE_ANCHORED_SCREEN);
    } else if (mSamusHud->PortVrBallHudShown()) {
      AuroraSetStereoDrawRoute(PortVr::VrFloatingHud() ? AURORA_STEREO_ROUTE_FLOATING_HUD
                                                       : AURORA_STEREO_ROUTE_ANCHORED_SCREEN);
    } else {
      AuroraSetStereoDrawRoute(AURORA_STEREO_ROUTE_HEAD_LOCKED);
    }
#endif
    const CPlayerState& playerState = *mgr.GetPlayerState(mPlayerIndex);
    float mapAlpha = 1.f;
    if (playerState.GetCurrentVisor() == CPlayerState::kPV_Scan) {
      mapAlpha = 0.f;
    } else if (playerState.GetTransitioningVisor() == CPlayerState::kPV_Scan) {
      mapAlpha = playerState.GetVisorTransitionFactor();
    }
    if (mSamusHud->GetLoadedHudFrame() != nullptr) {
      mSamusHud->GetLoadedHudFrame()->GetFrameCamera()->Draw(
          CGuiWidgetDrawParms(0.f, CVector3f::Zero()));
    }
    CGraphics::SetDepthRange(0.f, 1.f / 512.f);
    CGuiWidget* model = mSamusHud->GetAutomapperModel();
#ifdef TARGET_PC
    if (PortVrMapInView()) {
      // PortVr: the map screen in the headset is a 3D map held in front of the player
      // (AURORA_STEREO_ROUTE_ANCHORED_3D through the held screen's anchor): CAutoMapper::Draw
      // builds it with real depth in the anchor's space, and its frame and compass go on the
      // screen first. No depth mask and no depth test: the map draws back to front. It grows out
      // of the HUD's minimap and shrinks back into it, from where the minimap stands on the
      // head-locked HUD, turned to where the head has it less and less as it opens.
      float distance = 0.f;
      float halfHeight = 0.f;
      float clearance = 0.f;
      float nearPlane = 0.f;
      PortVr::VrMapHologram(distance, halfHeight, clearance, nearPlane);
      const CGraphics::CProjectionState vrProjection = CGraphics::GetProjectionState();
      const CTransform4f vrViewPoint = CGraphics::GetViewMatrix();
      AuroraSetStereoDrawRoute(PortVr::VrFloatingHud() ? AURORA_STEREO_ROUTE_FLOATING_HUD
                                                       : AURORA_STEREO_ROUTE_ANCHORED_SCREEN);
      mAutoMapper->PortVrDrawFrame(mVisorStaticAlpha * mapAlpha);
      AuroraSetStereoDrawRoute(AURORA_STEREO_ROUTE_ANCHORED_3D);
      float mapGrow = 1.f;
      if (!mAutoMapper->IsFullyOutOfMiniMapState()) {
        mapGrow = mAutoMapper->GetNextState() != CAutoMapper::kAMS_MiniMap
                      ? mAutoMapper->GetInterp()
                      : 1.f - mAutoMapper->GetInterp();
      }
      float hudScaleXY = 1.f;
      float hudScaleDepth = 1.f;
      PortVr::VrHeadLockedScales(hudScaleXY, hudScaleDepth);
      // The minimap's place in the HUD camera's space (no widescreen spread in the headset).
      CVector3f miniCamera(0.f, distance, 0.f);
      if (mSamusHud->GetLoadedHudFrame() != nullptr) {
        miniCamera = mSamusHud->GetLoadedHudFrame()->GetFrameCamera()->GetWorldTransform()
                         .GetQuickInverse() *
                     mMapCameraTransform.GetTranslation();
      }
      const float miniHalfHud = gpTweakAutoMapper->GetMapPlaneScale().GetY();
      const CVector3f miniStart(miniCamera.GetX() * hudScaleXY, miniCamera.GetY() * hudScaleDepth,
                                miniCamera.GetZ() * hudScaleXY);
      const float miniHalfHeight = miniHalfHud * hudScaleXY;
      const float miniFollow = 1.f - mapGrow;
      CAutoMapper::PortVrSetHologram(distance, halfHeight, clearance, miniStart, miniHalfHeight,
                                     mapGrow);
      // The placement takes GX camera axes: x right, y up, looking down -z.
      AuroraSetStereoPlacement3DFollowHead(1.f, 0.f, 0.f, 0.f, miniStart.GetX(), miniStart.GetZ(),
                                           -miniStart.GetY(), miniFollow);
      // The mono picture (the desktop mirror) through a plain perspective; each eye puts its own
      // frustum in its place.
      CGraphics::SetPerspective(55.f,
                                static_cast< float >(CGraphics::GetViewport().mWidth) /
                                    static_cast< float >(CGraphics::GetViewport().mHeight),
                                nearPlane, 100.f * distance);
      CGraphics::SetViewPointMatrix(CTransform4f::Identity());
      CGraphics::SetDepthRange(0.f, 1.f / 512.f);
      CGraphics::SetDepthWriteMode(false, kE_LEqual, false);
      mAutoMapper->Draw(mgr, CTransform4f::Identity(), mVisorStaticAlpha * mapAlpha);
      CAutoMapper::PortVrSetHologram(0.f, 0.f, 0.f, CVector3f::Zero(), 0.f, 1.f);
      AuroraSetStereoPlacement3D(1.f, 0.f, 0.f, 0.f);
      CGraphics::SetProjectionState(vrProjection);
      CGraphics::SetViewPointMatrix(vrViewPoint);
    } else {
    // Port: widescreen HUD. The minimap and its depth mask are drawn outside CGuiFrame; spread both
    // with one transform so the map stays inside its mask, beside the strut it sits by. The spread
    // fades out as the map grows into the map screen.
    CTransform4f mapSpread = CTransform4f::Identity();
    CGuiCamera* mapCamera = mSamusHud->GetLoadedHudFrame() != nullptr
                                ? mSamusHud->GetLoadedHudFrame()->GetFrameCamera()
                                : nullptr;
    // The map screen's window is spread with the screen (CAutoMapper's frame); the mask is widened
    // to match as the map grows into it, or the map is cut to the authored box (issue #23).
    CTransform4f maskWiden = CTransform4f::Identity();
    if (mapCamera != nullptr) {
      float mapT = 1.f;
      if (mAutoMapper->IsFullyInMiniMapState()) {
        mapT = 0.f;
      } else if (!mAutoMapper->IsFullyOutOfMiniMapState()) {
        mapT = mAutoMapper->GetNextState() != CAutoMapper::kAMS_MiniMap
                   ? mAutoMapper->GetInterp()
                   : 1.f - mAutoMapper->GetInterp();
      }
      if (!mAutoMapper->IsFullyOutOfMiniMapState()) {
        mapSpread =
            mapCamera->GetSpreadTransform(mMapCameraTransform.GetTranslation(), 1.f - mapT);
      }
      const float widen = 1.f + mapT * (mAutoMapper->PortMapScreenWindowWiden() - 1.f);
      if (widen != 1.f && mapCamera->IsPerspective()) {
        // Scaling view-space X scales screen X about the centre under a perspective projection.
        const CTransform4f& view = mapCamera->GetSpreadView();
        maskWiden = view *
                    CTransform4f(widen, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f) *
                    view.GetInverse();
      }
    }
    if (model != nullptr) {
      model->SetIsVisible(true);
      CTransform4f savedXf = CTransform4f::Identity();
      bool savedValid = false;
      if (model->PortSetWorldTransform(maskWiden * mapSpread * model->GetWorldTransform(), savedXf,
                                       savedValid)) {
        model->Draw(CGuiWidgetDrawParms(1.f, CVector3f::Zero()));
        model->PortRestoreWorldTransform(savedXf, savedValid);
      } else {
        model->Draw(CGuiWidgetDrawParms(1.f, CVector3f::Zero()));
      }
      // Port: the minimap's screen rect, for a tap or click that opens the map.
      if (mAutoMapper->IsFullyInMiniMapState()) {
        PortPublishMinimapRect(model, mapSpread * model->GetWorldTransform());
      }
    }
    CGraphics::SetDepthWriteMode(true, kE_GEqual, false);
    mAutoMapper->Draw(mgr,
                      mapSpread * CTransform4f::Translate(0.f, 0.02f, 0.f) * mMapCameraTransform,
                      mVisorStaticAlpha * mapAlpha);
    }
#else
    if (model != nullptr) {
      model->SetIsVisible(true);
      model->Draw(CGuiWidgetDrawParms(1.f, CVector3f::Zero()));
    }
    CGraphics::SetDepthWriteMode(true, kE_GEqual, false);
    mAutoMapper->Draw(mgr, CTransform4f::Translate(0.f, 0.02f, 0.f) * mMapCameraTransform,
                      mVisorStaticAlpha * mapAlpha);
#endif
    CGraphics::SetDepthWriteMode(true, kE_LEqual, true);
    if (model != nullptr) {
      model->SetIsVisible(false);
    }
#ifdef TARGET_PC
    AuroraSetStereoDrawRoute(AURORA_STEREO_ROUTE_WORLD);
#endif
  }
  if (!preDrawBlur) {
    mPauseScreenBlur->Draw(mgr);
  }
#ifdef TARGET_PC
  // PortVr: in the headset's immersive view the message box is laid on a 2D screen of the morph
  // ball HUD's size and distance, placed ahead of the head when the box opens and then held still
  // (AURORA_STEREO_ROUTE_ANCHORED_SCREEN, held by PortVrRefreshPausedScreens), or with
  // vr_floating_hud on the ball HUD's easing plane, over the live world the blur covers. Its depth
  // window is the nearest there is: the world, the HUD and the minimap were drawn this frame.
  const uint vrScreenRoute = PortVr::VrFloatingHud() ? AURORA_STEREO_ROUTE_FLOATING_HUD
                                                     : AURORA_STEREO_ROUTE_ANCHORED_SCREEN;
  const float vrDepthNear = CGraphics::GetDepthNear();
  const float vrDepthFar = CGraphics::GetDepthFar();
  if (vrLiveWorld && !mMessageScreen.null()) {
    AuroraSetStereoDrawRoute(vrScreenRoute);
    CGraphics::SetDepthRange(0.f, 0.f);
    mMessageScreen->Draw();
    CGraphics::SetDepthRange(vrDepthNear, vrDepthFar);
    AuroraSetStereoDrawRoute(AURORA_STEREO_ROUTE_WORLD);
  } else if (!mMessageScreen.null()) {
    mMessageScreen->Draw();
  }
  // Port: the armed cinematic skip's "Skip cutscene?" box, over a playing cutscene (port_skip_prompt.h).
  PortSkipPrompt::Draw();
  PortGameUi::Dev::Draw(); // the console's `gameui` test box (port_game_ui.h)
  if (vrLiveWorld && !mPauseScreen.null()) {
    // PortVr: the pause menu and logbook go on the same screen, over every eye's depth reset to the
    // far plane so their 3D models keep their own depth against the live world under the blur.
    PortVr::VrResetEyeDepth();
    AuroraSetStereoDrawRoute(vrScreenRoute);
    PortVr::VrSetPauseScreenRoute(vrScreenRoute);
    mPauseScreen->Draw();
    PortVr::VrSetPauseScreenRoute(0);
    AuroraSetStereoDrawRoute(AURORA_STEREO_ROUTE_WORLD);
  } else if (!mPauseScreen.null()) {
    mPauseScreen->Draw();
  }
#else
  if (!mMessageScreen.null()) {
    mMessageScreen->Draw();
  }
  if (!mPauseScreen.null()) {
    mPauseScreen->Draw();
  }
#endif

  if (deathTime > 0.f) {
    const float alpha = CMath::Clamp(0.f, deathTime / 2.5f, 1.f);
    CCameraFilterPass::DrawFilter(CCameraFilterPass::kFT_Blend, CCameraFilterPass::kFS_Fullscreen,
                                  CColor::White().WithAlphaOf(alpha), nullptr, 1.f);
    if (deathTime > 0.5f) {
      const float zT = 1.f - CMath::Clamp(0.f, (deathTime - 0.5f) / 0.5f, 1.f);
      const float xT = CMath::Clamp(0.f, (deathTime - 1.f) / 0.5f, 1.f);
      const float colorT = 1.f - CMath::Clamp(0.f, deathTime - 1.5f, 1.f);
      const CViewport& viewport = CGraphics::GetViewport();
      const int width = viewport.mWidth;
      const int height = viewport.mHeight;
      void* spareBuffer = CGraphics::GetDolphinSpareBuffer();
      GXSetTexCopySrc(viewport.mLeft, viewport.mTop, width, height);
      const int halfWidth = width / 2;
      const int halfHeight = height / 2;
      GXGetTexBufferSize(halfWidth, halfHeight, GX_TF_RGB565, false, 0);
      GXSetTexCopyDst(halfWidth, halfHeight, GX_TF_RGB565, true);
      GXCopyTex(spareBuffer, false);
      GXPixModeSync();
      CCameraFilterPass::DrawFilter(CCameraFilterPass::kFT_Blend, CCameraFilterPass::kFS_Fullscreen,
                                    CColor::Black(), nullptr, 1.f);
      CGraphics::LoadDolphinSpareTexture(halfWidth, halfHeight, GX_TF_RGB565, spareBuffer,
                                       GX_TEXMAP0);
      const float zFactor = zT * zT * zT * zT * zT;
      const float z = 0.5f * (zFactor * (height - 12.f) + 12.f);
      const float negZ = -z;
      const float x = 0.5f * ((1.f - xT) * (width - 12.f) + 12.f);
      const float negX = -x;
      CGraphics::SetTevOp(kTS_Stage0, CGraphics::kEnvModulate);
      CGraphics::SetTevOp(kTS_Stage1, CGraphics::kEnvPassthru);
      CGraphics::StreamBegin(kP_TriangleStrip);
      CGraphics::StreamColor(CColor::White().WithAlphaOf(colorT));
      CGraphics::StreamTexcoord(0.f, 0.f);
      CGraphics::StreamVertex(CVector3f(negX, 0.f, z));
      CGraphics::StreamTexcoord(0.f, 1.f);
      CGraphics::StreamVertex(CVector3f(negX, 0.f, negZ));
      CGraphics::StreamTexcoord(1.f, 0.f);
      CGraphics::StreamVertex(CVector3f(x, 0.f, z));
      CGraphics::StreamTexcoord(1.f, 1.f);
      CGraphics::StreamVertex(CVector3f(x, 0.f, negZ));
      CGraphics::StreamEnd();
      gpRender->SetBlendMode_ColorMultiply();
      mDeathDot.GetObject()->Load(GX_TEXMAP0, CTexture::kCM_Repeat);
      CGraphics::StreamBegin(kP_TriangleStrip);
      CGraphics::StreamColor(CColor::White().WithAlphaOf(colorT));
      CGraphics::StreamTexcoord(0.f, 0.f);
      CGraphics::StreamVertex(CVector3f(negX, 0.f, z));
      CGraphics::StreamTexcoord(0.f, 1.f);
      CGraphics::StreamVertex(CVector3f(negX, 0.f, negZ));
      CGraphics::StreamTexcoord(1.f, 0.f);
      CGraphics::StreamVertex(CVector3f(x, 0.f, z));
      CGraphics::StreamTexcoord(1.f, 1.f);
      CGraphics::StreamVertex(CVector3f(x, 0.f, negZ));
      CGraphics::StreamEnd();
    }
  }
  if (!mQuitScreen.null()) {
    CGraphics::SetDepthRange(1.f / 512.f, 0.f);
#ifdef TARGET_PC
    // PortVr: the quit prompt goes on the held screen with the menu it came from.
    if (vrLiveWorld) {
      AuroraSetStereoDrawRoute(vrScreenRoute);
    }
    mQuitScreen->Draw();
    if (vrLiveWorld) {
      AuroraSetStereoDrawRoute(AURORA_STEREO_ROUTE_WORLD);
    }
#else
    mQuitScreen->Draw();
#endif
  }
#ifdef TARGET_PC
  if (vrScanHands) {
    AuroraSetStereoDrawRoute(AURORA_STEREO_ROUTE_WORLD);
    PortVr::VrResetEyeDepth();
    PortVr::VrWristVisorDraw(mgr);
    mgr.GetPlayer(0)->GetPlayerGun()->PortRenderScanOverlay(mgr);
    if (vrHelmetLast) {
      drawHelmet();
    }
  }
#endif

}

void CInGameGuiManager::Update(const CStateManager& mgr, float dt, CRandom16& random,
                               CArchitectureQueue& queue, bool cameraActive) {
  const bool pendingDock = mgr.GetPendingDockArea() != kInvalidAreaId;
  EnsureStates(mgr);
#ifdef TARGET_PC
  if (mPlayerIndex == 0) {
    // PortVr: the map, pause, logbook, save, message and quit screens take the VR controllers'
    // plain GameCube layout, where A confirms (in the gameplay one A is the weapon trigger).
    PortVr::VrNoteInGameMenu(InGameGuiStates::IsPausedState(mPrevState) ||
                             InGameGuiStates::IsPausedState(mNextState) || !mQuitScreen.null());
  }
#endif
  if (!mQuitScreen.null()) {
    const EQuitAction action = mQuitScreen->Update(dt, const_cast< CStateManager& >(mgr));
    if (action == kQA_Yes) {
      queue.Push(MakeMsg::CreateQuitGameplay(kAMT_Game));
    } else if (action == kQA_No) {
      mQuitScreen = nullptr;
    }
    return;
  }

  mSamusHud->GetTargetingManager().Touch();
  if (cameraActive) {
    const float visorStaticAlpha = mgr.GetPlayer(mPlayerIndex)->GetVisorStaticAlpha();
    if (visorStaticAlpha != mVisorStaticAlpha) {
      if (CCameraManager::CastGameCameratoFirstPersonCamera(
              mgr.GetCameraManager(mPlayerIndex)->GetCurrentCamera(mgr, true))) {
        if (CMath::AbsF(visorStaticAlpha - mVisorStaticAlpha) < 0.5f) {
          if (mVisorStaticAlpha == 0.f) {
            CSfxManager::SfxStart(SFXui_x_hudon_00_oneshot, 127, 64, CSfxManager::kAllAreas, false,
                                  false, CSfxManager::kMedPriority);
          } else if (mVisorStaticAlpha == 1.f) {
            CSfxManager::SfxStart(SFXui_x_hudoff_00_oneshot, 127, 64, CSfxManager::kAllAreas, false,
                                  false, CSfxManager::kMedPriority);
          }
        }
      }
    }
    mVisorStaticAlpha = visorStaticAlpha;
  }

  const bool inTurret = mgr.GetPlayer(mPlayerIndex)->GetTurretState() != CPlayer::kTS_None;
  if (inTurret && mTurretHud.null()) {
    mTurretHud = rs_new CTurretHud(mgr, mPlayerIndex);
  } else if (!inTurret && !mTurretHud.null()) {
    mTurretHud = nullptr;
  }
  if (inTurret && !mTurretHud.null()) {
    mTurretHud->Update(dt, mgr);
    mSamusHud->UpdateHudMemo(dt, mgr);
  }
  if (cameraActive) {
    mFaceplateDecoration.Update(mgr);
  }

  if (mIsSinglePlayer) {
    if (!CCameraManager::CastGameCameratoFirstPersonCamera(
            mgr.GetCameraManager(mPlayerIndex)->GetCurrentCamera(mgr, true))) {
      mSamusReflection = nullptr;
    } else if (mSamusReflection.null()) {
      mSamusReflection = rs_new CSamusFaceReflection(mgr, mPlayerIndex);
    }
  }
  if (!mSamusReflection.null() && cameraActive && !pendingDock) {
    mSamusReflection->Update(dt, mgr, random);
  }
  if (cameraActive) {
    mPlayerVisor->Update(dt, mgr);
  }
  if (cameraActive || mSamusHud->GetHudCamera() == nullptr) {
    if (mPlayerAlive) {
      mSamusHud->Update(dt, mgr, 1, true, true);
    }
    if (mgr.IsMultiplayer()) {
      mSamusHud->UpdateHudFrame(dt, mgr);
    }
  }
  if (!pendingDock) {
    UpdateAutoMapper(mgr, dt);
  }

  CPlayer& player = *const_cast< CPlayer* >(mgr.GetPlayer(mPlayerIndex));
  mPlayerAlive = player.GetPlayerState()->IsPlayerAlive();
  if (mgr.GetCameraManager(mPlayerIndex)->IsInCinematicCamera()) {
    player.SetViewportScaleX(1.f);
    player.SetViewportScaleY(1.f);
  } else {
    const float scaleX = rstl::min_val(mSamusHud->GetDesiredViewportScaleX(),
                                     mPlayerVisor->GetDesiredViewportScaleX(mgr));
    const float scaleY = rstl::min_val(mSamusHud->GetDesiredViewportScaleY(),
                                     mPlayerVisor->GetDesiredViewportScaleY(mgr));
    player.SetViewportScaleX(scaleX);
    player.SetViewportScaleY(scaleY);
  }
#ifdef TARGET_PC
  if (mPlayerIndex == 0) {
    if (PortVr::VrRemoveCinematicBars()) {
      // PortVr: a shrunken viewport squeezes the world into a band of each eye.
      player.SetViewportScaleX(1.f);
      player.SetViewportScaleY(1.f);
    }
  }
#endif
  mPauseScreenBlur->Update(dt, mgr, mDumpedTextures.empty());

  if (mPrevState == kIGGS_PauseSaveGame && mNextState == kIGGS_PauseSaveGame) {
    if (!mgr.HasSaveGameScreen()) {
      BeginStateTransition(kIGGS_InGame, mgr);
    }
  } else if (!mMessageScreen.null()) {
    if (!mMessageScreen->Update(dt, mPauseScreenBlur->GetBlurAmt())) {
      BeginStateTransition(kIGGS_InGame, mgr);
    }
  }
  if (!mPauseScreen.null()) {
    mPauseScreen->Update(dt, mgr, queue);
    if (mPauseScreen->IsDone() && mNextState != kIGGS_InGame) {
      BeginStateTransition(kIGGS_InGame, mgr);
    }
  }
  if (mPrevState != mNextState) {
    if (InGameGuiStates::IsGameplayState(mNextState)) {
      TryReloadAreaTextures();
    }
    if (IsTransitionReady()) {
      TryCompleteStateTransition();
    }
  }
#ifdef TARGET_PC
  if (mPlayerIndex == 0) {
    // PortVr: a message box or the save prompt, and the pause menu, the logbook and the map, noted
    // after this tick's state changes so the frame drawn next is published with them
    // (PortVrHost::PublishGameMode). Shown in the immersive view, the world keeps being drawn under
    // the pause blur; brought into view after the area textures were dumped, they come back first.
    PortVr::VrNoteMessageBox((mPrevState == kIGGS_PauseHUDMessage || mNextState == kIGGS_PauseHUDMessage) ||
                                 (mPrevState == kIGGS_PauseSaveGame || mNextState == kIGGS_PauseSaveGame),
                             mgr.GetCameraManager(0)->IsInCinematicCamera());
    PortVr::VrNoteGameMenu((mPrevState == kIGGS_MapScreen || mNextState == kIGGS_MapScreen) ||
                           (mPrevState == kIGGS_PauseGame || mNextState == kIGGS_PauseGame) ||
                           (mPrevState == kIGGS_PauseLogBook || mNextState == kIGGS_PauseLogBook));
    if ((PortVr::VrMessageBoxInView() || PortVr::VrGameMenuInView()) && !mDumpedTextures.empty()) {
      TryReloadAreaTextures();
    }
    PortVrHost::NoteAreaTexturesDumped(!mDumpedTextures.empty());
    PortVrRefreshPausedScreens();
  }
#endif
}

#ifdef TARGET_PC
void CInGameGuiManager::PortVrRefreshPausedScreens() {
  if (mPauseScreenBlur.null()) {
    return;
  }
  mPauseScreenBlur->PortVrSetLiveWorld(
      (PortVr::VrMessageBoxInView() || PortVr::VrGameMenuInView()) && mDumpedTextures.empty());
  // The held screen (AURORA_STEREO_ROUTE_ANCHORED_SCREEN), unless it floats (vr_floating_hud):
  // placed where the head faces when a box or the morph ball's HUD comes into view, and held while
  // either stays (read at the next frame's begin). The map is held even with vr_floating_hud. The
  // "Skip cutscene?" question stands on it too.
  const bool ballHud = mSamusHud.get() != nullptr && mSamusHud->PortVrBallHudShown();
  aurora_set_stereo_screen_anchor(PortVrMapInView() ||
                                  (!PortVr::VrFloatingHud() &&
                                   (mPauseScreenBlur->PortVrLiveWorld() || ballHud ||
                                    PortSkipPrompt::Shown())));
}

bool CInGameGuiManager::PortVrMapInView() const {
  return !mAutoMapper.null() && PortVr::VrGameMenuInView() && mDumpedTextures.empty() &&
         (mPrevState == kIGGS_MapScreen || mNextState == kIGGS_MapScreen) && !mAutoMapper->IsFullyInMiniMapState();
}

bool CInGameGuiManager::PortVrLiveWorld() const {
  return !mPauseScreenBlur.null() && mPauseScreenBlur->PortVrLiveWorld();
}
#endif
void CInGameGuiManager::ProcessControllerInput(const CStateManager& mgr,
                                               const CFinalInput& input,
                                               CArchitectureQueue& queue) {
  if (!mQuitScreen.null()) {
    mQuitScreen->ProcessUserInput(input);
  } else if (IsInPausedState()) {
    if (mPrevState >= kIGGS_MapScreen && mPrevState <= kIGGS_QuitGame &&
        mNextState >= kIGGS_MapScreen && mNextState <= kIGGS_QuitGame) {
      if (mPrevState == kIGGS_MapScreen) {
        if (mAutoMapper->IsInMapperState(CAutoMapper::kAMS_MapScreen) ||
            mAutoMapper->IsInMapperState(CAutoMapper::kAMS_MapScreenUniverse)) {
          mAutoMapper->ProcessControllerInput(input, const_cast< CStateManager& >(mgr));
          if (mAutoMapper->CanLeaveMapScreen(mgr)) {
            BeginStateTransition(kIGGS_InGame, mgr);
          }
        }
      } else if (mPrevState == kIGGS_PauseSaveGame) {
      } else if (mPrevState == kIGGS_PauseHUDMessage) {
        mMessageScreen->ProcessControllerInput(input);
      } else if (!mPauseScreen.null()) {
        mPauseScreen->ProcessControllerInput(input);
      }
    }
  } else {
    mSamusHud->ProcessControllerInput(input);
  }
}

void CInGameGuiManager::UpdateAutoMapper(const CStateManager& mgr, float dt) {
  if (mAutoMapper.null() || gpMain->IsMaxSpeed()) {
    return;
  }
  mAutoMapper->Update(dt, const_cast< CStateManager& >(mgr));
  CGuiWidget* root = mSamusHud->GetAutomapperRoot();
  if (root != nullptr) {
    const CTransform4f xf = root->GetParent()->GetWorldTransform() * root->GetIdleXform();
    mAutoMapperRotation = CQuaternion::FromMatrix(xf);
    mAutoMapperOffset = xf.GetTranslation();
  }

  CGuiCamera* camera = mSamusHud->GetHudCamera();
  if (camera == nullptr) {
    return;
  }
  const CTransform4f& cameraXf = camera->GetWorldTransform();
  mCameraRotation = CQuaternion::FromMatrix(cameraXf);
  mCameraOffset = cameraXf.GetTranslation() + skMapScreenCameraOffset * cameraXf.GetForward() +
                  gpTweakAutoMapper->GetCamVerticalOffset() * cameraXf.GetUp();

  const float frameLength =
      CMath::SlowTangentR(0.5f * CMath::Deg2Rad(camera->GetParms().mPerspective.mFov)) / 0.7f;
  const float scaleX = frameLength * gpTweakAutoMapper->GetMapScreenClipWindowScaleX();
  const float scaleZ = frameLength * gpTweakAutoMapper->GetMapScreenClipWindowScaleY();
  if (mAutoMapper->IsFullyOutOfMiniMapState()) {
    if (mSamusHud->GetAutomapperModel() != nullptr) {
      mSamusHud->GetAutomapperModel()->SetO2WTransform(
          CTransform4f(mCameraRotation.BuildTransform(), mCameraOffset) *
          CTransform4f::Scale(scaleX, 1.f, scaleZ));
    }
    mMapCameraTransform = CTransform4f(mCameraRotation.BuildTransform(), mCameraOffset) *
                          CTransform4f::Scale(frameLength, 1.f, frameLength);
  } else if (mAutoMapper->IsFullyInMiniMapState()) {
    if (mSamusHud->GetAutomapperModel() != nullptr) {
      mSamusHud->GetAutomapperModel()->SetO2WTransform(
          CTransform4f(mAutoMapperRotation.BuildTransform(), mAutoMapperOffset));
      mMapCameraTransform = mSamusHud->GetAutomapperModel()->GetWorldTransform();
    }
  } else {
    const float t = mAutoMapper->GetNextState() != CAutoMapper::kAMS_MiniMap
                        ? mAutoMapper->GetInterp()
                        : 1.f - mAutoMapper->GetInterp();
    const CQuaternion rotation = CQuaternion::Slerp(mAutoMapperRotation, mCameraRotation, t);
    const CVector3f offset = CVector3f::Lerp(mAutoMapperOffset, mCameraOffset, t);
    const float st = t * (frameLength - 1.f) + 1.f;
    mMapCameraTransform =
        CTransform4f(rotation.BuildTransform(), offset) * CTransform4f::Scale(st, 1.f, st);
    if (mSamusHud->GetAutomapperModel() != nullptr) {
      mSamusHud->GetAutomapperModel()->SetO2WTransform(
          CTransform4f(rotation.BuildTransform(), offset) *
          CTransform4f::Scale(t * (scaleX - 1.f) + 1.f, 1.f, t * (scaleZ - 1.f) + 1.f));
    }
  }
}

CInGameGuiManager::TPauseScreenDGRPs CInGameGuiManager::LockPauseScreenDependencies() {
  static const char* const names[] = {"PauseScreenDontDump_DGRP", "PauseScreenDontDump_NoARAM_DGRP",
                                      "PauseScreenTokens_DGRP"};
  TPauseScreenDGRPs result;
  for (int i = 0; i < 3; ++i) {
    TToken< CDependencyGroup > token = gpSimplePool->GetObj(names[i]);
    token.Lock();
    result.push_back(token);
  }
  return result;
}

bool CInGameGuiManager::IsTransitionReady() const {
  if (!mPauseScreenBlur->IsNotTransitioning()) {
    return false;
  }
  if (const CAutoMapper* autoMapper = mAutoMapper.get()) {
    return autoMapper->GetCurrentState() == autoMapper->GetNextState();
  }
  return true;
}

void CInGameGuiManager::TryCompleteStateTransition() {
  if (mNextState != kIGGS_PauseGame && mNextState != kIGGS_PauseLogBook) {
    mPauseScreen = nullptr;
  }
  if (InGameGuiStates::IsGameplayState(mNextState)) {
    mMessageScreen = nullptr;
    if (!TryReloadAreaTextures()) {
      return;
    }
    CModel::EnableTextureTimeout();
  }
  mPrevState = mNextState;
}

void CInGameGuiManager::BeginStateTransition(EInGameGuiState state, const CStateManager& mgr) {
  if (mNextState == state) {
    return;
  }
  mPrevState = mNextState;
  mNextState = state;

  if (state == kIGGS_InGame) {
    CSfxManager::SetChannel(CSfxManager::kSC_Game);
  } else if (state == kIGGS_PauseHUDMessage) {
    mMessageScreen = rs_new CMessageScreen(mPauseGameHudMessage, mPauseGameHudTime);
  } else if (state != kIGGS_PauseSaveGame && InGameGuiStates::IsGameplayState(mPrevState)) {
    mDeferTransition = true;
  }

  mPauseScreenBlur->OnNewInGameGuiState(state, mgr, *this);
  if (!mDeferTransition) {
    DoStateTransition(mgr);
  }
  if (state == kIGGS_InGame && !mAutoMapper.null()) {
    mAutoMapper->UnmuteAllLoopedSounds();
  }
}

void CInGameGuiManager::DoStateTransition(const CStateManager& mgr) {
  if (!mAutoMapper.null()) {
    mAutoMapper->OnNewInGameGuiState(mNextState, const_cast< CStateManager& >(mgr));
  }
  if ((mNextState == kIGGS_PauseGame || mNextState == kIGGS_PauseLogBook) &&
      mPauseScreen.null()) {
    mPauseScreen = rs_new CPauseScreen();
  }
  const bool paused = InGameGuiStates::IsPausedState(mNextState);
  for (rstl::vector< CToken >::iterator it = mPauseResources.begin();
       it != mPauseResources.end(); ++it) {
    if (paused) {
      it->Lock();
    } else {
      it->Unlock();
    }
  }
}

void CInGameGuiManager::InitializeDumpableARAMTextures() {
  if (!mIsSinglePlayer) {
    return;
  }

  int count = 0;
  for (AUTO(it, mInGameGuiDGRPs.begin()); it != mInGameGuiDGRPs.end(); ++it) {
    count += (*it)->GetCountForResType('TXTR');
  }
  mInGameTextureIds.reserve(count);

  for (AUTO(it, mInGameGuiDGRPs.begin()); it != mInGameGuiDGRPs.end(); ++it) {
    const rstl::vector< SObjectTag >& tags = (*it)->GetObjectTagVector();
    for (AUTO(tag, tags.begin()); tag != tags.end(); ++tag) {
      if (tag->GetType() == 'TXTR' &&
          rstl::find(mInGameTextureIds.begin(), mInGameTextureIds.end(), tag->GetId()) ==
              mInGameTextureIds.end()) {
        mInGameTextureIds.push_back(tag->GetId());
      }
    }
  }
  mInGameGuiDGRPs = rstl::vector< TToken< CDependencyGroup > >();

  const rstl::vector< SObjectTag >& tags = mPauseScreenDGRPs[2]->GetObjectTagVector();
  mPauseResources.reserve(tags.size());
  for (AUTO(it, tags.begin()); it != tags.end(); ++it) {
    mPauseResources.push_back(gpSimplePool->GetObj(*it));
  }
}

void CInGameGuiManager::PauseGame(const CStateManager& mgr, EInGameGuiState state) {
  if (state == kIGGS_QuitGame) {
    mQuitScreen = rs_new CInGameQuitScreen(mgr.GetViewportLayoutIndex());
    return;
  }
  gpController->SetMotorState(kIOP_Player1, kMS_Stop);
  CSfxManager::SetChannel(CSfxManager::kSC_PauseScreen);
  if (state != kIGGS_PauseHUDMessage) {
    CStreamAudioManager::StopSfx();
  }
  BeginStateTransition(state, mgr);
}

void CInGameGuiManager::ShowPauseGameHudMessage(const CStateManager& mgr, CAssetId message,
                                                float time) {
  mPauseGameHudMessage = message;
  mPauseGameHudTime = time;
  PauseGame(mgr, kIGGS_PauseHUDMessage);
}

bool CInGameGuiManager::IsInPausedState() const {
  if (!mQuitScreen.null()) {
    return true;
  }
  bool gameplay = false;
  if (InGameGuiStates::IsGameplayState(mPrevState) &&
      InGameGuiStates::IsGameplayState(mNextState)) {
    gameplay = true;
  }
  return !gameplay;
}

void CInGameGuiManager::EnsureStates(const CStateManager& mgr) {
#ifdef TARGET_PC
  // PortVr: the pause menu, logbook or map shown in the headset's view keeps the world drawn under
  // the blur, so its area textures stay (the PC has the memory the GameCube freed here) and the
  // screen is made at once.
  if (mDeferTransition && mPauseScreenBlur->PortVrLiveWorld()) {
    mDeferTransition = false;
    DoStateTransition(mgr);
    return;
  }
#endif
  if (mDeferTransition && !mPauseScreenBlur->IsGameDraw()) {
    DestroyAreaTextures(mgr);
    mDeferTransition = false;
    DoStateTransition(mgr);
  }
}

bool CInGameGuiManager::IsTextureInPauseScreen(CAssetId id) const {
  TPauseScreenDGRPs::const_iterator groupIt = mPauseScreenDGRPs.begin();
  for (int i = 0; i < 3; ++i, ++groupIt) {
    TToken< CDependencyGroup > group = *groupIt;
    const rstl::vector< SObjectTag >& tags = group->GetObjectTagVector();
    for (rstl::vector< SObjectTag >::const_iterator it = tags.begin(); it != tags.end(); ++it) {
      if (it->id == id) {
        return true;
      }
    }
  }
  return false;
}

void CInGameGuiManager::DestroyAreaTextures(const CStateManager& mgr) {
#ifdef TARGET_PC
  // Entering the map or pause screen frees area texture bitmaps right away (UnloadBitmapData drops
  // the MRAM buffer), and the first loop below does so before the StallAndFlushAllAllocations that
  // retail relies on. Aurora resolves textures on its own FIFO thread, which may still be working
  // through the last game frame's draws that sample them, so drain it first: otherwise it hashes
  // freed texture bytes (a phone SIGSEGV in aurora::gx::texture::resolve_static_texture).
  GXDrawDone();
#endif
  rstl::vector< SDumpableTextureInfo > candidates;
  rstl::vector< SDumpableTextureInfo > fallbackCandidates;
  candidates.reserve(64);
  fallbackCandidates.reserve(64);
  const CWorld& world = *mgr.GetWorld();
  const CGameArea& currentArea = *world.GetArea(world.GetCurrentAreaId());
  for (int i = -1; i < currentArea.GetNumAttachedAreas(); ++i) {
    if (candidates.size() == candidates.capacity()) {
      break;
    }
    const TAreaId areaId = i == -1 ? currentArea.GetId() : currentArea.GetAttachedAreaId(i);
    if (!world.GetArea(areaId)->IsLoaded()) {
      continue;
    }
    const CGameArea& area = *world.GetArea(areaId);
    for (int j = 0; j < area.GetTokenCount(); ++j) {
      const rstl::pair< CAssetId, uint >& asset = area.GetAssetID(j);
      if (IsTextureInPauseScreen(asset.first)) {
        continue;
      }
      if (candidates.size() == candidates.capacity() &&
          fallbackCandidates.size() == fallbackCandidates.capacity()) {
        break;
      }
      if (asset.second == 'TXTR') {
        TToken< CTexture > token = gpSimplePool->GetObj(SObjectTag(asset.second, asset.first));
        if (token.IsLoaded()) {
          CTexture& texture = **token;
          if (texture.GetTexelFormat() != kTF_C4) {
            if (texture.GetNumberOfMipMaps() < 2 && texture.GetBitmapDataStatus() == 0) {
              if (candidates.size() != candidates.capacity()) {
                candidates.push_back_unsafe(
                    SDumpableTextureInfo(texture.GetMemoryAllocated(), asset.first, token));
              }
            } else if (fallbackCandidates.size() != fallbackCandidates.capacity()) {
              fallbackCandidates.push_back_unsafe(
                  SDumpableTextureInfo(texture.GetMemoryAllocated(), asset.first, token));
            }
          }
        }
      }
    }
  }

  int memoryFreed = 0;
  for (rstl::vector< CAssetId >::iterator it = mInGameTextureIds.begin();
       it != mInGameTextureIds.end(); ++it) {
    CAssetId id = *it;
    if (!IsTextureInPauseScreen(id)) {
      TToken< CTexture > token = gpSimplePool->GetObj(SObjectTag('TXTR', id));
      if (token.IsLoaded()) {
        if (memoryFreed >= 0x180000) {
          break;
        }
        CTexture& texture = **token;
        if (texture.GetTexelFormat() != kTF_C4 && texture.GetBitmapDataStatus() == 0) {
          const int size = texture.GetMemoryAllocated();
          mDumpedTextures.push_back(TDumpedTexture(skInGameTextureReloadPriority, token));
          texture.UnloadBitmapData(id);
          memoryFreed += size;
        }
      }
    }
  }

  rstl::sort(candidates.begin(), candidates.end(), CTextureScoreGreaterThan());
  CFrameDelayedKiller::StallAndFlushAllAllocations();
  CTexture::sCurrentFrameCount = INT_MAX;
  CResLoader& loader = gpResourceFactory->GetResLoader();
  rstl::vector< SDumpableTextureInfo >* groups[] = {&candidates, &fallbackCandidates};
  for (uint i = 0; i < 2; ++i) {
    rstl::vector< SDumpableTextureInfo >& group = *groups[i];
    for (rstl::vector< SDumpableTextureInfo >::iterator it = group.begin();
         it != group.end() && memoryFreed < 0x180000; ++it) {
      TToken< CTexture >& token = it->mToken;
      CTexture& texture = **token;
      bool transferred = false;
      if (!texture.GetNoSwap()) {
        texture.LoadToARAM();
        if (texture.IsARAMTransferInProgress()) {
          while (texture.IsARAMTransferInProgress()) {
            CARAMToken::UpdateAllDMAs();
          }
          transferred = true;
        }
      }
      if (!transferred) {
        texture.UnloadBitmapData(it->mId);
        mDumpedTextures.push_back(
            TDumpedTexture(loader.GetResourceOffset(SObjectTag('TXTR', it->mId)), token));
      }
      memoryFreed += texture.GetMemoryAllocated();
    }
  }

  CTexture::sCurrentFrameCount = 0;
  mDumpedTextures.sort(
      rstl::pair_sorter_finder< TDumpedTexture, rstl::less< uint > >(rstl::less< uint >()));
  CModel::DisableTextureTimeout();
}

bool CInGameGuiManager::TryReloadAreaTextures() {
  bool complete = true;
  rstl::list< TDumpedTexture >::iterator it = mDumpedTextures.begin();
  while (it != mDumpedTextures.end()) {
    if (it->second->TryReloadBitmapData(*gpResourceFactory)) {
      it = mDumpedTextures.erase(it);
    } else {
      complete = false;
      ++it;
    }
  }
  return complete;
}

void CInGameGuiManager::StopSounds(const CStateManager& mgr) {
  mQuitScreen = nullptr;
  if (!mSamusHud.null()) {
    mSamusHud->StopSounds(mgr);
  }
}

#ifdef TARGET_PC
void CInGameGuiManager::PortReloadPauseModels() {
  if (mPauseScreen.get() != nullptr) {
    mPauseScreen->PortReloadScanModels();
  }
}
#endif
