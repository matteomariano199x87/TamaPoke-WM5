// Verifica il parser sprite su tutti i .bin veri di TamaPoke: g++ -std=c++98 ...
#include "../sprites.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static u8 *readAll(const char *p, u32 *n) {
  FILE *f = fopen(p, "rb"); if (!f) return 0;
  fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
  u8 *b = (u8 *)malloc(sz); if (fread(b, 1, sz, f) != (size_t)sz) { fclose(f); free(b); return 0; }
  fclose(f); *n = (u32)sz; return b;
}

int main(int argc, char **argv) {
  if (argc < 2) { printf("uso: test_sprites cartella_mons\n"); return 2; }
  int bad = 0, ok = 0; u32 maxSize = 0; int noIdle = 0;
  for (int shiny = 0; shiny < 2; shiny++) for (int d = 1; d <= 151; d++) {
    char p[400]; snprintf(p, sizeof(p), "%s/p%s%03d.bin", argv[1], shiny ? "s" : "", d);
    u32 n; u8 *b = readAll(p, &n);
    if (!b) { printf("manca %s\n", p); bad++; continue; }
    if (n > maxSize) maxSize = n;
    PmdMon m;
    if (!m.parse(b, n)) { printf("parse KO %s\n", p); bad++; continue; }
    if (!m.has(PMD_IDLE)) { noIdle++; }
    // ogni frame deve restare dentro il blob e pmdFrameAt entro i limiti
    for (int a = 0; a < PMD_NACTS; a++) if (m.has(a)) {
      for (u32 t = 0; t < 5000; t += 37) { u8 f = pmdFrameAt(m.acts[a], t, true); if (f >= m.acts[a].frames) bad++; }
    }
    ok++;
  }
  char p[400]; snprintf(p, sizeof(p), "%s/thumbs.bin", argv[1]);
  u32 n; u8 *b = readAll(p, &n); Thumbs t; int tk = 0;
  if (b && t.parse(b, n)) for (int d = 1; d <= 151; d++) if (t.get(d)) tk++;
  printf("sprite ok %d, errori %d, senza idle %d, max %u byte, miniature %d/151\n", ok, bad, noIdle, maxSize, tk);
  return (bad || tk != 151) ? 1 : 0;
}
