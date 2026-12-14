#!/usr/bin/env python3
# raw RGB565 + testi -> PNG (ingrandito x2) per controllo visivo
import glob, os, sys
from PIL import Image, ImageDraw, ImageFont
d = sys.argv[1]
fonts = {}
def font(h):
    if h not in fonts:
        fonts[h] = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', max(8, int(h * 0.78)))
    return fonts[h]
for raw in sorted(glob.glob(os.path.join(d, '*.raw'))):
    b = open(raw, 'rb').read()
    im = Image.new('RGB', (240, 320))
    px = im.load()
    for i in range(240 * 320):
        v = b[2 * i] | (b[2 * i + 1] << 8)
        px[i % 240, i // 240] = (((v >> 11) & 31) << 3, ((v >> 5) & 63) << 2, (v & 31) << 3)
    dr = ImageDraw.Draw(im)
    for line in open(raw[:-4] + '.txt', encoding='utf-8'):
        x, y, h, col, s = line.rstrip('\n').split('\t', 4)
        c = int(col); rgb = (c & 255, (c >> 8) & 255, (c >> 16) & 255)
        dr.text((int(x), int(y)), s, fill=rgb, font=font(int(h)))
    im.save(raw[:-4] + '.png')
print('ok')
