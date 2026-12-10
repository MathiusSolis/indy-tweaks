#!/bin/sh
# record.sh [secs]: non-intrusive recording (no gdb): PE call stacks of the main thread whenever it is blocked
# (pestack.py) + perf (all threads). Finds the main thread's Windows stack automatically.
cd "$(dirname "$0")"; SECS=${1:-120}
P=$(ps -eo pid=,comm= | awk '/LEGOIndy\.exe|LEGOIndy\.ex/{print $1; exit}'); [ -n "$P" ] || { echo "game not running"; exit 1; }
python3 find_tebs.py "$P" > rec_tebs.txt
# pick the TEB whose stack range contains pointers saved on the main thread's Unix stack
R=$(python3 - "$P" <<'PY'
import struct, sys, re
pid = int(sys.argv[1]); mem = open(f'/proc/{pid}/mem', 'rb')
rng = [tuple(int(x, 16) for x in m.groups()) for m in (re.search(r'stack=(0x[0-9a-f]+)-(0x[0-9a-f]+)', l) for l in open('rec_tebs.txt')) if m]
best = {}
for _ in range(50):
    sc = open(f'/proc/{pid}/task/{pid}/syscall').read().split()
    if sc[0] == 'running': continue
    sp = int(sc[-2], 16); mem.seek(sp); u = mem.read(0x8000)
    for (w,) in struct.iter_unpack('<I', u[:len(u) // 4 * 4]):
        for r in rng:
            if r[0] <= w < r[1]: best[r] = best.get(r, 0) + 1
r = max(best, key=best.get); print(f'{r[0]:#x} {r[1]:#x}')
PY
)
echo "pid=$P main PE stack=$R"
perf record -k mono -F 1999 -p "$P" -o rec.data -- sleep "$SECS" > rec_perf.log 2>&1 &
python3 pestack.py "$P" "$P" $R "$SECS" rec.log
wait; echo "done: $(wc -l < rec.log) samples"; tail -1 rec_perf.log
