#!/usr/bin/env python3
"""C64 DigiGoat - synthesise the built-in digi samples.

All sounds are generated from scratch (no recordings), so they are free to
use. Output:
  samples/*.wav       16 bit, 22050 Hz originals (for your own tools)
  res/digilib.bin     the sample library of the program (8 bit signed at the
                      C64 playback rate, with base note and loop)

usage: tools/mksamples.py [repo root]
"""

import os
import struct
import sys

import numpy as np
from scipy import signal

SR = 22050
rng = np.random.default_rng(1987)


def t_axis(dur):
    return np.arange(int(SR * dur)) / SR


def env_exp(dur, decay, attack=0.002):
    t = t_axis(dur)
    e = np.exp(-t / decay)
    a = np.clip(t / attack, 0, 1) if attack > 0 else 1
    return e * a


def noise(dur):
    return rng.uniform(-1, 1, int(SR * dur))


def bandpass(x, lo, hi, order=2):
    sos = signal.butter(order, [lo, hi], btype="bandpass", fs=SR, output="sos")
    return signal.sosfilt(sos, x)


def lowpass(x, f, order=2):
    sos = signal.butter(order, f, btype="lowpass", fs=SR, output="sos")
    return signal.sosfilt(sos, x)


def highpass(x, f, order=2):
    sos = signal.butter(order, f, btype="highpass", fs=SR, output="sos")
    return signal.sosfilt(sos, x)


def sweep_sine(f0, f1, dur, curve=0.05):
    t = t_axis(dur)
    f = f1 + (f0 - f1) * np.exp(-t / curve)
    ph = 2 * np.pi * np.cumsum(f) / SR
    return np.sin(ph)


def saw(freq, dur, detune=0.0):
    t = t_axis(dur)
    return 2 * ((t * freq * (1 + detune)) % 1.0) - 1


def square(freq, dur, duty=0.5):
    t = t_axis(dur)
    return np.where((t * freq) % 1.0 < duty, 1.0, -1.0)


def soft(x, drive=1.5):
    return np.tanh(x * drive) / np.tanh(drive)


def norm(x, peak=0.97):
    m = np.max(np.abs(x))
    return x / m * peak if m > 0 else x


def fade_out(x, ms=15):
    n = min(len(x), int(SR * ms / 1000))
    x = x.copy()
    x[-n:] *= np.linspace(1, 0, n)
    return x


def formant_voice(f0, formants, dur, breath=0.05, vib=0.0):
    """Glottal pulse train through formant resonators."""
    t = t_axis(dur)
    f = f0 * (1 + vib * np.sin(2 * np.pi * 5.5 * t))
    ph = np.cumsum(f) / SR
    glott = (ph % 1.0)
    src = np.where(glott < 0.6, np.sin(np.pi * glott / 0.6) ** 2, 0.0)
    src = np.diff(src, prepend=0) * 20
    src += breath * rng.uniform(-1, 1, len(t))
    out = np.zeros_like(t)
    for fc, bw, gain in formants:
        r = np.exp(-np.pi * bw / SR)
        th = 2 * np.pi * fc / SR
        b = [1 - r]
        a = [1, -2 * r * np.cos(th), r * r]
        out += gain * signal.lfilter(b, a, src)
    return out


# ---------------------------------------------------------------------------
# The sounds: (file name, display name, C64 rate, base note, loop start s or None, signal)
# base note: GoatTracker note index (48 = C-4, 36 = C-3, 24 = C-2)
# ---------------------------------------------------------------------------

def kick_808():
    body = sweep_sine(160, 46, 0.42, 0.04) * env_exp(0.42, 0.16)
    click = lowpass(noise(0.42), 3000) * env_exp(0.42, 0.004)
    return fade_out(soft(body * 1.2 + click * 0.5, 1.8))


