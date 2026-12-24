"""Write data/actor_models.json, the models each actor draws.

Reads the C++ of the game's engine: which files an actor asks for by dComIfG_getObjectRes, resolved
through its enums and tables. actor_overrides.json has the actors this cannot work out.
"""

import argparse
import json
import re
from pathlib import Path

from engine_source import (
    Resources,
    Source,
    actor_names,
    flatten,
    match_bracket,
    source_paths,
    split_args,
    unique,
)

OVERRIDES = Path(__file__).with_name("actor_overrides.json")
OUTPUT = Path(__file__).parents[1] / "data/actor_models.json"
MODELS = (".bmd", ".bdl")
MORF = re.compile(r"\bmDoExt_McaMorf(?:SO|2)?\s*\((?=\s*[^)\s])")
SIZED = re.compile(r"(?:setBaseScale|scaleM)\(\s*(?:\w+->)?scale\b(?:\)|\.x)")
SCALED = re.compile(r"scaleM|setBaseScale|setall|MtxScale|scale\s*=(?!=)")
HIO_MEMBER = re.compile(r"HIO\w*(?:\(\))?(?:->|\.)(?:\w+\.)*(\w+)")
MODEL_CALL = re.compile(r"\bdComIfG_getObjectRes\s*\(")
DRAWING = re.compile(
    r"getObjectRes|getObjectIDRes|J3DModel|McaMorf|JPABaseEmitter\s*\*\s*\w*[mM]odel"
    r"|drawlist|DrawList|d_a_npc|d_a_bg_obj|d_a_itembase"
)


def model_calls(source):
    out = []
    for match in MODEL_CALL.finditer(source.text):
        start = match.end() - 1
        args = split_args(source.text[start + 1 : match_bracket(source.text, start)])
        if len(args) == 2:
            out.append((args, source.files(*args)))
    return out


def idle_clip(files, archive):
    clips = unique((arc, name) for arc, name in files if name.endswith(".bck"))
    waits = [clip for clip in clips if re.search(r"wait|idle|stay", clip[1])]
    if not waits and len(clips) != 1:
        return None
    arc, name = (waits or clips)[0]
    return name if arc == archive else f"{arc}/{name}"


def find_models(source):
    if not DRAWING.search(source.text) and not DRAWING.search(source.header):
        return []
    calls = model_calls(source)
    files = [file for _, found in calls for file in found]
    models = unique(file for file in files if file[1].endswith(MODELS))
    unknown = any(not found for args, found in calls if is_model(source, args))
    if len(models) != 1 or unknown:
        return None
    archive, model = models[0]
    clip = default_clip(source, files, archive, [model])
    return [actor_model(archive, [model], clip, scale=base_scale(source))]


def is_model(source, args):
    names = [value for value in source.values(args[1]) if isinstance(value, str)]
    return not names or any(name.lower().endswith(MODELS) for name in names)


def actor_model(archive, models, animation=None, when=None, scale=1.0):
    return {
        "when": when,
        "archive": archive,
        "models": models,
        "animation": animation,
        "scale": scale,
    }


def read_sources(engine, resources):
    return {name: Source(path, engine / "include", resources)
            for name, path in source_paths(engine).items()}


def animated_model(source):
    for match in MORF.finditer(source.text):
        start = match.end() - 1
        args = split_args(source.text[start + 1 : match_bracket(source.text, start)])
        if len(args) < 9:
            continue
        slot = 4 if "Morf2" in match[0] else 3
        model = files_loaded(source, args[0], start)
        if len(model) == 1 and model[0][1].endswith(MODELS):
            return model[0], files_loaded(source, args[slot], start)
    return None, []


def files_loaded(source, text, before):
    call = MODEL_CALL.search(text)
    if not call:
        name = re.sub(r"^\(.*?\)\s*", "", text).strip()
        if not re.fullmatch(r"[\w>.-]+", name):
            return []
        sets = r"\b" + re.escape(name) + r"\s*=(?!=)\s*([^;]*getObjectRes[^;]*);"
        found = re.findall(sets, source.text[:before])
        text = found[-1] if found else ""
        call = MODEL_CALL.search(text)
        if not call:
            return []
    start = call.end() - 1
    args = split_args(text[start + 1 : match_bracket(text, start)])
    return source.files(args[0], args[1])


def npc_clip(source):
    rows = source.names.get("l_motionAnmData") or source.names.get("l_bckGetParamList")
    names = [source.names.get(f"l_{name}") for name in ("resNameList", "resNames", "arcNames")]
    names = [name for name in names if name] or [[source.names.get("l_arcName", "")]]
    heap = " ".join(source.bodies("[cC]reateHeap"))
    used = re.findall(r"setMotion(?:Anm)?\(\s*([^,]+),", heap)
    index = source.values(used[-1]) if used else []
    if not rows or len(index) != 1 or not isinstance(index[0], int):
        return None
    if isinstance(rows[0], str):
        width = 2 if "l_bckGetParamList" in source.names else 7
        rows = [rows[at : at + width] for at in range(0, len(rows), width)]
    if index[0] >= len(rows):
        return None
    row = rows[index[0]]
    single = "daNpc_GetParam3 l_bck" in source.text
    file = source.values(row[0])
    where = [0] if single else source.values(row[1 if len(row) == 2 else 2])
    if not file or not where or where[0] >= len(names[0]):
        return None
    found = source.resources.file(source.values(names[0][where[0]])[0], file[0])
    return found if found[1] else None


