"""End-to-end test of the Feature 5b sealed portal against a real board (stdlib only).

    python firmware/tools/portal_client.py http://192.168.1.59/#KEY

Open the portal first (device: Settings -> WiFi & phone, or console `portal open`; `portal` prints the URL).
Adds and then forgets a test network "pebblit-e2e" on the board.
"""
import base64
import hashlib
import http.client as hc
import os
import re
import socket
import sys
import time

import seal_ref as S

URL = sys.argv[1]
HOST = re.match(r"http://([^/]+)/#", URL).group(1)
KEY = S.decode_key(URL.split("#", 1)[1])
KEYS = S.derive(KEY)
ctr = int(time.time())  # any increasing counter
results = []


def check(name, ok, detail=""):
    results.append(ok)
    print(("PASS " if ok else "FAIL ") + name + ("" if ok else "  " + str(detail)))


def http(method, path, body=None, headers=None, host=None):
    c = hc.HTTPConnection(HOST, 80, timeout=10)
    h = {"Host": host or HOST}
    h.update(headers or {})
    t0 = time.time()
    c.request(method, path, body=body, headers=h)
    r = c.getresponse()
    data = r.read()
    c.close()
    return r.status, dict(r.getheaders()), data, time.time() - t0


def sealed(inner, keys=KEYS, use_ctr=None, origin=None, raw=None):
    global ctr
    if use_ctr is None:
        ctr += 1
        use_ctr = ctr
    req = raw or S.seal_request(keys, os.urandom(12), use_ctr, inner.encode())
    h = {"Content-Type": "application/octet-stream"}
    if origin:
        h["Origin"] = origin
    st, hd, data, dt = http("POST", "/x", req, h)
    return st, data, req, dt


def opened(inner):
    st, data, req, dt = sealed(inner)
    if st != 200:
        return st, None, None, dt
    status, content = S.open_response(KEYS, req, data)
    return st, status, content, dt


# 1. Public shell: no data, CSP pins the exact script and style.
st, hd, body, dt = http("GET", "/")
text = body.decode()
check("GET / shell 200", st == 200, st)
csp = hd.get("Content-Security-Policy", "")
script = re.search(r"<script>(.*)</script>", text, re.S).group(1)
style = re.search(r"<style>(.*)</style>", text, re.S).group(1)
b64 = lambda s: base64.b64encode(hashlib.sha256(s.encode()).digest()).decode()
check("CSP pins script hash", "'sha256-%s'" % b64(script) in csp, csp)
check("CSP pins style hash", "'sha256-%s'" % b64(style) in csp, csp)
check("CSP default-src none", "default-src 'none'" in csp and "form-action 'none'" in csp, csp)
check("shell holds no key / no pet data", S.encode_key(KEY) not in text and "Journal</h2>" not in text)
check("shell inputs have no name", not re.search(r"<input[^>]*\bname=", text))
check("no-store, nosniff", hd.get("Cache-Control") == "no-store" and hd.get("X-Content-Type-Options") == "nosniff")

# 2. Host / Origin / route guards.
check("foreign Host refused", http("GET", "/", host="evil.example")[0] == 403)
check("unknown GET 404 (home)", http("GET", "/backup")[0] == 404)
st, data, req, dt = sealed("/page\n", origin="http://evil.example")
check("foreign Origin refused", st == 403, st)

# 3. Sealed page, backup.
st, status, content, dt = opened("/page\n")
check("sealed /page ok", st == 200 and status == 0 and b"<h1>" in content, (st, status))
check("souvenir shelf: 10 inline pictures", content.count(b"<svg viewBox=\"0 0 12 12\">") == 10, content.count(b"<svg"))
print("     page %d bytes in %.2f s" % (len(content or b""), dt))
st, status, content, dt = opened("/backup\n")
check("sealed /backup is a file", st == 200 and status == 1 and content[:4] == b"PBLT", (st, status, content[:4]))
st, status, content, dt = opened("/nope\n")
check("sealed unknown path -> not found", st == 200 and status == 2, (st, status))

