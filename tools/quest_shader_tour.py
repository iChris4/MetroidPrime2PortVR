#!/usr/bin/env python3
"""Complete PrimedGun Echoes' shader list on a Quest 3: a scripted tour of every area.

The shipped list (assets/primedgun_pipeline_cache.db, tools/primedgun_seed.py) comes from caches
saved by play. This tour adds what play missed: it starts the game on the connected Quest in each
campaign world (a new game, tools/world_areas.py's slots), warps to every area slot, and in each
area faces four ways, switches every visor (the dark and echo visors redraw the area), uses the
morph ball with bombs, boost and a power bomb, and kills the area's enemies (`objs`, `face`,
`kill`), each kind once per world. The first area of each world also fires every beam through
every visor, charges, fires missiles and the four charge combos, seekers and the screw attack
(tools/drivers/pipeline_seed.con's in-game pass, paced by the clock): a pipeline does not depend on
the area's lights or fog (uniforms), so the arm cannon and its shots draw with the same ones
everywhere. Once per world the pause screen, and at its last area Samus dies. It runs on the Quest
because only a multiview device records the eye pipelines it draws with (MultiviewClip and
MultiviewFull rows).

    python tools/quest_shader_tour.py                 # the whole tour (hours), resumable
    python tools/quest_shader_tour.py --resume        # go on after a stop: done areas are skipped
    python tools/quest_shader_tour.py --limit 3       # the first three areas (a check of the setup)
    python tools/quest_shader_tour.py --export-only   # only export and pull the current caches

The area lists come from the disc on this computer (MP2_DISC, or --disc). Then build the list
from the PC's cache and the two Quest exports:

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
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import shader_pack as sp  # noqa: E402  Quest: adb, launcher actions, safety

ROOT = Path(__file__).resolve().parent.parent
PORT = 4780
PROFILE = "shadertour"
UPDATES = 60.0  # game updates a second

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
# The ball in every area (MOVES' two ball passes, shortened): bomb, boost, a power bomb.
BALL = [(0, "press x 4"), (60, "press b 4"), (40, "press a 50"), (80, "press y 4"), (130, "press a 4"),
        (60, "press x 4"), (60, "stick 0 0")]
# `objs` lines: "u046e 00350060  CClass   a03 (x, y, z)[  inactive]"
OBJ_RE = re.compile(r"^u([0-9a-fA-F]+)\s+[0-9a-fA-F]{8}\s+(\S+)\s+a(-?\d+)\s+\((-?[\d.]+), (-?[\d.]+), (-?[\d.]+)\)(.*)$")
NOT_ENEMIES = {"CPlayer", "CCollisionActor"}
KILLS_PER_AREA = 4  # new enemy kinds per area at most; a kind dies once per world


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
        self.out.mkdir(parents=True, exist_ok=True)
        self.profile = self.quest.profile(PROFILE)
        self.console = None
        self.log = open(self.out / "tour.log", "a", encoding="utf-8")
        self.forwarded = False
        self.killed = set()  # (world, class) of the enemy kinds killed in this run

    def say(self, message):
        line = f"{time.strftime('%H:%M:%S')} {message}"
        print(line, flush=True)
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
        self.wait_world(world, timeout=self.args.timeout)
        self.cmds(SETUP)

    def stop(self):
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

    def wait_world(self, world, timeout):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if self.status().get("world", "").lower() == world.lower() and self.settled():
                return
            time.sleep(2)
        raise RuntimeError(f"world {world} never came up")

    def warp(self, slot, timeout=180):
        self.cmds([f"warp {slot}"])
        deadline = time.monotonic() + timeout
        time.sleep(2)
        while time.monotonic() < deadline:
            if self.status().get("area") == slot and self.settled():
                return
            time.sleep(2)
        raise RuntimeError(f"area slot {slot} never came up")

    def area_actions(self, first_in_world):
        self.cmds(["heal", "refill"])
        for yaw in (90, 180, 270, 0):
            self.cmds([f"face {yaw}"])
            time.sleep(20 / UPDATES)
        if first_in_world:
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
            return
        for visor in VISORS[1:] + VISORS[:1]:  # scan, dark, echo, then back to combat
            self.cmds([f"visor {visor}"])
            time.sleep(45 / UPDATES)
        self.play(BALL)

    def kill_enemies(self, world):
        """Kills the enemies of the player's area, facing each, every kind (class) once per world.
        Returns the kinds killed."""
        status = self.status()
        area, pos = status.get("area"), status.get("pos")
        ok, listing = self.console.run("objs")
        if area is None or not pos or not ok:
            return []
        killed = []
        for line in listing.splitlines():
            m = OBJ_RE.match(line.strip())
            if not m or "inactive" in m.group(7):
                continue
            uid, kind = f"u{m.group(1)}", m.group(2)
            # Only the player's area ticks: an enemy of a neighbouring loaded area would not die.
            if kind.startswith("CScript") or kind in NOT_ENEMIES or int(m.group(3)) != area:
                continue
            if (world, kind) in self.killed:
                continue
            ok, info = self.console.run(f"obj {uid}")
            hp = re.search(r"^\s*hp (-?[\d.]+)/", info, re.M)
            if not ok or not hp or float(hp.group(1)) <= 0:
                continue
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
            if len(killed) >= KILLS_PER_AREA:
                break
        return killed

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

    def plan(self):
        plan = []
        for world in campaign():
            for slot, mrea, name in world_areas(world, self.args.disc):
                # The ending's areas start the credits (tools/sweep_areas.sh), which end the run.
                if name.lower().startswith("game_end"):
                    continue
                plan.append((world, slot, mrea, name))
        return plan

    def tour(self, done, progress):
        plan = [p for p in self.plan() if f"{p[0]}:{p[1]}" not in done]
        if self.args.limit:
            plan = plan[:self.args.limit]
        current = None
        beams_done = set()  # worlds whose first area fired every beam in this run
        for i, (world, slot, mrea, name) in enumerate(plan):
            key = f"{world}:{slot}"
            last_in_world = i + 1 == len(plan) or plan[i + 1][0] != world
            t0 = time.monotonic()
            try:
                # A fresh start per world keeps the headset's memory in check.
                if self.console is None or world != current:
                    self.start(world, mrea)
                    current = world
                    self.warp(slot)
                    self.area_actions(world not in beams_done)
                    self.play(PAUSE)
                else:
                    self.warp(slot)
                    self.area_actions(world not in beams_done)
                beams_done.add(world)
                killed = self.kill_enemies(world)
                status = "ok" + (f", killed {', '.join(killed)}" if killed else "")
                with open(progress, "a") as f:
                    f.write(key + "\n")
                if last_in_world:
                    # The death ends this game: the next world starts the game again.
                    current = None
                    try:
                        self.cmds(["god 0", "kill"])
                        time.sleep(8)
                        status += ", died"
                    except (RuntimeError, OSError, ConnectionError) as e:
                        status += f", death FAILED {e}"
                    self.stop()
            except (RuntimeError, OSError, ConnectionError) as e:
                # Failed areas stay out of done.txt, so --resume tries them again.
                status = f"FAILED {e}"
                self.pull_log(f"fail-{world}-{slot}.log")
                self.stop()
                current = None
            self.say(f"[{i + 1}/{len(plan)}] {name} {key} {status} {time.monotonic() - t0:.0f}s")

    def pull_log(self, name):
        q = self.quest
        text = q.sh(f"cat '{q.log_path(self.profile)}' 2>/dev/null", check=False)
        if text:
            (self.out / name).write_text(text, encoding="utf-8")

    def run(self):
        q = self.quest
        q.require_device()
        q.refuse_if_playing()
        progress = self.out / "done.txt"
        if not self.args.resume and progress.exists():
            raise SystemExit(f"{progress} exists: --resume to go on, or delete {self.out}")
        done = set(progress.read_text().split()) if progress.exists() else set()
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
            q.sh(f"rm -rf '{self.profile}'", check=False)
            self.tour(done, progress)
            self.export("after")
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
    p.add_argument("--resume", action="store_true", help="go on with an earlier tour's done.txt")
    p.add_argument("--limit", type=int, help="only the first N areas not done yet")
    p.add_argument("--export-only", action="store_true", help="export and pull the caches, nothing else")
    p.add_argument("--disc", help="the Echoes disc image, for the area lists (default: MP2_DISC)")
    p.add_argument("--timeout", type=int, default=900, help="seconds for a start to bring its world up")
    p.add_argument("--adb", help="adb executable (default: the Android SDK's)")
    args = p.parse_args()
    Tour(args).run()
    return 0


if __name__ == "__main__":
    sys.exit(main())
