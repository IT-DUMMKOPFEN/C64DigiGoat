#!/bin/sh
# C64 DigiGoat: export the demo song and compare the $D418 writes of the 6502
# digi player (tools/digitrace.py, needs py65) with the editor emulation.
set -e
cd "$(dirname "$0")/.."
BIN=${BIN:-build/linux/digigoat}
T=$(mktemp -d)
$BIN examples/digi_funk_machine.dgg --export=$T/demo.sid
# --export without --format: the extension decides (.prg = runnable player at $0801)
$BIN examples/digi_funk_machine.dgg --export=$T/demo.prg
python3 -c "import sys; d=open(sys.argv[1],'rb').read(); sys.exit(0 if d[:2]==bytes((1,8)) else 'PRG export is not a runnable PRG')" $T/demo.prg
python3 tools/digitrace.py $T/demo.sid 1500 --log $T/c64.txt
# the editor with the frame length of a PAL C64 (19656 cycles)
GG_DIGITRACE=$T/editor.txt $BIN -F982800 examples/digi_funk_machine.dgg --render=$T/demo.wav > /dev/null
python3 - "$T" <<'PY'
import bisect, sys
t = sys.argv[1]
a = [(int(c), int(v, 16)) for c, v in (l.split() for l in open(t + "/c64.txt"))]
b = [(int(c), int(v, 16)) for c, v in (l.split() for l in open(t + "/editor.txt"))]
av = [v for c, v in a]; bv = [v for c, v in b[:300]]
a0 = next(a[i][0] for i in range(len(av) - 300) if av[i:i + 300] == bv)
at = [c - a0 for c, v in a]
ok = tot = 0
for c, v in b:
    tt = c - b[0][0]
    if tt > at[-1] - 2000: break
    tot += 1
    j = bisect.bisect_left(at, tt - 150)
    while j < len(at) and at[j] <= tt + 150:
        if a[j][1] == v: ok += 1; break
        j += 1
p = 100.0 * ok / tot
print("6502 digi player matches the editor: %.2f %% of %d samples" % (p, tot))
sys.exit(0 if p > 99.0 else 1)
PY
rm -rf $T
