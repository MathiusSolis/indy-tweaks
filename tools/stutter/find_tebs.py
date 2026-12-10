#!/usr/bin/env python3
# find_tebs.py PID: find Wine/Windows TEBs in a 32-bit process by their shape (Self at +0x18 points to itself,
# StackBase +0x04 > StackLimit +0x08, same PEB +0x30), without stopping it. Prints TEB, stack range, TID.
import struct, sys
pid = int(sys.argv[1]); mem = open(f'/proc/{pid}/mem', 'rb', buffering=0)
cands = []
for l in open(f'/proc/{pid}/maps'):
    p = l.split()
    if not p[1].startswith('rw'): continue
    lo, hi = (int(x, 16) for x in p[0].split('-'))
    if hi > 0xffffffff: continue
    for a in range(lo, hi, 0x1000):
        try:
            mem.seek(a); b = mem.read(0x40)
        except OSError:
            break
        if len(b) < 0x40: continue
        base, limit, selfp, peb = struct.unpack_from('<I', b, 4)[0], struct.unpack_from('<I', b, 8)[0], struct.unpack_from('<I', b, 0x18)[0], struct.unpack_from('<I', b, 0x30)[0]
        if selfp == a and base > limit and base - limit < 0x10000000 and peb:
            cands.append((a, limit, base, struct.unpack_from('<I', b, 0x24)[0], peb))
for a, lo, hi, tid, peb in cands:
    print(f'teb={a:#x} stack={lo:#x}-{hi:#x} tid={tid:#x} peb={peb:#x}')
