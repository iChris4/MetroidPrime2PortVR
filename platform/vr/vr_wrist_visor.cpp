// SPDX-License-Identifier: GPL-3.0-or-later
#include "vr/vr_wrist_visor.h"
#include "vr/vr_view.h"
#include "vr/vr_pad.h"
#include "vr/vr_settings.h"
#include "GuiSys/CGuiModel.hpp"
#include "Kyoto/Graphics/CGraphics.hpp"
#include "Kyoto/Graphics/CModel.hpp"
#include "Kyoto/Graphics/CModelFlags.hpp"
#include "Kyoto/Graphics/CTexture.hpp"
#include "MetaRender/CCubeRenderer.hpp"
#include "Kyoto/Math/CQuaternion.hpp"
#include "MetroidPrime/CStateManager.hpp"
#include "MetroidPrime/CCameraManager.hpp"
#include "MetroidPrime/Cameras/CGameCamera.hpp"
#include "MetroidPrime/Player/CPlayer.hpp"
#include "MetroidPrime/Player/CPlayerGun.hpp"
#include "Kyoto/Graphics/CGX.hpp"
#include "Kyoto/Math/CRelAngle.hpp"
#include "MetroidPrime/Player/CPlayerState.hpp"
#include "MetroidPrime/Tweaks/CTweakGuiColors.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include "port_log.h"
#ifdef MP_ENABLE_SMOKE_DRIVER
#include "port_env.h"
#endif

