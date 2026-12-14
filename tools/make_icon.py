#!/usr/bin/env python3
"""Genera tamapoke.ico (16x16, 32x32, 48x48; BMP 24 bit + maschera, compatibile con
il compilatore di risorse di VS2008 / Windows CE). Uso: python make_icon.py [uscita.ico]"""
import struct
import sys
from PIL import Image, ImageDraw

def draw(size):
    S = 512
    im = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    # sfondo: quadrato arrotondato con sfumatura verticale
    bg = Image.new('RGBA', (S, S))
    px = bg.load()
    for y in range(S):
        t = y / (S - 1)
        c = (int(60 + (28 - 60) * t), int(150 + (70 - 150) * t), int(235 + (150 - 235) * t), 255)
        for x in range(S):
            px[x, y] = c
    mask = Image.new('L', (S, S), 0)
    ImageDraw.Draw(mask).rounded_rectangle((8, 8, S - 9, S - 9), radius=110, fill=255)
    im.paste(bg, (0, 0), mask)
    def blend(shape, box, fill, **kw):
        # disegna su un livello a parte e lo compone (alpha vero, non sovrascritto)
        nonlocal im
        lay = Image.new('RGBA', (S, S), (0, 0, 0, 0))
        getattr(ImageDraw.Draw(lay), shape)(box, fill=fill, **kw)
        # il riflesso resta dentro la forma del bottone
        a = lay.getchannel('A')
        lay.putalpha(Image.composite(a, Image.new('L', (S, S), 0), mask))
        im = Image.alpha_composite(im, lay)
    # riflesso e ombra
    blend('rounded_rectangle', (28, 28, S - 29, 190), (255, 255, 255, 40), radius=100)
    blend('ellipse', (120, 408, 392, 462), (10, 30, 70, 170))
    d = ImageDraw.Draw(im)
    # uovo
    cx, cy = 256, 252
    d.ellipse((cx - 128, cy - 168, cx + 128, cy + 168), fill=(250, 244, 226, 255),
              outline=(120, 90, 60, 255), width=14)
    # macchie
    for (x, y, rx, ry) in ((218, 176, 30, 24), (298, 244, 34, 28), (210, 316, 26, 21)):
        d.ellipse((x - rx, y - ry, x + rx, y + ry), fill=(214, 90, 70, 255))
    # crepa a zig-zag
    d.line([(168, 150), (212, 196), (190, 226), (240, 262)], fill=(120, 90, 60, 255), width=12, joint='curve')
    # luce sull'uovo
    d.ellipse((190, 108, 232, 150), fill=(255, 255, 255, 255))
    # cuoricino
    hx, hy = 396, 112
    d.ellipse((hx - 34, hy - 30, hx + 2, hy + 6), fill=(255, 96, 140, 255))
    d.ellipse((hx - 2, hy - 30, hx + 34, hy + 6), fill=(255, 96, 140, 255))
    d.polygon([(hx - 33, hy - 4), (hx + 33, hy - 4), (hx, hy + 38)], fill=(255, 96, 140, 255))
    return im.resize((size, size), Image.LANCZOS)

def dib(img):
    w, h = img.size
    px = img.load()
    xor = bytearray()
    andm = bytearray()
    row_and = ((w + 31) // 32) * 4
    for y in range(h - 1, -1, -1):          # bottom-up
        bits = bytearray(row_and)
        for x in range(w):
            r, g, b, a = px[x, y]
            if a < 128:
                bits[x // 8] |= 0x80 >> (x % 8)
                xor += b'\x00\x00\x00'
            else:
                xor += bytes((b, g, r))
        pad = (-(w * 3)) % 4
        xor += b'\x00' * pad
        andm += bits
    hdr = struct.pack('<IiiHHIIiiII', 40, w, h * 2, 1, 24, 0, len(xor) + len(andm), 0, 0, 0, 0)
    return hdr + bytes(xor) + bytes(andm)

sizes = (48, 32, 16)
out = sys.argv[1] if len(sys.argv) > 1 else 'tamapoke.ico'
imgs = [dib(draw(s)) for s in sizes]
off = 6 + 16 * len(sizes)
data = struct.pack('<HHH', 0, 1, len(sizes))
for s, b in zip(sizes, imgs):
    data += struct.pack('<BBBBHHII', s, s, 0, 0, 1, 24, len(b), off)
    off += len(b)
open(out, 'wb').write(data + b''.join(imgs))
print('scritto', out, off, 'byte')
