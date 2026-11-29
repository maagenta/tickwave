"""Genera los cinco sonidos sintetizados del grupo Metronome, desde cero (sin grabaciones):
Woodblock (000), Marimba (005), Beep (006), Ping (007) y Knock (008). Los demás son grabaciones.

Cada sonido se construye con unas pocas ondas que se apagan (los "modos" de un objeto golpeado)
y un golpe de ruido filtrado para el ataque. Todos están afinados en C4 (261,63 Hz), como los
sonidos de la app: su pico más grave a menos de 3 dB del más fuerte cae en C4. Empiezan en la
muestra 0, sin silencio delante, y acaban en cero.

Uso:  python3 generar.py             (solo Python, sin librerías; necesita ffmpeg con libvorbis)

Escribe en metronome/ y sustituye esos cinco archivos.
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


# ---------------------------------------------------------------- piezas

def n_samples(seconds):
    return int(round(seconds * SR))


def modes(partials, seconds, glide=0.0, glide_tau=0.01):
    """Suma de senos que se apagan: (relación con C4, amplitud, tiempo de caída en s).

    glide sube la frecuencia al principio y la deja caer a su valor en glide_tau segundos, como
    un golpe seco que se tensa y se suelta.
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
    """Senos que no se apagan: (relación con C4, amplitud)."""
    n = n_samples(seconds)
    return [sum(a * math.sin(2.0 * math.pi * C4 * r * i / SR) for r, a in partials)
            for i in range(n)]


def bandpass(x, freq, q):
    """Filtro paso banda (RBJ, ganancia 0 dB en el centro)."""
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
    """Golpe de ruido filtrado que se apaga en tau segundos."""
    rnd = random.Random(seed)
    n = n_samples(seconds)
    noise = [rnd.uniform(-1.0, 1.0) * math.exp(-(i / SR) / tau) for i in range(n)]
    return [amp * v for v in bandpass(noise, freq, q)]


def mix(*layers):
    n = max(len(l) for l in layers)
    return [sum(l[i] for l in layers if i < len(l)) for i in range(n)]


def envelope(x, attack, fade):
    """Subida en coseno de attack segundos al principio y bajada de fade segundos al final."""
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


# ---------------------------------------------------------------- los cinco sonidos

def woodblock():
    """Bloque de madera hueco: un "toc" con cuerpo y un ataque claro."""
    d = 0.30
    body = modes([(1.00, 1.00, 0.075),
                  (2.48, 0.30, 0.040),
                  (3.97, 0.16, 0.022),
                  (6.25, 0.07, 0.012)], d)
    hit = strike(d, 2500.0, 1.2, 0.0025, 0.9, seed=4)
    return envelope(mix(body, hit), attack=0.0003, fade=0.03)


def marimba():
    """Láminas de marimba: tono redondo, baqueta blanda, cola larga."""
    d = 0.80
    body = modes([(1.00, 1.00, 0.35),
                  (3.93, 0.22, 0.10),
                  (9.38, 0.05, 0.03)], d)
    hit = strike(d, 600.0, 0.7, 0.004, 0.25, seed=5)
    return envelope(mix(body, hit), attack=0.0015, fade=0.15)


def beep():
    """Pitido electrónico, como el de los metrónomos digitales."""
    d = 0.065
    tone = tones([(1.0, 1.00), (3.0, 0.18), (5.0, 0.06)], d)
    return envelope(tone, attack=0.002, fade=0.020)


def ping():
    """Barra de metal golpeada: brillante, con armónicos que no son enteros."""
    d = 0.90
    body = modes([(1.000, 1.00, 0.50),
                  (2.756, 0.45, 0.30),
                  (5.404, 0.25, 0.15),
                  (8.933, 0.12, 0.08)], d)
    hit = strike(d, 6000.0, 0.8, 0.0015, 0.35, seed=7)
    return envelope(mix(body, hit), attack=0.0003, fade=0.20)


def knock():
    """Nudillo sobre madera: apagado, corto y suave, para las subdivisiones."""
    d = 0.18
    body = modes([(1.00, 1.00, 0.035),
                  (1.58, 0.45, 0.025),
                  (2.35, 0.25, 0.015)], d, glide=0.06, glide_tau=0.008)
    hit = strike(d, 900.0, 0.7, 0.006, 0.6, seed=8)
    return envelope(mix(body, hit), attack=0.0005, fade=0.03)


SOUNDS = [
    ("000_Woodblock", woodblock),
    ("005_Marimba", marimba),
    ("006_Beep", beep),
    ("007_Ping", ping),
    ("008_Knock", knock),
]


# ---------------------------------------------------------------- escribir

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
        print(f"{name}.ogg  {len(x)} muestras  {1000 * len(x) / SR:.0f} ms", file=sys.stderr)


if __name__ == "__main__":
    main()
