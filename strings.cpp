#include "strings.h"

int gLang = LANG_IT;

// \340=a' \350=e' \351=e' \354=i' \362=o' \371=u'
static const char *const TABLE[LANG_COUNT][STR_COUNT] = {
  {   // ---------------- ITALIANO ----------------
    "CIBO", "GIOIA", "ENERGIA", "PULIZIA",
    "Cibo", "Gioca", "Luce", "Bagno", "Menu",
    "Si sta evolvendo!", "Sta mangiando...", "Adora questa bacca!", "Ha fame!",
    "Ha bisogno di un bagno", "\310 esausto", "\310 triste", "\310 un po' cicciottello",
    "\310 SHINY!", "Sta benissimo", "Zzz...",
    "UOVO", "Toccalo per farlo schiudere!", "Questo uovo sembra RARO!",
    "Questo uovo \350 LEGGENDARIO!", "Si sta rompendo...",
    "SCEGLI IL TUO COMPAGNO",
    "%s parte per la sua strada. Addio!", "%s si sente abbandonato e scappa...",
    "%s torna in libert\340. Ciao!",
    "EVOLVI!", "SALUTA", "SCAPPA...",
    "%s vuole evolversi!", "Evolvi", "Resta cos\354",
    "%s ha completato il suo ciclo.", "Saluta", "Restate insieme",
    "Lasciare libero %s?", "S\354", "No",
    "MENU", "Scheda", "Pok\351dex", "Rinomina", "Lingua: Italiano",
    "Suono: ON", "Suono: OFF", "Schermo: sempre acceso", "Schermo: automatico",
    "Esci", "Indietro", "TamaPoke per Windows Mobile", "Scambia Pok\351mon",
    "PROFILO", "COMBATTIMENTO", "MEDAGLIE", "PROGRESSI",
    "Livello", "Et\340", "Legame", "Serie", "Bacca preferita", "???",
    "Rossa", "Blu", "Verde", "SHINY", "Rinomina",
    "ATT", "DIF", "VEL", "PESO", "Allena forza",
    "Prossimo livello", "Forma finale", "Pronto per evolvere!", "In crescita",
    "Errori di cura", "Pok\351dex %d/151",
    "Prendi le bacche!", "Punti: %d", "Fine!", "Record: %d", "NUOVO RECORD!",
    "Colpisci il sacco!", "Colpi: %d", "FORZA +%d", "Tocca per iniziare",
    "Splash!",
    "POK\311DEX", "Pagina %d/%d", "???", "Shiny/Normale",
    "NOME",
    "Sprite mancanti (cartella 'mons')", "%dg %dh %dm"
  },
  {   // ---------------- ENGLISH ----------------
    "FOOD", "JOY", "ENERGY", "HYGIENE",
    "Feed", "Play", "Light", "Bath", "Menu",
    "Evolving!", "Eating...", "Loves this berry!", "Hungry!",
    "Needs a bath", "Exhausted", "Sad", "A bit chubby",
    "It's SHINY!", "Feeling great", "Zzz...",
    "EGG", "Tap it to hatch it!", "This egg looks RARE!",
    "This egg is LEGENDARY!", "Cracking...",
    "CHOOSE YOUR PARTNER",
    "%s goes on its way. Goodbye!", "%s feels abandoned and runs away...",
    "%s returns to the wild. Bye!",
    "EVOLVE!", "FAREWELL", "RUNS AWAY...",
    "%s wants to evolve!", "Evolve", "Keep form",
    "%s has completed its cycle.", "Say goodbye", "Stay together",
    "Release %s?", "Yes", "No",
    "MENU", "Card", "Pokedex", "Rename", "Language: English",
    "Sound: ON", "Sound: OFF", "Screen: always on", "Screen: automatic",
    "Quit", "Back", "TamaPoke for Windows Mobile", "Trade Pok\351mon",
    "PROFILE", "BATTLE", "MEDALS", "PROGRESS",
    "Level", "Age", "Bond", "Streak", "Favorite berry", "???",
    "Red", "Blue", "Green", "SHINY", "Rename",
    "ATK", "DEF", "SPD", "WGT", "Train strength",
    "Next level", "Final form", "Ready to evolve!", "Growing",
    "Care mistakes", "Pokedex %d/151",
    "Catch the berries!", "Score: %d", "Game over!", "Best: %d", "NEW RECORD!",
    "Hit the bag!", "Hits: %d", "STR +%d", "Tap to start",
    "Splash!",
    "POKEDEX", "Page %d/%d", "???", "Shiny/Normal",
    "NAME",
    "Sprites missing ('mons' folder)", "%dd %dh %dm"
  }
};

const char *T(int id) {
  if (id < 0 || id >= STR_COUNT) return "";
  return TABLE[gLang][id];
}

static const char *const MEDAL_NAMES[LANG_COUNT][8] = {
  { "Livello 10", "Livello 25", "Livello 50", "Bacca preferita",
    "Serie di 7 giorni", "Legame massimo", "Forma finale", "In forma" },
  { "Level 10", "Level 25", "Level 50", "Favorite berry",
    "7-day streak", "Max bond", "Final form", "In shape" }
};
static const char *const MEDAL_DESCS[LANG_COUNT][8] = {
  { "Raggiungi il livello 10", "Raggiungi il livello 25", "Raggiungi il livello 50",
    "Trova la sua bacca preferita", "Cura il compagno 7 giorni di fila",
    "Legame al 100%", "Raggiungi la forma finale", "Peso 0 e nessun errore" },
  { "Reach level 10", "Reach level 25", "Reach level 50", "Find its favorite berry",
    "Care for 7 days in a row", "Bond at 100%", "Reach the final form",
    "Weight 0 and no mistakes" }
};

const char *medalName(int i) { return (i >= 0 && i < 8) ? MEDAL_NAMES[gLang][i] : ""; }
const char *medalDesc(int i) { return (i >= 0 && i < 8) ? MEDAL_DESCS[gLang][i] : ""; }
