"""Cut and crossfade the 48 kHz stereo game audio recorded with the pictures."""

import wave

import numpy as np

rate = 48000
block = rate // 24


def read_wav(path):
    with wave.open(str(path), "rb") as f:
        if (f.getframerate(), f.getnchannels(), f.getsampwidth()) != (rate, 2, 2):
            raise ValueError(f"Bad audio format in {path}")
        return (
            np.frombuffer(f.readframes(f.getnframes()), "<i2")
            .reshape(-1, 2)
            .astype("float32")
            / 32768
        )


def db(g):
    return np.power(10, g / 20.0)


def ramp(u):
    return 0.5 - 0.5 * np.cos(np.pi * np.clip(u, 0, 1))


def mix(folder, shots, starts, full):
    # Direct, time-locked stereo from the same take as each shot.
    raw = {s: read_wav(folder / s / "take.wav") for s in {cut.take for cut in shots}}
    tot = sum(cut.frames for cut in shots)
    gains = {
        "intro": 4,
        "trim": 4,
        "stem": 2,
        "heel": 0,
        "orbit": 6.2,
        "pump": 4.4,
        "eyes": 3.3,
        "lean": 3.3,
        "reef": 6.3,
        "fly": 5.2,
        "aux": 5.5,
        "fill": 10.4,
        "air": 9,
        "wind": 5.5,
        "tack": 9,
        "reach": 9,
        "exit": 15,
        "taxi": -3,
        "step": -3,
        "floats": -3,
        "rotate": -3,
        "climb": -3,
        "end": 1,
    }
    bus = np.zeros((tot * block, 2))
    at = 0
    # Half-widths of the overlap, in seconds.
    dips = [
        0,
        0.138,
        0.061,
        0.084,
        0.085,
        0.131,
        0.088,
        0.087,
        0.11,
        0.094,
        0.322,
        0.107,
        0.116,
        0.113,
        0.09,
        0.11,
        0.118,
        0.181,
        0,
        0,
        0,
        0,
        0.175,
        0,
    ]
    for j, cut in enumerate(shots):
        src, k, n = cut.take, cut.shot, cut.frames
        start = starts[k] * block
        m = int(dips[full.index(cut)] * rate) if j else 0
        h = int(dips[full.index(cut) + 1] * rate) if j + 1 < len(shots) else 0
        t = np.arange(-m, n * block + h) / rate
        y = raw[src][start - m : start + n * block + h]
        if len(y) != len(t):
            raise ValueError(f"Missing audio handles for {k}")
        v = np.full_like(t, float(gains[k]))
        if k == "intro":
            v += 1.2 * ramp((t - 0.8) / 1.3) - 3.5 * ramp((t - 3.1) / 0.65)
        if k == "trim":
            v -= 1.4 * ramp((t - 2.9) / 4.8)
        if k == "orbit":
            v += 1.5 * ramp((t - 2) / 2)
        if k == "reef":
            v += 2 * ramp(t / 2.5)
        if k == "fly":
            v -= 2.2 * ramp((t - 1.6) / 1.0)
        if k == "fill":
            v += 3 * ramp((t - 1.95) / 1.22)
        if k == "air":
            v += 9 * (1 - ramp((t - 0.22) / 1.37))
        if k == "reach":
            v += 6 * ramp((t - 2.08) / 1.45)
        if k == "end":
            v += 4 * ramp((t - 0.64) / 4.11)
        g = db(v)
        if m:
            g[: m * 2] *= np.sin(np.arange(m * 2) * np.pi / (4 * m))
        if h:
            g[-h * 2 :] *= np.cos(np.arange(h * 2) * np.pi / (4 * h))
        bus[at - m : at + n * block + h] += y * g[:, None]
        at += n * block
    t = np.arange(at) / rate
    bus *= (ramp(t / 0.62) * ramp((at / rate - t - 0.04) / 1.68))[:, None]
    gain = min(0.82 / max(abs(bus).max(), 1e-8), db(4.1))
    bus *= gain
    if not 0 < abs(bus).max() < 0.99:
        raise ValueError("Invalid game mix level")
    with wave.open(str(folder / "game.wav"), "wb") as out:
        out.setparams((2, 2, rate, 0, "NONE", "NONE"))
        out.writeframes(np.rint(bus * 32767).astype("<i2").tobytes())
