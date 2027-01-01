// SPDX-License-Identifier: MIT
#include "MetroidPrime/PortScanTarget.hpp"
#include "port_test.h"

int main() {
  using namespace PortScanTarget;
  CHECK_EQ(PhonePickDistance(Pick{}, 0.f, 0.f), -1.f);
  Pick p{1024, 512, 64, 64, -32.f, -32.f, 32.f, 32.f, 0.f};
  CHECK_EQ(PhonePickDistance(p, 0.f, 0.f), 0.f);
  CHECK_EQ(PhonePickDistance(p, 0.125f, 0.f), -1.f);
  CHECK_EQ(PhonePickDistance(p, 0.f, 0.25f), -1.f);
  // Off-centre pointer, above and to the right.
  p.regionLeft = 224.f;
  p.regionTop = -160.f;
  CHECK_EQ(PhonePickDistance(p, 0.5f, 0.5f), 0.f);
  CHECK_EQ(PhonePickDistance(p, 0.5f, -0.5f), -1.f);
  CHECK_EQ(PhonePickDistance(p, 0.53125f, 0.5625f), 512.f);
  // Trilogy excludes the corners of the same capture.
  p.radius = 20.f;
  CHECK_EQ(PhonePickDistance(p, 0.53125f, 0.5625f), -1.f);
  CHECK_EQ(PhonePickDistance(p, 0.53125f, 0.5f), 256.f);
  p.regionLeft = 500.f;
  CHECK_EQ(PhonePickDistance(p, 1.04f, 0.5f), -1.f);
  return PORT_TEST_RESULT();
}