# 4. Replay, ordering, wrong key, tampering.
st, data, req, dt = sealed("/page\n")
st2, data2, _, _ = sealed(None, raw=req, use_ctr=0)
check("exact replay refused (409)", st == 200 and st2 == 409 and data2.decode() == str(ctr), (st, st2, data2))
st, data, _, _ = sealed("/page\n", use_ctr=ctr - 5)
check("older counter -> 409 with last", st == 409 and int(data) == ctr, (st, data))
other = S.derive(bytes(10))
st, data, _, _ = sealed("/page\n", keys=other)
check("wrong key -> 401", st == 401, st)
good = bytearray(S.seal_request(KEYS, os.urandom(12), ctr + 1, b"/page\n"))
good[40] ^= 1
st, data, _, _ = sealed(None, raw=bytes(good), use_ctr=0)
check("tampered request -> 401", st == 401, st)
st, status, content, dt = opened("/page\n")
check("still works after attacks", st == 200 and status == 0, st)

# 5. WiFi add / invalid / forget (a password crosses the network only sealed).
st, status, content, dt = opened("/wifi/add\nssid=pebblit-e2e&pass=short")
check("invalid password refused", status == 0 and b"Check the name" in content)
st, status, content, dt = opened("/wifi/add\nssid=pebblit-e2e&pass=e2e+test+pass")
check("network added", status == 0 and b"pebblit-e2e" in content and b"Saved." in content)
st, status, content, dt = opened("/wifi/forget\nssid=pebblit-e2e")
check("network forgotten", status == 0 and b"Forgotten." in content and b"value=\"pebblit-e2e\"" not in content)
# Nearby list: a fresh search (home mode) shows "Looking", then the list, with the joined network marked saved.
st, status, content, dt = opened("/wifi/scan\n")
check("search again starts a scan", status == 0 and b"id=scan" in content, content[-300:])
for _ in range(10):
    time.sleep(1)
    st, status, content, dt = opened("/page\n")
    if b"id=scan" not in content:
        break
rows = re.findall(rb'data-pick="([^"]*)"[^>]*><b>[^<]*</b><span>([^<]*)</span>', content)
check("scan finishes with a list", b"id=scan" not in content and len(rows) > 0, len(rows))
check("joined network listed as saved", any(r[1].startswith(b"saved") for r in rows), rows[:3])
check("own access point never listed", all(r[0] != b"Pebblit-portal" for r in rows))
st, status, content, dt = opened("/restore\nhex=00&confirm=yes")
check("bad backup refused", status == 0 and b"not a Pebblit backup" in content)

# 6. Size limits and slow clients.
s = socket.create_connection((HOST, 80), timeout=10)
s.sendall(("POST /x HTTP/1.1\r\nHost: %s\r\nContent-Type: application/octet-stream\r\nContent-Length: 99999\r\n\r\n"
           % HOST).encode())
try:
    got = s.recv(100)
except OSError:
    got = b""
s.close()
check("oversized body refused before reading it", got == b"" or got.startswith(b"HTTP/1.1 400"), got)
t0 = time.time()
s = socket.create_connection((HOST, 80), timeout=10)
s.sendall(("POST /x HTTP/1.1\r\nHost: %s\r\nContent-Type: application/octet-stream\r\nContent-Length: 161\r\n\r\nab"
           % HOST).encode())
try:
    got = s.recv(100)
except OSError:
    got = b""
s.close()
check("dripping client dropped quickly", got == b"" and time.time() - t0 < 4, (got, time.time() - t0))
s = socket.create_connection((HOST, 80), timeout=10)
s.sendall(("POST /login HTTP/1.1\r\nHost: %s\r\nContent-Length: 10\r\n\r\ncode=12345" % HOST).encode())
try:
    got = s.recv(100)
except OSError:
    got = b""
s.close()
check("old /login route gone", got == b"" or b" 404 " in got, got)


