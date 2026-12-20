#!/usr/bin/env python3
"""Echoes' boss fights, for tools/quest_shader_tour.py's `boss` steps: how each starts and how the
console takes it through every stage.

The tour's kills leave bosses asleep (a boss killed out of its fight runs its death script there),
but a fight draws what nothing else does: the attacks, the projectiles, the stage effects and
cutscenes, the death. A boss step loads the boss's area again, gives the kit (god mode, infinite
ammo), starts the fight as its script does, and follows a recipe:

    ("do", "<console line>")          commands (`;` between several); a refused one is noted, not
                                      fatal. `wait <s>` waits there, `hitparts <owner> <max hp>
                                      <weapon>` kills every live part of the owner with that health,
                                      `ball 0|1` leaves or forms the morph ball, `front <part>
                                      <root> [d]` stands the player d units past a part, away from
                                      the root, `slot <owner> <state> [<start> [<code>...]]` the
                                      morph ball and a bomb on the owner's next part while it is
                                      in that state (Fight.bomb_slot),
                                      `reload` loads the area again (a layer swap's objects come
                                      with the area); `e<id>/<max hp>` in a line is an active
                                      part of e<id> (the line is skipped when none is)
    ("await", "<condition>", s)       wait until `exists <id>`, `active <id>`, `gone <id>` (dead or
                                      deleted), `class <filter>` (an active object of that class),
                                      `hp <id> <n>` (at most n), `fsm <id> <state>[|<state>...]` or
                                      `layer <n>` holds (`&` between several: all), at most s
                                      seconds; the fight ends there when it never does
    ("fight", s)                      the fight runs: the boss faced and shot at; the stage ends
                                      after s seconds, or sooner once it has drawn nothing new for
                                      BOSS_IDLE seconds
    ("lower", id, f[, weapon[, hit]]) `damage` until the boss's health is at most f of its maximum
                                      (0: dead); `hit` names the part that takes the hits when the
                                      root passes them through
    ("force", id, state, s)           `fsm`: an attack the fight would not pick by itself, s seconds
    ("each", "<class>", [lines], s)   the lines for every active object of a class ({id} its uid)
    ("react", "<class>|id", table, until, s)
                                      a stage that waits for the player: each active object of the
                                      class gets the lines its state has in the table, until the
                                      condition holds (Fight.do_react)
    ("focus", id)                     what the fight faces and shoots at from now on
    ("death", s)                      the death: its script and cutscenes, prompts answered, until
                                      nothing new is drawn (at most s seconds)
    ("ending", s)                     the same, through the ending's areas, until the credits stop
                                      the world (the console then stays silent: the step ends there)

An id is `e<editor id>` (stable on the disc; unique ids change between runs), or `e<id>/<max hp>`
for a part of it (`parts`: a heart, a tentacle's box, a body sphere; `*`: any part): the first live
one with that maximum health. Damage goes through the boss's own handling (`damage`: a player
shot), so its health stages run as in play; `kill` skips them, and ends only a stage that no
damage ends. Stage health and attacks come from the module notes (docs/module-analysis/) and the
disc's properties.

Not here: the Dark Samus of Sanctuary's 0j_cliff_hall_loop (the opening of the rooftop fight: she
leaves for the rooftop, with no death of her own), and the Caretaker drones (no boss type: the
kills draw them).

    python tools/shader_tour_bosses.py            # the fights, their areas and recipe lengths
"""

import json
import math
import re
import socket
import sys
import time

POLL = 2.0  # seconds between two looks at what the fight draws with
STALL = 1.5  # seconds without a game update that mean a prompt has stopped the world
BOSS_IDLE = 15.0  # seconds of a stage without a pipeline new to the step that end it early
BOSS_SHOT = 3.0  # seconds between two shots at the boss
SHOT_MARGIN = 0.05  # of the boss's health kept above the next stage: shots must not skip a stage
LOWER_LIMIT = 30.0  # seconds a boss may refuse hits (an immune moment) before the recipe goes on
SLOT_WAIT = 15.0  # seconds `slot` waits for the state that lets a bomb slot take the ball
DEATH_GAP = 3.0  # seconds without a cutscene camera after which a death's cutscene is over
ENDING_REPLY = 15  # seconds a reply may take in the ending: the credits silence the console
BEAMS = ["power", "dark", "light", "annihilator"]
SHOTS = ["", "charged", "", "missile"]

# `obj` and `objs` lines: "u08f7 0041012d  CDarkSamus  a65 (61.8, 438.1, 164.3)[  inactive]"; a
# Windows build's class names read "class CDarkSamus".
OBJ_RE = re.compile(r"^u([0-9a-fA-F]+)\s+([0-9a-fA-F]{8})\s+(?:class |struct )?(\S+)\s+a(-?\d+)"
                    r"(?:\s+\((-?[\d.]+), (-?[\d.]+), (-?[\d.]+)\))?(.*)$")
HP_RE = re.compile(r"^\s*hp (-?[\d.]+)/(-?[\d.]+)", re.M)
FSM_RE = re.compile(r"^\s*fsm (\S+)", re.M)
# `parts` lines: "u0a1c hp 250/250 (12.0, -4.5, 30.2)[  inactive]"
PART_RE = re.compile(r"^u([0-9a-fA-F]+) hp (-?[\d.]+)/(-?[\d.]+) \((-?[\d.]+), (-?[\d.]+), (-?[\d.]+)\)(.*)$")
LAYER_RE = re.compile(r"^(\d+) (on|off)")

# Amorbis's rounds (`react` tables, state -> (lines, after, every)): a stampede is shown for a
# while, then a hit on the head (the worm's first part) drains its stampede armour; clinging to the
# sphere, a hit takes the head armour, the ball is stood in front of the sucking head, and bombs
# go off in the mouth.
AMORBIS_STAMPEDE = {"Stampede": (["damage {id+1} 150"], 6, 3)}
AMORBIS_BITE = {"RotateToPlayer": (["ball 0", "damage {id+1} 300"], 1, 4),
                "SuckAir": (["ball 1", "front {id+1} {id} 4"], 0, 0.5),
                "BallInMouth": (["press a 2"], 0.5, 1.5)}
