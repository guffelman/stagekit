#!/usr/bin/env python3
import argparse
import json
import re
from pathlib import Path

OUTPUT = Path(__file__).resolve().parent.parent / "data/actor_types.luau"
ACTOR = "fopAc_ac_c"
KINDS = {"bool": "boolean", "str": "string"}
NUMBER = re.compile(r"^[uif]\d+$")
NAME = re.compile(r"^[A-Za-z_]\w*$")


def struct_of(field, structs):
    word, _, name = field["kind"].partition(":")
    is_known = word == "struct" and name in structs and NAME.match(name)
    return name if is_known and field.get("len", -1) <= 1 else None


def type_of(field, structs):
    kind = field["kind"]
    if field.get("len", -1) > 1 and kind != "str":
        return "any"
    if NUMBER.match(kind):
        return "number"
    return struct_of(field, structs) or KINDS.get(kind, "any")


def reachable(name, structs):
    found, waiting = [], [name]
    while waiting:
        struct = waiting.pop()
        if struct not in found:
            found.append(struct)
            waiting += filter(None, (struct_of(field, structs) for field in structs[struct]["fields"]))
    return found


def main():
    parser = argparse.ArgumentParser(description="Write the fields of an actor as Luau types")
    parser.add_argument("manifest", type=Path)
    parser.add_argument("output", type=Path, nargs="?", default=OUTPUT)
    options = parser.parse_args()
    structs = {struct["name"]: struct for struct in json.loads(options.manifest.read_text())["structs"]}
    lines = []
    for name in sorted(reachable(ACTOR, structs)):
        fields = {field["name"]: type_of(field, structs) for field in structs[name]["fields"]
                  if NAME.match(field["name"])}
        lines += [f"declare class {name}", *(f"\t{field}: {kind}" for field, kind in fields.items()), "end"]
    options.output.write_text("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
