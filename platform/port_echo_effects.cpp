// SPDX-License-Identifier: MIT
#include "port_echo_effects.h"

#include "Kyoto/Graphics/CColor.hpp"
#include "Kyoto/Graphics/CGX.hpp"
#include "Kyoto/Graphics/CGraphics.hpp"
#include "Kyoto/Graphics/CTexture.hpp"
#include "Kyoto/Particles/CParticleGen.hpp"
#include "MetroidPrime/CActor.hpp"
#include "MetroidPrime/PortEfbCopy.hpp"

#include <vector>

namespace PortEchoEffects {
namespace {

// What an effect takes from the place it is drawn at: the muzzle's are drawn in the cannon's space.
struct SHeldEffect {
  CParticleGen* mEffect;
  CTransform4f mView;
  CTransform4f mModel;
  CGraphics::CProjectionState mProjection;
  float mDepthNear;
  float mDepthFar;
  int mFogMode;
};

bool sHolding = false;
int sFogMode = kRFM_None;
std::vector< SHeldEffect > sHeld;
const CParticleGen* sDrawing = nullptr;

void* sPicture = nullptr;
int sPictureWidth = 0;
int sPictureHeight = 0;

// out = d, plus or minus the mix of a and b by c. `tap`: the picture as this texture coordinate sees
// it, for GX_CC_TEXC, or -1.
void SetStage(int index, GXTevColorArg a, GXTevColorArg b, GXTevColorArg c, GXTevColorArg d,
              GXTevOp op, GXTevRegID out, int tap) {
  const GXTevStageID stage = static_cast< GXTevStageID >(index);
  CGX::SetTevDirect(stage);
  CGX::SetTevKColorSel(stage, GX_TEV_KCSEL_K0);
  CGX::SetTevKAlphaSel(stage, GX_TEV_KASEL_8_8);
  CGX::SetTevColorIn(stage, a, b, c, d);
  CGX::SetTevColorOp(stage, op, GX_TB_ZERO, GX_CS_SCALE_1, true, out);
  CGX::SetTevAlphaIn(stage, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_KONST);
  CGX::SetTevAlphaOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, true, GX_TEVPREV);
  CGX::SetTevOrder(stage, tap < 0 ? GX_TEXCOORD_NULL : static_cast< GXTexCoordID >(tap),
                   tap < 0 ? GX_TEXMAP_NULL : GX_TEXMAP0, GX_COLOR_NULL);
}

// The whole screen, in the current view, with the picture across it.
void DrawScreen() {
  static const GXVtxDescList skDesc[] = {
      {GX_VA_POS, GX_DIRECT},
      {GX_VA_TEX0, GX_DIRECT},
      {GX_VA_NULL, GX_NONE},
  };
  const float width = static_cast< float >(CGraphics::GetViewport().mWidth);
  const float height = static_cast< float >(CGraphics::GetViewport().mHeight);
  CGX::SetVtxDescv(skDesc);
  CGX::Begin(GX_TRIANGLEFAN, GX_VTXFMT0, 4);
  GXPosition3f32(0.f, 0.f, 0.f);
  GXTexCoord2f32(0.f, 0.f);
  GXPosition3f32(0.f, 0.f, height);
  GXTexCoord2f32(0.f, 1.f);
  GXPosition3f32(width, 0.f, height);
  GXTexCoord2f32(1.f, 1.f);
  GXPosition3f32(width, 0.f, 0.f);
  GXTexCoord2f32(1.f, 0.f);
  CGX::End();
}

void DrawBlack() {
  const CViewport& viewport = CGraphics::GetViewport();
  CGraphics::SetFog(kRFM_None, 0.f, 1.f, CColor::Black());
  CGraphics::SetOrtho(0.f, viewport.mWidth, 0.f, viewport.mHeight, -4096.f, 4096.f);
  CGraphics::SetViewPointMatrix(CTransform4f::Identity());
  CGraphics::SetModelMatrix(CTransform4f::Identity());
  CGraphics::SetAlphaCompare(kAF_Always, 0, kAO_Or, kAF_Always, 0);
  CGraphics::SetDepthWriteMode(false, kE_Always, false);
  CGX::SetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_ZERO, GX_LO_CLEAR);
  CGX::SetNumChans(0);
  CGX::SetNumIndStages(0);
  CGX::SetNumTexGens(0);
  CGX::SetNumTevStages(1);
  SetStage(0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_TEV_ADD, GX_TEVPREV, -1);
  GXSetAlphaUpdate(GX_FALSE);
  DrawScreen();
}

} // namespace

void Begin(bool hold) {
  sHeld.clear();
  sHolding = hold;
}

void SetFogMode(int mode) { sFogMode = mode; }

bool Hold(CParticleGen& effect) {
  // An effect drawn as a part of an actor moves with it between two ticks, by a view that is only
  // set while the actor draws. It keeps the game's way.
  if (!sHolding || effect.PortIsVisor() || CActor::PortRenderScopeActive()) {
    return false;
  }
  const SHeldEffect held = {&effect,
                            CGraphics::GetViewMatrix(),
                            CGraphics::GetModelMatrix(),
                            CGraphics::GetProjectionState(),
                            CGraphics::GetDepthNear(),
                            CGraphics::GetDepthFar(),
                            sFogMode};
  sHeld.push_back(held);
  return true;
}

