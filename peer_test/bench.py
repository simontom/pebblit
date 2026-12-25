# One command to each of several boards at the same moment, without resetting them. Prints each board's answer until a line
# starts with UNTIL, or for TIMEOUT seconds. Needs pyserial: run it with PlatformIO's own Python.
# python peer_test/bench.py UNTIL TIMEOUT PORT=command [PORT=command ...]
import sys, time, threading, serial
sys.stdout.reconfigure(errors='replace')  # a board that restarts sends broken bytes
until, limit = sys.argv[1], float(sys.argv[2])
def one(port, cmd, out):
    s = serial.Serial(); s.port = port; s.baudrate = 115200; s.timeout = 0.2; s.dtr = False; s.rts = False
    s.open(); time.sleep(0.3); s.reset_input_buffer(); s.write((cmd + '\n').encode()); t = time.time()
    while time.time() - t < limit:
        l = s.readline().decode('utf8', 'replace').rstrip()
        if l: out.append(l)
        if l.startswith(until): break
    s.close()
jobs = []
for a in sys.argv[3:]:
    port, cmd = a.split('=', 1); out = []
    th = threading.Thread(target=one, args=(port, cmd, out)); th.start(); jobs.append((port, cmd, th, out))
for port, cmd, th, out in jobs:
    th.join(); print(f'--- {port} {cmd}'); print('\n'.join(out) or '(nothing)')
