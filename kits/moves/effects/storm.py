import math
import random
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

import numpy as np
import orb
from palette import BLACK, BRIGHT, DUSK, HOT, INK, ORCHID, TEAL, VARIANTS, VIOLET, block_picture, box, puff_picture
from stagekit_effects.cards import glowing, loaded, material, rigged, skinned
from stagekit_effects.paint import around, blended, blocks, carved, cloud, curled, seeded, spread, squares

OUT = Path(sys.argv[-1])
SPOKES, CUBES, PUFFS, WAVES = 16, 24, 12, 32
ACROSS, DOWN, SHEET = 2, 2, 4
STRANDS, TURNS_UP, STEPS = 4, 1.4, 40
SIZE = 512
WALL, SKIRT, LEAN = 1.0, 0.75, 0.30
TAGS = {**{f"g_orb_{half}": 250 for half in range(orb.FRAMES // SHEET)},
        "d_beam": 249, "d_strand": 248, "e_wave": 247, "a_ground": 246, "b_rune": 245}


def polar():
    y, x = np.mgrid[-1:1:SIZE * 1j, -1:1:SIZE * 1j]
    return np.hypot(x, y), np.arctan2(y, x) / (2 * math.pi) % 1


def ground_picture():
    away, angle = polar()
    mass = around(curled(256, 1024, 3), away, angle, 0.55)
    arms = 0.5 + 0.5 * np.cos((angle * 5 + away * 2.6) * 2 * math.pi)
    body = np.clip(mass * 0.9 + arms * 0.45 + 0.15 - away * 0.55, 0, 1)
    rim = np.exp(-((mass + arms * 0.3 - 0.62) / 0.10) ** 2)
    out = np.zeros((SIZE, SIZE, 4))
    out[..., :3] = blended(body * 0.75 + rim * 0.5, BLACK, INK, DUSK, VIOLET, ORCHID)
    out[..., 3] = np.clip(body * 1.25, 0, 0.92) * np.clip((1 - away) / 0.22, 0, 1)
    return out


def rune_picture():
    away, angle = polar()
    lines = around(carved(256, 1024).astype(float), away, angle)
    lines *= (away > 0.30) & (away < 0.86) & ~((away > 0.55) & (away < 0.62))
    for ring, thick in ((0.28, 0.006), (0.56, 0.005), (0.61, 0.005), (0.87, 0.007), (0.93, 0.004)):
        lines = np.maximum(lines, np.abs(away - ring) < thick)
    core, halo = np.clip(spread(lines, 1) * 1.7, 0, 1), np.clip(spread(lines, 6) * 2.0, 0, 1)
    out = np.zeros((SIZE, SIZE, 4))
    out[..., :3] = blended(core, VIOLET, ORCHID, TEAL, BRIGHT)
    out[..., 3] = np.clip(core + halo * 0.40, 0, 1) * np.clip((1 - away) / 0.05, 0, 1)
    return out


def wave_picture():
    v, u = np.mgrid[0:256, 0:512]
    u, v = u / 511, v / 255
    torn = curled(256, 512, 4)
    body = np.clip((torn * 1.7 + 0.12 - v * 1.45) * 2.0, 0, 1)
    edge = np.exp(-((torn * 1.7 - 0.02 - v * 1.45) / 0.09) ** 2)
    foot = np.exp(-(v / 0.10) ** 2)
    out = np.zeros((256, 512, 4))
    out[..., :3] = blended(np.clip(edge * 0.75 + foot, 0, 1), DUSK, VIOLET, ORCHID, HOT)
    out[..., 3] = np.clip(body * 0.55 + edge * 0.5 + foot * 0.8, 0, 1) * np.clip((1 - v) / 0.1, 0, 1)
    out[:, -32:] += (out[:, :1] - out[:, -32:]) * np.linspace(0, 1, 32)[None, :, None]
    return out


def beam_picture():
    v, u = np.mgrid[0:1024, 0:512]
    u, v = u / 511 * 2 - 1, v / 1023
    bend = (cloud(1024, 512, 3, 3) - 0.5) * 0.5
    side = np.abs(u + bend * (0.4 + v))
    fall = np.clip(1 - np.abs(u), 0, 1) ** 1.5
    torn = curled(1024, 512, 4)
    wisps = np.exp(-((torn - 0.55) / 0.07) ** 2)
    core = np.exp(-(side / 0.13) ** 2) * (0.45 + 0.55 * torn)
    bits = squares(1024, 512, 90, 8, 38, 5)
    level = np.clip(core * 0.95 + wisps * fall * 0.6 + bits * 0.8, 0, 1)
    out = np.zeros((1024, 512, 4))
    out[..., :3] = blended(level, DUSK, VIOLET, ORCHID, HOT)
    haze = np.clip(torn * 1.5 - 0.45, 0, 1) * fall * 0.42
    out[..., 3] = np.clip(haze + core * 0.75 + wisps * fall * 0.6 + bits * fall ** 0.4, 0, 0.95)
    out[..., 3] *= np.clip((1 - v) / 0.45, 0, 1) * np.clip(v / 0.02, 0, 1)
    return out


def strand_picture():
    v, u = np.mgrid[0:128, 0:1024]
    u, v = u / 1023, v / 127 * 2 - 1
    torn = curled(128, 1024, 4)
    soft = np.clip(1 - np.abs(v) - (1 - torn) * 0.55, 0, 1)
    thread = np.exp(-((v + (torn - 0.5) * 0.5) / 0.10) ** 2)
    level = np.clip(thread * 0.95 + soft * 0.55, 0, 1)
    out = np.zeros((128, 1024, 4))
    out[..., :3] = blended(level, INK, VIOLET, ORCHID, HOT)
    out[..., 3] = np.clip(soft * 1.2 + thread * 0.7, 0, 1) * np.clip(u / 0.06, 0, 1) * np.clip((1 - u) / 0.35, 0, 1)
    out[..., 3] *= np.clip((1 - np.abs(v)) / 0.12, 0, 1)
    return out


def orb_frame(shot, at):
    edge, rune, arc, cover = (shot[..., k] for k in range(4))
    edge, rune, arc = edge * cover, rune * cover, arc * cover
    high, wide = cover.shape
    y, x = np.mgrid[-1:1:high * 1j, -1:1:wide * 1j]
    share = at / (orb.FRAMES - 1)
    halo = np.clip(spread(np.clip(edge + arc, 0, 1), 4) * 0.7 + spread(np.clip(edge + arc, 0, 1), 12) * 0.6, 0, 1)
    green = np.clip(rune * 1.0 + spread(rune, 3) * 0.7, 0, 1)
    inside = np.clip((1 - np.maximum(np.abs(x), np.abs(y))) / 0.10, 0, 1)
    solid = np.clip(cover - arc, 0, 1) * (1 - shot[..., 2])
    out = np.zeros((high, wide, 4))
    tone = blended(np.clip(edge * 0.85 + arc * 0.70 + halo * 0.18, 0, 1), INK, DUSK, VIOLET, ORCHID, HOT)
    tone = tone * (1 - solid[..., None] * 0.35)
    tone += (blended(green, VIOLET, TEAL, BRIGHT) - tone) * green[..., None]
    out[..., :3] = np.clip(tone, 0, 1)
    ground = -0.6 / (0.6 + 4.2 * (1 - (1 - share) ** 3))
    ragged = ground + 0.10 + 0.10 * (blocks(high, wide, 16) - 0.5)
    inside *= np.clip((y - ragged + 0.09) / 0.18, 0, 1)
    out[..., 3] = np.clip(solid * 0.96 + arc + halo * 0.45 + green * 0.5, 0, 1) * inside * np.clip((orb.FRAMES - at) / 5, 0, 1)
    return out


def orb_picture(frames, half):
    rows = []
    for row in range(DOWN):
        rows.append(np.concatenate([orb_frame(frames[half * SHEET + row * ACROSS + at], half * SHEET + row * ACROSS + at) for at in range(ACROSS)], 1))
    return np.concatenate(rows, 0)


def disc(high):
    faces, middle = [], ((0, high, 0), (0.5, 0.5), "centre")

    def corner(kind, spoke, far):
        turn = 2 * math.pi * spoke / SPOKES
        return (0, high, 0), (0.5 + math.cos(turn) * far, 0.5 + math.sin(turn) * far), f"{kind}_{spoke % SPOKES:02d}"

    for at in range(SPOKES):
        near = corner("mid", at, 0.25), corner("mid", at + 1, 0.25)
        faces.append([middle, *near])
        faces.append([near[0], corner("rim", at, 0.5), corner("rim", at + 1, 0.5), near[1]])
    return faces


def wave():
    pick = random.Random(9)
    tall = [WALL * pick.uniform(0.7, 1.3) for _ in range(WAVES)]
    faces = []
    for at in range(WAVES):
        for crest in (True, False):
            corners = []
            for spoke, top in ((at, 0), (at + 1, 0), (at + 1, 1), (at, 1)):
                spot = (LEAN * top, tall[spoke % WAVES] * top, 0) if crest else (-SKIRT * top, 0.04, 0)
                corners.append((spot, (spoke / WAVES * 2, 0.02 + top * 0.96), f"wave_{spoke % WAVES:02d}"))
            faces.append(corners)
    return faces


def beam():
    corners = []
    for x, y in ((-1, 0), (1, 0), (1, 1), (-1, 1)):
        corners.append(((x * 0.85, y * 5, 0), (0.5 + x * 0.49, 0.01 + y * 0.98), "beam"))
    return [corners]


def strands():
    faces = []
    for strand in range(STRANDS):
        far, tall, start = 0.24 + strand * 0.10, 0.62 - strand * 0.07, strand * 1.9

        def corner(step, side):
            share = step / STEPS
            turn = start + share * TURNS_UP * 2 * math.pi
            out = far * (0.55 + 0.7 * share)
            high = share * (4.4 - strand * 0.5) + side * tall * (0.4 + 0.6 * share)
            return (math.cos(turn) * out, max(high, 0), math.sin(turn) * out), (share, 0.5 + side * 0.48), f"strand_{strand:02d}"

        for step in range(STEPS):
            faces.append([corner(step, -1), corner(step + 1, -1), corner(step + 1, 1), corner(step, 1)])
    return faces


def orb_cards(half):
    faces = []
    for at in range(SHEET):
        column, row = at % ACROSS, at // ACROSS
        corners = []
        for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            uv = (column + 0.5 + i * 0.49) / ACROSS, (row + 0.5 + j * 0.49) / DOWN
            corners.append(((i, j, 0), uv, f"orb_{half * SHEET + at:02d}"))
        faces.append(corners)
    return faces


def cubes():
    faces = []
    for at in range(CUBES):
        name = f"cube_{at:02d}"
        faces += box((0, 0, 0), random.uniform(0.045, 0.13), name)
        for _ in range(4):
            faces += box([random.uniform(-0.35, 0.35) for _ in range(3)], random.uniform(0.012, 0.045), name)
    return faces


def puffs():
    faces = []
    for at in range(PUFFS):
        for a, b in (((1, 0, 0), (0, 1, 0)), ((0, 0, 1), (0, 1, 0)), ((0.7, 0, 0.7), (0, 1, 0)), ((1, 0, 0), (0, 0, 1))):
            corners = []
            for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                spot = tuple((a[k] * i + b[k] * j) * 0.6 for k in range(3))
                corners.append((spot, ((at % VARIANTS + 0.5 + i * 0.48) / VARIANTS, 0.5 + j * 0.48), f"puff_{at:02d}"))
            faces.append(corners)
    return faces


def many(name, count):
    return [f"{name}_{at:02d}" for at in range(count)]


with TemporaryDirectory() as folder:
    orb.rendered(Path(folder))
    frames = [loaded(Path(folder) / f"{at:02d}.png") for at in range(orb.FRAMES)]
seeded(7)
random.seed(11)
rig = rigged("Storm", ["centre", *many("mid", SPOKES), *many("rim", SPOKES), *many("wave", WAVES), "beam", *many("cube", CUBES), *many("puff", PUFFS),
                       *many("orb", orb.FRAMES), *many("strand", STRANDS)])
skinned("a_ground", rig, material("a_ground", ground_picture()), disc(0.03))
skinned("b_rune", rig, material("b_rune", rune_picture()), disc(0.07))
skinned("c_puffs", rig, material("c_puffs", puff_picture()), puffs())
skinned("d_beam", rig, material("d_beam", beam_picture()), beam())
skinned("d_strand", rig, material("d_strand", strand_picture()), strands())
skinned("e_wave", rig, material("e_wave", wave_picture()), wave())
skinned("f_cubes", rig, material("f_cubes", block_picture()), cubes())
for half in range(orb.FRAMES // SHEET):
    skinned(f"g_orb_{half}", rig, material(f"g_orb_{half}", orb_picture(frames, half)), orb_cards(half))
glowing(OUT / "storm.glb", rig, TAGS)
