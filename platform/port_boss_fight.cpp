// SPDX-License-Identifier: MIT
// PrimedGun: Echoes' boss fights for DEBUG > TELEPORT > BOSS FIGHTS and the console's
// `bossfight`. The fights' rooms and start steps are the shader tour's (tools/shader_tour_bosses.py,
// FIGHTS: each fight's first stage, up to the fight's own); port_boss_fight_core.h has the design.

#include "port_boss_fight.h"

#include "port_boss_fight_core.h"
#include "port_log.h"
#include "port_warp.h"
#include "vr/vr_host.h"

#include "Kyoto/CSimplePool.hpp"
#include "Kyoto/Math/CTransform4f.hpp"
#include "Kyoto/TToken.hpp"
#include "MetroidPrime/CEntity.hpp"
#include "MetroidPrime/CEntityInfo.hpp"
#include "MetroidPrime/CGameArea.hpp"
#include "MetroidPrime/CMemoryCard.hpp"
#include "MetroidPrime/CObjectList.hpp"
#include "MetroidPrime/CSaveWorldMemory.hpp"
#include "MetroidPrime/CScriptMailbox.hpp"
#include "MetroidPrime/CStateManager.hpp"
#include "MetroidPrime/CWorld.hpp"
#include "MetroidPrime/CWorldSaveGameInfo.hpp"
#include "MetroidPrime/CWorldLayerState.hpp"
#include "MetroidPrime/Player/CGameState.hpp"
#include "MetroidPrime/Player/CPlayer.hpp"
#include "MetroidPrime/Player/CWorldState.hpp"
#include "MetroidPrime/ScriptObjects/CScriptTrigger.hpp"
#include "MetroidPrime/TCastTo.hpp"

#include <cstdio>
#include <cstdlib>