AMORBIS_UP = "Start|SelectStampedePoint|SeekStampedePoint|Stampede"  # a worm out for its round
AMORBIS_OFF = "JumpOffSphere|Deactivate|UnderGround|" + AMORBIS_UP  # a bitten worm off the sphere

# The Boost Guardian's puddle between two boosts: bombs on it (90 damage breaks it; past a share
# of that, which shrinks with each stage, it boosts again first).
BOOST_PUDDLE = {"IngSpotPathFind": (["damage e001c016e/1000 10 0 bomb"], 0, 0.7)}
BOOST_BODY = "BoostModeRetreat|WaitForFSMTransition|BecomeCorporeal"  # the puddle broken

# Quadraxis: a knee's armour off (each message frees one knee) and the first knee left hit.
QUADRAXIS_KNEE = ("send e00350060 InternalMessage1; send e00350060 InternalMessage3; "
                  "send e00350060 InternalMessage5; send e00350060 InternalMessage7; "
                  "damage e00350060/300 400")
# Its third stage: the head's retreat, as a worn-down gravity repulsor starts it (the codes the
# Stage3Logic FSM runs from ShouldRetreat to SeekMotionPath); the ride on the retreat platform
# that follows is the one time its bomb slots are on and hold a morph ball; the ball on the next
# slot, a bomb.
QUADRAXIS_SLOT = ("slot e0035000f FollowRetreatPath SeekMotionPath SetImmuneToDamage SelectRetreatPlatform"
                  " SetStunnedPosition")
# A round of its second stage: the antenna out and hit, the echo targets hit while the stunned
# head shows them (the echo visor on), the head's splitters left to fight, then broken. The last
# round ends at its echo target: the third stage starts by destroying the splitters out.
QUADRAXIS_ROUND = [
    ("do", "send e00350060 Open; wait 3; damage e00350060/250 300; visor echo; wait 0.5"),
    ("each", "EchoTarget", ["damage {id} 1000"], 0),
    ("fight", 8),
    ("do", "visor combat"),
    ("fight", 20),
    ("each", "SplitterMainChassis", ["damage {id} 100000"], 1),
    ("fight", 10),
]

# The Spider Guardian's stun: the bombs' resisted hits use up its stun health.
SPIDER_STUN = "send e0014007a InternalMessage1; damage e0014007a 20 0 bomb; wait 2; damage e0014007a 20 0 bomb"
# Its six phases: the stun, the puzzle's relays (one more in the last two), the phase's coil. The
# last coil's hit kills it, and its death follows straight on.
SPIDER_PHASES = [step for coil, relays in (("00140096", 1), ("0014009c", 1), ("00140097", 1),
                                           ("00140099", 1), ("00140098", 2), ("0014009e", 3))
                 for step in (("do", SPIDER_STUN), ("fight", 8),
                              ("do", "send e0014007a InternalMessage4; " * relays
                               + f"fire e{coil} Entered; damage e0014007a 100"),
                              ("fight", 12))][:-1]

