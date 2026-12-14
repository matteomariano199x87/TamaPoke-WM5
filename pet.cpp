// Logica di gioco di TamaPoke per Windows Mobile (C++03).
// Derivata da pet.cpp di socquique/TamaPoke (MIT).
#include "pet.h"
#include "dex_wm.h"
#include <string.h>

#define SAVE_FILE "tamapoke.sav"
#define SAVE_TMP  "tamapoke.sav.tmp"
#define SAVE_MAGIC 0x4D575054UL   // "TPWM"
#define SAVE_VER 1

Pet::Pet() {
  fullness = 80; joy = 80; energy = 80; hygiene = 100;
  poops = 0; weight = 0;
  geneAtk = geneDef = geneSpe = 100;
  trAtk = trDef = trSpe = 0;
  berryKnown = false; shiny = false;
  ageMinutes = 0;
  speciesId = -1; prevSpeciesId = -1;
  careMistakes = 0; sleeping = false;
  lastSeenEpoch = 0; ceremony = CER_NONE; lastEnd = CER_NONE;
  memset(dexReg, 0, sizeof(dexReg));
  memset(dexShinyReg, 0, sizeof(dexShinyReg));
  streak = bestStreak = 0; lastCareDay = 0; bond = 0;
  nick[0] = 0;
  medals = totalMedals = 0; newMedal = 0; lastMilestone = 0;
  gameHi = strHi = 0;
  lastTick = 0; eatUntil = heartUntil = evolveUntil = 0;
  eggTarget = 1; eggShiny = false; eggTaps = 0;
  mistakeCooldown = 0; ticksSinceSave = 0; pendingSave = false;
  evoDeclinedLv = 0; farDeclinedAge = 0; starterPick = false;
  neglectTicks = 0; goodTicks = 0; ceremonyUntil = 0;
  bondToday = 0; medalUntil = 0; milestoneUntil = 0;
}

void Pet::begin() {
  if (!load()) newEgg();
  lastTick = plat_millis();
}

void Pet::factoryReset() {
  plat_deleteFile(SAVE_FILE);
  plat_deleteFile(SAVE_TMP);
}

void Pet::newEgg() {
  ceremony = CER_NONE;
  neglectTicks = 0;
  weight = 0;
  speciesId = -1;
  prevSpeciesId = -1;
  eggTarget = pickEggSpecies();
  starterPick = (registeredCount() == 0);   // prima partita: scelta dell'iniziale
  // shiny: 1/48 base, meglio con addio e con serie/legame alti
  int shinyBase = (lastEnd == CER_FAREWELL ? 24 : 48) - careBonus();
  if (shinyBase < 8) shinyBase = 8;
  eggShiny = (plat_rand(shinyBase) == 0);
  eggTaps = 0;
  fullness = 80;
  joy = 80;
  energy = 80;
  hygiene = 100;
  poops = 0;
  ageMinutes = 0;
  careMistakes = 0;
  mistakeCooldown = 0;
  sleeping = false;
  save();
}

// progressione offline: barre giu' con pavimento a 15 (torna affamato, non morto)
static u8 dropTo(u8 v, u8 d, u8 fl) {
  if (v <= fl) return v;
  return (u8)((v - fl > d) ? v - d : fl);
}

void Pet::setClock(u32 nowEpoch) {
  lastSeenEpoch = nowEpoch;
  if (nowEpoch) save();
}

void Pet::advanceMinutes(u32 mins) {
  if (mins == 0 || ceremony != CER_NONE || starterPick) return;
  if (mins > 14UL * 24 * 60) mins = 14UL * 24 * 60;   // massimo 2 settimane

  for (u32 i = 0; i < mins; i++) {
    ageMinutes++;
    if (isEgg()) {
      if (ageMinutes >= 3) hatch();   // schiude mentre eri via
      continue;
    }
    if (sleeping) {
      energy = clamp100(energy + 6);
      if (ageMinutes % 2 == 0) {
        fullness = dropTo(fullness, 1, 30);
        joy = dropTo(joy, 1, 35);
      }
      if (ageMinutes % 3 == 0) hygiene = dropTo(hygiene, 1, 45);
      continue;
    }
    fullness = dropTo(fullness, 2, 15);
    energy = dropTo(energy, 1, 15);
    hygiene = dropTo(hygiene, 1, 15);
    joy = dropTo(joy, 1, 15);
  }
  if (!isEgg() && !sleeping) {
    u32 p = poops + mins / 240;
    poops = p > 3 ? 3 : (u8)p;
  }
  // l'evoluzione NON si applica offline: resta pronta e la attiva l'utente
  save();
}

