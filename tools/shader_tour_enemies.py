#!/usr/bin/env python3
"""Echoes' enemies, for tools/quest_shader_tour.py: where each kind lives, read from the disc.

The tour's `kills` steps draw enemies dying. Only areas with enemies are worth that, and one area
per kind and world is enough (the tour kills a kind once per world). This reads every campaign
area's script layers on the disc and lists its creatures: the objects with a patterned-AI block
(property 0xB3774750, the one every CPatterned loader reads). A kind is the object's type and its
animated model (the block's animation set: ANCS id and character), so a Dark Pirate counts apart
from a Space Pirate. The bosses are left out: their fights start them, and the cutscene steps play
those.

The cover is the few areas of each world that hold all its kinds, picked greedily in tour order:
kinds on the layers a new game has on first (the MLVL's layer table), then, for a kind found only
on a layer that is off, an area where the tour switches that layer on for its kills (as it does for
a cutscene). Layers the developers left unused are never read (their names say so).

    python tools/shader_tour_enemies.py              # a summary and the cover
    python tools/shader_tour_enemies.py --json       # every area's kinds, as the tour reads them

It also lists the areas with grapple points, for the tour's `grapple` steps (grapple_areas).

The disc image is MP2_DISC, or --disc. Nothing from it is written anywhere but ids.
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

ID_MASK = 0x03FFFFFF  # an editor id without its layer bits, as the game's objects (and `objs`) hold it
PATTERNED = 0xB3774750  # the patterned-AI block (SLdrPatternedAITypedef)
ANIMATION = 0xE25FB08C  # its animation set: ANCS id, character, initial animation
# Boss types: their fights start them, and a boss woken or killed out of its fight runs its death
# script; the tour leaves them asleep (quest_shader_tour.NOT_WOKEN holds their classes).
GRAPPLE_POINT = "GRAP"  # CScriptGrapplePoint's object type
BOSSES = {"DRKS", "DSBS", "SNDB", "WORM", "SBS1", "SBS2", "DGRD", "DGHD", "EMS1", "EM2T", "EMS3", "IBBG",
          "ISJG", "ISBG", "SPLL", "SPLU"}
DEV_LAYER_WORDS = ("no load", "don't load", "dont load", "not used", "unused", "test", "junk")


def dev_layer(name):
    return any(word in name.lower() for word in DEV_LAYER_WORDS)


def properties(data):
    """{id: value bytes} of a property struct: u16 count, then per property u32 id, u16 size."""
    (count,) = struct.unpack_from(">H", data, 0)
    out, p = {}, 2
    for _ in range(count):
        pid, size = struct.unpack_from(">IH", data, p)
        out[pid] = data[p + 6:p + 6 + size]
        p += 6 + size
    return out


def model_of(props):
    """(ANCS id, character) of a creature's object properties, or None if it is not one."""
    try:
        _root, size = struct.unpack_from(">IH", props, 0)
        patterned = properties(props[6:6 + size]).get(PATTERNED)
        if patterned is None:
            return None
        anim = properties(patterned).get(ANIMATION)
    except struct.error:
        return None
    if anim is None or len(anim) < 8:
        return 0, 0  # a patterned object without an animation set: its type alone names it
    return struct.unpack_from(">II", anim, 0)


def layer_table(mlvl):
    """[[(on, name)] per layer] per area, from the layer table after the MLVL's area list."""
    world = ed.parse_mlvl(mlvl)
    r = ed.Rd(mlvl, world["end"])
    r.u32()  # MAPW
    r.u32()
    r.cstr()  # the default music
    bits = []
    for _ in range(r.u32()):
        count, high, low = r.u32(), r.u32(), r.u32()
        bits.append((count, high << 32 | low))
    names = [r.cstr() for _ in range(r.u32())]
    starts = [r.u32() for _ in range(r.u32())]
    return [[(bool(mask >> i & 1), names[starts[a] + i] if a < len(starts) and starts[a] + i < len(names) else "")
             for i in range(count)] for a, (count, mask) in enumerate(bits)]


