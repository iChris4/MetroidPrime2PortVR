// Which creature of a swarm stands for it as a target (platform/include/vr/vr_swarm_lock.h).

#include "vr/vr_swarm_lock.h"

#include <cstdio>
#include <cstdlib>
#include <set>
#include <vector>

namespace {
using PortVr::LookScan::Vec3;
using PortVr::SwarmLock::Query;

void Check(bool condition, const char* what) {
  if (!condition) {
    std::fprintf(stderr, "vr swarm lock regression failed: %s\n", what);
    std::abort();
  }
}

struct Bat {
  Vec3 place;
  bool alive = true;
  bool hidden = false;
};

struct Swarm {
  std::vector< Bat > bats;
  int sightTests = 0;

  int Pick(Query query) {
    query.count = static_cast< int >(bats.size());
    sightTests = 0;
    return PortVr::SwarmLock::Pick(
        query,
        [&](int i, Vec3& point) {
          point = bats[i].place;
          return bats[i].alive;
        },
        [&](const Vec3& point) {
          ++sightTests;
          for (const Bat& bat : bats) {
            if (bat.place.x == point.x && bat.place.y == point.y && bat.place.z == point.z)
              return !bat.hidden;
          }
          return true;
        });
  }
};
} // namespace

int main() {
  // Looking along +y from the origin: one bat ahead, one 11 degrees to the side, one behind.
  Swarm swarm{{{{0.f, 20.f, 0.f}}, {{4.f, 20.f, 0.f}}, {{0.f, -20.f, 0.f}}}};
  Query look;
  look.ray = {{0.f, 0.f, 0.f}, {0.f, 1.f, 0.f}};
  look.maxDistance = 100.f;
  look.repick = true;

  Check(swarm.Pick(look) == 0, "the bat nearest the gaze stands for the swarm");
  look.ray.direction = {0.19612f, 0.98058f, 0.f};
  look.current = 0;
  Check(swarm.Pick(look) == 1, "another one when the head turns to it");
  look.repick = false;
  Check(swarm.Pick(look) == 0, "unless the swarm keeps the one it has while that is in view");
  look.repick = true;
  look.ray.direction = {-1.f, 0.f, 0.f};
  Check(swarm.Pick(look) == -1, "none when the player looks away from all of them");
  look.ray.direction = {0.f, 1.f, 0.f};
  look.maxDistance = 10.f;
  look.current = -1;
  Check(swarm.Pick(look) == -1, "none out of reach");
  look.maxDistance = 100.f;

  swarm.bats[0].hidden = true;
  Check(swarm.Pick(look) == 1 && swarm.sightTests == 2, "the next one when the nearest is behind a wall");
  swarm.bats[1].hidden = true;
  Check(swarm.Pick(look) == -1, "none when all of them are");
  swarm.bats[0].hidden = swarm.bats[1].hidden = false;

  // A scan lock: the head turns away, the bat flies behind the player or a wall.
  Query scan = look;
  scan.locked = scan.scan = true;
  scan.current = 1;
  scan.ray.direction = {0.f, -1.f, 0.f};
  Check(swarm.Pick(scan) == 1, "a scan keeps its bat wherever the head looks");
  swarm.bats[1].hidden = true;
  Check(swarm.Pick(scan) == 1, "and behind a wall");
  swarm.bats[1].hidden = false;
  swarm.bats[1].alive = false;
  Check(swarm.Pick(scan) == 2, "and goes on with the one being looked at when its bat dies");
  swarm.bats[1].alive = true;

  // A combat lock: the body turns with it, so only the line of sight counts.
  Query lock = look;
  lock.locked = true;
  lock.current = 2;
  Check(swarm.Pick(lock) == 2, "a combat lock holds while the body turns to its bat");
  swarm.bats[2].hidden = true;
  Check(swarm.Pick(lock) == -1, "and breaks behind a wall, as in the game");
  swarm.bats[2].hidden = false;
  swarm.bats[2].alive = false;
  Check(swarm.Pick(lock) == -1, "and with the bat");

  // Bats at the very same angle: no endless search, and a bounded number of sight lines.
  Swarm crowd;
  for (int i = 0; i < 40; ++i)
    crowd.bats.push_back({{0.05f * static_cast< float >(i), 20.f, 0.f}, true, true});
  Check(crowd.Pick(look) == -1 && crowd.sightTests == PortVr::SwarmLock::kMaxSightTests,
        "a bounded number of sight lines a tick");
  Check(Swarm{}.Pick(look) == -1, "an empty swarm");
  return 0;
}
