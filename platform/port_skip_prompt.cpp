// The cinematic skip's prompt as a game box (include/port_skip_prompt.h).
#include "port_skip_prompt.h"

#include "port_overlay.h"
#include "vr/openxr_integration.h"
#include "vr/vr_view.h"

#include "Kyoto/Graphics/CGraphics.hpp"

#include <aurora/gfx.h>
#include <dolphin/gx/GXAurora.h>

namespace PortSkipPrompt {
namespace {
// Never destroyed: a box deleted while the program exits waits on a renderer already gone (its
// models are freed through the render thread). The OS takes it back with everything else.
PortGameUi::Box* sBox = nullptr;
PortGameUi::ScreenRect sRect;
// Draw ran since the last DrawLate.
bool sDrawn = false;

// From the screen's bottom edge to the button, in screen heights: over the cutscene's letterbox, just
// above the edge. In the headset's immersive view there is no letterbox and the edge is low: higher.
constexpr float kBottomMargin = 0.012f;
constexpr float kBottomMarginVr = 0.12f;
// Its size against the game's own. In the headset, that of the Prime 1 port's box, whose frame is
// smaller: text, bracket and button within 4% of it.
constexpr float kScale = 0.75f;
constexpr float kScaleVr = 0.62f;

float Alpha() {
  return PortOverlay::SkipPromptBox() && !Unavailable() ? PortOverlay::SkipConfirmAlpha() : 0.f;
}
} // namespace

void Draw() {
  sDrawn = true;
  const float alpha = Alpha();
  if (alpha <= 0.f) {
    sRect = PortGameUi::ScreenRect{};
    return;
  }
  if (sBox == nullptr) {
    // The scan box's line, no fill, at the bottom.
    sBox = new PortGameUi::Box(PortGameUi::BoxSpec{
        .style = PortGameUi::Style::Scan,
        .fill = PortGameUi::Fill::None,
        .text = "Skip cutscene?",
        .scale = PortVr::OpenXRIsRunning() ? kScaleVr : kScale,
        .placement = {PortGameUi::Anchor::Bottom, 0.f, kBottomMargin},
    });
  }
  sBox->SetAlpha(alpha);
  // PortVr: in the immersive view it stands on the message boxes' screen, held where the head faced
  // when it came up (or floating), as the Prime 1 port's. Its depth window is the nearest there is:
  // the world was drawn this frame.
  const bool immersive = PortVr::VrImmersive();
  sBox->SetPlacement({PortGameUi::Anchor::Bottom, 0.f, immersive ? kBottomMarginVr : kBottomMargin});
  if (immersive) {
    const float depthNear = CGraphics::GetDepthNear();
    const float depthFar = CGraphics::GetDepthFar();
    AuroraSetStereoDrawRoute(PortVr::VrFloatingHud() ? AURORA_STEREO_ROUTE_FLOATING_HUD
                                                     : AURORA_STEREO_ROUTE_ANCHORED_SCREEN);
    CGraphics::SetDepthRange(0.f, 0.f);
    sBox->Draw();
    CGraphics::SetDepthRange(depthNear, depthFar);
    AuroraSetStereoDrawRoute(AURORA_STEREO_ROUTE_WORLD);
  } else {
    sBox->Draw();
  }
  sRect = sBox->LastRect();
}

bool Shown() { return Alpha() > 0.f; }

void DrawLate() {
  if (!sDrawn) {
    Draw();
  }
  sDrawn = false;
}

PortGameUi::ScreenRect LastRect() { return sRect; }

bool Unavailable() { return sBox != nullptr && sBox->Failed(); }
} // namespace PortSkipPrompt
