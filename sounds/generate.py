"""Makes the five sounds of the Metronome group, synthesized from scratch (no recordings):
Knock (000), Woodblock (001), Marimba (002), Beep (003) and Ping (004).

Each sound is built from a few decaying waves (the "modes" of a struck object) and a burst of
filtered noise for the attack. All are tuned to C4 (261.63 Hz), like the sounds of the app: their
lowest peak within 3 dB of the strongest falls on C4. They start at sample 0, with no silence in
front, and end at zero.

Usage:  python3 generate.py          (plain Python, no libraries; needs ffmpeg with libvorbis)

Writes to metronome/ and replaces its five files.
"""

import math
import os
import random
import struct
import subprocess
import sys
import tempfile
import wave

SR = 44100
C4 = 261.63
PEAK_DB = -6.0
OUT_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "metronome")


# ---------------------------------------------------------------- building blocks

def n_samples(seconds):
    return int(round(seconds * SR))


def modes(partials, seconds, glide=0.0, glide_tau=0.01):
    """Sum of decaying sines: (ratio to C4, amplitude, decay time in s).

    glide raises the frequency at the start and lets it fall to its value in glide_tau seconds,
    like a dry knock that tightens and releases.
    """
    n = n_samples(seconds)
    out = [0.0] * n
    for ratio, amp, tau in partials:
        phase = 0.0
        for i in range(n):
            t = i / SR
            f = C4 * ratio * (1.0 + glide * math.exp(-t / glide_tau))
            out[i] += amp * math.exp(-t / tau) * math.sin(phase)
            phase += 2.0 * math.pi * f / SR
    return out


def tones(partials, seconds):
    """Sines that do not decay: (ratio to C4, amplitude)."""
    n = n_samples(seconds)
    return [sum(a * math.sin(2.0 * math.pi * C4 * r * i / SR) for r, a in partials)
            for i in range(n)]


def bandpass(x, freq, q):
    """Band-pass filter (RBJ, 0 dB gain at the centre)."""
    w = 2.0 * math.pi * freq / SR
    alpha = math.sin(w) / (2.0 * q)
    b0, b1, b2 = alpha, 0.0, -alpha
    a0, a1, a2 = 1.0 + alpha, -2.0 * math.cos(w), 1.0 - alpha
    b0, b1, b2, a1, a2 = b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0
    y = [0.0] * len(x)
    x1 = x2 = y1 = y2 = 0.0
    for i, xi in enumerate(x):
        yi = b0 * xi + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2
        x2, x1, y2, y1 = x1, xi, y1, yi
        y[i] = yi
    return y


def strike(seconds, freq, q, tau, amp, seed):
    """Burst of filtered noise that decays in tau seconds."""
    rnd = random.Random(seed)
    n = n_samples(seconds)
    noise = [rnd.uniform(-1.0, 1.0) * math.exp(-(i / SR) / tau) for i in range(n)]
    return [amp * v for v in bandpass(noise, freq, q)]


def mix(*layers):
    n = max(len(l) for l in layers)
    return [sum(l[i] for l in layers if i < len(l)) for i in range(n)]


def envelope(x, attack, fade):
    """Cosine rise of attack seconds at the start and fall of fade seconds at the end."""
    n = len(x)
    a, f = n_samples(attack), n_samples(fade)
    y = list(x)
    for i in range(min(a, n)):
        y[i] *= 0.5 - 0.5 * math.cos(math.pi * i / a)
    for i in range(min(f, n)):
        y[n - 1 - i] *= 0.5 - 0.5 * math.cos(math.pi * i / f)
    return y


def normalize(x, peak_db):
    peak = max(abs(v) for v in x)
    g = 10.0 ** (peak_db / 20.0) / peak
    return [v * g for v in x]


# ---------------------------------------------------------------- the five sounds

def woodblock():
    """Hollow woodblock: a "tock" with body and a clear attack."""
    d = 0.30
    body = modes([(1.00, 1.00, 0.075),
                  (2.48, 0.30, 0.040),
                  (3.97, 0.16, 0.022),
                  (6.25, 0.07, 0.012)], d)
    hit = strike(d, 2500.0, 1.2, 0.0025, 0.9, seed=4)
    return envelope(mix(body, hit), attack=0.0003, fade=0.03)


def marimba():
    """Marimba bars: round tone, soft mallet, long tail."""
    d = 0.80
    body = modes([(1.00, 1.00, 0.35),
                  (3.93, 0.22, 0.10),
                  (9.38, 0.05, 0.03)], d)
    hit = strike(d, 600.0, 0.7, 0.004, 0.25, seed=5)
    return envelope(mix(body, hit), attack=0.0015, fade=0.15)


def beep():
    """Electronic beep, like that of digital metronomes."""
    d = 0.065
    tone = tones([(1.0, 1.00), (3.0, 0.18), (5.0, 0.06)], d)
    return envelope(tone, attack=0.002, fade=0.020)


def ping():
    """Struck metal bar: bright, with non-integer overtones."""
    d = 0.90
    body = modes([(1.000, 1.00, 0.50),
                  (2.756, 0.45, 0.30),
                  (5.404, 0.25, 0.15),
                  (8.933, 0.12, 0.08)], d)
    hit = strike(d, 6000.0, 0.8, 0.0015, 0.35, seed=7)
    return envelope(mix(body, hit), attack=0.0003, fade=0.20)


def knock():
    """Knuckle on wood: muted, short and soft, for the subdivisions."""
    d = 0.18
    body = modes([(1.00, 1.00, 0.035),
                  (1.58, 0.45, 0.025),
                  (2.35, 0.25, 0.015)], d, glide=0.06, glide_tau=0.008)
    hit = strike(d, 900.0, 0.7, 0.006, 0.6, seed=8)
    return envelope(mix(body, hit), attack=0.0005, fade=0.03)


SOUNDS = [
    ("000_Knock", knock),
    ("001_Woodblock", woodblock),
    ("002_Marimba", marimba),
    ("003_Beep", beep),
    ("004_Ping", ping),
]


# ---------------------------------------------------------------- writing

def write_wav24(path, x):
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(3)
        w.setframerate(SR)
        frames = bytearray()
        for v in x:
            s = max(-8388608, min(8388607, int(round(v * 8388607.0))))
            frames += struct.pack("<i", s)[:3]
        w.writeframes(bytes(frames))


def main():
    for name, make in SOUNDS:
        x = normalize(make(), PEAK_DB)
        out = os.path.join(OUT_DIR, name + ".ogg")
        with tempfile.TemporaryDirectory() as tmp:
            wav = os.path.join(tmp, name + ".wav")
            write_wav24(wav, x)
            subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", wav,
                            "-c:a", "libvorbis", "-q:a", "5", out], check=True)
        print(f"{name}.ogg  {len(x)} samples  {1000 * len(x) / SR:.0f} ms", file=sys.stderr)


if __name__ == "__main__":
    main()