def default_clip(source, files, archive, models):
    found = npc_clip(source)
    if not found:
        model, clips = animated_model(source)
        if model and model == (archive, file_name(models[0])):
            clips = [clip for clip in clips if clip[1].endswith(".bck")]
            found = clips[0] if len(clips) == 1 else None
        if not found:
            return idle_clip(files, archive)
    return found[1] if found[0] == archive else "/".join(found)


def file_name(model):
    return model if isinstance(model, str) else model["file"]


def base_scale(source):
    table = source.names.get("m")
    if isinstance(table, list) and "common.scale" in source.text and len(flatten(table)) > 2:
        return to_float(flatten(table)[2])
    text = source.text + source.header
    found = set()
    for line in text.split(";"):
        member = HIO_MEMBER.search(line)
        if member and SCALED.search(line) and re.search(r"scale|size", member[1], re.I):
            values = re.findall(r"\b" + member[1] + r"\s*=\s*([\d.]+)f?\s*;", text)
            found.update((member[1], to_float(value)) for value in values)
    return found.pop()[1] if len(found) == 1 else 1.0


def to_float(text):
    return float(text.rstrip("fF")) if re.fullmatch(r"-?[\d.]+[fF]?", text) else 1.0


def expand(entry, source, sources, resources):
    if entry is None:
        return None
    if isinstance(entry, dict) and "folders" in entry:
        entry = rows_by_folder(entry, resources)
    elif isinstance(entry, dict):
        entry = rows_from_table(entry, source, sources)
    files = [file for _, found in model_calls(source) for file in found] if source else []
    out = []
    for item in entry:
        models, archive = item["models"], item.get("archive", "")
        if "animation" in item or not source or not models:
            clip = item.get("animation")
        else:
            clip = default_clip(source, files, archive, models)
        scale = item.get("scale", base_scale(source) if source and models else 1.0)
        out.append(actor_model(archive, models, clip, item.get("when"), scale))
    return out


def rows_by_folder(entry, resources):
    out = []
    for folder in sorted(resources.files):
        if not re.fullmatch(entry["folders"], folder):
            continue
        models = [name for name in entry["models"] if name in resources.files[folder].values()]
        when = {"mask": entry["mask"], "shift": 0, "equals": int(folder[-4:], 16)}
        out.append({"when": when, "archive": folder if models else "", "models": models})
    return out + entry["default"]


def rows_from_table(entry, source, sources):
    source = sources[entry["source"].lower()] if "source" in entry else source
    table, out = entry["table"], []
    for row in range(table["rows"]):
        archive = source.values(entry["archive"].replace("$", str(row)))
        index = source.values(entry["model"].replace("$", str(row)))
        if not archive or not index or not archive[0]:
            continue
        folder, file = source.resources.file(archive[0], index[0])
        if not file or not file.endswith(MODELS):
            continue
        when = {"mask": table["mask"], "shift": table["shift"], "equals": row}
        if "field" in table:
            when["field"] = table["field"]
        item = {"when": when, "archive": folder, "models": [file]}
        if "animation" in entry:
            item["animation"] = entry["animation"]
        out.append(item)
    return out + entry["default"]


def build(engine, overrides):
    resources = Resources(engine / "assets/GZ2E01/res/Object", overrides["files"])
    sources = read_sources(engine, resources)
    items = engine / "src/d/d_item_data.cpp"
    sources[items.stem] = Source(items, engine / "include", resources)
    table = {}
    own = {name: "" for name in overrides["actors"] if not name.startswith("fpcNm_")}
    for name, process in {**own, **actor_names(engine)}.items():
        source = sources.get(process.lower())
        for key in (name, "fpcNm_" + process + "_e"):
            if key in overrides["actors"]:
                table[name] = expand(overrides["actors"][key], source, sources, resources)
                break
        else:
            table[name] = find_models(source) if source else None
        if source and table[name] and SIZED.search(source.text):
            table[name] = [{**model, "sized": True} for model in table[name]]
    return {name: value for name, value in sorted(table.items()) if value is not None}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("engine", type=Path)
    parser.add_argument("output", type=Path, nargs="?", default=OUTPUT)
    options = parser.parse_args()
    overrides = json.loads(OVERRIDES.read_text())
    table = build(options.engine, overrides)
    lines = [f"{json.dumps(name)}: {json.dumps(table[name])}" for name in table]
    options.output.parent.mkdir(parents=True, exist_ok=True)
    options.output.write_text("{\n" + ",\n".join(lines) + "\n}\n")


if __name__ == "__main__":
    main()
