"""Pebblit art generator CLI entry point.

Writes:
  src/gen/art.h / art.cpp   palette (3 banks x 16), night env bank, 4bpp sprites
  art/palette.gpl           GIMP palette of the 48 colours (+ night env bank)
  art/preview.png           scenes + every sprite, labelled

Run from firmware/:  python tools/gen_art.py
No third-party modules (PNG is written with zlib).
"""
import os

from art.catalog import build
from art.emit import write_sources
from art.preview import write_preview

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main():
    sprites = build()
    write_sources(sprites, ROOT)
    write_preview(sprites, ROOT)
    for n, img, b in sprites:
        print("%-22s %2dx%-2d bank %d" % (n, len(img[0]), len(img), b))


if __name__ == "__main__":
    main()