bool Drawing(const CParticleGen& effect) { return sDrawing == &effect; }

bool End() {
  sHolding = false;
  return !sHeld.empty();
}

void DrawPicture() {
  const CTransform4f view(CGraphics::GetViewMatrix());
  const CTransform4f model(CGraphics::GetModelMatrix());
  const CGraphics::CProjectionState projection(CGraphics::GetProjectionState());
  const float depthNear = CGraphics::GetDepthNear();
  const float depthFar = CGraphics::GetDepthFar();
  DrawBlack();
  for (const SHeldEffect& held : sHeld) {
    CGraphics::SetProjectionState(held.mProjection);
    CGraphics::SetDepthRange(held.mDepthNear, held.mDepthFar);
    CGraphics::SetViewPointMatrix(held.mView);
    CGraphics::SetModelMatrix(held.mModel);
    // The visor's fog, white with distance, is there for the world's outlines. Out of reach rather
    // than off, so that the effects keep the pipelines they have.
    CGraphics::SetFog(static_cast< ERglFogMode >(held.mFogMode), 1.0e6f, 2.0e6f, CColor::Black());
    sDrawing = held.mEffect;
    held.mEffect->Render();
  }
  sDrawing = nullptr;
  sHeld.clear();
  CGraphics::SetProjectionState(projection);
  CGraphics::SetDepthRange(depthNear, depthFar);
  CGraphics::SetViewPointMatrix(view);
  CGraphics::SetModelMatrix(model);
  CGraphics::SetFog(kRFM_None, 0.f, 1.f, CColor::Black());

  // As CCubeRenderer::GenerateScreenMipmaps, beside its picture instead of over it.
  const CViewport& viewport = CGraphics::GetViewport();
  sPictureWidth = viewport.mWidth / 2;
  sPictureHeight = viewport.mHeight / 2;
  sPicture = PortEfbCopy::Destination(CGraphics::GetDolphinSpareBuffer(), sPictureWidth,
                                      sPictureHeight, 1);
  GXSetTexCopySrc(viewport.mLeft, viewport.mTop, sPictureWidth * 2, sPictureHeight * 2);
  GXSetTexCopyDst(sPictureWidth, sPictureHeight, GX_CTF_R8, true);
  GXCopyTex(sPicture, false);
  GXPixModeSync();
}

void DrawOutlines(const CColor& color, float tapU, float tapV) {
  GXTexObj texture;
  GXInitTexObj(&texture, sPicture, sPictureWidth, sPictureHeight, GX_TF_I8, GX_CLAMP, GX_CLAMP,
               false);
  GXInitTexObjLOD(&texture, GX_LINEAR, GX_LINEAR, 0.f, 0.f, 0.f, false, false, GX_ANISO_1);
  GXLoadTexObj(&texture, GX_TEXMAP0);
  CTexture::InvalidateTexmap(GX_TEXMAP0);

  const float taps[5][2] = {{tapU, tapV}, {-tapU, -tapV}, {tapU, -tapV}, {-tapU, tapV}, {0.f, 0.f}};
  for (int i = 0; i < 5; ++i) {
    const GXTexMtx mtx = static_cast< GXTexMtx >(GX_TEXMTX0 + 3 * i);
    GXLoadTexMtxImm(CTransform4f::Translate(taps[i][0], taps[i][1], 0.f).GetCStyleMatrix(), mtx,
                    GX_MTX2x4);
    CGX::SetTexCoordGen(static_cast< GXTexCoordID >(i), GX_TG_MTX2x4, GX_TG_TEX0, mtx, false,
                        GX_PTIDENTITY);
  }
  CGX::SetNumTexGens(5);
  CGX::SetNumChans(0);
  CGX::SetNumIndStages(0);
  CGX::SetTevKColor(GX_KCOLOR0, color.GetGXColor());

  // Register 0 becomes the darkest of the four taps. What a point has more than that is an edge.
  int stage = 0;
  SetStage(stage++, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC, GX_TEV_ADD, GX_TEVREG0, 0);
  for (int tap = 1; tap < 4; ++tap) {
    SetStage(stage++, GX_CC_TEXC, GX_CC_ZERO, GX_CC_ZERO, GX_CC_C0, GX_TEV_SUB, GX_TEVPREV, tap);
    SetStage(stage++, GX_CC_CPREV, GX_CC_ZERO, GX_CC_ZERO, GX_CC_C0, GX_TEV_SUB, GX_TEVREG0, -1);
  }
  SetStage(stage++, GX_CC_C0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC, GX_TEV_SUB, GX_TEVPREV, 4);
  SetStage(stage++, GX_CC_ZERO, GX_CC_CPREV, GX_CC_KONST, GX_CC_ZERO, GX_TEV_ADD, GX_TEVPREV, -1);
  CGX::SetNumTevStages(stage);

  CGraphics::SetAlphaCompare(kAF_Always, 0, kAO_Or, kAF_Always, 0);
  CGraphics::SetDepthWriteMode(false, kE_Always, false);
  CGX::SetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_ONE, GX_LO_CLEAR);
  DrawScreen();
}

} // namespace PortEchoEffects
