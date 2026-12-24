#pragma once

#include <span>
#include <string_view>

class CEntity;
class CPathFindSearch;
class CStateManager;

// The debug command console: with `MP2_CONSOLE=<port>` (1 = 4780) the port listens on
// 127.0.0.1 and runs one command per line, e.g. `status`, `warp 7`, `door`. Every reply ends with a
// line `=> ok` or `=> err: <why>`. tools/mp2con.py is the client, and
// `printf 'status\n' | nc 127.0.0.1 4780` is the shortest way in. Objects and players:
// `objs [filter]`, `obj <id>`, `send <id> <msg>`, `visor`, `beam`, `tp <x> <y> <z>`, `items`.
//
// Commands that read the world run inside the state manager's update, where every object pointer is
// live (`Tick`); nothing here touches the game from the network thread. It is modelled on
// MetroidPrimePort's `port_console.cpp` (same protocol, same one-client-at-a-time shape), with the
// commands this tree can actually serve.
//
// In every build; it does nothing unless MP2_CONSOLE is set.

namespace PortConsole {

// Reads MP2_CONSOLE and starts the listener. Called once from the platform's start-up.
void Start();
bool Enabled();
// Runs one queued command, if any, on the game thread. `CStateManager::PortWarpTick` calls it every
// update.
void Tick(CStateManager& mgr);
// The hits `hurt` asked for on a player. `CStateManager::Update` calls it once the update has reset
// the last one's damage, where the game's own hits land.
void DealPlayerHits(CStateManager& mgr);
// `CMFGame` calls this every timer tick. It serves the queue only when no `Tick` ran since the last
// call, i.e. while the flow state skips the state manager's update (portal transitions, cinematic
// skips, pause), so the console keeps answering there. Save states stay on `Tick` only.
void IdleTick(CStateManager& mgr);

// `cinespeed <n>` (tools/quest_shader_tour.py): cinematics run this many times faster; 0, the
// default, is off. CMFGame's timer tick scales its step by it while a cinematic camera is current.
float CinematicPlaySpeed();

// An item the console's give/take take, with its player-facing name: `key` is the console's own
// spelling (a `kItemNames` entry), `label` what the F1 pickers show.
struct Item {
  const char* key;
  const char* label;
};
std::span<const Item> Items();

// Queues one console line from inside the port (a custom action's `Console command`, or what a
// preset runs): it runs on the game thread's next update, without MP2_CONSOLE, and its reply goes
// to the log. False when too many such lines are waiting.
bool Run(std::string_view line);

// A module's settable fields for `var <id> <name> [value]`: the handler answers true when ent is
// its class and it knows name, after storing *value (when not null) and reading the field into
// current. Modules register one at static init (PortCDigitalGuardianHead.cpp); returns true.
typedef bool (*VarHandler)(CEntity& ent, const char* name, const int* value, int& current);
bool RegisterVar(VarHandler handler);
// The state manager of the `var` command a handler is answering (null outside one), for handlers
// that build or look up objects.
CStateManager* VarManager();

// `pathfail <id> on|off`: true while the console makes this search fail. CPathFindSearch::Search
// (kR_NoPath) and FindClosestReachablePoint (kR_NoSourcePoint) ask it in their TARGET_PC block,
// so a path-search miss arm runs for one actor without a broken nav mesh.
bool PathSearchForcedFail(const CPathFindSearch* search);

} // namespace PortConsole
