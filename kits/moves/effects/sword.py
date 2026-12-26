import math
import sys
from pathlib import Path

import bpy
import numpy as np
from palette import LINES, line_picture
from stagekit_effects.cards import attached, glowing, material, rigged, written
from stagekit_effects.paint import nearest
from stagekit_effects.solids import Look, Shape, baked, data_picture, preview, sized, started, swept, turned, worn

OUT = Path(sys.argv[-1])
CARVED = (0.10, 0.78, 0.60, 1)
SIZES = {"master": (1.0, 1.0), "ordon": (0.836, 0.86)}
BLADE_ART, HILT_ART = (2048, 512), (1024, 1024)
chance = np.random.default_rng(3)
LEFT = [(0.085, 0.034), (0.112, 0.062), (0.134, 0.090), (0.146, 0.114), (0.160, 0.082), (0.186, 0.054), (0.230, 0.045),
        (0.40, 0.041), (0.58, 0.046), (0.70, 0.058), (0.775, 0.080), (0.800, 0.056), (0.850, 0.047), (0.96, 0.055),
        (1.07, 0.044), (1.15, 0.022), (1.195, 0.0)]
RIGHT = [(0.085, 0.034), (0.130, 0.050), (0.180, 0.072), (0.208, 0.100), (0.224, 0.066), (0.262, 0.048), (0.330, 0.044),
         (0.44, 0.050), (0.530, 0.070), (0.556, 0.048), (0.62, 0.044), (0.78, 0.050), (0.905, 0.066), (0.935, 0.046),
         (1.05, 0.036), (1.15, 0.016), (1.195, 0.0)]
SECTION = [(0.0, 0.62), (0.10, 0.64), (0.20, 0.78), (0.27, 1.0), (0.34, 0.99), (0.52, 0.80), (0.70, 0.58), (0.73, 0.50),
           (0.86, 0.26), (1.0, 0.0)]


def blade(look):
    shape, stations = Shape(), np.unique(np.concatenate([np.linspace(0.085, 1.195, 90), [x for x, _ in LEFT + RIGHT]]))
    edges = [np.interp(stations, *zip(*outline)) for outline in (LEFT, RIGHT)]
    thick = 0.0175 * np.clip(1 - (stations / 1.21) ** 5, 0.02, 1)
    for up in (1, -1):
        columns = [(-s, h, 1) for s, h in SECTION[:0:-1]] + [(s, h, 0) for s, h in SECTION]
        spots = np.array([[(x, s * edges[side][i], up * h * thick[i]) for s, h, side in columns]
                          for i, x in enumerate(stations)])
        shape.grid(spots, (0.004, 0.01 if up > 0 else 0.51, 0.996, 0.49 if up > 0 else 0.99))
    return shape.build("a_blade", look, 24)