def kick_electro():
    body = sweep_sine(220, 55, 0.25, 0.025) * env_exp(0.25, 0.08)
    click = bandpass(noise(0.25), 1500, 5000) * env_exp(0.25, 0.006)
    return fade_out(soft(body * 1.4 + click * 0.7, 2.5))


def snare():
    tone = (np.sin(2 * np.pi * 185 * t_axis(0.28)) + 0.5 * np.sin(2 * np.pi * 330 * t_axis(0.28))) * env_exp(0.28, 0.05)
    nz = bandpass(noise(0.28), 1200, 5200) * env_exp(0.28, 0.09)
    return fade_out(soft(tone * 0.7 + nz * 1.1, 1.6))


def clap():
    d = 0.32
    n = bandpass(noise(d), 900, 3200, 3)
    t = t_axis(d)
    e = np.zeros_like(t)
    for off in (0.0, 0.011, 0.023):
        e += np.where(t >= off, np.exp(-(t - off) / 0.006), 0)
    e += np.where(t >= 0.03, 0.55 * np.exp(-(t - 0.03) / 0.09), 0)
    return fade_out(soft(n * e * 2.0, 1.4))


def hat_closed():
    d = 0.07
    metal = sum(square(f, d) for f in (2830, 3410, 3960, 4570, 5240, 6120))
    x = highpass(metal * 0.3 + noise(d), 2500, 4) * env_exp(d, 0.015, 0.0005)
    return fade_out(x, 5)


def hat_open():
    d = 0.32
    metal = sum(square(f, d) for f in (2830, 3410, 3960, 4570, 5240, 6120))
    x = highpass(metal * 0.3 + noise(d), 2500, 4) * env_exp(d, 0.11, 0.0005)
    return fade_out(x)


def tom():
    body = sweep_sine(150, 92, 0.34, 0.08) * env_exp(0.34, 0.13)
    nz = lowpass(noise(0.34), 2500) * env_exp(0.34, 0.01)
    return fade_out(soft(body + nz * 0.3, 1.5))


def rimshot():
    d = 0.06
    x = (np.sin(2 * np.pi * 1650 * t_axis(d)) + 0.6 * np.sin(2 * np.pi * 520 * t_axis(d))) * env_exp(d, 0.012, 0.0003)
    x += bandpass(noise(d), 2000, 6000) * env_exp(d, 0.004) * 0.6
    return fade_out(x, 5)


def cowbell():
    d = 0.3
    x = square(545, d, 0.5) + square(815, d, 0.5)
    x = bandpass(x, 450, 2500) * (0.6 * env_exp(d, 0.02) + 0.4 * env_exp(d, 0.14))
    return fade_out(x)


def crash():
    d = 0.75
    metal = sum(square(f, d, 0.5) * 0.15 for f in (2210, 3170, 4430, 5590, 6870))
    x = highpass(noise(d) + metal, 1800, 3) * env_exp(d, 0.3, 0.001)
    return fade_out(x, 60)


def orch_hit():
    d = 0.6
    notes = [65.41, 130.81, 164.81, 196.0, 261.63, 329.63, 392.0, 523.25]
    x = np.zeros(int(SR * d))
    for i, f in enumerate(notes):
        x += saw(f, d, 0.003 * (i % 3 - 1)) * (1.0 if f < 300 else 0.6)
    x = lowpass(x, 3200, 2)
    x = x * (0.25 + 0.75 * env_exp(d, 0.16, 0.004))
    x += bandpass(noise(d), 400, 3000) * env_exp(d, 0.03) * 2.0
    x *= env_exp(d, 0.35, 0.002)
    return fade_out(soft(x * 0.35, 1.3), 40)


def bass_slap():
    # funky slap bass on C-2 (65.4 Hz): pluck + thumb click
    d = 0.5
    f = 65.41
    t = t_axis(d)
    x = sum(np.sin(2 * np.pi * f * k * t) / k ** 0.9 * np.exp(-t * (2 + k * 1.8)) for k in range(1, 12))
    x += bandpass(noise(d), 1500, 5000) * env_exp(d, 0.004) * 0.8
    return fade_out(soft(x * 1.2, 1.5))