void Pet::syncClock(u32 nowEpoch) {
  u32 seen = lastSeenEpoch;   // ultima ora salvata (caricata da file)
  lastSeenEpoch = nowEpoch;
  if (nowEpoch == 0) return;
  u32 mins = (seen && nowEpoch > seen) ? (nowEpoch - seen) / 60 : 0;
  if (mins < 2 || ceremony != CER_NONE || starterPick) {
    save();
    return;
  }
  advanceMinutes(mins);
}

void Pet::update(u32 nowMs) {
  // fine cerimonia: la creatura se ne va e resta un uovo nuovo
  if (ceremony != CER_NONE && !timeLeft(ceremonyUntil)) {
    newEgg();
    return;
  }
  while (nowMs - lastTick >= PET_TICK_MS) {
    lastTick += PET_TICK_MS;
    tick();
  }
}

void Pet::tick() {
  if (ceremony != CER_NONE) return;
  if (starterPick) return;   // la partita non parte finche' non scegli l'iniziale
  ageMinutes++;

  if (isEgg()) {
    if (ageMinutes >= 3) hatch();
    return;
  }

  // il sonno e' riposo: energia su, bisogni giu' molto piu' lenti e con pavimento
  if (sleeping) {
    energy = clamp100(energy + 6);
    if (weight > 0 && ageMinutes % 3 == 0) weight--;
    if (ageMinutes % 2 == 0) {
      fullness = dropTo(fullness, 1, 30);
      joy = dropTo(joy, 1, 35);
    }
    if (ageMinutes % 3 == 0) hygiene = dropTo(hygiene, 1, 45);
    checkMedals();
    if (++ticksSinceSave >= 5) pendingSave = true;
    return;
  }

  if (ageMinutes % MINUTES_PER_LEVEL == 0) plat_sfx(SFX_LEVEL);

  fullness = clamp100(fullness - 2);
  energy = clamp100(energy - 1);
  if (fullness > 40 && poops < 3 && plat_rand(100) < 15) poops++;

  hygiene = clamp100(hygiene - 1 - 4 * poops);
  if (weight > 50) energy = clamp100(energy - 1);
  if (weight > 0 && ageMinutes % 3 == 0) weight--;

  // disciplina: 12 h di fila ben curato = +1 DEF
  if (lowestStat() >= 40) {
    if (++goodTicks >= 720) {
      goodTicks = 0;
      if (trDef < 100) trDef++;
    }
  } else {
    goodTicks = 0;
  }

  int dJoy = -1;
  if (fullness < 30) dJoy -= 2;
  if (hygiene < 30) dJoy -= 2;
  joy = clamp100(joy + dJoy);

  // trascuratezza: una statistica a terra conta come errore (con attesa)
  if (mistakeCooldown > 0) mistakeCooldown--;
  if (lowestStat() <= 10 && mistakeCooldown == 0) {
    careMistakes++;
    mistakeCooldown = 60;
    if (bond > 1) bond--;
  }

  checkMedals();

  // abbandono totale: tutto a zero per un'ora = pronto alla fuga
  if (fullness == 0 && joy == 0 && energy == 0 && hygiene == 0) {
    if (neglectTicks < RUNAWAY_TICKS) neglectTicks++;
  } else {
    neglectTicks = 0;
  }

  if (++ticksSinceSave >= 5) pendingSave = true;
}

void Pet::flushSave() {
  if (pendingSave) save();
}

