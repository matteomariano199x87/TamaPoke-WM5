// Test della logica di gioco sul PC (Linux/Windows): g++ -std=c++98 ...
// Orologio simulato e file in una cartella temporanea.
#include "../pet.h"
#include "../dex_wm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static u32 g_ms = 1000;
static u32 g_rng = 12345;
static int g_sfx = 0;
static char g_dir[256] = "/tmp";

u32 plat_millis() { return g_ms; }
int plat_rand(int n) {
  g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5;
  return n > 0 ? (int)(g_rng % (u32)n) : 0;
}
void plat_sfx(int) { g_sfx++; }
static void path(char *o, const char *name) { snprintf(o, 300, "%s/%s", g_dir, name); }
bool plat_writeFile(const char *name, const void *buf, int n) {
  char p[300]; path(p, name);
  FILE *f = fopen(p, "wb"); if (!f) return false;
  bool ok = fwrite(buf, 1, n, f) == (size_t)n; fclose(f); return ok;
}
int plat_readFile(const char *name, void *buf, int maxn) {
  char p[300]; path(p, name);
  FILE *f = fopen(p, "rb"); if (!f) return -1;
  int n = (int)fread(buf, 1, maxn, f); fclose(f); return n;
}
bool plat_replaceFile(const char *tmp, const char *dst) {
  char a[300], b[300]; path(a, tmp); path(b, dst);
  remove(b); return rename(a, b) == 0;
}
void plat_deleteFile(const char *name) { char p[300]; path(p, name); remove(p); }

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static void advance(Pet &p, int minutes) {
  for (int i = 0; i < minutes; i++) { g_ms += 60000UL; p.update(g_ms); }
}

int main(int argc, char **argv) {
  if (argc > 1) strncpy(g_dir, argv[1], sizeof(g_dir) - 1);
  { Pet z; z.factoryReset(); }

  // 1) prima partita: scelta iniziale, uovo si schiude solo dopo la scelta
  Pet p; p.begin();
  CHECK(p.isEgg()); CHECK(p.awaitingStarter());
  advance(p, 10);
  CHECK(p.isEgg());                         // il tempo non corre durante la scelta
  p.chooseStarter(4);
  advance(p, 3);
  CHECK(!p.isEgg() && p.speciesId == 4);    // Charmander
  CHECK(p.isRegistered(4));

  // 2) cura costante fino al livello di evoluzione (16 -> ~15 ore)
  int mins = 0;
  while (!p.canEvolveNow() && mins < 60 * 40) {
    advance(p, 1); mins++;
    if (p.fullness < 60) p.feedBerry(0);
    if (p.joy < 60) p.play();
    if (p.hygiene < 60 || p.poops) p.clean();
    if (p.energy < 40) { p.toggleLight(); advance(p, 20); if (p.sleeping) p.toggleLight(); }
  }
  printf("pronto a evolvere dopo %d min, livello %u, errori %u\n", mins, p.level(), p.careMistakes);
  CHECK(p.canEvolveNow());
  CHECK(p.level() >= 16);
  p.evolve();
  CHECK(p.speciesId == 5 && p.prevSpeciesId == 4 && p.evolving());
  CHECK(p.isRegistered(5));

  // 3) salvataggio e ricarica
  p.rename("FIAMMA"); p.save();
  Pet q; q.begin();
  CHECK(q.speciesId == 5);
  CHECK(strcmp(q.nick, "FIAMMA") == 0);
  CHECK(q.ageMinutes == p.ageMinutes);
  CHECK(q.geneAtk == p.geneAtk && q.trSpe == p.trSpe);
  CHECK(memcmp(q.dexReg, p.dexReg, 19) == 0);

  // 4) file principale corrotto: ripiega sul temporaneo / uovo nuovo senza crash
  { u8 junk[40]; memset(junk, 0xAB, sizeof(junk)); plat_writeFile("tamapoke.sav", junk, 40); }
  Pet r; r.begin();
  CHECK(r.speciesId == -1 || r.speciesId >= 1);

  // 5) progressione offline (barre con pavimento, niente fuga)
  { Pet z; z.factoryReset(); }
  Pet s; s.begin(); s.chooseStarter(1); advance(s, 3);
  s.setClock(1000000);
  s.fullness = s.joy = s.energy = s.hygiene = 90;
  s.save();
  Pet t; t.begin();
  t.syncClock(1000000 + 8 * 3600);     // 8 ore dopo
  printf("offline 8h: food %u joy %u ene %u hyg %u poops %u eta' %lu\n",
         t.fullness, t.joy, t.energy, t.hygiene, t.poops, (unsigned long)t.ageMinutes);
  CHECK(t.fullness >= 15 && t.hygiene >= 15 && t.joy >= 15 && t.energy >= 15);
  CHECK(t.ageMinutes >= 8 * 60);
  CHECK(!t.canRunawayNow());

  // 6) fuga: tutto a zero per un'ora
  Pet u; u.begin();
  u.fullness = u.joy = u.energy = u.hygiene = 0; u.save();
  advance(u, 70);
  CHECK(u.canRunawayNow());
  u.startRunaway();
  CHECK(u.ceremony == CER_RUNAWAY);
  advance(u, 1); g_ms += CEREMONY_MS + 100; u.update(g_ms);
  CHECK(u.isEgg() && u.lastEnd == CER_RUNAWAY);

  // 7) distribuzione rarita' delle uova (>=25 registrati, ciclo senza fuga)
  { Pet z; z.factoryReset(); }
  Pet v; v.begin();
  for (int d = 1; d <= 40; d++) { v.chooseStarter((s16)d); advance(v, 3); v.newEgg(); }
  CHECK(v.registeredCount() >= 25);
  int rar[4] = {0,0,0,0};
  for (int i = 0; i < 4000; i++) { v.newEgg(); rar[v.eggRarity()]++; }
  printf("uova: comune %d raro %d leggendario %d (su 4000)\n", rar[1], rar[2], rar[3]);
  CHECK(rar[3] > 0 && rar[2] > rar[3] && rar[1] > rar[2]);

  { Pet z; z.factoryReset(); }
  printf(fails ? "\n%d test FALLITI\n" : "\nTutti i test passati\n", fails);
  return fails ? 1 : 0;
}