def bass_synth():
    # loopable square/saw bass on C-2 (for long notes)
    d = 0.5
    x = saw(65.41, d) * 0.6 + square(65.41, d, 0.35) * 0.4
    x = lowpass(x, 900, 2)
    return x


def guitar_chord():
    # Karplus-Strong E9-ish funk chord, base note E-3
    d = 0.45
    n = int(SR * d)
    out = np.zeros(n)
    for f in (164.81, 207.65, 293.66, 369.99, 493.88):
        p = int(SR / f)
        buf = rng.uniform(-1, 1, p)
        y = np.zeros(n)
        for i in range(n):
            y[i] = buf[i % p]
            buf[i % p] = 0.5 * (buf[i % p] + buf[(i + 1) % p]) * 0.996
        out += y
    out *= env_exp(d, 0.12, 0.001)
    return fade_out(highpass(out, 120))


def guitar_chk():
    d = 0.09
    x = bandpass(noise(d), 700, 3500, 3) * env_exp(d, 0.018, 0.001)
    x += 0.3 * np.sin(2 * np.pi * 330 * t_axis(d)) * env_exp(d, 0.01)
    return fade_out(x, 5)


def voice_hey():
    d = 0.42
    t = t_axis(d)
    f0 = 210 * (1 + 0.15 * np.exp(-t / 0.08)) * (1 - 0.12 * t)
    v = np.zeros_like(t)
    # pitch contour: render in blocks
    blk = 256
    for i in range(0, len(t), blk):
        seg = formant_voice(float(np.mean(f0[i:i + blk])), [(560, 90, 1.0), (1800, 110, 0.6), (2500, 160, 0.35)], blk / SR, 0.04)
        v[i:i + len(seg)] = seg[: len(v) - i]
    h = bandpass(noise(d), 800, 4000) * np.exp(-t / 0.03) * 0.8
    amp = np.clip((t - 0.025) / 0.02, 0, 1) * np.exp(-np.maximum(t - 0.18, 0) / 0.09)
    return fade_out(norm(v) * amp + h, 30)


def voice_ahh():
    # loopable choir "ahh" on C-4 (261.6 Hz)
    d = 0.6
    v = formant_voice(261.63, [(750, 90, 1.0), (1150, 110, 0.7), (2600, 160, 0.3)], d, 0.06, 0.012)
    return v


def scratch():
    d = 0.32
    t = t_axis(d)
    src = formant_voice(180, [(650, 100, 1.0), (1500, 120, 0.6)], d, 0.2)
    rate = 1.0 + 0.9 * np.sin(2 * np.pi * 6.5 * t)
    pos = np.cumsum(np.abs(rate)) * 1.3
    pos = np.clip(pos, 0, len(src) - 1)
    x = np.interp(pos, np.arange(len(src)), src)
    x *= np.abs(np.sin(np.pi * t / d)) ** 0.5
    return fade_out(highpass(x, 200))


def brass_stab():
    d = 0.45
    x = saw(261.63, d) + saw(261.63, d, 0.004) + saw(329.63, d) * 0.7 + saw(392.0, d) * 0.7
    t = t_axis(d)
    cutoff_env = 600 + 2600 * np.exp(-t / 0.08)
    y = np.zeros_like(x)
    blk = 128
    zi = None
    for i in range(0, len(x), blk):
        sos = signal.butter(2, float(cutoff_env[i]), btype="lowpass", fs=SR, output="sos")
        if zi is None:
            zi = signal.sosfilt_zi(sos) * 0
        y[i:i + blk], zi = signal.sosfilt(sos, x[i:i + blk], zi=zi)
    y *= env_exp(d, 0.2, 0.01)
    return fade_out(y)


def zap():
    x = sweep_sine(2400, 120, 0.25, 0.05) * env_exp(0.25, 0.09)
    return fade_out(np.sign(x) * np.abs(x) ** 0.6)


