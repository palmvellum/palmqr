#!/usr/bin/env python3
"""Generate PalmQR launcher icons (1-bit BMP) + a scaled PNG preview.

Design: a stylised QR code -- three finder ("eye") patterns plus an
alignment marker and scattered data modules, so it instantly reads as
"QR code". Black module = on. Output BMPs are what PilRC compiles into
the tAIB icon resources."""

import struct

from PIL import Image

BLACK, WHITE = 0, 255


def write_1bpp_bmp(grid, path):
    """Hand-write a clean 1-bpp Windows BMP that PilRC accepts as monochrome.
    grid[y][x]==1 -> black (palette index 1). Rows are bottom-up, padded to
    4 bytes; palette[0]=white, palette[1]=black."""
    h = len(grid)
    w = len(grid[0])
    row_bytes = ((w + 31) // 32) * 4          # 1bpp, padded to 4 bytes
    pixels = bytearray()
    for y in range(h - 1, -1, -1):            # bottom-up
        row = bytearray(row_bytes)
        for x in range(w):
            if grid[y][x]:
                row[x >> 3] |= 0x80 >> (x & 7)
        pixels += row
    offset = 14 + 40 + 8                       # headers + 2-colour palette
    filesize = offset + len(pixels)
    fileheader = b"BM" + struct.pack("<IHHI", filesize, 0, 0, offset)
    infoheader = struct.pack("<IiiHHIIiiII",
                             40, w, h, 1, 1, 0, len(pixels), 0, 0, 2, 2)
    palette = struct.pack("<BBBB", 255, 255, 255, 0) + \
              struct.pack("<BBBB", 0, 0, 0, 0)
    with open(path, "wb") as f:
        f.write(fileheader + infoheader + palette + bytes(pixels))


def finder(grid, ox, oy):
    """7x7 QR finder pattern: filled border, gap, 3x3 core."""
    for y in range(7):
        for x in range(7):
            on = (x == 0 or x == 6 or y == 0 or y == 6 or
                  (2 <= x <= 4 and 2 <= y <= 4))
            if on:
                grid[oy + y][ox + x] = 1


def alignment(grid, ox, oy):
    """5x5 alignment marker: border + centre dot."""
    for y in range(5):
        for x in range(5):
            on = (x == 0 or x == 4 or y == 0 or y == 4 or (x == 2 and y == 2))
            if on:
                grid[oy + y][ox + x] = 1


def blocked(x, y, zones):
    for zx, zy, zw, zh in zones:
        if zx <= x < zx + zw and zy <= y < zy + zh:
            return True
    return False


def make_large():
    N = 32
    g = [[0] * N for _ in range(N)]
    finder(g, 0, 0)            # top-left
    finder(g, N - 7, 0)        # top-right
    finder(g, 0, N - 7)        # bottom-left
    alignment(g, N - 6, N - 6) # bottom-right alignment

    # keep a 1-module quiet gap around the finders / alignment
    zones = [(0, 0, 8, 8), (N - 8, 0, 8, 8), (0, N - 8, 8, 8),
             (N - 7, N - 7, 7, 7)]
    # scattered ~50% data modules to fill the body like a real QR
    for y in range(N):
        for x in range(N):
            if blocked(x, y, zones):
                continue
            val = (x * 73856093) ^ (y * 19349663) ^ ((x * y + 1) * 83492791)
            if (val >> 5) & 1:
                g[y][x] = 1
    return g


def make_small():
    W, H = 15, 9
    g = [[0] * W for _ in range(H)]
    finder(g, 0, 1)                 # one eye on the left
    # a few data dots on the right so it reads as a code
    for (x, y) in [(9, 1), (11, 2), (13, 1), (10, 4), (12, 5),
                   (9, 6), (13, 6), (11, 7)]:
        g[y][x] = 1
    return g


def to_image(grid):
    h = len(grid)
    w = len(grid[0])
    img = Image.new("L", (w, h), 255)  # 255 = white
    px = img.load()
    for y in range(h):
        for x in range(w):
            px[x, y] = 0 if grid[y][x] else 255  # 0 = black module
    return img


def main():
    glarge = make_large()
    gsmall = make_small()
    write_1bpp_bmp(glarge, "src/icon_large.bmp")
    write_1bpp_bmp(gsmall, "src/icon_small.bmp")

    # zoomed preview (large icon) for the user to eyeball
    prev = to_image(glarge).resize((32 * 12, 32 * 12), Image.NEAREST)
    prev.save("tools/icon_preview.png")
    print("wrote src/icon_large.bmp (32x32), src/icon_small.bmp (15x9), "
          "tools/icon_preview.png")


if __name__ == "__main__":
    main()