def hilt(look):
    shape = Shape()
    wrap = lambda x, a: 0.0022 * np.abs(np.sin(a * 0.5 - x * 118)) ** 0.5 + 0.0007 * np.sin(a * 9 + x * 700)
    shape.grid(turned([(-0.152, 0.0150), (-0.120, 0.0185), (-0.080, 0.0190), (-0.030, 0.0170), (0.036, 0.0165)], 110, 24, 0.86, wrap),
               (0.01, 0.51, 0.99, 0.74))
    shape.grid(turned([(0.030, 0.0165), (0.031, 0.0225), (0.038, 0.0235), (0.043, 0.0190), (0.048, 0.0200), (0.054, 0.0330),
                       (0.070, 0.0385), (0.088, 0.0370), (0.100, 0.0290), (0.108, 0.0240), (0.114, 0.0240), (0.122, 0.0120)],
                      0, 28, 0.74), (0.01, 0.01, 0.49, 0.24))
    shape.grid(turned([(-0.232, 0.0004), (-0.222, 0.0060), (-0.206, 0.0140), (-0.194, 0.0205), (-0.182, 0.0235), (-0.172, 0.0215),
                       (-0.166, 0.0165), (-0.162, 0.0165), (-0.160, 0.0205), (-0.153, 0.0205), (-0.150, 0.0150)], 0, 28, 0.9),
               (0.51, 0.01, 0.99, 0.24))
    for side, low in ((1, 0.26), (-1, 0.385)):
        horn = swept([(0.076, 0.024 * side, 0.0150), (0.082, 0.056 * side, 0.0165), (0.076, 0.090 * side, 0.0140),
                      (0.052, 0.122 * side, 0.0105), (0.016, 0.146 * side, 0.0070), (-0.030, 0.158 * side, 0.0004)], 34, 14, 0.72)
        shape.grid(horn, (0.01, low, 0.49, low + 0.11))
        thorn = swept([(0.084, 0.060 * side, 0.0085), (0.106, 0.074 * side, 0.0070), (0.122, 0.098 * side, 0.0004)], 14, 10, 0.7)
        shape.grid(thorn, (0.51, low, 0.74, low + 0.11))
        claw = swept([(-0.172, 0.016 * side, 0.0075), (-0.196, 0.030 * side, 0.0060), (-0.222, 0.022 * side, 0.0004)], 14, 10, 0.8)
        shape.grid(claw, (0.76, low, 0.99, low + 0.11))
    for up, left in ((1, 0.01), (-1, 0.51)):
        angles, rings = np.linspace(0, 2 * math.pi, 25), []
        for r, h in ((1.22, 0.022), (1.20, 0.0315), (1.04, 0.0325), (0.98, 0.0295), (0.86, 0.0345), (0.55, 0.0385), (0.02, 0.0405)):
            rings.append(np.stack([0.077 + np.cos(angles) * 0.0205 * r, np.sin(angles) * 0.0125 * r, np.full(25, up * h)], 1))
        shape.grid(np.array(rings), (left, 0.76, left + 0.48, 0.99))
    return shape.build("b_hilt", look, 38)


def hook(x, y, way, side, size):
    line, reach = [(x, y)], size
    for turn in range(6):
        x, y = (x + way * reach, y) if turn % 2 == 0 else (x, y + side * reach)
        line.append((x, y))
        if turn % 2:
            way, side, reach = -way, -side, reach * 0.62
    return line


def carving():
    lines, rings = [], []
    for x, sizes in ((15.5, (2.3, 1.45, 0.45)), (44, (1.5, 0.6)), (70, (1.2, 0.45)), (93, (0.9, 0.35))):
        rings += [(x, 0, size) for size in sizes]
    for start, end in ((17.8, 42.5), (45.5, 68.8), (71.2, 92.1), (93.9, 110)):
        lines.append([(start, 0), (start + 2.2, 0)])
        lines.append([(end - 2.2, 0), (end, 0)])
        for low, high in ((0.75, 1.55), (2.35, 3.15)):
            x, y = start + 2.2, 0 if low < 1 else low
            line = [(x, y)]
            while x < end - 3.4:
                goal = float(chance.choice([low, high]))
                line += [(x, goal)]
                x = min(x + float(chance.uniform(2.0, 5.2)), end - 2.2)
                line += [(x, goal)]
                if chance.random() < 0.55:
                    lines.append(hook(x - 1.0, goal + (0.38 if goal < 2 else -0.38), -1, 1 if goal < 2 else -1, 0.95))
            lines.append(line + ([(x, 0)] if low < 1 else []))
    lines.append([(110, 0), (118.5, 0)])
    mirrored = [[(x, -y) for x, y in line] for line in lines]
    return lines + mirrored, rings


