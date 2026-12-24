// SPDX-License-Identifier: MIT
//
// Which creature of a swarm (Sandbats, War Wasps, bacteria) stands for the swarm as a target.
//
// A swarm is one object with many creatures, and lends its target point to one of them. The game
// picks it around the first-person camera and drops it as soon as it is more than 22.5 degrees off
// that camera's axis. On a television the camera turns with the locked creature. In the headset a
// scan lock holds the body still while the head turns, so a Sandbat flew out of the cone at once and
// its scan broke off, and the creature picked was the one ahead of the body rather than the one
// being looked at.
//
// Here the creature is picked around the ray the player targets with (VrLookTargetRay), and a scan
// lock keeps the one it has until the scan ends; if that one dies, the scan goes on with another.
//
// No game types here, so tests/port_vr_swarm_lock.cpp checks it without the game.

#pragma once

#include "vr/vr_look_scan.h"

#include <cmath>

namespace PortVr::SwarmLock {

// CSwarmBasics::IsBoidVisibleForLockOn's cone, 22.5 degrees.
constexpr float kPickCosine = 0.9238795f;
// Sight lines tried for a new creature in a tick; the next tick goes on from there.
constexpr int kMaxSightTests = 4;

struct Query {
    LookScan::Ray ray;
    float maxDistance = 0.f;
    int count = 0;
    int current = -1;    // the creature that stands for the swarm now, or -1
    bool locked = false; // the player is locked onto the swarm
    bool scan = false;   // in the Scan Visor
    bool repick = false; // the swarm's own setting: without a lock, look for a better one each tick
};

// `position(i, point)` gives creature i's place, false when it is not alive. `visible(point)` is the
// line of sight. The index of the creature, -1 for none (the swarm is no target then).
template < class Position, class Visible >
int Pick(const Query& query, Position&& position, Visible&& visible) {
    LookScan::Vec3 point;
    if (query.current >= 0 && query.current < query.count && position(query.current, point)) {
        // A scan lock holds through walls, like the game's own scan locks on other objects
        // (CPlayer::ValidateCurrentOrbitTargetId). A combat lock needs the line of sight.
        if (query.locked) {
            return query.scan || visible(point) ? query.current : -1;
        }
        if (!query.repick) {
            const LookScan::Vec3 off = LookScan::Sub(point, query.ray.origin);
            const float along = LookScan::Dot(off, query.ray.direction);
            if (along > kPickCosine * std::sqrt(LookScan::Dot(off, off)) && visible(point)) {
                return query.current;
            }
        }
    } else if (query.locked && !query.scan) {
        return -1; // dead: a combat lock ends with it, as in the game
    }

    // The nearest to the ray that can be seen. The ones already tried are those with a cosine at or
    // above the last one's.
    float below = 2.f;
    for (int test = 0; test < kMaxSightTests; ++test) {
        int best = -1;
        float bestCosine = kPickCosine;
        LookScan::Vec3 bestPoint;
        for (int i = 0; i < query.count; ++i) {
            if (!position(i, point)) {
                continue;
            }
            const LookScan::Vec3 off = LookScan::Sub(point, query.ray.origin);
            const float distance = std::sqrt(LookScan::Dot(off, off));
            if (!(distance > 0.0001f) || distance > query.maxDistance) {
                continue;
            }
            const float cosine = LookScan::Dot(off, query.ray.direction) / distance;
            if (cosine > bestCosine && cosine < below) {
                best = i;
                bestCosine = cosine;
                bestPoint = point;
            }
        }
        if (best < 0 || visible(bestPoint)) {
            return best;
        }
        below = bestCosine;
    }
    return -1;
}

} // namespace PortVr::SwarmLock
