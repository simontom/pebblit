"""PNG writer, tiny bitmap font, and shared preview canvas helpers."""
import struct
import zlib

PREVIEW_BG = (48, 44, 60)
PREVIEW_LBL = (230, 230, 240)


def write_png(path, rgb_rows):
    h, w = len(rgb_rows), len(rgb_rows[0])
    raw = b"".join(b"\x00" + bytes(c for px in row for c in px) for row in rgb_rows)

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)

    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


FONT = {
    "a": ".#." "#.#" "###" "#.#" "#.#",
    "b": "##.#.###.#.###.",
    "c": ".###..#..#...##",
    "d": "##.#.##.##.###.",
    "e": "####..##.#..###",
    "f": "####..##.#..#..",
    "g": ".###..#.##.#.##",
    "h": "#.#" "#.#" "###" "#.#" "#.#",
    "i": "###.#..#..#.###",
    "j": "..#..#..##.#.#.",
    "k": "#.##.###.#.##.#",
    "l": "#..#..#..#..###",
    "m": "#.#####.##.##.#",
    "n": "##.#.##.##.##.#",
    "o": ".#.#.##.##.#.#.",
    "p": "##.#.###.#..#..",
    "q": ".#.#.##.###..##",
    "r": "##.#.###.#.##.#",
    "s": ".###...#...###.",
    "t": "###.#..#..#..#.",
    "u": "#.##.##.##.####",
    "v": "#.##.##.##.#.#.",
    "w": "#.#" "#.#" "###" "###" "#.#",
    "x": "#.##.#.#.#.##.#",
    "y": "#.##.#.#..#..#.",
    "z": "###..#.#.#..###",
    "_": "............###",
    "0": "####.##.##.####",
    "1": ".#.##..#..#.###",
    "2": "##...#.#.#..###",
    "3": "##...#.#...###.",
    "4": "#.##.####..#..#",
    "5": "####..##...###.",
    "6": ".###..####.####",
    "7": "###..#.#..#..#.",
    "8": "####.#####.####",
    "9": "####.####..###.",
    " ": "...............",
}


def draw_text(canvas, x, y, text, col, s=1):
    for ch in text.lower():
        g = FONT.get(ch, FONT[" "])
        for i, b in enumerate(g):
            if b == "#":
                for yy in range(s):
                    for xx in range(s):
                        py, px = y + (i // 3) * s + yy, x + (i % 3) * s + xx
                        if 0 <= py < len(canvas) and 0 <= px < len(canvas[0]):
                            canvas[py][px] = col
        x += 4 * s


def make_canvas(w, h, col=PREVIEW_BG):
    return [[col] * w for _ in range(h)]


def blit_sprite(cv, img, pal, ox, oy, s, colour=None):
    h, w = len(cv), len(cv[0])
    for yy, row in enumerate(img):
        for xx, v in enumerate(row):
            if v:
                c = colour or pal[v]
                for a in range(s):
                    for b in range(s):
                        py, px = oy + yy * s + a, ox + xx * s + b
                        if 0 <= py < h and 0 <= px < w:
                            cv[py][px] = c


def draw_checker(cv, ox, oy, w, h):
    for yy in range(h):
        for xx in range(w):
            cv[oy + yy][ox + xx] = (222, 222, 228) if ((xx // 6) + (yy // 6)) % 2 else (208, 208, 214)
