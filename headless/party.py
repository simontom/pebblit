# Drives the headless Pebblit by the clock. OUTDIR gets log.txt, a picture for each `shot NAME`, and sheet.png with all of
# them. A picture keeps the board busy for 1.8 s. Drive the other boards with peer_test/table.py at the same time.
# Needs pyserial: run it with PlatformIO's own Python.
# python headless/party.py PORT OUTDIR "SECONDS command" ...
#   python headless/party.py COM3 out "0 party open" "3 btn m" "4 shot leaf" "12 btn m" "13 shot hello" "60 party leave"
import sys, time, os, zlib, struct, serial
sys.stdout.reconfigure(errors='replace')  # a board that restarts sends broken bytes
port, out = sys.argv[1], sys.argv[2]; os.makedirs(out, exist_ok=True)
s = serial.Serial(); s.port = port; s.baudrate = 115200; s.timeout = 0.02; s.write_timeout = 2; s.dtr = s.rts = False; s.open()
if hasattr(s, 'set_buffer_size'): s.set_buffer_size(rx_size=65536)
shots = []
t0 = time.time(); log = open(f'{out}/log.txt', 'w', encoding='utf8')
def note(x): log.write(f'{time.time()-t0:7.2f} {x}\n')
def png(path, w, h, rows):
    raw = b''.join(b'\0' + r for r in rows)
    ch = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + ch(b'IDAT', zlib.compress(raw, 6)) + ch(b'IEND', b''))
def shot(name):
    s.write(b'shot\n'); buf = b''; t = time.time()
    while b'\nEND' not in buf and time.time() - t < 4: buf += s.read(65536)
    L = [l.strip() for l in buf.decode('utf8', 'replace').split('\n')]
    if 'SHOT' not in L: note('NO SHOT ' + name); return
    i = L.index('SHOT')
    for l in L[:i] + (L[L.index('END')+1:] if 'END' in L else []):  # what it said before and after
        if l: note(l)
    lut = bytes.fromhex(L[i+1]); S = 3; rows = []
    for y in range(128): rows += [b''.join(lut[3*v:3*v+3] * S for v in bytes.fromhex(L[i+2+y]))] * S
    png(f'{out}/{name}.png', 160*S, 128*S, rows); shots.append((160*S, rows)); note(f'shot {name} ({time.time()-t:.2f} s)')
def pump(until):
    rest = b''
    while time.time() - t0 < until or rest:
        rest += s.read(4096)
        *whole, rest = rest.split(b'\n')
        for l in whole: note(l.decode('utf8', 'replace').rstrip())
        if time.time() - t0 > until + 0.5: break
for item in sys.argv[3:]:
    at, cmd = item.split(' ', 1); pump(float(at)); note('> ' + cmd)
    if cmd.startswith('shot '): shot(cmd[5:])
    else: s.write((cmd + '\n').encode())
pump(time.time() - t0 + 0.6); log.close()
COLS, GAP = 4, b'\x60\x60\x60'
if shots:
    w = shots[0][0]; sheet = []
    for i in range(0, len(shots), COLS):
        four = [r for _, r in shots[i:i+COLS]] + [[b'\0' * (3*w)] * 384] * (COLS - len(shots[i:i+COLS]))
        for y in range(0, 384, 1): sheet.append(b''.join(f[y] + GAP * 6 for f in four))
        sheet += [GAP * ((w + 6) * COLS)] * 6
    png(f'{out}/sheet.png', (w + 6) * COLS, len(sheet), sheet)
print(open(f'{out}/log.txt', encoding='utf8').read())
