import json
import re
import struct
import sys
from pathlib import Path

HERE = Path(__file__).parent
NAMES = "include/d/d_particle_name.h"
PARTS = re.compile(r"(_[A-Z]\d?|\d\d?_[A-Z]+\d*|\d\d[A-Z]+\d*|\d\d)$")
IN_SCENE = 0x8000
FRAMES_AT = 0x6E
MOST_PARTS = 12


def read_names(source):
    text = (source / NAMES).read_text()
    return {int(number, 16): name
            for number, name in re.findall(r"/\* 0x([0-9A-F]+) \*/ ID_(\w+)", text)}


def read_effects(path):
    data = path.read_bytes()
    at = 16
    for _ in range(struct.unpack_from(">H", data, 8)[0]):
        number, blocks = struct.unpack_from(">HH", data, at)
        at += 8
        frames = 0
        for _ in range(blocks):
            kind, size = struct.unpack_from(">4sI", data, at)
            if kind == b"BEM1":
                frames = struct.unpack_from(">h", data, at + FRAMES_AT)[0]
            at += size
        yield number, frames == 0


def title_of(code, words):
    if code in words["titles"]:
        return words["titles"][code]
    parts = code.split("_")[2:]
    return " ".join(words["words"].get(part, part.lower()) for part in parts).capitalize() or code


def kind_of(code, words):
    return next((kind for kind, marks in words["kinds"].items()
                 if any(mark in code for mark in marks)), "other")


def main(source, files):
    names = read_names(Path(source))
    words = json.loads((HERE / "effect_words.json").read_text())
    effects = {}
    seen = set()
    for path in sorted(Path(files).glob("*.jpc"), key=lambda path: (path.stem != "common", path.stem)):
        for number, loops in read_effects(path):
            if number in seen:
                continue
            seen.add(number)
            name = names[number & ~IN_SCENE].upper()
            code = PARTS.sub("", name)
            effect = effects.setdefault((code, path.stem), {
                "code": code, "title": title_of(code, words), "kind": kind_of(code, words),
                "file": path.stem, "loops": False, "parts": []})
            effect["parts"].append(number)
            effect["loops"] = effect["loops"] or loops
    shown = (effect for effect in effects.values() if len(effect["parts"]) <= MOST_PARTS)
    rows = sorted(shown, key=lambda effect: effect["parts"][0])
    text = ",\n".join(json.dumps(row) for row in rows)
    (HERE.parent / "data/effects.json").write_text(f"[\n{text}\n]\n")


if __name__ == "__main__":
    main(*sys.argv[1:])
