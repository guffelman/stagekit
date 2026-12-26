import numpy as np

RATE = 30
BONES = {
    "pelvis": "Hips", "spine_01": "Chest", "spine_02": "Chest2", "spine_03": "Chest4", "neck_01": "Neck", "head": "Head",
}
for side, word in (("l", "Left"), ("r", "Right")):
    BONES |= {
        f"clavicle_{side}": f"{word}Collar", f"upperarm_{side}": f"{word}Shoulder", f"lowerarm_{side}": f"{word}Elbow",
        f"hand_{side}": f"{word}Wrist", f"thigh_{side}": f"{word}Hip", f"calf_{side}": f"{word}Knee",
        f"foot_{side}": f"{word}Ankle", f"ball_{side}": f"{word}Toe",
    }
AIMS = {"clavicle": "upperarm", "upperarm": "lowerarm", "lowerarm": "hand", "thigh": "calf", "calf": "foot", "foot": "ball"}
FOLLOWS = {"hand": "lowerarm", "ball": "foot"}
LEAST_REACH = 0.4
WAYS = {"forward": (0, 1), "back": (0, -1), "left": (1, 0), "right": (-1, 0)}


def spin(axis, degrees):
    half = np.radians(degrees) / 2
    out = np.zeros((len(half), 4))
    out[:, "XYZ".index(axis)], out[:, 3] = np.sin(half), np.cos(half)
    return out


def between(a, b):
    a, b = a / np.linalg.norm(a), b / np.linalg.norm(b)
    out = np.append(np.cross(a, b), 1 + a @ b)
    return out / np.linalg.norm(out)


