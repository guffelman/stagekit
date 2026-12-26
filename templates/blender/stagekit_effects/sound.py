import numpy as np
from scipy import signal
from scipy.io import wavfile

RATE = 44100


def trimmed(sound):
    level = np.abs(sound).max(1)
    return sound[max(0, np.argmax(level > level.max() * 0.6) - 40):]


def pitched(sound, ratio, end=None):
    ratios = np.geomspace(ratio, end or ratio, int(len(sound) / min(ratio, end or ratio)))
    at = np.cumsum(ratios)
    at = at[at < len(sound) - 1]
    return np.stack([np.interp(at, np.arange(len(sound)), side) for side in sound.T], 1)


def shaped(sound, seconds, attack=0.001, curve=3.0):
    count = int(seconds * RATE)
    sound = np.pad(sound, ((0, max(0, count - len(sound))), (0, 0)))[:count]
    t = np.arange(count) / count
    return sound * (np.minimum(1, t * seconds / attack) * np.exp(-curve * t) * (1 - t) ** 0.5)[:, None]



def passed(sound, kind, hertz):
    return signal.sosfilt(signal.butter(3, hertz, kind, fs=RATE, output="sos"), sound, axis=0)


def full(sound):
    return sound / np.abs(sound).max()


def driven(sound, amount):
    return np.tanh(full(sound) * amount) / np.tanh(amount)



def mixed(*layers):
    count = max(int(at * RATE) + len(sound) for at, _, sound in layers)
    out = np.zeros((count, 2))
    for at, gain, sound in layers:
        start = int(at * RATE)
        out[start:start + len(sound)] += gain * full(sound)
    return out


def tuned(sound, notes, ring=28):
    out = np.zeros_like(sound)
    for at, note in enumerate(notes):
        for overtone, gain in ((1, 1.0), (2.01, 0.55), (3.02, 0.30), (5.05, 0.16)):
            top, under = signal.iirpeak(note * overtone, ring, fs=RATE)
            out += full(signal.lfilter(top, under, sound, axis=0)) * gain / (1 + 0.25 * at)
    return out


def flanged(sound, sweep, wet=0.8):
    count = np.arange(len(sound))
    late = np.geomspace(*sweep, len(sound)) * RATE / 1000
    return sound + wet * np.stack([np.interp(count - late, count, side) for side in sound.T], 1)


def broken(sound, fast, slow, open_for=0.55):
    beat = np.cumsum(np.geomspace(fast, slow, len(sound))) / RATE
    gate = np.convolve((beat % 1 < open_for).astype(float), np.ones(60) / 60, "same")
    steps = 1 + 0.5 * ((np.floor(beat) * 7) % 5) / 5
    return sound * (gate * steps)[:, None]


def energy(sound, seconds, start, end, notes, attack=0.012, curve=2.6):
    body = np.resize(sound, (int(4 * RATE), 2))
    bent = driven(pitched(body, start, end)[:int(seconds * RATE)], 3)
    voice = full(tuned(bent, notes)) + 0.45 * full(bent)
    return shaped(flanged(voice, (0.6, 7.5)), seconds, attack=attack, curve=curve)


def finished(path, sound, drive):
    sound = passed(driven(sound, drive), "highpass", 32)
    sound = full(sound) * 0.94
    fade = min(len(sound), int(0.03 * RATE))
    sound[-fade:] *= np.linspace(1, 0, fade)[:, None]
    wavfile.write(path, RATE, (sound * 32767).astype(np.int16))
    print(path.stem, f"{len(sound) / RATE:.2f}s")
