#pragma once

// "Compiling shaders 12 / 340" in the game's text (port_game_ui.h), top centre, while the
// startup shader compile runs (the pipeline cache queued before the first frame): after half a
// second, until that queue has drained; shaders met in game later compile without it. Video >
// "Show shader compilation" (PortOverlay::ShowShaderCompilation). From MP1's overlay toast.
namespace PortShaderToast {
// Draws it over whatever the game drew, on the game thread after the IOWin draw.
void Draw();
// The bottom of the count, in fractions of the screen's height from its top, or 0 when it is not up:
// the update and note toasts (port_update_toast.h, port_note_toast.h) go below it.
float Bottom();

// PrimedGun Echoes: the boot's wait for a cold startup compile (port_shader_hold.h). CSplashScreen
// asks at each of its ticks while the opening logos run and holds the logo while this is true; A
// or Start ends it (HoldSkip). The count and the headset's panel add how to skip while it holds.
// The setting wait_for_shaders (PortOverlay::WaitForShaders, MP2_SHADER_HOLD=0|1) turns it off.
bool HoldTick();
void HoldSkip();
bool HoldActive();
// The startup queue loads binaries the driver built before (the Dawn cache finds its lookups)
// rather than compiling: the toasts say "Loading shaders". Any thread.
bool LoadingCached();
} // namespace PortShaderToast