def raw_exchange(data, wait=3.0, trickle=None):
    """Sends raw bytes, returns (reply, seconds until the board answered or closed)."""
    sk = socket.create_connection((HOST, 80), timeout=10)
    t0 = time.time()
    got = b""
    try:
        if trickle:
            for part in trickle:
                sk.sendall(part)
                time.sleep(0.4)
        else:
            sk.sendall(data)
        sk.settimeout(wait)
        while True:
            chunk = sk.recv(4096)
            if not chunk:
                break
            got += chunk
    except OSError:
        pass
    sk.close()
    return got, time.time() - t0


boundary = "----x"
part = ("--%s\r\nContent-Disposition: form-data; name=\"a\"\r\n\r\n" % boundary) + ("A" * 200 + "\r\n") * 300
got, dt = raw_exchange(("POST /x HTTP/1.1\r\nHost: %s\r\nContent-Type: multipart/form-data; boundary=%s\r\n"
                        "Content-Length: %d\r\n\r\n%s" % (HOST, boundary, len(part), part)).encode())
check("multipart refused before its body", got.startswith(b"HTTP/1.1 400") and dt < 2, (got[:40], dt))
got, dt = raw_exchange(("POST /x HTTP/1.1\r\nHost: %s\r\nContent-Type: text/plain\r\nContent-Length: 161\r\n\r\n"
                        % HOST).encode() + b"x" * 161)
check("wrong content type refused", got.startswith(b"HTTP/1.1 400"), got[:40])
got, dt = raw_exchange(("POST /x HTTP/1.1\r\nHost: %s\r\nTransfer-Encoding: chunked\r\n\r\n" % HOST).encode())
check("chunked body refused (closed)", got == b"" and dt < 2, (got[:40], dt))
got, dt = raw_exchange(("GET / HTTP/1.1\r\nHost: %s\r\nX-Pad: %s\r\n\r\n" % (HOST, "p" * 3000)).encode())
check("oversized head refused", got.startswith(b"HTTP/1.1 400") and dt < 2, (got[:40], dt))
got, dt = raw_exchange(None, trickle=[b"GET / HT", b"TP/1.1\r\nHo", b"st: x", b"y", b"z", b"zz"])
check("slow head cut off after ~1 s", got == b"" and dt < 3, (got[:40], dt))
got, dt = raw_exchange(("DELETE / HTTP/1.1\r\nHost: %s\r\n\r\n" % HOST).encode())
check("other methods 405", got.startswith(b"HTTP/1.1 405"), got[:40])
got, dt = raw_exchange(("GET / HTTP/1.1\r\nHost: %s\r\n\r\n" % HOST).encode())
check("responses close the connection", b"Connection: close" in got and got.rstrip().endswith(b"</html>"), got[-40:])

# A client that asks for the shell and never reads it (tiny receive window): the board must give up on
# it within its per-connection budget (~4 s) instead of freezing.
stall = socket.socket()
stall.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 256)
stall.connect((HOST, 80))
stall.sendall(("GET / HTTP/1.1\r\nHost: %s\r\n\r\n" % HOST).encode())
time.sleep(0.3)
t0 = time.time()
st, status, content, dt = opened("/page\n")
check("non-reading client cannot freeze the board", st == 200 and status == 0 and time.time() - t0 < 8,
      (st, time.time() - t0))
stall.close()
# Head + refused body in a single write: the 400 must still arrive (no reset eating the reply).
body = b"m" * 200
got, dt = raw_exchange(("POST /x HTTP/1.1\r\nHost: %s\r\nContent-Type: multipart/form-data; boundary=b\r\n"
                        "Content-Length: %d\r\n\r\n" % (HOST, len(body))).encode() + body)
check("refusal arrives even with unread body", got.startswith(b"HTTP/1.1 400"), got[:40])

st, status, content, dt = opened("/page\n")
check("board responsive after abuse", st == 200 and status == 0, st)

print("%d passed, %d failed" % (results.count(True), results.count(False)))
sys.exit(0 if all(results) else 1)
