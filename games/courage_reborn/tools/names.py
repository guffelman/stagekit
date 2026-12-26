"""Write data/names.json from the Ultimate TP Spreadsheet, saved as .xlsx.

https://docs.google.com/spreadsheets/d/1k0NTuDiIaNBX5rRj13oLQvTntA9qR1p7i3H6dElabPg
"""

import json
import re
import sys
import xml.etree.ElementTree as ElementTree
import zipfile
from pathlib import Path

MAIN = "{http://schemas.openxmlformats.org/spreadsheetml/2006/main}"
LINK = "{http://schemas.openxmlformats.org/officeDocument/2006/relationships}id"
VERSIONS = "0123456789abcde"
CLEARER = {
    "live player": "Link",
    "AND_SW": "Switch Pair",
    "AND_SW2": "Switch Group",
    "CamAreC": "Camera Area (Round)",
    "CamArea": "Camera Area (Box)",
    "Pikari": "Glow",
    "RMback0": "Restart Area",
    "Savmem": "Save Point",
    "SmkEmt": "Effect",
    "SwAreaC": "Switch Area (Round)",
    "SwAreaS": "Switch Area (Box)",
    "TagEv": "Cutscene Spot",
    "hider": "Hidden Scenery",
    "hsMato": "Clawshot Target",
    "kshtr00": "Barred Gate",
    "ky_tag0": "Weather Area",
    "mmvbg": "Moving Scenery",
    "passer": "Townsperson",
    "readRm": "Room Loader",
    "tbox_sw": "Chest Switch",
    "tmFire": "Fire at Night",
}


class Workbook:
    def __init__(self, path):
        self.files = zipfile.ZipFile(path)
        links = self.parse("xl/_rels/workbook.xml.rels")
        targets = {link.get("Id"): link.get("Target") for link in links}
        self.sheets = {sheet.get("name"): targets[sheet.get(LINK)]
                       for sheet in self.parse("xl/workbook.xml").iter(MAIN + "sheet")}
        self.texts = [self.text(item) for item in self.parse("xl/sharedStrings.xml")]

    def parse(self, name):
        return ElementTree.fromstring(self.files.read(name))

    @staticmethod
    def text(item):
        return "".join(part.text or "" for part in item.iter(MAIN + "t"))

    def rows(self, sheet):
        for row in self.parse("xl/" + self.sheets[sheet].removeprefix("/xl/")).iter(MAIN + "row"):
            out = {}
            for cell in row:
                value = cell.find(MAIN + "v")
                if value is None:
                    text = self.text(cell)
                elif cell.get("t") == "s":
                    text = self.texts[int(value.text)]
                else:
                    text = value.text
                out[re.match("[A-Z]+", cell.get("r")).group()] = (text or "").strip()
            yield out


def tidy(text):
    text = re.sub(r"\s*\(\?\)|\?+$", "", text).strip()
    return "" if text.startswith("#") else text.removesuffix(" -").strip()


def read(path):
    book = Workbook(path)
    stages = {row["A"]: tidy(row.get("C") or "") for row in book.rows("Maps")
              if re.fullmatch(r"[DFRST]_\w+", row.get("A", ""))}
    rooms, versions, actors = {}, {}, {}
    for row in book.rows("Rooms"):
        key, name = row.get("A", ""), tidy(row.get("B", ""))
        stage = stages.get(key.partition("-")[0], "")
        if re.fullmatch(r"\w+-R\d\d", key) and name:
            short = name.removeprefix(stage).removeprefix(" - ") if stage else name
            if short:
                rooms[key] = short
    for row in book.rows("Layers"):
        key, layer, name = row.get("A", ""), row.get("C", ""), tidy(row.get("D", ""))
        if re.fullmatch(r"ACT[0-9a-e]", layer) and name:
            room = versions.setdefault(key, {})
            room.setdefault(str(VERSIONS.index(layer[3])), name)
    for row in book.rows("Actors"):
        name = tidy(row.get("G", "")) or tidy(row.get("F", ""))
        if row.get("E") and row["E"] != "Filename" and name:
            actors.setdefault(row["E"], name)
    return {"stages": {k: v for k, v in stages.items() if v}, "rooms": rooms,
            "versions": versions, "actors": actors | CLEARER}


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("usage: names.py SPREADSHEET.xlsx")
    names = read(sys.argv[1])
    target = Path(__file__).parents[1] / "data/names.json"
    target.write_text(json.dumps(names, indent=1, sort_keys=True, ensure_ascii=False) + "\n")
    print(", ".join(f"{len(found)} {kind}" for kind, found in names.items()))
