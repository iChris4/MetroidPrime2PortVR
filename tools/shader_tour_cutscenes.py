#!/usr/bin/env python3
"""Echoes' cutscenes and portal rides, for tools/quest_shader_tour.py: what starts each, read from
the disc.

A cutscene is a Sequence Timer (SQTR) whose sequence activates cameras (and moves the actors,
plays the effects); its script starts it with STRT, most often from a relay's ZERO, whose other
connections of that state set the scene. The tour plays one with the console's
`fire <object> <state>`, so this lists those (object, state) pairs for every area of the campaign:
the ones that start a camera's sequence or activate a camera, less those another one reaches. A
sequence nothing in its area starts is started directly, and so is a camera nothing activates.

A portal ride (the trip between Aether and Dark Aether) is a virtual dock's answer to SetToMax,
with the Portal Transition its PLAY connection names: the tour sends that message.

    python tools/shader_tour_cutscenes.py                # a summary and every start
    python tools/shader_tour_cutscenes.py --json         # the plan quest_shader_tour.py reads

The disc image is MP2_DISC, or --disc. Nothing from it is written anywhere but the plan's ids.
"""

import argparse
import json
import os
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import echoes_disc as ed  # noqa: E402
import world_areas  # noqa: E402  CAMPAIGN: the five worlds, in tour order

ID_MASK = 0x03FFFFFF  # an editor id without its layer bits, as the game's objects hold it
# The senders worth starting from first: what the script itself starts a cutscene with.
SENDER_ORDER = {"SRLY": 0, "TRGR": 1, "TIMR": 2}
# Sent as numbers: the console takes a state's or a message's FourCC value as well as its name.
START_MESSAGES = ("STRT", "RSTS")  # Start, ResetAndStart


def fourcc_value(text):
    return struct.unpack(">I", text.encode("latin1"))[0]


def layer_objects(sec):
    """(fourcc, editor id, [(state, message, target)]) of one script-layer section
    (echoes_disc.scly_objects' layout, with the connections it leaves out)."""
    count = struct.unpack_from(">I", sec, 10)[0]
    p = 14
    for _ in range(count):
        kind = sec[p:p + 4].decode("latin1")
        (ln,) = struct.unpack_from(">H", sec, p + 4)
        body = sec[p + 6:p + 6 + ln]
        eid, nc = struct.unpack_from(">IH", body, 0)
        conns = [(body[6 + 12 * k:10 + 12 * k].decode("latin1"), body[10 + 12 * k:14 + 12 * k].decode("latin1"),
                  struct.unpack_from(">I", body, 14 + 12 * k)[0] & ID_MASK) for k in range(nc)]
        yield kind, eid & ID_MASK, conns
        p += 6 + ln


