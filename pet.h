// Logica di gioco di TamaPoke (porting per Windows Mobile 5 / C++03).
// Derivata da pet.h / pet.cpp di socquique/TamaPoke (MIT). Differenze:
// niente Arduino/Preferences (salvataggio su file), niente C++11.
#ifndef TP_PET_H
#define TP_PET_H

#include "types.h"
#include "platform.h"

// 1 tick = 1 minuto di gioco
#define PET_TICK_MS 60000UL
// minuti di gioco per livello (60 = +1 livello ogni ora reale)
#define MINUTES_PER_LEVEL 60
#define EAT_ANIM_MS 2500UL
#define HEART_MS 1500UL
#define EVOLVE_ANIM_MS 5200UL
#define CEREMONY_MS 10000UL
#define FAREWELL_AGE_MIN (3UL * 24 * 60)   // addio a 3 giorni di gioco (forma finale)
#define RUNAWAY_TICKS 60                   // fuga dopo 1 h con TUTTO a zero

// effetti sonori (plat_sfx)
enum { SFX_LEVEL = 0, SFX_MEDAL, SFX_BYE, SFX_HATCH, SFX_EVOLVE };

// millisecondi che mancano a `deadline` (0 se scaduto o deadline==0).
// La sottrazione con segno regge il giro di GetTickCount() (~49,7 giorni).
static inline u32 timeLeft(u32 deadline) {
  if (!deadline) return 0;
  s32 left = (s32)(deadline - plat_millis());
  return left > 0 ? (u32)left : 0;
}

// cerimonie di fine ciclo
enum { CER_NONE = 0, CER_FAREWELL, CER_RUNAWAY, CER_RELEASE };

enum PetMood { MOOD_HAPPY, MOOD_SAD, MOOD_EATING, MOOD_SLEEPING };

// medaglie (bitmask)
enum {
  MED_LV10 = 1 << 0, MED_LV25 = 1 << 1, MED_LV50 = 1 << 2,
  MED_BERRY = 1 << 3, MED_STREAK7 = 1 << 4, MED_BOND = 1 << 5,
  MED_FINAL = 1 << 6, MED_FIT = 1 << 7
};
#define MED_COUNT 8

// Dati di un Pokemon che viaggia in uno scambio. I progressi del giocatore (Pokedex, serie,
// medaglie, record) NON viaggiano: restano al proprietario.
struct TradeOffer {
  s16 species;
  u8 shiny;
  u32 ageMinutes;
  char nick[12];
  u8 berryKnown, weight, geneAtk, geneDef, geneSpe, trAtk, trDef, trSpe, bond, careMistakes;
  u8 fullness, joy, energy, hygiene;
};

class Pet {
public:
  Pet();

  // Statistiche 0..100
  u8 fullness, joy, energy, hygiene;
  u8 poops;      // cacche a schermo (max 3)
  u8 weight;     // 0-100
  u8 geneAtk, geneDef, geneSpe;   // geni 90-110%
  u8 trAtk, trDef, trSpe;         // allenamento 0-100
  bool berryKnown;
  bool shiny;
  u32 ageMinutes;
  s16 speciesId;       // numero Pokedex (1-151), -1 = uovo
  s16 prevSpeciesId;   // per l'animazione di evoluzione
  u8 careMistakes;
  bool sleeping;
  u32 lastSeenEpoch;   // ultima ora reale vista
  u8 ceremony;
  u8 lastEnd;
  u8 dexReg[19];
  u8 dexShinyReg[19];
  u16 streak, bestStreak;
  u32 lastCareDay;
  u8 bond;
  char nick[12];
  u16 medals, totalMedals;
  u16 newMedal;
  u16 lastMilestone;
  u16 gameHi, strHi;

  void begin();                 // carica il salvataggio (o crea il primo uovo)
  void update(u32 nowMs);       // da chiamare spesso

  void feedBerry(u8 color);     // 0 rossa, 1 blu, 2 verde
  void feedCandy();
  bool lovesBerry(u8 color) const {
    return !isEgg() && (speciesId % 3) == color;
  }
  void playResult(u8 score);
  u8 trainStrength(u16 hits);

  u16 atkStat() const;
  u16 defStat() const;
  u16 speStat() const;
  void play();
  void toggleLight();
  void clean();
  void caress();
  void eggTap();
  void newEgg();
  void release();
  void syncClock(u32 nowEpoch);        // applica il tempo trascorso a app chiusa
  void setClock(u32 nowEpoch);         // fissa l'ora senza progressione
  void advanceMinutes(u32 mins);       // tempo passato a dispositivo sospeso
  void startFarewell();
  void startRunaway();

