import math
import random
import sys
from pathlib import Path

import numpy as np
from palette import BLACK, BRIGHT, DUSK, HOT, INK, ORCHID, TEAL, VARIANTS, VIOLET, block_picture, box, misty, puff_picture
from stagekit_effects import paint
from stagekit_effects.cards import glowing, material, rigged, skinned
from stagekit_effects.paint import blended, blocks, carved, cloud, curled, seeded, spread

OUT = Path(sys.argv[-1])
RIBS, ROWS = 32, 10
SHARDS, FLAMES, PULSES = 12, 16, 3
LAYERS, PLANES = 9, 7
HILT, TIP = 0.20, 1.24
STACK = (0, 3, 2, 0, 1, 2, 3, 0, 1)
TAGS = dict.fromkeys(("a_shroud", "b_smoke", "c_puffs", "d_flecks", "f_wake", "g_pulses"), 244)


def haze(u, v, high, wide):
    mass, hue = curled(high, wide, 3), cloud(high, wide, 2, 3)
    grain = cloud(high, wide, 24, 3)
    tone = blended(hue * 1.6 - 0.45 + (grain - 0.5) * 0.7, INK, DUSK, VIOLET, ORCHID)
    rim = np.exp(-((mass - u * 0.72 - 0.10) / 0.07) ** 2)
    tone += (np.array(ORCHID) - tone) * (rim * 0.70)[..., None]
    return tone, np.clip((mass - u * 0.72 - 0.02) * 2.3, 0, 1) * 0.50


def runes(u, v, high, wide):
    mask = carved(high, wide)
    core, halo = np.clip(spread(mask, 1) * 1.6, 0, 1), np.clip(spread(mask, 7) * 2.2, 0, 1)
    lively = np.clip(cloud(high, wide, 3, 4) * 3.0 - 0.85, 0, 1)
    tone = blended(core, VIOLET, ORCHID, TEAL, BRIGHT)
    return tone, np.clip(core + halo * 0.45, 0, 1) * lively * (1 - u * 0.4)