namespace PortVr {
namespace {
// Retain HUD assets; registered widget pointers are cleared by CGuiModel destruction.
CGuiModel* s_widgets[2][4]{};
}
void VrWristCaptureModels(CGuiModel* const* icons, CGuiModel* const* frames) noexcept {
  for (int i=0;i<4;++i) { s_widgets[0][i]=icons[i]; s_widgets[1][i]=frames[i]; }
}
void VrWristForgetModel(const CGuiModel* widget) noexcept {
    for (auto& layer : s_widgets) for (auto*& current : layer)
        if (current == widget) current = nullptr;
}
namespace {
CTransform4f s_panel = CTransform4f::Identity();
screen_math::Pose s_follow;
bool s_panelValid = false, s_panelReported = false;
float s_units = 1.f;
std::chrono::steady_clock::time_point s_followTime;
void FlatStates() {
    CGraphics::DisableAllLights();
    CGX::SetNumTexGens(0);
    CGX::SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    CGraphics::SetTevOp(kTS_Stage0, CGraphics::kEnvPassthru);
    CGraphics::SetAlphaCompare(kAF_Always, 0, kAO_And, kAF_Always, 0);
    CGraphics::SetBlendMode(kBM_Blend, kBF_SrcAlpha, kBF_InvSrcAlpha, kLO_Clear);
    CGraphics::SetDepthWriteMode(true, kE_LEqual, false);
}
// Rasterize at the original HUD icon resolution, then use the same linear
// texture filtering. Thin vector strokes looked much sharper than retail icons.
// Process-lifetime HUD assets, like s_models: no game-heap teardown after GX exits.
CTexture* s_glyphs[2]{};
CTexture& GlyphTexture(int slot) {
    int width=32,height=32;
    CGuiModel::PortIconLayer layer{};
    if (s_widgets[0][0] && s_widgets[0][0]->PortIconLayers(&layer,1)>0 && layer.tex) {
      // Echoes packs the visor icons into individual cells of one atlas.
      float u0=layer.uv[0][0],u1=u0,v0=layer.uv[0][1],v1=v0;
      for (const auto& uv:layer.uv) {
        u0=std::min(u0,uv[0]); u1=std::max(u1,uv[0]);
        v0=std::min(v0,uv[1]); v1=std::max(v1,uv[1]);
      }
      width=int(std::lround((u1-u0)*layer.tex->GetWidth()));
      height=int(std::lround((v1-v0)*layer.tex->GetHeight()));
    }
    width=std::clamp((width+3)&~3,8,128); height=std::clamp((height+3)&~3,8,128);
    auto& texture=s_glyphs[slot-QuickPanel::MapSlot];
    if (texture && texture->GetWidth()==width && texture->GetHeight()==height) return *texture;
    delete texture;
    texture=new CTexture(kTF_IA8,short(width),short(height),1);
    auto* pixels=static_cast<unsigned char*>(texture->GetBitMapData(0));
    const auto segment=[](float x,float y,float ax,float ay,float bx,float by) {
        const float dx=bx-ax,dy=by-ay;
        const float t=std::clamp(((x-ax)*dx+(y-ay)*dy)/(dx*dx+dy*dy),0.f,1.f);
        return std::hypot(x-ax-t*dx,y-ay-t*dy)<.032f;
    };
    for (int y=0;y<height;++y) for (int x=0;x<width;++x) {
        int coverage=0;
        for (int sy=0;sy<4;++sy) for (int sx=0;sx<4;++sx) {
            const float u=(x+(sx+.5f)/4.f)/width, v=(y+(sy+.5f)/4.f)/height;
            bool ink=false;
            if (slot==QuickPanel::PauseSlot) {
                ink=v>.14f && v<.86f && ((u>.22f && u<.37f)||(u>.63f && u<.78f));
            } else {
                constexpr float points[8][2]={{.12f,.18f},{.37f,.26f},{.63f,.14f},{.88f,.22f},
                    {.88f,.82f},{.63f,.74f},{.37f,.86f},{.12f,.78f}};
                for (int i=0;i<8;++i) ink=ink||segment(u,v,points[i][0],points[i][1],points[(i+1)%8][0],points[(i+1)%8][1]);
                ink=ink||segment(u,v,.37f,.26f,.37f,.86f)||segment(u,v,.63f,.14f,.63f,.74f);
            }
            coverage+=ink;
        }
        const int texel=((y/4)*(width/4)+x/4)*16+(y%4)*4+x%4;
        pixels[texel*2]=static_cast<unsigned char>(coverage*255/16); // IA8: alpha, intensity
        // Match the visor atlas foreground intensity before applying the shared tint.
        pixels[texel*2+1]=204;
    }
    texture->UnLock();
    PortLog::Write("[quick-panel] %s icon: %dx%d, matching HUD resolution\n",slot==4?"map":"pause",width,height);
    return *texture;
}
CColor PanelTint(bool dark, bool frame, bool hover) {
    const auto base=dark ? (frame ? CColor(.72f,.94f,1.f,1.f) : CColor(.08f,.24f,.39f,1.f))
                         : CColor(.32f,.72f,1.f,1.f);
    return hover ? CColor::Lerp(base,CColor::White(),.25f) : base;
}
void DrawButton(const CTransform4f& xf, const CColor& tint, bool owned, int slot) {
    CGraphics::SetModelMatrix(xf);
    FlatStates();
    GlyphTexture(slot).Load(GX_TEXMAP0,CTexture::kCM_Clamp);
    CGraphics::SetTevOp(kTS_Stage0,CGraphics::kEnvModulate);
    CGraphics::StreamBegin(kP_Triangles);
    // Retail icon foregrounds blend softly into their pale-blue backing.
    CGraphics::StreamColor(tint.WithAlphaOf(owned?1.f:.22f));
    constexpr float vertices[6][4]={{-.022f,-.022f,0.f,1.f},{.022f,-.022f,1.f,1.f},
        {.022f,.022f,1.f,0.f},{-.022f,-.022f,0.f,1.f},{.022f,.022f,1.f,0.f},{-.022f,.022f,0.f,0.f}};
    for (const auto& v:vertices) {
        CGraphics::StreamTexcoord(v[2],v[3]);
        CGraphics::StreamVertex(CVector3f(v[0],-.002f,v[1]));
    }
    CGraphics::StreamEnd();
}
void RefreshPanelWorld(const CStateManager& mgr) {
    auto tracking=CQuaternion(s_follow.orientation[3],s_follow.orientation[0],
        s_follow.orientation[1],s_follow.orientation[2]).BuildTransform4f();
    tracking.SetTranslation(CVector3f(s_follow.position[0],s_follow.position[1],s_follow.position[2]));
    const auto camera=mgr.GetCameraManager(0)->GetSimulationCameraTransform(mgr, true);
    const auto trackingWorld=VrHeadFollowingTrackingToWorld(*mgr.GetPlayer(0),camera);
    s_panel=trackingWorld*tracking*
        CTransform4f::Translate(0.f,-.08f,-.5f)*CTransform4f::RotateX(CRelAngle::FromDegrees(-90.f));
    s_units=s_panel.GetRight().Magnitude();
    if (!(s_units>.0001f)) { s_panelValid=false; return; }
    s_panel=s_panel*CTransform4f::Scale(1.f/s_units);
}

}
bool VrLateScanViewmodels(const CStateManager& mgr) noexcept {
    bool enabled = VrImmersive();
#ifdef MP_ENABLE_SMOKE_DRIVER
    enabled = enabled || port::EnvFlag("MP_SMOKE_QUICK_PANEL") || port::EnvFlag("MP_SMOKE_OFFHAND");
#endif
    return enabled && mgr.GetPlayer(0) && mgr.GetPlayerState() && mgr.GetCameraManager(0) &&
        !mgr.GetCameraManager(0)->IsInCinematicCamera() && !mgr.GetInMapScreen() &&
        mgr.GetPlayer(0)->GetDeathTime()==0.f &&
        mgr.GetPlayer(0)->GetCameraState()==CPlayer::kCS_FirstPerson &&
        mgr.GetPlayer(0)->GetMorphballTransitionState()==CPlayer::kMS_Unmorphed &&
        mgr.GetPlayerState()->GetActiveVisor(mgr)==CPlayerState::kPV_Scan;
}
bool VrQuickPanelUpdate(const CStateManager& mgr, bool open) noexcept {
    const auto snapshot = OpenXRGetInputSnapshot();
    screen_math::Pose head{snapshot.head_pose.position, snapshot.head_pose.orientation};
    if (!open || !VrImmersive() || !snapshot.runtime_active || !snapshot.head_pose.valid ||
        !mgr.GetPlayer(0) || !mgr.GetCameraManager(0) || !screen_math::NormalizePose(head)) {
        s_panelValid = false;
        s_panelReported = false;
        return false;
    }
    const auto now = std::chrono::steady_clock::now();
    const float dt = s_panelValid ? std::clamp(std::chrono::duration<float>(now-s_followTime).count(),0.f,.1f) : 0.f;
    s_followTime = now;
    if (!s_panelValid) s_follow = head;
    else {
        const float t = 1.f - std::exp(-dt / .15f);
        float dot = 0.f;
        for (int i=0;i<4;++i) dot += s_follow.orientation[i]*head.orientation[i];
        for (int i=0;i<3;++i) s_follow.position[i] += t*(head.position[i]-s_follow.position[i]);
        for (int i=0;i<4;++i) s_follow.orientation[i] += t*((dot<0.f ? -1.f:1.f)*head.orientation[i]-s_follow.orientation[i]);
        screen_math::NormalizePose(s_follow);
    }
    RefreshPanelWorld(mgr);
    if (!(s_units>.0001f)) return false;
    s_panelValid = true;
    return true;
}
int VrQuickPanelHover(const CStateManager& mgr) noexcept {
    if (!s_panelValid || !mgr.GetPlayer(0) || !mgr.GetPlayer(0)->GetPlayerGun()) return -1;
    CVector3f tip = CVector3f::Zero();
    if (!mgr.GetPlayer(0)->GetPlayerGun()->PortOffhandIndexTip(tip)) {
        // Also usable with the visible off-hand disabled: estimate an extended
        // index tip from its grip pose. Never fall back from a lost tracked arm.
        if (GetVrSettings().offhand_arm) return -1;
        const auto snapshot = OpenXRGetInputSnapshot();
        const auto& hand = snapshot.controllers[GetVrSettings().use_right_hand ? 0 : 1];
        screen_math::Pose pose{hand.grip_pose.position,hand.grip_pose.orientation};
        if (!hand.connected || !hand.grip_pose.valid || !screen_math::NormalizePose(pose)) return -1;
        const auto offset = screen_math::Rotate(pose.orientation,{0.f,.025f,-.085f});
        const auto camera = mgr.GetCameraManager(0)->GetSimulationCameraTransform(mgr, true);
        tip = VrTrackingToWorldTransform(*mgr.GetPlayer(0),camera) *
            CVector3f(pose.position[0]+offset[0],pose.position[1]+offset[1],pose.position[2]+offset[2]);
    }
    const auto local = s_panel.GetQuickInverse() * tip;
    const float units = s_units;
    if (units <= 0.f) return -1;
    return QuickPanel::Hover({local.GetX()/units,local.GetY()/units,local.GetZ()/units});
}
void VrWristVisorDraw(const CStateManager& mgr) noexcept {
    auto state = GetVrPadState();
    bool synthetic = false;
#ifdef MP_ENABLE_SMOKE_DRIVER
    synthetic = port::EnvFlag("MP_SMOKE_QUICK_PANEL");
    if (synthetic && mgr.GetPlayer(0) && mgr.GetCameraManager(0)) {
        s_units = GetVrSettings().world_scale;
        s_panel = mgr.GetCameraManager(0)->GetSimulationCameraTransform(mgr, true) *
            CTransform4f::Translate(-.10f*s_units,.5f*s_units,.04f*s_units);
        if (port::EnvFlag("MP_SMOKE_QUICK_PANEL_MOTION")) {
            s_follow={};
            RefreshPanelWorld(mgr);
            if (mgr.GetUpdateFrameIdx()%60==0) {
                const auto local=mgr.GetCameraManager(0)->GetSimulationCameraTransform(mgr, true).GetQuickInverse()*s_panel;
                PortLog::Write("[quick-panel-motion] tick %u relative %.6f %.6f %.6f\n",mgr.GetUpdateFrameIdx(),local.Get03(),local.Get13(),local.Get23());
            }
        }
        s_panelValid = state.wrist_visible = true;
        state.wrist_owned = 15;
        state.wrist_hover = port::EnvFlag("MP_SMOKE_PANEL_IDLE") ? -1 : 4;
    }
#endif
    if ((!VrImmersive() && !synthetic) || !s_panelValid || !state.wrist_visible ||
        !mgr.GetPlayer(0) || !mgr.GetCameraManager(0)) return;
    // Pad input runs before simulation advances. Rebase the tracking-space
    // panel against this draw's simulation camera, just like the tracked hands.
    // Never interpolate world locomotion into a head-following UI transform.
    if (!synthetic) RefreshPanelWorld(mgr);
    if (!s_panelValid) return;
    const float units = s_units;
    const auto oldModel = CGraphics::GetModelMatrix();
    const auto oldView = CGraphics::GetViewMatrix();
    const auto oldProjection = CGraphics::GetProjectionState();
    const float oldNear = CGraphics::GetDepthNear(), oldFar = CGraphics::GetDepthFar();
    // The hands use the gun interval [1/32,1/8]. Draw behind their depth,
    // never in the HUD interval, so neither visor icons nor glyphs cover them.
    CGraphics::SetDepthRange(1.f/8.f,1.f);
    const auto& gameCamera = *mgr.GetCameraManager(0)->GetCurrentCamera(mgr, true);
#ifdef MP_ENABLE_SMOKE_DRIVER
    static bool logged = false;
    if (synthetic && !logged) {
        const auto rel = mgr.GetCameraManager(0)->GetSimulationCameraTransform(mgr, true).GetQuickInverse()*s_panel;
        std::fprintf(stderr,"[quick-panel] fov %.3f aspect %.3f near %.3f units %.3f relative %.3f %.3f %.3f\n",gameCamera.GetRenderFov(),gameCamera.GetAspectRatio(),gameCamera.GetNearClipDistance(),units,rel.Get03(),rel.Get13(),rel.Get23());
        logged=true;
    }
#endif
    CGraphics::SetPerspective(gameCamera.GetRenderFov(),gameCamera.GetAspectRatio(),
        gameCamera.GetNearClipDistance(),gameCamera.GetFarClipDistance());
    CGraphics::SetViewPointMatrix(VrRoomScaleCameraTransform(
        mgr.GetCameraManager(0)->GetSimulationCameraTransform(mgr, true)));
    if (!s_panelReported) {
        const auto relative = CGraphics::GetViewMatrix().GetQuickInverse()*s_panel;
        PortLog::Write("[quick-panel] drawing: units %.3f, camera-relative centre %.3f %.3f %.3f, hover %d\n",
            units,relative.Get03(),relative.Get13(),relative.Get23(),state.wrist_hover);
        s_panelReported = true;
    }
    CGraphics::SetFog(kRFM_None,0.f,1.f,CColor::Black());
    CGraphics::SetCullMode(kCM_None);
    bool dark=mgr.GetPlayerState()->GetActiveVisor(mgr)==CPlayerState::kPV_Dark;
#ifdef MP_ENABLE_SMOKE_DRIVER
    if (synthetic && port::EnvFlag("MP_SMOKE_QUICK_PANEL_DARK")) dark=true;
#endif
    for (int i=0;i<6;++i) {
        const bool owned = i>=4 || (state.wrist_owned & (1u<<WristVisor::VisorForSlot[i]));
        const auto& center = QuickPanel::Centers[i];
        const auto button = s_panel * CTransform4f::Translate(center[0]*units,0.f,center[2]*units);
        const int visor = i<4 ? WristVisor::VisorForSlot[i] : 0;
        const float buttonScale=units*(state.wrist_hover==i ? 1.12f:1.f);
        if (dark && owned) {
            // Mask bright world details behind the translucent HUD frames.
            CGraphics::SetModelMatrix(button*CTransform4f::Scale(buttonScale));
            FlatStates();
            CGraphics::StreamBegin(kP_Triangles);
            CGraphics::StreamColor(CColor(.015f,.03f,.07f,.88f));
            constexpr float r=.026f;
            constexpr float corners[][2]={{-r,-r},{r,-r},{r,r},{-r,-r},{r,r},{-r,r}};
            for (const auto& v:corners) CGraphics::StreamVertex(CVector3f(v[0],.002f,v[1]));
            CGraphics::StreamEnd();
        }
        // The same unflattened frame and icon models as the old wristband.
        // Map and Pause share its frame, with distinct raised glyphs inside.
        for (int layer=1;layer>=0;--layer) {
            if (i>=4 && layer==0) continue;
            auto* widget = s_widgets[layer][visor];
            CAABox bounds = CAABox::MakeNullBox();
            if (!widget || !widget->PortGetBounds(bounds)) continue;
            const auto size = bounds.GetMaxPoint()-bounds.GetMinPoint();
            const float extent = std::max(size.GetX(),size.GetZ());
            if (extent<.00001f) continue;
            const auto middle = (bounds.GetMinPoint()+bounds.GetMaxPoint())*.5f;
            const float scale = (layer==0 ? .044f:.066f)*units/extent*
                (state.wrist_hover==i ? 1.12f:1.f);
            // Do not inherit a live HUD widget's selected-visor fade/flash.
            // Every owned action gets the same lit square, including Map/Pause.
            const auto tint=PanelTint(dark,layer==1,state.wrist_hover==i);
            widget->PortDrawWrist(button*CTransform4f::Translate(0.f,layer==0 ? -.002f*units:0.f,0.f)*
                CTransform4f::Scale(scale)*CTransform4f::Translate(-middle),owned?1.f:.22f,true,&tint);
        }
        if (i>=4) DrawButton(button*CTransform4f::Scale(buttonScale),PanelTint(dark,false,state.wrist_hover==i),owned,i);
    }
    CGraphics::SetModelMatrix(oldModel);
    CGraphics::SetViewPointMatrix(oldView);
    CGraphics::SetProjectionState(oldProjection);
    CGraphics::SetDepthRange(oldNear,oldFar);
    CGraphics::SetDepthWriteMode(true,kE_LEqual,true);
    CGraphics::SetCullMode(kCM_Front);
}
} // namespace PortVr
