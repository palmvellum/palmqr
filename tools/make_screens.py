#!/usr/bin/env python3
"""Render faithful Palm OS-style UI mockups for the README.

These are rendered previews of the real form layouts (coordinates mirror
src/palmqr.rcp), not device captures. The QR shown is a real code produced
by the app's own encoder (see tools/qrdump.c -> tools/sample_qr.txt)."""

import os
from PIL import Image, ImageDraw, ImageFont

S = 3                      # logical Palm pixel -> output pixel
W = H = 160 * S
BLACK, WHITE, GREY = (0, 0, 0), (255, 255, 255), (140, 140, 140)
OUT = "docs"

GENEVA = "/System/Library/Fonts/Geneva.ttf"


def font(px):
    return ImageFont.truetype(GENEVA, px * S)


F_TITLE = None  # set in main once fonts load


def new_screen():
    img = Image.new("RGB", (W, H), WHITE)
    return img, ImageDraw.Draw(img)


def title(d, text):
    d.text((4 * S, 1 * S), text, font=font(10), fill=BLACK)
    d.line((0, 15 * S, W, 15 * S), fill=BLACK, width=1)


def gsi(d):
    # tiny Graffiti-state indicator box, bottom-right silkscreen area
    x, y = 150 * S, 150 * S
    d.rectangle((x, y, x + 7 * S, y + 7 * S), outline=GREY)


def text_l(d, x, y, s, px=9, fill=BLACK):
    d.text((x * S, y * S), s, font=font(px), fill=fill)


def text_c(d, cx, y, s, px=9, fill=BLACK):
    f = font(px)
    w = d.textlength(s, font=f)
    d.text((cx * S - w / 2, y * S), s, font=f, fill=fill)


def field(d, lx, ly, fx, fw, label, value):
    text_l(d, lx, ly + 1, label)
    d.line((fx * S, (ly + 13) * S, (fx + fw) * S, (ly + 13) * S),
           fill=BLACK, width=1)
    if value:
        text_l(d, fx + 1, ly + 1, value)


def pushbtn(d, x, y, w, h, label, selected):
    bg, fg = (BLACK, WHITE) if selected else (WHITE, BLACK)
    d.rectangle((x * S, y * S, (x + w) * S, (y + h) * S), fill=bg, outline=BLACK)
    f = font(9)
    tw = d.textlength(label, font=f)
    d.text(((x + w / 2) * S - tw / 2, (y + 1) * S), label, font=f, fill=fg)


def button(d, cx, y, w, h, label):
    x0 = cx - w / 2
    d.rounded_rectangle((x0 * S, y * S, (x0 + w) * S, (y + h) * S),
                        radius=3 * S, outline=BLACK, width=1)
    text_c(d, cx, y + 2, label)


def screen_main():
    img, d = new_screen()
    title(d, "PalmQR Card")
    text_l(d, 4, 18, "Card:")
    labels = ["1", "2", "3", "4", "5"]
    for i, lb in enumerate(labels):
        pushbtn(d, 34 + i * 20, 17, 20, 13, lb, selected=(i == 0))
    field(d, 4, 36, 46, 110, "Name:", "Jane Chan")
    field(d, 4, 52, 46, 110, "Phone:", "+852 9123 4567")
    field(d, 4, 68, 46, 110, "Email:", "jane@tat.dev")
    field(d, 4, 84, 46, 110, "Org:", "TAT Living")
    button(d, 80, 108, 80, 14, "Generate QR")
    gsi(d)
    return img


def screen_qr():
    img, d = new_screen()
    title(d, "Scan with phone")
    # real QR from the app's encoder
    with open("tools/sample_qr.txt") as f:
        n = int(f.readline())
        grid = [f.readline().rstrip("\n") for _ in range(n)]
    quiet = 2
    total = n + quiet * 2
    area_top, area_bot = 16, 142
    mod = min(160 // total, (area_bot - area_top) // total)
    side = mod * total
    ox = (160 - side) // 2
    oy = area_top + (area_bot - area_top - side) // 2
    d.rectangle((ox * S, oy * S, (ox + side) * S, (oy + side) * S), fill=WHITE)
    for y in range(n):
        for x in range(n):
            if grid[y][x] == "1":
                px = (ox + (quiet + x) * mod) * S
                py = (oy + (quiet + y) * mod) * S
                d.rectangle((px, py, px + mod * S, py + mod * S), fill=BLACK)
    button(d, 80, 146, 40, 12, "Done")
    return img


def screen_memo():
    img, d = new_screen()
    title(d, "Memo -> QR")
    memos = ["Wifi: TATliving / cafe2026", "Shopping list",
             "Meeting notes 6/26", "Bank branch + hours",
             "Booking ref: HX48213", "Car plate & VIN",
             "Address - new office", "Recipe: lemon tart"]
    row_h = 11
    y = 18
    for i, m in enumerate(memos):
        if i == 0:                       # selected row inverted
            d.rectangle((2 * S, y * S, 158 * S, (y + row_h) * S), fill=BLACK)
            text_l(d, 4, y + 1, m, fill=WHITE)
        else:
            text_l(d, 4, y + 1, m)
        y += row_h
    button(d, 80, 146, 44, 12, "Cancel")
    return img


def main():
    os.makedirs(OUT, exist_ok=True)
    screen_main().save(f"{OUT}/screen-main.png")
    screen_qr().save(f"{OUT}/screen-qr.png")
    screen_memo().save(f"{OUT}/screen-memo.png")
    print(f"wrote {OUT}/screen-main.png, screen-qr.png, screen-memo.png")


if __name__ == "__main__":
    main()