namespace PortBossFight {
namespace {

std::vector< Fight > MakeFights() {
  std::vector< Fight > fights;
  const auto add = [&fights](const char* name, const char* key, uint32_t world, uint32_t area,
                             std::vector< Step > start) {
    Fight fight;
    fight.name = name;
    fight.key = key;
    fight.world = world;
    fight.areas = {area};
    fight.start = std::move(start);
    fights.push_back(std::move(fight));
  };
  // In story order. The gate's trigger starts the Ing's snatch of the Splinters.
  add("Alpha Splinter - Great Temple", "alphasplinter", 0x863fcd72u, 0xa2cb7e32u, {Fire(0x0002000du, kSS_Entered)});
  // The arena's trigger lowers the gates; the Ing snatch the worm.
  add("Bomb Guardian - Agon Wastes", "bombguardian", 0x42b935e4u, 0x75fc9aaeu, {Fire(0x001a0051u, kSS_Entered)});
  add("Jump Guardian - Dark Agon Wastes", "jumpguardian", 0x42b935e4u, 0x6b77f9bdu, {Send(0x00190120u, kSM_SetToZero)});
  add("Dark Samus - Agon Wastes", "darksamus1", 0x42b935e4u, 0xccd9f39eu, {Fire(0x002e0264u, kSS_Entered)});
  add("Amorbis - Dark Agon Wastes", "amorbis", 0x42b935e4u, 0x7575048au, {Fire(0x002401a0u, kSS_Entered)});
  // The tank's layers (the Blogg and its arena) stream in, then the player stands in its trigger.
  add("Alpha Blogg - Torvus Bog", "alphablogg", 0x3dfd2249u, 0xcebac0bdu,
      {Layer(2), Layer(4), Teleport(-159.f, -150.f, -126.f), Fire(0x0039012du, kSS_Entered)});
  add("Grapple Guardian - Dark Torvus Bog", "grappleguardian", 0x3dfd2249u, 0x629790f4u,
      {Teleport(-168.f, 25.f, -28.f), Fire(0x003b0052u, kSS_Entered)});
  add("Boost Guardian - Dark Torvus Bog", "boostguardian", 0x3dfd2249u, 0xa49a572fu,
      {Teleport(14.9f, 290.f, 58.f), Fire(0x001c01f8u, kSS_Zero), Wait(10.f), Fire(0x001c01e7u, kSS_Zero)});
  add("Chykka - Dark Torvus Bog", "chykka", 0x3dfd2249u, 0x3663b195u, {Fire(0x002001fdu, kSS_Zero)});
  add("Power Bomb Guardian - Dark Torvus Bog", "powerbombguardian", 0x3dfd2249u, 0x85a3801fu,
      {Teleport(-159.f, -106.f, -138.f), Fire(0x003c0234u, kSS_Entered), Wait(5.f), Send(0x003c000cu, kSM_SetToZero)});
  // Its intro's trigger switches the arena's layer on; the room loads again to make it, and the
  // fight's own trigger starts it.
  add("Spider Guardian - Sanctuary Fortress", "spiderguardian", 0x1baa96c2u, 0xc0113ce8u,
      {Fire(0x00140485u, kSS_Entered), Wait(3.f), Reload(), Fire(0x001402b5u, kSS_Entered)});
  // The rooftop's spawn point starts her intro.
  add("Dark Samus - Sanctuary Fortress", "darksamus2", 0x1baa96c2u, 0x5d3a0001u, {});
  add("Quadraxis - Ing Hive", "quadraxis", 0x1baa96c2u, 0xa92f00b3u, {Fire(0x003500e9u, kSS_Entered)});
  add("Emperor Ing - Sky Temple", "emperoring", 0x863fcd72u, 0xd7c3b839u, {Send(0x000b013du, kSM_SetToZero)});
  // Her intro layer loads the battle layers itself.
  add("Dark Samus - Sky Temple Grounds", "darksamus3", 0x3bfa3effu, 0x87d35ee4u, {Layer(13)});
  return fights;
}

const std::vector< Fight >& Fights() {
  static const std::vector< Fight > fights = MakeFights();
  return fights;
}

Session sSession;
Starter sStarter;
int sFight = -1; // the fight of the session

uint64_t LayerMask(const CWorldLayerState& layers, int area) { return layers.GetAreaLayers()[area].mLayerBits; }

void SetLayerMask(CWorldLayerState& layers, int area, uint64_t mask) {
  const int count = layers.GetLayerCount(TAreaId(area));
  for (int l = 0; l < count; ++l) {
    layers.SetLayerActive(TAreaId(area), TLayerId(l), ((mask >> l) & 1) != 0);
  }
}

CWorldLayerState* WorldLayers(CGameState& state, uint32_t world) {
  return state.StateForWorld(static_cast< CAssetId >(world)).GetLayerState().GetPtr();
}

bool HasArea(const CWorldLayerState& layers, int area) {
  return area >= 0 && area < static_cast< int >(layers.GetAreaLayers().size());
}

// The area's own layers of a mask, for the log (the bits past them are left as they come).
unsigned long long Shown(const CWorldLayerState& layers, int area, uint64_t bits) {
  const int count = layers.GetLayerCount(TAreaId(area));
  return static_cast< unsigned long long >(count >= 64 ? bits : bits & ((uint64_t(1) << count) - 1));
}

// The bits a new game starts the area with: the world's defaults on the card.
bool DefaultBits(uint32_t world, int area, uint64_t& bits) {
  if (gpMemoryCard == nullptr) {
    return false;
  }
  const rstl::vector< CMemoryCard::MemoryWorld >& worlds = gpMemoryCard->GetMemoryWorlds();
  for (int i = 0; i < worlds.size(); ++i) {
    if (static_cast< uint32_t >(worlds[i].first) == world) {
      const rstl::vector< CWorldLayers::Area >& defaults = worlds[i].second.GetDefaultLayerStates();
      if (area < 0 || area >= static_cast< int >(defaults.size())) {
        return false;
      }
      bits = defaults[area].mLayerBits;
      return true;
    }
  }
  return false;
}

// The memory relays the world's save keeps for the area: the messages its objects get as it loads.
std::vector< uint32_t > AreaRelays(uint32_t world, int area) {
  std::vector< uint32_t > relays;
  if (gpMemoryCard == nullptr || gpSimplePool == nullptr ||
      !gpMemoryCard->HasSaveWorldMemory(static_cast< CAssetId >(world))) {
    return relays;
  }
  const TLockedToken< CWorldSaveGameInfo > saveWorld = gpSimplePool->GetObj(
      SObjectTag('SAVW', gpMemoryCard->GetSaveWorldMemory(static_cast< CAssetId >(world)).GetSaveWorldAssetId()));
  const rstl::vector< TEditorId >& ids = saveWorld->GetRelays();
  for (int i = 0; i < ids.size(); ++i) {
    if (ids[i].AreaNum() == area) {
      relays.push_back(ids[i].value);
    }
  }
  return relays;
}

CScriptMailbox* WorldMailbox(CGameState& state, uint32_t world) {
  return state.StateForWorld(static_cast< CAssetId >(world)).Mailbox().GetPtr();
}

// Each relay held or not as `relays` has it. Returns how many changed.
int SetRelays(CScriptMailbox& mailbox, const std::vector< std::pair< uint32_t, bool > >& relays) {
  int changed = 0;
  for (const auto& [id, held] : relays) {
    if (mailbox.HasMsg(TEditorId(id)) != held) {
      ++changed;
      if (held) {
        mailbox.AddMsg(TEditorId(id));
      } else {
        mailbox.RemoveMsg(TEditorId(id));
      }
    }
  }
  return changed;
}

uint32_t WorldId(const CStateManager& mgr) {
  const CWorld* world = mgr.GetWorld();
  return world != nullptr ? static_cast< uint32_t >(world->IGetWorldAssetId()) : 0;
}

uint32_t AreaMrea(const CStateManager& mgr, int area) {
  const CWorld* world = mgr.GetWorld();
  if (world == nullptr || area < 0 || area >= world->GetNumAreas()) {
    return 0;
  }
  return static_cast< uint32_t >(world->GetAreaAlways(TAreaId(area)).GetAreaAssetId());
}

const char* FightName() { return sFight >= 0 ? Fights()[sFight].name : "?"; }

// The room back to the save's layers and stored messages, as the save had them.
void GiveBack(Session::Room& room) {
  CWorldLayerState* layers = gpGameState != nullptr ? WorldLayers(*gpGameState, sSession.World()) : nullptr;
  if (layers != nullptr && HasArea(*layers, room.index)) {
    const uint64_t fight = LayerMask(*layers, room.index);
    SetLayerMask(*layers, room.index, room.saved);
    const int messages = SetRelays(*WorldMailbox(*gpGameState, sSession.World()), room.relays);
    PortLog::Write("[bossfight] %s: area %d (MREA %08x) back to the save's layers %llx (fight %llx) and its %zu "
                   "message(s) (%d changed)\n",
                   FightName(), room.index, room.mrea, Shown(*layers, room.index, room.saved),
                   Shown(*layers, room.index, fight), room.relays.size(), messages);
  }
  sSession.MarkGivenBack(room);
}

// Every fresh room back to the save's, and the session over.
void EndSession(const char* why) {
  if (!sSession.Active()) {
    return;
  }
  for (Session::Room& room : sSession.Rooms()) {
    if (room.fresh) {
      GiveBack(room);
    }
  }
  PortLog::Write("[bossfight] %s: over (%s)\n", FightName(), why);
  sStarter.Stop();
  sSession.End();
  sFight = -1;
}

// The object with that editor id: the exact id first, else one without the layer bits (an area's
// SCLY writes the layer in bits 26..31, the object keeps the id without them), as the console's.
CEntity* FindScript(CStateManager& mgr, uint32_t editorId) {
  const CObjectList& list = mgr.GetObjectListById(kOL_All);
  CEntity* masked = nullptr;
  for (int i = list.GetFirstObjectIndex(); i != -1; i = list.GetNextObjectIndex(i)) {
    CEntity* ent = const_cast< CEntity* >(list[i]);
    if (ent == nullptr) {
      continue;
    }
    if (ent->GetEditorId().value == editorId) {
      return ent;
    }
    if (masked == nullptr && ent->GetEditorId().Value() == (editorId & 0x3ffffffu)) {
      masked = ent;
    }
  }
  return masked;
}

void WarpTo(uint32_t world, uint32_t mrea) {
  char worldText[16];
  char areaText[16];
  std::snprintf(worldText, sizeof(worldText), "%08x", static_cast< unsigned >(world));
  std::snprintf(areaText, sizeof(areaText), "%08x", static_cast< unsigned >(mrea));
  PortWarp::World(worldText, areaText);
}

class Game final : public StartGame {
public:
  explicit Game(CStateManager& mgr) : m_mgr(mgr) {}