bool Pet::lineHasUnregistered(s16 base) const {
  s16 cur = base;
  for (int guard = 0; cur >= 1 && cur <= 151 && guard < 6; guard++) {
    if (!isRegistered(cur)) return true;
    if (cur == DEX_EEVEE) {
      for (s16 b = 134; b <= 136; b++)
        if (!isRegistered(b)) return true;
      return false;
    }
    cur = DEX_TBL[cur].evolvesTo;
  }
  return false;
}

u8 Pet::eggRarity() const {
  return (eggTarget >= 1 && eggTarget <= 151) ? DEX_TBL[eggTarget].rarity : (u8)R_COMUN;
}

s16 Pet::pickEggSpecies() {
  if (registeredCount() == 0) {
    return CLASSIC_DEX[plat_rand(NUM_CLASSIC_DEX)];
  }

  int tier = R_COMUN;
  if (lastEnd != CER_RUNAWAY) {
    bool blessed = (lastEnd == CER_FAREWELL);
    int rare = (blessed ? 45 : 27) + careBonus();
    int leg = (registeredCount() >= 25) ? (blessed ? 10 : 3) + careBonus() / 3 : 0;
    int r = plat_rand(100);
    if (r < leg) tier = R_LEGENDARIO;
    else if (r < leg + rare) tier = R_RARO;
  }

  for (int pass = 0; pass < 2; pass++) {
    for (int t = tier; t >= R_COMUN; t--) {
      s16 cand[80];
      int n = 0;
      for (s16 d = 1; d <= 151 && n < 80; d++) {
        if (DEX_TBL[d].rarity != t) continue;
        if (pass == 0 && !lineHasUnregistered(d)) continue;
        cand[n++] = d;
      }
      if (n > 0) return cand[plat_rand(n)];
    }
  }
  return CLASSIC_DEX[plat_rand(NUM_CLASSIC_DEX)];
}

void Pet::registerSpecies(s16 dex) {
  if (dex < 1 || dex > 151) return;
  dexReg[(dex - 1) >> 3] |= (u8)(1 << ((dex - 1) & 7));
  if (shiny) dexShinyReg[(dex - 1) >> 3] |= (u8)(1 << ((dex - 1) & 7));
}

int Pet::careBonus() const {
  int s = streak > 30 ? 30 : streak;
  return s / 3 + bond / 25;
}

void Pet::registerCare() {
  if (isEgg() || ceremony != CER_NONE) return;
  u32 d = today();
  if (d == 0 || d == lastCareDay) return;
  if (lastCareDay == 0 || d == lastCareDay + 1) {
    streak++;
  } else {
    streak = 1;
    lastMilestone = 0;
  }
  lastCareDay = d;
  bondToday = 0;
  if (streak > bestStreak) bestStreak = streak;
  bond = clamp100(bond + 4);
  u16 ms = (streak >= 100) ? 100 : (streak >= 30) ? 30
         : (streak >= 7)   ? 7   : (streak >= 3)  ? 3 : 0;
  if (ms > lastMilestone) {
    lastMilestone = ms;
    milestoneUntil = plat_millis() + 4500;
  }
  checkMedals();
  save();
}

void Pet::addBond(u8 amt) {
  if (bondToday >= 20) return;   // tetto giornaliero
  bond = clamp100(bond + amt);
  bondToday = (u8)(bondToday + amt);
}

void Pet::checkMedals() {
  if (isEgg()) return;
  u16 before = medals;
  if (level() >= 10) medals |= MED_LV10;
  if (level() >= 25) medals |= MED_LV25;
  if (level() >= 50) medals |= MED_LV50;
  if (berryKnown) medals |= MED_BERRY;
  if (streak >= 7) medals |= MED_STREAK7;
  if (bond >= 100) medals |= MED_BOND;
  if (DEX_TBL[speciesId].evolvesTo == 0) medals |= MED_FINAL;
  if (weight == 0 && level() >= 5 && careMistakes == 0) medals |= MED_FIT;
  u16 gained = (u16)(medals & ~before);
  if (gained) {
    for (u16 m = gained; m; m &= (u16)(m - 1)) totalMedals++;
    newMedal = gained;
    medalUntil = plat_millis() + 4000;
    if (!sleeping) plat_sfx(SFX_MEDAL);
    save();
  }
}

