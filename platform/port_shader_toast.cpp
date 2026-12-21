// The startup shader compile's count as a game box (include/port_shader_toast.h).
#include "port_shader_toast.h"

#include "port_game_ui.h"
#include "port_log.h"
#include "port_overlay.h"
#include "port_shader_hold.h"
#include "port_shaders_ready.h"

#include <aurora/gfx.h>

#if defined(MP_ENABLE_OPENXR)
#include "vr/openxr_integration.h"
#endif

#include <chrono>
#include <cstdio>
#include <utility>

namespace PortShaderToast {
namespace {
// Not a unique_ptr (see port_game_ui.h: one deleted while the program exits hangs it); freed once
// the startup compile is done. Text, as the launch hint is: it only draws once its shaders are, and the font's are among the first compiled.
PortGameUi::Text* sText = nullptr;
// The second line while the boot waits for the compile (HoldTick).
PortGameUi::Text* sHint = nullptr;
PortShaderHold::Decider sHold;
bool sHoldSkip = false;
bool sStartupDone = false;
bool sQueued = false;
std::chrono::steady_clock::time_point sQueuedSince;
uint32_t sBase = 0; // createdPipelines when the compile was first seen

// PrimedGun Echoes: while the headset runs, its own panel shows the compile (vr/vr_menu.cpp), so
// this count is not drawn under it (the user's choice, 2026-11-24).
bool HiddenInHeadset() {
#if defined(MP_ENABLE_OPENXR)
  return PortVr::OpenXRIsRunning();
#else
  return false;
#endif
}
} // namespace

bool HoldTick() {
  using PortShaderHold::State;
  if (sHold.state() == State::Released) {
    return false;
  }
  const AuroraStats* stats = aurora_get_stats();
  if (stats == nullptr) {
    return false;
  }
  const double now =
      std::chrono::duration< double >(std::chrono::steady_clock::now().time_since_epoch()).count();
  const State before = sHold.state();
  uint64_t cacheHits = 0;
  uint64_t cacheMisses = 0;
  aurora_get_dawn_cache_lookups(&cacheHits, &cacheMisses);
  // No front-end pause of background builds in this port: nothing holds them back.
  const State state = sHold.Update(now, stats->createdPipelines, stats->queuedPipelines,
                                   std::exchange(sHoldSkip, false), PortOverlay::WaitForShaders(), false,
                                   cacheHits, cacheMisses);
  if (state != before) {
    if (state == State::Holding) {
      PortLog::Write("port: shader hold: %u pipelines queued, about %.0f s at the measured rate; the boot waits\n",
                     stats->queuedPipelines, sHold.eta());
    } else if (before == State::Holding) {
      PortLog::Write("port: shader hold: released after %.1f s (%s), %u pipelines still queued\n",
                     now - sHold.holdStart(), PortShaderHold::ReleaseName(sHold.released()),
                     stats->queuedPipelines);
    } else {
      PortLog::Write("port: shader hold: not needed (%s, %u pipelines queued)\n",
                     PortShaderHold::ReleaseName(sHold.released()), stats->queuedPipelines);
    }
  }
  return state == State::Holding;
}

void HoldSkip() {
  if (sHold.state() == PortShaderHold::State::Holding) {
    sHoldSkip = true;
  }
}

bool HoldActive() { return sHold.state() == PortShaderHold::State::Holding; }

bool LoadingCached() {
  uint64_t hits = 0;
  uint64_t misses = 0;
  aurora_get_dawn_cache_lookups(&hits, &misses);
  return PortShaderHold::Decider::IsWarm(hits, misses);
}

void Draw() {
  const AuroraStats* stats = aurora_get_stats();
  // PrimedGun: the startup compile's end, for the launchers (port_shaders_ready.h).
  if (stats != nullptr) {
    PortShadersReady::Tick(stats->queuedPipelines, stats->createdPipelines);
  }
  if (stats != nullptr && stats->queuedPipelines == 0) {
    sStartupDone = true;
    delete sText;
    sText = nullptr;
    delete sHint;
    sHint = nullptr;
  }
  if (!PortOverlay::ShowShaderCompilation() || stats == nullptr || sStartupDone ||
      HiddenInHeadset()) {
    return;
  }
  const auto now = std::chrono::steady_clock::now();
  if (!sQueued) {
    sQueued = true;
    sQueuedSince = now;
    sBase = stats->createdPipelines;
  }
  if (now - sQueuedSince < std::chrono::milliseconds(500)) {
    return;
  }
  const uint32_t done = stats->createdPipelines >= sBase ? stats->createdPipelines - sBase : 0;
  const uint32_t total = done + stats->queuedPipelines;
  char text[64];
  // Binaries the driver built before only load (port_shader_hold.h).
  std::snprintf(text, sizeof(text), "%s shaders %u / %u", LoadingCached() ? "Loading" : "Compiling", done, total);
  if (sText == nullptr) {
    sText = new PortGameUi::Text(PortGameUi::TextSpec{
        .text = text,
        .scale = 0.55f,
        .placement = {PortGameUi::Anchor::Top, 0.f, 0.025f},
    });
    sText->SetAlpha(1.f);
  }
  sText->SetText(text);
  sText->Draw();
  if (HoldActive()) {
    if (sHint == nullptr) {
      const PortGameUi::ScreenRect rect = sText->LastRect();
      sHint = new PortGameUi::Text(PortGameUi::TextSpec{
          .text = "Press A or Start to play now",
          .scale = 0.45f,
          .placement = {PortGameUi::Anchor::Top, 0.f, (rect.valid ? rect.y1 : 0.06f) + 0.01f},
      });
      sHint->SetAlpha(1.f);
    }
    sHint->Draw();
  }
}

float Bottom() {
  if (sText == nullptr || HiddenInHeadset()) {
    return 0.f;
  }
  const PortGameUi::ScreenRect rect = (sHint != nullptr && HoldActive()) ? sHint->LastRect() : sText->LastRect();
  return rect.valid ? rect.y1 : 0.f;
}
} // namespace PortShaderToast