  bool StartRoomReady() override {
    const CWorld* world = m_mgr.GetWorld();
    if (world == nullptr || m_mgr.GetGameState() != CStateManager::kGS_Running || m_mgr.GetPlayer(0) == nullptr ||
        WorldId(m_mgr) != sSession.World() || sSession.Rooms().empty() || PortWarp::Pending() ||
        m_mgr.mPortPendingWarpArea != kInvalidAreaId || m_mgr.mPortSpawnAtArea != kInvalidAreaId ||
        m_mgr.mPortWarpQueuedArea != kInvalidAreaId) {
      return false;
    }
    const TAreaId current = world->GetCurrentAreaId();
    if (!world->DoesAreaExist(current)) {
      return false;
    }
    const CGameArea& area = world->GetAreaAlways(current);
    const Session::Room& start = sSession.Rooms().front();
    return static_cast< uint32_t >(area.GetAreaAssetId()) == start.mrea && area.IsLoaded() && start.fresh;
  }
  void Fire(uint32_t editorId, uint32_t state) override {
    CEntity* ent = FindScript(m_mgr, editorId);
    if (ent == nullptr) {
      PortLog::Write("[bossfight] %s: no object %08x to fire\n", FightName(), editorId);
      return;
    }
    ent->SendScriptMsgs(static_cast< EScriptObjectState >(state), m_mgr);
    PortLog::Write("[bossfight] %s: fired state %08x of %08x\n", FightName(), state, editorId);
    // A trigger that deactivates on entry switches itself off when Samus walks in
    // (CScriptTrigger::AddInhabitant); fired from here it stayed on, and walking into it later
    // started the fight's intro again. Quadraxis: its trigger covers the arena, the second start's
    // counter was already full, so its white flash, blur and disabled controls stayed on.
    if (state == kSS_Entered) {
      CScriptTrigger* trigger = TCastToPtr< CScriptTrigger >(ent);
      if (trigger != nullptr && trigger->GetActive() && trigger->PortDeactivatesOnEntered()) {
        m_mgr.DeliverScriptMsg(
            CScriptMsg(trigger->GetUniqueId(), trigger->GetUniqueId(), kSM_Deactivate));
        PortLog::Write("[bossfight] %s: trigger %08x deactivated, as on entry\n", FightName(),
                       editorId);
      }
    }
  }
  void Send(uint32_t editorId, uint32_t message) override {
    CEntity* ent = FindScript(m_mgr, editorId);
    if (ent == nullptr) {
      PortLog::Write("[bossfight] %s: no object %08x to send to\n", FightName(), editorId);
      return;
    }
    m_mgr.DeliverScriptMsg(
        CScriptMsg(kInvalidUniqueId, ent->GetUniqueId(), static_cast< EScriptObjectMessage >(message)));
    PortLog::Write("[bossfight] %s: sent message %08x to %08x\n", FightName(), message, editorId);
  }
  void Layer(uint32_t layer) override {
    PortWarp::Layer(static_cast< int >(layer));
    PortLog::Write("[bossfight] %s: layer %u streams in\n", FightName(), layer);
  }
  bool LayerBusy() override { return PortWarp::Pending() || m_mgr.PortLayerRequestPending(); }
  void Teleport(float x, float y, float z) override {
    CPlayer* player = m_mgr.GetPlayer(0);
    if (player == nullptr) {
      return;
    }
    const CVector3f pos(x, y, z);
    CVector3f look = player->GetTransform().GetForward();
    look.SetZ(0.f);
    if (look.CanBeNormalized()) {
      look.Normalize();
    } else {
      look = CVector3f(0.f, 1.f, 0.f);
    }
    player->Teleport(CTransform4f::LookAt(pos, pos + look, CVector3f::Up()), m_mgr, true);
  }
  void Reload() override {
    WarpTo(sSession.World(), sSession.Rooms().front().mrea);
    PortLog::Write("[bossfight] %s: the room loads again\n", FightName());
  }

private:
  CStateManager& m_mgr;
};

} // namespace

int Count() { return static_cast< int >(Fights().size()); }

const char* Name(int index) { return index >= 0 && index < Count() ? Fights()[index].name : ""; }

const char* Key(int index) { return index >= 0 && index < Count() ? Fights()[index].key : ""; }

int Find(const std::string& arg) {
  for (int i = 0; i < Count(); ++i) {
    if (arg == Fights()[i].key) {
      return i;
    }
  }
  char* end = nullptr;
  const long number = std::strtol(arg.c_str(), &end, 10);
  if (!arg.empty() && end != nullptr && *end == '\0' && number >= 1 && number <= Count()) {
    return static_cast< int >(number - 1);
  }
  return -1;
}

bool Start(int index) {
  // The front end runs a state manager of its own: not a game to fight in.
  if (index < 0 || index >= Count() || gpGameState == nullptr || PortVrHost::StateManager() == nullptr) {
    return false;
  }
  // A fight under way gives its rooms back first: this one may share them, or the world.
  EndSession("another fight starts");
  const Fight& fight = Fights()[index];
  sFight = index;
  sSession.Begin(fight.world, fight.areas);
  sStarter.Begin(fight.start, fight.settle);
  WarpTo(fight.world, fight.areas.front());
  PortLog::Write("[bossfight] %s: warping to world %08x MREA %08x\n", fight.name, fight.world, fight.areas.front());
  return true;
}

std::string Status() {
  if (!sSession.Active()) {
    return "no boss fight";
  }
  int fresh = 0;
  int back = 0;
  for (const Session::Room& room : sSession.Rooms()) {
    fresh += room.fresh ? 1 : 0;
    back += room.done ? 1 : 0;
  }
  char line[256];
  std::snprintf(line, sizeof(line), "%s: %s, %d room(s) with the fight's layers, %d given back", FightName(),
                sStarter.Running() ? (sSession.Arrived() ? "starting" : "warping") : "under way", fresh, back);
  return line;
}

void AreaReadsLayers(CStateManager& mgr, int area) {
  if (!sSession.Active() || gpGameState == nullptr) {
    return;
  }
  const uint32_t world = WorldId(mgr);
  if (world == 0) {
    return;
  }
  if (sSession.Arrived() && world != sSession.World()) {
    EndSession("the player left the world");
    return;
  }
  const uint32_t mrea = AreaMrea(mgr, area);
  if (!sSession.WantsFresh(world, mrea)) {
    return;
  }
  CWorldLayerState* layers = WorldLayers(*gpGameState, world);
  uint64_t defaults = 0;
  if (layers == nullptr || !HasArea(*layers, area) || !DefaultBits(world, area, defaults)) {
    return;
  }
  const uint64_t saved = LayerMask(*layers, area);
  SetLayerMask(*layers, area, defaults);
  Session::Room* room = sSession.MarkFresh(world, mrea, area, saved);
  int held = 0;
  if (room != nullptr) {
    for (uint32_t relay : AreaRelays(world, area)) {
      room->relays.emplace_back(relay, WorldMailbox(*gpGameState, world)->HasMsg(TEditorId(relay)));
      held += room->relays.back().second ? 1 : 0;
    }
  }
  PortLog::Write("[bossfight] %s: area %d (MREA %08x) loads with the new-game layers %llx (save %llx), without the "
                 "save's %d stored message(s)\n",
                 FightName(), area, mrea, Shown(*layers, area, defaults), Shown(*layers, area, saved), held);
}

bool SkipsMailbox(CStateManager& mgr, int area) {
  return sSession.Active() && sSession.SkipsMailbox(WorldId(mgr), AreaMrea(mgr, area));
}

void AreaLoaded(CStateManager& mgr, int area) {
  if (sSession.Active()) {
    sSession.NoteLoaded(WorldId(mgr), AreaMrea(mgr, area));
  }
}

void AreaUnloads(CStateManager& mgr, int area) {
  if (!sSession.Active() || gpGameState == nullptr || sStarter.Running()) {
    return;
  }
  const uint32_t world = WorldId(mgr);
  Session::Room* room = sSession.Find(world, AreaMrea(mgr, area));
  if (room == nullptr || !room->fresh) {
    return;
  }
  GiveBack(*room);
  if (sSession.AllGivenBack()) {
    PortLog::Write("[bossfight] %s: over (every room given back)\n", FightName());
    sSession.End();
    sFight = -1;
  }
}

void Tick(CStateManager& mgr, float dt) {
  if (!sStarter.Running() || mgr.GetGameState() != CStateManager::kGS_Running) {
    return;
  }
  Game game(mgr);
  if (sStarter.Tick(dt, game, sSession.StartLoads())) {
    return;
  }
  if (sStarter.GaveUp()) {
    PortLog::Write("[bossfight] %s: the start room never became ready\n", FightName());
    if (!sSession.Arrived()) {
      sSession.End();
      sFight = -1;
    }
    return;
  }
  PortLog::Write("[bossfight] %s: started\n", FightName());
}

void GameStateReplaced() {
  if (sSession.Active()) {
    // Its layers are the new state's own: nothing to give back.
    PortLog::Write("[bossfight] %s: over (a new game state)\n", FightName());
    sStarter.Stop();
    sSession.End();
    sFight = -1;
  }
}

SaveScope::SaveScope(CGameState& state) : m_state(&state) {
  if (!sSession.Active()) {
    return;
  }
  CWorldLayerState* layers = WorldLayers(state, sSession.World());
  if (layers == nullptr) {
    return;
  }
  for (const Session::Room& room : sSession.Rooms()) {
    if (room.fresh && HasArea(*layers, room.index)) {
      m_live.emplace_back(room.index, LayerMask(*layers, room.index));
      SetLayerMask(*layers, room.index, room.saved);
      CScriptMailbox& mailbox = *WorldMailbox(state, sSession.World());
      for (const auto& [id, held] : room.relays) {
        m_liveRelays.emplace_back(id, mailbox.HasMsg(TEditorId(id)));
      }
      SetRelays(mailbox, room.relays);
    }
  }
}

SaveScope::~SaveScope() {
  if (m_live.empty()) {
    return;
  }
  CWorldLayerState* layers = WorldLayers(*m_state, sSession.World());
  if (layers == nullptr) {
    return;
  }
  for (const auto& [area, bits] : m_live) {
    SetLayerMask(*layers, area, bits);
  }
  SetRelays(*WorldMailbox(*m_state, sSession.World()), m_liveRelays);
}

} // namespace PortBossFight
