#!/usr/bin/env python3
"""C64 DigiGoat demo song "Digi House Nation" (house, 125 BPM, A minor).

SID 1: offbeat octave bass (Am9 / Dm9 vamp, transposed in the orderlist)
SID 2: deep house chord stabs (wavetable chords), later a pulse lead
SID 3: arpeggio in the breakdown (voice 3 is the level of the digi
       samples in the 8580 boost mode, so it plays while the kick rests)
DIGI : four-on-the-floor kick, kick+clap on 2 and 4 (one mixed sample,
       the digi track plays one sample at a time), offbeat open hats,
       16th hats, choir pad in the breakdown, "Hey!", crash

usage: tools/mkdemo_house.py [out.dgg]
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dgg import Song, Instrument, Sample, load_library, WTBL, PTBL, FTBL, STBL  # noqa: E402

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
ROWS = 32


def rows(events, n=ROWS):
    out = [None] * n
    for r, e in events.items():
        out[r] = e
    return out


def s8(b):
    return [x - 256 if x > 127 else x for x in b]


def mix(a, b, gb=1.0, name="Mix"):
    """two library samples of the same rate into one (kick + clap)"""
    assert a.rate == b.rate
    da, db = s8(a.data), s8(b.data)
    n = max(len(da), len(db))
    out = []
    for i in range(n):
        v = (da[i] if i < len(da) else 0) * 0.75 + (db[i] if i < len(db) else 0) * 0.75 * gb
        v = max(-128, min(127, int(round(v))))
        out.append(v & 0xFF)
    peak = max(abs(x - 256 if x > 127 else x) for x in out) or 1
    out = [(max(-128, min(127, int((x - 256 if x > 127 else x) * 127 / peak)))) & 0xFF for x in out]
    return Sample(name, bytes(out), a.rate, a.basenote)


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "examples", "digi_house_nation.dgg")
    lib = load_library(os.path.join(ROOT, "res", "digilib.bin"))
    s = Song("Digi House Nation", "IT-Dummkopfen", "2026 C64 DigiGoat")
    s.sid8580 = 1
    s.pattlen = ROWS

    # ---- SID instruments ---------------------------------------------------
    w_bass = s.table(WTBL, [(0x41, 0x00), (0x41, 0x0C), (0x41, 0x00), (0xFF, 0x00)])
    p_bass = s.table(PTBL, [(0x84, 0x00), (0x40, 0x08), (0xFF, 0x00)])
    f_bass = s.table(FTBL, [(0x90, 0x81), (0x00, 0x60), (0x10, 0xFC), (0xFF, 0x00)])
    bass = s.instrument(Instrument("House Bass", ad=0x09, sr=0x40, wave=w_bass, pulse=p_bass, filt=f_bass, gatetimer=2))

    # chord stabs: minor 9 chord played by the wavetable (one note per frame)
    w_stab = s.table(WTBL, [(0x41, 0x00), (0x41, 0x03), (0x41, 0x07), (0x41, 0x0A), (0x41, 0x0E), (0xFF, 0x01)])
    p_stab = s.table(PTBL, [(0x88, 0x00), (0x20, 0x20), (0xFF, 0x00)])
    stab = s.instrument(Instrument("Deep Stab m9", ad=0x05, sr=0x00, wave=w_stab, pulse=p_stab, gatetimer=2))

    w_lead = s.table(WTBL, [(0x41, 0x00), (0xFF, 0x00)])
    p_lead = s.table(PTBL, [(0x83, 0x00), (0x40, 0x10), (0x40, 0xF0), (0xFF, 0x02)])
    sp_vib = s.table(STBL, [(0x05, 0x20)])
    lead = s.instrument(Instrument("Soft Lead", ad=0x26, sr=0x99, wave=w_lead, pulse=p_lead,
                                   speed=sp_vib, vibdelay=0x0C, gatetimer=2))

    w_arp = s.table(WTBL, [(0x11, 0x00), (0x11, 0x03), (0x11, 0x07), (0x11, 0x0C), (0xFF, 0x01)])
    arp = s.instrument(Instrument("Arp Am", ad=0x00, sr=0xA9, wave=w_arp, gatetimer=2))

    # ---- digi samples ---------------------------------------------------------
    kc = mix(lib["Kick Electro"], lib["Clap"], 1.0, "Kick+Clap")
    smp = [("Kick Electro", lib["Kick Electro"]), ("Kick+Clap", kc), ("HiHat open", lib["HiHat open"]),
           ("HiHat closed", lib["HiHat closed"]), ("Clap", lib["Clap"]), ("Choir Ahh C", lib["Choir Ahh C"]),
           ("Voice Hey", lib["Voice Hey"]), ("Crash", lib["Crash"]), ("Brass Stab C", lib["Brass Stab C"])]
    di = {}
    for i, (n, sm) in enumerate(smp, 1):
        s.sample(i, sm)
        # the "Hey" shout silences stab + arpeggio (voices 2 + 3) while it plays
        di[n] = s.digi_instrument(i, mute=6 if n == "Voice Hey" else 0)
    K, KC, OH, CH, CL = di["Kick Electro"], di["Kick+Clap"], di["HiHat open"], di["HiHat closed"], di["Clap"]
    CHOIR, HEY, CR, BRASS = di["Choir Ahh C"], di["Voice Hey"], di["Crash"], di["Brass Stab C"]

    def d(ins, note="C-4"):
        return (note, ins)

    empty = s.pattern([None] * ROWS)

    # ---- bass: offbeat octaves in A (transposed +5 for D) ----------------------
    bb = {}
    for bar in (0, 16):
        for r in (2, 6, 10, 14):
            bb[bar + r] = ("A-2" if r != 10 else "A-1", bass if (bar + r) == 2 else 0)
    bb[30] = ("G-2", 0)
    p_bass = s.pattern(rows(bb))
    p_bass_in = s.pattern(rows({18: ("A-1", bass), 22: ("A-2", 0), 26: ("A-1", 0), 30: ("G-2", 0)}))
    p_bass_hold = s.pattern(rows({0: ("A-1", bass), 16: ("D-2", 0)}))

    # ---- chord stabs (house rhythm), transposed with the bass ---------------
    st = {3: ("A-3", stab), 6: ("A-3", 0), 11: ("A-3", 0), 14: ("A-3", 0),
          19: ("A-3", 0), 22: ("A-3", 0), 27: ("A-3", 0), 29: ("A-3", 0)}
    p_stab = s.pattern(rows(st))

    # lead melodies (A minor pentatonic)
    m1 = s.pattern(rows({0: ("E-5", lead), 4: ("C-5", 0), 6: ("D-5", 0), 8: ("E-5", 0), 12: ("G-5", 0),
                         14: ("E-5", 0), 16: ("D-5", 0), 20: ("C-5", 0), 22: ("A-4", 0), 28: ("===", 0)}))
    m2 = s.pattern(rows({0: ("A-4", lead), 3: ("C-5", 0), 6: ("D-5", 0), 8: ("E-5", 0), 11: ("D-5", 0),
                         14: ("C-5", 0), 16: ("A-4", 0), 24: ("G-4", 0), 26: ("A-4", 0), 30: ("===", 0)}))

    # breakdown arpeggio on voice 3
    a1 = s.pattern(rows({0: ("A-3", arp), 16: ("F-3", 0), 30: ("===", 0)}))
    a2 = s.pattern(rows({0: ("D-3", arp), 16: ("E-3", 0), 30: ("===", 0)}))

    # ---- digi drums -------------------------------------------------------------
    def house(fill=None, hats16=False, first=None):
        ev = {}
        for bar in (0, 16):
            for beat in range(4):
                r = bar + beat * 4
                ev[r] = d(KC if beat in (1, 3) else K)
                ev[r + 2] = d(OH)
                if hats16:
                    ev[r + 1] = d(CH)
                    ev[r + 3] = d(CH)
        if first:
            ev[0] = first
        if fill:
            ev.update(fill)
        return s.pattern(rows(ev))

    beat = house()
    beat16 = house(hats16=True)
    beat_hey = house(hats16=True, fill={30: d(HEY)})
    beat_crash = house(hats16=True, first=d(CR))
    intro1 = s.pattern(rows({r: d(K) for r in range(0, 32, 4)}))
    intro2 = house(fill={28: d(CL), 29: d(CL), 30: d(CL), 31: d(CL)})
    brk = s.pattern(rows({0: d(CHOIR, "A-3"), 16: d(CHOIR, "F-3"), 30: ("===", 0)}))
    brk2 = s.pattern(rows({0: d(CHOIR, "D-3"), 16: d(CHOIR, "E-3"), 24: d(HEY),
                           26: d(CL), 27: d(CL), 28: d(CL), 29: d(CL), 30: d(CL), 31: d(CL)}))
    roll = s.pattern(rows(dict([(r, d(CL)) for r in range(0, 16, 2)] + [(r, d(CL)) for r in range(16, 32)])))
    outro = s.pattern(rows({0: d(CR), 2: d(OH), 4: d(KC), 6: d(OH), 8: d(K), 10: d(OH), 12: d(KC), 14: d(OH),
                            16: d(BRASS, "A-3"), 24: d(HEY)}))

    # ---- orderlists --------------------------------------------------------------
    U5, B0 = 0xF5, 0xF0
    vamp = [p_bass, U5, p_bass, B0]                 # Am9 (2 bars) / Dm9 (2 bars)
    stabs = [p_stab, U5, p_stab, B0]
    bassord = ([empty, p_bass_in] + vamp * 2 + vamp * 2 + [p_bass_hold, U5, p_bass_hold, B0]
               + [empty, empty] + vamp * 2 + vamp + [p_bass, empty])
    stabord = ([empty, empty] + stabs * 2 + [m1, m2, m1, m2] + [empty, empty]
               + [empty, empty] + [m1, m2, m1, m2] + stabs + [p_stab, empty])
    arpord = ([empty, empty] + [empty] * 4 + [empty] * 4 + [a1, a2]
              + [empty, empty] + [empty] * 4 + [empty] * 2 + [empty, a1])
    digiord = ([intro1, intro2] + [beat_crash, beat, beat16, beat_hey] + [beat_crash, beat16, beat16, beat_hey]
               + [brk, brk2] + [roll, intro2] + [beat_crash, beat16, beat16, beat_hey] + [beat16, beat_hey]
               + [outro, brk])
    for o in (bassord, stabord, arpord, digiord):
        assert sum(1 for x in o if x < 0xD0) == 22, sum(1 for x in o if x < 0xD0)
    s.subtune([bassord, stabord, arpord, digiord])
    s.save(out)
    print("written", out, "-", sum(len(x.data) for x in s.samples if x) // 2, "bytes of samples on the C64")


if __name__ == "__main__":
    main()
