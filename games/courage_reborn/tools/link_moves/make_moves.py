import csv
import json
import struct
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.append(str(HERE))

from capture import Capture

RATE = 30
STEP_LENGTHS = (18, 48)
STRUCK = 1
CLOSING = 0.7
UPRIGHT = np.array([0.0, 1.0, 0.0])
FORWARD = np.array([0.0, 0.0, 1.0])
MOST_TWIST = 95
SHIELD_IN = 0.75
COIL, COILED = "Sword_Dash_RM", 20
WOUND_TWIST, TRAIL = 200, 32
BEND_FORWARD = np.array([0, 0, 0.08])
BLADE = np.array([0.03, 0.0, 1.0])
CIRCLE = 0.28
JOINTS = {
    "pelvis": (None, "hips"), "spine_01": ("pelvis", "spine.001"), "spine_02": ("spine_01", "spine.002"),
    "spine_03": ("spine_02", "spine.003"), "neck_01": ("spine_03", "neck"), "head": ("neck_01", "head"),
}
for side, letter in (("l", "L"), ("r", "R")):
    JOINTS |= {
        f"clavicle_{side}": ("spine_03", f"shoulder.{letter}"), f"upperarm_{side}": (f"clavicle_{side}", f"upper_arm.{letter}"),
        f"lowerarm_{side}": (f"upperarm_{side}", f"forearm.{letter}"), f"hand_{side}": (f"lowerarm_{side}", f"hand.{letter}"),
        f"thigh_{side}": ("pelvis", f"thigh.{letter}"), f"calf_{side}": (f"thigh_{side}", f"shin.{letter}"),
        f"foot_{side}": (f"calf_{side}", f"foot.{letter}"), f"ball_{side}": (f"foot_{side}", f"toe.{letter}"),
    }
NAMES = list(JOINTS)
PARENTS = [NAMES.index(p) if p else -1 for p, _ in JOINTS.values()]
SWAPPED = [NAMES.index(n[:-1] + {"l": "r", "r": "l"}[n[-1]] if n[-2:] in ("_l", "_r") else n) for n in NAMES]
LEGS = [i for i, n in enumerate(NAMES) if n.split("_")[0] in ("thigh", "calf", "foot", "ball")]
SHIELD_ARM = [NAMES.index(n) for n in ("clavicle_r", "upperarm_r", "lowerarm_r", "hand_r")]
SWORD_ARM = [NAMES.index(n) for n in ("clavicle_l", "upperarm_l", "lowerarm_l", "hand_l")]
PELVIS, WAIST, CHEST = (NAMES.index(n) for n in ("pelvis", "spine_01", "spine_03"))
UPPER = [i for i in range(len(NAMES)) if i not in LEGS and i != PELVIS]


def times(a, b):
    ax, ay, az, aw = np.moveaxis(np.asarray(a), -1, 0)
    bx, by, bz, bw = np.moveaxis(np.asarray(b), -1, 0)
    return np.stack([aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
                     aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz], -1)


def inverse(q):
    return np.asarray(q) * [-1, -1, -1, 1]


def rotate(q, v):
    v = np.asarray(v)
    return times(times(q, np.concatenate([v, np.zeros_like(v[..., :1])], -1)), inverse(q))[..., :3]


def blend(a, b, amount):
    a, b = np.broadcast_arrays(a, b)
    b = np.where(np.sum(a * b, -1, keepdims=True) < 0, -b, b)
    out = a + (b - a) * np.asarray(amount)
    return out / np.linalg.norm(out, axis=-1, keepdims=True)


def between(a, b):
    a, b = (v / np.linalg.norm(v, axis=-1, keepdims=True) for v in (a, b))
    out = np.concatenate([np.cross(a, b), 1 + np.sum(a * b, -1, keepdims=True)], -1)
    return out / np.linalg.norm(out, axis=-1, keepdims=True)


def average(q):
    mean = np.where(np.sum(q * q[0], -1, keepdims=True) < 0, -q, q).mean(0)
    return mean / np.linalg.norm(mean)


