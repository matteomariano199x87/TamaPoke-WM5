#!/usr/bin/env python3
"""Genera dex_wm.h (tabella specie C++03 per Windows Mobile) da dex.h di TamaPoke.

  python gen_dex_wm.py percorso/TamaPoke/dex.h ../dex_wm.h
"""
import re
import sys

src = open(sys.argv[1], encoding='utf-8').read()
dst = sys.argv[2]

m = re.search(r'static const DexEntry DEX_TBL\[DEX_COUNT \+ 1\] = \{(.*?)\n\};', src, re.S)
if not m:
    sys.exit('DEX_TBL non trovata')
rows = re.findall(
    r'\{ "([^"]*)", (\d+), (\d+), (R_\w+|\d+), (0x[0-9A-Fa-f]+), '
    r'(\d+), (\d+), (\d+), (\d+), (\d+) \}', m.group(1))
if len(rows) != 152:
    sys.exit('attese 152 righe (0..151), trovate %d' % len(rows))

out = []
out.append('// GENERATO da tools/gen_dex_wm.py a partire da dex.h di TamaPoke - non modificare\n')
out.append('#ifndef DEX_WM_H\n#define DEX_WM_H\n\n')
out.append('#define DEX_COUNT 151\n#define DEX_EEVEE 133\n\n')
out.append('enum { R_EVO = 0, R_COMUN, R_RARO, R_LEGENDARIO };\n\n')
out.append('struct DexEntry {\n  const char *name;\n  unsigned char evolvesTo;\n'
           '  unsigned char evolveLevel;\n  unsigned char rarity;\n  unsigned short accent;\n'
           '  unsigned char bHp, bAtk, bDef, bSpe;\n  unsigned char biome;\n};\n\n')
out.append('static const DexEntry DEX_TBL[DEX_COUNT + 1] = {\n')
for r in rows:
    r = list(r)
    r[0] = r[0].replace('NIDORAN H', 'NIDORAN F')  # H = hembra (spagnolo)
    out.append('  { "%s", %s, %s, %s, %s, %s, %s, %s, %s, %s },\n' % tuple(r))
out.append('};\n\n')
out.append('static const short CLASSIC_DEX[] = { 1, 4, 7, 25, 133 };\n')
out.append('#define NUM_CLASSIC_DEX 5\n\n#endif\n')
open(dst, 'w', encoding='ascii').write(''.join(out))
print('scritto', dst)