void Pet::rename(const char *name) {
  strncpy(nick, name, sizeof(nick) - 1);
  nick[sizeof(nick) - 1] = 0;
  save();
}

static u16 calcStat(u8 base, u8 gene, u16 lvl, u8 tr) {
  return (u16)((u16)base * gene / 100 + lvl + tr);
}

u16 Pet::atkStat() const {
  return isEgg() ? 0 : calcStat(DEX_TBL[speciesId].bAtk, geneAtk, level(), trAtk);
}
u16 Pet::defStat() const {
  return isEgg() ? 0 : calcStat(DEX_TBL[speciesId].bDef, geneDef, level(), trDef);
}
u16 Pet::speStat() const {
  return isEgg() ? 0 : calcStat(DEX_TBL[speciesId].bSpe, geneSpe, level(), trSpe);
}

void Pet::tradeStats(const TradeOffer &o, u16 *atk, u16 *def, u16 *spe) {
  u16 lv = tradeLevel(o);
  const DexEntry &d = DEX_TBL[o.species];
  *atk = calcStat(d.bAtk, o.geneAtk, lv, o.trAtk);
  *def = calcStat(d.bDef, o.geneDef, lv, o.trDef);
  *spe = calcStat(d.bSpe, o.geneSpe, lv, o.trSpe);
}

void Pet::tradeExport(TradeOffer &o) const {
  memset(&o, 0, sizeof(o));
  o.species = speciesId; o.shiny = shiny ? 1 : 0; o.ageMinutes = ageMinutes;
  memcpy(o.nick, nick, 12); o.nick[11] = 0;
  o.berryKnown = berryKnown ? 1 : 0; o.weight = weight;
  o.geneAtk = geneAtk; o.geneDef = geneDef; o.geneSpe = geneSpe;
  o.trAtk = trAtk; o.trDef = trDef; o.trSpe = trSpe;
  o.bond = bond; o.careMistakes = careMistakes;
  o.fullness = fullness; o.joy = joy; o.energy = energy; o.hygiene = hygiene;
}

void Pet::tradeImport(const TradeOffer &o) {
  prevSpeciesId = o.species;
  speciesId = o.species; shiny = o.shiny != 0; ageMinutes = o.ageMinutes;
  memcpy(nick, o.nick, 12); nick[11] = 0;
  berryKnown = o.berryKnown != 0; weight = o.weight;
  geneAtk = o.geneAtk; geneDef = o.geneDef; geneSpe = o.geneSpe;
  trAtk = o.trAtk; trDef = o.trDef; trSpe = o.trSpe;
  careMistakes = o.careMistakes;
  fullness = o.fullness; joy = o.joy; energy = o.energy; hygiene = o.hygiene;
  bond = o.bond > 20 ? 20 : o.bond;       // con un nuovo allenatore il legame riparte
  // stato nuovo: sveglio, pulito, senza cerimonie ne' animazioni in corso
  sleeping = false; poops = 0; ceremony = CER_NONE;
  eatUntil = heartUntil = evolveUntil = 0;
  eggTaps = 0; neglectTicks = 0; goodTicks = 0; mistakeCooldown = 0;
  evoDeclinedLv = 0; farDeclinedAge = 0;
  registerSpecies(speciesId);               // entra nel Pokedex (anche shiny)
  save();
}

u16 Pet::registeredCount() const {
  u16 n = 0;
  for (int i = 1; i <= 151; i++)
    if (isRegistered((s16)i)) n++;
  return n;
}

bool Pet::canFarewellNow() const {
  return !isEgg() && !sleeping && ceremony == CER_NONE &&
         DEX_TBL[speciesId].evolvesTo == 0 && ageMinutes >= FAREWELL_AGE_MIN;
}

bool Pet::canRunawayNow() const {
  return !isEgg() && !sleeping && ceremony == CER_NONE && neglectTicks >= RUNAWAY_TICKS;
}

void Pet::startFarewell() {
  if (isEgg() || ceremony != CER_NONE) return;
  lastEnd = CER_FAREWELL;
  ceremony = CER_FAREWELL;
  ceremonyUntil = plat_millis() + CEREMONY_MS;
  heartUntil = ceremonyUntil;
  plat_sfx(SFX_BYE);
  save();
}

