#!/usr/bin/env python3
# dump_text.py PID EXE OUT: copy the run-time (decrypted) .text/.rdata/.data of a running 32-bit game into a copy
# of its exe, at the same file offsets, using the exe's own section table. For SteamStub/SecuROM-encrypted exes.
import sys, shutil, pefile
pid, exe, out = int(sys.argv[1]), sys.argv[2], sys.argv[3]
pe = pefile.PE(exe, fast_load=True); base = pe.OPTIONAL_HEADER.ImageBase
shutil.copyfile(exe, out)
with open(f'/proc/{pid}/mem', 'rb') as m, open(out, 'r+b') as f:
    for s in pe.sections:
        name = s.Name.rstrip(b'\0').decode(errors='replace')
        if name not in ('.text', '.rdata', '.data'): continue
        size = min(s.SizeOfRawData, s.Misc_VirtualSize)
        m.seek(base + s.VirtualAddress); data = m.read(size)
        f.seek(s.PointerToRawData); f.write(data)
        print(f'{name}: {len(data):#x} bytes from {base + s.VirtualAddress:#x}')
