#!/usr/bin/env python3
"""C64 DigiGoat demo song "Digi Funk Machine" (electro / funk, E dorian).

SID 1: funk bass with a filter "wah" on every note
SID 2: pulse lead with vibrato and pulse width modulation
SID 3: arpeggio chords in the break (voice 3 is the level of the digi
       samples in the 8580 boost mode, so it plays where the drums rest)
DIGI : electro / funk drums, funk guitar chops, orchestra hits, "Hey!",
       scratches, crash

usage: tools/mkdemo.py [out.dgg]
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dgg import Song, Instrument, load_library, WTBL, PTBL, FTBL, STBL  # noqa: E402

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
ROWS = 32


def rows(events, n=ROWS):
    """events: {row: (note, ins[, cmd, param])} -> pattern rows"""
    out = [None] * n
    for r, e in events.items():
        out[r] = e
    return out


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "examples", "digi_funk_machine.dgg")
    lib = load_library(os.path.join(ROOT, "res", "digilib.bin"))
    s = Song("Digi Funk Machine", "IT-Dummkopfen", "2026 C64 DigiGoat")
    s.sid8580 = 1
    s.pattlen = ROWS

    # ---- SID instruments ---------------------------------------------------
    w_bass = s.table(WTBL, [(0x41, 0x00), (0xFF, 0x00)])
    p_bass = s.table(PTBL, [(0x86, 0x00), (0x20, 0x10), (0xFF, 0x00)])
    f_bass = s.table(FTBL, [(0x90, 0xC1), (0x00, 0x88), (0x0E, 0xF7), (0xFF, 0x00)])
    bass = s.instrument(Instrument("Funk Bass", ad=0x0A, sr=0x00, wave=w_bass, pulse=p_bass, filt=f_bass, gatetimer=2))

    w_lead = s.table(WTBL, [(0x41, 0x00), (0xFF, 0x00)])
    p_lead = s.table(PTBL, [(0x84, 0x00), (0x30, 0x18), (0x30, 0xE8), (0xFF, 0x02)])
    sp_vib = s.table(STBL, [(0x04, 0x28)])
    lead = s.instrument(Instrument("Pulse Lead", ad=0x15, sr=0xA9, wave=w_lead, pulse=p_lead,
                                   speed=sp_vib, vibdelay=0x10, gatetimer=2))

    w_arp = s.table(WTBL, [(0x21, 0x00), (0x21, 0x03), (0x21, 0x07), (0x21, 0x0A), (0xFF, 0x01)])
    arp = s.instrument(Instrument("Arp Em7", ad=0x00, sr=0x8B, wave=w_arp, gatetimer=2))

    # ---- digi samples and instruments -------------------------------------
    names = ["Kick Electro", "Snare", "HiHat closed", "HiHat open", "Clap", "Orchestra Hit C",
             "Funk Chord E", "Voice Hey", "Scratch", "Crash", "Tom"]
    di = {}
    for i, n in enumerate(names, 1):
        s.sample(i, lib[n])
        di[n] = s.digi_instrument(i)
    K, S, H, O, C = di["Kick Electro"], di["Snare"], di["HiHat closed"], di["HiHat open"], di["Clap"]
    ORCH, CHK, HEY, SCR, CR, TOM = (di["Orchestra Hit C"], di["Funk Chord E"], di["Voice Hey"],
                                     di["Scratch"], di["Crash"], di["Tom"])

    def d(ins, note="C-4"):
        return (note, ins)

    # ---- patterns -----------------------------------------------------------
    empty = s.pattern([None] * ROWS)

    # bass (written in E, transposed +5 in the orderlist for A)
    def bassbar(o):
        return {o + 0: ("E-2", bass), o + 3: ("E-2", 0), o + 6: ("E-3", 0), o + 8: ("D-3", 0),
                o + 10: ("E-2", 0), o + 11: ("E-2", 0), o + 14: ("G-2", 0)}
    b1 = bassbar(0)
    b1.update({16: ("E-2", bass), 19: ("E-2", 0), 22: ("E-3", 0), 24: ("G-2", 0), 26: ("A-2", 0),
               28: ("B-2", 0), 30: ("D-3", 0)})
    p_bass = s.pattern(rows(b1))
    p_bassint = s.pattern(rows({16: ("E-2", bass), 19: ("E-2", 0), 22: ("E-3", 0), 28: ("B-1", 0), 30: ("D-2", 0)}))
    p_basshold = s.pattern(rows({0: ("E-2", bass), 8: ("E-2", 0), 16: ("A-1", 0), 24: ("A-1", 0)}))
    p_bassend = s.pattern(rows({0: ("E-2", bass), 3: ("E-2", 0), 6: ("E-3", 0), 8: ("D-3", 0), 10: ("B-2", 0),
                                12: ("G-2", 0), 14: ("E-2", 0), 16: ("E-1", 0)}))

    # lead melodies (E minor pentatonic over Em7 / A7)
    m1 = s.pattern(rows({0: ("E-4", lead), 6: ("G-4", 0), 8: ("A-4", 0), 11: ("B-4", 0), 14: ("A-4", 0),
                         16: ("G-4", 0), 18: ("E-4", 0), 22: ("D-4", 0), 24: ("E-4", 0), 30: ("===", 0)}))
    m2 = s.pattern(rows({0: ("B-4", lead), 3: ("A-4", 0), 6: ("G-4", 0), 8: ("E-4", 0), 12: ("G-4", 0),
                         14: ("A-4", 0), 16: ("B-4", 0), 19: ("D-5", 0), 22: ("B-4", 0), 24: ("A-4", 0),
                         28: ("G-4", 0), 30: ("E-4", 0)}))
    m3 = s.pattern(rows({0: ("B-4", lead), 2: ("D-5", 0), 4: ("E-5", 0), 7: ("D-5", 0), 8: ("B-4", 0),
                         10: ("A-4", 0), 12: ("B-4", 0), 16: ("E-5", 0), 18: ("G-5", 0), 20: ("E-5", 0),
                         22: ("D-5", 0), 24: ("B-4", 0), 28: ("D-5", 0)}))
    m4 = s.pattern(rows({0: ("E-5", lead), 8: ("D-5", 0), 10: ("B-4", 0), 12: ("A-4", 0), 14: ("G-4", 0),
                         16: ("A-4", 0), 20: ("B-4", 0), 24: ("E-4", 0), 30: ("===", 0)}))

    # arpeggio chords for the break (voice 3)
    a1 = s.pattern(rows({0: ("E-3", arp), 16: ("A-3", 0), 30: ("===", 0)}))

    # digi drums
    beatA = s.pattern(rows({0: d(K), 2: d(H), 4: d(S), 6: d(H), 7: d(K), 8: d(H), 10: d(K), 12: d(S), 14: d(O),
                            16: d(K), 18: d(H), 20: d(S), 22: d(H), 23: d(K), 24: d(CHK, "E-3"), 26: d(K),
                            28: d(S), 30: d(CHK, "A-3")}))
    beatA2 = s.pattern(rows({0: d(K), 2: d(H), 4: d(C), 6: d(H), 7: d(K), 8: d(CHK, "E-3"), 10: d(K),
                             12: d(S), 14: d(O), 16: d(K), 18: d(H), 20: d(S), 22: d(CHK, "G-3"), 24: d(K),
                             26: d(K), 28: d(S), 29: d(S), 30: d(SCR)}))
    beatB = s.pattern(rows({0: d(ORCH, "E-4"), 2: d(H), 4: d(S), 6: d(H), 7: d(K), 8: d(H), 10: d(K),
                            12: d(C), 14: d(H), 16: d(K), 18: d(HEY), 20: d(S), 22: d(H), 24: d(K),
                            26: d(K), 28: d(S), 30: d(CHK, "A-3")}))
    beatB2 = s.pattern(rows({0: d(ORCH, "D-4"), 2: d(H), 4: d(S), 6: d(H), 7: d(K), 8: d(H), 10: d(K),
                             12: d(C), 14: d(H), 16: d(K), 18: d(H), 20: d(S), 22: d(TOM, "E-4"),
                             23: d(TOM, "C-4"), 24: d(TOM, "A-3"), 26: d(TOM, "G-3"), 27: d(S), 28: d(S),
                             29: d(S), 30: d(S), 31: d(S)}))
    intro1 = s.pattern(rows({0: d(SCR), 8: d(H), 10: d(H), 12: d(H), 14: d(O), 16: d(H), 18: d(H), 20: d(H),
                             22: d(H), 24: d(H), 26: d(H), 28: d(S), 30: d(S)}))
    intro2 = s.pattern(rows({0: d(CR), 6: d(H), 8: d(H), 10: d(H), 12: d(S), 14: d(H), 16: d(K), 18: d(H),
                             20: d(S), 22: d(H), 24: d(HEY), 28: d(S), 29: d(S), 30: d(S), 31: d(S)}))
    brk = s.pattern(rows({0: d(ORCH, "E-4"), 12: d(HEY), 16: d(ORCH, "D-4"), 24: d(CHK, "E-3"),
                          26: d(CHK, "E-3"), 28: d(SCR)}))
    outro = s.pattern(rows({0: d(CR), 4: d(S), 6: d(H), 7: d(K), 8: d(H), 10: d(K), 12: d(S), 14: d(O),
                            16: d(ORCH, "E-4"), 24: d(HEY), 28: d(ORCH, "E-3")}))

    # ---- orderlists: intro A B break A B outro ------------------------------
    up5, back = 0xF5, 0xF0
    bassord = [empty, p_bassint,                                   # intro
               p_bass, p_bass, up5, p_bass, p_bass, back,          # A
               p_bass, p_bass, up5, p_bass, back, p_bass,          # B
               p_basshold, p_basshold,                             # break
               p_bass, p_bass, up5, p_bass, p_bass, back,          # A
               p_bass, p_bass, up5, p_bass, back, p_bass,          # B
               p_bassend, empty]                                   # outro
    leadord = [empty, empty,
               m1, m2, m1, m2,
               m3, m4, m3, m4,
               empty, empty,
               m1, m2, m1, m2,
               m3, m4, m3, m4,
               m1, empty]
    arpord = [empty, empty,
              empty, empty, empty, empty,
              empty, empty, empty, empty,
              a1, a1,
              empty, empty, empty, empty,
              empty, empty, empty, empty,
              empty, a1]
    digiord = [intro1, intro2,
               beatA, beatA2, beatA, beatA2,
               beatB, beatA2, beatB, beatB2,
               brk, brk,
               beatA, beatA2, beatA, beatA2,
               beatB, beatA2, beatB, beatB2,
               outro, brk]
    s.subtune([bassord, leadord, arpord, digiord])
    s.save(out)
    print("written", out, "-", sum(len(x.data) for x in s.samples if x) // 2, "bytes of samples on the C64")


if __name__ == "__main__":
    main()