void Pet::startRunaway() {
  if (isEgg() || ceremony != CER_NONE) return;
  lastEnd = CER_RUNAWAY;
  ceremony = CER_RUNAWAY;
  ceremonyUntil = plat_millis() + CEREMONY_MS;
  plat_sfx(SFX_BYE);
  save();
}

void Pet::release() {
  if (isEgg() || ceremony != CER_NONE) return;
  lastEnd = CER_RELEASE;
  ceremony = CER_RELEASE;
  ceremonyUntil = plat_millis() + CEREMONY_MS;
  heartUntil = ceremonyUntil;
  plat_sfx(SFX_BYE);
  save();
}

void Pet::hatch() {
  speciesId = eggTarget;
  shiny = eggShiny;
  geneAtk = (u8)(90 + plat_rand(21));
  geneDef = (u8)(90 + plat_rand(21));
  geneSpe = (u8)(90 + plat_rand(21));
  trAtk = trDef = trSpe = 0;
  berryKnown = false;
  bond = 0;
  bondToday = 0;
  medals = 0;
  newMedal = 0;
  nick[0] = 0;
  registerSpecies(speciesId);
  checkMedals();
  plat_sfx(SFX_HATCH);
  save();
}

bool Pet::canEvolveNow() const {
  if (isEgg() || sleeping || ceremony != CER_NONE) return false;
  const DexEntry &d = DEX_TBL[speciesId];
  if (d.evolvesTo == 0) return false;
  return level() >= (u16)d.evolveLevel + careMistakes && lowestStat() >= 40;
}

void Pet::evolve() {
  if (!canEvolveNow()) return;
  const DexEntry &d = DEX_TBL[speciesId];
  prevSpeciesId = speciesId;
  s16 next = d.evolvesTo;
  if (speciesId == DEX_EEVEE) {
    // ramo di Eevee: preferisce l'evoluzione che manca nel Pokedex
    s16 opts[3];
    int n = 0;
    for (s16 b = 134; b <= 136; b++)
      if (!isRegistered(b)) opts[n++] = b;
    next = n > 0 ? opts[plat_rand(n)] : (s16)(134 + plat_rand(3));
  }
  speciesId = next;
  registerSpecies(speciesId);
  plat_sfx(SFX_EVOLVE);
  evolveUntil = plat_millis() + EVOLVE_ANIM_MS;
  save();
}

void Pet::feedBerry(u8 color) {
  if (ceremony != CER_NONE) return;
  if (isEgg() || sleeping) return;
  if (lovesBerry(color)) {
    fullness = clamp100(fullness + 35);
    joy = clamp100(joy + 10);
    heartUntil = plat_millis() + HEART_MS;
    berryKnown = true;
    addBond(2);
  } else {
    fullness = clamp100(fullness + 25);
  }
  eatUntil = plat_millis() + EAT_ANIM_MS;
  registerCare();
  save();
}

void Pet::feedCandy() {
  if (ceremony != CER_NONE) return;
  if (isEgg() || sleeping) return;
  fullness = clamp100(fullness + 10);
  joy = clamp100(joy + 12);
  weight = clamp100(weight + 12);
  eatUntil = plat_millis() + EAT_ANIM_MS;
  registerCare();
  save();
}

void Pet::playResult(u8 score) {
  if (ceremony != CER_NONE || isEgg()) return;
  u16 v = (u16)(trSpe + score / 5);
  trSpe = v > 100 ? 100 : (u8)v;
  joy = clamp100(joy + 5 + (score > 15 ? 30 : score * 2));
  energy = dropTo(energy, (u8)(10 + score / 2), 5);
  fullness = dropTo(fullness, 5, 5);
  int burn = (int)weight - score * 2;
  weight = burn > 0 ? (u8)burn : 0;
  if (score >= 5) heartUntil = plat_millis() + HEART_MS;
  if (score > gameHi) gameHi = score;
  addBond(2);
  registerCare();
  save();
}

