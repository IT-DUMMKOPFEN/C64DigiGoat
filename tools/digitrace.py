#!/usr/bin/env python3
"""C64 DigiGoat: run an exported RSID with a minimal C64 (6502 + CIA 1 IRQ +
CIA 2 timer A NMI) and log the SID register writes.

usage: tools/digitrace.py song.sid [frames] [--wav out.wav] [--log d418.txt]

Needs py65 (pip install py65). The KERNAL is emulated by tiny stubs:
$EA81 (pull Y, X, A, RTI), the IRQ entry at $FF48 and the NMI entry at $FE43.
"""

import struct
import sys

from py65.devices.mpu6502 import MPU
from py65.memory import ObservableMemory

PAL_FRAME = 19656


def main():
    args = sys.argv[1:]
    path = args[0]
    frames = int(args[1]) if len(args) > 1 and args[1].isdigit() else 250
    logname = None
    if "--log" in args:
        logname = args[args.index("--log") + 1]
    data = open(path, "rb").read()
    assert data[:4] in (b"RSID", b"PSID")
    off = struct.unpack(">H", data[6:8])[0]
    load, init, play = struct.unpack(">HHH", data[8:14])
    body = data[off:]
    if load == 0:
        load = body[0] | (body[1] << 8)
        body = body[2:]

    mem = ObservableMemory()
    for i, b in enumerate(body):
        mem[load + i] = b
    # KERNAL stubs
    # $FF48 IRQ entry: pha txa pha tya pha jmp ($0314)
    for i, b in enumerate([0x48, 0x8A, 0x48, 0x98, 0x48, 0x6C, 0x14, 0x03]):
        mem[0xFF48 + i] = b
    # $EA81: pla tay pla tax pla rti
    for i, b in enumerate([0x68, 0xA8, 0x68, 0xAA, 0x68, 0x40]):
        mem[0xEA81 + i] = b
    # $FE43 NMI entry: sei, jmp ($0318)
    for i, b in enumerate([0x78, 0x6C, 0x18, 0x03]):
        mem[0xFE43 + i] = b
    # idle loop at $0200: jmp $0200
    for i, b in enumerate([0x4C, 0x00, 0x02]):
        mem[0x0200 + i] = b

    state = {"cycles": 0, "latch": 0xFFFF, "count": 0xFFFF, "run": 0, "nmien": 0,
             "c1latch": PAL_FRAME - 1, "c1count": PAL_FRAME - 1, "c1run": 0, "irqen": 0}
    writes = []

    def sidw(addr, value):
        writes.append((state["cycles"], addr - 0xD400, value))

    def cia2(addr, value):
        r = addr & 0x0F
        if r == 4:
            state["latch"] = (state["latch"] & 0xFF00) | value
        elif r == 5:
            state["latch"] = (state["latch"] & 0x00FF) | (value << 8)
            if not state["run"]:
                state["count"] = state["latch"]
        elif r == 0xE:
            state["run"] = value & 1
            if value & 0x10:
                state["count"] = state["latch"]
        elif r == 0xD:
            if value & 0x80:
                state["nmien"] |= value & 0x1F
            else:
                state["nmien"] &= ~(value & 0x1F)

    def cia1(addr, value):
        r = addr & 0x0F
        if r == 4:
            state["c1latch"] = (state["c1latch"] & 0xFF00) | value
        elif r == 5:
            state["c1latch"] = (state["c1latch"] & 0x00FF) | (value << 8)
        elif r == 0xE:
            state["c1run"] = value & 1
            if value & 0x10:
                state["c1count"] = state["c1latch"]
        elif r == 0xD:
            if value & 0x80:
                state["irqen"] |= value & 0x1F
            else:
                state["irqen"] &= ~(value & 0x1F)

    # SID model for the digi player's detection (OSC3 read): from the header
    # (8580 when the flags say so), or --6581 / --8580
    is8580 = (data[0x77] & 0x30) == 0x20 if off >= 0x7C else False
    if "--6581" in args: is8580 = False
    if "--8580" in args: is8580 = True
    mem.subscribe_to_read([0xD41B], lambda a: 2 if is8580 else 3)
    # raster line (PAL: 63 cycles per line, 312 lines)
    mem.subscribe_to_read([0xD012], lambda a: (state["cycles"] // 63) % 312 & 0xFF)
    mem.subscribe_to_write(range(0xD400, 0xD420), sidw)
    mem.subscribe_to_write(range(0xDD00, 0xDD10), cia2)
    mem.subscribe_to_write(range(0xDC00, 0xDC10), cia1)

    cpu = MPU(memory=mem)

    def push(v):
        mem[0x100 + cpu.sp] = v
        cpu.sp = (cpu.sp - 1) & 0xFF

    def interrupt(vector_addr):
        push(cpu.pc >> 8)
        push(cpu.pc & 0xFF)
        push(cpu.p & ~0x10)
        cpu.p |= 0x04
        cpu.pc = vector_addr
        state["cycles"] += 7
        tick(7)

    def tick(dc):
        if state["run"]:
            state["count"] -= dc
            while state["count"] < 0:
                state["count"] += state["latch"] + 1
                # the /NMI line goes low when the flag is set; edge triggered:
                # a new NMI only after the handler read $DD0D (acknowledge)
                if (state["nmien"] & 1) and not state["icr"]:
                    state["nmi"] = True
                state["icr"] = 1
        if state["c1run"]:
            state["c1count"] -= dc
            while state["c1count"] < 0:
                state["c1count"] += state["c1latch"] + 1
                if state["irqen"] & 1:
                    state["irq"] = True

    state["nmi"] = state["irq"] = False
    state["icr"] = 0

    def cia2read(addr):
        v = 0x81 if state["icr"] else 0
        state["icr"] = 0
        return v
    mem.subscribe_to_read([0xDD0D], cia2read)
    # call init (A = 0) with a return into the idle loop
    cpu.sp = 0xFF
    push(0x01)
    push(0xFF)   # rts -> $0200
    cpu.a = 0
    cpu.pc = init
    nmi_pending = False
    irq_pending = False
    total = frames * PAL_FRAME
    nmis = 0
    nmistart = None
    nmicycles = 0
    while state["cycles"] < total:
        before = cpu.processorCycles
        op = cpu.memory[cpu.pc]
        cpu.step()
        dc = cpu.processorCycles - before
        state["cycles"] += dc
        tick(dc)
        if op == 0x40 and nmistart is not None:
            nmicycles += state["cycles"] - nmistart
            nmistart = None
        if state["nmi"]:
            state["nmi"] = False
            nmis += 1
            nmistart = state["cycles"]
            interrupt(0xFE43)
        elif state["irq"] and not (cpu.p & 0x04):
            state["irq"] = False
            interrupt(0xFF48)

    d418 = [(c, v) for c, r, v in writes if r == 0x18]
    print("cycles %d, NMIs %d, SID writes %d, $D418 writes %d" % (state["cycles"], nmis, len(writes), len(d418)))
    if nmis:
        print("NMI: %.1f cycles on average (interrupt + KERNAL entry + handler), %.1f %% CPU" % (nmicycles / nmis, 100.0 * nmicycles / state["cycles"]))
    if logname:
        with open(logname, "w") as f:
            for c, v in d418:
                f.write("%d %02x\n" % (c, v))
    if "--all" in args:
        with open(args[args.index("--all") + 1], "w") as f:
            for c, r, v in writes:
                f.write("%d %02x %02x\n" % (c, r, v))
    if "--wav" in args:
        import numpy as np
        out = args[args.index("--wav") + 1]
        sr = 44100
        n = int(total / 985248 * sr)
        y = np.zeros(n)
        last = 0x0F
        pos = 0
        for c, v in d418:
            i = int(c / 985248 * sr)
            y[pos:i] = (last & 15) - 7.5
            pos, last = i, v
        y[pos:] = (last & 15) - 7.5
        y = (y / 8 * 20000).astype("<i2").tobytes()
        with open(out, "wb") as f:
            f.write(b"RIFF" + struct.pack("<I", 36 + len(y)) + b"WAVEfmt ")
            f.write(struct.pack("<IHHIIHH", 16, 1, 1, sr, sr * 2, 2, 16))
            f.write(b"data" + struct.pack("<I", len(y)) + y)


if __name__ == "__main__":
    main()
