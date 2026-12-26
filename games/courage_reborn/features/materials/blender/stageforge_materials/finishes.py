import json
from pathlib import Path

from .nodes import LIGHT, Nodes, color

LISTED = json.loads((Path(__file__).parent / "finishes.json").read_text())


def tones(settings):
    return {key: color(*value) for key, value in settings.items() if isinstance(value, list) and key != "bakes"}


def metal(n, s, c):
    grain = n.noise(s["grain"], 3)
    base = n.mix(n.between(n.noise(2.4, 3), 0.36, 0.66), c["base"], c["shade"])
    base = n.mix(n.math("MULTIPLY", n.between(n.noise(s["spots"], 4), 0.56, 0.74), s["rust"]), base, c["spot"])
    rim, art = n.mark("rim"), n.pattern("scrolls", s["repeats"])
    lines = n.math("ADD", n.band(rim, 0.022, 0.03), n.band(rim, 0.082, 0.087))
    inlay = n.math("MULTIPLY", art, n.band(rim, 0.034, 0.078, 0.003))
    etched = n.math("MULTIPLY", art, n.math("MULTIPLY", n.between(rim, 0.09, 0.1), s["etched"]))
    whole = n.math("MULTIPLY", art, s["relief"])
    trim = n.math("MULTIPLY", n.math("MAXIMUM", lines, inlay), n.between(n.noise(8, 3), 0.3, 0.5, 0.35, 1.0))
    base = n.mix(n.math("MULTIPLY", trim, s["trim"]), base, c["inlay"])
    base = n.mix(n.math("MULTIPLY", etched, 0.75), base, c["groove"])
    base = n.mix(n.math("MULTIPLY", n.math("SUBTRACT", s["relief"], whole), 0.8), base, c["groove"])
    scratches = n.between(n.noise(38, 2, 0.6, (1.0, 1.0, 0.07)), 0.62, 0.72)
    base = n.mix(n.math("MULTIPLY", scratches, 0.3), base, c["edge"])
    height = n.math("ADD", n.math("ADD", n.math("MULTIPLY", trim, s["trim"]), whole), n.math("MULTIPLY", etched, -0.8))
    height = n.math("ADD", height, n.math("MULTIPLY", grain, 0.3))
    clean = n.between(n.noise(6, 4), 0.3, 0.68, 0.4, 1.0)
    shine = n.mix(n.math("MULTIPLY", trim, s["trim"]), c["reflect"], c["inlay_reflect"])
    shine = n.mix(1.0, shine, n.gray(n.math("MULTIPLY", clean, s["polish"])), "MULTIPLY")
    return n.lit(base, height, s["bump"], 0.14, 0.0, s["wear"], c["edge"], 0.3, 0.8, alone=s.get("alone", False), metal=shine)


def rings(n, s, c):
    wire = n.pattern("rings", s["repeats"])
    base = n.mix(n.between(wire, 0.06, 0.6), c["groove"], c["base"])
    base = n.mix(n.math("MULTIPLY", n.between(n.noise(7, 3), 0.5, 0.72), s["rust"]), base, c["spot"])
    shine = n.mix(n.between(wire, 0.45, 0.9), (0, 0, 0, 1), c["reflect"])
    return n.lit(base, wire, s["bump"], 0.14, 0.0, 0.1, c["edge"], 0.32, 0.75, metal=shine)


