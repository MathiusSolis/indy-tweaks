#!/usr/bin/env python3
# pestack.py PID TID STACK_LO STACK_HI SECS OUT
# Non-intrusive (no ptrace stop): whenever thread TID is blocked in a syscall, read its Unix-side stack from SP to
# the end of that mapping, find saved pointers into its Windows (PE) stack [STACK_LO, STACK_HI), take the lowest
# one as the PE stack pointer, and list the return addresses found there (exe and loaded DLLs).
import struct, sys, time
pid, tid = int(sys.argv[1]), int(sys.argv[2]); slo, shi = int(sys.argv[3], 16), int(sys.argv[4], 16)
secs, out = float(sys.argv[5]), sys.argv[6]
mem = open(f'/proc/{pid}/mem', 'rb', buffering=0)
maps, mods = [], []
for l in open(f'/proc/{pid}/maps'):
    p = l.split(); lo, hi = (int(x, 16) for x in p[0].split('-'))
    maps.append((lo, hi))
    if 'x' in p[1] and len(p) >= 6 and (p[-1].lower().endswith(('.dll', '.exe', '.asi'))):
        n = p[-1].split('/')[-1].lower()
        if lo < hi: mods.append((lo, hi, n.replace('.dll', '').replace('legoindy.exe', 'exe')))
def mod(w):
    for lo, hi, n in mods:
        if lo <= w < hi: return n
def mapend(a):
    for lo, hi in maps:
        if lo <= a < hi: return hi
o = open(out, 'w', buffering=1); end = time.monotonic() + secs
while time.monotonic() < end:
    t = time.monotonic()
    try: sc = open(f'/proc/{pid}/task/{tid}/syscall').read().split()
    except OSError: break
    if sc[0] == 'running':
        o.write(f'{t:.4f} run\n'); time.sleep(0.003); continue
    sp = int(sc[-2], 16); e = mapend(sp)
    try:
        mem.seek(sp); u = mem.read(min(e - sp, 0x10000) if e else 0x4000)
        pes = sorted({w for (w,) in struct.iter_unpack('<I', u[:len(u) // 4 * 4]) if slo <= w < shi})
        chain = []
        if pes:
            pe = pes[0]; mem.seek(pe); s = mem.read(min(shi - pe, 0x3000))
            for (w,) in struct.iter_unpack('<I', s[:len(s) // 4 * 4]):
                n = mod(w)
                if n: chain.append(f'{n}:{w:x}')
                if len(chain) >= 48: break
        o.write(f"{t:.4f} sc={sc[0]} pesp={pes[0] if pes else 0:#x} {','.join(chain)}\n")
    except OSError as ex:
        o.write(f'{t:.4f} sc={sc[0]} err\n')
    time.sleep(0.003)
