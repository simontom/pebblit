"""Independent Python reference of the Feature 5b sealed portal protocol (see lib/pet_core/src/seal.h).

Used to generate the golden vectors pinned in the C++ and JS tests, and by portal_client.py.
"""
import hashlib
import hmac
import struct

VERSION = 1
REQ_PAD = 128
RESP_PAD = 512
TAG = 16
ALPHABET = "0123456789ABCDEFGHJKMNPQRSTVWXYZ"


def _h(key, msg):
    return hmac.new(key, msg, hashlib.sha256).digest()


def derive(k):
    return {"encQ": _h(k, b"pebblit/v1/enc-q"), "encR": _h(k, b"pebblit/v1/enc-r"), "mac": _h(k, b"pebblit/v1/mac")}


def keystream(key, nonce, n):
    out = b""
    i = 0
    while len(out) < n:
        out += _h(key, nonce + struct.pack(">I", i))
        i += 1
    return out[:n]


def xor(a, b):
    return bytes(x ^ y for x, y in zip(a, b))


def seal_request(keys, nonce, ctr, inner):
    body_len = -(-(len(inner) + 2) // REQ_PAD) * REQ_PAD
    p = struct.pack(">H", len(inner)) + inner
    p += b"\0" * (body_len - len(p))
    head = bytes([VERSION]) + nonce + struct.pack(">I", ctr)
    c = xor(p, keystream(keys["encQ"], nonce, len(p)))
    tag = _h(keys["mac"], b"Q" + head + c)[:TAG]
    return head + c + tag


def open_response(keys, req, data):
    """req = the sealed request bytes. Returns (status, content) or raises ValueError."""
    nonce, req_tag = req[1:13], req[-TAG:]
    if len(data) < RESP_PAD + TAG or (len(data) - TAG) % RESP_PAD:
        raise ValueError("bad response size %d" % len(data))
    c, tag = data[:-TAG], data[-TAG:]
    if not hmac.compare_digest(_h(keys["mac"], b"R" + req_tag + c)[:TAG], tag):
        raise ValueError("bad response tag")
    p = xor(c, keystream(keys["encR"], nonce, len(c)))
    n = struct.unpack(">I", p[-4:])[0]
    return p[0], p[1:1 + n]


def encode_key(k):
    acc = int.from_bytes(k, "big")
    return "".join(ALPHABET[(acc >> (5 * (15 - i))) & 31] for i in range(16))


def decode_key(text):
    t = text.upper().replace("-", "").replace(" ", "").replace("O", "0").replace("I", "1").replace("L", "1")
    if len(t) != 16:
        raise ValueError("need 16 characters")
    acc = 0
    for ch in t:
        acc = acc * 32 + ALPHABET.index(ch)
    return acc.to_bytes(10, "big")


if __name__ == "__main__":
    K = bytes(range(1, 11))
    keys = derive(K)
    nonce = bytes(range(0xA0, 0xAC))
    inner = b"/wifi/add\nssid=Home&pass=secret+pass"
    req = seal_request(keys, nonce, 7, inner)
    print("key text", encode_key(K))
    print("encQ", keys["encQ"].hex())
    print("request", req.hex())
    content = b"<p>ok</p>"
    p = bytes([0]) + content  # status 0 = ok
    pad = (RESP_PAD - (len(p) + 4) % RESP_PAD) % RESP_PAD
    p += b"\0" * pad + struct.pack(">I", len(content))
    c = xor(p, keystream(keys["encR"], nonce, len(p)))
    resp = c + _h(keys["mac"], b"R" + req[-TAG:] + c)[:TAG]
    print("response_len", len(resp), "response_tag", resp[-TAG:].hex(), "resp_head", resp[:16].hex())
    print("response", resp.hex())