def cloth(n, s, c):
    threads = n.pattern("weave", s["threads"])
    rim, art = n.mark("rim"), n.pattern("scrolls", s["repeats"])
    base = n.mix(n.between(n.noise(2.0, 3), 0.35, 0.68), c["base"], c["shade"])
    base = n.mix(n.math("MULTIPLY", n.math("MULTIPLY", art, n.between(rim, 0.06, 0.09)), s["damask_share"]), base, c["damask"])
    base = n.mix(n.math("MULTIPLY", n.between(n.noise(4, 4), 0.52, 0.7), 0.55), base, c["dirt"])
    hem = n.math("MAXIMUM", n.math("ADD", n.band(rim, 0.012, 0.017), n.band(rim, 0.046, 0.05)), n.math("MULTIPLY", art, n.band(rim, 0.02, 0.043)))
    gold = n.math("MAXIMUM", hem, n.mark("sigil"))
    worn = n.between(n.noise(9, 3), 0.38, 0.58, 0.95, 0.3)
    sewn = n.math("MULTIPLY", n.math("MULTIPLY", gold, worn), n.between(threads, 0.1, 0.7, 0.6, 1.0))
    base = n.mix(sewn, base, c["thread"])
    height = n.math("ADD", n.math("MULTIPLY", threads, 0.35), n.math("MULTIPLY", sewn, 0.9))
    frays = n.noise(95, 2, 0.6, (1.0, 1.0, 0.05))
    kept = n.math("GREATER_THAN", n.math("ADD", frays, n.math("MULTIPLY", n.mark("torn"), -1.0)), 0.0)
    holes = n.math("GREATER_THAN", n.math("ADD", n.between(n.mark("age"), 0.35, 1.0, 0.0, 0.17), n.noise(13, 4)), 0.77)
    alpha = n.math("MULTIPLY", kept, n.math("SUBTRACT", 1.0, holes))
    return n.lit(base, height, s["bump"], 0.18, 0.0, 0.3, c["edge"], 0.3, 0.8, alpha=alpha)


def gem(n, s, c):
    view = n.node("ShaderNodeNewGeometry").outputs["Normal"]
    down = n.node("ShaderNodeVectorMath", operation="DOT_PRODUCT", inputs={0: view, 1: (0.35, 0.5, -0.78)}).outputs["Value"]
    base = n.mix(n.between(down, -0.6, 0.9), c["base"], c["fire"])
    base = n.mix(n.math("MULTIPLY", n.between(n.noise(60, 2), 0.5, 0.7), 0.4), base, c["shade"])
    return n.outputs(color=base, shine=c["reflect"])


def skin(n, s, c):
    base = n.mix(n.between(n.noise(6, 3), 0.35, 0.66), c["base"], c["shade"])
    base = n.mix(n.math("MULTIPLY", n.between(n.noise(11, 4), 0.5, 0.7), 0.3), base, c["blood"])
    veins = n.math("MULTIPLY", n.between(n.cells(8), 0.0, 0.03, 1.0, 0.0), n.between(n.noise(4, 2), 0.46, 0.62))
    base = n.mix(n.math("MULTIPLY", veins, s["veins"]), base, c["vein"])
    spots = n.between(n.noise(46, 2), 0.66, 0.72)
    base = n.mix(n.math("MULTIPLY", spots, 0.35), base, c["spot"])
    for name, (share, *tone) in s["marks"].items():
        base = n.mix(n.math("MULTIPLY", n.mark(name), share), base, color(*tone))
    scars = n.math("MULTIPLY", n.between(n.cells(3.1), 0.0, 0.007, 1.0, 0.0), n.between(n.noise(3, 2), 0.55, 0.62))
    base = n.mix(n.math("MULTIPLY", scars, s["scars"]), base, c["scar"])
    base = n.mix(n.math("MULTIPLY", n.between(n.noise(17, 5), 0.52, 0.74), s["grime"]), base, c["dirt"])
    pores = n.between(n.cells(150, "F1"), 0.0, 0.5)
    base = n.mix(n.between(pores, 0.0, 0.5, 0.3, 0.0), base, c["blood"])
    creases = n.noise(70, 3, 0.6, (0.35, 0.35, 1.0))
    height = n.math("ADD", n.math("ADD", n.math("MULTIPLY", pores, 0.35), n.math("MULTIPLY", creases, 0.4)), n.math("MULTIPLY", veins, s["veins"]))
    facing = n.node("ShaderNodeNewGeometry").outputs["Normal"]
    toward = n.node("ShaderNodeVectorMath", operation="DOT_PRODUCT", inputs={0: facing, 1: LIGHT}).outputs["Value"]
    turn = n.math("MULTIPLY", n.between(toward, -0.55, 0.05), n.between(toward, 0.1, 0.65, 1.0, 0.0))
    base = n.mix(n.math("MULTIPLY", turn, s["bleed"]), base, c["blood"])
    oily = n.math("MULTIPLY", n.between(n.noise(22, 4), 0.3, 0.7, 0.35, 1.0), n.between(pores, 0.05, 0.4, 0.4, 1.0))
    return n.lit(base, height, s["bump"], 0.07, 0.0, 0.3, c["edge"], s["least"], 0.65, metal=n.mix(1.0, c["reflect"], n.gray(oily), "MULTIPLY"))


