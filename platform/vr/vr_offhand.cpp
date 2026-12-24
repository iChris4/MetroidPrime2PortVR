// SPDX-License-Identifier: GPL-3.0-or-later
// Controller-to-finger poses reuse PrimoidVR's SamusHand by Nishirasu (RCPrevidi).
// Body placement, collar following and bend-plane alignment adapt PrimoidVR's
// VrPlaceBody/VrCollarFollow/VrArmIk by Nishirasu (RCPrevidi).
// Native grapple-arm retargeting is separate from gameplay animation/state.
#include "vr/vr_offhand.h"
#include "port_log.h"
#include "port_overlay.h"
#include "port_samus_hand.h"
#include "vr/openxr_controller_snapshot.h"
#include "vr/openxr_integration.h"
#include "vr/vr_arm_draw.h"
#include "vr/vr_arm_ik.h"
#include "vr/vr_cannon_grip.h"
#include "vr/vr_controller_layout.h"
#include "vr/vr_pad.h"
#include "vr/vr_model_mirror.h"
#include "vr/vr_offhand_trace.h"
#include "vr/vr_settings.h"
#include "vr/vr_view.h"
#ifdef MP_ENABLE_SMOKE_DRIVER
#include "port_env.h"
#endif
#include "Kyoto/Animation/CCharLayoutInfo.hpp"
#include "Kyoto/Animation/CSkinRules.hpp"
#include "Kyoto/Graphics/CModel.hpp"
#include "Kyoto/Animation/CPoseAsTransforms_Linear.hpp"
#include "Kyoto/CSimplePool.hpp"
#include "Kyoto/Graphics/CGraphics.hpp"
#include "Kyoto/Graphics/CModelFlags.hpp"
#include "Kyoto/Graphics/CCubeModel.hpp"
#include "Kyoto/Math/CRelAngle.hpp"
#include "MetroidPrime/CAnimData.hpp"
#include "MetroidPrime/CAnimRes.hpp"
#include "MetroidPrime/CAnimPlaybackParms.hpp"
#include "MetroidPrime/Player/CPlayerGun.hpp"
#include "Kyoto/Animation/CPASAnimParmData.hpp"
#include "Kyoto/Animation/CPASDatabase.hpp"
#include "Kyoto/CRandom16.hpp"
#include "MetroidPrime/CModelData.hpp"
#include "MetroidPrime/CStateManager.hpp"
#include "MetroidPrime/CCameraManager.hpp"
#include "MetroidPrime/Factories/CCharacterFactory.hpp"
#include "MetroidPrime/Factories/CCharacterFactoryBuilder.hpp"
#include "MetroidPrime/Player/CPlayer.hpp"
#include "MetroidPrime/Player/CPlayerState.hpp"
#include "MetroidPrime/Player/GunResNames.hpp"
#include "MetroidPrime/Tweaks/CTweakPlayerGun.hpp"
#include "MetroidPrime/Weapons/WeaponCommon.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <dolphin/gx.h>
#include <string>

