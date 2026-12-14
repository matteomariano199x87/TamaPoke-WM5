#!/usr/bin/env python3
"""Prepara la cartella 'mons' (sprite) da copiare accanto a TamaPokeWM.exe.

Origine: il repository socquique/TamaPoke (cartella tools/sdcard/mons).
  git clone https://github.com/socquique/TamaPoke
  python prepara_sprite.py TamaPoke/tools/sdcard/mons  dist/mons
  python prepara_sprite.py TamaPoke/tools/sdcard/mons  dist/mons --no-shiny   # ~20 MB invece di ~41

Copia pNNN.bin (e psNNN.bin shiny) + thumbs.bin e controlla che siano validi.
"""
import os
import shutil
import struct
import sys

if len(sys.argv) < 3:
    sys.exit(__doc__)
src, dst = sys.argv[1], sys.argv[2]
shiny = '--no-shiny' not in sys.argv
os.makedirs(dst, exist_ok=True)

ok = bad = 0
total = 0
for n in range(1, 152):
    for pre in (('p', 'ps') if shiny else ('p',)):
        name = '%s%03d.bin' % (pre, n)
        s = os.path.join(src, name)
        if not os.path.exists(s):
            if pre == 'p':
                print('MANCA', name); bad += 1
            continue
        with open(s, 'rb') as f:
            head = f.read(4)
        if head != b'TPK2':
            print('NON VALIDO', name); bad += 1
            continue
        shutil.copyfile(s, os.path.join(dst, name))
        total += os.path.getsize(s)
        ok += 1

t = os.path.join(src, 'thumbs.bin')
if os.path.exists(t) and open(t, 'rb').read(4) == b'TPTH':
    shutil.copyfile(t, os.path.join(dst, 'thumbs.bin'))
    total += os.path.getsize(t)
    print('thumbs.bin copiato')
else:
    print('ATTENZIONE: thumbs.bin mancante (il Pokedex non avra\' miniature)')
    bad += 1

print('%d sprite copiati, %.1f MB, problemi: %d' % (ok, total / 1e6, bad))
sys.exit(1 if bad else 0)