def turn(degrees):
    half = np.radians(degrees) / 2
    return np.array([0, np.sin(half), 0, np.cos(half)])


def about(axis, degrees):
    half = np.radians(degrees) / 2
    return np.concatenate([np.outer(np.sin(half), axis), np.cos(half)[:, None]], 1)


class Pack:
    def __init__(self, path, name_of):
        data = path.read_bytes()
        length = struct.unpack_from("<I", data, 12)[0]
        self.root = json.loads(data[20:20 + length])
        self.data = data[28 + length:]
        self.nodes = self.root["nodes"]
        self.parents = {c: i for i, n in enumerate(self.nodes) for c in n.get("children", [])}
        names = {n.get("name", "").lower(): i for i, n in enumerate(self.nodes)}
        self.joints = [names[name_of(name, old).lower()] for name, (_, old) in JOINTS.items()]
        self.clips = {a["name"]: a for a in self.root["animations"]}
        rest = self.world(lambda i, path, usual: np.array(self.nodes[i].get(path, usual)))
        self.rest_turns, self.rest_places = rest[0], rest[1]

    def numbers(self, index):
        accessor = self.root["accessors"][index]
        view = self.root["bufferViews"][accessor["bufferView"]]
        width = {"SCALAR": 1, "VEC3": 3, "VEC4": 4}[accessor["type"]]
        start = view.get("byteOffset", 0) + accessor.get("byteOffset", 0)
        return np.frombuffer(self.data, "<f4", accessor["count"] * width, start).reshape(-1, width)

    def world(self, value):
        turns, places = {}, {}

        def visit(i):
            if i in turns:
                return
            place, own = value(i, "translation", [0, 0, 0]), value(i, "rotation", [0, 0, 0, 1])
            if i in self.parents:
                parent = self.parents[i]
                visit(parent)
                place = places[parent] + rotate(turns[parent], place)
                own = times(turns[parent], own)
            turns[i], places[i] = own, place

        for i in self.joints:
            visit(i)
        return [turns[i] for i in self.joints], [places[i] for i in self.joints]

    def frames(self, name):
        clip = self.clips[name]
        tracks = {}
        for channel in clip["channels"]:
            sampler = clip["samplers"][channel["sampler"]]
            tracks[channel["target"]["node"], channel["target"]["path"]] = (
                self.numbers(sampler["input"])[:, 0], self.numbers(sampler["output"]))
        seconds = max(at[-1] for at, _ in tracks.values())
        clock = np.arange(round(seconds * RATE) + 1) / RATE

        def value(i, path, usual):
            if (i, path) not in tracks:
                return np.broadcast_to(self.nodes[i].get(path, usual), (len(clock), len(usual)))
            at, keys = tracks[i, path]
            after = np.clip(np.searchsorted(at, clock), 1, max(len(at) - 1, 1)) if len(at) > 1 else np.zeros(len(clock), int)
            if len(at) == 1:
                return np.repeat(keys, len(clock), 0)
            share = np.clip((clock - at[after - 1]) / (at[after] - at[after - 1]), 0, 1)[:, None]
            if path == "rotation":
                return blend(keys[after - 1], keys[after], share)
            return keys[after - 1] + (keys[after] - keys[after - 1]) * share

        turns, places = self.world(value)
        spins = np.stack([times(t, inverse(rest)) for t, rest in zip(turns, self.rest_turns)], 1)
        return Motion(spins, np.array(places[PELVIS])).mirrored()