def area_starts(layers):
    """([start], [ride]) of one area's script-layer sections. A start is {"id", "state" (a FourCC, or
    "play" for a sequence started directly, "direct" for a camera), "layers", "cameras", "sequences"
    (the sequence timers it starts, which only answer once active)}; a ride is
    {"id" (the dock), "layers"}."""
    objs = {}
    for li, sec in enumerate(layers):
        for kind, eid, conns in layer_objects(sec):
            objs[eid] = (kind, li, conns)
    cameras = {e for e, o in objs.items() if o[0] == "CAMR"}
    rides = []
    for e, (kind, layer, conns) in sorted(objs.items()):
        if kind != "DOCK":
            continue
        portal = [t for st, _msg, t in conns if st == "PLAY" and t in objs and objs[t][0] == "PRTT"]
        if portal:
            rides.append({"id": e, "layers": sorted({layer, objs[portal[0]][1]})})
    if not cameras:
        return [], rides
    # A sequence counts when it leads to a camera, itself or through the sequences it starts.
    sequences = {e for e, o in objs.items() if o[0] == "SQTR"}
    leads = {e for e in sequences if any(m == "ACTV" and t in cameras for _s, m, t in objs[e][2])}
    grew = True
    while grew:
        grew = False
        for e in sequences - leads:
            if any(m in START_MESSAGES and t in leads for _s, m, t in objs[e][2]):
                leads.add(e)
                grew = True

    def reach(sender, state):
        """Cameras, sequences and layers a firing of (sender, state) reaches through the script's
        own chain. state None: every connection (a sequence playing through)."""
        seen, cams, seqs, used = set(), set(), set(), {objs[sender][1]}
        todo = [(sender, state)]
        while todo:
            key = todo.pop()
            if key in seen:
                continue
            seen.add(key)
            for st, msg, target in objs[key[0]][2]:
                if (key[1] is not None and st != key[1]) or target not in objs:
                    continue
                kind, layer = objs[target][0], objs[target][1]
                if kind == "CAMR" and msg == "ACTV":
                    cams.add(target)
                    used.add(layer)
                elif kind == "SQTR" and msg in START_MESSAGES:
                    seqs.add(target)
                    used.add(layer)
                    todo.append((target, None))
                elif kind == "SRLY" and msg == "ZERO":
                    used.add(layer)
                    todo.append((target, "ZERO"))
                elif kind == "TIMR" and msg in START_MESSAGES:
                    used.add(layer)
                    todo.append((target, "ZERO"))
        return cams, seqs, used

    candidates = []
    for e, (kind, _layer, conns) in objs.items():
        # A camera's or a sequence's own connections are followed, not fired; a Portal Transition
        # only names its ride's camera paths.
        if kind in ("CAMR", "SQTR", "PRTT"):
            continue
        states = {st for st, msg, t in conns
                  if (msg == "ACTV" and t in cameras) or (msg in START_MESSAGES and t in leads)}
        for state in sorted(states):
            cams, seqs, used = reach(e, state)
            if cams:
                candidates.append((e, state, cams, seqs, used))
    # The longest chains first, and the script's usual starters before the rest.
    candidates.sort(key=lambda c: (-len(c[2]), SENDER_ORDER.get(objs[c[0]][0], 3), c[0], c[1]))
    starts, got_cams, got_seqs = [], set(), set()
    for e, state, cams, seqs, used in candidates:
        if cams <= got_cams and seqs <= got_seqs:
            continue
        got_cams |= cams
        got_seqs |= seqs
        starts.append({"id": e, "state": state, "layers": sorted(used), "cameras": len(cams),
                       "sequences": sorted(seqs)})
    # Sequences nothing in the area starts (another area's script, or the game's code, does).
    for e in sorted(leads - got_seqs, key=lambda s: -len(reach(s, None)[0])):
        if e in got_seqs:
            continue
        cams, seqs, used = reach(e, None)
        got_cams |= cams
        got_seqs |= seqs | {e}
        if cams:
            starts.append({"id": e, "state": "play", "layers": sorted(used), "cameras": len(cams),
                           "sequences": sorted(seqs | {e})})
    ride_cameras = {t for e, o in objs.items() if o[0] == "PRTT" for _s, _m, t in o[2]}
    for cam in sorted(cameras - got_cams - ride_cameras):
        if not any(m == "ACTV" and t == cam for o in objs.values() for _s, m, t in o[2]):
            starts.append({"id": cam, "state": "direct", "layers": [objs[cam][1]], "cameras": 1,
                           "sequences": []})
    return starts, rides


def plan(disc=None):
    """{mrea hex: {"world": mlvl hex, "slot": n, "name": internal name, "starts": [start],
    "rides": [ride]}} for the campaign areas that have any."""
    if disc:
        os.environ["MP2_DISC"] = disc
    worlds = world_areas.mlvls()
    out = {}
    for wid, _name, _aliases in world_areas.CAMPAIGN:
        _mlvl_name, pak = worlds[int(wid, 16)]
        for area in ed.parse_mlvl(pak.get(int(wid, 16)))["areas"]:
            # The ending's areas start the credits (tools/sweep_areas.sh), which end the run.
            if area["iname"].lower().startswith("game_end"):
                continue
            try:
                layers = ed.mrea_layers(pak.get(area["mrea"]))
            except (KeyError, AssertionError, struct.error):
                continue
            starts, rides = area_starts(layers)
            if starts or rides:
                out[f"{area['mrea']:08x}"] = {"world": wid, "slot": area["index"], "name": area["iname"],
                                              "starts": starts, "rides": rides}
    return out


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--disc", help="the disc image (default: MP2_DISC)")
    p.add_argument("--json", action="store_true", help="print the plan as JSON")
    args = p.parse_args()
    result = plan(args.disc)
    if args.json:
        json.dump(result, sys.stdout)
        return 0
    starts = [s for a in result.values() for s in a["starts"]]
    rides = sum(len(a["rides"]) for a in result.values())
    print(f"{len(result)} areas, {len(starts)} starts ({sum(s['state'] in ('play', 'direct') for s in starts)} "
          f"direct), {sum(s['cameras'] for s in starts)} cameras, {rides} portal rides")
    for mrea, area in result.items():
        for s in area["starts"]:
            print(f"{area['world']} {area['slot']:3} {mrea} {area['name'][:28]:28} e{s['id']:08x} {s['state']:6} "
                  f"{s['cameras']:2} cameras  layers {s['layers']}")
        for r in area["rides"]:
            print(f"{area['world']} {area['slot']:3} {mrea} {area['name'][:28]:28} e{r['id']:08x} ride   "
                  f"           layers {r['layers']}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
