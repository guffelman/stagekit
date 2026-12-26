import math

import bpy
import numpy as np

SIZE = 512
known = {}


def smooth(low, high, value):
    share = np.clip((value - low) / (high - low), 0, 1)
    return share * share * (3 - 2 * share)


def grid(size=SIZE):
    line = (np.arange(size) + 0.5) / size
    return np.meshgrid(line, line)


def spiral(center, reach, turns, way):
    share = np.linspace(0, 1, 170)
    angle = (share - 1) * turns * math.tau * way
    away = reach * (0.1 + 0.9 * share)
    points = np.stack([center[0] + np.cos(angle) * away, center[1] + np.sin(angle) * away], 1)
    return points, 0.007 + 0.011 * np.sin(math.pi * share) ** 0.7


def leaf(points, index, long, way):
    along = points[index + 1] - points[index - 1]
    along /= np.linalg.norm(along)
    aside = np.array([-along[1], along[0]]) * way
    share = np.linspace(0, 1, 26)[:, None]
    line = points[index] + (along * share * 0.75 + aside * share**1.7) * long
    return line, 0.017 * np.sin(math.pi * np.clip(share[:, 0] * 0.9 + 0.1, 0, 1)) ** 0.8


def scrolls():
    strokes = []
    for middle, way in (((0.5, 0.25), 1), ((1.0, 0.75), -1)):
        for side in (1, -1):
            points, wide = spiral((-0.22, 0.0), 0.22, 1.45, way)
            strokes.append((points, wide))
            strokes.append((points[:1], np.array([0.03])))
            for index, long, out in ((60, 0.075, 1), (92, 0.1, -1), (118, 0.1, 1), (143, 0.12, -1), (160, 0.08, 1)):
                strokes.append(leaf(points, index, long, out * way))
            for index in range(-7, 0):
                points, wide = strokes[index]
                strokes[index] = (points * side + middle, wide)
    points, wide = np.concatenate([stroke[0] for stroke in strokes]), np.concatenate([stroke[1] for stroke in strokes])
    x, y = grid()
    away = np.full(x.shape, 9.0)
    for (px, py), thick in zip(points % 1, wide):
        across, down = np.abs(x - px), np.abs(y - py)
        away = np.minimum(away, np.hypot(np.minimum(across, 1 - across), np.minimum(down, 1 - down)) - thick)
    return smooth(0.007, -0.006, away)


def rings():
    x, y = grid()
    x, y, out = x * 4, y * 4, np.zeros((SIZE, SIZE))
    for row in range(-1, 10):
        for column in range(-1, 6):
            dx, dy = x - column - 0.5 * (row % 2), y - row * 0.5
            away = np.hypot(dx, dy)
            wire = np.sqrt(np.clip(1 - ((away - 0.42) / 0.12) ** 2, 0, 1))
            over = 0.62 + 0.38 * np.cos(np.arctan2(dy, dx) * 1 + (math.pi / 2 if row % 2 else -math.pi / 2))
            out = np.maximum(out, wire * over)
    return out


def weave():
    x, y = grid()
    x, y = x * 16, y * 16
    over = (np.floor(x) + np.floor(y)) % 2
    warp, weft = np.sin(math.pi * (x % 1)) ** 0.6, np.sin(math.pi * (y % 1)) ** 0.6
    return np.where(over > 0, warp * (0.6 + 0.4 * weft), weft * (0.6 + 0.4 * warp))


MADE = {"scrolls": scrolls, "rings": rings, "weave": weave}


def pattern(name):
    if name not in known or known[name].name not in bpy.data.images:
        values = MADE[name]()
        image = bpy.data.images.new(name, SIZE, SIZE, alpha=False, float_buffer=True, is_data=True)
        pixels = np.ones((SIZE, SIZE, 4), np.float32)
        pixels[..., :3] = values[..., None]
        image.pixels.foreach_set(pixels.ravel())
        image.pack()
        known[name] = image
    return known[name]
