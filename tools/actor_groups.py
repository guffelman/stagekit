#!/usr/bin/env python3
"""Sort every actor of the game into a group, by the source file it lives in and what it is called."""

import argparse
import json
import re
from pathlib import Path

from engine_source import PROFILE, actor_names

ROOT = Path(__file__).resolve().parent.parent
OUTPUT = ROOT / "data/actor_groups.json"
FRIENDLY = ROOT / "data/names.json"

ANIMALS = {"Cow", "Do", "Fr", "Sq", "Ni", "Npc_ne", "Horse", "Bd", "Fish", "Saru", "NPC_TK", "Npc_ks", "GWolf",
           "Obj_toby", "MYNA", "myna2", "Npc_lf"}
BY_NAME = [
    ("chests", re.compile(r"chest", re.I)),
    ("doors", re.compile(r"\b(doors?|gates?|shutter)\b", re.I)),
    ("switches", re.compile(r"\b(switch|target|lever)\b", re.I)),
    ("carry", re.compile(r"\b(pots?|crates?|barrels?|skull|pumpkin|jar|iron ball)\b", re.I)),
    ("lights", re.compile(r"\b(torch|candle|chandelier|lantern|lamp)\b", re.I)),
]
BY_FILE = [
    ("people", r"npc_"),
    ("bosses", r"b_"),
    ("enemies", r"e_"),
    ("weather", r"kytag|smk_emt|obj_wind|vrbox"),
    ("areas", r"tag_|swc|andsw|swhit|scene_exit|.*_tag$|demo|level_se|path_line|set_bgobj|suspend"),
    ("doors", r"door|bg_obj_door|obj_.*(door|shutter|gate)"),
    ("chests", r"tbox|obj_.*tbox"),
    ("items", r"item|obj_item|obj_life|obj_smallkey|obj_.*(shield|sword)$"),
    ("switches", r"obj_sw|obj_.*sw$"),
]
BUGS = re.compile(r"^I_[A-Z][a-z]{2}$|^kab_[mo]$")


def files_by_process(engine):
    out = {}
    for path in (engine / "src/d/actor").glob("d_a_*.cpp"):
        for process, _ in PROFILE.findall(path.read_text(errors="replace")):
            out[process.lower()] = path.stem.removeprefix("d_a_")
    return out


def group_of(name, title, file):
    if name in ANIMALS:
        return "animals"
    if BUGS.match(name):
        return "bugs"
    first = next((group for group, prefix in BY_FILE[:3] if re.match(prefix, file)), None)
    if first:
        return first
    named = next((group for group, words in BY_NAME if words.search(title)), None)
    if named and not re.match(r"tag_|kytag", file):
        return named
    return next((group for group, prefix in BY_FILE[3:] if re.match(prefix, file)), "objects")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("engine", type=Path)
    options = parser.parse_args()
    titles = json.loads(FRIENDLY.read_text())["actors"]
    files = files_by_process(options.engine)
    groups = {}
    for name, process in actor_names(options.engine).items():
        group = group_of(name, titles.get(name, name), files.get(process.lower(), ""))
        groups.setdefault(group, []).append(name)
    lines = [f"{json.dumps(group)}: {json.dumps(sorted(names))}" for group, names in sorted(groups.items())]
    OUTPUT.write_text("{\n" + ",\n".join(lines) + "\n}\n")


if __name__ == "__main__":
    main()
