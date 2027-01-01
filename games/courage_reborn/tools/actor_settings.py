"""Write data/actor_settings.json from the C++ of the game's engine.

Most actors name what they read from their record in one line functions. Those the
functions do not cover are described in setting_overrides.json, by source file:
[label, kind, word, first bit, bits, choices].
"""

import argparse
import json
import re
from pathlib import Path

from engine_source import actor_names, source_paths, strip_comments, strip_debug

ROOT = Path(__file__).resolve().parent.parent
OUTPUT = ROOT / "data/actor_settings.json"
OVERRIDES = Path(__file__).with_name("setting_overrides.json")

LIVE_WORDS = {"d_a_tbox": {"angleZ": "field_0x982"}}

NUMBER = r"(0x[0-9a-fA-F]+|\d+)"
SELF = r"(?:\(void\s*\*\)\s*)?(?:this|i_this|a_this|actor|i_actor)"
START = r"(\w+)\s*\([^(){}]*\)\s*(?:const)?\s*\{\s*return\s+(?:\(\w+\)\s*)?"
BITS = re.compile(START + rf"fopAcM_GetParamBit\s*\(\s*{SELF}\s*,\s*{NUMBER}\s*,\s*{NUMBER}\s*\)\s*;")
MASK = re.compile(START + rf"\(?\s*fopAcM_GetParam\s*\(\s*{SELF}\s*\)\s*(?:>>\s*{NUMBER})?\s*\)?\s*&\s*{NUMBER}\s*;")
SHIFTED = re.compile(START + rf"\(\s*fopAcM_GetParam\s*\(\s*{SELF}\s*\)\s*&\s*{NUMBER}\s*\)\s*>>\s*{NUMBER}\s*;")
TALK = re.compile(r"getFlowNodeNo\s*\([^)]*\)\s*\{.{0,200}?home\.angle\.x", re.S)
SAYS = ["Says", "talk", "angleX", 0, 16]

LABELS = [
    (r"(?:is|get|check)?_?(?:sw|switch|swbit|bitsw|switchbit)(?:no|bitno|bit)?_?(\d?)(?:no)?", "Switch", "switch"),
    (r"(?:get)?item(?:no)?(\d?)", "Item", "item"),
    (r"(?:get)?itembit(?:no)?(\d?)", "Collected flag", "taken"),
    (r"(?:get)?(?:path|rail)(?:id|no|index)?(?:fromparam)?(\d?)", "Path", "path"),
    (r"(?:get)?(?:ev|event)(?:id|no)?(\d?)", "Event", "event"),
    (r"(?:get)?(?:message|msg|flow|flownode)(?:id|no)?(\d?)", "Message", "number"),
    (r"(?:get)?starttime()", "From hour", "number"),
    (r"(?:get)?endtime()", "Until hour", "number"),
    (r"(?:get)?(?:room|readroom)(?:no|id)?(\d?)", "Room", "number"),
    (r"(?:get)?scene(?:no|num)?(\d?)", "Exit number", "number"),
    (r"(?:get)?(?:mdl|model)type()", "Model", "number"),
    (r"(?:get)?(?:name)?arg_?(\d?)", "Option", "number"),
]


WORDS = {
    "sw": "switch", "swbit": "switch", "bitsw": "switch", "swno": "switch", "swng": "switch",
    "no": "number", "num": "count", "anm": "animation", "msg": "message", "lr": "side", "pos": "place",
    "evet": "event", "eve": "event", "flg": "flag", "cng": "change", "pth": "path", "spped": "speed",
    "sene": "scene", "menber": "member", "tbox": "chest", "shtr": "shutter", "inf": "kind",
    "hankei": "radius", "hankei2": "radius 2", "vec": "direction", "del": "delete", "se": "sound",
    "disp": "shown", "stat": "state", "gra": "graphic", "prm": "option", "dir": "direction",
    "dist": "distance", "obj": "object", "volc": "volcano", "id": "number", "dest": "target",
}


OPENED = {
    "d_a_obj_kshutter", "d_a_obj_kgate", "d_a_obj_bmshutter", "d_a_obj_rope_bridge", "d_a_tag_Lv6Gate",
    "d_a_obj_lv4RailWall", "d_a_obj_thdoor", "d_a_obj_lv7bridge", "d_a_obj_warp_kbrg", "d_a_obj_warp_obrg",
    "d_a_obj_rgate", "d_a_obj_pdoor", "d_a_obj_lv6SwGate", "d_a_tag_TWgate", "d_a_scene_exit",
}
TRIGGER_LABELS = ["Turns on switch", "Stays gone once switch is on"]
WAIT_LABELS = ["Plays while on", "Needs switch", "Needs this switch", "Appears with switch", "Wakes with switch", "Starts when this is on"]
PLAIN_LABELS = ["Switch", "Switch 0", "Switch 1"]
SWITCH_MODES = {
    "d_a_tbox": ("Kind", {0: 1, 2: 1, 3: 1, 5: 1, 63: 1}, {1: 0}),
    "d_a_scene_exit": ("Opens with", {0: 2, 3: 4, 255: 1}, {}),
    "d_a_swc00": ("Behaviour", {3: 15, 4: 0, 5: 1, 6: 2, 8: 7}, {}),
    "d_a_tag_camera": ("Works while the switch is", {0: 1}, {}),
    "d_a_tag_lightball": ("Type", {number: 15 for number in range(15)}, {}),
    "d_a_obj_tornado2": ("Switch type", {0: 15}, {}),
    "d_a_obj_glowSphere": ("Option 1", {1: 0}, {0: 1, 255: 1}),
    "d_a_obj_chandelier": ("Option 1", {1: 0}, {}),
}
AREAS = {"d_a_swc00": {"shape": "Shape", "round": 3, "tenfold": "Ten times larger", "width": 100}}
FRESH = {"d_a_swc00": {"Ten times larger": 0}}