class Motion:
    def __init__(self, spins, hips):
        self.spins, self.hips = spins, hips

    def __len__(self):
        return len(self.hips)

    def mirrored(self):
        return Motion(self.spins[:, SWAPPED] * [1, -1, -1, 1], self.hips * [-1, 1, 1])

    def at(self, frames, loops=False):
        last = len(self) - 1
        frames = np.asarray(frames, float) % last if loops else np.clip(frames, 0, last)
        low = np.minimum(frames.astype(int), last - 1)
        share = frames - low
        return Motion(blend(self.spins[low], self.spins[low + 1], share[:, None, None]),
                      self.hips[low] + (self.hips[low + 1] - self.hips[low]) * share[:, None])

    def then(self, other):
        shift = (self.hips[-1] - other.hips[0]) * [1, 0, 1]
        return Motion(np.concatenate([self.spins[:-1], other.spins]), np.concatenate([self.hips[:-1], other.hips + shift]))

    def followed(self, other):
        return Motion(np.concatenate([self.spins, other.spins]), np.concatenate([self.hips, other.hips]))

    def in_place(self):
        size = 4
        reach = np.arange(-3 * size, 3 * size + 1)
        weights = np.exp(-0.5 * (reach / size) ** 2)
        padded = np.pad(self.hips, ((len(reach) // 2,) * 2, (0, 0)), "edge")
        path = np.stack([np.convolve(padded[:, a], weights / weights.sum(), "valid") for a in range(3)], 1)
        return Motion(self.spins, self.hips - (path - path[0]) * [1, 0, 1])

    def places(self, rest):
        out = [None] * len(NAMES)
        for i, parent in enumerate(PARENTS):
            out[i] = self.hips if parent < 0 else out[parent] + rotate(self.spins[:, parent], rest[i] - rest[parent])
        return out


class Moves:
    def __init__(self, first, second, original, captures, singles):
        self.packs, self.original, self.singles = (first, second), original, singles
        self.rest = second.rest_places
        self.cache = {}
        self.captures = captures
        self.cuts = {r["STYLE_NAME"]: r for r in csv.DictReader((captures / "Frame_Cuts.csv").open())}

    def clip(self, name):
        if name not in self.cache:
            pack = next((p for p in self.packs if name in p.clips), None) or self.single(name)
            self.cache[name] = pack.frames(name if name in pack.clips else next(iter(pack.clips)))
        return self.cache[name]

    def single(self, name):
        return Pack(self.singles / f"{name}.glb", lambda new, _: new)

    def recorded(self, name, way, lengths):
        if (name, way) not in self.cache:
            style, kind = name.split("_")
            capture = Capture(self.captures / f"{name}.bvh", NAMES, self.rest, sys.modules[__name__])
            cut = tuple(int(self.cuts[style][f"{kind}_{end}"]) for end in ("START", "STOP"))
            spins, hips, found = capture.cycle(way, cut, lengths)
            print(name, found)
            self.cache[name, way] = Motion(spins, hips)
        return self.cache[name, way]

    def swing(self, spec):
        whole = self.clip(spec["clips"][0])
        for name in spec["clips"][1:]:
            whole = whole.then(self.clip(name))
        out = self.posed(whole, spec["poses"]) if "poses" in spec else self.timed(whole, spec["marks"])
        if spec.get("on_the_run"):
            out = self.waist_up(out)
        if "aloft" in spec:
            out = self.aloft(out, **spec["aloft"])
        if "sprint" in spec:
            out = self.sprinting(out, *spec["sprint"])
        if "wheel" in spec:
            wheel = self.wheel(**spec["wheel"])
            out = out.followed(wheel)
        if "after" in spec:
            out = out.followed(self.airborne(**spec["after"]))
        return out

    def timed(self, motion, marks):
        slot, source = zip(*marks)
        return motion.in_place().at(np.interp(np.arange(slot[-1] + 1), slot, source))

    def posed(self, motion, poses):
        slot, source = zip(*poses)
        keys = motion.in_place().at(np.array(source, float))
        clock = np.interp(np.arange(slot[-1] + 1), slot, np.arange(len(slot)))
        first = np.minimum(clock.astype(int), len(slot) - 2)
        share = clock - first
        return Motion(blend(keys.spins[first], keys.spins[first + 1], share[:, None, None]),
                      keys.hips[first] + (keys.hips[first + 1] - keys.hips[first]) * share[:, None])

    def airborne(self, clip, marks, height):
        out = self.timed(self.clip(clip), marks)
        return Motion(out.spins, np.tile([0.0, height, 0.0], (len(out), 1)))

    def aloft(self, motion, follow, kick, flip=None):
        drift = self.clip("NinjaJump_Idle_Loop").at(np.arange(len(motion)), True)
        still = np.array([0, 0, 0, 1])
        carry = times(motion.spins[:, PELVIS], inverse(drift.spins[:, PELVIS]))
        tucked = times(blend(still, carry, follow)[:, None], drift.spins[:, LEGS])
        spins = motion.spins.copy()
        spins[:, LEGS] = blend(tucked, motion.spins[:, LEGS], kick)
        if flip:
            share = np.clip((np.arange(len(motion)) - flip[0]) / (flip[1] - flip[0]), 0, 1)
            spins = times(about([1, 0, 0], 360 * share * share * (3 - 2 * share))[:, None], spins)
        return Motion(spins, drift.hips.copy())

    def waist_up(self, motion, most=MOST_TWIST):
        ahead = rotate(motion.spins[:, CHEST], FORWARD)
        twist = np.degrees(np.unwrap(np.arctan2(ahead[:, 0], ahead[:, 2])))
        spins = times(about(UPRIGHT, most * np.tanh(twist / most) - twist)[:, None], motion.spins)
        guard = self.stance(len(motion) - 1).spins
        carry = times(spins[:, CHEST], inverse(guard[:, CHEST]))
        spins[:, SHIELD_ARM] = blend(spins[:, SHIELD_ARM], times(carry[:, None], guard[:, SHIELD_ARM]), SHIELD_IN)
        spins[:, [PELVIS, *LEGS]] = [0, 0, 0, 1]
        return Motion(spins, np.repeat(motion.hips[:1], len(motion), 0))

    def coiled(self, motion):
        out = self.waist_up(motion, WOUND_TWIST)
        out.spins[:, SWORD_ARM] = times(turn(TRAIL), out.spins[:, SWORD_ARM])
        return out

    def sprinting(self, motion, plants, planted):
        frames = np.arange(len(motion))
        legs, run = self.clip("Sprint_Loop").at(frames, True), self.coiled(motion)
        run.spins[:, [PELVIS, *LEGS]] = legs.spins[:, [PELVIS, *LEGS]]
        share = np.clip((frames - plants) / (planted - plants), 0, 1)
        share = share * share * (3 - 2 * share)
        return Motion(blend(run.spins, motion.spins, share[:, None, None]), legs.hips + (motion.hips - legs.hips) * share[:, None])

    def stalk(self, spec):
        clock = np.linspace(0, 1, spec["frames"] + 1)
        drawn = self.clip(COIL).in_place().at(COILED + (spec.get("from", COILED) - COILED) * (1 - clock))
        coil = self.coiled(drawn)
        coil.hips = np.repeat(drawn.hips[-1:], len(clock), 0)
        steps = self.recorded(spec["capture"], spec["way"], STEP_LENGTHS)
        steps = steps.at(clock * (len(steps) - 1) * (not spec.get("still")), True)
        return self.guarded(steps, coil)

    def wheel(self, clip, turns, frames, tilt, height):
        whole = self.clip(clip)
        up = rotate(whole.spins[:, PELVIS], UPRIGHT)
        pitch = np.degrees(np.unwrap(np.arctan2(up[:, 2], up[:, 1])))
        pitch = pitch - pitch[0]
        end = int(np.argmax(pitch >= 360))
        clock = np.arange(turns * frames + 1) / frames
        angle = clock % 1 * 360
        out = whole.at(np.interp(angle, pitch[:end + 1], np.arange(end + 1)))
        opening = times(about([1, 0, 0], angle - 360)[:, None], whole.spins[:1])
        close = np.clip((clock % 1 - CLOSING) / (1 - CLOSING), 0, 1)
        out.spins = blend(out.spins, opening, (close * close * (3 - 2 * close))[:, None, None])
        lean = about([0, 0, 1], tilt * np.sin(np.pi * clock))
        return Motion(times(lean[:, None], out.spins), np.tile([0.0, height, 0.0], (len(clock), 1)))

    def whirl(self, frames):
        drift = self.clip("NinjaJump_Idle_Loop")
        out = drift.at(np.linspace(0, 1, frames + 1) * (len(drift) - 1), True)
        degrees = np.linspace(0, 360, frames + 1)
        around = np.radians(degrees)
        circling = np.stack([np.sin(around) * CIRCLE, np.ones(frames + 1), np.cos(around) * CIRCLE], 1)
        clavicle, upper, lower, hand = SWORD_ARM
        out.spins[:, upper] = between(self.rest[lower] - self.rest[upper], circling * [0.6, 1, 0.6])
        out.spins[:, lower] = between(self.rest[hand] - self.rest[lower], circling)
        raised = between(self.rest[hand] - self.rest[lower], UPRIGHT)
        blade = rotate(raised, BLADE)
        level = turn(-np.degrees(np.arctan2(blade[0], blade[2])))
        out.spins[:, hand] = times(about(UPRIGHT, degrees), times(level, raised))
        return out

    def stance(self, frames):
        clock = np.linspace(0, 1, frames + 1)
        ready, shield = self.clip("Sword_Idle"), self.clip("Idle_Shield_Loop")
        out = ready.at(clock * (len(ready) - 1), True)
        guard = shield.at(clock * (len(shield) - 1), True)
        carry = times(out.spins[:, CHEST], inverse(guard.spins[:, CHEST]))
        out.spins[:, SHIELD_ARM] = times(carry[:, None], guard.spins[:, SHIELD_ARM])
        return out

    def still(self, spec):
        frames = spec["frames"]
        if "clip" not in spec:
            return self.stance(frames)
        clip = self.clip(spec["clip"])
        return clip.at(np.linspace(0, 1, frames + 1) * (len(clip) - 1), True)

    def stride(self, spec, frames, shift):
        if "capture" in spec:
            steps = self.recorded(spec["capture"], spec["way"], STEP_LENGTHS)
            steps = steps.at((np.linspace(0, 1, frames + 1) + shift) * (len(steps) - 1), True)
            return self.guarded(steps, self.stance(frames))
        legs = self.clip(spec["legs"])
        clock = (np.linspace(0, 1, frames + 1) + shift) * (len(legs) - 1)
        out = legs.at(clock, True)
        held = self.stance(frames).spins
        held = times(times(out.spins[:, CHEST], inverse(held[:, CHEST]))[:, None], held)
        arms = SWORD_ARM + SHIELD_ARM
        out.spins[:, arms] = blend(out.spins[:, arms], held[:, arms], spec["armed"])
        if spec.get("trails"):
            out.spins[:, SWORD_ARM] = self.trailing(out.spins[:, CHEST])
        return out

    def trailing(self, chest):
        coil = self.coiled(self.clip(COIL).in_place().at(np.full(len(chest), COILED))).spins
        carry = times(chest, inverse(coil[:, CHEST]))
        return times(carry[:, None], coil[:, SWORD_ARM])

    def hop(self, spec):
        steps = self.recorded(spec["capture"], spec["way"], STEP_LENGTHS)
        places = steps.places(self.rest)
        apart = np.linalg.norm(places[NAMES.index("foot_l")] - places[NAMES.index("foot_r")], axis=1)
        clock = np.linspace(*spec["part"], spec["frames"] + 1)
        out = steps.at(apart.argmax() + clock * (len(steps) - 1), True)
        out = self.sunk(self.guarded(out, self.stance(spec["frames"])), spec["crouch"])
        out.hips = out.hips + np.outer(np.sin(np.pi * np.clip(clock / spec["lands"], 0, 1)) * spec["rise"], [0, 1, 0])
        return out

    def crouched(self, frames):
        clip = self.clip("Crouch_Idle_Loop")
        low = clip.at(np.linspace(0, 1, frames + 1) * (len(clip) - 1), True)
        low.spins[:, UPPER] = self.stance(frames).spins[:, UPPER]
        return low

    def recoil(self, spec):
        frames = spec["frames"]
        out = (self.crouched if spec.get("low") else self.stance)(frames)
        hit = self.clip("Hit_Chest")
        hit = hit.at(np.interp(np.arange(frames + 1), [0, 2, frames], [0, STRUCK, len(hit) - 1]))
        jolt = times(hit.spins, inverse(self.clip("Hit_Chest").spins[-1]))
        way = turn(spec["from"])
        jolt = times(times(way, jolt), inverse(way))
        still = np.array([0, 0, 0, 1])
        for part in UPPER:
            jolt[:, part] = blend(still, jolt[:, part if part not in SHIELD_ARM + SWORD_ARM else CHEST], spec["force"])
        calm = out.spins[:, UPPER]
        out.spins[:, UPPER] = times(jolt[:, UPPER], calm)
        arrive = np.minimum(np.arange(frames + 1) / 2, 1)[:, None, None]
        out.spins[:, UPPER] = blend(calm, out.spins[:, UPPER], arrive)
        push = np.interp(np.arange(frames + 1), [0, 2, frames], [0, 1, 0])
        knocked = rotate(way, np.array([0, 0, -spec["shove"]]))
        before = out.hips
        out.hips = before + push[:, None] * knocked
        return out

    def guarded(self, steps, guard):
        lean = steps.spins[:, CHEST]
        sway = blend([0, 0, 0, 1], times(lean, inverse(average(lean))), 0.6)
        steps.spins[:, UPPER] = times(sway[:, None], guard.spins[:, UPPER])
        steps.spins[:, WAIST] = blend(steps.spins[:, PELVIS], steps.spins[:, WAIST], 0.6)
        return self.sunk(steps, steps.hips[:, 1].mean() - guard.hips[:, 1].mean())

    def sunk(self, motion, depth):
        before = motion.places(self.rest)
        motion.hips = motion.hips - [0, depth, 0]
        after = motion.places(self.rest)
        for side in "lr":
            thigh, calf, foot = (NAMES.index(f"{n}_{side}") for n in ("thigh", "calf", "foot"))
            hip, goal = after[thigh], before[foot]
            upper, lower = (np.linalg.norm(before[b] - before[a], axis=1) for a, b in ((thigh, calf), (calf, foot)))
            gap = np.linalg.norm(goal - hip, axis=1)
            reach = np.clip(gap, np.abs(upper - lower) + 1e-3, upper + lower - 1e-3)
            line = (goal - hip) / gap[:, None]
            pole = after[calf] - hip + BEND_FORWARD
            pole = pole - np.sum(pole * line, 1, keepdims=True) * line
            pole = pole / np.linalg.norm(pole, axis=1, keepdims=True)
            along = (upper**2 - lower**2 + reach**2) / (2 * reach)
            knee = hip + line * along[:, None] + pole * np.sqrt(np.maximum(upper**2 - along**2, 0))[:, None]
            ankle = hip + line * reach[:, None]
            motion.spins[:, thigh] = times(between(before[calf] - before[thigh], knee - hip), motion.spins[:, thigh])
            motion.spins[:, calf] = times(between(before[foot] - before[calf], ankle - knee), motion.spins[:, calf])
        return motion

    def feet_match(self, motion, name):
        places = motion.places(self.rest)
        ours = places[NAMES.index("foot_l")] - places[NAMES.index("foot_r")]
        theirs = self.original[name]
        ours, theirs = ours - ours.mean(0), theirs - theirs.mean(0)
        return np.sum(ours * theirs) / (np.linalg.norm(ours) * np.linalg.norm(theirs) + 1e-9)

    def stepping(self, name, spec):
        like = spec.get("as", name)
        shifts = np.arange(0, 1, 1 / 48)
        frames = len(self.original[like]) - 1
        scores = [self.feet_match(self.stride(spec, frames, s), like) for s in shifts]
        print(f"{name}: steps match the original {max(scores):.2f}")
        return self.stride(spec, frames, shifts[int(np.argmax(scores))])


def original_feet(path):
    out = {}
    for line in path.read_text().splitlines():
        name, *numbers = line.split()
        points = np.array(numbers, float).reshape(-1, 2, 3)
        out[name] = points[:, 0] - points[:, 1]
    return out


def write(path, moves, rest):
    nodes = [{"name": n, "translation": [float(x) for x in (rest[i] - rest[PARENTS[i]] if PARENTS[i] >= 0 else rest[i])]}
             for i, n in enumerate(NAMES)]
    for i, parent in enumerate(PARENTS):
        if parent >= 0:
            nodes[parent].setdefault("children", []).append(i)
    data, views, accessors, animations = b"", [], [], []

    def add(values, kind):
        nonlocal data
        values = np.asarray(values, "<f4")
        views.append({"buffer": 0, "byteOffset": len(data), "byteLength": values.nbytes})
        accessor = {"bufferView": len(views) - 1, "componentType": 5126, "count": len(values), "type": kind}
        if kind == "SCALAR":
            accessor |= {"min": [float(values.min())], "max": [float(values.max())]}
        accessors.append(accessor)
        data += values.tobytes()
        return len(accessors) - 1

    for name, motion in moves.items():
        clock = add(np.arange(len(motion)) / RATE, "SCALAR")
        samplers, channels = [], []

        def track(node, path, values, kind):
            samplers.append({"input": clock, "output": add(values, kind), "interpolation": "LINEAR"})
            channels.append({"sampler": len(samplers) - 1, "target": {"node": node, "path": path}})

        track(0, "translation", motion.hips, "VEC3")
        for i, parent in enumerate(PARENTS):
            own = motion.spins[:, i]
            local = own if parent < 0 else times(inverse(motion.spins[:, parent]), own)
            for f in range(1, len(local)):
                if np.dot(local[f], local[f - 1]) < 0:
                    local[f] *= -1
            track(i, "rotation", local, "VEC4")
        animations.append({"name": name, "samplers": samplers, "channels": channels})
    root = {"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": nodes,
            "buffers": [{"byteLength": len(data)}], "bufferViews": views, "accessors": accessors, "animations": animations}
    text = json.dumps(root).encode()
    text += b" " * (-len(text) % 4)
    path.write_bytes(struct.pack("<4sII", b"glTF", 2, 28 + len(text) + len(data)) + struct.pack("<I4s", len(text), b"JSON")
                     + text + struct.pack("<I4s", len(data), b"BIN\0") + data)


def main(moves_file, sources, feet, out):
    spec, sources = json.loads(Path(moves_file).read_text()), Path(sources)
    moves = Moves(Pack(sources / "ual1.glb", lambda _, old: f"DEF-{old}"), Pack(sources / "ual2.glb", lambda new, _: new),
                  original_feet(Path(feet)), sources / "100style/bvh", sources / "mesh2motion")
    made = {n: moves.swing(s) for n, s in spec["swings"].items()}
    made |= {n: moves.whirl(f) for n, f in spec.get("whirls", {}).items()}
    made |= {n: moves.still(s) for n, s in spec["stances"].items()}
    made |= {n: moves.stalk(s) for n, s in spec["stalks"].items()}
    made |= {n: moves.hop(s) for n, s in spec["hops"].items()}
    made |= {n: moves.recoil(s) for n, s in spec["recoils"].items()}
    made |= {n: moves.crouched(f) for n, f in spec["crouches"].items()}
    made |= {n: moves.stance(f) for n, f in spec["lowers"].items()}
    made |= {n: moves.stepping(n, s) for n, s in spec["strides"].items()}
    write(Path(out), made, moves.rest)
    print(f"{len(made)} moves in {out}")


main(*sys.argv[sys.argv.index("--") + 1:])