def maps():
    high, wide = 512, 2048
    rows = np.abs(np.linspace(-1, 1, high)) * 9
    spread = np.interp(rows, np.arange(10), [share for share, _ in SECTION]) * 5.3 * np.sign(np.linspace(-1, 1, high))
    x, y = np.meshgrid(8.5 + np.linspace(0, 1, wide) * 111, spread)
    near = nearest(x, y, *carving())
    fade = np.clip((119.5 - x) / 2, 0, 1)
    core = np.clip((0.115 - near) / 0.05, 0, 1)
    halo = np.exp(-near / 0.34)
    cells = np.kron(chance.random((high // 8, wide // 16)), np.ones((8, 16)))
    edge = np.clip((np.abs(np.linspace(-1, 1, high)) - 0.68) / 0.30, 0, 1)[:, None]
    pixels = np.ones((high, wide, 4), np.float32)
    pixels[..., 0] = np.clip(core * 0.85 + halo * 0.17, 0, 1) * fade
    pixels[..., 1] = np.clip(near / 0.20, 0, 1)
    pixels[..., 2] = np.clip(edge * 1.5 - 0.15 + (cells - 0.5) * 0.75, 0, 1) * (edge > 0)
    return core * fade, halo * fade, pixels


def blade_look(art):
    look = Look("a_blade")
    brushed, clouds, scratched = look.noise((3, 160, 160), 9), look.noise((1, 1, 1), 16), look.noise((14, 260, 260), 5, 2)
    placed = look.node("ShaderNodeMapping", {"Vector": look.uv, "Scale": (1, 2, 1)}).outputs[0]
    carved = look.node("ShaderNodeSeparateColor", {"Color": look.node("ShaderNodeTexImage", {"Vector": placed}, image=art).outputs[0]})
    glow, height, chips = carved.outputs
    dark = look.ramp(clouds, (0.30, (0.105, 0.125, 0.140)), (0.70, (0.285, 0.315, 0.355)))
    metal = look.mix(0.35, dark, look.ramp(brushed, (0.25, 0.35), (0.75, 1.0)), "MULTIPLY")
    metal = look.mix(look.math("MULTIPLY", chips, 0.85), metal, (0.66, 0.84, 0.82, 1))
    metal = look.mix(look.math("MULTIPLY", worn(look), 0.6), metal, (0.80, 0.86, 0.88, 1))
    metal = look.mix(height, (0.012, 0.030, 0.032, 1), metal)
    normal = look.bump(brushed, 0.10, 0.0006)
    normal = look.bump(look.ramp(scratched, (0.62, 0.0), (0.66, 1.0)), 0.18, 0.0004, normal)
    normal = look.bump(height, 1.0, 0.0030, normal)
    look.finish(Base_Color=metal, Metallic=0.92, Roughness=look.ramp(clouds, (0.3, 0.24), (0.7, 0.42)), Normal=normal,
                Emission_Color=CARVED, Emission_Strength=look.math("MULTIPLY", glow, 1.1))
    return look


def hilt_look(art):
    look = Look("b_hilt")
    clouds, fine, skin = look.noise((1, 1, 1), 34), look.noise((1, 1, 1), 210), look.noise((1, 1, 1), 480, 3)
    parts = look.node("ShaderNodeSeparateXYZ", {"Vector": look.uv})
    row = parts.outputs[1]
    leather = look.math("MULTIPLY", look.math("GREATER_THAN", row, 0.5), look.math("LESS_THAN", row, 0.75))
    column = look.math("FRACT", look.math("MULTIPLY", parts.outputs[0], 2.0), 0)
    stone = look.math("MULTIPLY", look.math("GREATER_THAN", row, 0.75), look.math("GREATER_THAN", column, 0.52))
    steel = look.ramp(clouds, (0.30, (0.100, 0.115, 0.125)), (0.55, (0.240, 0.265, 0.285)), (0.75, (0.400, 0.430, 0.450)))
    steel = look.mix(look.math("MULTIPLY", worn(look), 0.85), steel, (0.86, 0.84, 0.90, 1))
    placed = look.node("ShaderNodeMapping", {"Vector": look.uv, "Scale": (0.29, 8.7, 1), "Location": (0.045, 0.02, 0)}).outputs[0]
    carved = look.node("ShaderNodeSeparateColor", {"Color": look.node("ShaderNodeTexImage", {"Vector": placed}, image=art).outputs[0]})
    plain = look.math("MULTIPLY", look.math("LESS_THAN", row, 0.5), 1.0)
    height = look.math("MAXIMUM", carved.outputs[1], look.math("SUBTRACT", 1.0, plain))
    steel = look.mix(height, (0.012, 0.030, 0.032, 1), steel)
    hide = look.ramp(skin, (0.30, (0.050, 0.022, 0.062)), (0.70, (0.150, 0.070, 0.165)))
    hide = look.mix(look.math("MULTIPLY", worn(look), 0.5), hide, (0.34, 0.20, 0.34, 1))
    color = look.mix(stone, look.mix(leather, steel, hide), (0.02, 0.38, 0.32, 1))
    shine = look.math("MULTIPLY", look.math("SUBTRACT", 1.0, leather), look.math("SUBTRACT", 1.0, stone))
    rough = look.mix(leather, look.ramp(clouds, (0.3, 0.28), (0.7, 0.50)), (0.62, 0.62, 0.62, 1))
    normal = look.bump(look.mix(leather, fine, skin), 0.25, 0.0006)
    normal = look.bump(height, 0.9, 0.0022, normal)
    glow = look.math("MULTIPLY", look.math("MULTIPLY", carved.outputs[0], plain), 0.55)
    look.finish(Base_Color=color, Metallic=look.math("MULTIPLY", shine, 0.9), Roughness=look.mix(stone, rough, (0.08, 0.08, 0.08, 1)),
                Normal=normal, Emission_Color=CARVED, Emission_Strength=look.math("ADD", look.math("MULTIPLY", stone, 0.55), glow))
    return look


def haze():
    v, u = np.mgrid[-1:1:64j, 0:1:256j]
    out = np.ones((64, 256, 4))
    out[..., :3] = LINES[0]
    out[..., 3] = 0.20 * np.clip(1 - np.abs(v), 0, 1) ** 2 * np.clip(u / 0.1, 0, 1) * np.clip((1 - u) / 0.25, 0, 1)
    return out


def shine(blade_part, core, halo):
    rig = rigged("Glow", ["haze", "lines"])
    top = blade_part.copy()
    top.data = blade_part.data.copy()
    top.name = "b_lines"
    for vert in top.data.vertices:
        vert.co.z += 0.0012 * np.sign(vert.co.z)
    shape = Shape()
    for turn in range(3):
        a = math.pi * turn / 3
        spots = np.array([[(x, math.cos(a) * w, math.sin(a) * w) for w in (-0.20, 0, 0.20)] for x in np.linspace(0.08, 1.26, 8)])
        shape.grid(spots, (0, 0, 1, 1))
    mist = shape.build("a_haze", material("a_haze", haze()), 60)
    top.data.materials.clear()
    top.data.materials.append(material("b_lines", line_picture(core, halo)))
    layer = top.data.uv_layers[0].data
    for spot in layer:
        spot.uv = (spot.uv[0], spot.uv[1] * 2 % 1)
    bpy.context.collection.objects.link(top)
    attached(mist, rig, "haze")
    attached(top, rig, "lines")
    glowing(OUT / "glow.glb", rig)


started()
core, halo, pixels = maps()
art = data_picture("maps", pixels)
looks = blade_look(art), hilt_look(art)
parts = blade(looks[0].made), hilt(looks[1].made)
print("faces", *(len(part.data.polygons) for part in parts))
preview(OUT / "whole.png", (0.48, 0, 2), 1.55)
preview(OUT / "close.png", (0.02, 0, 2), 0.56)
shine(parts[0], core, halo)
done = [(part, baked(part, look, size)) for part, look, size in zip(parts, looks, (BLADE_ART, HILT_ART))]
for name, (long, broad) in SIZES.items():
    rig = rigged(name, ["sword"])
    for part, look in done:
        attached(sized(part, look, long, broad), rig, "sword")
    written(OUT / f"{name}.glb", rig)
