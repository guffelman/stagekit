#!/usr/bin/env python3
"""List every function a Luau mod can call, read from the bindings in the game's source."""

import argparse
import json
import re
from pathlib import Path

from engine_source import match_bracket, strip_comments

ROOT = Path(__file__).resolve().parent.parent
OUTPUT = ROOT / "data/script_api.json"
TEMPLATES = ROOT / "templates"
LIBRARY_LIST = ROOT / "src/game/script_libraries.cpp"
LIBRARY = re.compile(r'"stagekit_(\w+)"')
INTERNAL = {"creature_pose", "creature_trail"}
ITEM_USE = "self, in the use of an item"
OVERRIDES = Path(__file__).with_name("script_api_overrides.json")

REGISTERED = re.compile(r'(?:luau_register_module\(\s*|s_module_registry\[)"([\w.]+)"(?:,|\]\s*=)\s*([\w:]+)')
PRELUDE = re.compile(r'\{\s*"(Petrichor\.\w+)",\s*(\w+)_luau,')
EXPOSED = re.compile(r'(?:setFunction\(\s*L\s*,\s*"(\w+)"\s*,\s*([\w:]+)\s*\))|(?:lua_pushcfunction\(\s*L\s*,\s*([\w:]+)[^;]*;\s*lua_setfield\(\s*L\s*,\s*-2\s*,\s*"(\w+)"\s*\))')
SOL = re.compile(r'(?:\["(\w+)"\]\s*=|set_function\("(\w+)",)\s*\[[^\]]*\]\s*\(')
LUAU = re.compile(r"^function \w+[.:]([a-z]\w*)\(([^)]*)\)", re.M)
METHOD = re.compile(r"^function (\w+)([.:])([a-z]\w*)\(([^)]*)\)", re.M)
FIELD = re.compile(r"^\t(\w+) = function\(([^)]*)\)", re.M)
LUAU_LOCAL = re.compile(r"^local (?:function )?(\w+)(?: = function)?\s*\(([^)]*)\)", re.M)
LOADED = {"Petrichor.Net": "net", "Petrichor.Storage": "storage"}
SOL_TYPES = [("string", "string"), ("char", "string"), ("bool", "boolean"), ("function", "function"), ("table", "table"),
             ("float", "number"), ("int", "number"), ("double", "number"), ("size_t", "number"), ("void*", "pointer"),
             ("lightuserdata", "pointer")]
HELPER = re.compile(r"\b(\w+)\(\s*L\b")
EMBEDDED = re.compile(r"(\w+)_luau\b")
READS = re.compile(
    r"(?:\w[\w:<>]*[ *&]+(\w+)\s*(?:=|\{|\()\s*(?:static_cast<[\w:]+>\s*\(\s*)?(?:\(\w+\)\s*)?)?"
    r"(?:lua::|cr::mod::lua::)?(luaL_check\w+|luaL_opt\w+|check[A-Z]\w*|read[A-Z]\w*|opt[A-Z]\w*|lua_to\w+|lua_is\w+)"
    r"\(\s*L\s*,\s*(\d+)(?:\s*,\s*LUA_T(\w+))?"
)
PUSH = re.compile(r"lua_(?:push(\w+)|new(table)|create(table))\b")
TYPES = {
    "string": "string", "lstring": "string", "number": "number", "integer": "number", "unsigned": "number",
    "boolean": "boolean", "table": "table", "function": "function", "lightuserdata": "pointer", "pointer": "pointer",
    "nil": "nil", "range": "number", "vec3": "vector", "userdata": "pointer", "any": "any", "buffer": "buffer",
    "fstring": "string", "kind": "kind",
}


def type_of(reader, given):
    if given:
        return TYPES.get(given.lower(), "any")
    word = re.sub(r"^(luaL_check|luaL_opt|lua_to|lua_is|check|read)", "", reader).lower()
    return TYPES.get(word, "any")


def bodies(text):
    out = {}
    for match in re.finditer(r"\b(\w+)\s*\(\s*lua_State\s*\*\s*L\b[^;{}]*\)\s*\{", text):
        out[match[1]] = text[match.end() : match_bracket(text, match.end() - 1)]
    return out


def arguments(body):
    found = {}
    for name, reader, index, given in READS.findall(body):
        slot = found.setdefault(int(index), {"name": "", "type": "any", "optional": False})
        slot["name"] = slot["name"] or name
        kind = type_of(reader, given)
        slot["type"] = kind if slot["type"] in ("any", "nil") else slot["type"]
        slot["optional"] = slot["optional"] or reader.startswith(("luaL_opt", "lua_is"))
    out = []
    for index in range(1, max(found, default=0) + 1):
        slot = found.get(index, {"name": "", "type": "any", "optional": False})
        known = slot["name"] not in ("", "L", "return", "bool", "int") and not slot["name"].startswith("augment_")
        name, mark = slot["name"] if known else slot["type"], "?" if slot["optional"] else ""
        out.append(f"{name}{mark}" if slot["type"] in (name, "any") else f"{name}{mark}: {slot['type']}")
    return ", ".join(out)


