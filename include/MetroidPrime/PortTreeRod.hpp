#ifndef _PORTTREEROD
#define _PORTTREEROD

#ifdef TARGET_PC
#include "Kyoto/Graphics/CColor.hpp"
#include "Kyoto/Graphics/CGraphics.hpp"
#include "Kyoto/Math/CMath.hpp"
#include "Kyoto/Math/CVector3f.hpp"

#include "rstl/math.hpp"

// PrimedGun Echoes: in the headset, the lines between the nodes of the pause menu's data network are
// round rods. The game's own are two pixels wide at any distance: in 3D they shimmer with every
// movement of the head. A rod is thicker the nearer it is. It is lit from the eye: dark along its
// edges (`edge` of its color), with a shine along its middle. The caller sets the blend mode.
inline void PortDrawTreeRod(const CVector3f& from, const CVector3f& to, const CColor& colorFrom,
                            const CColor& colorTo, float radius, float edge, const CVector3f& eye) {
  const int kSides = 8;
  if (!(to - from).CanBeNormalized()) {
    return;
  }
  // Only the half that faces the eye. Its middle is where the eye is, seen from the rod's axis: the
  // same all along it.
  const CVector3f along = (to - from).AsNormalized();
  CVector3f toward = eye - from;
  toward -= CVector3f::Dot(toward, along) * along;
  if (toward.MagSquared() <= radius * radius) {
    return; // seen from its end
  }
  toward = toward.AsNormalized();
  const CVector3f side = CVector3f::Cross(along, toward);
  const CVector3f ends[2] = {from, to};
  const CColor* const colors[2] = {&colorFrom, &colorTo};
  CGraphics::StreamBegin(kP_TriangleStrip);
  for (int i = 0; i <= kSides; ++i) {
    const float angle = M_PIF * (float(i) / float(kSides) - 0.5f);
    const float facing = CMath::FastCosR(angle);
    const CVector3f out = facing * toward + CMath::FastSinR(angle) * side;
    const float round = facing * facing;
    const float light = edge + (0.8f - edge) * round;
    for (int end = 0; end < 2; ++end) {
      const CColor& color = *colors[end];
      const float shine =
          0.35f * round * round * round * round *
          rstl::max_val(color.GetRed(), rstl::max_val(color.GetGreen(), color.GetBlue()));
      CGraphics::StreamColor(CColor(rstl::min_val(1.f, color.GetRed() * light + shine),
                                    rstl::min_val(1.f, color.GetGreen() * light + shine),
                                    rstl::min_val(1.f, color.GetBlue() * light + shine),
                                    color.GetAlpha()));
      CGraphics::StreamVertex(ends[end] + radius * out);
    }
  }
  CGraphics::StreamEnd();
}
#endif

#endif // _PORTTREEROD