SOUNDS = [
    # file, name, C64 rate, base note, loop start (seconds) or None, generator
    ("kick_808", "Kick 808", 7000, 48, None, kick_808),
    ("kick_electro", "Kick Electro", 7500, 48, None, kick_electro),
    ("snare", "Snare", 7500, 48, None, snare),
    ("clap", "Clap", 7500, 48, None, clap),
    ("hat_closed", "HiHat closed", 8000, 48, None, hat_closed),
    ("hat_open", "HiHat open", 8000, 48, None, hat_open),
    ("tom", "Tom", 7000, 48, None, tom),
    ("rimshot", "Rimshot", 8000, 48, None, rimshot),
    ("cowbell", "Cowbell", 7500, 48, None, cowbell),
    ("crash", "Crash", 7000, 48, None, crash),
    ("orch_hit", "Orchestra Hit C", 6000, 48, None, orch_hit),
    ("brass_stab", "Brass Stab C", 6000, 48, None, brass_stab),
    ("bass_slap", "Slap Bass C", 5500, 24, None, bass_slap),
    ("bass_synth", "Synth Bass C", 5500, 24, 0.0, bass_synth),
    ("guitar_chord", "Funk Chord E", 6000, 40, None, guitar_chord),
    ("guitar_chk", "Guitar Chk", 7500, 48, None, guitar_chk),
    ("voice_hey", "Voice Hey", 7000, 48, None, voice_hey),
    ("voice_ahh", "Choir Ahh C", 6000, 48, 0.0, voice_ahh),
    ("scratch", "Scratch", 7000, 48, None, scratch),
    ("zap", "Zap", 7500, 48, None, zap),
]


def resample(x, rate):
    n = int(len(x) * rate / SR)
    return signal.resample_poly(x, rate, SR)[:n]


def loop_ready(x, rate, loopstart):
    """Cut a loop at whole periods: find a zero crossing near the end."""
    y = x
    ls = int(loopstart * rate)
    # find last upward zero crossing, cut there so the loop is seamless
    idx = np.where((y[:-1] < 0) & (y[1:] >= 0))[0]
    first = idx[idx >= ls]
    if len(first) > 2:
        y = y[: first[-1] + 1]
        ls = int(first[0] + 1)
    return y, ls & ~1


def main():
    root = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..")
    sdir = os.path.join(root, "samples")
    os.makedirs(sdir, exist_ok=True)
    lib = bytearray()
    lib += b"DGL1"
    lib += bytes([len(SOUNDS)])
    for fname, name, rate, base, loop, gen in SOUNDS:
        x = norm(gen())
        pcm16 = (x * 32767).astype("<i2").tobytes()
        with open(os.path.join(sdir, fname + ".wav"), "wb") as f:
            f.write(b"RIFF" + struct.pack("<I", 36 + len(pcm16)) + b"WAVEfmt ")
            f.write(struct.pack("<IHHIIHH", 16, 1, 1, SR, SR * 2, 2, 16))
            f.write(b"data" + struct.pack("<I", len(pcm16)) + pcm16)
        y = norm(lowpass(x, rate * 0.45, 4))
        y = resample(y, rate)
        ls = 0
        if loop is not None:
            y, ls = loop_ready(y, rate, loop)
        y = norm(y)
        data = np.clip(np.round(y * 127), -128, 127).astype(np.int8).tobytes()
        nm = name.encode("ascii")[:23].ljust(24, b"\0")
        lib += nm + struct.pack("<HBBI I", rate, base, 1 if loop is not None else 0, ls, len(data)) + data
        print("%-16s %5d Hz %6d samples %5d bytes C64" % (name, rate, len(data), (len(data) + 1) // 2))
    with open(os.path.join(root, "res", "digilib.bin"), "wb") as f:
        f.write(lib)
    print("library: %d bytes" % len(lib))


if __name__ == "__main__":
    main()
