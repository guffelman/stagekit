import random

import numpy as np
from stagekit_effects.paint import blended, cracks, curled

VARIANTS = 4
TEAL, BRIGHT, INK = (0.17, 0.80, 0.66), (0.62, 0.98, 0.88), (0.010, 0.014, 0.040)
VIOLET, DUSK = (0.18, 0.13, 0.68), (0.045, 0.038, 0.23)
ORCHID, HOT = (0.33, 0.42, 0.99), (0.86, 0.94, 1.0)
BLACK = (0.0, 0.0, 0.0)
GRAIN = (0.62, 0.24, 0.14)
LINES = (0.16, 0.74, 0.60), (0.66, 1.0, 0.90)


def misty(body, light):
    out = np.zeros((*body.shape, 4))
    for channel in range(3):
        shade = INK[channel] + (DUSK[channel] - INK[channel]) * np.clip(body * 1.6, 0, 1)
        shade = shade + (VIOLET[channel] - shade) * np.clip(light * 1.4, 0, 1) * 0.8
        out[..., channel] = shade + (ORCHID[channel] - shade) * np.clip(light * 2.2 - 1.0, 0, 1)
    return out


def puff_picture():
    sheets = []
    for _ in range(VARIANTS):
        y, x = np.mgrid[-1:1:128j, -1:1:128j]
        mass, away = curled(128, 128, 3), np.hypot(x, y)
        body = np.clip((mass + 0.42 - away * 1.15) * 2.0, 0, 1) * np.clip((1 - away) / 0.2, 0, 1)
        rim = np.exp(-((mass + 0.30 - away * 1.15) / 0.09) ** 2)
        lit = cracks(128, 128, 3) * body
        out = misty(mass, rim * 0.68)
        out[..., :3] += (blended(lit, VIOLET, ORCHID, HOT) - out[..., :3]) * lit[..., None]
        out[..., 3] = np.clip(body * 0.46 + lit * 0.6, 0, 1)
        sheets.append(out)
    return np.concatenate(sheets, 1)


def block_picture():
    v, u = np.mgrid[0:128, 0:128] / 127
    rim = np.minimum(np.minimum(u, 1 - u), np.minimum(v, 1 - v))
    edge = np.clip(1 - rim / 0.07, 0, 1) ** 1.4
    glow = np.clip(1 - rim / 0.30, 0, 1) ** 2
    dark, hollow, lit = (np.ones((128, 128, 4)) for _ in range(3))
    dark[..., :3] = blended(edge * 0.62, BLACK, VIOLET, ORCHID)
    hollow[..., :3] = blended(edge, VIOLET, ORCHID, HOT)
    hollow[..., 3] = np.clip(edge + glow * 0.45 + 0.06, 0, 1)
    lit[..., :3] = blended(edge * 0.8, VIOLET, ORCHID, HOT)
    lit[..., 3] = 0.85
    return np.concatenate((dark, hollow, lit), 1)


def box(middle, size, bone):
    faces, kind = [], random.choices(range(3), GRAIN)[0]
    for axis in range(3):
        one, two = (axis + 1) % 3, (axis + 2) % 3
        for side in (1, -1):
            corners = []
            for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                spot = [0, 0, 0]
                spot[axis], spot[one], spot[two] = side * size, i * size, j * size
                corners.append((tuple(m + k for m, k in zip(middle, spot)), ((kind + 0.5 + i * 0.49) / 3, 0.5 + j * 0.49), bone))
            faces.append(corners)
    return faces


def line_picture(core, halo):
    out = np.zeros((*core.shape, 4))
    for channel in range(3):
        out[..., channel] = LINES[0][channel] + (LINES[1][channel] - LINES[0][channel]) * core
    out[..., 3] = np.clip(core * 0.80 + halo * 0.26, 0, 1)
    return out