# The fights, by world in the tour's order, each world's in story order. `area` is the MLVL's
# internal name; `focus` what the fight faces and shoots at first; `shots` False where shots would
# do the recipe's work (a boss whose stages come from something other than its health).
FIGHTS = [
    # Temple Grounds. The last Dark Samus (Sky Temple Gateway): her intro layer loads the battle
    # layers itself. Stage 1 holds her at 1 hp until 78 %; stage 2 is the phazon enrage, which only
    # phazon hurts (`phazon 1`: a full charge fires it), so `kill` ends it. Her death plays the
    # ending's real-time scenes through the game_end areas (left out of the other steps) into the
    # credits.
    {"name": "darksamus3", "world": "3bfa3eff", "area": "12_temple_finalgate_dark", "focus": "e002a0001",
     "recipe": [
         ("do", "phazon 1; layer 13"),
         ("await", "active e002a0001", 90),
         ("fight", 40),
         ("lower", "e002a0001", 0.7),
         ("fight", 30),
         ("do", "press a 150; wait 3; press a 150; wait 3"),
         ("do", "kill e002a0001"),
         ("ending", 360),
     ]},
    # Great Temple. The Alpha Splinter (Temple Sanctuary): the gate's trigger starts the Ing's
    # snatch; five dark Splinters first, then the Alpha, which the Ing possess below 4820 hp (600 hp
    # from there on).
    {"name": "alphasplinter", "world": "863fcd72", "area": "07_temple_mothlordsanctuary", "focus": "e000200ff",
     "recipe": [
         ("do", "fire e0002000d Entered"),
         ("await", "layer 6", 90),
         ("await", "active e0002029f", 30),
         ("fight", 10),
         ("do", "kill e0002029f; wait 1; kill e000202ab; wait 1; kill e0002029c; wait 1; kill e0002029d; wait 1;"
                " kill e0002029e"),
         ("await", "active e000200ff", 60),
         ("fight", 20),
         ("lower", "e000200ff", 0.95),
         ("await", "hp e000200ff 600", 40),
         ("fight", 25),
         ("force", "e000200ff", "MegaSplinterSpit", 5),
         ("force", "e000200ff", "Pounce", 5),
         ("lower", "e000200ff", 0.5),
         ("fight", 20),
         ("lower", "e000200ff", 0),
         ("death", 90),
     ]},
    # Emperor Ing, the three stages in one step (Sky Temple): each stage's death plays the next
    # stage's cutscene; the escape after the last starts a timer that kills even in god mode, so
    # the step ends with the death's cutscene.
    {"name": "emperoring", "world": "863fcd72", "area": "07_temple_mothlordsanctuary_dark", "focus": "e000b0003",
     "shots": False,
     "recipe": [
         ("do", "send e000b013d SetToZero"),
         ("await", "active e000b0003", 90),
         ("fight", 20),
         # The first stage: with its tentacles cut the heart comes out for a while, and only
         # then takes hits (`lower` waits for it); the heart's collider belongs to the heart
         # actor (e000b0015), and its health becomes the boss's.
         ("do", "hitparts e000b0003 40 power"),
         ("lower", "e000b0003", 0.65, "power", "e000b0015/700"),
         ("fight", 15),
         ("force", "e000b0003", "JumpRope", 6),
         ("force", "e000b0003", "WarpAttack", 8),
         ("fight", 10),
         ("do", "hitparts e000b0003 40 power"),
         ("lower", "e000b0003", 0.32, "power", "e000b0015/700"),
         ("fight", 15),
         ("force", "e000b0003", "TauntAttack", 8),
         ("fight", 10),
         ("do", "hitparts e000b0003 40 power"),
         ("lower", "e000b0003", 0, "power", "e000b0015/700"),
         ("await", "class EmperorIngStage2Tentacle", 90),
         ("fight", 20),
         # The second stage: the floor's tentacles take hits only while up in an attack (`fsm
         # Attack` raises each), and from a power bomb only; the last one's death starts the
         # third stage.
         ("each", "EmperorIngStage2Tentacle", ["fsm {id} Attack", "wait 1", "damage {id}/0 31 0 powerbomb"], 2),
         ("await", "class EmperorIngStage3", 90),
         ("focus", "e000b0094"),
         ("fight", 20),
         # The third stage: its heart takes one colour of shot at a time (`any`), its own health
         # first, then the boss's; each `lower` twice, as one can run out of time while the eye
         # stays shut (EyeShut, Dodge).
         ("lower", "e000b0094", 0.7, "any", "e000b0094/*"),
         ("lower", "e000b0094", 0.7, "any", "e000b0094/*"),
         ("force", "e000b0094", "LightSwarmAttack", 8),
         ("force", "e000b0094", "LightBeamAttack", 6),
         ("force", "e000b0094", "DarkBeamAttack", 6),
         ("force", "e000b0094", "GenerateDarkFliers", 8),
         ("fight", 20),
         ("lower", "e000b0094", 0.35, "any", "e000b0094/*"),
         ("lower", "e000b0094", 0.35, "any", "e000b0094/*"),
         ("force", "e000b0094", "PortalAttack", 6),
         ("force", "e000b0094", "Stampede", 6),
         ("force", "e000b0094", "JumpSlideAttack", 6),
         ("force", "e000b0094", "GroundPound", 6),
         ("fight", 20),
         ("lower", "e000b0094", 0, "any", "e000b0094/*"),
         ("lower", "e000b0094", 0, "any", "e000b0094/*"),
         ("death", 120),
     ]},
    # Agon Wastes. The Bomb Guardian (Agon Temple): the arena's trigger lowers the gates and the
    # Ing snatch the worm (160 hp from then on); its attacks change at 120, 80 and 40 hp, and the
    # bomb fountain, in its machine, is never picked.
    {"name": "bombguardian", "world": "42b935e4", "area": "03_sand_temple", "focus": "e001a009c", "shots": False,
     "recipe": [
         ("do", "fire e001a0051 Entered"),
         ("await", "active e001a009c", 40),
         ("fight", 25),
         ("lower", "e001a009c", 0.62),
         ("fight", 20),
         ("lower", "e001a009c", 0.37),
         ("fight", 20),
         ("force", "e001a009c", "BombFountainAttack", 10),
         ("lower", "e001a009c", 0.12),
         ("fight", 20),
         ("lower", "e001a009c", 0),
         ("death", 60),
     ]},
    # The Jump Guardian (Dark Agon's Battleground... 02_sand_sandfalls_dark): its root passes hits
    # to its joints; jumps and portals change at 550, 275 and 100 hp, and only an ambush jump's
    # hit is lethal, so `kill` ends it.
    {"name": "jumpguardian", "world": "42b935e4", "area": "02_sand_sandfalls_dark", "focus": "e001900e9",
     "recipe": [
         ("do", "send e00190120 SetToZero"),
         ("await", "active e001900e9", 40),
         ("fight", 25),
         ("lower", "e001900e9", 0.7, "power", "e001900e9/*"),
         ("fight", 20),
         ("lower", "e001900e9", 0.45, "power", "e001900e9/*"),
         ("fight", 20),
         ("lower", "e001900e9", 0.2, "power", "e001900e9/*"),
         ("fight", 20),
         ("lower", "e001900e9", 0.08, "power", "e001900e9/*"),
         ("fight", 20),
         ("do", "kill e001900e9"),
         ("death", 60),
     ]},
    # Amorbis (Dark Agon Temple): worms that stampede until hits on the armour stop them, then
    # cling to the sphere and attack; a destroyed head armour makes the worm suck the ball in, and
    # bombs in its mouth crack the sphere, which starts the next round with one worm more (two:
    # the double charge, three: the triple). Forced states skip the round's count, so the step
    # plays the rounds (AMORBIS_*).
    {"name": "amorbis", "world": "42b935e4", "area": "03_sand_temple_dark", "focus": "e00240008", "shots": False,
     "recipe": [
         ("do", "fire e002401a0 Entered"),
         ("await", "active e00240008", 90),
         ("react", "SandBoss", AMORBIS_STAMPEDE, "fsm e00240008 RotateToPlayer", 60),
         ("fight", 25),
         ("react", "e00240008", AMORBIS_BITE, f"fsm e00240009 {AMORBIS_UP}", 90),
         # Two worms: the first bitten jumps off the sphere, the second cracks it.
         ("react", "SandBoss", AMORBIS_STAMPEDE, None, 40),
         ("fight", 30),
         ("react", "e00240008", AMORBIS_BITE, f"fsm e00240008 {AMORBIS_OFF}", 60),
         ("react", "e00240009", AMORBIS_BITE, f"fsm e00240006 {AMORBIS_UP}", 60),
         # Three worms, the last stage: the last one bitten dies.
         ("react", "SandBoss", AMORBIS_STAMPEDE, None, 40),
         ("fight", 30),
         ("react", "e00240008", AMORBIS_BITE, f"fsm e00240008 {AMORBIS_OFF}", 60),
         ("react", "e00240009", AMORBIS_BITE, f"fsm e00240009 {AMORBIS_OFF}", 60),
         ("react", "e00240006", AMORBIS_BITE, "gone e00240006", 60),
         ("death", 90),
     ]},
    # The first Dark Samus (Agon's Main Reactor... 10_sand_alamostorage): stages at 50 % and 10 %;
    # leaving the first plays her angry cutscene.
    {"name": "darksamus1", "world": "42b935e4", "area": "10_sand_alamostorage", "focus": "e002e00c4",
     "recipe": [
         ("do", "fire e002e0264 Entered"),
         ("await", "active e002e00c4", 60),
         ("fight", 40),
         ("lower", "e002e00c4", 0.48),
         ("fight", 40),
         ("lower", "e002e00c4", 0.08),
         ("fight", 25),
         ("lower", "e002e00c4", 0),
         ("death", 90),
     ]},
    # Torvus Bog. The Alpha Blogg (Hydrochamber Storage): its layers are off in a new game.
    {"name": "alphablogg", "world": "3dfd2249", "area": "11_swamp_bloggtank", "focus": "e00390104",
     "recipe": [
         ("do", "layer 2"),
         ("await", "layer 2", 30),
         ("do", "layer 4"),
         ("await", "layer 4", 30),
         ("do", "tp -159 -150 -126; fire e0039012d Entered"),
         ("await", "active e00390104", 40),
         ("fight", 30),
         ("force", "e00390104", "ChargeAttack", 8),
         ("lower", "e00390104", 0.65, "missile"),
         ("fight", 20),
         ("force", "e00390104", "Taunt", 6),
         ("lower", "e00390104", 0.32, "missile"),
         ("fight", 25),
         ("lower", "e00390104", 0, "missile"),
         ("death", 60),
     ]},
    # The Grapple Guardian (Dark Torvus' Grapple Guardian room): crystal hits pull it into the
    # grapple; the tail breaks.
    {"name": "grappleguardian", "world": "3dfd2249", "area": "08_swamp_grappleguardian_dark", "focus": "e003b003d",
     "recipe": [
         ("do", "tp -168 25 -28; fire e003b0052 Entered"),
         ("await", "active e003b003d", 40),
         ("fight", 30),
         ("do", "var e003b003d gren.scanned 1; var e003b003d gren.crystal 4"),
         ("fight", 15),
         ("force", "e003b003d", "GrappleBreak", 5),
         ("do", "var e003b003d gren.tail 1"),
         ("fight", 20),
         ("lower", "e003b003d", 0, "missile"),
         ("death", 60),
     ]},
    # The Boost Guardian (Dark Torvus' Undertemple): hits on its body spheres reach its health and,
    # past a share of it, turn it into the puddle that boosts at the player; only bombs laid on
    # the puddle between two boosts bring the body back (BOOST_PUDDLE). Its attacks change at a
    # third and two thirds of its health; no shots, which would turn it into the puddle again
    # before the next stage's hit. A hit that ends it in a moment its animation marks as safe
    # leaves it at 1 hp, so the last `lower` tries again until one is lethal. The Boost Ball's
    # pickup then plays the attainment cutscene.
    {"name": "boostguardian", "world": "3dfd2249", "area": "06_swamp_boostballguardian_dark", "focus": "e001c016e",
     "shots": False,
     "recipe": [
         ("do", "tp 14.9 290 58; fire e001c01f8 Zero"),
         ("do", "wait 10; fire e001c01e7 Zero"),
         ("await", "active e001c016e", 60),
         ("fight", 20),
         ("lower", "e001c016e", 0.8, "power", "e001c016e/1000"),
         ("await", "fsm e001c016e BoostAttack", 40),
         ("react", "e001c016e", BOOST_PUDDLE, f"fsm e001c016e {BOOST_BODY}", 90),
         ("fight", 20),
         ("lower", "e001c016e", 0.55, "power", "e001c016e/1000"),
         ("await", "fsm e001c016e BoostAttack", 40),
         ("react", "e001c016e", BOOST_PUDDLE, f"fsm e001c016e {BOOST_BODY}", 90),
         ("fight", 20),
         ("lower", "e001c016e", 0.25, "power", "e001c016e/1000"),
         ("await", "fsm e001c016e BoostAttack", 40),
         ("react", "e001c016e", BOOST_PUDDLE, f"fsm e001c016e {BOOST_BODY}", 90),
         ("fight", 20),
         ("lower", "e001c016e", 0, "power", "e001c016e/1000"),
         ("death", 60),
         ("do", "fire e001c006c Arrived"),
         ("death", 60),
     ]},
    # Chykka (Dark Torvus Arena): the cocoon, the larva (stages at 1050 and 400 hp), then the
    # script's cutscene into the adult, which turns dark and light by forced states.
    {"name": "chykka", "world": "3dfd2249", "area": "04_swamp_temple_dark", "focus": "e002001c1",
     "recipe": [
         ("do", "fire e002001fd Zero"),
         ("do", "wait 12; damage e002003e1 30 0 missile; wait 1; damage e002003e9 30 0 missile; wait 1;"
                " damage e002003ea 30 0 missile; wait 1; damage e002003ec 30 0 missile"),
         ("await", "active e002001c1", 60),
         ("fight", 30),
         ("lower", "e002001c1", 0.86),
         ("fight", 20),
         ("force", "e002001c1", "TongueLoop", 8),
         ("lower", "e002001c1", 0.32),
         ("fight", 20),
         ("force", "e002001c1", "Vomit", 8),
         ("lower", "e002001c1", 0),
         ("await", "active e002002ca", 120),
         ("focus", "e002002ca"),
         ("fight", 30),
         ("force", "e002002ca", "Reel", 8),
         ("force", "e002002ca", "BecomeDarkFlyer", 20),
         ("force", "e002002ca", "BecomeLightFlyer", 20),
         ("force", "e002002ca", "BecomeDarkFlyer", 20),
         ("force", "e002002ca", "DeathSequence", 5),
         ("death", 90),
     ]},
    # The Power Bomb Guardian (Dark Torvus' Undertemple... 11_swamp_bloggtank_dark): health does
    # not move it; each of the four bomb slots blown costs it a support (a cutscene), the fourth
    # its life.
    {"name": "powerbombguardian", "world": "3dfd2249", "area": "11_swamp_bloggtank_dark", "focus": "e003c000c",
     "shots": False,
     "recipe": [
         ("do", "tp -159 -106 -138; fire e003c0234 Entered"),
         ("do", "wait 5; send e003c000c SetToZero"),
         ("await", "active e003c000c", 40),
         ("fight", 30),
         ("do", "fire e003c01e0 Dead"),
         ("fight", 25),
         ("do", "fire e003c01d8 Dead"),
         ("fight", 25),
         ("do", "fire e003c01fd Dead"),
         ("fight", 25),
         ("do", "fire e003c020c Dead"),
         ("death", 90),
     ]},
    # Sanctuary Fortress. The Spider Guardian (Dynamo Works... 06_cliff_spiderballguardian): the
    # room's first trigger swaps its layers, which load when the area does again; then the intro.
    # Six phases: bombs stun it (`damage` bomb: its stun health takes only resisted hits), the
    # puzzle's relays move it on (InternalMessage4), and its charge into the phase's electric coil
    # costs it a sixth of its health (`damage` 100 stands for the coil's hit).
    {"name": "spiderguardian", "world": "1baa96c2", "area": "06_cliff_spiderballguardian", "focus": "e0014007a",
     "shots": False,
     "recipe": [
         ("do", "fire e00140485 Entered"),
         ("await", "layer 13", 20),
         ("do", "wait 3; reload"),
         ("await", "exists e0014007a", 60),
         ("do", "fire e001402b5 Entered"),
         ("await", "fsm e0014007a Patrol", 60),
         ("fight", 15),
     ] + SPIDER_PHASES + [
         ("death", 60),
     ]},
    # Quadraxis (Dark Sanctuary's Hive Temple... 09_cliff_temple_dark): the knees' armour comes
    # off on the body's internal messages (what the echo-visor locks send in play) and each knee
    # then breaks to a hit; with the four down the head leaves the body. Each round of the second
    # stage opens the body's antenna, whose hit stuns the head: its echo targets come out, one
    # breaks, and splitters are sent. With the three gone the body goes, and the armourless head
    # dies once both its bomb slots are broken (QUADRAXIS_*).
    {"name": "quadraxis", "world": "1baa96c2", "area": "09_cliff_temple_dark", "focus": "e00350060",
     "recipe": [
         ("do", "fire e003500e9 Entered"),
         ("await", "active e00350060", 90),
         ("fight", 25),
         *[step for _ in range(6) for step in (("do", QUADRAXIS_KNEE), ("fight", 10))],
         ("await", "fsm e00350060 Crippled", 40),
         ("focus", "e0035000f"),
         ("fight", 20),
         *QUADRAXIS_ROUND, *QUADRAXIS_ROUND, *QUADRAXIS_ROUND[:5],
         ("await", "gone e00350060", 30),
         ("fight", 30),
         ("do", QUADRAXIS_SLOT),
         ("fight", 12),
         ("do", QUADRAXIS_SLOT),
         ("death", 90),
     ]},
    # The rooftop Dark Samus (Sanctuary's Aerie... 10_cliff_rooftop): the arrival starts the fight;
    # stages at 80, 60, 40, 20 and 10 % (two of them invisible, with the freeze beam).
    {"name": "darksamus2", "world": "1baa96c2", "area": "10_cliff_rooftop", "focus": "e0041012d",
     "recipe": [
         ("await", "active e0041012d", 60),
         ("fight", 30),
         ("lower", "e0041012d", 0.79),
         ("fight", 30),
         ("lower", "e0041012d", 0.59),
         ("fight", 30),
         ("lower", "e0041012d", 0.39),
         ("fight", 30),
         ("lower", "e0041012d", 0.19),
         ("fight", 25),
         ("lower", "e0041012d", 0.09),
         ("fight", 25),
         ("lower", "e0041012d", 0),
         ("death", 90),
     ]},
]


