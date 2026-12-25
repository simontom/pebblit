# A table of several boards: sends commands at given seconds and prints what all of them say on one clock. The boards are
# not reset. After `restart` a port is opened again as soon as it is back. Needs pyserial: PlatformIO's own Python.
# python peer_test/table.py SECONDS LOGFILE AT:PORT=command [AT:PORT=command ...]
#   python peer_test/table.py 90 log.txt "0:COM3=friend 0 leaf" "1:COM5=friend 1" "2:COM6=friend 2" "60:COM3=leave"
import sys, threading, time, serial
sys.stdout.reconfigure(errors='replace')  # a board that restarts sends broken bytes

limit, logfile = float(sys.argv[1]), sys.argv[2]
plan = {}
for item in sys.argv[3:]:
    at, rest = item.split(':', 1)
    port, cmd = rest.split('=', 1)
    plan.setdefault(port, []).append((float(at), cmd))
lines, lock, start = [], threading.Lock(), time.time() + 1.0


def note(port, text):
    with lock:
        lines.append((time.time() - start, port, text))


def connect(port):
    s = serial.Serial()
    s.port, s.baudrate, s.timeout, s.dtr, s.rts = port, 115200, 0.02, False, False
    s.open()
    s.reset_input_buffer()
    return s


def board(port, todo):
    s, rest = None, b''
    while time.time() - start < limit:
        try:
            s = s or connect(port)
            while todo and time.time() - start >= todo[0][0]:
                cmd = todo[0][1]
                s.write((cmd + '\n').encode())
                todo.pop(0)
                note(port, '> ' + cmd)
            rest += s.read(s.in_waiting or 1)
            *whole, rest = rest.split(b'\n')
            for line in whole:
                note(port, line.decode('utf8', 'replace').rstrip())
        except (serial.SerialException, OSError):
            note(port, '(port gone)') if s else None
            if s: s.close()
            s, rest = None, b''
            time.sleep(0.2)
    if s: s.close()


threads = [threading.Thread(target=board, args=(p, sorted(todo, key=lambda item: item[0]))) for p, todo in plan.items()]
for t in threads: t.start()
for t in threads: t.join()
with open(logfile, 'w', encoding='utf8') as f:
    for at, port, text in lines:  # in the order they came: a crash dump must stay readable
        if text: f.write(f'{at:8.3f} {port} {text}\n')
print(open(logfile, encoding='utf8').read())
