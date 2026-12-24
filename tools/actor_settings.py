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

NUMBER = r"(0x[0-9a-fA-F]+|\d+)"
SELF = r"(?:\(void\s*\*\)\s*)?(?:this|i_this|a_this|actor|i_actor)"
START = r"(\w+)\s*\([^(){}]*\)\s*(?:const)?\s*\{\s*return\s+(?:\(\w+\)\s*)?"
BITS = re.compile(START + rf"fopAcM_GetParamBit\s*\(\s*{SELF}\s*,\s*{NUMBER}\s*,\s*{NUMBER}\s*\)\s*;")
MASK = re.compile(START + rf"\(?\s*fopAcM_GetParam\s*\(\s*{SELF}\s*\)\s*(?:>>\s*{NUMBER})?\s*\)?\s*&\s*{NUMBER}\s*;")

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
    return sorted(out, key=lambda setting: setting[3])


def read_source(engine, path):
    header = engine / "include/d/actor" / (path.stem + ".h")
    texts = [file.read_text(errors="replace") for file in (path, header) if file.is_file()]
    return strip_debug(strip_comments("\n".join(texts)))


def actor_sources(engine):
    paths = source_paths(engine)
    return {name: paths[process.lower()] for name, process in actor_names(engine).items()
            if process.lower() in paths}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("engine", type=Path)
    parser.add_argument("output", type=Path, nargs="?", default=OUTPUT)
    options = parser.parse_args()
    overrides = json.loads(OVERRIDES.read_text())
    settings, actors = {}, {}
    for name, path in sorted(actor_sources(options.engine).items()):
        if path.stem not in settings:
            settings[path.stem] = overrides.get(path.stem) or read_settings(read_source(options.engine, path))
        if settings[path.stem]:
            actors[name] = path.stem
    unknown = overrides.keys() - settings.keys()
    if unknown:
        parser.error("no actor is made by " + ", ".join(sorted(unknown)))
    lines = [f"{json.dumps(key)}: {json.dumps(value)}" for key, value in settings.items() if value]
    options.output.write_text('{\n"actors": ' + json.dumps(actors) + ',\n"settings": {\n' + ",\n".join(lines) + "\n}\n}\n")


if __name__ == "__main__":
    main()
