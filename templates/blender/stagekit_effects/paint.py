import random

import numpy as np

chance = np.random.default_rng(0)


def seeded(number):
    global chance
    random.seed(number)
    chance = np.random.default_rng(number)


def blocks(high, wide, size):
    return np.kron(chance.random((high // size, wide // size)), np.ones((size, size)))


def cloud(high, wide, cells, octaves=5):
    total, weight = np.zeros((high, wide)), 0
    y, x = np.mgrid[0:high, 0:wide]
    for octave in range(octaves):
        many = cells * 2 ** octave
        knots = chance.random((many, many * wide // high))
        rows, columns = y * many / high, x * many / high
        r, c = rows.astype(int), columns.astype(int)
        fr, fc = ((k - k.astype(int)) for k in (rows, columns))
        fr, fc = fr * fr * (3 - 2 * fr), fc * fc * (3 - 2 * fc)
        knot = lambda a, b: knots[(r + a) % knots.shape[0], (c + b) % knots.shape[1]]
        level = (knot(0, 0) * (1 - fc) + knot(0, 1) * fc) * (1 - fr) + (knot(1, 0) * (1 - fc) + knot(1, 1) * fc) * fr
        total, weight = total + level * 0.55 ** octave, weight + 0.55 ** octave
    return total / weight


def curled(high, wide, cells, pull=0.16):
    base, down, over = cloud(high, wide, cells), cloud(high, wide, cells), cloud(high, wide, cells)
    y, x = np.mgrid[0:high, 0:wide]
    y = (y + (down - 0.5) * high * pull * 4).astype(int) % high
    x = (x + (over - 0.5) * high * pull * 4).astype(int) % wide
    return np.clip((base[y, x] - 0.28) / 0.44, 0, 1)


def blended(level, *stops):
    at = np.linspace(0, 1, len(stops))
    return np.stack([np.interp(np.clip(level, 0, 1), at, [stop[k] for stop in stops]) for k in range(3)], -1)


def cracks(high, wide, cells, sharp=0.045):
    first, bent = cloud(high, wide, cells, 4), cloud(high, wide, cells * 2, 3)
    lines = np.exp(-np.abs(first - 0.5) / sharp) + 0.6 * np.exp(-np.abs(bent - 0.5) / (sharp * 0.6))
    return np.clip(lines, 0, 1) ** 1.5


def spread(mask, far):
    out = mask.astype(float)
    for axis in (0, 1):
        out = sum(np.roll(out, k, axis) * (1 - abs(k) / (far + 1)) for k in range(-far, far + 1)) / (far + 1)
    return out


def walked(high, wide, taken):
    free = [(r, c) for r in range(high) for c in range(wide) if not taken[r, c]]
    if not free:
        return []
    path = [random.choice(free)]
    taken[path[0]] = True
    for _ in range(random.randint(3, 11)):
        r, c = path[-1]
        ways = [(r + a, c + b) for a, b in ((0, 1), (0, -1), (1, 0), (-1, 0))
                if 0 <= r + a < high and 0 <= c + b < wide and not taken[r + a, c + b]]
        if not ways:
            break
        path.append(random.choice(ways))
        taken[path[-1]] = True
    return path


def carved(high, wide, cell=16):
    mask, y, x = np.zeros((high, wide), bool), *np.mgrid[0:high, 0:wide]
    taken = np.zeros((high // cell, wide // cell), bool)
    for middle in range(cell * 5, wide - cell * 4, cell * 11):
        row = random.randint(4, high // cell - 5) * cell
        away = np.hypot(x - middle, y - row)
        for ring in (cell * 0.5, cell * 1.35, cell * 2.2, cell * 3.0):
            mask |= (np.abs(away - ring) < 1.6) & ~((np.abs(y - row) < cell * 0.45) & (x > middle))
        mask |= (np.abs(y - row) < 1.6) & (x > middle + cell * 0.5) & (x < middle + cell * 4)
        taken[row // cell - 3:row // cell + 4, middle // cell - 3:middle // cell + 5] = True
    while not taken.all():
        path = walked(*taken.shape, taken)
        for (r, c), (r2, c2) in zip(path, path[1:]):
            top, left = min(r, r2) * cell + cell // 2, min(c, c2) * cell + cell // 2
            mask[top - 1:top + abs(r - r2) * cell + 2, left - 1:left + abs(c - c2) * cell + 2] = True
    return mask


def squares(high, wide, count, small, large, seed):
    pick, out = np.random.default_rng(seed), np.zeros((high, wide))
    for _ in range(count):
        size = int(pick.integers(small, large))
        y, x = int(pick.integers(0, high - size)), int(np.clip(pick.normal(0.5, 0.17), 0.04, 0.9) * (wide - size))
        level = pick.uniform(0.35, 1)
        out[y:y + size, x:x + size] = np.maximum(out[y:y + size, x:x + size], level * 0.25)
        for edge in (np.s_[y:y + 2, x:x + size], np.s_[y + size - 2:y + size, x:x + size],
                     np.s_[y:y + size, x:x + 2], np.s_[y:y + size, x + size - 2:x + size]):
            out[edge] = level
    return out


def around(picture, away, angle, twist=0.0):
    high, wide = picture.shape
    rows = np.clip(away * high, 0, high - 1).astype(int)
    return picture[rows, ((angle + twist * away) % 1 * (wide - 1)).astype(int)]


def nearest(x, y, lines, rings):
    near = np.full(x.shape, 9.0)
    for line in lines:
        for (ax, ay), (bx, by) in zip(line, line[1:]):
            long = max((bx - ax) ** 2 + (by - ay) ** 2, 1e-6)
            t = np.clip(((x - ax) * (bx - ax) + (y - ay) * (by - ay)) / long, 0, 1)
            near = np.minimum(near, np.hypot(x - ax - t * (bx - ax), y - ay - t * (by - ay)))
    for ax, ay, size in rings:
        near = np.minimum(near, np.abs(np.hypot(x - ax, y - ay) - size))
    return near
