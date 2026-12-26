#!/usr/bin/env python3
import argparse
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PROBE = Path(__file__).with_name("script_members.luau")
ARGUMENTS = Path(__file__).with_name("script_member_arguments.json")
FUNCTIONS = ROOT / "data/script_api.json"
MEMBERS = ROOT / "data/script_members.json"
MEMBER = re.compile(r"\[MEMBER\] ([\w.]+) (\w+)=(\{[^}]*\}|\w+)")


def read_members(log):
    members = {}
    for module, key, kind in MEMBER.findall(log):
        members.setdefault(module, {})[key] = kind[1:-1].split() if kind.startswith("{") else kind
    return members


def correct(module, functions, members, arguments):
    known = {function["name"]: function for function in functions}
    inside = {name: f"{key}.{name}" for key, names in members.items() if isinstance(names, list) and key[0].isupper()
              for name in names if not name.startswith("__")}
    out = [{**function, "name": inside.get(name, name)} for name, function in known.items()
           if name in members or name in inside]
    out += [{"name": name, "args": arguments.get(f"{module}.{name}", ""), "gives": ""}
            for name, kind in members.items() if kind == "function" and name not in known]
    return sorted(out, key=lambda function: function["name"])


def main():
    parser = argparse.ArgumentParser(description="Correct the function list with what a running game holds")
    parser.add_argument("log", type=Path, nargs="?")
    options = parser.parse_args()
    api = json.loads(FUNCTIONS.read_text())
    if options.log is None:
        print(PROBE.read_text().replace("@modules@", ", ".join(json.dumps(name) for name in api)))
        return
    members = read_members(options.log.read_text(errors="replace"))
    if not members:
        parser.error("the log holds no members")
    arguments = json.loads(ARGUMENTS.read_text())
    api = {name: correct(name, functions, members[name], arguments)
           for name, functions in api.items() if name in members}
    lines = [f"{json.dumps(name)}: {json.dumps(functions)}" for name, functions in api.items()]
    FUNCTIONS.write_text("{\n" + ",\n".join(lines) + "\n}\n")
    lines = [f"{json.dumps(name)}: {json.dumps(keys)}" for name, keys in members.items()]
    MEMBERS.write_text("{\n" + ",\n".join(lines) + "\n}\n")


if __name__ == "__main__":
    main()
