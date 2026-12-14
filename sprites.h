// Sprite PMD (formato TPK2 di TamaPoke) e miniature (thumbs.bin / TPTH).
// Il parsing e' indipendente dalla piattaforma (testato sul PC con i .bin veri).
#ifndef TP_SPRITES_H
#define TP_SPRITES_H

#include "types.h"

enum {
  PMD_IDLE = 0, PMD_WALKL, PMD_WALKR, PMD_SLEEP, PMD_EAT, PMD_HURT,
  PMD_ATTACK, PMD_POSE, PMD_HOP, PMD_NOD, PMD_BREATH, PMD_SIT,
  PMD_NACTS
};

struct PmdAct {
  u8 w, h, frames;
  u8 base;          // riga+1 del pixel piu' basso (ancoraggio ai piedi)
  u16 ms[24];
  const u8 *data;   // frames * w * h indici nel blob
};

struct PmdMon {
  bool loaded;
  u16 palCount;
  u16 pal[256];
  u8 *blob;         // allocato con malloc(); il PmdMon ne diventa proprietario
  PmdAct acts[PMD_NACTS];

  PmdMon();
  ~PmdMon();
  bool parse(u8 *data, u32 size);   // prende possesso di `data` (anche se fallisce)
  void unload();
  bool has(int a) const { return loaded && a >= 0 && a < PMD_NACTS && acts[a].frames > 0; }

private:
  PmdMon(const PmdMon &);
  PmdMon &operator=(const PmdMon &);
};

u32 pmdActTotalMs(const PmdAct &a);
u8  pmdFrameAt(const PmdAct &a, u32 t, bool loop);

// miniature: 'TPTH', u16 count, u32 offset[count]; per ogni voce: w, h, palCount,
// pal[palCount] (u16 LE RGB565), indici w*h
struct Thumbs {
  bool loaded;
  u8 *data;
  u32 size;
  u16 count;
  Thumbs() : loaded(false), data(0), size(0), count(0) {}
  ~Thumbs() { unload(); }
  bool parse(u8 *d, u32 sz);        // prende possesso di `d`
  void unload();
  // restituisce w,h,palCount,pal,indici oppure NULL
  const u8 *get(int dex) const;
private:
  Thumbs(const Thumbs &);
  Thumbs &operator=(const Thumbs &);
};

inline u16 thumbPal(const u8 *t, int i) { return (u16)(t[3 + i * 2] | (t[4 + i * 2] << 8)); }

#endif
