#!/usr/bin/env python3
"""Complete PrimedGun Echoes' shader list on a Quest 3: a scripted tour of the areas, the cutscenes
and the portal rides.

The shipped list (assets/primedgun_pipeline_cache.db, tools/primedgun_seed.py) comes from caches
saved by play. This tour adds what play missed. It starts the game on the connected Quest in each
campaign world (a new game, tools/world_areas.py's slots) and runs steps there:

    visit:<world>:<area>     warp to an area, face four ways, switch every visor (the dark and echo
                             visors redraw the area), use the morph ball with bombs, boost and a
                             power bomb (in the Light Suit)
    suits:<world>:<area>     the Dark and Varia Suits in the area: every visor, a shot and the
                             ball in each (a suit's arm cannon, off hand and ball draw with their
                             own pipelines, under the area's lights and each visor's state)
    lefthand:<world>:<area>  the same in all three suits with the cannon in the left hand
                             (`settings vr_use_right_hand 0`: the mirrored arms draw with other
                             pipelines)
    kills:<world>:<area>     kill the area's enemies (`objs`, `face`, `kill`), each kind (type and
                             model) once per world; an enemy waiting for its trigger is woken
                             first (`send` Activate)
    shots:<world>:<area>     every beam at the area's nearest door (`door` stands facing it), or
                             into the area: shot and charge, a missile (the impacts take the area's
                             lights; Echoes' doors flash on a hit)
    grapple:<world>:<area>   swing on each grapple point of the area (`grapple <id>`, then
                             `grapple <id> lock`) in each suit, with a charged and a tapped shot on
                             the swing, then in the dark and echo visors: the off hand's arm fades
                             in and out, in hard and faded halves, under the area's lights; only in
                             the areas with grapple points on the disc (tools/shader_tour_enemies.py)
    cine:<area>:<id>.<state> play a cutscene of the area, at four times its speed: what starts it
                             comes from the disc (tools/shader_tour_cutscenes.py), `fire` sends it
    ride:<area>:<dock>       a portal ride between Aether and Dark Aether
    beams:<world>            every beam through every visor, charges, missiles and the four charge
                             combos, seekers and the screw attack (tools/drivers/pipeline_seed.con's
                             in-game pass), once per world
    pause:<world>            the pause screen; in the first world pause:<suit>:<hand> instead, in
                             each suit and with either hand
    map:<world>              the map screen (its own button, Z, in Echoes: the pause screen has no
                             map), the world's map revealed: its dark world, the universe, out
    boss:<name>              a boss fight (tools/shader_tour_bosses.py): the area loaded again,
                             the fight started as its script starts it, each stage with its
                             attacks (`damage` to the stage's health, `fsm` for an attack the
                             fight would not pick), the death and its cutscenes; the last Dark
                             Samus's death plays the ending into the credits
    death:<world>            Samus dies

It runs on the Quest because only a multiview device records the eye pipelines it draws with
(MultiviewClip and MultiviewFull rows), and with cutscenes in the headset view rather than on the
virtual screen, for the same reason (primedgun_seed.py adds the screen's rows from them).

Each step is measured (the pipelines it drew with, tools/shader_tour_steps.py) and
tools/shader_tour_yield.tsv records which steps add pipelines no cheaper step draws with. A tour
runs those and the steps the record does not list; --all runs every step and measures again.

Kills run only where they can meet something: the areas that hold every enemy kind of each world
(tools/shader_tour_enemies.py, from the disc; a kind found only on a layer a new game keeps off
gets that layer switched on, and the game starts again after the step) and the areas where the
record says a kill found something. --everywhere kills in every area.

    python tools/quest_shader_tour.py                 # the steps worth running
    python tools/quest_shader_tour.py --all           # every step (about 6 h)
    python tools/quest_shader_tour.py --all --plan    # what a run would do, the headset untouched
    python tools/quest_shader_tour.py --all --only suits --rooms-of suits,lefthand,shots
                                                      # measure one kind again where it ever added
    python tools/quest_shader_tour.py --resume        # go on after a stop: done steps are skipped
    python tools/quest_shader_tour.py --limit 3       # the first three steps (a check of the setup)
    python tools/quest_shader_tour.py --only cine     # only the steps of that kind
    python tools/quest_shader_tour.py --export-only   # only export and pull the current caches

The area lists, the cutscenes and the enemies come from the disc on this computer (MP2_DISC, or
--disc). Then
build the list from the PC's cache and the Quest exports:

    python tools/primedgun_seed.py build <PC user folder>/pipeline_cache.db \\
        build/quest-tour/before/pipeline_cache.db build/quest-tour/after/pipeline_cache.db

Set up: the APK that is to ship installed, the headset on the desk in a lit room, on its charger,
its controllers asleep (the console's button presses then reach the game), the game closed. The
tour refuses to start while the game runs (the player may be in it).

What it touches: the game runs on a scratch profile (`<user folder>/profiles/shadertour`, the
activity's primedgun_test_profile extra), so the player's settings, saves, quick resume and logs
stay as they were. The caches are the app's own (one per install): the tour exports them first
(`before/`), adds to them, and exports them again (`after/`); the player keeps the extra
pipelines. At the end, and on any stop, it removes the console forward and releases the
proximity override and the guardian pause.
"""

import argparse
import json
import math
import os
import re
import socket
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import shader_pack as sp  # noqa: E402  Quest: adb, launcher actions, safety
import shader_tour_bosses as bosses  # noqa: E402
import shader_tour_cutscenes as cutscenes  # noqa: E402
import shader_tour_enemies as enemies  # noqa: E402
import shader_tour_steps as steps  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
PORT = 4780
PROFILE = "shadertour"
UPDATES = 60.0  # game updates a second
# The scratch profile's settings: cutscenes in the headset view, so their eye pipelines are the
# ones recorded (the default shows them on the virtual screen, drawn in mono).
SETTINGS = "vr_cinematic_screen_enabled=0\n"
CINE_SPEED = 4  # the console's `cinespeed`: a cutscene's shots still last several frames each
QUIET_SPEED = 8  # `cinespeed` for an arrival's cutscene that takes no skip, between steps
# Seconds for a warp or a world reload that follows a cutscene: some cutscenes (an energy
# controller's, an item's) leave the world where neither ever lands, and the game starts again.
AFTER_CUTSCENE = 60
CINE_STARTS = 4.0  # seconds for a fired start to show its first camera
CINE_GAP = 1.0  # seconds without a camera that end a cutscene (a relay may link two sequences)
CINE_LIMIT = 60.0  # seconds a cutscene may last at CINE_SPEED before the step gives up
CINE_IDLE = 10.0  # seconds of a playing cutscene without a pipeline new to the step that end it
POLL = 2.0  # seconds between two looks at what the step draws with
STALL = 1.5  # seconds without a game update that mean a prompt has stopped the world
RIDE_LIMIT = 90.0  # seconds for a portal ride to arrive on the other side
# Layers the developers left on the disc but the game never turns on.
DEV_LAYER_WORDS = ("no load", "don't load", "dont load", "not used", "unused", "test", "junk")
ACTIVATE, START = 0x41435456, 0x53545254  # the messages' FourCCs, which `send` takes as numbers

