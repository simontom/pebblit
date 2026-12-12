# drive.py cmd1 cmd2 ... ; "wait:ms" pauses; "shot:name" saves a 3x PNG screenshot to shots/name.png
import serial, time, sys, os, zlib, struct
s = serial.Serial(); s.port='COM4'; s.baudrate=115200; s.timeout=0.2; s.dtr=False; s.rts=False; s.open()
out=os.path.join(os.path.dirname(os.path.abspath(__file__)),'shots'); os.makedirs(out,exist_ok=True)
def rd(t):
    end=time.time()+t; b=b''
    while time.time()<end: b+=s.read(4096)
    return b.decode(errors='replace')
def png(path,w,h,rows):
    raw=b''.join(b'\0'+bytes(r) for r in rows)
    def ch(t,d): return struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d)&0xffffffff)
    open(path,'wb').write(b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+ch(b'IDAT',zlib.compress(raw,9))+ch(b'IEND',b''))
if '--reset' in sys.argv:
    s.rts=True; time.sleep(0.1); s.rts=False; print(rd(4))
for a in [a for a in sys.argv[1:] if a!='--reset']:
    if a.startswith('wait:'): time.sleep(int(a[5:])/1000); continue
    if a.startswith('shot:'):
        s.reset_input_buffer(); s.write(b'shot\n'); buf=''; t0=time.time()
        while 'END' not in buf and time.time()-t0<15: buf+=rd(0.5)
        L=[l.strip() for l in buf.split('\n')]; i=L.index('SHOT'); lut=bytes.fromhex(L[i+1]); px=L[i+2:i+2+128]
        S=3; rows=[]
        for y in range(128):
            idx=bytes.fromhex(px[y]); r=b''.join(lut[3*v:3*v+3]*S for v in idx)
            rows += [r]*S
        png(os.path.join(out,a[5:]+'.png'),160*S,128*S,rows); print('saved',a[5:]); continue
    s.write((a+'\n').encode()); r=rd(0.6); print('>',a,'|',r.strip()[:300])