class Fight:
    """One boss fight's recipe, run against the tour's console (quest_shader_tour.Tour). The tour
    has loaded the area (world, mrea, slot) and given the kit."""

    def __init__(self, tour, fight, world, mrea, slot):
        self.tour = tour
        self.fight = fight
        self.where = (world, mrea, slot)
        self.focus = fight.get("focus")
        self.shots = fight.get("shots", True)
        self.floor = 0.0  # the next stage's share of the boss's health: shots stay above it
        self.notes = []  # what went otherwise than planned: the record's detail
        self.classes = {}  # e<id> -> its class, for `objs`
        now = time.monotonic()
        self.polled = self.last_new = self.last_shot = self.pressed = now
        self.frame, self.moved, self.presses = None, now, 0
        self.shot = 0
        self.timeout = 120  # seconds a reply may take (ENDING_REPLY in the ending)

    def run(self):
        """The recipe. Returns what went otherwise than planned, for the record."""
        recipe = self.fight["recipe"]
        for i, action in enumerate(recipe):
            later = [a[2] for a in recipe[i:] if a[0] == "lower"]
            self.floor = later[0] if later else 0.0
            self.tour.say(f"  {self.fight['name']}: {' '.join(str(a) for a in action)[:110]}")
            if getattr(self, "do_" + action[0])(*action[1:]) == "over":
                break
        return "; ".join(self.notes)

    # --- the console -------------------------------------------------------------------------

    def run_line(self, line):
        return self.tour.console.run(line, timeout=self.timeout)

    def say(self, text):
        self.tour.say(f"  {self.fight['name']}: {text}")

    def note(self, text):
        self.say(text)
        self.notes.append(text.replace("\t", " "))

    def status(self):
        ok, text = self.run_line("status --json")
        for line in text.splitlines() if ok else []:
            if line.startswith("{"):
                try:
                    return json.loads(line)
                except ValueError:
                    return {}
        return {}

    def obj(self, ident):
        """(hp, max hp, fsm, active) of an object, or None once it is gone."""
        ident = self.resolve(ident)
        if ident is None:
            return None
        ok, text = self.run_line(f"obj {ident}")
        if not ok or not text:
            return None
        first = text.splitlines()[0]
        m = OBJ_RE.match(first.strip())
        if m:
            self.classes[ident] = m.group(3)
        hp, fsm = HP_RE.search(text), FSM_RE.search(text)
        return (float(hp.group(1)) if hp else None, float(hp.group(2)) if hp else None,
                fsm.group(1) if fsm else "", "inactive" not in first)

    def parts(self, owner):
        """[(uid, hp, max hp, active, position)] of the collision actors an object owns."""
        ok, text = self.run_line(f"parts {owner}")
        out = []
        for line in text.splitlines() if ok else []:
            m = PART_RE.match(line.strip())
            if m:
                out.append((f"u{m.group(1)}", float(m.group(2)), float(m.group(3)), "inactive" not in m.group(7),
                            tuple(float(m.group(i)) for i in (4, 5, 6))))
        return out

    def resolve(self, ident, active=False):
        """An id as the console takes it: `e<id>/<max hp>` is a live part of e<id> with that maximum
        health (`*`: any), an active one first, or None; with `active`, only an active one (a boss
        whose forms swap their parts, the Boost Guardian's body and puddle, takes hits only on the
        form it is in: an inactive part keeps them and passes them all on at its next hit)."""
        if "/" not in ident:
            return ident
        owner, full = ident.split("/", 1)
        found = [(uid, on) for uid, hp, top, on, _pos in self.parts(owner)
                 if hp > 0 and (full == "*" or abs(top - float(full)) < 0.5) and (on or not active)]
        found.sort(key=lambda part: not part[1])
        return found[0][0] if found else None

    def position(self, ident):
        """Where an object is (`objs` of its class), or None."""
        if ident not in self.classes and self.obj(ident) is None:
            return None
        ok, text = self.run_line(f"objs {self.classes.get(ident, '')}")
        for line in text.splitlines() if ok else []:
            m = OBJ_RE.match(line.strip())
            if m and m.group(5) is not None and (m.group(2).lower() == ident[1:].lower().rjust(8, "0")
                                                 or f"u{m.group(1).lower()}" == ident.lower()):
                return [float(m.group(i)) for i in (5, 6, 7)]
        return None

    def health(self):
        info = self.obj(self.focus) if self.focus else None
        if info is None:
            return f"{self.focus} gone"
        return f"{self.focus} hp {info[0]:.0f}/{info[1]:.0f}" if info[0] is not None else f"{self.focus} no hp"

    # --- the passing time --------------------------------------------------------------------

    def tick(self, aim=True):
        """Half a second of the fight: what it drew with taken, a prompt answered, the boss faced
        and now and then shot at. Returns the status."""
        now = time.monotonic()
        if now - self.polled >= POLL:
            self.polled = now
            if self.tour.steps.poll(self.tour.console, timeout=self.timeout):
                self.last_new = now
        status = self.status()
        if status.get("frame") != self.frame:
            self.frame, self.moved, self.presses = status.get("frame"), now, 0
        elif now - self.moved > STALL and now - self.pressed > STALL:
            # A message box holds the world (an item's, a hint's): B answers No, A closes it.
            self.run_line(f"press {('b', 'a')[self.presses % 2]} 6")
            self.presses += 1
            self.pressed = now
        if aim and self.focus and status.get("pos") and not status.get("cinematic"):
            self.aim(status["pos"], now)
        time.sleep(0.5)
        return status

    def aim(self, pos, now):
        """Faces the boss (0 = +y, 90 = +x), so what it does is in view, and now and then shoots at
        it while its health stays clear of the next stage."""
        target = self.position(self.focus)
        if target is None:
            return
        dx, dy, dz = target[0] - pos[0], target[1] - pos[1], target[2] - pos[2] - 1.5
        yaw = math.degrees(math.atan2(dx, dy))
        pitch = max(-50.0, min(50.0, math.degrees(math.atan2(dz, math.hypot(dx, dy) or 1.0))))
        self.run_line(f"aim {yaw:.0f} {pitch:.0f}")
        if not self.shots or now - self.last_shot < BOSS_SHOT:
            return
        info = self.obj(self.focus)
        if info is None or not info[1] or info[0] is None or info[0] <= (self.floor + SHOT_MARGIN) * info[1]:
            return
        self.last_shot = now
        self.run_line(f"beam {BEAMS[self.shot // len(SHOTS) % len(BEAMS)]}")
        self.run_line(f"shoot {self.focus} {SHOTS[self.shot % len(SHOTS)]}".rstrip())
        self.shot += 1

    def wait(self, seconds, aim=True):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            self.tick(aim)

    # --- the recipe's actions ----------------------------------------------------------------

    def do_do(self, text, quiet=False):
        for line in [part.strip() for part in text.split(";") if part.strip()]:
            words = line.split()
            if words[0] == "wait":
                self.wait(float(words[1]))
            elif words[0] == "hitparts":
                self.hit_parts(words[1], float(words[2]), words[3])
            elif words[0] == "ball":
                # The morph ball wanted (1) or not (0): X toggles it, so it is pressed only when
                # the player is the other way, and not again while the change is under way.
                if (self.status().get("morph") in ("morphed", "morphing")) != (words[1] == "1"):
                    self.run_line("press x 4")
            elif words[0] == "front":
                self.stand_in_front(*words[1:])
            elif words[0] == "slot":
                self.bomb_slot(*words[1:])
            elif words[0] == "reload":
                # The area loaded again keeps the world's layer changes: a dynamic layer a trigger
                # swapped in has its objects only then.
                self.tour.reload(*self.where)
                self.tour.quiet()
            else:
                # A part named by its owner and health is whichever of them is active now (the
                # Boost Guardian's puddle, only there between two boosts).
                parts = {token: self.resolve(token, active=True)
                         for token in re.findall(r"\b(?:e[0-9a-fA-F]{8}|u[0-9a-fA-F]{4})/\S+", line)}
                if None in parts.values():
                    continue
                for token, uid in parts.items():
                    line = line.replace(token, uid)
                ok, reply = self.run_line(line)
                if not ok and not quiet:
                    self.note(f"{line}: {reply.splitlines()[-1][3:]}")

    def stand_in_front(self, part, root, distance="4"):
        """`front <part> <root> [d]`: the player d units past the part on the line from the root
        through it (in front of a head that sucks the ball in, Amorbis's)."""
        p, r = self.position(part), self.position(root)
        if p is None or r is None:
            return
        dx, dy = p[0] - r[0], p[1] - r[1]
        d = math.hypot(dx, dy) or 1.0
        self.run_line(f"tp {p[0] + dx / d * float(distance):.2f} {p[1] + dy / d * float(distance):.2f} {p[2] - 1:.2f}")

    def bomb_slot(self, owner, state, start=None, *codes):
        """`slot <owner> <state> [<start> [<code>...]]`: the owner's FSM codes run and it is put in
        the start state; once it is in `state`, the morph ball goes on its first active live part
        and a bomb hits there, again while the part stands and the state lasts; a second time
        round if the state ends first. Quadraxis's head holds a ball sitting on a bomb slot only
        on its retreat ride (its slots on, its root off), and only a held ball's slot takes a
        bomb. Nothing once the owner is gone."""
        broken, miss = False, "never on it"
        for _ride in range(2):
            info = self.obj(owner)
            if info is None or (info[0] is not None and info[0] <= 0):
                return
            for code in codes:
                self.run_line(f"codecall {owner} {code}")
            if start:
                self.run_line(f"fsm {owner} {start}")
            # The ball is asked for again until the player is in it: a press can go unheard.
            for _ in range(3):
                self.do_do("ball 1")
                end = time.monotonic() + 2.0
                while time.monotonic() < end and self.status().get("morph") != "morphed":
                    time.sleep(0.2)
                if self.status().get("morph") == "morphed":
                    break
            end = time.monotonic() + SLOT_WAIT
            while time.monotonic() < end and (info := self.obj(owner)) is not None and info[2] != state:
                self.tick(aim=False)
            part = next((uid for uid, hp, _top, on, _pos in self.parts(owner) if on and hp > 0), None)
            if info is None or info[2] != state or part is None:
                self.say(f"{owner}: no {state} with a part to bomb")
                continue
            while not broken and (info := self.obj(owner)) is not None and info[2] == state:
                # The part moves with its owner: the ball is put back on it until it is held there.
                for _ in range(6):
                    found = next((p for p in self.parts(owner) if p[0] == part), None)
                    if found is None:
                        break
                    x, y, z = found[4]
                    self.run_line(f"tp {x:.2f} {y:.2f} {z - 0.7:.2f}")
                    time.sleep(0.05)
                time.sleep(0.3)
                status = self.status()
                self.run_line(f"damage {part} 1000 bomb")
                found = next((p for p in self.parts(owner) if p[0] == part), None)
                broken = found is None or found[1] <= 0
                if not broken:
                    # Where the ball was, for the log: held, it sits 0.7 below the part's centre.
                    pos = status.get("pos")
                    if found and pos:
                        miss = f"{math.dist(found[4], (pos[0], pos[1], pos[2] + 0.7)):.1f} from it, {status.get('morph')}"
                    self.wait(1.0, aim=False)
            self.say(f"{owner}: {part} " + ("broken" if broken else f"not broken (the ball {miss})"))
            if broken:
                break
        self.do_do("ball 0")
        self.wait(2.0, aim=False)

    def hit_parts(self, owner, full, weapon):
        """Kills each live part of the owner with that maximum health (a tentacle's box, a heart),
        a moment apart, so each reaction is drawn."""
        hit = 0
        for uid, hp, top, _active, _pos in self.parts(owner):
            if hp > 0 and abs(top - full) < 0.5:
                self.run_line(f"damage {uid} {hp + 1:.0f} 0 {weapon}")
                hit += 1
                self.wait(1.0)
        if not hit:
            self.note(f"no part of {owner} with {full:.0f} hp")

    def do_await(self, condition, seconds):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            if self.holds(condition):
                return
            self.tick(aim=False)
        # What the rest of the recipe waited for never came (the fight did not start, or a stage
        # did not come): it would only send its lines to nothing.
        self.note(f"no {condition} after {seconds} s: the fight ends here")
        return "over"

    def holds(self, condition):
        if "&" in condition:
            return all(self.holds(part.strip()) for part in condition.split("&"))
        what, *rest = condition.split()
        if what in ("exists", "active", "gone", "hp", "fsm"):
            info = self.obj(rest[0])
            if what == "exists":
                return info is not None
            if what == "gone":
                return info is None or (info[0] is not None and info[0] <= 0)
            if info is None:
                return False
            if what == "active":
                return info[3]
            if what == "hp":
                return info[0] is not None and info[0] <= float(rest[1])
            return info[2] in rest[1].split("|")
        if what == "class":
            ok, text = self.run_line(f"objs {rest[0]}")
            return ok and any(OBJ_RE.match(line.strip()) and "inactive" not in line for line in text.splitlines())
        if what == "layer":
            ok, text = self.run_line("layers")
            return ok and any(m.group(1) == rest[0] and m.group(2) == "on"
                              for m in map(LAYER_RE.match, text.splitlines()) if m)
        raise ValueError(f"unknown condition {condition}")

    def do_fight(self, seconds):
        start = time.monotonic()
        self.last_new = max(self.last_new, start)
        states = []  # the boss's states while the stage ran, for the tour's log
        while time.monotonic() - start < seconds and time.monotonic() - self.last_new < BOSS_IDLE:
            self.tick()
            info = self.obj(self.focus) if self.focus else None
            if info is not None and info[2] and info[2] not in states:
                states.append(info[2])
        self.say(f"{time.monotonic() - start:.0f} s, {self.health()}, states {' '.join(states) or '-'}")

    def do_focus(self, ident):
        self.focus = ident

    def do_force(self, ident, state, seconds):
        ok, reply = self.run_line(f"fsm {ident} {state}")
        if not ok:
            self.note(f"fsm {ident} {state}: {reply.splitlines()[-1][3:]}")
            return
        self.wait(seconds)

    def do_each(self, cls, lines, seconds):
        ok, text = self.run_line(f"objs {cls}")
        uids = [f"u{m.group(1)}" for m in (OBJ_RE.match(line.strip()) for line in text.splitlines())
                if ok and m and "inactive" not in m.group(8)]
        if not uids:
            self.note(f"no active {cls}")
        for uid in uids:
            self.do_do("; ".join(line.replace("{id}", uid) for line in lines))
            self.wait(seconds)

    def do_react(self, cls, table, until, seconds):
        """Plays a fight whose stages wait for the player (Amorbis's sucked-in ball): every active
        object of the class is watched, and one in a state of the table gets that state's lines,
        `{id}` its uid and `{id+n}` the uid n further (its parts follow it). A table entry is
        (lines, after, every): first after `after` seconds in the state, then every `every`
        seconds (0: once) while it stays. Ends once `until` holds, or after s seconds."""
        start = time.monotonic()
        entered = {}  # uid -> (state, since, last run)
        seen = {}  # uid -> the states it went through, for the tour's log
        while time.monotonic() - start < seconds:
            if until and self.holds(until):
                break
            # A class, or one object (e<id>): Amorbis's worms take the ball one at a time.
            ok, text = self.run_line(f"obj {cls}" if re.fullmatch(r"e[0-9a-fA-F]{8}", cls) else f"objs {cls}")
            for m in (OBJ_RE.match(line.strip()) for line in (text.splitlines() if ok else [])):
                if not m or "inactive" in m.group(8):
                    continue
                uid = f"u{m.group(1)}"
                info = self.obj(uid)
                if info is None:
                    continue
                now = time.monotonic()
                state, since, last = entered.get(uid, (None, now, None))
                if info[2] != state:
                    state, since, last = info[2], now, None
                    seen.setdefault(uid, []).append(state)
                entry = table.get(state)
                if entry is not None:
                    lines, after, every = entry
                    if now - since >= after and (last is None or (every and now - last >= every)):
                        last = now
                        self.do_do("; ".join(re.sub(r"\{id(?:\+(\d+))?\}",
                                                    lambda g: f"u{int(uid[1:], 16) + int(g.group(1) or 0):04x}", line)
                                             for line in lines), quiet=True)
                entered[uid] = (state, since, last)
            self.tick(aim=False)
        else:
            if until:
                self.note(f"no {until} after {seconds} s")
        self.say(f"{time.monotonic() - start:.0f} s, "
                 + "; ".join(f"{uid} {' '.join(states)}" for uid, states in seen.items() if states))

    def do_lower(self, ident, fraction, weapon="power", hit=None):
        """Hits until the boss's health is at most `fraction` of its maximum; a refused hit (an
        immune moment, no active part to take it) is tried again while the fight goes on. The
        weapon `any` goes through BEAMS and the missile, on to the next each time the part
        refuses one (a boss whose weak spot changes colour)."""
        end = time.monotonic() + LOWER_LIMIT
        weapons = BEAMS + ["missile"] if weapon == "any" else [weapon]
        pick = 0
        while True:
            info = self.obj(ident)
            if info is None or info[0] is None:
                if fraction > 0:
                    self.note(f"{ident} gone before {fraction:.0%}")
                return
            hp, full = info[0], info[1]
            if hp <= 0 or (fraction > 0 and hp <= fraction * full):
                self.say(f"{ident} hp {hp:.0f}/{full:.0f}")
                return
            target = self.resolve(hit or ident, active=True)
            if target is not None:
                amount = hp - fraction * full + (1 if fraction == 0 else 0)
                ok, reply = self.run_line(f"damage {target} {max(1.0, amount):.0f} 0 {weapons[pick % len(weapons)]}")
                took = re.search(r"hp (-?[\d.]+) -> (-?[\d.]+)", reply)
                if not ok or not took or float(took.group(2)) >= float(took.group(1)):
                    pick += 1
            if time.monotonic() > end:
                self.note(f"{ident} stayed at {hp:.0f}/{full:.0f} (wanted {fraction:.0%})")
                return
            self.wait(1.0)

    def do_death(self, seconds):
        """Follows the death: its cutscenes and prompts, until nothing new is drawn."""
        start = time.monotonic()
        self.last_new = start
        last_cine = None
        while time.monotonic() - start < seconds:
            status = self.tick(aim=False)
            now = time.monotonic()
            if status.get("cinematic"):
                last_cine = now
            if (now - start > 8 and (last_cine is None or now - last_cine > DEATH_GAP)
                    and now - self.last_new >= BOSS_IDLE and now - self.moved < STALL):
                self.say(f"death over after {now - start:.0f} s ({'a cutscene' if last_cine else 'no cutscene'})")
                return
        self.note(f"death still drawing after {seconds} s")

    def do_ending(self, seconds):
        """The death into the ending's areas, until the credits: they stop the world, and the
        console with it (the step's measure is then what the polls took)."""
        self.timeout = ENDING_REPLY
        end = time.monotonic() + seconds
        areas = []
        try:
            while time.monotonic() < end:
                status = self.tick(aim=False)
                if status.get("area") is not None and (not areas or areas[-1] != status["area"]):
                    areas.append(status["area"])
        except (OSError, ConnectionError, socket.timeout):
            self.tour.console.close()
            self.tour.console = None
            self.note(f"credits after areas {','.join(map(str, areas))}")
            return "over"
        self.note(f"no credits after {seconds} s (areas {','.join(map(str, areas))})")
        return "over"


def main():
    for fight in FIGHTS:
        print(f"{fight['world']} {fight['area']:34} boss:{fight['name']:18} {len(fight['recipe']):3} actions")
    return 0


if __name__ == "__main__":
    sys.exit(main())