# A new game's items: every beam, visor, suit and ball upgrade (pipeline_seed.con @f300-@f304).
ITEMS = ["powerBeam", "darkBeam", "lightBeam", "annihilatorBeam", "chargeBeam", "superMissile", "darkburst",
         "sunburst", "sonicBoom", "combatVisor", "scanVisor", "darkVisor", "echoVisor", "variaSuit", "darkSuit",
         "lightSuit", "morphBall", "boostBall", "spiderBall", "morphBallBombs", "grappleBeam", "spaceJumpBoots",
         "gravityBoost", "seekerLauncher", "screwAttack"]
SETUP = (["god 1", "nodarkair 1"] + [f"give {item} 1" for item in ITEMS]
         + ["give missile 50", "give powerbomb 8", "give darkAmmo 250", "give lightAmmo 250",
            "give energyTanks 4", "refill"])
BEAMS = ["power", "dark", "light", "annihilator"]
VISORS = ["combat", "scan", "dark", "echo"]
# The rest of pipeline_seed.con's pass, as (updates after the previous line, command): jump and
# fire, the morph ball (bomb, boost), missiles and lock, the four charge combos, a power bomb,
# seekers, the screw attack.
MOVES = [
    (0, "beam power"), (0, "press a+b 6"), (30, "press x 4"), (60, "press b 4"), (40, "press a 50"),
    (80, "press x 4"), (60, "press l 30"), (40, "press y 4"), (40, "beam power"), (0, "press a 0"),
    (70, "press a+y 6"), (40, "beam dark"), (30, "press a 0"), (70, "press a+y 6"), (40, "beam light"),
    (30, "press a 0"), (70, "press a+y 6"), (40, "beam annihilator"), (30, "press a 0"),
    (70, "press a+y 6"), (40, "beam power"), (0, "refill"), (0, "press x 4"), (40, "press y 4"),
    (130, "press a 4"), (60, "press a 4"), (70, "press x 4"), (40, "press y 45"), (70, "press b 4"),
    (16, "press b 4"), (60, "stick 0 0"),
]
PAUSE = [(0, "press start 4"), (150, "press r 6"), (1, "stick 0 0"), (60, "press r 6"), (1, "stick 0 0"),
         (60, "press start 4"), (90, "stick 0 0")]
# The map screen, after `maprooms reveal` (the whole world's map, as a map station shows it): X its
# dark world and back, A the universe, B back and B out (a B in play is a jump).
MAP = [(0, "press z 4"), (150, "press x 4"), (120, "press x 4"), (120, "press a 4"), (180, "press b 4"),
       (150, "press b 4"), (120, "stick 0 0")]
# The ball in every area (MOVES' two ball passes, shortened): bomb, boost, a power bomb.
BALL = [(0, "press x 4"), (60, "press b 4"), (40, "press a 50"), (80, "press y 4"), (130, "press a 4"),
        (60, "press x 4"), (60, "stick 0 0")]
# Samus wears the best suit she holds (CPlayerState::AddPowerUp: Light, then Dark, then Varia), so
# a suit is put on by giving it and taking the better ones. SETUP gives all three: the Light Suit.
SUITS = {
    "light": ["give darkSuit 1", "give lightSuit 1"],
    "dark": ["give darkSuit 1", "take lightSuit"],
    "varia": ["take lightSuit", "take darkSuit"],
}
# In a suit put on: its models load, a shot, the ball formed and left.
SUIT_MOVES = [(60, "press a 4"), (30, "press x 4"), (50, "press x 4"), (40, "stick 0 0")]
LEFT_HAND = "settings vr_use_right_hand 0"
RIGHT_HAND = "settings vr_use_right_hand 1"
# `objs` lines: "u046e 00350060  CClass   a03 (x, y, z)[  inactive]"
OBJ_RE = re.compile(r"^u([0-9a-fA-F]+)\s+[0-9a-fA-F]{8}\s+(\S+)\s+a(-?\d+)\s+\((-?[\d.]+), (-?[\d.]+), (-?[\d.]+)\)(.*)$")
# `layers` lines: "3 off 2nd Pass"
LAYER_RE = re.compile(r"^(\d+) (on|off) ?(.*)$")
NOT_ENEMIES = {"CPlayer", "CCollisionActor"}
KILLS_PER_AREA = 4  # new enemy kinds per area at least (as many as the disc's cover expects there)
# Bosses waiting for their fight are left asleep: woken and killed, a boss runs its death script
# out of its fight (shader_tour_enemies.BOSSES holds their types). The boss steps fight them.
NOT_WOKEN = {"CDarkSamus", "CDarkSamusBattleStage", "CSandBoss", "CSandworm", "CSwampBossStage1",
             "CSwampBossStage2", "CDigitalGuardian", "CDigitalGuardianHead", "CEmperorIngStage1",
             "CEmperorIngStage2Tentacle", "CEmperorIngStage3", "CIngBoostBallGuardian", "CIngSpaceJumpGuardian",
             "CIngSpiderballGuardian", "CSplitterMainChassis", "CSplitterCommandModule"}
