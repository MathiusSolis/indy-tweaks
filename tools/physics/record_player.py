# record_player.py: log every frame of the players of LEGO Indiana Jones 1 from outside (read only), one file per session.
# Columns: time, frame, dt, character, x y z, vx vy vz, two contact flags. Run it, play, stop it with Ctrl+C.
import subprocess,struct,time,os
SZ=0x15b0; t00=time.monotonic(); seen=None
def pid():
    r=subprocess.run(['pgrep','-xi','LEGOIndy.exe'],capture_output=True,text=True).stdout.split(); return r[0] if r else None
while time.monotonic()-t00<3*3600:
    p=pid()
    if not p: time.sleep(2); continue
    try:
        m=open(f'/proc/{p}/mem','rb',buffering=0); env=open(f'/proc/{p}/environ').read().split('\0')
        rd=lambda a,n:(m.seek(a),m.read(n))[1]; u=lambda a:struct.unpack('<I',rd(a,4))[0]
        name=time.strftime('ses_%H%M%S.txt'); out=None; last=None; t0=time.monotonic(); L=[]; tl=0; tf=0
        while True:
            t=time.monotonic()
            if t-tl>1:
                tl=t; N,B=u(0xaadee0),u(0xaadee4); L=[]
                if B and 0<N<400:
                    for i in range(min(N,8)):
                        f=u(B+i*SZ+0x1fc)
                        if f&0x1001==0x1001 and f&0x80: L.append((i,B+i*SZ))
                if out: out.flush()
            c=u(0x9cbcd0)
            if c!=last:
                last=c; dt=struct.unpack('<f',rd(0xa90c28,4))[0]
                if L and 0<dt<.05:
                    if not out:
                        out=open(name,'w'); print('session',name,'pid',p,[x for x in env if x.startswith(('DXVK_CONFIG','MANGOHUD'))],flush=True)
                    for i,o in L:
                        v=struct.unpack('<6f',rd(o+0x5c,24)); k=rd(o+0x14f8,2)
                        out.write('%.5f %d %.6f %d '%(t-t0,c,dt,i)+' '.join('%.5f'%x for x in v)+' %d %d\n'%(k[0],k[1]))
                elif dt>=.05: time.sleep(.02)
            time.sleep(.0002)
    except (OSError,struct.error): 
        try: out and out.close()
        except NameError: pass
        print('session ended',flush=True); time.sleep(2)