namespace PortVr {
// Uniformly shrink the original 2x first-person mesh to 85 percent. Use the
// same scale for rendering, IK lengths, root placement and diagnostics.
constexpr float kBaseOffhandModelScale = 2.f * .85f;
// The native first-person upper arm measures ~37.4 cm at normal world scale.
// Fit that hidden segment to ~31.8 cm without shrinking the hand or forearm.
constexpr float kUpperArmLengthScale = .85f;
// Put away with the cannon, the arm dissolves from the elbow to the fingertips. How far those are past
// the last bones, in lengths of the elbow's own dissolve (45% of the forearm).
constexpr float kPastLastBone = .3f;
constexpr float kGunDrawTime = .45f; // seconds, CPlayerGunBase::DrawGun's
struct OffhandArm::Impl {
  std::unique_ptr< CModelData > model;
  std::unique_ptr<CModelData> supportModel;
  std::unique_ptr<CPoseAsTransforms_Linear> presentedCache, visibleCache;
  int supportBeam=-1;
  CannonGrip cannonGrip;
  float supportBlend=0.f;
  enum class SupportHold { Vanilla, Underhand, Overhand };
  SupportHold supportHold=SupportHold::Vanilla;
  float supportAlong=.45f;
  float armLengthScale=1.f;
  float sizeSetting=1.f;
  float forearmTwist=0.f;
  int suit = -1;
  bool visible = false;
  float putAway = 0.f; // 0 as ever, 1 gone
  bool mirrored = false;
  float squeeze = 0.f, trigger = 0.f, thumb = 0.f;
  CTransform4f transform = CTransform4f::Identity();
  CTransform4f simulationView = CTransform4f::Identity();
  CVector3f headInView = CVector3f::Zero();
  unsigned lastPlacementLogTick = 0;
  struct PresentedBone {
    CTransform4f previous=CTransform4f::Identity(),current=CTransform4f::Identity();
    bool present=false;
  };
  std::array<PresentedBone,100> presentedBones;
  unsigned poseGeneration=0;
  bool poseHistoryValid=false;
  float previousArmLengthScale=1.f;
  ArmIK::ShoulderChain shoulderChain;
  ArmIK::AnatomicalBend anatomicalBend;
  ArmIK::Heading shoulderHeading;
  ArmIK::ShoulderContinuity shoulderContinuity;
  ArmIK::HandTurnCue handTurnCue;
  ArmIK::BodyReference bodyReference;
  OffhandTrace trace;
  CSegId shoulderBone = CSegId::Invalid(), elbowBone = CSegId::Invalid(),
         wristBone = CSegId::Invalid();
  uint64_t traceGeneration = 0;
};
OffhandArm::OffhandArm() : state(std::make_unique< Impl >()) {}
OffhandArm::~OffhandArm() { VrNoteCannonSupport(false); }
namespace {
bool TestHand() {
#ifdef MP_ENABLE_SMOKE_DRIVER
  return port::EnvFlag("MP_SMOKE_OFFHAND");
#else
  return false;
#endif
}
} // namespace
bool OffhandArm::Visible() const {
  return state->visible && (VrImmersive() || TestHand()) && GetVrSettings().offhand_arm;
}
bool OffhandArm::IndexTip(CVector3f& world) const {
  const float modelScale=kBaseOffhandModelScale*state->sizeSetting;
  if (!Visible() || !state->model) return false;
  const auto& data = *state->model->AnimationData();
  const auto& layout = *data.GetCharLayoutInfo();
  const auto distal = layout.GetSegIdFromString(rstl::string_l("L_index_3"));
  const auto middle = layout.GetSegIdFromString(rstl::string_l("L_index_2"));
  const auto& pose = data.Pose();
  if (!layout.ContainsSegment(distal) || !layout.ContainsSegment(middle) ||
      !pose.ContainsDataFor(distal) || !pose.ContainsDataFor(middle)) return false;
  // Extend the distal knuckle along the authored finger, following the posed hand.
  const auto end = pose.GetOffset(distal);
  const auto tip = end + (end - pose.GetOffset(middle)) * .65f;
  world = state->transform * (tip * modelScale);
  return true;
}
namespace {
ArmIK::BodyReference NativeBodyReference(const CPlayer& player) {
  ArmIK::BodyReference r;
  const auto* model=player.GetModelData();
  const auto* data=model ? model->GetAnimationData():nullptr;
  const auto* layout=data ? data->GetCharLayoutInfo():nullptr;
  if (!layout) return r;
  const auto bone=[&](const char* name){return layout->GetSegIdFromString(rstl::string(name));};
  const auto vec=[&](CSegId id){const auto v=layout->GetReferenceStanceOffset(id);return ArmIK::Vec{v.GetX(),v.GetY(),v.GetZ()};};
  auto eye=bone("Visor_LCTR"); if(!layout->ContainsSegment(eye)) eye=bone("Head_1");
  const auto shoulder=bone("L_shoulder"),collar=bone("L_collar"),elbow=bone("L_elbow"),wrist=bone("L_wrist");
  if(!layout->ContainsSegment(eye) || !layout->ContainsSegment(shoulder)) return r;
  r.eye=vec(eye);r.shoulder=vec(shoulder);
  r.hasCollar=layout->ContainsSegment(collar);r.collar=r.hasCollar ? vec(collar):r.shoulder;
  auto head=bone("Head_1");if(!layout->ContainsSegment(head))head=eye;
  const auto neck=layout->GetOriginalParent(head);
  if(layout->ContainsSegment(neck)){r.neck=vec(neck);const double lever=ArmIK::Length(r.eye-r.neck);r.hasNeck=lever>.02 && lever<.5;}
  const auto hips=bone("Pelvis");r.hasHips=layout->ContainsSegment(hips);if(r.hasHips)r.hips=vec(hips);
  r.hasArm=layout->ContainsSegment(elbow)&&layout->ContainsSegment(wrist);
  if(r.hasArm){r.elbow=vec(elbow);r.wrist=vec(wrist);}
  r.valid=std::isfinite(r.eye.z) && r.eye.z>.5 &&
      ArmIK::Length(r.shoulder-r.eye)>.05 && ArmIK::Length(r.shoulder-r.eye)<2.;
  PortLog::Write("[vr] Echoes body reference: valid %d eye %.4f %.4f %.4f shoulder %.4f %.4f %.4f collar %d neck %d hips %d\n",
      int(r.valid),r.eye.x,r.eye.y,r.eye.z,r.shoulder.x,r.shoulder.y,r.shoulder.z,
      int(r.hasCollar),int(r.hasNeck),int(r.hasHips));
  return r;
}
void TraceVec(port::JsonWriter& j, const char* key, const CVector3f& v) {
  j.Key(key).BeginArray().Float(v.GetX()).Float(v.GetY()).Float(v.GetZ()).EndArray();
}
void TraceTransform(port::JsonWriter& j, const char* key, const CTransform4f& xf) {
  j.Key(key).BeginObject();
  TraceVec(j, "position", xf.GetTranslation());
  TraceVec(j, "right", xf.GetRight());
  TraceVec(j, "forward", xf.GetForward());
  TraceVec(j, "up", xf.GetUp());
  j.EndObject();
}
template < size_t N >
void TraceArray(port::JsonWriter& j, const char* key, const std::array< float, N >& v) {
  j.Key(key).BeginArray();
  for (float x : v)
    j.Float(x);
  j.EndArray();
}
void TraceTracking(port::JsonWriter& j) {
  const auto input = OpenXRGetInputSnapshot();
  OpenXRFrameRequest request{};
  const bool haveRequest = OpenXRLatestFrameRequest(request);
  j.Key("xr")
      .BeginObject()
      .Key("runtime_active")
      .Bool(input.runtime_active)
      .Key("input_serial")
      .Number(input.frame_serial)
      .Key("input_time")
      .Number(input.sample_time_xr)
      .Key("request_valid")
      .Bool(haveRequest)
      .Key("request_serial")
      .Number(request.serial)
      .Key("tracking_generation")
      .Number(request.tracking_origin_generation)
      .Key("head_valid")
      .Bool(request.head_valid)
      .Key("base_valid")
      .Bool(request.base_valid)
      .Key("units_per_meter")
      .Float(request.units_per_meter);
  TraceArray(j, "head_position_m", request.head_position);
  TraceArray(j, "head_orientation_xyzw", request.head_orientation);
  TraceArray(j, "base_position_m", request.base_position);
  j.Key("immersive")
      .Bool(request.immersive)
      .Key("predicted_display_time")
      .Number(request.predicted_display_time);
  j.Key("eyes").BeginArray();
  for (size_t i = 0; i < 2; ++i) {
    j.BeginObject();
    TraceArray(j, "position_m", request.eye_position[i]);
    TraceArray(j, "orientation_xyzw", request.eye_orientation[i]);
    TraceArray(j, "fov", request.eye_fov[i]);
    j.EndObject();
  }
  j.EndArray();

  j.Key("hands").BeginArray();
  for (int i = 0; i < 2; ++i) {
    const auto& h = input.controllers[i];
    j.BeginObject()
        .Key("index")
        .Number(i)
        .Key("profile")
        .String(input.interaction_profiles[i])
        .Key("connected")
        .Bool(h.connected)
        .Key("grip_valid")
        .Bool(h.grip_pose.valid)
        .Key("aim_valid")
        .Bool(h.aim_pose.valid)
        .Key("trigger")
        .Float(h.trigger_value)
        .Key("squeeze")
        .Float(h.squeeze_value)
        .Key("force")
        .Float(h.squeeze_force);
    TraceArray(j, "grip_position_m", h.grip_pose.position);
    TraceArray(j, "grip_orientation_xyzw", h.grip_pose.orientation);
    TraceArray(j, "aim_position_m", h.aim_pose.position);
    TraceArray(j, "aim_orientation_xyzw", h.aim_pose.orientation);
    j.Key("velocity_valid").Bool(h.velocity_valid);
    TraceArray(j, "velocity", h.linear_velocity);
    TraceArray(j, "angular_velocity", h.angular_velocity);
    j.EndObject();
  }
  j.EndArray().EndObject();
}
CQuaternion Curl(const CVector3f& axis, float degrees) {
  if (!axis.CanBeNormalized())
    return CQuaternion::NoRotation();
  const float h = degrees * 3.14159265f / 360.f;
  return CQuaternion(std::cos(h), axis.AsNormalized() * std::sin(h));
}
float Smooth(float current, float target, float dt) {
  return current +
         (std::clamp(target, 0.f, 1.f) - current) * (1.f - std::exp(-std::max(0.f, dt) / .06f));
}
} // namespace
void OffhandArm::Update(CStateManager& mgr, float dt) {
  auto& s = *state;
  s.visible = false;
  const auto settings = GetVrSettings();
  const float modelScale=kBaseOffhandModelScale*settings.arm_cannon_scale;
  const CPlayer& player = *mgr.GetPlayer(0);
  // While the Rezbit virus is in, the game puts the cannon away and keeps it there: this arm goes and
  // comes back with it, in the same times. The Scan Visor only lowers the cannon, and the arm stays.
  // It also stays for the quick panel, which its finger presses.
  const bool putAway = player.GetPlayerGun()->PortIsDrawBlocked() && !GetVrPadState().wrist_visible;
  s.putAway = std::clamp(
      s.putAway + (putAway ? dt / std::max(gpTweakPlayerGun->GetGunHolsterTime(), .01f)
                           : -dt / kGunDrawTime), 0.f, 1.f);
  s.trace.Enable(settings.offhand_diagnostics);
  const auto tick = mgr.GetUpdateFrameIdx();
  s.shoulderContinuity.NoteMenu(VrGameMenuGeneration());
  if (s.shoulderContinuity.pending) {
    s.poseHistoryValid=false;
    s.poseGeneration=0;
    s.cannonGrip.Update(false,true,0.f);
    s.supportBlend=0.f;
  }
  const auto traceStatus = [&](const char* reason) {
    const std::string status(reason);
    if (status=="morph_ball" || status=="cinematic" || status=="game_menu" ||
        status=="not_immersive" || status=="arm_disabled") s.shoulderContinuity.Suspend();
    if (std::string(reason) != "active") {
      VrNoteCannonSupport(false);
      s.handTurnCue.Reset();
      s.cannonGrip.Update(false,true,0.f);
      s.supportBlend=0.f;
    }
    if (!s.trace.StatusChanged(reason))
      return;
    auto j = s.trace.Record("visibility", tick);
    j.Key("reason").String(reason).Key("torso_turning").Bool(s.shoulderHeading.turning);
    TraceVec(j, "player_eye", player.GetEyePosition());
    TraceTransform(j, "camera", mgr.GetCameraManager(0)->GetSimulationCameraTransform(mgr, true));
    TraceTracking(j);
    s.trace.Write(j.EndObject().Take());
  };

  if (!settings.offhand_arm) {
    traceStatus("arm_disabled");
    return;
  }
  if (!VrImmersive() && !TestHand()) {
    traceStatus("not_immersive");
    return;
  }
  if (VrGameMenuOpen() || mgr.GetGameState()!=CStateManager::kGS_Running) {
    traceStatus("game_menu");
    return;
  }
  if (mgr.GetCameraManager(0)->IsInCinematicCamera()) {
    traceStatus("cinematic");
    return;
  }
  if (player.GetMorphballTransitionState() != CPlayer::kMS_Unmorphed) {
    traceStatus("morph_ball");
    return;
  }
  if (player.GetGrappleState() != CPlayer::kGS_None) {
    traceStatus("native_grapple");
    return;
  }
  CTransform4f grip = CTransform4f::Identity();
  bool triggerPressed = false;
  float units = 1.f;
  bool haveGrip = VrOffHandGrip(player, mgr.GetCameraManager(0)->GetSimulationCameraTransform(mgr, true),
                                grip, triggerPressed, units);
#ifdef MP_ENABLE_SMOKE_DRIVER
  // Opt-in render regression for machines without a controller in hand. Never a saved setting.
  const bool syntheticHand = port::EnvFlag("MP_SMOKE_OFFHAND");
  if (syntheticHand) {
    const CTransform4f camera = mgr.GetCameraManager(0)->GetSimulationCameraTransform(mgr, true);
    const unsigned phase =
        port::EnvFlag("MP_SMOKE_OFFHAND_STILL") ? 0u : (mgr.GetUpdateFrameIdx() / 120) % 4;
    const CVector3f positions[] = {CVector3f(-.35f, .55f, -.25f), CVector3f(-.3f, .3f, .1f),
                                   CVector3f(.15f, .25f, -.3f), CVector3f(-.5f, 1.1f, -.2f)};
    CVector3f handOrigin = player.GetEyePosition(), handPosition = positions[phase];
    if (port::EnvFlag("MP_SMOKE_OFFHAND_PRESENT")) {
      handOrigin = camera.GetTranslation();
      handPosition = CVector3f(-.05f, .65f, -.05f);
    }
    grip =
        camera.GetRotation() * CTransform4f::RotateX(CRelAngle::FromDegrees(float(phase) * 25.f));
    if (port::EnvFlag("MP_SMOKE_OFFHAND_PALM"))
      grip = grip * CTransform4f::RotateZ(CRelAngle::FromDegrees(90.f));
    if (port::EnvFlag("MP_SMOKE_OFFHAND_SIDE")) {
      grip = camera.GetRotation() * CTransform4f::RotateY(CRelAngle::FromDegrees(-90.f));
      handPosition = CVector3f(.2f, 1.25f, -.05f);
    }
    grip.SetTranslation(handOrigin + camera.Rotate(handPosition));
    units = settings.world_scale;
    haveGrip = true;
  }
#endif
  if (!haveGrip) {
    traceStatus("controller_tracking_unavailable");
    return;
  }
  int suit = std::clamp(int(mgr.GetPlayerState(0)->GetCurrentSuitRaw()), 0, 2);
#ifdef MP_ENABLE_SMOKE_DRIVER
  if (syntheticHand && port::EnvFlag("MP_SMOKE_OFFHAND_SUITS"))
    suit = (mgr.GetUpdateFrameIdx() / 120) % 3;
#endif
  if (!s.model || s.suit != suit) {
    // Echoes shares the native grapple character across its three suit skins.
    s.model = std::make_unique< CModelData >(
        CAnimRes(NWeaponTypes::get_asset_id_from_name(NWeaponRes::kGrappleArm), 5,
                 CVector3f(modelScale, modelScale, modelScale), -1, false));
    s.supportModel=std::make_unique<CModelData>(CAnimRes(NWeaponTypes::get_asset_id_from_name(NWeaponRes::kGrappleArm),
        5,CVector3f(1.8f,1.8f,1.8f),-1,false));
    if (suit != 0) {
      const char* models[] = {"", "LeftArm_Dark_CMDL", "LeftArm_Light_CMDL"};
      const char* skins[] = {"", "LeftArm_Dark_CSKR", "LeftArm_Light_CSKR"};
      TLockedToken<CSkinnedModel> skin(rs_new CSkinnedModel(
          TLockedToken<CModel>(gpSimplePool->GetObj(SObjectTag('CMDL',NWeaponTypes::get_asset_id_from_name(models[suit])))),
          TLockedToken<CSkinRules>(gpSimplePool->GetObj(SObjectTag('CSKR',NWeaponTypes::get_asset_id_from_name(skins[suit])))),
          s.model->AnimationData()->GetModelData()->GetLayoutInfo()));
      s.model->AnimationData()->SetSkinnedModel(skin);
      s.supportModel->AnimationData()->SetSkinnedModel(skin);
    }
    s.supportBeam=-1;
    s.cannonGrip.Reset();
    s.supportBlend=0.f;
    s.suit = suit;
    s.poseGeneration=0;
    s.poseHistoryValid=false;
    s.presentedBones={};
    s.shoulderChain.Reset();
    s.anatomicalBend.Reset();
    s.forearmTwist=0.f;
    s.bodyReference = NativeBodyReference(player);
    const auto& character = s.model->AnimationData()->GetCharacterInfo();
    PortLog::Write("[vr] native off-hand arm loaded (suit %d, character %s, model %08x); visual only\n",
                   suit, "Echoes grapple arm", unsigned(character.GetModelId()));
  }
  if (s.sizeSetting!=settings.arm_cannon_scale) {
    s.sizeSetting=settings.arm_cannon_scale;
    s.model->SetScale(CVector3f(modelScale,modelScale,modelScale));
    s.cannonGrip.Reset(); s.supportBlend=0.f;
    s.poseGeneration=0; s.poseHistoryValid=false;
  }
  CAnimData& data = *s.model->AnimationData();
  // The complete tracked pose is rebuilt below; do not evaluate an unused native animation.
  auto& pb = data.PoseBuilder();
  const auto& layout = **pb.CharLayoutInfo();
  const CSegId wrist = layout.GetSegIdFromString(rstl::string_l("L_wrist"));
  if (!layout.ContainsSegment(wrist)) {
    traceStatus("wrist_bone_missing");
    return;
  }
  // Start from the bind pose, never from the gameplay grapple animation.
  for (const auto& id : layout.GetBodyPartSegIds()) {
    pb.Insert(id, CQuaternion::NoRotation());
    pb.Insert(id, layout.GetFromParentUnrotated(id));
  }
  const auto snapshot = OpenXRGetInputSnapshot();
  auto hand = snapshot.controllers[settings.use_right_hand ? 0 : 1];
#ifdef MP_ENABLE_SMOKE_DRIVER
  if (syntheticHand) {
    const int phase = (mgr.GetUpdateFrameIdx() / 120) % 4;
    hand.squeeze_value = phase == 1 || phase == 2 ? 1.f : 0.f;
    hand.trigger_value = phase == 1 ? 1.f : 0.f;
    hand.thumbstick_touch = phase == 1 || phase == 2;
    triggerPressed = false;
    hand.trigger_analog = hand.grip_analog = true;
    static int reportedPhase = -1;
    if (phase != reportedPhase) {
      PortLog::Write("[vr] native off-hand render test pose %d\n", phase);
      reportedPhase = phase;
    }
  }
#endif
  // Sample the vanilla resting-hand animation on a separate visual rig. It
  // never sends events to the gun controller and uses its own RNG for selection.
  const int beam=std::clamp(int(mgr.GetPlayerState(0)->GetCurrentBeam()),0,3);
  auto& supportData=*s.supportModel->AnimationData();
  if (s.supportBeam!=beam) {
    const auto& pasData=supportData.GetCharacterInfo().GetPASDatabase();
    if (pasData.HasState(pas::kAS_Step)) {
      CRandom16 visualRandom(99+beam);
      const auto anim=pasData.FindBestAnimation(CPASAnimParmData(pas::kAS_Step,
          CPASAnimParm::FromInt32(beam),CPASAnimParm::FromInt32(0),CPASAnimParm::FromEnum(1)),visualRandom,-1);
      if (anim.second>=0) {
        supportData.EnableLooping(true);
        supportData.SetAnimation(CAnimPlaybackParms(anim.second,-1,1.f,true),false);
      }
    }
    s.supportBeam=beam;
  }
  // The native holding rig is only used during cannon support. Updating it
  // while the hand is free evaluates a second complete animation for no draw.
  if (s.supportBlend>.001f || VrPhysicalGripPressed(snapshot,settings.use_right_hand ? 0u:1u)
#ifdef MP_ENABLE_SMOKE_DRIVER
      || (syntheticHand && hand.squeeze_value>.5f)
#endif
  )
    s.supportModel->AdvanceAnimation(dt,mgr,kInvalidAreaId,true);
  supportData.PreRender();
  supportData.BuildPose();
  const auto& supportPose=supportData.Pose();
#ifdef MP_ENABLE_SMOKE_DRIVER
  if (syntheticHand && port::EnvFlag("MP_SMOKE_THUMB_AUDIT")) {
    static bool captured = false;
    if (!captured && tick > 200) {
      for (const auto* name : {"L_thumb_1", "L_thumb_2", "L_thumb_3"}) {
        const auto id = layout.GetSegIdFromString(rstl::string(name));
        const auto parent = layout.GetOriginalParent(id);
        if (!supportPose.ContainsDataFor(id) || !supportPose.ContainsDataFor(parent)) continue;
        const auto q = CQuaternion::FromMatrix(
            supportPose.GetRotation(parent).GetTranspose() * supportPose.GetRotation(id));
        PortLog::Write("[thumb-audit] %s native %.6f %.6f %.6f %.6f\n",
                       name, q.GetScalar(), q.AxisX(), q.AxisY(), q.AxisZ());
      }
      captured = true;
    }
  }
#endif
  const auto* gun=player.GetPlayerGun();
  CTransform4f supportTarget=CTransform4f::Identity();
  bool supportReady=gun && supportPose.ContainsDataFor(wrist);
  if (supportReady) {
    supportTarget=gun->PortCannonSupportFrame(mgr)*
        CTransform4f(supportPose.GetRotation(wrist),supportPose.GetOffset(wrist)*(1.8f*settings.arm_cannon_scale));
    // The cannon mount includes render shake. Solve the arm in unshaken
    // tracking space, then apply that same offset to the whole final pose.
    supportTarget.AddTranslation(-mgr.GetCameraManager(0)->GetGlobalCameraTranslation(mgr, true));
  }
  const float side=settings.use_right_hand?1.f:-1.f;
  CVector3f physicalWrist=grip.GetTranslation()+
      (grip.GetRight()*(settings.offhand_offset_x*side)+grip.GetUp()*settings.offhand_offset_z+
       grip.GetForward()*settings.offhand_offset_y)*units;
  bool gripHeld=VrPhysicalGripPressed(snapshot,settings.use_right_hand?0u:1u);
  bool supportUsable=VrCannonTracked() && player.GetPlayerGun()->GetGunHolsterState()==CPlayerGunBase::kGHS_Drawn &&
      mgr.GetPlayerState(0)->GetActiveVisor(mgr)!=CPlayerState::kPV_Scan && !mgr.GetInMapScreen() &&
      !GetVrPadState().wrist_visible;
#ifdef MP_ENABLE_SMOKE_DRIVER
  if (syntheticHand && port::EnvFlag("MP_SMOKE_CANNON_GRIP") && supportReady) {
    supportUsable=true;
    const bool pullTest=port::EnvFlag("MP_SMOKE_CANNON_GRIP_PULL");
    gripHeld=(tick>120 && tick<420)||(pullTest && tick>500 && tick<660);
    if (gripHeld) physicalWrist=supportTarget.GetTranslation();
    if (pullTest && tick>=300 && tick<330) physicalWrist=physicalWrist+CVector3f(.8f*units,0.f,0.f);
    hand.squeeze_value=gripHeld?1.f:0.f;
  }
#endif
  const bool wasAttached=s.cannonGrip.attached;
  float gripDistance=100.f;
  bool allowSideSnap=true;
  if (supportReady) {
    // Both contacts are in the unshaken tracking frame. Keep the selected
    // contact latched until release, so rolling the cannon cannot flip grips.
    const auto cannon=gun->GetGunWorldTransform();
    const auto rear=cannon.GetTranslation()+VrCannonModelOffsetWorld();
    const auto front=gun->PortBeamMuzzleTransform().GetTranslation()+VrCannonModelOffsetWorld();
    const auto barrel=front-rear;
    const float length2=barrel.MagSquared();
    const float contactAlong=length2>1e-6f ? std::clamp(
        CVector3f::Dot(physicalWrist-rear,barrel)/length2,.25f,.70f) : .45f;
    const auto contactPoint=[&](float along,float heightSign) {
      const float lateral=heightSign>0.f ? .10f : .08f;
      return rear+barrel*along+cannon.GetUp()*(heightSign*.12f*units*settings.arm_cannon_scale)-
          cannon.GetRight()*(side*lateral*units*settings.arm_cannon_scale);
    };
    const auto toArray=[](const CVector3f& p) { return std::array<float,3>{p.GetX(),p.GetY(),p.GetZ()}; };
    // Detect against the physical surface, not the wrist pose's sideways
    // offset. A hand directly above the barrel must be at the centre of the
    // top zone. Controller grip position also avoids calibration moving zones.
    const auto probe=grip.GetTranslation();
    const auto surfacePoint=[&](float along,float heightSign) {
      return rear+barrel*along+cannon.GetUp()*(heightSign*.12f*units*settings.arm_cannon_scale);
    };
    const float underDistance=CannonGripDistance(toArray(probe),
        toArray(surfacePoint(.25f,-1.f)),toArray(surfacePoint(.70f,-1.f)))/units;
    const float overDistance=CannonGripDistance(toArray(probe),
        toArray(surfacePoint(.25f,1.f)),toArray(surfacePoint(.70f,1.f)))/units;
    if (!wasAttached && gripHeld && !s.cannonGrip.blocked && supportUsable) {
      const auto axisPoint=rear+barrel*contactAlong;
      const float height=CVector3f::Dot(probe-axisPoint,cannon.GetUp())/units;
      const float lateral=std::abs(CVector3f::Dot(probe-axisPoint,cannon.GetRight())/units);
      // Top/bottom require a deliberate approach from that surface. The old
      // 22 cm region overlapped the side hold almost everywhere near the gun.
      const bool verticalApproach=std::abs(height)>.06f && std::abs(height)>lateral*.75f;
      allowSideSnap=!verticalApproach;
      s.supportHold=Impl::SupportHold::Vanilla;
      if (verticalApproach && height<0.f && underDistance<=.10f)
        s.supportHold=Impl::SupportHold::Underhand;
      else if (verticalApproach && height>0.f && overDistance<=.10f)
        s.supportHold=Impl::SupportHold::Overhand;
      s.supportAlong=contactAlong;
    }
    if (s.supportHold!=Impl::SupportHold::Vanilla) {
      // Fit the native glove's finger/thumb basis to the cannon contact.
      // Cannon-local up keeps top/bottom holds correct when the gun rolls.
      const auto bindDirection=[&](const char* name,CVector3f fallback) {
        const auto bone=layout.GetSegIdFromString(rstl::string(name));
        if (!layout.ContainsSegment(bone)) return fallback;
        const auto delta=layout.GetReferenceStanceOffset(bone)-layout.GetReferenceStanceOffset(wrist);
        return delta.CanBeNormalized() ? delta.AsNormalized() : fallback;
      };
      const auto fingers=bindDirection("L_middle_1",CVector3f(0.f,1.f,0.f));
      auto thumb=bindDirection("L_thumb_1",CVector3f(-1.f,0.f,0.f));
      thumb=thumb-fingers*CVector3f::Dot(thumb,fingers);
      if (thumb.CanBeNormalized()) {
        thumb.Normalize();
        const auto bind=CTransform4f::FromColumns(fingers,thumb,
            CVector3f::Cross(fingers,thumb),CVector3f::Zero());
        const bool overhand=s.supportHold==Impl::SupportHold::Overhand;
        const float palmSign=overhand ? -1.f : 1.f;
        // Overhand is the palm-up underside pose rolled 180 degrees: palm
        // faces down onto the shell, while handedness still mirrors correctly.
        auto desired=CTransform4f::FromColumns(cannon.GetRight()*side,
            cannon.GetForward()*palmSign,cannon.GetUp()*palmSign,CVector3f::Zero());
        if (overhand) {
          // The hand points across the cannon: its roll axis is cannon X,
          // not cannon Y (which pitched it). Raise the thumb with a 4-degree
          // left roll, reflected for the opposite weapon hand.
          const auto cannonRotation=cannon.GetRotation();
          desired=cannonRotation*CTransform4f::RotateX(CRelAngle::FromDegrees(-side*4.f))*
              cannonRotation.GetQuickInverse()*desired;
        }
        supportTarget=desired*bind.GetQuickInverse();
        supportTarget.SetTranslation(contactPoint(s.supportAlong,overhand ? 1.f : -1.f));
      }
      gripDistance=(physicalWrist-supportTarget.GetTranslation()).Magnitude()/units;
    } else {
      // Preserve the original vanilla support pose and its broad contact area.
      if (wasAttached || allowSideSnap)
        gripDistance=CannonGripDistance(toArray(physicalWrist),
            toArray(supportTarget.GetTranslation()),toArray(front))/units;
    }
  }
  s.cannonGrip.Update(supportReady && supportUsable,gripHeld,gripDistance);
  if (wasAttached!=s.cannonGrip.attached) {
    PortLog::Write("[vr] cannon support %s; pose=%s distance=%.3f m\n",
        s.cannonGrip.attached?"attached":"released",
        s.supportHold==Impl::SupportHold::Overhand ? "overhand" :
        s.supportHold==Impl::SupportHold::Underhand ? "underside" : "vanilla",gripDistance);
  }
  s.supportBlend=Smooth(s.supportBlend,s.cannonGrip.attached?1.f:0.f,dt);
  if (!supportReady) s.supportBlend=0.f;
  VrNoteCannonSupport(s.cannonGrip.attached && supportReady && supportUsable,s.supportBlend);
  s.squeeze = Smooth(s.squeeze,
                     std::max({hand.squeeze_value, hand.squeeze_force,
                               !hand.grip_analog && hand.squeeze_click ? 1.f : 0.f}),
                     dt);
  s.trigger = Smooth(s.trigger,
                     hand.trigger_analog ? hand.trigger_value : (triggerPressed ? 1.f : 0.f), dt);
  s.thumb =
      SamusHand::SmoothLevel(s.thumb, hand.thumbstick_touch || hand.primary || hand.secondary, dt);
  SamusHand::Inputs inputs;
  inputs.squeeze = s.squeeze;
  inputs.trigger = s.trigger;
  inputs.trigTouch = inputs.trigNear = (s.trigger > .05f) ? 1.f : 0.f;
  // The FP glove needs a closer relaxed thumb than the full-body reference pose.
  inputs.thumbTouch = inputs.thumbNear = .35f + .65f * s.thumb;
  // All Echoes suits share the same native hand skeleton.
  const auto degrees = SamusHand::HandFromInputs(SamusHand::kPower, inputs);
  const auto thumbBase = layout.GetSegIdFromString(rstl::string_l("L_thumb_1"));
  const auto thumbMiddle = layout.GetSegIdFromString(rstl::string_l("L_thumb_2"));
  const auto thumbTip = layout.GetSegIdFromString(rstl::string_l("L_thumb_3"));
  CVector3f thumbHinge = CVector3f::Zero();
  if (layout.ContainsSegment(thumbBase) && layout.ContainsSegment(thumbMiddle) &&
      layout.ContainsSegment(thumbTip)) {
    // The thumb opposes the fingers: its knuckles curl in the plane of its
    // authored phalanges, not around the generic finger hinge. Using the latter
    // twists the padded thumb sideways, especially when the distal bone bends.
    const auto proximal = layout.GetReferenceStanceOffset(thumbMiddle) -
                          layout.GetReferenceStanceOffset(thumbBase);
    const auto distal = layout.GetReferenceStanceOffset(thumbTip) -
                        layout.GetReferenceStanceOffset(thumbMiddle);
    thumbHinge = CVector3f::Cross(proximal, distal);
  }
  static const char* fingers[] = {"thumb", "index", "middle", "ring", "pinky"};
  for (int f = 0; f < 5; ++f) {
    for (int j = 0; j < 3; ++j) {
      const std::string name = std::string("L_") + fingers[f] + "_" + std::to_string(j + 1);
      const std::string next = std::string("L_") + fingers[f] + "_" + std::to_string(j + 2);
      const auto id = layout.GetSegIdFromString(rstl::string(name.c_str()));
      if (!layout.ContainsSegment(id)) continue;
      const auto tip = j==2 ? layout.GetOriginalParent(id) : layout.GetSegIdFromString(rstl::string(next.c_str()));
      if (!layout.ContainsSegment(id) || !layout.ContainsSegment(tip))
        continue;
      // The FP arm has a different bind basis and three finger bones. Reconstruct its
      // hinge from its own joints instead of copying the full-body model's axes.
      const CVector3f along =
          (layout.GetReferenceStanceOffset(tip) - layout.GetReferenceStanceOffset(id)) * (j==2 ? -1.f:1.f);
      const CVector3f hinge = f == 0 && j >= 1 && thumbHinge.CanBeNormalized()
                                  ? thumbHinge
                                  : CVector3f::Cross(along, CVector3f(1.f, 0.f, 0.f));
      const auto& d = degrees.j[f * 2 + std::min(j,1)];
      // Split the imported two-joint curl across Echoes' middle and tip bones.
      // Adding a third full bend over-folds the fingers through the palm.
      const float flex = j==2 ? SamusHand::DistalFlex(d.flex,f==0)
          : (j==1 && f!=0 ? .65f*d.flex : d.flex);
      // Spread belongs to the source knuckles; the fingertip flexes in its own hinge plane.
      auto rotation=Curl(hinge,flex)*Curl(CVector3f(1.f,0.f,0.f),j==2 ? 0.f:d.spread);
      const auto parent=layout.GetOriginalParent(id);
      if (s.supportBlend>.001f && supportPose.ContainsDataFor(id) && supportPose.ContainsDataFor(parent)) {
        const auto native=CQuaternion::FromMatrix(
            supportPose.GetRotation(parent).GetTranspose()*supportPose.GetRotation(id));
        rotation=CQuaternion::SlerpLocal(rotation,native,s.supportBlend).BuildNormalized();
      }
      if (f==0 && j==0 && s.supportHold==Impl::SupportHold::Overhand &&
          s.supportBlend>.001f && supportPose.ContainsDataFor(thumbTip) &&
          supportPose.ContainsDataFor(thumbBase) && supportPose.ContainsDataFor(parent)) {
        // Lift the whole thumb from its base in the direction of cannon-up.
        // Calculate in the native parent frame so suit bones and mirrored
        // hands bend anatomically rather than rotating around a guessed axis.
        const auto armToWorld=supportTarget.BuildMatrix3f()*supportPose.GetRotation(wrist).GetTranspose();
        const auto thumbDirection=armToWorld*(supportPose.GetOffset(thumbTip)-supportPose.GetOffset(thumbBase));
        const auto liftAxis=CVector3f::Cross(thumbDirection,gun->GetGunWorldTransform().GetUp());
        if (liftAxis.CanBeNormalized()) {
          const auto parentWorld=armToWorld*supportPose.GetRotation(parent);
          const auto localAxis=parentWorld.GetTranspose()*liftAxis.AsNormalized();
          rotation=(Curl(localAxis,side*12.f*s.supportBlend)*rotation).BuildNormalized();
        }
      }
      pb.Insert(id,rotation);
    }
  }
  // Estimate the shoulder from the player's body frame, independently of hand
  // rotation. The hand stays tracked while shoulder/elbow/wrist form a connected chain.
  const auto shoulderBone = layout.GetSegIdFromString(rstl::string_l("L_shoulder"));
  const auto elbowBone = layout.GetSegIdFromString(rstl::string_l("L_elbow"));
  if (!layout.ContainsSegment(shoulderBone) || !layout.ContainsSegment(elbowBone)) {
    traceStatus("arm_bones_missing");
    return;
  }
  s.shoulderBone = shoulderBone;
  s.elbowBone = elbowBone;
  s.wristBone = wrist;
  const CTransform4f camera = mgr.GetCameraManager(0)->GetSimulationCameraTransform(mgr, true);
  CVector3f head = player.GetEyePosition(), gaze = camera.GetForward(), headUp(0.f, 0.f, 1.f);
  bool headTracked = VrHeadGaze(camera, head, gaze, &headUp);
  if (!TestHand() && snapshot.runtime_active && snapshot.head_pose.valid) {
    // The arm's controller uses VrTrackingToWorldTransform's base after
    // consumed room-scale movement. VrHeadGaze(camera) uses the unconsumed
    // render base, so its position cannot anchor this IK: physical walking
    // would separate the head/shoulder from the hand by that movement again.
    // Use the same input snapshot and positional conversion as the hand;
    // keep the head-gaze orientation for neck and torso articulation.
    const auto& position=snapshot.head_pose.position;
    head=VrTrackingToWorldTransform(player,camera)*
        CVector3f(position[0],position[1],position[2]);
  }
#ifdef MP_ENABLE_SMOKE_DRIVER
  CVector3f sweepExpected = camera.GetForward();
  if (TestHand() && port::EnvFlag("MP_SMOKE_SHOULDER_SWEEP")) {
    const unsigned phase = mgr.GetUpdateFrameIdx() % 1440;
    float pitch = phase < 360    ? float(phase)
                  : phase < 720  ? float(720 - phase)
                  : phase < 1080 ? -float(phase - 720)
                                 : -float(1440 - phase);
    float yaw = 0.f;
    if (port::EnvFlag("MP_SMOKE_SHOULDER_TURN")) {
      const unsigned turnPhase = mgr.GetUpdateFrameIdx() % 720;
      pitch = turnPhase < 120   ? -float(turnPhase) * .75f
              : turnPhase < 480 ? -90.f
              : turnPhase < 600 ? -float(600 - turnPhase) * .75f
                                : 0.f;
      yaw = turnPhase < 120 ? 0.f : float(std::min(turnPhase - 120, 360u));
    }
    const float radians = pitch * 3.14159265f / 180.f;
    CVector3f flat = camera.GetForward();
    flat.SetZ(0.f);
    if (!flat.CanBeNormalized())
      flat = CVector3f(0.f, 1.f, 0.f);
    flat.Normalize();
    flat = CTransform4f::RotateZ(CRelAngle::FromDegrees(yaw)).Rotate(flat);
    sweepExpected = flat;
    gaze = flat * std::cos(radians) + CVector3f(0.f, 0.f, std::sin(radians));
    headUp = -flat * std::sin(radians) + CVector3f(0.f, 0.f, std::cos(radians));
    headTracked = true;
  }
#endif
  if (s.shoulderContinuity.Resume()) {
    // Hidden modes may change both physical facing and the game's camera base.
    // Seed once from the current upright view; never carry their old turn cue,
    // cannon latch or torso offset into the first visible arm frame.
    s.shoulderHeading = {};
    s.shoulderChain.Reset();
    s.anatomicalBend.Reset();
    s.forearmTwist=0.f;
    s.handTurnCue.Reset();
    s.cannonGrip.Update(false,true,0.f);
    s.supportBlend=0.f;
  }
  const auto headingBefore = s.shoulderHeading;
  const CVector3f bodyForward = player.GetTransform().GetForward();
  CVector3f torsoGaze = gaze, torsoUp = headUp;
  if (!TestHand()) {
    const auto facing = VrHeadFacingTransform(camera);
    torsoGaze = facing.GetForward();
    torsoUp = facing.GetUp();
  }
  // Work in the tracking/body frame, not the head-facing frame. This cancels
  // virtual turns and walking, so merely looking around does not turn the torso.
  const auto localHand =
      camera.TransposeRotate(grip.GetTranslation() - player.GetEyePosition()) * (1.f / units);
  const auto localDirection = camera.TransposeRotate(grip.GetForward());
  const double sinPitch = std::clamp(double(torsoGaze.GetZ()), -1., 1.);
  const double cosPitch = std::sqrt(std::max(0., 1 - sinPitch * sinPitch));
  const double headYaw = std::atan2(torsoGaze.GetX() * cosPitch - torsoUp.GetX() * sinPitch,
                                    torsoGaze.GetY() * cosPitch - torsoUp.GetY() * sinPitch);
  const double playerYaw = std::atan2(bodyForward.GetX(), bodyForward.GetY());
  const double headError = ArmIK::HandTurnCue::Wrap(headYaw - playerYaw - s.shoulderHeading.offset);
  const double handMotion = s.handTurnCue.Observe(
      {localHand.GetX(), localHand.GetY(), localHand.GetZ()},
      {localDirection.GetX(), localDirection.GetY(), localDirection.GetZ()}, headError);
  s.shoulderHeading.Update({torsoGaze.GetX(), torsoGaze.GetY(), torsoGaze.GetZ()},
                           {torsoUp.GetX(), torsoUp.GetY(), torsoUp.GetZ()},
                           {bodyForward.GetX(), bodyForward.GetY(), bodyForward.GetZ()},
                           headTracked, dt, handMotion);
  if (headingBefore.handGatedInitialized)
    s.handTurnCue.Consume(
        ArmIK::HandTurnCue::Wrap(s.shoulderHeading.offset - headingBefore.offset));
  const auto heading = s.shoulderHeading.forward;
  const CVector3f forward(float(heading.x), float(heading.y), 0.f);
#ifdef MP_ENABLE_SMOKE_DRIVER
  if (TestHand() && port::EnvFlag("MP_SMOKE_SHOULDER_SWEEP") &&
      mgr.GetUpdateFrameIdx() % 30 == 0) {
    CVector3f expected = sweepExpected;
    expected.SetZ(0.f);
    expected.Normalize();
    PortLog::Write("[vr] Primoid torso sweep: head alignment %.6f, offset %.2f deg, turning %d\n",
                   CVector3f::Dot(forward, expected),
                   s.shoulderHeading.offset * 180. / 3.14159265358979323846,
                   int(s.shoulderHeading.turning));
  }
#endif
  const CTransform4f body =
      CTransform4f::LookAt(CVector3f::Zero(), forward, CVector3f(0.f, 0.f, 1.f));
  if (s.mirrored != !settings.use_right_hand) {
    s.shoulderChain.Reset();
    s.anatomicalBend.Reset();
    s.forearmTwist=0.f;
    s.poseGeneration=0;
    s.poseHistoryValid=false;
  }
  s.mirrored = !settings.use_right_hand;
  const float handSide = s.mirrored ? 1.f : -1.f;
  CVector3f wristWorld=physicalWrist*(1.f-s.supportBlend)+
      supportTarget.GetTranslation()*s.supportBlend;
  auto anchor = ArmIK::ShoulderAnchor({head.GetX(), head.GetY(), head.GetZ()},
                                      {forward.GetX(), forward.GetY(), forward.GetZ()}, handSide,
                                      units, settings.offhand_shoulder_up);
  const ArmIK::Vec headPoint{head.GetX(),head.GetY(),head.GetZ()};
  anchor=headPoint+(anchor-headPoint)*settings.arm_cannon_scale;
  auto referenceShoulder = anchor, referenceCollar = anchor;
  if (s.bodyReference.valid) {
    auto placement = ArmIK::PlaceShoulder(
        {head.GetX(), head.GetY(), head.GetZ()}, {forward.GetX(), forward.GetY(), forward.GetZ()},
        s.bodyReference, units, s.mirrored, settings.offhand_shoulder_up,
        player.GetBoundingBox().GetMinPoint().GetZ());
    placement.shoulder=headPoint+(placement.shoulder-headPoint)*settings.arm_cannon_scale;
    placement.collar=headPoint+(placement.collar-headPoint)*settings.arm_cannon_scale;
    referenceShoulder = placement.shoulder;
    referenceCollar = placement.collar;
    const auto vec = [](const CVector3f& v) { return ArmIK::Vec{v.GetX(),v.GetY(),v.GetZ()}; };
    placement=s.shoulderChain.Update(placement,s.bodyReference,vec(forward),vec(gaze),
        ArmIK::HandTurnCue::Wrap(headYaw-playerYaw-s.shoulderHeading.offset),
        vec(wristWorld),handSide,units,dt);
    anchor=placement.shoulder;
  }
  anchor=ArmIK::HeadBoundShoulder({head.GetX(),head.GetY(),head.GetZ()},
      referenceShoulder,anchor,units);
  const CVector3f shoulderWorld(float(anchor.x), float(anchor.y), float(anchor.z));
  const CTransform4f basis(-1.f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f);
  const CTransform4f modelRotation =
      CTransform4f::RotateZ(CRelAngle::FromDegrees(settings.offhand_yaw)) *
      CTransform4f::RotateX(CRelAngle::FromDegrees(settings.offhand_pitch)) *
      CTransform4f::RotateY(CRelAngle::FromDegrees(settings.offhand_roll));
  CTransform4f handOrientation = grip.GetRotation() * basis * modelRotation;
  if (s.mirrored)
    handOrientation = handOrientation * CTransform4f::Scale(-1.f, 1.f, 1.f);
  if (s.supportBlend>.001f) {
    auto normal=handOrientation, target=supportTarget.GetRotation();
    // Remove the matching reflection before quaternion interpolation, then put
    // it back. Both the native support pose and tracked pose follow handedness.
    const auto reflection=CTransform4f::Scale(-1.f,1.f,1.f);
    if (s.mirrored) { normal=normal*reflection; target=target*reflection; }
    // FromMatrix may return equivalent quaternions with opposite signs.
    // Select their common hemisphere so attachment never takes a full spin.
    handOrientation=CQuaternion::SlerpLocal(CQuaternion::FromMatrix(normal).BuildNormalized(),
        CQuaternion::FromMatrix(target).BuildNormalized(),s.supportBlend).BuildNormalized().BuildTransform4f();
    if (s.mirrored) handOrientation=handOrientation*reflection;
  }
  // Read anatomical axes from this suit's native bind skeleton, then apply
  // the same calibration/reflection/support blend as the visible hand. Raw
  // OpenXR grip axes differ from Samus's palm, especially with 180-degree yaw.
  const auto bindAxis = [&](const char* name, const CVector3f& fallback) {
    const auto bone = layout.GetSegIdFromString(rstl::string(name));
    if (!layout.ContainsSegment(bone)) return fallback;
    const auto delta = layout.GetReferenceStanceOffset(bone) -
                       layout.GetReferenceStanceOffset(wrist);
    return delta.CanBeNormalized() ? delta.AsNormalized() : fallback;
  };
  const auto palmBind=bindAxis("L_middle_1",CVector3f(0.f,1.f,0.f));
  const auto thumbBind=bindAxis("L_thumb_1",CVector3f(-1.f,0.f,0.f));
  auto acrossPalm=thumbBind-palmBind*CVector3f::Dot(thumbBind,palmBind);
  if (!acrossPalm.CanBeNormalized()) acrossPalm=CVector3f(-1.f,0.f,0.f);
  else acrossPalm.Normalize();
  const auto palm=handOrientation.Rotate(palmBind);
  const auto thumbAxis=handOrientation.Rotate(acrossPalm);
  const auto elbowPole = s.anatomicalBend.Update(
      {forward.GetX(),forward.GetY(),forward.GetZ()},handSide,
      {wristWorld.GetX()-anchor.x,wristWorld.GetY()-anchor.y,wristWorld.GetZ()-anchor.z},
      {palm.GetX(),palm.GetY(),palm.GetZ()},
      {thumbAxis.GetX(),thumbAxis.GetY(),thumbAxis.GetZ()},dt);
  const CVector3f pole(float(elbowPole.x),float(elbowPole.y),float(elbowPole.z));
  const CVector3f shoulderRest = layout.GetReferenceStanceOffset(shoulderBone);
  const CVector3f elbowRest = layout.GetReferenceStanceOffset(elbowBone);
  const CVector3f wristRest = layout.GetReferenceStanceOffset(wrist);
  const CVector3f upperRest = elbowRest - shoulderRest;
  const CVector3f forearmRest = wristRest - elbowRest;
  if (upperRest.MagSquared() < 1e-8f || forearmRest.MagSquared() < 1e-8f)
    return;
  const auto vec = [](const CVector3f& v) { return ArmIK::Vec{v.GetX(), v.GetY(), v.GetZ()}; };
  const auto prime = [](ArmIK::Vec v) { return CVector3f(float(v.x), float(v.y), float(v.z)); };
  // Primoid VrArmIk measures lengths from the mesh it actually poses. The
  // cutscene skeleton supplies the shoulder anchor only: copying its shorter
  // arm lengths into this first-person skin telescopes the rigid armour shells.
  const double upperLength = upperRest.Magnitude() * modelScale * kUpperArmLengthScale;
  const double foreLength = forearmRest.Magnitude() * modelScale;
#ifdef MP_ENABLE_SMOKE_DRIVER
  if (TestHand() && port::EnvFlag("MP_SMOKE_OFFHAND_REACH")) {
    const auto direction = (wristWorld - shoulderWorld).AsNormalized();
    wristWorld = shoulderWorld + direction * float((upperLength + foreLength) *
        (port::EnvFlag("MP_SMOKE_OFFHAND_SHORT_REACH") ? .7 : 1.1));
  }
#endif
  s.previousArmLengthScale=s.armLengthScale;
  s.armLengthScale = float(ArmIK::FlexibleScale(vec(shoulderWorld),vec(wristWorld),
                                               upperLength,foreLength,s.armLengthScale,dt));
  const double reachExtension = upperLength * (s.armLengthScale - 1.f);
  const auto solved = ArmIK::Solve(vec(shoulderWorld),vec(wristWorld),vec(pole),
                                  upperLength*s.armLengthScale,foreLength*s.armLengthScale);
  CTransform4f root = body;
  if (s.mirrored)
    root = root * CTransform4f::Scale(-1.f, 1.f, 1.f);
  root.SetTranslation(shoulderWorld - root.Rotate(shoulderRest * modelScale));
  const CVector3f upperDirection = root.TransposeRotate(prime(solved.elbow) - shoulderWorld);
  const CVector3f forearmDirection =
      root.TransposeRotate(prime(solved.wrist) - prime(solved.elbow));
  const auto rotateBetween = [&](const CVector3f& from, const CVector3f& to) {
    const auto arc = ArmIK::ShortestArc(vec(from), vec(to));
    return CQuaternion(float(arc.w), prime(arc.v)).BuildNormalized();
  };
  CQuaternion upperRotation = rotateBetween(upperRest, upperDirection);
  const double upperTwist = ArmIK::BendPlaneTwist(
      vec(upperDirection), vec(upperRotation.Transform(forearmRest)), vec(forearmDirection));
  const CVector3f twistAxis = upperDirection.AsNormalized();
  upperRotation =
      (CQuaternion(float(std::cos(upperTwist * .5)), twistAxis * float(std::sin(upperTwist * .5))) *
       upperRotation)
          .BuildNormalized();
  CQuaternion forearmRotation =
      (rotateBetween(upperRotation.Transform(forearmRest), forearmDirection) * upperRotation)
          .BuildNormalized();
  // Share a little wrist roll with the forearm instead of putting the
  // entire rotation into the wrist joint. Twist about its own length only;
  // compensate the wrist below so hand tracking/calibration stays exact.
  const auto axis=vec(forearmDirection.AsNormalized());
  const auto from=vec(forearmRotation.Transform(acrossPalm));
  const auto to=vec(root.TransposeRotate(thumbAxis));
  const auto flatFrom=from-axis*ArmIK::Dot(from,axis);
  const auto flatTo=to-axis*ArmIK::Dot(to,axis);
  double wantedTwist=0.;
  if (ArmIK::Length(flatFrom)>.05 && ArmIK::Length(flatTo)>.05) {
    const double angle=std::atan2(ArmIK::Dot(axis,ArmIK::Cross(ArmIK::Unit(flatFrom),ArmIK::Unit(flatTo))),
                                  ArmIK::Dot(ArmIK::Unit(flatFrom),ArmIK::Unit(flatTo)));
    constexpr double limit=20.*3.14159265358979323846/180.;
    wantedTwist=std::clamp(angle*.30,-limit,limit);
  }
  const double twistBlend=1.-std::exp(-std::clamp(double(dt),0.,.1)/.04);
  s.forearmTwist+=float((wantedTwist-s.forearmTwist)*twistBlend);
  forearmRotation=(CQuaternion(float(std::cos(s.forearmTwist*.5f)),
      prime(axis)*float(std::sin(s.forearmTwist*.5f)))*forearmRotation).BuildNormalized();
  pb.Insert(shoulderBone, upperRotation);
  pb.Insert(elbowBone, upperRotation.BuildInverted() * forearmRotation);
  // Both bone lengths follow reach; the hand/finger skeleton stays unscaled.
  pb.Insert(elbowBone, upperRest * (s.armLengthScale*kUpperArmLengthScale));
  pb.Insert(wrist, forearmRest * s.armLengthScale);
  // The wrist, rather than the whole arm, follows the controller's rotation.
  const CQuaternion handInRoot =
      CQuaternion::FromMatrix(root.GetRotation().GetQuickInverse() * handOrientation);
  pb.Insert(wrist, (forearmRotation.BuildInverted() * handInRoot).BuildNormalized());
  // A cosmetic reach limit must never pull a tracked hand away from its
  // controller. The visible forearm is rebuilt at the bounded fitted length
  // below; any remaining gap belongs to the hidden/faded shoulder section.
  const auto wristInRoot=root.TransposeRotate(wristWorld-prime(solved.elbow))*(1.f/modelScale);
  pb.Insert(wrist,forearmRotation.BuildInverted().Transform(wristInRoot));
  data.PortBuildTrackedPose();
  s.transform = root;
#ifdef MP_ENABLE_SMOKE_DRIVER
  if (TestHand() && mgr.GetUpdateFrameIdx() % 120 == 0) {
    const CVector3f actualWrist = root * (data.Pose().GetOffset(wrist) * modelScale);
    const CVector3f actualShoulder =
        root * (data.Pose().GetOffset(shoulderBone) * modelScale);
    if (port::EnvFlag("MP_SMOKE_OFFHAND_REACH")) {
      const float trackedError = (actualWrist - wristWorld).Magnitude() / units;
      PortLog::Write("[offhand-reach-smoke] extension %.4f m tracked wrist error %.6f m\n",
                     reachExtension / units, trackedError);
      if (trackedError > .001f) std::abort();
    }
    PortLog::Write("[vr] arm IK test: wrist error %.6f shoulder error %.6f\n",
                   (actualWrist - prime(solved.wrist)).Magnitude(),
                   (actualShoulder - shoulderWorld).Magnitude());
  }
#endif

  // Store the camera from the same simulation tick as the arm. Using the
  // interpolated world view to draw this cached pose creates locomotion jitter.
  s.simulationView =
      VrRoomScaleCameraTransform(mgr.GetCameraManager(0)->GetSimulationCameraTransform(mgr, true));
  const auto presentationOffset=mgr.GetCameraManager(0)->GetGlobalCameraTranslation(mgr, true);
  s.headInView=s.simulationView.GetQuickInverse()*(head+presentationOffset);
  // Snapshot the finished bones in camera space. Interpolating model-space
  // bones under a separately moving shoulder root makes a stationary tracked
  // wrist wobble during locomotion. Each endpoint now has one consistent frame.
  const unsigned generation=CActor::PortTickGeneration();
  const bool newTick=generation!=s.poseGeneration;
  if (newTick) {
    s.poseHistoryValid=s.poseGeneration!=0 && s.poseGeneration+1==generation;
    s.poseGeneration=generation;
  }
  // Match PortGunRelativePose: render-only camera effects are a shared
  // translation, not movement fed back into the shoulder or elbow solver.
  const auto relative=s.simulationView.GetQuickInverse()*
      CTransform4f::Translate(presentationOffset)*root;
  const auto& finalPose=data.Pose();
  for(const auto& bone : layout.GetBodyPartSegIds()) {
    if(bone.val()>=s.presentedBones.size() || !finalPose.ContainsDataFor(bone)) continue;
    auto& history=s.presentedBones[bone.val()];
    auto current=relative*CTransform4f(finalPose.GetRotation(bone),
                                     finalPose.GetOffset(bone)*modelScale);
    // Remove reflection before quaternion interpolation; restore it when drawn.
    if(s.mirrored) current=current*CTransform4f::Scale(-1.f,1.f,1.f);
    if(newTick) history.previous=history.current;
    if(!s.poseHistoryValid || !history.present) history.previous=current;
    history.current=current;
    history.present=true;
  }
  s.visible = true;
  traceStatus("active");
  if (s.trace.IsOpen()) {
    OpenXRFrameRequest traceRequest{};
    OpenXRLatestFrameRequest(traceRequest);
    const bool headingEvent = headingBefore.turning != s.shoulderHeading.turning ||
                              ArmIK::Dot(headingBefore.forward, s.shoulderHeading.forward) < .5 ||
                              traceRequest.tracking_origin_generation != s.traceGeneration;
    s.traceGeneration = traceRequest.tracking_origin_generation;
    if (s.trace.Sample(tick, headingEvent)) {
      const auto& pose = data.Pose();
      const CVector3f actualShoulder = root * (pose.GetOffset(shoulderBone) * modelScale);
      const CVector3f actualElbow = root * (pose.GetOffset(elbowBone) * modelScale);
      const CVector3f actualWrist = root * (pose.GetOffset(wrist) * modelScale);
      auto j = s.trace.Record("pose", tick);
      j.Key("cannon_support").Bool(s.cannonGrip.attached)
          .Key("cannon_support_blend").Float(s.supportBlend);
      j.Key("sequence")
          .Number(s.trace.poseSequence)
          .Key("dt")
          .Float(dt)
          .Key("head_tracked")
          .Bool(headTracked)
          .Key("synthetic_controller")
          .Bool(TestHand())
          .Key("suit")
          .Number(s.suit)
          .Key("mirrored")
          .Bool(s.mirrored)
          .Key("controller_index")
          .Number(settings.use_right_hand ? 0 : 1)
          .Key("units_per_meter")
          .Float(units)
          .Key("heading_event")
          .Bool(headingEvent);
      TraceTransform(j, "player_transform", player.GetTransform());
      TraceTransform(j, "head_world_pose", CTransform4f(VrHeadViewRotation(camera), head));
      TraceVec(j, "player_position", player.GetTranslation());
      TraceVec(j, "player_eye", player.GetEyePosition());
      TraceVec(j, "head_world", head);
      j.Key("hand_turn_cue_degrees").Number(handMotion * 180. / 3.14159265358979323846);
      j.Key("movement_model")
          .String("primoid_hand_gated")
          .Key("reach_clamp_metres")
          .Number(ArmIK::Length(solved.wrist - vec(wristWorld)) / units);
      j.Key("authored_arm_lengths")
          .Bool(reachExtension < 1.e-7)
          .Key("hidden_upper_arm_extension_metres")
          .Number(reachExtension / units)
          .Key("body_crouch")
          .Bool(s.bodyReference.valid && s.bodyReference.hasHips);
      j.Key("body_skeleton_anchor")
          .Bool(s.bodyReference.valid)
          .Key("body_collar_follow")
          .Bool(s.bodyReference.valid && s.bodyReference.hasCollar)
          .Key("upper_arm_twist_degrees")
          .Number(upperTwist * 180. / 3.14159265358979323846);
      TraceVec(j, "body_reference_shoulder_world", prime(referenceShoulder));
      TraceVec(j, "body_reference_collar_world", prime(referenceCollar));
      TraceVec(j, "torso_gaze_world", torsoGaze);
      TraceVec(j, "torso_up_world", torsoUp);
      TraceVec(j, "gaze_world", gaze);
      TraceVec(j, "head_up_world", headUp);
      TraceTransform(j, "camera", camera);
      TraceTransform(j, "simulation_camera", s.simulationView);
      TraceTransform(j, "grip_world", grip);
      TraceTransform(j, "model_root", root);
      j.Key("calibration").BeginObject();
      TraceVec(j, "position_m",
               CVector3f(settings.offhand_offset_x, settings.offhand_offset_y,
                         settings.offhand_offset_z));
      TraceVec(j, "rotation_degrees",
               CVector3f(settings.offhand_pitch, settings.offhand_yaw, settings.offhand_roll));
      j.Key("shoulder_up_m")
          .Float(settings.offhand_shoulder_up)
          .Key("world_scale")
          .Float(settings.world_scale)
          .EndObject();
      j.Key("heading").BeginObject();
      TraceVec(j, "before",
               CVector3f(float(headingBefore.forward.x), float(headingBefore.forward.y), 0.f));
      TraceVec(j, "after", forward);
      TraceVec(j, "base_forward", bodyForward);
      j.Key("turning_before")
          .Bool(headingBefore.turning)
          .Key("turning_after")
          .Bool(s.shoulderHeading.turning)
          .Key("horizontal_gaze_squared")
          .Float(gaze.GetX() * gaze.GetX() + gaze.GetY() * gaze.GetY())
          .EndObject();
      j.Key("targets").BeginObject();
      TraceVec(j, "shoulder", shoulderWorld);
      TraceVec(j, "elbow", prime(solved.elbow));
      TraceVec(j, "tracked_wrist", wristWorld);
      TraceVec(j, "wrist", prime(solved.wrist));
      TraceVec(j, "pole", pole);
      j.Key("upper_length")
          .Number(solved.upperLength)
          .Key("rest_upper_length")
          .Float(upperRest.Magnitude() * modelScale)
          .Key("rest_forearm_length")
          .Float(forearmRest.Magnitude() * modelScale)
          .Key("forearm_length")
          .Number(solved.forearmLength)
          .EndObject();
      j.Key("posed").BeginObject();
      TraceVec(j, "shoulder", actualShoulder);
      TraceVec(j, "elbow", actualElbow);
      TraceVec(j, "wrist", actualWrist);
      j.Key("wrist_error")
          .Float((actualWrist - prime(solved.wrist)).Magnitude())
          .Key("shoulder_error")
          .Float((actualShoulder - shoulderWorld).Magnitude())
          .EndObject();
      TraceTracking(j);
      s.trace.Write(j.EndObject().Take());
    }
  }
}
void OffhandArm::Render(const CStateManager& mgr, const CActorLights* lights,
                        const CTransform4f* heldView) const {
  const float modelScale=kBaseOffhandModelScale*state->sizeSetting;
  if (!Visible() || !state->model || state->putAway >= 1.f)
    return;
#ifdef MP_ENABLE_SMOKE_DRIVER
  static bool reportedRender = false;
  if (TestHand() && !reportedRender) {
    PortLog::Write("[vr] native off-hand render test: drawing native model\n");
    reportedRender = true;
  }
#endif
  ModelMirrorScope mirror(state->mirrored);
  const CTransform4f drawTransform=state->simulationView;
  float drawArmScale=state->armLengthScale;
  const float interpolation=CCameraManager::GetPresentationInterpolation();
  const bool interpolate=!heldView && state->poseHistoryValid &&
      state->poseGeneration==CActor::PortTickGeneration() &&
      PortOverlay::PoseInterpolation() && interpolation>=0.f && interpolation<1.f;
  if(interpolate) drawArmScale=state->previousArmLengthScale+
      (state->armLengthScale-state->previousArmLengthScale)*interpolation;
  const auto flags=CModelFlags::Normal();
  const auto drawArm=[&](const CModelFlags& pass) {
    // Echo's black world silhouette pass bypasses the tracked pose and
    // discards the fade flags. Keep the held arm on its skinned draw path.
    if (mgr.GetPlayerState(0)->GetActiveVisor(mgr)==CPlayerState::kPV_Echo)
      state->model->Render(CModelData::kWM_Normal,drawTransform,lights,pass);
    else
      state->model->Render(mgr,drawTransform,lights,pass);
  };
  const CTransform4f previousView = CGraphics::GetViewMatrix();
  CGraphics::SetViewPointMatrix(heldView ? *heldView : state->simulationView);
  auto& anim = *state->model->AnimationData();
  const auto& layout = **anim.GetPoseBuilder().CharLayoutInfo();
  const auto boneCount=layout.GetBodyPartSegIds().GetCount();
  if (!state->presentedCache || state->presentedCache->GetElements().size()!=boneCount) {
    state->presentedCache=std::make_unique<CPoseAsTransforms_Linear>(boneCount);
    state->visibleCache=std::make_unique<CPoseAsTransforms_Linear>(boneCount);
  }
  auto& presented=*state->presentedCache;
  for(const auto& bone : layout.GetBodyPartSegIds()) {
    if(bone.val()>=state->presentedBones.size()) continue;
    const auto& history=state->presentedBones[bone.val()];
    if(!history.present) continue;
    auto pose=history.current;
    if(interpolate) {
      CTransform4f blended=CTransform4f::Identity(),current=CTransform4f::Identity();
      if(CActor::PortBlendRigid(history.previous,history.current,interpolation,blended,current))
        pose=blended;
    }
    if(state->mirrored) pose=pose*CTransform4f::Scale(-1.f,1.f,1.f);
    presented.Insert(bone,pose.BuildMatrix3f(),pose.GetTranslation()*(1.f/modelScale));
  }
  const auto modelPoint = [&](CSegId bone) {
    return drawTransform * (presented.GetOffset(bone) * modelScale);
  };
  const CVector3f solvedElbowModel = presented.GetOffset(state->elbowBone);
  const CVector3f wristModel = presented.GetOffset(state->wristBone);
  const CVector3f forearmRest = layout.GetReferenceStanceOffset(state->wristBone) -
                                layout.GetReferenceStanceOffset(state->elbowBone);
  const CVector3f oldForearm = presented.GetRotation(state->elbowBone) *
                             (forearmRest * drawArmScale);
  const auto vec = [](const CVector3f& v) { return ArmIK::Vec{v.GetX(), v.GetY(), v.GetZ()}; };
  // Never slide the visible elbow away from the solved shoulder/upper arm
  // just to preserve a fixed forearm length. That moved it 38 cm in a real log.
  // Keep the tracked wrist and the solved elbow, stretching only the forearm
  // skin along its length; hand size, width and finger bones remain unchanged.
  const CVector3f visibleElbowModel=solvedElbowModel;
  const float visibleForearmScale=(wristModel-visibleElbowModel).Magnitude()/
      std::max(forearmRest.Magnitude(),1e-5f);
  const auto arc = ArmIK::ShortestArc(vec(oldForearm), vec(wristModel - visibleElbowModel));
  const CQuaternion aimRotation(float(arc.w),
                                CVector3f(float(arc.v.x), float(arc.v.y), float(arc.v.z)));
  const CMatrix3f forearmRotation =
      aimRotation.BuildTransform() * presented.GetRotation(state->elbowBone);
  // Stretch only along the forearm axis: armour width and hand size stay put.
  const CVector3f lengthAxis = forearmRest.AsNormalized();
  const auto stretch = [&](const CVector3f& v) {
    return v + lengthAxis * ((visibleForearmScale-1.f)*CVector3f::Dot(lengthAxis,v));
  };
  const CMatrix3f forearmStretch = CTransform4f::FromColumns(
      stretch(CVector3f(1.f,0.f,0.f)),stretch(CVector3f(0.f,1.f,0.f)),
      stretch(CVector3f(0.f,0.f,1.f)),CVector3f::Zero()).BuildMatrix3f();
  const CVector3f visibleElbowWorld = drawTransform * (visibleElbowModel * modelScale);
  // Keep a compact final-skin placement record even when the expensive full
  // bone/XR trace is disabled. Once per two seconds, shared by both eyes.
  // This must describe the visible elbow, not only the pre-render IK result.
  const unsigned placementTick=mgr.GetUpdateFrameIdx();
  if (placementTick-state->lastPlacementLogTick>=120) {
    state->lastPlacementLogTick=placementTick;
    const float units=std::max(GetVrSettings().world_scale,1e-5f);
    const auto relativeHead=[&](const CVector3f& point) {
      return (point*modelScale-state->headInView)*(1.f/units);
    };
    const auto shoulder=relativeHead(presented.GetOffset(state->shoulderBone));
    const auto solvedElbow=relativeHead(solvedElbowModel);
    const auto visibleElbow=relativeHead(visibleElbowModel);
    const auto wrist=relativeHead(wristModel);
    PortLog::Write("[arm-placement] suit=%d mirrored=%d support=%.2f scale=%.3f "
        "head-relative metres: shoulder=(%.3f %.3f %.3f) distance=%.3f "
        "IKelbow=(%.3f %.3f %.3f) visibleElbow=(%.3f %.3f %.3f) "
        "wrist=(%.3f %.3f %.3f)\n",state->suit,int(state->mirrored),
        state->supportBlend,drawArmScale,shoulder.GetX(),shoulder.GetY(),shoulder.GetZ(),
        shoulder.Magnitude(),solvedElbow.GetX(),solvedElbow.GetY(),solvedElbow.GetZ(),
        visibleElbow.GetX(),visibleElbow.GetY(),visibleElbow.GetZ(),
        wrist.GetX(),wrist.GetY(),wrist.GetZ());
  }
#ifdef MP_ENABLE_SMOKE_DRIVER
  if (TestHand() && port::EnvFlag("MP_SMOKE_OFFHAND_CHAIN") && mgr.GetUpdateFrameIdx()%120==0) {
    const auto anatomical=(wristModel-solvedElbowModel).AsNormalized();
    const auto rendered=(wristModel-visibleElbowModel).AsNormalized();
    const auto shoulderRay=(wristModel-presented.GetOffset(state->shoulderBone)).AsNormalized();
    const float alignment=CVector3f::Dot(anatomical,rendered);
    PortLog::Write("[offhand-chain-smoke] rendered IK alignment %.6f shoulder-ray alignment %.6f neck %d\n",
        alignment,CVector3f::Dot(rendered,shoulderRay),int(state->bodyReference.hasNeck));
    if (alignment<.9999f) std::abort();
  }
#endif
  const CVector3f wrist = modelPoint(state->wristBone);
#ifdef MP_ENABLE_SMOKE_DRIVER
  if (TestHand() && port::EnvFlag("MP_SMOKE_OFFHAND_STABILITY")) {
    static CVector3f previous=CVector3f::Zero();
    static bool valid=false;
    const auto local=state->simulationView.GetQuickInverse()*wrist;
    const float error=valid ? (local-previous).Magnitude()/GetVrSettings().world_scale : 0.f;
    if (mgr.GetUpdateFrameIdx()>120 && error>.001f) {
      PortLog::Write("[offhand-stability-smoke] stationary wrist jumped %.6f m\n",error);
      std::abort();
    }
    if (mgr.GetUpdateFrameIdx()%120==0)
      PortLog::Write("[offhand-stability-smoke] camera-relative wrist step %.6f m\n",error);
    previous=local;valid=true;
  }
#endif
  const CVector3f axis = wrist - visibleElbowWorld;
  if (axis.Magnitude() < 1e-5f) {
    CGraphics::SetViewPointMatrix(previousView);
    return;
  }
  // Hide the upper-arm skin independently of how tightly the elbow is bent.
  // Only the skin's global shoulder transform collapses; child transforms,
  // IK, tracking and the persistent pose remain untouched.
  auto& visiblePose=*state->visibleCache;
  for (const auto& bone : layout.GetBodyPartSegIds()) {
    if (!presented.ContainsDataFor(bone)) continue;
    if (bone == state->shoulderBone)
      visiblePose.Insert(bone, CMatrix3f::Scale(1e-4f), visibleElbowModel);
    else if (bone == state->elbowBone)
      visiblePose.Insert(bone, forearmRotation * forearmStretch, visibleElbowModel);
    else
      visiblePose.Insert(bone, presented.GetRotation(bone), presented.GetOffset(bone));
  }
  struct RenderMaskScope {
    CAnimData& data;
    ~RenderMaskScope() {
      data.PortSetRenderPoseOverride(nullptr);
      GXSetClipPlane(GX_FALSE, nullptr);
    }
  } maskScope{anim};
  anim.PortSetRenderPoseOverride(&visiblePose);
  // Keep the forearm, rather than cutting it halfway off. Its rear end
  // dissolves from transparent at the elbow to opaque 45% toward the wrist;
  // the wrist and hand stay opaque. The shader applies a smoothstep alpha band.
  const CVector3f normal = axis * (1.f / (.45f * axis.MagSquared()));
  const CVector3f start = visibleElbowWorld;
  float dissolved = 0.f; // how far the dissolve has moved from the elbow, in its own lengths
  if (state->putAway > 0.f) {
    float reach = 0.f;
    for (const auto& bone : layout.GetBodyPartSegIds()) {
      if (presented.ContainsDataFor(bone))
        reach = std::max(reach, CVector3f::Dot(normal,
            drawTransform * (visiblePose.GetOffset(bone) * modelScale) - start));
    }
    dissolved = state->putAway * (reach + kPastLastBone);
  }
  const CTransform4f& view = CGraphics::GetViewMatrix();
  const f32 fadePlane[4] = {CVector3f::Dot(view.GetColumn(kDX), normal),
                            CVector3f::Dot(view.GetColumn(kDZ), normal),
                            -CVector3f::Dot(view.GetColumn(kDY), normal),
                            CVector3f::Dot(normal, view.GetTranslation() - start) - dissolved};
  // Black inside, as the forearm behind the cannon: the plain model in every visor.
  const auto inside=[&](const CModelFlags& pass) {
    state->model->Render(CModelData::kWM_Normal,drawTransform,nullptr,pass);
  };
  DrawArm(fadePlane,{CColor::Black(),false,false},inside,[&](bool dissolving) {
    drawArm(!dissolving ? flags : CModelFlags::AlphaBlended(CColor::White()).DepthCompareUpdate(true,false));
  });
  anim.PortSetRenderPoseOverride(nullptr);
  GXSetClipPlane(GX_FALSE, nullptr);
  if (state->trace.IsOpen() && state->trace.lastRenderSequence != state->trace.poseSequence) {
    state->trace.lastRenderSequence = state->trace.poseSequence;
    const auto& data = *state->model->GetAnimationData();
    const auto& pose = presented;
    auto j = state->trace.Record("render", mgr.GetUpdateFrameIdx());
    j.Key("source_sequence")
        .Number(state->trace.poseSequence)
        .Key("source_tick")
        .Number(state->trace.poseFrame)
        .Key("interpolation")
        .Float(CCameraManager::GetPresentationInterpolation());
    TraceTransform(j, "world_view", previousView);
    TraceTransform(j, "used_view", state->simulationView);
    TraceTransform(j, "model_root", drawTransform);
    const auto point = [&](CSegId bone) {
      return drawTransform * (pose.GetOffset(bone) * modelScale);
    };
    const CVector3f shoulder = point(state->shoulderBone), elbow = visibleElbowWorld,
                    wrist = point(state->wristBone);
    TraceVec(j, "drawn_shoulder_world", shoulder);
    TraceVec(j, "drawn_elbow_world", elbow);
    TraceVec(j, "drawn_wrist_world", wrist);
    const auto inverse = state->simulationView.GetQuickInverse();
    TraceVec(j, "drawn_shoulder_view", inverse * shoulder);
    TraceVec(j, "drawn_elbow_view", inverse * elbow);
    TraceVec(j, "drawn_wrist_view", inverse * wrist);
    j.Key("forearm_follows_anatomical_ik").Bool(true);
    j.Key("forearm_fade_start")
        .Number(0.)
        .Key("forearm_fade_end")
        .Number(.45)
        .Key("upper_arm_hidden")
        .Bool(true);
    j.Key("model_id")
        .Number(unsigned(data.GetCharacterInfo().GetModelId()))
        .Key("skin_id")
        .Number(unsigned(data.GetCharacterInfo().GetSkinRulesId()))
        .Key("model_scale")
        .Float(modelScale);
    if (state->trace.poseSequence % 4 == 1) {
      j.Key("bones").BeginArray();
      const auto& layout = **data.GetPoseBuilder().CharLayoutInfo();
      for (const auto& bone : layout.GetBodyPartSegIds())
        if (pose.ContainsDataFor(bone)) {
          j.BeginObject().Key("id").Number(unsigned(bone.val()));
          TraceTransform(j, "pose",
                         CTransform4f(visiblePose.GetRotation(bone), visiblePose.GetOffset(bone)));
          j.EndObject();
        }
      j.EndArray();
    }
    TraceTracking(j);
    state->trace.Write(j.EndObject().Take());
  }
  CGraphics::SetViewPointMatrix(previousView);
}
} // namespace PortVr