def plan(disc=None):
    """{mrea hex: {"world": mlvl hex, "slot": n, "name": internal name, "kinds": {kind: {"layer", "on"}},
    "objects": {editor id hex: kind}}} for the campaign areas with creatures. A kind is
    "<type>/<ANCS>.<character>"; when an area has it on several layers, the one a new game has on
    is given. The editor ids are masked as the game's objects hold them."""
    if disc:
        os.environ["MP2_DISC"] = disc
    worlds = world_areas.mlvls()
    out = {}
    for wid, _name, _aliases in world_areas.CAMPAIGN:
        _mlvl_name, pak = worlds[int(wid, 16)]
        mlvl = pak.get(int(wid, 16))
        table = layer_table(mlvl)
        for area in ed.parse_mlvl(mlvl)["areas"]:
            # The ending's areas start the credits (tools/sweep_areas.sh), which end the run.
            if area["iname"].lower().startswith("game_end"):
                continue
            try:
                layers = ed.mrea_layers(pak.get(area["mrea"]))
            except (KeyError, AssertionError, struct.error):
                continue
            info = table[area["index"]] if area["index"] < len(table) else []
            kinds, objects = {}, {}
            for li, sec in enumerate(layers):
                on, name = info[li] if li < len(info) else (True, "")
                if dev_layer(name):
                    continue
                for kind_type, eid, props in ed.scly_objects(sec):
                    if kind_type in BOSSES:
                        continue
                    model = model_of(props)
                    if model is None:
                        continue
                    kind = f"{kind_type}/{model[0]:08X}.{model[1]}"
                    objects[f"{eid & ID_MASK:08x}"] = kind
                    if kind not in kinds or (on and not kinds[kind]["on"]):
                        kinds[kind] = {"layer": li, "on": on}
            if kinds:
                out[f"{area['mrea']:08x}"] = {"world": wid, "slot": area["index"], "name": area["iname"],
                                              "kinds": kinds, "objects": objects}
    return out


def grapple_areas(disc=None):
    """{mrea hex: {"world": mlvl hex, "points": n}} for the campaign areas with grapple points on a
    layer a new game has on (developers' layers left out)."""
    if disc:
        os.environ["MP2_DISC"] = disc
    worlds = world_areas.mlvls()
    out = {}
    for wid, _name, _aliases in world_areas.CAMPAIGN:
        _mlvl_name, pak = worlds[int(wid, 16)]
        mlvl = pak.get(int(wid, 16))
        table = layer_table(mlvl)
        for area in ed.parse_mlvl(mlvl)["areas"]:
            try:
                layers = ed.mrea_layers(pak.get(area["mrea"]))
            except (KeyError, AssertionError, struct.error):
                continue
            info = table[area["index"]] if area["index"] < len(table) else []
            points = 0
            for li, sec in enumerate(layers):
                on, name = info[li] if li < len(info) else (True, "")
                if on and not dev_layer(name):
                    points += sum(1 for kind_type, _eid, _props in ed.scly_objects(sec) if kind_type == GRAPPLE_POINT)
            if points:
                out[f"{area['mrea']:08x}"] = {"world": wid, "points": points}
    return out


def cover(areas, order=None):
    """{mrea: [layers to switch on]}: per world, the areas whose kills meet every kind of it, picked
    greedily (most kinds not met yet, then the earliest in `order`, the tour's area order; areas not
    in it are left out). Kinds on a layer a new game has on come first; a kind found only on an off
    layer then takes an area with that layer switched on."""
    rank = {mrea: i for i, mrea in enumerate(order)} if order is not None else {m: i for i, m in enumerate(areas)}
    picked = {}
    for world in dict.fromkeys(a["world"] for a in areas.values()):
        candidates = [m for m in areas if m in rank and areas[m]["world"] == world]

        def greedy(elements):
            left = set().union(*(elements(m) for m in candidates)) if candidates else set()
            while left:
                best = max(candidates, key=lambda m: (len(elements(m) & left), -rank[m]))
                gain = elements(best) & left
                if not gain:
                    break
                layers = picked.setdefault(best, set())
                layers.update(areas[best]["kinds"][k]["layer"] for k in gain if not areas[best]["kinds"][k]["on"])
                left -= gain

        on_kinds = {k for m in candidates for k, v in areas[m]["kinds"].items() if v["on"]}
        greedy(lambda m: {k for k, v in areas[m]["kinds"].items() if v["on"]})
        greedy(lambda m: {k for k in areas[m]["kinds"] if k not in on_kinds})
    return {m: sorted(layers) for m, layers in sorted(picked.items(), key=lambda p: rank[p[0]])}


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--disc", help="the disc image (default: MP2_DISC)")
    p.add_argument("--json", action="store_true", help="print every area's kinds as JSON")
    args = p.parse_args()
    areas = plan(args.disc)
    if args.json:
        json.dump(areas, sys.stdout)
        return 0
    picked = cover(areas)
    kinds = {(a["world"], k) for a in areas.values() for k in a["kinds"]}
    hidden = sorted(f"{w}:{k}" for w, k in kinds
                    if not any(a["world"] == w and a["kinds"].get(k, {}).get("on") for a in areas.values()))
    print(f"{len({k for _w, k in kinds})} creature kinds ({len(kinds)} counted per world) in {len(areas)} areas; "
          f"{len(picked)} areas meet them all, {sum(1 for layers in picked.values() if layers)} with a layer "
          f"switched on; {len(hidden)} kinds of a world only on layers that are off in a new game: "
          f"{', '.join(hidden) or 'none'}")
    for mrea, layers in picked.items():
        area = areas[mrea]
        print(f"{area['world']} {area['slot']:3} {mrea} {area['name'][:28]:28} {len(area['kinds']):2} kinds"
              + (f", layers {', '.join(map(str, layers))} on" if layers else "")
              + f"  {' '.join(sorted(area['kinds']))}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
