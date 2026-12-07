#!/usr/bin/env python3
"""C64 DigiGoat .dgg song writer (for tests and the demo song).

A .dgg file is:  "DGG1" flags multiplier adparam(16) extra(0)
                 GoatTracker GTS5 song body with 4 channels
                 "DIGI" block with the samples and the digi instrument flags
                 "GGX1" trailer (pattern length)
"""

import struct

NOTES = ["C-", "C#", "D-", "D#", "E-", "F-", "F#", "G-", "G#", "A-", "A#", "B-"]
REST, KEYOFF, KEYON = 0xBD, 0xBE, 0xBF
WTBL, PTBL, FTBL, STBL = 0, 1, 2, 3


def note(n):
    """'C-4' -> GoatTracker pattern byte; ints are note indexes (48 = C-4)."""
    if isinstance(n, int):
        return 0x60 + n
    if n in ("...", "", None):
        return REST
    if n in ("===", "---", "off"):
        return KEYOFF
    return 0x60 + NOTES.index(n[:2]) + 12 * int(n[2])


def notename(i):
    return NOTES[i % 12] + str(i // 12)


class Instrument:
    def __init__(self, name, ad=0, sr=0, wave=0, pulse=0, filt=0, speed=0, vibdelay=0, gatetimer=2, firstwave=0x09):
        self.name, self.ad, self.sr = name, ad, sr
        self.ptr = [wave, pulse, filt, speed]
        self.vibdelay, self.gatetimer, self.firstwave = vibdelay, gatetimer, firstwave


class Sample:
    def __init__(self, name, data, rate, basenote=48, loop=False, loopstart=0, volume=100):
        self.name, self.data, self.rate = name, bytes(data), rate
        self.basenote, self.loop, self.loopstart, self.volume = basenote, loop, loopstart, volume


def load_library(path):
    """res/digilib.bin -> {name: Sample}"""
    b = open(path, "rb").read()
    assert b[:4] == b"DGL1"
    n = b[4]
    pos = 5
    out = {}
    for _ in range(n):
        name = b[pos:pos + 24].split(b"\0")[0].decode()
        rate, base, loop, ls, ln = struct.unpack_from("<HBBII", b, pos + 24)
        pos += 24 + 12
        out[name] = Sample(name, b[pos:pos + ln], rate, base, bool(loop), ls)
        pos += ln
    return out


class Song:
    def __init__(self, name="", author="", released=""):
        self.name, self.author, self.released = name, author, released
        self.instruments = []           # index 0 = instrument 1
        self.tables = [[[], []] for _ in range(4)]   # left, right
        self.patterns = []              # list of row lists [(note, ins, cmd, param)]
        self.subtunes = []              # list of 4 orderlists: (entries, restart)
        self.samples = [None] * 32
        self.digiinstr = [0] * 64
        self.ntsc, self.sid8580, self.multiplier = 0, 1, 1
        self.adparam = 0x0F00
        self.digimode = 0
        self.pattlen = 64

    # tables -------------------------------------------------------------
    def table(self, t, entries):
        """Append a table program [(left, right), ...]; returns its 1-based position."""
        left, right = self.tables[t]
        pos = len(left) + 1
        for l, r in entries:
            left.append(l & 0xFF)
            right.append(r & 0xFF)
        return pos

    def instrument(self, ins):
        self.instruments.append(ins)
        return len(self.instruments)

    def sample(self, slot, smp):
        self.samples[slot] = smp

    def digi_instrument(self, slot, name=None, mute=0):
        """Instrument that plays sample <slot> on the digi track.
        mute: SID voices to silence while the sample plays (bit 0-2 = voice 1-3)."""
        w = None
        left, right = self.tables[WTBL]
        for i in range(len(left) - 1):
            if left[i] == 0x11 and right[i] == 0 and left[i + 1] == 0xFF and right[i + 1] == 0:
                w = i + 1
        if w is None:
            w = self.table(WTBL, [(0x11, 0), (0xFF, 0)])
        ins = Instrument(name or self.samples[slot].name[:15], ad=slot | ((mute & 7) << 5), sr=0, wave=w, gatetimer=0xC2, firstwave=0x09)
        n = self.instrument(ins)
        self.digiinstr[n] = 1
        return n

    def pattern(self, rows):
        """rows: list of (note, ins, cmd, param) or None (empty row)."""
        out = []
        for r in rows:
            if r is None:
                out.append((REST, 0, 0, 0))
            else:
                n, i, c, p = (list(r) + [0, 0, 0])[:4]
                out.append((note(n), i, c, p))
        self.patterns.append(out)
        return len(self.patterns) - 1

    def subtune(self, orders):
        """orders: 4 lists of pattern numbers / orderlist commands. Loop to the start."""
        self.subtunes.append([(list(o), 0) for o in orders])

    # writing --------------------------------------------------------------
    def body(self):
        b = bytearray()
        for s in (self.name, self.author, self.released):
            b += s.encode("latin1")[:31].ljust(32, b"\0")
        b.append(len(self.subtunes))
        for st in self.subtunes:
            for entries, restart in st:
                data = bytes(entries) + bytes([0xFF, restart])
                b.append(len(entries) + 1)
                b += data
        b.append(len(self.instruments))
        for ins in self.instruments:
            b += bytes([ins.ad, ins.sr] + ins.ptr + [ins.vibdelay, ins.gatetimer, ins.firstwave])
            b += ins.name.encode("latin1")[:15].ljust(16, b"\0")
        for t in range(4):
            left, right = self.tables[t]
            b.append(len(left))
            b += bytes(left) + bytes(right)
        b.append(len(self.patterns))
        for p in self.patterns:
            b.append(len(p) + 1)
            for r in p:
                b += bytes(r)
            b += bytes([0xFF, 0, 0, 0])
        return b

    def digiblock(self):
        b = bytearray(b"DIGI")
        used = [(i, s) for i, s in enumerate(self.samples) if s is not None]
        b += bytes([1, self.digimode, len(used)])
        for i, s in used:
            b.append(i)
            b += s.name.encode("latin1")[:23].ljust(24, b"\0")
            b += struct.pack("<IHBBBI", len(s.data), s.rate, s.basenote, s.volume, 1 if s.loop else 0, s.loopstart)
            b += s.data
        b += bytes(self.digiinstr)
        return b

    def save(self, path):
        b = bytearray(b"DGG1")
        b.append((1 if self.ntsc else 0) | (2 if self.sid8580 else 0))
        b.append(self.multiplier)
        b += struct.pack("<H", self.adparam)
        b.append(0)
        b += self.body()
        b += self.digiblock()
        b += bytes([ord("P"), self.pattlen]) + struct.pack("<H", 2) + b"GGX1"
        open(path, "wb").write(b)