def pixels(u, v, high, wide):
    level, alpha = np.zeros((high, wide)), np.zeros((high, wide))
    for size, share in ((32, 0.80), (16, 0.72), (8, 0.80)):
        shown = blocks(high, wide, size) > share + u * 0.16
        strength = blocks(high, wide, size)
        y, x = np.mgrid[0:high, 0:wide] % size
        border = np.minimum(np.minimum(x, size - 1 - x), np.minimum(y, size - 1 - y)) < max(1, size // 12)
        level = np.where(shown, np.where(border, 0.45 + 0.35 * strength, 0.16 * strength), level)
        alpha = np.where(shown, np.where(border, 0.80, 0.55 + 0.35 * strength), alpha)
    return blended(level, BLACK, VIOLET, ORCHID, HOT), alpha


def streams(u, v, high, wide):
    lanes = np.interp(v[:, 0] * 46, np.arange(47), paint.chance.random(47) ** 3)[:, None]
    broken = cloud(high, wide, 4, 4)
    level = np.clip(lanes * 1.5 * (broken * 2.2 - 0.45), 0, 1)
    return blended(level, DUSK, VIOLET, ORCHID, HOT), np.clip(level * 1.5 - u * 0.35, 0, 1)


def smoke_picture():
    sheets = []
    for drawn in (haze, runes, pixels, streams):
        high, wide = 256, 1024
        v, u = np.mgrid[0:high, 0:wide]
        u, v = u / (wide - 1), v / (high - 1)
        out = np.zeros((high, wide, 4))
        out[..., :3], alpha = drawn(u, v, high, wide)
        out[..., 3] = alpha * np.clip(v / 0.25, 0, 1) * np.clip((1 - v) / 0.06, 0, 1) * (1 - u) ** 0.6
        sheets.append(np.clip(out, 0, 1))
    return np.concatenate(sheets)


def shroud_picture():
    sheets = []
    for _ in range(VARIANTS):
        v, u = np.mgrid[0:128, 0:512]
        u, v = u / 511, v / 127
        mass = curled(128, 512, 3)
        ends = np.clip(u / 0.12, 0, 1) * np.clip((1 - u) / 0.12, 0, 1)
        body = np.clip((mass * 1.25 + 0.30 - v * 1.25) * 2.4, 0, 1) * ends
        rim = np.exp(-((mass * 1.25 + 0.16 - v * 1.25) / 0.09) ** 2) * ends
        lit = np.clip(spread(carved(256, 512)[64:192], 1) * 1.6, 0, 1) * np.clip(mass * 2 - 0.5, 0, 1) * ends
        out = misty(mass, rim * 0.74)
        out[..., :3] += (blended(lit, VIOLET, ORCHID, TEAL, BRIGHT) - out[..., :3]) * lit[..., None]
        out[..., 3] = np.clip(body * 0.50 + lit * body, 0, 1) * np.clip((1 - v) / 0.15, 0, 1)
        sheets.append(out)
    return np.concatenate(sheets)


def shell_picture():
    out = np.zeros((32, 32, 4))
    v = np.mgrid[0:32, 0:32][0] / 31
    glow = np.clip((v - 0.72) / 0.2, 0, 1) ** 1.6
    for channel in range(3):
        out[..., channel] = INK[channel] + (TEAL[channel] - INK[channel]) * glow
    out[..., 3] = 0.80 + 0.20 * glow
    return out


def flame_picture():
    high, wide = 128, 128
    v = np.mgrid[0:high, 0:wide][0] / (high - 1)
    mass = curled(high, wide, 3)
    glow = np.clip((mass * 1.6 + 0.25 - v * 1.5) * 1.3, 0, 1)
    out = np.zeros((high, wide, 4))
    for channel in range(3):
        out[..., channel] = ORCHID[channel] + (HOT[channel] - ORCHID[channel]) * np.clip(glow * 1.3 - 0.5, 0, 1)
    out[..., 3] = glow * 0.46 * np.clip((1 - v) / 0.2, 0, 1)
    return out


def sheet(at, v):
    return (at % VARIANTS + 0.03 + v * 0.94) / VARIANTS


def ribbon():
    faces = []
    for layer in range(LAYERS):
        across = layer / (LAYERS - 1) * 2 - 1
        for rib in range(RIBS - 1):
            for row in range(ROWS - 1):
                corners = []
                for r, k in ((rib, row), (rib + 1, row), (rib + 1, row + 1), (rib, row + 1)):
                    u, v = r / (RIBS - 1), k / (ROWS - 1)
                    deep = 0.13 * math.sin(math.pi * v ** 0.85) ** 0.7 * (0.45 + 0.85 * u) + 0.012
                    bulge = 0.02 * math.sin(r * 0.85 + layer * 2.1 + k)
                    spot = (HILT + (TIP - HILT) * v + bulge * u, across * deep, bulge)
                    corners.append((spot, (u, sheet(STACK[layer], v)), f"rib_{r:02d}"))
                faces.append(corners)
    return faces


def shroud():
    faces, stations = [], 14
    for plane in range(PLANES):
        turn = math.pi * 2 * plane / PLANES
        for at in range(stations):
            corners = []
            for a, v in ((at, 0), (at + 1, 0), (at + 1, 1), (at, 1)):
                along = a / stations
                wide = v * 0.25 * (0.75 + 0.25 * math.sin(along * 9 + plane * 2)) * (1 - 0.45 * along)
                lean = turn + 0.35 * v * math.sin(along * 5 + plane)
                corners.append(((0.12 + along * 1.24, math.cos(lean) * wide * 0.62, math.sin(lean) * wide),
                                (along, sheet(plane, v)), "blade"))
            faces.append(corners)
    return faces


def edge_picture():
    high, wide = 128, 512
    v, u = np.mgrid[0:high, 0:wide]
    u, v = u / (wide - 1), v / (high - 1)
    middle = 0.42 + (cloud(high, wide, 2, 5) - 0.5) * 0.55
    core = np.exp(-((v - 0.30) / 0.035) ** 2)
    arcs = np.exp(-np.abs(v - middle) / 0.018) * (cloud(high, wide, 3, 3) > 0.42)
    glow = np.exp(-((v - 0.32) / 0.16) ** 2) * (0.35 + 0.65 * cloud(high, wide, 4, 4))
    out = np.zeros((high, wide, 4))
    out[..., :3] = blended(np.clip(core + arcs * 0.9 + glow * 0.45, 0, 1), VIOLET, ORCHID, ORCHID, HOT)
    out[..., 3] = np.clip(core * 0.95 + arcs + glow * 0.5, 0, 1) * np.clip((1 - v) / 0.1, 0, 1) * (1 - u) ** 0.8
    return out


def wake():
    faces = []
    for rib in range(RIBS - 1):
        corners = []
        for r, v in ((rib, 0), (rib + 1, 0), (rib + 1, 1), (rib, 1)):
            fade = (1 - r / (RIBS - 1)) ** 0.4
            corners.append(((1.13 + v * 0.30 * fade, 0, 0), (r / (RIBS - 1), v), f"rib_{r:02d}"))
        faces.append(corners)
    return faces


def shards():
    faces = []
    for at in range(SHARDS):
        long, wide, thick = random.uniform(0.08, 0.15), random.uniform(0.028, 0.046), random.uniform(0.020, 0.032)
        ends = ((long, 0, 0), (-long * 0.55, 0, 0))
        ring = ((0, thick, 0), (0, 0, wide), (0, -thick, 0), (0, 0, -wide))
        for end in ends:
            for a, b in zip(ring, ring[1:] + ring[:1]):
                faces.append([(end, (0.5, 0.95), f"shard_{at:02d}"), (a, (0, 0.1), f"shard_{at:02d}"),
                              (b, (1, 0.75), f"shard_{at:02d}")])
    return faces


def flames():
    faces = []
    for at in range(FLAMES):
        half, name = random.uniform(0.13, 0.20), f"flame_{at:02d}"
        for a, b in (((1, 0, 0), (0, 0, 1)), ((0, 1, 0), (0, 0, 1)), ((1, 0, 0), (0, 1, 0))):
            corners = []
            for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                spot = tuple((a[k] * i + b[k] * j) * half for k in range(3))
                corners.append((spot, ((at % VARIANTS + 0.5 + i * 0.48) / VARIANTS, 0.5 + j * 0.48), name))
            faces.append(corners)
    return faces


def pulses():
    faces = []
    for at in range(PULSES):
        name = f"pulse_{at:02d}"
        ring = ((0, 0.034, 0), (0, 0, 0.085), (0, -0.034, 0), (0, 0, -0.085))
        for a, b in zip(ring, ring[1:] + ring[:1]):
            faces.append([((-0.045, a[1], a[2]), (0.5, 0.6), name), ((-0.045, b[1], b[2]), (0.5, 0.6), name),
                          ((0.02, b[1], b[2]), (0.5, 0.05), name), ((0.02, a[1], a[2]), (0.5, 0.05), name)])
    return faces


def flecks():
    faces = []
    for _ in range(300):
        rib = min(RIBS - 1, int(random.random() ** 0.8 * RIBS))
        spread = 0.05 + 0.16 * rib / RIBS
        middle = (random.uniform(0.30, 1.44), random.uniform(-spread, spread), random.uniform(-0.10, 0.10))
        faces += box(middle, (0.005 + 0.034 * random.random() ** 2.6) * (0.6 + rib / RIBS), f"rib_{rib:02d}")
    return faces


def swarm():
    faces = []
    for at in range(FLAMES):
        for _ in range(7):
            middle = [random.uniform(-0.17, 0.17) for _ in range(3)]
            faces += box(middle, 0.006 + 0.020 * random.random() ** 2, f"flame_{at:02d}")
    for at in range(SHARDS):
        for _ in range(6):
            middle = (random.uniform(-0.12, 0.16), random.uniform(-0.07, 0.07), random.uniform(-0.09, 0.09))
            faces += box(middle, 0.007 + 0.022 * random.random() ** 2, f"shard_{at:02d}")
    return faces


seeded(7)
rig = rigged("Twilight", ["blade", *(f"rib_{at:02d}" for at in range(RIBS)), *(f"shard_{at:02d}" for at in range(SHARDS)),
                          *(f"flame_{at:02d}" for at in range(FLAMES)), *(f"pulse_{at:02d}" for at in range(PULSES))])
crystal, block = material("shell", shell_picture()), material("block", block_picture())
skinned("a_shroud", rig, material("a_shroud", shroud_picture()), shroud())
skinned("b_smoke", rig, material("b_smoke", smoke_picture()), ribbon())
skinned("c_puffs", rig, material("c_puffs", puff_picture()), flames())
skinned("d_flecks", rig, block, flecks() + swarm())
skinned("e_shards", rig, crystal, shards())
fire = material("flame", flame_picture())
skinned("f_wake", rig, material("edge", edge_picture()), wake())
skinned("g_pulses", rig, fire, pulses())
glowing(OUT / "twilight.glb", rig, TAGS)
