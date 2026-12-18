"""Decodes the QR code in a drive.py screenshot (shots/*.png, 3x scale, 3 px modules) and checks it fully:
format bits (BCH), Reed-Solomon syndromes of every block, then the byte-mode text. Stdlib only.

    python firmware/tools/qr_check.py firmware/tools/shots/portal_home.png [expected text]
Supports versions 1-4 at any ECC level (what the portal draws: version 3/4, ECC M).
"""
import struct
import sys
import zlib

PX = 9          # 3 px modules on the panel x 3 (drive.py scale)
ORIGIN = (2 + 2 * 3) * 3, (8 + 2 * 3) * 3  # kQrX/kQrY + 2-module quiet zone, in screenshot pixels
# (total codewords, ecc per block, blocks) for versions 1-4 and ECC L, M, Q, H
TABLE = {1: [(26, 7, 1), (26, 10, 1), (26, 13, 1), (26, 17, 1)], 2: [(44, 10, 1), (44, 16, 1), (44, 22, 1), (44, 28, 1)],
         3: [(70, 15, 1), (70, 26, 1), (70, 18, 2), (70, 22, 2)], 4: [(100, 20, 1), (100, 18, 2), (100, 26, 2), (100, 16, 4)]}
LEVEL = {1: 0, 0: 1, 3: 2, 2: 3}  # format ECC bits -> L, M, Q, H index


def read_png(path):
    data = open(path, "rb").read()
    pos, idat, w, h = 8, b"", 0, 0
    while pos < len(data):
        n, t = struct.unpack(">I4s", data[pos:pos + 8])
        if t == b"IHDR":
            w, h = struct.unpack(">II", data[pos + 8:pos + 16])
        if t == b"IDAT":
            idat += data[pos + 8:pos + 8 + n]
        pos += 12 + n
    raw = zlib.decompress(idat)  # drive.py writes filter 0, RGB
    return [raw[y * (w * 3 + 1) + 1:(y + 1) * (w * 3 + 1)] for y in range(h)]


def gf_tables():
    exp, log, x = [0] * 512, [0] * 256, 1
    for i in range(255):
        exp[i], log[x] = x, i
        x = (x << 1) ^ (0x11D if x & 0x80 else 0)
    for i in range(255, 512):
        exp[i] = exp[i - 255]
    return exp, log


EXP, LOG = gf_tables()


def syndromes_zero(block, ecc):
    for i in range(ecc):
        s = 0
        for c in block:
            s = (EXP[(LOG[s] + i) % 255] if s else 0) ^ c
        if s:
            return False
    return True


def is_function(x, y, size, version):
    if (x < 9 and y < 9) or (x >= size - 8 and y < 9) or (x < 9 and y >= size - 8):
        return True
    if x == 6 or y == 6:
        return True
    if version >= 2:
        a = size - 7
        if abs(x - a) <= 2 and abs(y - a) <= 2:
            return True
    return False


def main():
    rows = read_png(sys.argv[1])
    expect = sys.argv[2] if len(sys.argv) > 2 else None
    dark = lambda x, y: rows[ORIGIN[1] + y * PX + PX // 2][(ORIGIN[0] + x * PX + PX // 2) * 3] < 128
    # the smallest size whose top-right finder row ends right before the white quiet zone
    size = next(n for n in (21, 25, 29, 33) if all(dark(n - 7 + i, 0) for i in range(7)) and not dark(n, 0))
    version = (size - 17) // 4
    cells = [(8, i) for i in range(6)] + [(8, 7), (8, 8), (7, 8)] + [(14 - i, 8) for i in range(9, 15)]
    fmt = sum(int(dark(x, y)) << i for i, (x, y) in enumerate(cells))  # bit i at cells[i] (ISO 18004 7.9)
    fmt ^= 0x5412
    rem = fmt
    for i in range(14, 9, -1):
        if rem >> i & 1:
            rem ^= 0x537 << (i - 10)
    assert rem == 0, "format bits fail the BCH check"
    level, mask = LEVEL[fmt >> 13], fmt >> 10 & 7
    masks = [lambda x, y: (x + y) % 2 == 0, lambda x, y: y % 2 == 0, lambda x, y: x % 3 == 0,
             lambda x, y: (x + y) % 3 == 0, lambda x, y: (x // 3 + y // 2) % 2 == 0,
             lambda x, y: x * y % 2 + x * y % 3 == 0, lambda x, y: (x * y % 2 + x * y % 3) % 2 == 0,
             lambda x, y: ((x + y) % 2 + x * y % 3) % 2 == 0]
    bits, upward, x = [], True, size - 1
    while x > 0:
        if x == 6:
            x -= 1
        for yy in range(size):
            y = size - 1 - yy if upward else yy
            for xx in (x, x - 1):
                if not is_function(xx, y, size, version):
                    bits.append(dark(xx, y) ^ masks[mask](xx, y))
        upward = not upward
        x -= 2
    total, ecc, nblocks = TABLE[version][level]
    words = [int("".join(str(int(b)) for b in bits[i * 8:i * 8 + 8]), 2) for i in range(total)]
    dlen = (total - ecc * nblocks) // nblocks
    data_blocks = [[words[i * nblocks + b] for i in range(dlen)] for b in range(nblocks)]
    ecc_blocks = [[words[dlen * nblocks + i * nblocks + b] for i in range(ecc)] for b in range(nblocks)]
    for b in range(nblocks):
        assert syndromes_zero(data_blocks[b] + ecc_blocks[b], ecc), "Reed-Solomon check failed in block %d" % b
    stream = "".join(format(w, "08b") for blk in data_blocks for w in blk)
    assert stream[:4] == "0100", "not byte mode"
    n = int(stream[4:12], 2)
    text = bytes(int(stream[12 + 8 * i:20 + 8 * i], 2) for i in range(n)).decode()
    print("QR version %d, ECC %s, mask %d: %s" % (version, "LMQH"[level], mask, text))
    if expect is not None and text != expect:
        print("FAIL: expected", expect)
        sys.exit(1)


if __name__ == "__main__":
    main()