def bone(n, s, c):
    base = n.mix(n.between(n.noise(6, 3), 0.35, 0.68), c["base"], c["shade"])
    base = n.mix(n.math("MULTIPLY", n.between(n.noise(14, 4), 0.52, 0.72), 0.55), base, c["spot"])
    cracks = n.math("MULTIPLY", n.between(n.cells(9), 0.0, 0.014, 1.0, 0.0), n.between(n.noise(5, 2), 0.42, 0.55))
    base = n.mix(n.math("MULTIPLY", cracks, 0.8), base, c["groove"])
    scorched = n.between(n.noise(3.2, 5), 0.5, 0.66)
    base = n.mix(n.math("MULTIPLY", scorched, s["scorched"]), base, c["char"])
    grain = n.noise(55, 3, 0.6, (1.0, 1.0, 0.18))
    height = n.math("ADD", n.math("MULTIPLY", grain, 0.5), n.math("MULTIPLY", cracks, -1.0))
    dry = n.mix(1.0, c["reflect"], n.gray(n.between(scorched, 0.0, 1.0, 1.0, 0.2)), "MULTIPLY")
    return n.lit(base, height, s["bump"], 0.06, 0.0, 0.45, c["edge"], 0.36, 0.85, True, metal=dry)


def leather(n, s, c):
    hide = n.cells(46)
    base = n.mix(n.between(n.noise(5, 4), 0.35, 0.68), c["base"], c["shade"])
    base = n.mix(n.between(hide, 0.0, 0.06, 0.7, 0.0), base, c["groove"])
    creases = n.noise(26, 3, 0.6, (0.5, 0.5, 1.0))
    height = n.math("ADD", n.math("MULTIPLY", n.between(hide, 0.0, 0.1), 0.5), n.math("MULTIPLY", creases, 0.5))
    waxed = n.mix(1.0, c["reflect"], n.gray(n.between(n.noise(9, 4), 0.35, 0.7, 0.3, 1.0)), "MULTIPLY")
    return n.lit(base, height, s["bump"], 0.08, 0.0, 0.6, c["edge"], 0.32, 0.75, metal=waxed)


def melted(n, s, c):
    runs = n.math("ADD", n.math("MULTIPLY", n.noise(s["strips"], 4, 0.6, (1.0, 1.0, 0.24)), 0.75), n.math("MULTIPLY", n.noise(s["strips"] * 0.35, 2), 0.25))
    left = n.math("SUBTRACT", runs, s["gone"])
    base = n.mix(n.between(n.noise(9, 4), 0.35, 0.66), c["base"], c["shade"])
    base = n.mix(n.math("MULTIPLY", n.between(n.noise(26, 3, 0.6, (1.0, 1.0, 0.2)), 0.5, 0.7), 0.6), base, c["fat"])
    base = n.mix(n.between(left, 0.02, 0.07, 1.0, 0.0), base, c["raw"])
    base = n.mix(n.between(left, 0.0, 0.022, 1.0, 0.0), base, c["char"])
    height = n.math("ADD", n.between(left, 0.0, 0.06), n.math("MULTIPLY", n.noise(40, 3, 0.6, (1.0, 1.0, 0.2)), 0.4))
    wet = n.mix(1.0, c["reflect"], n.gray(n.between(n.noise(18, 3), 0.3, 0.6, 0.45, 1.0)), "MULTIPLY")
    return n.lit(base, height, s["bump"], 0.07, 0.0, 0.2, c["edge"], 0.36, 0.7, True, metal=wet, alpha=n.math("GREATER_THAN", left, 0.0))


MAKERS = {"melted": melted, "skin": skin, "bone": bone, "leather": leather, "metal": metal, "rings": rings, "cloth": cloth, "gem": gem}


def finish(name, **changes):
    settings = {**LISTED[name], **changes}
    return MAKERS[settings["maker"]](Nodes(name), settings, tones(settings))


def kinds_of(name):
    return LISTED.get(name, {}).get("bakes", ["color"])