def smooth(values, size):
    reach = np.arange(-3 * size, 3 * size + 1)
    weights = np.exp(-0.5 * (reach / size) ** 2)
    padded = np.pad(values, ((len(reach) // 2,) * 2, (0, 0)), "edge")
    return np.stack([np.convolve(padded[:, a], weights / weights.sum(), "valid") for a in range(values.shape[1])], 1)


class Capture:
    def __init__(self, path, names, rest, quat):
        self.names, self.quat = names, quat
        header, _, body = path.read_text().partition("MOTION")
        joints, parents, offsets, channels = self.skeleton(header)
        lines = body.strip().splitlines()
        step = max(1, round(1 / float(lines[1].split()[-1]) / RATE))
        numbers = np.array([line.split() for line in lines[2::step]], float)
        turns, places, still = {}, {}, {}
        at = 0
        for name in joints:
            own, place = np.tile([0.0, 0, 0, 1], (len(numbers), 1)), np.tile(offsets[name], (len(numbers), 1))
            for channel in channels[name]:
                column = numbers[:, at]
                at += 1
                if channel.endswith("position"):
                    place[:, "XYZ".index(channel[0])] = column
                else:
                    own = quat.times(own, spin(channel[0], column))
            parent = parents[name]
            if parent:
                still[name] = still[parent] + offsets[name]
                place = places[parent] + quat.rotate(turns[parent], np.tile(offsets[name], (len(numbers), 1)))
                own = quat.times(turns[parent], own)
            else:
                still[name] = np.zeros(3)
            turns[name], places[name] = own, place
        fix = self.aligned(still, rest)
        self.spins = np.stack([quat.times(turns[BONES[n]], fix[n]) for n in names], 1)
        leg = lambda at, a, b, c: np.linalg.norm(at(a) - at(b)) + np.linalg.norm(at(b) - at(c))
        ours = leg(lambda n: rest[names.index(n)], "thigh_l", "calf_l", "foot_l")
        theirs = leg(lambda n: still[BONES[n]], "thigh_l", "calf_l", "foot_l")
        self.hips = places["Hips"] * ours / theirs
        self.points = {n: places[BONES[n]] * ours / theirs for n in ("foot_l", "foot_r", "hand_l", "hand_r", "head", "thigh_l", "thigh_r")}

    @staticmethod
    def skeleton(header):
        joints, parents, offsets, channels, stack = [], {}, {}, {}, []
        for line in header.splitlines():
            word, *rest = line.split() or [""]
            if word in ("ROOT", "JOINT"):
                name = rest[0]
                joints.append(name)
                parents[name] = next((s for s in reversed(stack) if s), None)
                channels[name] = []
            elif word == "End":
                name = None
            elif word == "{":
                stack.append(name)
            elif word == "}":
                stack.pop()
            elif word == "OFFSET" and stack[-1]:
                offsets[stack[-1]] = np.array(rest, float)
            elif word == "CHANNELS":
                channels[stack[-1]] = rest[1:]
        return joints, parents, offsets, channels

    def aligned(self, still, rest):
        fix = {}
        for name in self.names:
            kind, _, side = name.rpartition("_")
            if kind in AIMS:
                aim = f"{AIMS[kind]}_{side}"
                fix[name] = between(rest[self.names.index(aim)] - rest[self.names.index(name)], still[BONES[aim]] - still[BONES[name]])
            elif kind in FOLLOWS:
                fix[name] = fix[f"{FOLLOWS[kind]}_{side}"]
            else:
                fix[name] = np.array([0.0, 0, 0, 1])
        return fix

    def cycle(self, way, cut, lengths):
        across = smooth(self.points["thigh_l"] - self.points["thigh_r"], 8)
        heading = np.unwrap(np.arctan2(-across[:, 2], across[:, 0]))
        c, s = np.cos(heading), np.sin(heading)

        def local(v):
            return np.stack([v[:, 0] * c - v[:, 2] * s, v[:, 1], v[:, 0] * s + v[:, 2] * c], 1)

        speed = local(np.gradient(smooth(self.hips, 6), axis=0))[:, [0, 2]]
        marks = np.concatenate([local(p - self.hips * [1, 0, 1]) for p in self.points.values()], 1)
        shape = np.concatenate([marks, np.gradient(marks, axis=0) * 4], 1)
        stride = marks[:, [0, 2]] - marks[:, [3, 5]]
        wanted = np.array(WAYS[way], float)
        quick = np.percentile(speed[cut[0] // 2:cut[1] // 2] @ wanted, 90)
        best = None
        first, last = cut[0] // 2, cut[1] // 2
        for length in range(*lengths):
            a = np.arange(first, last - length)
            total = np.cumsum(np.pad(speed, ((1, 0), (0, 0))), 0)
            mean = (total[a + length] - total[a]) / length
            pace = np.linalg.norm(mean, axis=1)
            off = 1 - mean @ wanted / np.maximum(pace, 1e-6)
            drift = np.abs(heading[a + length] - heading[a])
            gap = np.linalg.norm(shape[a + length] - shape[a], axis=1)
            windows = np.lib.stride_tricks.sliding_window_view(stride[first:last], length + 1, axis=0)[:len(a)]
            reach = np.ptp(np.einsum("fcn,c->fn", windows, wanted), axis=1)
            score = gap + 2 * off + drift
            score = score + np.where((mean @ wanted < 0.7 * quick) | (reach < LEAST_REACH), 1e3, 0)
            at = int(np.argmin(score))
            if best is None or score[at] < best[0]:
                best = (score[at], a[at], length, gap[at], off[at], pace[at])
        _, start, length, gap, off, pace = best
        frames = np.arange(start, start + length + 1)
        facing = heading[start:start + length + 1].mean()
        back = np.array([0, np.sin(-facing / 2), 0, np.cos(-facing / 2)])
        spins = self.quat.times(back, self.spins[frames])
        hips = self.quat.rotate(back, self.hips[frames])
        path = np.linspace(0, 1, length + 1)[:, None] * (hips[-1] - hips[0])
        hips = hips - path * [1, 0, 1]
        hips = hips - hips.mean(0) * [1, 0, 1]
        ease = np.linspace(0, 1, length + 1)
        hips += (hips[0] - hips[-1]) * (ease - 0.5)[:, None]
        spins = self.closed(spins, ease)
        info = dict(way=way, start=int(start), frames=int(length), gap=round(float(gap), 1), off=round(float(off), 3), pace=round(float(pace), 2))
        return spins, hips, info

    def closed(self, spins, ease):
        times, inverse, blend = self.quat.times, self.quat.inverse, self.quat.blend
        still = np.array([0.0, 0, 0, 1])
        join = times(spins[0], inverse(spins[-1]))
        before = blend(still, inverse(join), np.maximum(0.5 - ease, 0)[:, None, None])
        after = blend(still, join, np.maximum(ease - 0.5, 0)[:, None, None])
        return times(before, times(after, spins))
