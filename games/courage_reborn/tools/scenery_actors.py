#!/usr/bin/env python3
import argparse
import json
import re
from pathlib import Path

from actor_groups import files_by_process
from engine_source import actor_names, strip_comments, strip_debug

OUTPUT = Path(__file__).resolve().parent.parent / "data/scenery_actors.json"
LIGHT_KIND = re.compile(r"\bsettingTevStruct\(\s*(\w+)\s*,")
SCENERY = 0xF0


def is_scenery(source):
    text = strip_debug(strip_comments(source.read_text(errors="replace")))
    kinds = [int(kind, 0) for kind in LIGHT_KIND.findall(text) if kind[0].isdigit()]
    as_scenery = sum(bool(kind & SCENERY) for kind in kinds)
    return as_scenery * 2 > len(kinds)


def main():
    parser = argparse.ArgumentParser(description="List the actors that the game lights like the room.")
    parser.add_argument("engine", type=Path)
    engine = parser.parse_args().engine
    files = files_by_process(engine)
    names = []
    for name, process in actor_names(engine).items():
        file = files.get(process.lower())
        if file and is_scenery(engine / f"src/d/actor/d_a_{file}.cpp"):
            names.append(name)
    OUTPUT.write_text(json.dumps(sorted(names), indent=0) + "\n")


if __name__ == "__main__":
    main()