u8 Pet::trainStrength(u16 hits) {
  if (ceremony != CER_NONE || isEgg()) return 0;
  u8 gain = (u8)(hits / 4 > 18 ? 18 : hits / 4);
  u8 antes = trAtk;
  u16 v = (u16)trAtk + gain;
  trAtk = v > 100 ? 100 : (u8)v;
  gain = (u8)(trAtk - antes);
  energy = dropTo(energy, 12, 5);
  fullness = dropTo(fullness, 5, 5);
  int burn = (int)weight - hits / 3;
  weight = burn > 0 ? (u8)burn : 0;
  joy = clamp100(joy + 6);
  if (hits >= 20) heartUntil = plat_millis() + HEART_MS;
  if (hits > strHi) strHi = hits;
  addBond(2);
  registerCare();
  save();
  return gain;
}

void Pet::play() {
  if (ceremony != CER_NONE) return;
  if (isEgg() || sleeping) return;
  joy = clamp100(joy + 25);
  energy = clamp100(energy - 10);
  fullness = clamp100(fullness - 5);
  heartUntil = plat_millis() + HEART_MS;
  addBond(2);
  registerCare();
  save();
}

void Pet::toggleLight() {
  if (ceremony != CER_NONE) return;
  if (isEgg()) return;
  sleeping = !sleeping;
  save();
}

void Pet::clean() {
  if (ceremony != CER_NONE) return;
  poops = 0;
  hygiene = 100;
  addBond(1);
  registerCare();
  save();
}

void Pet::caress() {
  if (ceremony != CER_NONE) return;
  if (isEgg() || sleeping) return;
  joy = clamp100(joy + 5);
  heartUntil = plat_millis() + HEART_MS;
  addBond(1);
  registerCare();
}

void Pet::eggTap() {
  if (!isEgg()) return;
  if (++eggTaps >= 3) hatch();
  else save();
}

PetMood Pet::mood() const {
  if (sleeping) return MOOD_SLEEPING;
  if (eating()) return MOOD_EATING;
  if (lowestStat() < 25) return MOOD_SAD;
  return MOOD_HAPPY;
}

// ---------------------------------------------------------------------------
// salvataggio: istantanea binaria con checksum, scritta su file temporaneo e
// poi sostituita; il caricamento ripiega sul temporaneo se il principale manca
// ---------------------------------------------------------------------------
namespace {
struct Wr {
  u8 *p; int n;
  Wr(u8 *b) : p(b), n(0) {}
  void b8(u32 v) { p[n++] = (u8)v; }
  void b16(u32 v) { p[n++] = (u8)v; p[n++] = (u8)(v >> 8); }
  void b32(u32 v) { b16(v & 0xFFFF); b16(v >> 16); }
  void raw(const void *s, int len) { memcpy(p + n, s, len); n += len; }
};
struct Rd {
  const u8 *p; int n; int len; bool bad;
  Rd(const u8 *b, int l) : p(b), n(0), len(l), bad(false) {}
  u32 b8() { if (n + 1 > len) { bad = true; return 0; } return p[n++]; }
  u32 b16() { u32 a = b8(); u32 b = b8(); return a | (b << 8); }
  u32 b32() { u32 a = b16(); u32 b = b16(); return a | (b << 16); }
  void raw(void *d, int l) {
    if (n + l > len) { bad = true; memset(d, 0, l); return; }
    memcpy(d, p + n, l); n += l;
  }
};
u32 fnv(const u8 *d, int n) {
  u32 h = 2166136261UL;
  for (int i = 0; i < n; i++) { h ^= d[i]; h *= 16777619UL; }
  return h;
}
}  // namespace

