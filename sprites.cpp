#include "sprites.h"
#include <stdlib.h>
#include <string.h>

PmdMon::PmdMon() : loaded(false), palCount(0), blob(0) {
  memset(pal, 0, sizeof(pal));
  memset(acts, 0, sizeof(acts));
}

PmdMon::~PmdMon() { unload(); }

void PmdMon::unload() {
  if (blob) { free(blob); blob = 0; }
  memset(acts, 0, sizeof(acts));
  loaded = false;
  palCount = 0;
}

bool PmdMon::parse(u8 *data, u32 size) {
  unload();
  blob = data;
  if (!blob || size < 7 || memcmp(blob, "TPK2", 4) != 0) { unload(); return false; }

  u8 nActs = blob[4];
  palCount = (u16)(blob[5] | (blob[6] << 8));
  if (palCount > 256 || 7UL + palCount * 2UL > size) { unload(); return false; }
  for (int i = 0; i < palCount; i++)
    pal[i] = (u16)(blob[7 + i * 2] | (blob[8 + i * 2] << 8));

  const u8 *p = blob + 7 + palCount * 2;
  const u8 *end = blob + size;
  for (u8 i = 0; i < nActs && p + 4 <= end; i++) {
    u8 id = p[0], w = p[1], h = p[2], nf = p[3];
    p += 4;
    if (id >= PMD_NACTS || nf > 24) { unload(); return false; }
    u32 bytes = (u32)nf * 2 + (u32)w * h * nf;
    if (w == 0 || h == 0 || nf == 0 || (u32)(end - p) < bytes) { unload(); return false; }
    PmdAct &a = acts[id];
    a.w = w; a.h = h; a.frames = nf;
    for (u8 k = 0; k < nf; k++) {
      a.ms[k] = (u16)(p[0] | (p[1] << 8));
      if (a.ms[k] == 0) a.ms[k] = 100;   // mai 0: pmdFrameAt non avanzerebbe
      p += 2;
    }
    a.data = p;
    p += (u32)w * h * nf;
    // riga piu' bassa con contenuto in qualsiasi frame: ancoraggio ai piedi
    u8 base = 1;
    for (u8 f = 0; f < nf; f++) {
      const u8 *fr = a.data + (u32)f * w * h;
      for (int r = h - 1; r >= 0; r--) {
        bool any = false;
        for (int c = 0; c < w && !any; c++)
          if (fr[r * w + c] != 0xFF) any = true;
        if (any) { if (r + 1 > base) base = (u8)(r + 1); break; }
      }
    }
    a.base = base;
  }
  loaded = true;
  return true;
}

u32 pmdActTotalMs(const PmdAct &a) {
  u32 t = 0;
  for (u8 i = 0; i < a.frames; i++) t += a.ms[i];
  return t ? t : 100;
}

u8 pmdFrameAt(const PmdAct &a, u32 t, bool loop) {
  if (!a.frames) return 0;
  u32 total = pmdActTotalMs(a);
  if (!loop && t >= total) return (u8)(a.frames - 1);
  t %= total;
  u8 i = 0;
  for (u8 guard = 0; guard < a.frames && t >= a.ms[i]; guard++) {
    t -= a.ms[i];
    i = (u8)((i + 1) % a.frames);
  }
  return i;
}

void Thumbs::unload() {
  if (data) { free(data); data = 0; }
  loaded = false; count = 0; size = 0;
}

bool Thumbs::parse(u8 *d, u32 sz) {
  unload();
  data = d;
  if (!data || sz < 10 || memcmp(data, "TPTH", 4) != 0) { unload(); return false; }
  count = (u16)(data[4] | (data[5] << 8));
  if (6UL + 4UL * count > sz) { unload(); return false; }
  size = sz;
  loaded = true;
  return true;
}

const u8 *Thumbs::get(int dex) const {
  if (!loaded || dex < 1 || dex > count) return 0;
  const u8 *o = data + 6 + 4 * (dex - 1);
  u32 off = (u32)o[0] | ((u32)o[1] << 8) | ((u32)o[2] << 16) | ((u32)o[3] << 24);
  if (off > size - 3) return 0;
  u32 need = 3 + (u32)data[off + 2] * 2 + (u32)data[off] * data[off + 1];
  if (need > size || off > size - need) return 0;
  return data + off;
}
