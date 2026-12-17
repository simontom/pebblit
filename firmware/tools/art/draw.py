"""Low-level pixel drawing helpers, dithering, outlining, and string-sprite keys."""

BAYER4 = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]


def bayer(x, y):
    return (BAYER4[y & 3][x & 3] + 0.5) / 16.0


def blank(w, h):
    return [[0] * w for _ in range(h)]


def from_strings(rows, key):
    """Hand-typed pixel art: '.' is transparent, every other char maps through key."""
    w = max(len(r) for r in rows)
    return [[key[ch] if ch != "." else 0 for ch in r.ljust(w, ".")] for r in rows]


# letter keys for hand-typed sprites
K_UI = {"t": 1, "k": 2, "v": 3, "r": 4, "w": 5, "g": 6, "s": 7, "o": 8, "y": 9,
        "p": 10, "b": 11, "c": 12, "e": 13, "f": 14, "l": 15}
K_CR = {"o": 1, "q": 2, "s": 3, "m": 4, "h": 5, "u": 6, "a": 7, "x": 8, "w": 9,
        "A": 10, "b": 11, "C": 12, "L": 13, "g": 14, "d": 15}
K_ENV = {"M": 9, "L": 10, "W": 11, "D": 8}


def outline_shape(img, col, only_bottom=False):
    """Recolour the boundary pixels of the non-transparent shape."""
    h, w = len(img), len(img[0])
    out = [r[:] for r in img]
    for y in range(h):
        for x in range(w):
            if not img[y][x]:
                continue
            nb = [(1, 0), (-1, 0), (0, 1), (0, -1)]
            if any(not (0 <= x + dx < w and 0 <= y + dy < h and img[y + dy][x + dx]) for dx, dy in nb):
                if not only_bottom or y >= h // 2:
                    out[y][x] = col
    return out


def fix(rows, w):
    return [r[:w].ljust(w, ".") for r in rows]


def add_outline(img, col, diag=False):
    """Paint `col` on every transparent pixel next to the shape (a 1 px outline OUTSIDE the fill)."""
    h, w = len(img), len(img[0])
    nb = [(1, 0), (-1, 0), (0, 1), (0, -1)] + ([(1, 1), (-1, 1), (1, -1), (-1, -1)] if diag else [])
    out = [r[:] for r in img]
    for y in range(h):
        for x in range(w):
            if not img[y][x] and any(0 <= x + dx < w and 0 <= y + dy < h and img[y + dy][x + dx]
                                     for dx, dy in nb):
                out[y][x] = col
    return out


def overlay(img, rows, key):
    """Draw hand-typed rows over img ('.' keeps what is there)."""
    out = [r[:] for r in img]
    for y, r in enumerate(rows):
        for x, ch in enumerate(r):
            if ch != ".":
                out[y][x] = key[ch]
    return out


def overlay_at(img, rows, key, ox, oy):
    out = [r[:] for r in img]
    for y, r in enumerate(rows):
        for x, ch in enumerate(r):
            if ch != ".":
                out[oy + y][ox + x] = key[ch]
    return out