WAKE_FRAMES = 30  # updates for a woken enemy to come out
# The per-area steps (--rooms-of keeps them to the areas the record names).
ROOM_STEPS = ("visit", "suits", "lefthand", "kills", "shots", "grapple", "cine", "ride")
# A grapple step's kits (suit, beam, visor): the arm draws with each suit's model, and with what the
# visor leaves of the GX state; the beam made no difference in a 2026-12-19 probe (09_cliff_temple:
# the Light Suit drew the player's six missed arm pipelines in every beam, Varia two), so it only
# rotates along.
GRAPPLE_KITS = [("light", "power", "combat"), ("dark", "dark", "combat"), ("varia", "light", "combat"),
                ("light", "annihilator", "dark"), ("light", "power", "echo")]
# A swing, as (seconds after the previous line, command) after `grapple <id>`: the lock a few
# updates on (L is down by then), A held to charge while L stays held, A let go (the charge fires on
# the swing), a tap, then everything let go and the fall.
GRAPPLE_SWING = [(0.4, "lock"), (1.2, "press l+a 70"), (1.0, "press l 30"), (0.25, "press l+a 6"),
                 (2.5, "stick 0 0")]


def world_areas(world, disc):
    """[(slot, mrea, name)] of a world, from the disc's MLVL (tools/world_areas.py)."""
    env = dict(os.environ)
    if disc:
        env["MP2_DISC"] = disc
    out = subprocess.run([sys.executable, "-I", str(ROOT / "tools" / "world_areas.py"), world],
                         capture_output=True, text=True, env=env, check=False)
    if out.returncode:
        raise SystemExit(f"world_areas.py {world}: {(out.stderr or out.stdout).strip()} "
                         f"(set MP2_DISC or pass --disc)")
    areas = []
    for line in out.stdout.splitlines()[1:]:
        slot, mrea, _side, name = line.split(" ", 3)
        areas.append((int(slot), mrea, name))
    return areas


def campaign():
    out = subprocess.run([sys.executable, "-I", str(ROOT / "tools" / "world_areas.py"), "--campaign"],
                         capture_output=True, text=True, check=True)
    return out.stdout.split()


class Console:
    """tools/mp2con.py's protocol over `adb forward`: a line out, reply lines until `=> ...`."""

    def __init__(self, wait):
        deadline = time.monotonic() + wait
        while True:
            try:
                self.sock = socket.create_connection(("127.0.0.1", PORT), timeout=10)
                self.reader = self.sock.makefile("r", encoding="utf-8", errors="replace")
                # adb accepts the connection before the game listens: a reply proves the game.
                self.run("frame", timeout=30)
                return
            except (OSError, ConnectionError):
                self.close()
                if time.monotonic() >= deadline:
                    raise ConnectionError(f"no console on port {PORT} within {wait} s")
                time.sleep(3)

    def run(self, line, timeout=120):
        self.sock.settimeout(timeout)
        self.sock.sendall((line + "\n").encode())
        text = []
        while True:
            reply = self.reader.readline()
            if not reply:
                raise ConnectionError("the game closed the console")
            reply = reply.rstrip("\n")
            if reply.startswith("=> "):
                return reply == "=> ok", "\n".join(text + [reply])
            text.append(reply)

    def close(self):
        for thing in (getattr(self, "reader", None), getattr(self, "sock", None)):
            if thing is not None:
                try:
                    thing.close()
                except OSError:
                    pass


