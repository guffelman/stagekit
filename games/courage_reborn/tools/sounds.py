import json
import re
import sys
from pathlib import Path

HERE = Path(__file__).parent
DATA = HERE.parent / "data"
SOUNDS = "include/Z2AudioLib/Z2SeMgr.h"
SOUND = re.compile(r"Z2SE_(\w+)\s*=\s*(0x[0-9A-Fa-f]+)")
REPEATED = re.compile(r"(?:\w*[Ll]evel\w*|setLevObjSE)\s*\((?:JAISoundID\()?\s*Z2SE_(\w+)")
SCENE = re.compile(r"D(\d\d)V?$")
GROUP_SHIFT = 16


def find_repeated(source):
    return {code for path in (source / "src").rglob("*.cpp")
            for code in REPEATED.findall(path.read_text(errors="ignore"))}


def word_of(part, words, enemies):
    scene = SCENE.match(part)
    if scene:
        return f"cutscene {int(scene[1])}:"
    return words.get(part, enemies.get(part, part.lower()))


def title_of(code, prefix, table, enemies):
    if code in table["titles"]:
        return table["titles"][code]
    words = (word_of(part, table["words"], enemies) for part in code.split("_") if part != prefix)
    text = " ".join(filter(None, words))
    return text[:1].upper() + text[1:] or code


def main(source):
    source = Path(source)
    table = json.loads((HERE / "sound_words.json").read_text())
    actors = json.loads((DATA / "names.json").read_text())["actors"]
    enemies = {name[2:].upper(): title for name, title in actors.items() if name.startswith("E_")}
    repeated = find_repeated(source)
    rows = []
    for code, number in SOUND.findall((source / SOUNDS).read_text()):
        number = int(number, 16)
        kind, prefix = table["groups"][str(number >> GROUP_SHIFT)]
        named = enemies if kind == "enemies" else {}
        rows.append({"code": code, "number": number, "kind": kind,
                     "title": title_of(code, prefix, table, named),
                     "repeats": code in repeated or not set(table["repeats"]).isdisjoint(code.split("_"))})
    text = ",\n".join(json.dumps(row) for row in sorted(rows, key=lambda row: row["number"]))
    (DATA / "sound_effects.json").write_text(f"[\n{text}\n]\n")


if __name__ == "__main__":
    main(*sys.argv[1:])