def in_words(name):
    name = re.sub(r"^(?:get|check|is|chk)_?|_?private$", "", name)
    words = re.sub(r"(?<=[a-z0-9])(?=[A-Z])|_", " ", name).lower().split()
    known = [word if (place, word) == (0, "no") else WORDS.get(word, word)
             for place, word in enumerate(words) if word not in ("param", "from")]
    return " ".join(known).capitalize() or "Option"


def describe(name, bits):
    for pattern, label, kind in LABELS:
        if found := re.fullmatch(pattern, name, re.I):
            number = found[1]
            return f"{label} {int(number) + (label == 'Option')}" if number else label, kind
    return in_words(name), "flag" if bits == 1 else "number"


def read_settings(text):
    found = {}
    for name, shift, bits in BITS.findall(text):
        found[name] = (int(shift, 0), int(bits, 0))
    for name, shift, mask in MASK.findall(text):
        found[name] = (int(shift or "0", 0), int(mask, 0).bit_length())
    for name, mask, shift in SHIFTED.findall(text):
        found[name] = (int(shift, 0), int(mask, 0).bit_length() - int(shift, 0))
    out, used = [], 0
    for name, (shift, bits) in found.items():
        mask = (1 << bits) - 1 << shift
        if mask & used or mask >> 32:
            continue
        used |= mask
        label, kind = describe(name, bits)
        if any(label == other[0] for other in out):
            label = f"{label} {sum(other[0].startswith(label) for other in out) + 1}"
        out.append([label, kind, "params", shift, bits])
    out.sort(key=lambda setting: setting[3])
    return [SAYS, *out] if TALK.search(text) else out


def read_source(engine, path):
    header = engine / "include/d/actor" / (path.stem + ".h")
    texts = [file.read_text(errors="replace") for file in (path, header) if file.is_file()]
    return strip_debug(strip_comments("\n".join(texts)))


def actor_sources(engine):
    paths = source_paths(engine)
    return {name: paths[process.lower()] for name, process in actor_names(engine).items()
            if process.lower() in paths}


def uses_switch(text, action):
    return re.search(rf"{action}Switch\s*\(", text, re.I) is not None


def first_label(rows, labels):
    found = {row[0]: index for index, row in enumerate(rows) if row[1] == "switch"}
    return next((found[label] for label in labels if label in found), None)


def place_of(rows, label):
    return next(place for place, row in enumerate(rows) if row[0] == label)


def switch_modes(settings):
    return {stem: {"setting": place_of(settings[stem], label), "connected": list(connected.items()), "alone": list(alone.items())}
            for stem, (label, connected, alone) in SWITCH_MODES.items()}


def area_shapes(settings):
    return {stem: {**area, **{key: place_of(settings[stem], area[key]) for key in ("shape", "tenfold")}}
            for stem, area in AREAS.items()}


def fresh_values(settings):
    return {stem: [(place_of(settings[stem], label), value) for label, value in values.items()]
            for stem, values in FRESH.items()}


def switch_roles(engine, paths, settings):
    triggers, waits = {}, {}
    for stem, rows in settings.items():
        turns_on = stem not in OPENED and uses_switch(read_source(engine, paths[stem]), "on")
        trigger = first_label(rows, TRIGGER_LABELS + PLAIN_LABELS) if turns_on else None
        wait = first_label(rows, WAIT_LABELS + ([] if turns_on else PLAIN_LABELS))
        if trigger is not None:
            triggers[stem] = trigger
        if wait is not None:
            waits[stem] = wait
    return {"triggers": triggers, "waits": waits, "modes": switch_modes(settings)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("engine", type=Path)
    parser.add_argument("output", type=Path, nargs="?", default=OUTPUT)
    options = parser.parse_args()
    overrides = json.loads(OVERRIDES.read_text())
    settings, actors, paths = {}, {}, {}
    for name, path in sorted(actor_sources(options.engine).items()):
        paths[path.stem] = path
        if path.stem not in settings:
            settings[path.stem] = overrides.get(path.stem) or read_settings(read_source(options.engine, path))
        if settings[path.stem]:
            actors[name] = path.stem
    unknown = overrides.keys() - settings.keys()
    if unknown:
        parser.error("no actor is made by " + ", ".join(sorted(unknown)))
    lines = [f"{json.dumps(key)}: {json.dumps(value)}" for key, value in settings.items() if value]
    options.output.write_text('{\n"actors": ' + json.dumps(actors) + ',\n"live": ' + json.dumps(LIVE_WORDS) + ',\n"switches": ' + json.dumps(switch_roles(options.engine, paths, settings)) + ',\n"areas": ' + json.dumps(area_shapes(settings)) + ',\n"fresh": ' + json.dumps(fresh_values(settings)) + ',\n"settings": {\n' + ",\n".join(lines) + "\n}\n}\n")


if __name__ == "__main__":
    main()