int Pet::serialize(u8 *out) const {
  Wr w(out);
  w.b32(SAVE_MAGIC);
  w.b8(SAVE_VER);
  w.b8(fullness); w.b8(joy); w.b8(energy); w.b8(hygiene);
  w.b8(poops); w.b8(weight);
  w.b8(geneAtk); w.b8(geneDef); w.b8(geneSpe);
  w.b8(trAtk); w.b8(trDef); w.b8(trSpe);
  w.b8(berryKnown); w.b8(shiny); w.b8(eggShiny); w.b8(starterPick);
  w.raw(dexReg, 19); w.raw(dexShinyReg, 19);
  w.b32(ageMinutes);
  w.b16((u16)speciesId); w.b16((u16)eggTarget);
  w.b8(eggTaps); w.b8(careMistakes); w.b8(sleeping); w.b8(lastEnd);
  w.b32(lastSeenEpoch);
  w.b16(streak); w.b16(bestStreak); w.b32(lastCareDay);
  w.b8(bond);
  w.b16(medals); w.b16(totalMedals); w.b16(lastMilestone);
  w.b16(gameHi); w.b16(strHi);
  w.raw(nick, 12);
  w.b8(neglectTicks); w.b16(goodTicks);
  w.b32(fnv(out, w.n));
  return w.n;
}

bool Pet::deserialize(const u8 *in, int n) {
  if (n < 9) return false;
  u32 want = in[n - 4] | ((u32)in[n - 3] << 8) | ((u32)in[n - 2] << 16) | ((u32)in[n - 1] << 24);
  if (fnv(in, n - 4) != want) return false;
  Rd r(in, n - 4);
  if (r.b32() != SAVE_MAGIC) return false;
  if (r.b8() != SAVE_VER) return false;
  fullness = (u8)r.b8(); joy = (u8)r.b8(); energy = (u8)r.b8(); hygiene = (u8)r.b8();
  poops = (u8)r.b8(); weight = (u8)r.b8();
  geneAtk = (u8)r.b8(); geneDef = (u8)r.b8(); geneSpe = (u8)r.b8();
  trAtk = (u8)r.b8(); trDef = (u8)r.b8(); trSpe = (u8)r.b8();
  berryKnown = r.b8() != 0; shiny = r.b8() != 0; eggShiny = r.b8() != 0;
  starterPick = r.b8() != 0;
  r.raw(dexReg, 19); r.raw(dexShinyReg, 19);
  ageMinutes = r.b32();
  speciesId = (s16)r.b16(); eggTarget = (s16)r.b16();
  eggTaps = (u8)r.b8(); careMistakes = (u8)r.b8(); sleeping = r.b8() != 0;
  lastEnd = (u8)r.b8();
  lastSeenEpoch = r.b32();
  streak = (u16)r.b16(); bestStreak = (u16)r.b16(); lastCareDay = r.b32();
  bond = (u8)r.b8();
  medals = (u16)r.b16(); totalMedals = (u16)r.b16(); lastMilestone = (u16)r.b16();
  gameHi = (u16)r.b16(); strHi = (u16)r.b16();
  r.raw(nick, 12); nick[11] = 0;
  neglectTicks = (u8)r.b8(); goodTicks = (u16)r.b16();
  if (r.bad) return false;
  // controlli di coerenza: un file corrotto non deve far indicizzare fuori tabella
  if (speciesId < -1 || speciesId > 151) return false;
  if (eggTarget < 1 || eggTarget > 151) eggTarget = 1;
  if (fullness > 100) fullness = 100;
  if (joy > 100) joy = 100;
  if (energy > 100) energy = 100;
  if (hygiene > 100) hygiene = 100;
  if (poops > 3) poops = 3;
  if (weight > 100) weight = 100;
  if (geneAtk < 80 || geneAtk > 120) geneAtk = 100;
  if (geneDef < 80 || geneDef > 120) geneDef = 100;
  if (geneSpe < 80 || geneSpe > 120) geneSpe = 100;
  ceremony = CER_NONE;
  return true;
}

void Pet::save() {
  ticksSinceSave = 0;
  pendingSave = false;
  u8 buf[256];
  int n = serialize(buf);
  if (plat_writeFile(SAVE_TMP, buf, n))
    plat_replaceFile(SAVE_TMP, SAVE_FILE);
}

bool Pet::load() {
  u8 buf[256];
  const char *names[2] = { SAVE_FILE, SAVE_TMP };
  for (int i = 0; i < 2; i++) {
    int n = plat_readFile(names[i], buf, sizeof(buf));
    if (n > 0 && deserialize(buf, n)) {
      if (speciesId >= 1) registerSpecies(speciesId);
      return true;
    }
  }
  return false;
}