class Tour:
    def __init__(self, args):
        self.args = args
        self.quest = sp.Quest("echoes", args.adb or sp.find_adb())
        self.out = Path(args.out).resolve()
        self.profile = self.quest.profile(PROFILE)
        self.console = None
        self.log = None
        self.forwarded = False
        self.killed = set()  # (world, kind) of the enemy kinds killed in this run
        self.planned = None  # plan(), once worked out
        self.kill_areas = None  # {mrea: the cover's needs} where kills run; None: every area
        self.world = None  # the world the running game is in
        self.restart = False  # the step left the world stopped: the next one starts the game again
        self.kit = False  # whether the player still has what SETUP gives
        self.after_cutscene = False  # the last step played a cutscene or a portal ride
        self.steps = None

    def say(self, message):
        line = f"{time.strftime('%H:%M:%S')} {message}"
        print(line, flush=True)
        if self.log is None:
            self.out.mkdir(parents=True, exist_ok=True)
            self.log = open(self.out / "tour.log", "a", encoding="utf-8")
        self.log.write(line + "\n")
        self.log.flush()

    # --- the game ---------------------------------------------------------------------------

    def start(self, world, mrea):
        """A new game on the scratch profile, straight into that world and area."""
        self.stop()
        q = self.quest
        q.wake()
        if not self.forwarded:
            q.run("forward", f"tcp:{PORT}", f"tcp:{PORT}")
            self.forwarded = True
        extras = {"primedgun_test_profile": PROFILE, "MP2_CONSOLE": str(PORT), "MP2_NEW_GAME": "1",
                  "MP2_SKIP_FRONTEND": "1", "MP2_SKIP_CINEMATICS": "1", "MP2_SKIP_INTRO": "1",
                  "MP2_WORLD": f"{world},{mrea}"}
        args = " ".join(f"--es {k} '{v}'" for k, v in extras.items())
        q.sh(f"am start -n {q.package}/{q.info['game_activity']} {args}")
        # A cold start compiles the cache's whole list before the world is up.
        self.console = Console(wait=self.args.timeout)
        self.console.run("pipeuse start", timeout=60)
        # The profile keeps what `settings` set: a left-handed step stopped half-way left it there.
        self.console.run(RIGHT_HAND, timeout=60)
        self.wait_world(world, timeout=self.args.timeout)
        self.cmds(SETUP)
        self.kit = True

    def stop(self):
        self.world = None
        if self.console is not None:
            self.console.close()
            self.console = None
        q = self.quest
        if q.game_pid():
            # New rows reach pipeline_cache.db from aurora's writer thread within moments.
            time.sleep(3)
            q.stop_game()

    def cmds(self, lines, timeout=120):
        for line in lines:
            ok, text = self.console.run(line, timeout=timeout)
            if not ok and "not owned" in text and line not in SETUP:
                # An area's script can take the kit (the Ing take Samus's items on the dark side of
                # Hive Chamber B): give it again and try once more.
                for again in SETUP:
                    self.console.run(again, timeout=timeout)
                ok, text = self.console.run(line, timeout=timeout)
            if not ok:
                raise RuntimeError(f"{line}: {text.splitlines()[-1]}")

    def play(self, moves):
        for delay, line in moves:
            if delay:
                time.sleep(delay / UPDATES)
            self.cmds([line])

    def status(self):
        ok, text = self.console.run("status --json")
        if not ok:
            return {}
        for line in text.splitlines():
            if line.startswith("{"):
                try:
                    return json.loads(line)
                except ValueError:
                    return {}
        return {}

    def settled(self):
        ok, text = self.console.run("settled")
        return ok and "busy 0" in text

    def wait_settled(self, timeout=120):
        deadline = time.monotonic() + timeout
        time.sleep(0.5)
        while time.monotonic() < deadline:
            if self.settled():
                return
            time.sleep(1)
        raise RuntimeError("a layer never finished loading")

    def wait_world(self, world, timeout):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if self.status().get("world", "").lower() == world.lower() and self.settled():
                return
            time.sleep(2)
        raise RuntimeError(f"world {world} never came up")

    def update_frame(self):
        """The state manager's update count (`settled`): it starts again at a world's (re)load."""
        ok, text = self.console.run("settled")
        m = re.search(r"\bframe (\d+)", text) if ok else None
        return int(m.group(1)) if m else None

    def reload(self, world, mrea, slot, timeout=AFTER_CUTSCENE):
        """Loads the world again into that area (`world`, what a world teleporter does): the
        area's script starts over, whatever an earlier cutscene there changed."""
        try:
            self.ticking()  # a warp waits for the world's update, which a prompt holds
            before = self.update_frame()
            self.cmds([f"world {world} {mrea}"])
            deadline = time.monotonic() + timeout
            restarted = False
            while time.monotonic() < deadline:
                time.sleep(1)
                frame = self.update_frame()
                restarted = restarted or (frame is not None and before is not None and frame < before)
                if restarted and self.status().get("area") == slot and self.settled():
                    self.cmds(["god 1", "nodarkair 1"])
                    return
        except RuntimeError:
            pass
        # The step before left the world where a reload never lands: stopped on a prompt no
        # button closes, or after an energy controller's or an item's cutscene. A new game in
        # this area instead, and the step measured from there.
        self.start(world, mrea)
        self.world = world
        self.steps.begin()

    def ticking(self, timeout=20):
        """Answers prompts until the world updates again."""
        deadline = time.monotonic() + timeout
        presses = 0
        while time.monotonic() < deadline:
            first = self.status().get("frame")
            time.sleep(0.5)
            if self.status().get("frame") != first:
                return
            self.unstick(presses)
            presses += 1
            time.sleep(0.5)
        raise RuntimeError("the world stopped and no button starts it again")

    def unstick(self, presses):
        """A prompt has stopped the world (the ship's save station asks, an item's message box
        waits): B answers No to a question, A closes a message."""
        self.console.run(f"press {('b', 'a')[presses % 2]} 6")

    def warp(self, slot, timeout=180):
        """The player in that area slot; a warp to the area the player is in does nothing."""
        if self.status().get("area") == slot and self.settled():
            return
        self.cmds([f"warp {slot}"])
        deadline = time.monotonic() + timeout
        time.sleep(2)
        while time.monotonic() < deadline:
            if self.status().get("area") == slot and self.settled():
                return
            time.sleep(2)
        raise RuntimeError(f"area slot {slot} never came up")

    def enter(self, world, mrea):
        """The game running in that world: a fresh start per world keeps the headset's memory in
        check."""
        if self.console is not None and self.world == world:
            return
        self.steps.begin()
        self.start(world, mrea)
        self.world = world
        self.steps.end(self.console, f"boot:{world}", done=False)

    # --- the steps --------------------------------------------------------------------------

    def visit(self):
        self.cmds(["heal", "refill"])
        for yaw in (90, 180, 270, 0):
            self.cmds([f"face {yaw}"])
            time.sleep(20 / UPDATES)
        for visor in VISORS[1:] + VISORS[:1]:  # scan, dark, echo, then back to combat
            self.cmds([f"visor {visor}"])
            time.sleep(45 / UPDATES)
        self.play(BALL)

    def beams(self):
        self.cmds(["heal", "refill"])
        for beam in BEAMS:
            for visor in VISORS:
                self.cmds([f"beam {beam}", f"visor {visor}"])
                time.sleep(6 / UPDATES)
                self.cmds(["press a 4"])
                time.sleep(12 / UPDATES)
            self.cmds(["visor combat", "press a 70"])
            time.sleep(100 / UPDATES)
            self.cmds(["press b 4"])
            time.sleep(16 / UPDATES)
        self.play(MOVES)

    def suits(self, names):
        """Each suit of `names` put on, through every visor, with a shot and the ball. The arms draw
        with what the visor left of the GX state (alpha writes, lighting): since the beta.4 merge
        clips them, each such state is two pipelines of each arm (clipped and faded)."""
        for name in names:
            self.cmds(SUITS[name])
            for visor in VISORS[1:] + VISORS[:1]:  # scan, dark, echo, then back to combat
                self.cmds([f"visor {visor}"])
                time.sleep(30 / UPDATES)
            self.play(SUIT_MOVES)

    def right_hand(self):
        if self.console is not None:
            try:
                self.console.run(RIGHT_HAND, timeout=60)
            except (OSError, ConnectionError):
                pass

    def left_hand(self, names):
        """The suits of `names` with the cannon in the left hand, then the right hand again."""
        self.cmds([LEFT_HAND])
        time.sleep(30 / UPDATES)
        try:
            self.suits(names)
        finally:
            self.right_hand()

    def nearest_door(self):
        """The active door of the player's area nearest the player (`objs`), or None."""
        status = self.status()
        area, pos = status.get("area"), status.get("pos")
        ok, listing = self.console.run("objs Door")
        if area is None or not pos or not ok:
            return None
        best = None
        for line in listing.splitlines():
            m = OBJ_RE.match(line.strip())
            if not m or m.group(2) != "CScriptDoor" or int(m.group(3)) != area or "inactive" in m.group(7):
                continue
            dist = math.dist(pos, [float(m.group(i)) for i in (4, 5, 6)])
            if best is None or dist < best[0]:
                best = (dist, f"u{m.group(1)}")
        return best[1] if best else None

    def shoot(self, line, frames):
        """A `shoot` at the door; a door that takes no shot (an open frame) does not fail the step."""
        self.console.run(line)
        time.sleep(frames / UPDATES)

    def shots(self):
        """Every beam at the area's nearest door, else into the area: from the cannon a shot and a
        charge each, then a missile; and the same at the door with `shoot` (a real projectile that
        homes on it: on a desk the untracked hand leaves the cannon aiming beside the view)."""
        self.cmds(["heal", "refill", "visor combat", "door"])
        time.sleep(40 / UPDATES)
        door = self.nearest_door()
        for beam in BEAMS:
            self.cmds([f"beam {beam}", "press a 4"])
            time.sleep(30 / UPDATES)
            self.cmds(["press a 70"])
            time.sleep(100 / UPDATES)
            if door:
                self.shoot(f"shoot {door}", 30)
                self.shoot(f"shoot {door} charged", 60)
        self.cmds(["beam power", "press y 4"])
        time.sleep(40 / UPDATES)
        if door:
            self.shoot(f"shoot {door} missile", 40)
        return "door" if door else "no door"

    def grapple(self):
        """Each grapple point of the player's area swung on in every kit of GRAPPLE_KITS. `grapple
        <id> lock` locks the point itself: in VR the hands and the head pick grapple points, and on
        a desk they point anywhere. Returns how many points were grappled."""
        area = self.status().get("area")
        ok, listing = self.console.run("objs GrapplePoint")
        points = []
        for line in listing.splitlines() if ok and area is not None else []:
            m = OBJ_RE.match(line.strip())
            # A neighbouring area's point would take the player out of the area.
            if m and m.group(2) == "CScriptGrapplePoint" and int(m.group(3)) == area:
                points.append(f"u{m.group(1)}")
        if not points:
            return "no grapple point"
        self.cmds(["heal", "refill"])
        try:
            for suit, beam, visor in GRAPPLE_KITS:
                self.cmds(SUITS[suit] + [f"beam {beam}", f"visor {visor}"])
                time.sleep(40 / UPDATES)
                for point in points:
                    self.cmds([f"grapple {point}"])
                    for delay, line in GRAPPLE_SWING:
                        time.sleep(delay)
                        self.cmds([f"grapple {point} lock" if line == "lock" else line])
        finally:
            self.cmds(SUITS["light"] + ["beam power", "visor combat"])
        return f"{len(points)} points"

    def pause(self, suit, hand):
        """The pause screen in that suit, with the cannon in that hand."""
        self.cmds(SUITS[suit])
        time.sleep(60 / UPDATES)
        if hand == "left":
            self.cmds([LEFT_HAND])
            time.sleep(30 / UPDATES)
        try:
            self.play(PAUSE)
        finally:
            if hand == "left":
                self.right_hand()
        self.cmds(SUITS["light"])

    def kill_enemies(self, world, only, objects=None, cap=KILLS_PER_AREA):
        """Kills enemies of the player's area, facing each. A kind is the disc's type and model
        of the object (`objects`, editor id -> kind, from shader_tour_enemies), else its class.
        `only` names the kinds to kill, what the record says this step killed; without it, the
        kinds not killed yet in this world, `cap` at most. An enemy waiting for its trigger is
        woken as its script would wake it. Returns the kinds killed."""
        objects = objects or {}
        status = self.status()
        area, pos = status.get("area"), status.get("pos")
        ok, listing = self.console.run("objs")
        if area is None or not pos or not ok:
            return []
        killed = []
        for line in listing.splitlines():
            m = OBJ_RE.match(line.strip())
            if not m:
                continue
            uid, cls = f"u{m.group(1)}", m.group(2)
            waiting = "inactive" in m.group(7)
            # Only the player's area ticks: an enemy of a neighbouring loaded area would not die.
            if cls.startswith("CScript") or cls in NOT_ENEMIES or int(m.group(3)) != area:
                continue
            if waiting and cls in NOT_WOKEN:
                continue
            kind = objects.get(line.split()[1].lower(), cls)
            if kind in killed or (kind not in only if only else (world, kind) in self.killed):
                continue
            ok, info = self.console.run(f"obj {uid}")
            hp = re.search(r"^\s*hp (-?[\d.]+)/", info, re.M)
            if not ok or not hp or float(hp.group(1)) <= 0:
                continue
            if waiting:
                self.console.run(f"send {uid} {ACTIVATE:#x}")
                time.sleep(WAKE_FRAMES / UPDATES)
                ok, info = self.console.run(f"obj {uid}")
                if not ok or not info or "inactive" in info.splitlines()[0]:
                    self.say(f"  {kind} {uid} stays inactive after Activate: left")
                    continue  # it waits for more than an Activate
                self.say(f"  woke {kind} {uid}")
            # Face it (0 = +y, 90 = +x), so its death is drawn.
            yaw = math.degrees(math.atan2(float(m.group(4)) - pos[0], float(m.group(5)) - pos[1]))
            self.console.run(f"face {yaw:.0f}")
            time.sleep(20 / UPDATES)
            ok, _ = self.console.run(f"kill {uid}")  # with an id: never `kill` alone, the player's
            if not ok:
                continue
            self.killed.add((world, kind))
            time.sleep(150 / UPDATES)
            killed.append(kind)
            if len(killed) >= (len(only) if only else cap):
                break
        return killed

    def layers_on(self, wanted):
        """Streams in the layers of the player's area a step needs. Returns why it cannot, or ""."""
        ok, text = self.console.run("layers")
        if not ok:
            return "no layers"
        state = {int(m.group(1)): (m.group(2) == "on", m.group(3))
                 for m in map(LAYER_RE.match, text.splitlines()) if m}
        for layer in wanted:
            if layer not in state:
                return f"no layer {layer}"
            on, name = state[layer]
            if on:
                continue
            if any(word in name.lower() for word in DEV_LAYER_WORDS):
                return f"layer '{name}' is the developers'"
            self.cmds([f"layer {layer}"])
            self.wait_settled()
        return ""

    def watch(self, fired):
        """Follows a fired cutscene. Returns "" once it has played, or what happened instead."""
        began, last_seen = False, None
        frame, moved, pressed, presses = None, time.monotonic(), 0.0, 0
        polled = last_new = fired
        while time.monotonic() - fired < CINE_LIMIT:
            status = self.status()
            playing = status.get("cinematic")
            now = time.monotonic()
            if now - polled > POLL:
                polled = now
                if self.steps.poll(self.console):
                    last_new = now
            if status.get("frame") != frame:
                frame, moved, presses = status.get("frame"), now, 0
            stalled = now - moved > STALL
            if playing and now - last_new > CINE_IDLE:
                # A world still stopped by a prompt: the game starts again for the next step.
                self.restart = self.restart or stalled
                return "nothing new"
            if stalled and now - pressed > STALL:
                if presses >= 6:
                    # A prompt no press closes: the step ends here, and the game starts again.
                    self.restart = True
                    return "stopped on a prompt"
                self.unstick(presses)
                presses += 1
                pressed = now
                continue
            if playing:
                began, last_seen = True, now
            elif began and now - last_seen > CINE_GAP:
                return ""
            elif not began and now - fired > CINE_STARTS:
                return "no camera"
            time.sleep(0.2)
        return "still playing"

    def quiet(self, timeout=45):
        """Waits for no cutscene to play: an arrival's is skipped (skipcine is on between steps),
        and one that takes no skip plays fast."""
        deadline = time.monotonic() + timeout
        presses = 0
        try:
            while time.monotonic() < deadline:
                if not self.status().get("cinematic"):
                    return
                if presses == 3:
                    self.cmds([f"cinespeed {QUIET_SPEED}"])
                self.unstick(presses)
                presses += 1
                time.sleep(1)
        finally:
            if presses > 3 and self.console is not None:
                try:
                    self.console.run("cinespeed 0")
                except (OSError, ConnectionError):
                    pass
        raise RuntimeError("a cutscene never ended")

    def cine(self, world, mrea, slot, start):
        """Plays one cutscene of an area: the area loaded again (a cutscene before this one may
        have changed it), its layers streamed in, then what the script starts the cutscene with.
        Returns what happened, for the record."""
        self.reload(world, mrea, slot)
        self.quiet()
        problem = self.layers_on(start["layers"])
        if problem:
            return problem
        target = f"e{start['id']:08x}"
        if start["state"] == "direct":
            fire = [f"send {target} {ACTIVATE:#x}"]
        elif start["state"] == "play":
            fire = [f"send {target} {ACTIVATE:#x}", f"send {target} {START:#x}"]
        else:
            fire = [f"fire {target} {cutscenes.fourcc_value(start['state']):#x}"]
        try:
            # No card: a save station's cutscene then skips the save screen, which stops the world.
            self.cmds(["god 1", "cardserial 0", "skipcine 0", f"cinespeed {CINE_SPEED}"] + fire)
            result = self.watch(time.monotonic())
            if result == "no camera" and start["sequences"]:
                # A sequence timer only answers while it is active, and the story activates some
                # late: activate this start's, and fire again.
                self.cmds([f"send e{seq:08x} {ACTIVATE:#x}" for seq in start["sequences"]] + fire)
                result = self.watch(time.monotonic()) or "sequences activated"
            return result
        finally:
            if self.console is not None:
                try:
                    # Skipping again ends what still plays.
                    self.console.run("cinespeed 0")
                    self.console.run("skipcine 1")
                except (OSError, ConnectionError):
                    pass

    def ride(self, world, mrea, slot, ride):
        """A portal ride: the area's portal dock told to take the player across."""
        self.reload(world, mrea, slot)
        self.quiet()
        problem = self.layers_on(ride["layers"])
        if problem:
            return problem
        self.cmds(["god 1", "portal fast", f"send e{ride['id']:08x} SetToMax"])
        deadline = time.monotonic() + RIDE_LIMIT
        time.sleep(2)
        while time.monotonic() < deadline:
            area = self.status().get("area")
            if area is not None and area != slot and self.settled():
                time.sleep(1)
                return ""
            time.sleep(1)
        return "no ride"

    def boss(self, world, mrea, slot, fight):
        """A boss fight (tools/shader_tour_bosses.py): the area loaded again (the fight starts from
        its new-game state), the kit, then the fight's recipe. Returns what went otherwise than
        planned, for the record."""
        self.reload(world, mrea, slot)
        self.quiet()
        # The fight's own cutscenes play (its stages, its death), fast; no card, so a save
        # station's cutscene skips its screen; the ammo a fight takes never runs out.
        self.cmds(SETUP + ["heal", "cardserial 0", "infammo all 1", "skipcine 0", f"cinespeed {CINE_SPEED}"])
        # A fight leaves its area changed (the death's layers, the boss's item), the world
        # sometimes stopped (an escape's timer, the credits): the game starts again for the next
        # step.
        self.restart = True
        return bosses.Fight(self, fight, world, mrea, slot).run()

    # --- the tour ---------------------------------------------------------------------------

    def export(self, name):
        """The launcher's export of the app's caches, pulled to <out>/<name>."""
        self.stop()
        q = self.quest
        q.launcher_action("export")
        target = self.out / name
        q.pull_folder(f"{q.files}/shader-cache-export", target)
        q.sh(f"rm -rf '{q.files}/shader-cache-export'", check=False)
        q.stop_game()  # the launcher the action brought up
        self.say(f"exported the caches to {target}")

    def find_kill_areas(self, tables):
        """{mrea: {"layers", "kinds", "objects"}} of the areas worth kills: per world the disc's
        cover of every creature kind, and the areas where the record says a kill found something
        (so no kind a kill met there is lost). None with --everywhere: every area."""
        if self.args.everywhere:
            return None
        found = enemies.plan(self.args.disc)
        picked = enemies.cover(found, [mrea for areas in tables.values() for _slot, mrea, _name in areas])
        _layout, record = steps.read_record()
        for step, row in record.items():
            what, _, where = step.partition(":")
            if what == "kills" and row["detail"]:
                picked.setdefault(where.split(":")[-1], [])
        return {mrea: {"layers": layers, "kinds": len(found.get(mrea, {}).get("kinds", {})),
                       "objects": found.get(mrea, {}).get("objects", {})}
                for mrea, layers in picked.items()}

    def plan(self):
        """[(step, world, area name, slot, mrea, what, start)] in tour order, every step there is."""
        if self.planned is not None:
            return self.planned
        cines = {} if self.args.no_cutscenes else cutscenes.plan(self.args.disc)
        grapples = enemies.grapple_areas(self.args.disc)
        # The ending's areas start the credits (tools/sweep_areas.sh), which end the run.
        tables = {world: [a for a in world_areas(world, self.args.disc) if not a[2].lower().startswith("game_end")]
                  for world in campaign()}
        self.kill_areas = self.find_kill_areas(tables)
        plan = []
        self.world_first = {}
        first_world = True
        for world, areas in tables.items():
            slot, mrea, name = areas[0]
            self.world_first[world] = mrea
            plan.append((f"beams:{world}", world, name, slot, mrea, "beams", None))
            if first_world:
                for suit in SUITS:
                    for hand in ("right", "left"):
                        plan.append((f"pause:{suit}:{hand}", world, name, slot, mrea, "pause", (suit, hand)))
                first_world = False
            else:
                plan.append((f"pause:{world}", world, name, slot, mrea, "pause", None))
            plan.append((f"map:{world}", world, name, slot, mrea, "map", None))
            for slot, mrea, name in areas:
                for what in ("visit", "suits", "lefthand", "kills", "shots"):
                    start = None
                    if what == "kills" and self.kill_areas is not None:
                        start = self.kill_areas.get(mrea)
                        if start is None:
                            continue
                    plan.append((f"{what}:{world}:{mrea}", world, name, slot, mrea, what, start))
                if grapples.get(mrea, {}).get("world") == world:
                    plan.append((f"grapple:{world}:{mrea}", world, name, slot, mrea, "grapple", None))
                area = cines.get(mrea)
                if not area or area["world"] != world:
                    continue
                for start in area["starts"]:
                    plan.append((f"cine:{mrea}:{start['id']:08x}.{start['state']}", world, name, slot, mrea,
                                 "cine", start))
                for ride in area["rides"]:
                    plan.append((f"ride:{mrea}:{ride['id']:08x}", world, name, slot, mrea, "ride", ride))
            named = {name: (slot, mrea) for slot, mrea, name in areas}
            for fight in bosses.FIGHTS:
                if fight["world"] != world:
                    continue
                if fight["area"] not in named:
                    raise SystemExit(f"boss:{fight['name']}: no area {fight['area']} in world {world}")
                slot, mrea = named[fight["area"]]
                plan.append((f"boss:{fight['name']}", world, fight["area"], slot, mrea, "boss", fight))
            slot, mrea, name = areas[-1]
            plan.append((f"death:{world}", world, name, slot, mrea, "death", None))
        self.planned = plan
        return plan

    def rooms_of(self):
        """The areas where the record says a step of the --rooms-of kinds added pipelines, or None
        without the option."""
        if not self.args.rooms_of:
            return None
        kinds = set(self.args.rooms_of.split(","))
        out = set()
        for step, row in self.steps.rows.items():
            what, _, where = step.partition(":")
            if what in kinds and row["new"] > 0:
                # <what>:<world>:<area>, or cine:<area>:<start>, ride:<area>:<dock>
                out.add(where.split(":")[0] if what in ("cine", "ride") else where.split(":")[-1])
        return out

    def to_run(self):
        """The steps this run runs, in tour order."""
        st = self.steps
        only = set(self.args.only.split(",")) if self.args.only else None
        rooms_of = self.rooms_of()
        plan = [p for p in self.plan() if st.wanted(p[0]) and (only is None or p[5] in only)
                and (rooms_of is None or p[5] not in ROOM_STEPS or p[4] in rooms_of)]
        return plan[:self.args.limit] if self.args.limit else plan

    def print_plan(self):
        """--plan: what a run would do, with the record's time for the steps it has measured."""
        self.steps = steps.Steps(self.out, self.args.all, print)
        plan = self.to_run()
        known = [self.steps.rows[p[0]]["seconds"] for p in plan if p[0] in self.steps.rows]
        for key, _world, name, _slot, _mrea, what, start in plan:
            extra = ""
            if what == "kills" and start:
                extra = f"  ({start['kinds']} kinds on the disc" + (
                    f", layers {', '.join(map(str, start['layers']))} on)" if start["layers"] else ")")
            print(f"{key}  {name}{extra}")
        kinds = {}
        for p in plan:
            kinds[p[5]] = kinds.get(p[5], 0) + 1
        print(f"{len(plan)} steps ({', '.join(f'{n} {k}' for k, n in kinds.items())}); the record has "
              f"{len(known)} of them, {sum(known) / 60:.0f} min")

    def run_step(self, key, world, slot, mrea, what, start):
        """One step, measured from its warp. Returns the record's detail for it."""
        st = self.steps
        self.enter(world, self.world_first[world])
        if what not in ("cine", "ride", "boss") and not self.kit:
            # A cutscene's world reload, or the cutscene itself, can leave the player without
            # the kit (after the Landing Site's cutscenes the dark visor was gone): give it again.
            self.cmds(SETUP)
            self.kit = True
        st.begin()
        if what in ("cine", "ride", "boss"):
            self.kit = False
            self.after_cutscene = True
        if what == "cine":
            return self.cine(world, mrea, slot, start)
        if what == "ride":
            return self.ride(world, mrea, slot, start)
        if what == "boss":
            return self.boss(world, mrea, slot, start)
        try:
            self.warp(slot, timeout=AFTER_CUTSCENE if self.after_cutscene else 180)
        except RuntimeError:
            if not self.after_cutscene:
                raise
            # The cutscene before left the world where a warp never lands: a new game in this
            # world, then the warp, measured from there.
            self.stop()
            self.enter(world, self.world_first[world])
            st.begin()
            self.warp(slot)
        self.after_cutscene = False
        if what == "visit":
            self.visit()
        elif what == "suits":
            self.cmds(["heal", "refill"])
            self.suits(("dark", "varia"))
            self.cmds(SUITS["light"])
        elif what == "lefthand":
            self.cmds(["heal", "refill"])
            self.left_hand(("light", "dark", "varia"))
            self.cmds(SUITS["light"])
        elif what == "shots":
            return self.shots()
        elif what == "grapple":
            return self.grapple()
        elif what == "beams":
            self.beams()
        elif what == "pause":
            if start:
                self.pause(*start)
            else:
                self.play(PAUSE)
        elif what == "map":
            self.cmds(["maprooms reveal"])
            self.play(MAP)
        elif what == "kills":
            only = [k for k in st.detail(key).split(",") if k] if not st.full else []
            if start and start["layers"]:
                # The layer stays on (the console only switches layers on): the game starts again
                # for the next step, so it measures the area as a new game has it.
                self.restart = True
                problem = self.layers_on(start["layers"])
                if problem:
                    self.say(f"  {problem}")
            cap = max(KILLS_PER_AREA, start["kinds"] if start else 0)
            return ",".join(self.kill_enemies(world, only, start["objects"] if start else None, cap))
        elif what == "death":
            self.cmds(["god 0", "kill"])
            # Once Samus has died, the game over stops the world's updates, and with them the
            # console: measure while she dies (tour() ends the step without the console).
            deadline = time.monotonic() + 8
            try:
                while time.monotonic() < deadline:
                    time.sleep(1)
                    st.poll(self.console, timeout=5)
            except (RuntimeError, OSError):
                pass
        return ""

    def tour(self):
        st = self.steps
        plan = self.to_run()
        self.say(f"{len(plan)} steps to run" + ("" if st.full else " (the record's cover, and the steps it does not list)"))
        for i, (key, world, name, slot, mrea, what, start) in enumerate(plan):
            t0 = time.monotonic()
            try:
                detail = self.run_step(key, world, slot, mrea, what, start)
                used = st.end(None if what == "death" else self.console, key, detail)
                status = f"ok, {used} pipelines" + (f", {detail}" if detail else "")
                if what == "death" or self.restart:
                    self.stop()  # the game is over, or its world stopped: the next step starts it again
                    self.restart = False
            except (RuntimeError, OSError, ConnectionError, subprocess.TimeoutExpired) as e:
                # A failed step stays out of done.txt, so --resume tries it again (once more).
                status = f"FAILED {e}"
                st.fail(key)
                self.pull_log(f"fail-{key.replace(':', '-')}.log")
                self.stop()
            self.say(f"[{i + 1}/{len(plan)}] {name} {key} {status} {time.monotonic() - t0:.0f}s")

    def pull_log(self, name):
        q = self.quest
        text = q.sh(f"cat '{q.log_path(self.profile)}' 2>/dev/null", check=False)
        if text:
            (self.out / name).write_text(text, encoding="utf-8")

    def write_settings(self):
        q = self.quest
        q.sh(f"rm -rf '{self.profile}'", check=False)
        q.sh(f"mkdir -p '{self.profile}'")
        with tempfile.TemporaryDirectory() as folder:
            local = Path(folder) / "settings.cfg"
            local.write_text(SETTINGS, encoding="utf-8", newline="\n")
            # Through the shared staging folder, under a plain name so nothing is left in it.
            q.sh(f"mkdir -p {sp.STAGING}")
            q.run("push", str(local), f"{sp.STAGING}/settings.cfg")
            q.sh(f"mv '{sp.STAGING}/settings.cfg' '{self.profile}/settings.cfg' && chmod 0666 '{self.profile}/settings.cfg'")
        q.sh(f"rmdir {sp.STAGING}", check=False)

    def run(self):
        q = self.quest
        q.require_device()
        q.refuse_if_playing()
        if not self.args.resume and (self.out / "done.txt").exists():
            raise SystemExit(f"{self.out / 'done.txt'} exists: --resume to go on, or move {self.out} away")
        self.out.mkdir(parents=True, exist_ok=True)
        self.steps = steps.Steps(self.out, self.args.all, self.say)
        if not self.args.export_only:
            self.plan()  # fails here, before the headset is touched, without the disc
        try:
            # Echoes logs to the app's folder whatever the profile: the player's logs are saved
            # here and put back at the end.
            q.keep_player_logs()
            q.stop_game()
            if not (self.out / "before" / "done").exists():
                self.export("before")
            if self.args.export_only:
                return
            q.pause_guardian()
            self.write_settings()
            self.tour()
            self.export("after")
            # The record keeps only the steps the tour plans now: a kill in an area the tour no
            # longer kills in takes no credit in the cover.
            keys = {p[0] for p in self.plan()}
            self.steps.finish(lambda step: step in keys)
            self.say(f"done; build the list with: python tools/primedgun_seed.py build <PC cache> "
                     f"{self.out / 'before' / 'pipeline_cache.db'} {self.out / 'after' / 'pipeline_cache.db'}")
        finally:
            self.stop()
            q.release()
            if self.forwarded:
                q.run("forward", "--remove", f"tcp:{PORT}", check=False)
            q.sh(f"rm -rf '{self.profile}'", check=False)
            q.stop_game()
            q.give_back_player_logs()


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--out", default=str(ROOT / "build" / "quest-tour"))
    p.add_argument("--all", action="store_true", help="run and measure every step, whatever the record says")
    p.add_argument("--resume", action="store_true", help="go on with an earlier tour's done.txt")
    p.add_argument("--limit", type=int, help="only the first N steps to run")
    p.add_argument("--only", help="only steps of these kinds (visit,suits,lefthand,kills,shots,grapple,cine,ride,"
                                  "beams,pause,map,boss,death)")
    p.add_argument("--no-cutscenes", action="store_true", help="leave the cutscenes and portal rides out")
    p.add_argument("--rooms-of", help="only the areas where the record says steps of these kinds added "
                                      "pipelines (e.g. suits,lefthand,shots)")
    p.add_argument("--everywhere", action="store_true",
                   help="kills in every area, not only where the disc and the record put enemies")
    p.add_argument("--plan", action="store_true", help="print the steps a run would take, and stop")
    p.add_argument("--export-only", action="store_true", help="export and pull the caches, nothing else")
    p.add_argument("--disc", help="the Echoes disc image, for the areas and cutscenes (default: MP2_DISC)")
    p.add_argument("--timeout", type=int, default=900, help="seconds for a start to bring its world up")
    p.add_argument("--adb", help="adb executable (default: the Android SDK's)")
    args = p.parse_args()
    tour = Tour(args)
    if args.plan:
        tour.print_plan()
    else:
        tour.run()
    return 0


if __name__ == "__main__":
    sys.exit(main())
