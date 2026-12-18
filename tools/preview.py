"""Draws what the 128x128 OLED shows, using the same font and layout as the sketch.
Usage: python tools/preview.py out.png   (needs Pillow)"""
import re, sys
from PIL import Image, ImageDraw

SRC = __file__.rsplit('/', 2)[0] + '/additional_display/font_roboto_mono_light_16.h'
src = open(SRC).read()
bmp = [int(x, 16) for x in re.findall(r'0x([0-9A-Fa-f]{2})', src.split('Glyphs[]')[0])]
glyphs = [tuple(map(int, g)) for g in re.findall(r'\{\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+),\s*(-?\d+),\s*(-?\d+)\s*\}', src)]

W = H = 128
SCALE = 4
img = Image.new('RGB', (W, H), 'black')
px = img.load()
WHITE, RED, GREY = (255, 255, 255), (255, 0, 0), (123, 125, 123)

def pset(x, y, c):
    if 0 <= x < W and 0 <= y < H: px[x, y] = c

def big_text(x, y, s, c):
    for ch in s:
        off, w, h, adv, xo, yo = glyphs[ord(ch) - 0x20]
        bit = 0
        for yy in range(h):
            for xx in range(w):
                if bmp[off + bit // 8] & (0x80 >> (bit % 8)): pset(x + xo + xx, y + yo + yy, c)
                bit += 1
        x += adv

# 5x7 classic GFX font, only the characters the labels use
F57 = {}
def small_text(x, y, s, c):
    d = ImageDraw.Draw(img)
    d.text((x, y - 1), s, fill=c)

def circle(cx, cy, r, c):
    d = ImageDraw.Draw(img); d.ellipse((cx - r, cy - r, cx + r, cy + r), outline=c)

TILES = [("COOLANT", "92", "temp", WHITE), ("AFR", "14.7", None, WHITE),
         ("EGT", "812", "temp", WHITE), ("VOLTAGE", "11.6", "V", RED),
         ("OIL TEMP", "104", "temp", WHITE), ("OIL PRESS", "3.4", "bar", WHITE),
         ("TIMING", "12", "deg", WHITE), ("LAMBDA", "0.98", None, WHITE)]
UW = {None: 0, 'temp': 16, 'deg': 6, 'V': 11, 'bar': 18}

d = ImageDraw.Draw(img)
d.line((64, 0, 64, 127), WHITE); [d.line((0, y, 127, y), WHITE) for y in (32, 64, 96)]
for i, (label, text, unit, col) in enumerate(TILES):
    x0, y0 = (i % 2) * 64, (i // 2) * 32
    small_text(x0 + (64 - len(label) * 6) // 2, y0 + 22, label, GREY)
    uw = UW[unit]; tw = len(text) * 11
    x = x0 + (64 - (tw + (uw + 1 if uw else 0))) // 2; base = y0 + 17
    big_text(x, base, text, col)
    ux = x + tw + 1
    if unit in ('temp', 'deg'):
        circle(ux + 2, base - 10, 2, col)
        if unit == 'temp': big_text(ux + 5, base, 'C', col)
    elif unit == 'V': big_text(ux, base, 'V', col)
    elif unit == 'bar': small_text(ux, base - 7, 'bar', col)

img.resize((W * SCALE, H * SCALE), Image.NEAREST).save(sys.argv[1] if len(sys.argv) > 1 else 'preview.png')