  bool isEgg() const { return speciesId < 0; }
  u8 eggCracks() const { return eggTaps; }
  bool eating() const { return timeLeft(eatUntil) > 0; }
  bool showHeart() const { return timeLeft(heartUntil) > 0; }
  bool evolving() const { return timeLeft(evolveUntil) > 0; }
  float evolveT() const {
    return 1.0f - (float)timeLeft(evolveUntil) / (float)EVOLVE_ANIM_MS;
  }
  bool canEvolveNow() const;
  void evolve();
  bool canFarewellNow() const;
  bool canRunawayNow() const;
  bool wantEvolveButton() const { return canEvolveNow() && level() > evoDeclinedLv; }
  bool wantFarewellButton() const { return canFarewellNow() && ageMinutes >= farDeclinedAge; }
  void declineEvolve() { evoDeclinedLv = level(); }
  void declineFarewell() { farDeclinedAge = ageMinutes + 1440; }
  bool awaitingStarter() const { return starterPick; }
  void chooseStarter(s16 dex) { eggTarget = dex; starterPick = false; save(); }
  void factoryReset();

  // scambio
  bool canTrade() const { return speciesId >= 1 && ceremony == CER_NONE && !evolving() && !starterPick; }
  void tradeExport(TradeOffer &o) const;
  void tradeImport(const TradeOffer &o);   // sostituisce il Pokemon, registra la specie e salva
  static void tradeStats(const TradeOffer &o, u16 *atk, u16 *def, u16 *spe);
  static u16 tradeLevel(const TradeOffer &o) {
    u32 lv = 1 + o.ageMinutes / MINUTES_PER_LEVEL;
    return lv > 999 ? 999 : (u16)lv;
  }
  u16 level() const {
    u32 lv = 1 + ageMinutes / MINUTES_PER_LEVEL;
    return lv > 999 ? 999 : (u16)lv;
  }
  bool isRegistered(s16 dex) const {
    return dex >= 1 && dex <= 151 && (dexReg[(dex - 1) >> 3] & (1 << ((dex - 1) & 7)));
  }
  bool isShinyRegistered(s16 dex) const {
    return dex >= 1 && dex <= 151 && (dexShinyReg[(dex - 1) >> 3] & (1 << ((dex - 1) & 7)));
  }
  u16 registeredCount() const;
  bool lineHasUnregistered(s16 base) const;
  u8 eggRarity() const;
  s16 pickEggSpecies();
  u8 lowestStat() const {
    u8 a = fullness < joy ? fullness : joy;
    u8 b = energy < hygiene ? energy : hygiene;
    return a < b ? a : b;
  }
  PetMood mood() const;
  float ceremonyT() const {
    if (ceremony == CER_NONE) return 0.0f;
    return 1.0f - (float)timeLeft(ceremonyUntil) / (float)CEREMONY_MS;
  }

  void rename(const char *name);
  bool hasMedal(u16 m) const { return (medals & m) != 0; }
  bool showMedal() const { return timeLeft(medalUntil) > 0; }
  bool showMilestone() const { return timeLeft(milestoneUntil) > 0; }
  int careBonus() const;

  // salvataggio periodico differito (il loop lo scrive a UI ferma)
  bool savePending() const { return pendingSave; }
  void flushSave();
  void save();

private:
  u32 lastTick;
  u32 eatUntil;
  u32 heartUntil;
  u32 evolveUntil;
  s16 eggTarget;
  bool eggShiny;
  u8 eggTaps;
  u8 mistakeCooldown;
  u8 ticksSinceSave;
  bool pendingSave;
  u16 evoDeclinedLv;
  u32 farDeclinedAge;
  bool starterPick;
  u8 neglectTicks;
  u16 goodTicks;
  u32 ceremonyUntil;
  u8 bondToday;
  u32 medalUntil;
  u32 milestoneUntil;

  u32 today() const { return lastSeenEpoch ? lastSeenEpoch / 86400 : 0; }
  void registerCare();
  void addBond(u8 amt);
  void checkMedals();
  void tick();
  void hatch();
  void registerSpecies(s16 dex);
  bool load();
  int serialize(u8 *out) const;
  bool deserialize(const u8 *in, int n);
  static u8 clamp100(int v) { return v < 0 ? 0 : (v > 100 ? 100 : (u8)v); }
};

#endif
