import re
import sys
from pathlib import Path

import numpy as np
from stagekit_effects.sound import RATE, broken, driven, energy, finished, flanged, mixed, passed, pitched, shaped, trimmed

GAP = 2.0
SOURCES, OUT = Path(sys.argv[1]), Path(sys.argv[2])
STAMP = re.compile(r" (\d\d):(\d\d):([\d.]+)\].*probe sound \d+ (0x\w+)")


def recorded(folder):
    raw = np.fromfile(folder / ".cache/sound.raw", dtype="<i2").reshape(-1, 2).astype(float) / 32768
    marks = [(int(h) * 3600 + int(m) * 60 + float(s), name)
             for h, m, s, name in STAMP.findall((folder / ".cache/sound.log").read_text(errors="replace"))]
    level = np.sqrt(np.convolve(raw.mean(1) ** 2, np.ones(441) / 441, "same"))
    starts = np.array([t - marks[0][0] for t, _ in marks])

    def fit(offset):
        at = ((starts + offset) * RATE).astype(int)
        return sum(min(level[i:i + RATE // 5].max(), 0.08) - 2 * level[i - 2000:i].mean() for i in at)

    best = max(np.arange(6, len(raw) / RATE - starts[-1] - GAP, 0.01), key=fit)
    return {name: raw[int((t + best) * RATE):int((t + best + GAP) * RATE)] for t, (_, name) in zip(starts, marks)}


game = {}
for folder in sorted(SOURCES.iterdir()):
    game.update(recorded(folder))
hit, stab, clash = (trimmed(game[name]) for name in ("0x40000", "0x40001", "0x200B2"))
slam, swing, dark = (trimmed(game[name]) for name in ("0x200B3", "0x20003", "0x60091"))
vanish, warp = trimmed(game["0x60028"]), trimmed(game["0x6009F"])

zant, arrive = trimmed(game["0x70404"]), trimmed(game["0x70453"])
gate, spirit, wail = trimmed(game["0x60114"]), trimmed(game["0x60115"]), trimmed(game["0x7043D"])
LOW, HIGH = (73.4, 110.0, 155.6, 220.0, 311.1), (293.7, 415.3, 622.3, 830.6)

snap = passed(shaped(stab, 0.07, curve=6), "highpass", 1100)
steel = shaped(pitched(clash, 0.80, 0.66), 0.22, curve=6)
sub = passed(driven(shaped(pitched(hit, 0.42, 0.20), 0.40, curve=3.5), 4), "lowpass", 160)


def cubes(seconds, fast, slow):
    return passed(shaped(broken(flanged(pitched(np.resize(vanish, (3 * RATE, 2)), 2.0, 0.9), (0.4, 4)), fast, slow), seconds, curve=2.8), "highpass", 1100)


finished(OUT / "hit.wav", mixed(
    (0, 0.75, snap), (0, 0.55, steel), (0.002, 0.65, sub),
    (0.006, 1.15, energy(zant, 0.62, 1.9, 0.8, LOW)),
    (0.018, 0.75, energy(spirit, 0.55, 1.5, 0.7, HIGH, curve=3.2)),
    (0.040, 0.55, cubes(0.55, 46, 16))), 1.5)
finished(OUT / "heavy.wav", mixed(
    (0, 0.85, snap), (0, 0.55, shaped(pitched(clash, 0.55, 0.44), 0.34, curve=5)), (0.002, 1.0, shaped(sub, 0.40, curve=1)),
    (0.006, 1.35, energy(zant, 0.95, 1.6, 0.45, LOW, curve=2.4)),
    (0.020, 0.85, energy(wail, 0.80, 1.2, 0.45, HIGH, curve=2.8)),
    (0.030, 0.60, broken(energy(gate, 0.85, 1.4, 0.6, LOW), 30, 9)),
    (0.060, 0.65, cubes(0.85, 52, 11))), 1.8)
finished(OUT / "swing.wav", mixed(
    (0, 0.70, shaped(pitched(swing, 1.05, 0.55), 0.32, attack=0.03, curve=2.5)),
    (0, 1.00, energy(arrive, 0.40, 0.9, 2.2, LOW, attack=0.05, curve=2.2)),
    (0.03, 0.45, broken(energy(spirit, 0.34, 1.0, 1.9, HIGH, attack=0.05), 28, 60))), 1.5)
finished(OUT / "gather.wav", mixed(
    (0, 1.0, energy(zant, 0.56, 0.5, 1.5, LOW, curve=1.5)[::-1]),
    (0, 0.6, broken(energy(gate, 0.56, 0.7, 1.9, HIGH, curve=1.5), 44, 12)[::-1]),
    (0.10, 0.4, cubes(0.45, 50, 16)[::-1]),
    (0.52, 0.45, shaped(pitched(clash, 1.25), 0.14, curve=6))), 1.4)
finished(OUT / "burst.wav", mixed(
    (0, 1.20, energy(zant, 1.70, 0.6, 1.5, LOW, attack=0.06, curve=1.9)),
    (0, 0.95, energy(spirit, 1.50, 0.7, 1.9, HIGH, attack=0.04, curve=2.0)),
    (0.02, 0.75, energy(wail, 1.50, 1.7, 0.6, HIGH, attack=0.05, curve=2.2)),
    (0.05, 0.65, broken(energy(gate, 1.50, 0.9, 1.6, LOW, attack=0.05, curve=1.8), 18, 46)),
    (0, 0.70, passed(energy(zant, 1.20, 0.5, 0.3, (55.0, 73.4), attack=0.08, curve=2.0), "lowpass", 180)),
    (0.10, 0.75, cubes(1.40, 20, 60))), 1.5)
