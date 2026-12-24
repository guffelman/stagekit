"""Write data/flag_uses.json from the C++ of the game's engine: which story flags every actor reads and sets,
which ones pick the version of a stage, and the flag behind each number a trigger can hold."""

import argparse
import json
import re
from pathlib import Path

from actor_settings import actor_sources, read_source
from engine_source import match_bracket, strip_comments

OUTPUT = Path(__file__).resolve().parent.parent / "data/flag_uses.json"
NAMED = re.compile(r"^\s*([A-Z]\w*)\s*=\s*(0x[0-9a-fA-F]+)\s*,", re.M)
CALL = re.compile(r"\b(?:dComIfGs_|daNpc[TF]_)?(is|chk|on|off)(EventBit|EvtBit)\s*\(")
LIST = re.compile(r"\bu16\s+(?:const\s+)?(\w+)\[\w*\]\s*=\s*\{([^}]*)\}")
NUMBER = re.compile(r"\b(?:0x[0-9a-fA-F]+|\d+)\b")
LABEL = re.compile(r"saveBitLabels\[\s*(\w+)\s*(?:\[[^\]]*\])?\s*\]")
STAGE = re.compile(r'(!?)strcmp\(\s*i_stageName\s*,\s*"(\w+)"\s*\)')
CONDITION = re.compile(r"\bif\s*(?=\()")


def to_number(word):
    return int(word, 16 if word.startswith("0x") else 10)


def read_labels(engine):
    values = {name: int(value, 0) for name, value in NAMED.findall((engine / "include/d/d_save_bit_labels.inc").read_text())}
    text = strip_comments((engine / "src/d/d_save.cpp").read_text(errors="replace"))
    start = text.index("{", text.index("saveBitLabels[822]"))
    order = re.findall(r"\w+", text[start : match_bracket(text, start)])
    return values, [values.get(name, 0) for name in order]


class Flags:
    def __init__(self, engine):
        self.named, self.labels = read_labels(engine)

    def values(self, argument, by_label, lists):
        label = LABEL.search(argument)
        words = [label[1]] if label else re.findall(r"\w+", argument)
        numbers = []
        for word in words:
            if NUMBER.fullmatch(word):
                numbers.append(to_number(word))
            elif word in self.named:
                return [self.named[word]]
            else:
                numbers += lists.get(word, [])
        if label or by_label:
            numbers = [self.labels[number] for number in numbers if number < len(self.labels)]
        return numbers

    def uses(self, text):
        lists = {name: [to_number(number) for number in NUMBER.findall(body)] for name, body in LIST.findall(text)}
        reads, sets = set(), set()
        for call in CALL.finditer(text):
            end = match_bracket(text, call.end() - 1)
            found = self.values(text[call.end() : end], call[2] == "EvtBit", lists)
            (reads if call[1] in ("is", "chk") else sets).update(found)
        return sorted(reads - {0}), sorted(sets - {0})


def stage_flags(engine, flags):
    text = strip_comments((engine / "src/d/d_com_inf_game.cpp").read_text(errors="replace"))
    start = text.index("{", text.index("::getLayerNo_common_common("))
    text = text[start : match_bracket(text, start)]
    out = {}
    for found in CONDITION.finditer(text):
        end = match_bracket(text, found.end())
        condition = text[found.end() : end]
        stages = [stage for equal, stage in STAGE.findall(condition) if equal]
        body = text.find("{", end)
        if not stages or body < 0:
            continue
        reads, _ = flags.uses(condition + text[body : match_bracket(text, body)])
        for stage in stages:
            out[stage] = sorted({*out.get(stage, []), *reads})
    return {stage: found for stage, found in sorted(out.items()) if found}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("engine", type=Path)
    parser.add_argument("output", type=Path, nargs="?", default=OUTPUT)
    options = parser.parse_args()
    flags = Flags(options.engine)
    actors, sources = {}, {}
    for name, path in sorted(actor_sources(options.engine).items()):
        if path.stem not in sources:
            sources[path.stem] = flags.uses(read_source(options.engine, path))
        if any(sources[path.stem]):
            actors[name] = path.stem
    parts = {
        "labels": json.dumps(flags.labels),
        "stages": json.dumps(stage_flags(options.engine, flags)),
        "actors": json.dumps(actors),
        "sources": "{\n" + ",\n".join(f"{json.dumps(key)}: {json.dumps(uses)}" for key, uses in sources.items() if any(uses)) + "\n}",
    }
    options.output.write_text("{\n" + ",\n".join(f'"{key}": {value}' for key, value in parts.items()) + "\n}\n")


if __name__ == "__main__":
    main()
