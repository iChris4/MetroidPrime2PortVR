// SPDX-License-Identifier: MIT
#pragma once

class CColor;
class CParticleGen;

// PortVr: the Echo Visor's own effects, the only ones it shows: a shot and the rings behind it, the
// rings of a hit, the muzzle's. The game draws them into the picture whose outlines it then takes
// (CCubeRenderer::DrawScreenFilter), and that filter marks a bright thing on both sides of its edge's
// place and not at it: a small one twice. On the TV the two marks nearly touch; in the headset one
// shot reads as two that part on the way.
//
// So with the headset on they are held back while the world is drawn. Then they get a picture of
// their own, and outlines that lie on them: a ring is traced along its two edges, and a thing too
// small to have an inside is one mark, where it is.
namespace PortEchoEffects {

// Starts holding effects back, or with `hold` false draws them as the game does.
void Begin(bool hold);

// The fog (ERglFogMode) that effects are drawn in from here on.
void SetFogMode(int mode);

// Asked by an effect about to draw something of its own. True: it is drawn later, not now.
bool Hold(CParticleGen& effect);

// True while this held effect is drawn. Those it spawned have been held on their own account.
bool Drawing(const CParticleGen& effect);

// Stops holding. True if there is anything to draw.
bool End();

// Draws the held effects, white on black, behind what stands in front of them, and copies that to a
// picture of half the size. The colors on the screen are lost, its alpha is kept.
void DrawPicture();

// Adds the outlines of that picture to the screen. `tapU` and `tapV`: the outlines' width as a part
// of the picture. Expects the screen's own view and leaves the depth test off.
void DrawOutlines(const CColor& color, float tapU, float tapV);

} // namespace PortEchoEffects
