#!/usr/bin/env python3
"""C64 DigiGoat - build the Chris Huelsbeck part of the sample library.

The samples were ripped from the original C64 SID files of Chris Huelsbeck
and are included with his kind permission. Input:
  samples/Chris_Huelsbeck/<Song>/NN_Name_START-END_RATEHz.wav
       (8 bit unsigned mono WAV at the original C64 playback rate)
Output:
  res/digilib2.bin   library part with folders (format DGL2)

DGL2: "DGL2", count (16 bit LE), then per sample:
  folder[48] (e.g. "Chris Huelsbeck/Bad Cat"), name[24], rate (16 bit),
  base note, loop flag, loop start (32 bit), length (32 bit), data
  (8 bit signed at the C64 rate)

usage: tools/mkhuelsbeck.py [repo root]
"""

import math
import os
import re
import struct
import sys
import wave

TOP = "Chris Huelsbeck"
SRC = "Chris_Huelsbeck"

# order in the library and short names for the sample slot names
SONGS = [
    ("Bad_Cat", "Bad Cat", "BadCat"),
    ("Great_Giana_Sisters", "Great Giana Sisters", "Giana"),
    ("To_be_on_Top", "To be on Top", "OnTop"),
    ("Down_at_the_Trolls", "Down at the Trolls", "Trolls"),
    ("Quadrophenia", "Quadrophenia", "Quadro"),
]

PAT = re.compile(r"^(\d+)_(.+)_([0-9A-F]{4})-([0-9A-F]{4})_(\d+)Hz\.wav$")


def pitch_note(data, rate):
    """Base note (0 = C-0) of a tonal sample by autocorrelation, or 48."""
    x = [v - sum(data) / len(data) for v in data]
    n = len(x)
    best, lag = 0.0, 0
    lo = max(2, int(rate / 1000))      # up to 1 kHz
    hi = min(n // 3, int(rate / 30))   # down to 30 Hz
    e0 = sum(v * v for v in x) or 1.0
    for l in range(lo, hi):
        s = sum(x[i] * x[i + l] for i in range(n - l)) / e0
        if s > best:
            best, lag = s, l
    if lag == 0 or best < 0.3:
        return 48
    f0 = rate / lag
    note = int(round(12 * math.log2(f0 / 16.3516)))
    return max(0, min(95, note))


def main():
    root = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..")
    base = os.path.join(root, "samples", SRC)
    entries = []
    for sdir, folder, short in SONGS:
        d = os.path.join(base, sdir)
        for fn in sorted(os.listdir(d)):
            m = PAT.match(fn)
            if not m:
                continue
            label = m.group(2).replace("_", " ")
            rate = int(m.group(5))
            with wave.open(os.path.join(d, fn)) as w:
                assert w.getnchannels() == 1 and w.getsampwidth() == 1
                raw = w.readframes(w.getnframes())
            data = bytes((b - 128) & 0xFF for b in raw)
            tonal = any(k in label.lower() for k in ("tonal", "sinus"))
            note = pitch_note([b - 128 for b in raw], rate) if tonal else 48
            name = ("%s %s" % (short, label))[:23]
            entries.append((TOP + "/" + folder, name, rate, note, data))
            print("%-32s %-24s %5d Hz note %2d %5d samples" % (TOP + "/" + folder, name, rate, note, len(data)))
    lib = bytearray(b"DGL2")
    lib += struct.pack("<H", len(entries))
    for folder, name, rate, note, data in entries:
        lib += folder.encode("ascii")[:47].ljust(48, b"\0")
        lib += name.encode("ascii")[:23].ljust(24, b"\0")
        lib += struct.pack("<HBBII", rate, note, 0, 0, len(data)) + data
    with open(os.path.join(root, "res", "digilib2.bin"), "wb") as f:
        f.write(lib)
    print("%d samples, %d bytes" % (len(entries), len(lib)))


if __name__ == "__main__":
    main()