def results(body):
    best, may_fail = [], False
    for match in re.finditer(r"return\s+([1-9]);", body):
        pushed = [TYPES.get(next(filter(None, kinds)).lower(), "any") for kinds in PUSH.findall(body[: match.start()])]
        types = pushed[-int(match[1]) :]
        may_fail = may_fail or types[:1] == ["nil"]
        if types[:1] != ["nil"] and len(types) >= len(best):
            best = types
    return ", ".join(best) + (" or nil" if may_fail and best else "")


def with_helpers(source, name):
    body = source["bodies"].get(name.split("::")[-1], "")
    helpers = [source["bodies"][each] for each in HELPER.findall(body) if each in source["bodies"] and each != name]
    return "\n".join([*helpers, body])


def sol_type(text):
    return next((kind for word, kind in SOL_TYPES if word in text), "any")


def sol_functions(text):
    out = []
    for match in SOL.finditer(text):
        end = match_bracket(text, match.end() - 1)
        args = []
        for each in re.split(r",(?![^<]*>)", text[match.end() : end]):
            name = re.search(r"(\w+)\s*$", each)
            if name and "this_state" not in each:
                args.append(f"{name[1]}{'?' if 'optional' in each else ''}: {sol_type(each)}")
        gives = re.match(r"\)?\s*->\s*([\w:*<> ]+?)\s*\{", text[end:])
        out.append({"name": match[1] or match[2], "args": ", ".join(args), "gives": sol_type(gives[1]) if gives else ""})
    return out


def native_functions(source, opener):
    text = source["bodies"].get(opener.split("::")[-1], "")
    out = []
    for name, function, other, other_name in EXPOSED.findall(text):
        body = with_helpers(source, function or other)
        out.append({"name": name or other_name, "args": arguments(body), "gives": results(body)})
    return out + sol_functions(text), sorted(set(EMBEDDED.findall(text)))


def luau_functions(path):
    text = path.read_text(errors="replace")
    given = set(re.findall(r"\w+", text[text.rfind("\nreturn ") :]))
    found = LUAU.findall(text) + [each for each in LUAU_LOCAL.findall(text) if each[0] in given]
    return [{"name": name, "args": re.sub(r"\s+", " ", args), "gives": ""} for name, args in found]


def library_functions(name, owner):
    text = (TEMPLATES / f"{name}.luau").read_text()
    out = [{"name": method, "args": args, "gives": "", "on": owner if mark == ":" else ""}
           for _, mark, method, args in METHOD.findall(text)]
    return out + [{"name": field, "args": args, "gives": "", "on": ""} for field, args in FIELD.findall(text)]


def unique(functions):
    best = {}
    for each in functions:
        if not each["name"].startswith("_") and len(each["args"]) >= len(best.get(each["name"], each)["args"]):
            best[each["name"]] = each
    return [best[name] for name in sorted(best)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("engine", type=Path)
    port = parser.parse_args().engine / "pc"
    host = port / "external/petrichor/src/backends/luau"
    texts = [strip_comments(path.read_text(errors="replace"))
             for folder in (port / "src/mod", host) for path in sorted(folder.rglob("*.cpp"))]
    sources = [{"text": text, "bodies": bodies(text)} for text in texts]
    luau = {path.stem: path for folder in (port / "src/mod/luau", port / "external/petrichor") for path in folder.rglob("*.luau")
            if "vendor" not in path.parts}
    modules = {}
    for module, opener in (pair for text in texts for pair in REGISTERED.findall(text)):
        listed = []
        for source in sources:
            functions, embedded = native_functions(source, opener)
            listed += functions
            listed += [each for name in embedded if name in luau for each in luau_functions(luau[name])]
        if listed:
            modules[module] = listed
    for module, name in (pair for text in texts for pair in PRELUDE.findall(text) + (list(LOADED.items()) if text is texts[0] else [])):
        if name in luau:
            modules[module] = luau_functions(luau[name])
    for name, args in json.loads(OVERRIDES.read_text()).items():
        module, function = name.rsplit(".", 1)
        found = [each for each in modules[module] if each["name"] == function]
        if not found:
            raise SystemExit(f"{name} is in {OVERRIDES.name} but not in the game")
        for each in found:
            each["args"] = args
    modules |= {f"stagekit_{name}": library_functions(name, name) for name in LIBRARY.findall(LIBRARY_LIST.read_text()) if name not in INTERNAL}
    modules[ITEM_USE] = library_functions("item_use", "self")
    lines = [f"{json.dumps(name)}: {json.dumps(unique(functions))}"
             for name, functions in sorted(modules.items()) if functions]
    OUTPUT.write_text("{\n" + ",\n".join(lines) + "\n}\n")


if __name__ == "__main__":
    main()
