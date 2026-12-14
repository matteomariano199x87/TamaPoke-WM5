// TamaPoke per Windows Mobile 5 (HTC P3600) - interfaccia e ciclo principale.
// Porting della logica di socquique/TamaPoke (MIT). C++03, Win32 puro, VS2008.
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <aygshell.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>

#include "gfx.h"
#include "pet.h"
#include "dex_wm.h"
#include "sprites.h"
#include "strings.h"
#include "resource.h"
#include "trade.h"
#include "qrcode.h"
#include "qrcam.h"

// ---------------------------------------------------------------------------
// colori
// ---------------------------------------------------------------------------
#define C_BG     rgb(18, 22, 34)
#define C_HDR    rgb(26, 32, 52)
#define C_TEXT   rgb(236, 240, 248)
#define C_DIM    rgb(140, 152, 178)
#define C_ACC    rgb(255, 205, 70)
#define C_BTN    rgb(44, 58, 92)
#define C_BTN_HI rgb(74, 98, 150)
#define C_RED    rgb(224, 72, 72)
#define C_GRN    rgb(92, 200, 112)
#define C_YEL    rgb(232, 200, 72)
#define C_BAR_BG rgb(40, 46, 66)
#define C_BLACK  rgb(0, 0, 0)
#define C_WHITE  rgb(255, 255, 255)

// ---------------------------------------------------------------------------
// stato globale
// ---------------------------------------------------------------------------
static HWND gHwnd = 0;
static WCHAR gDir[MAX_PATH];
static int gClientW = GW, gClientH = GH;   // dimensione finestra
static int gScale = 1, gOx = 0, gOy = 0;   // da schermo logico 240x320 a client
static bool gSound = true;
static bool gAwake = false;                // schermo sempre acceso
static u32 gRng = 2463534242UL;

static Pet pet;
static PmdMon mon;        // sprite del bicho attuale
static PmdMon monPrev;    // forma precedente (animazione di evoluzione)
static PmdMon monDetail;  // sprite del dettaglio Pokedex
static Thumbs thumbs;
static int monFor = -2;
static bool monShinyFor = false;
static int monPrevFor = -2;
static int detailFor = -2;
static bool detailShinyFor = false;
static bool gSpritesMissing = false;

enum Scr { SC_MAIN, SC_STARTER, SC_MENU, SC_CARD, SC_DEX, SC_DEXDETAIL,
           SC_KEYB, SC_GAME, SC_SACK, SC_BATH, SC_TRADE };
static Scr scr = SC_MAIN;
enum { DLG_NONE = 0, DLG_RELEASE, DLG_EVOLVE, DLG_FAREWELL };
static int dlg = DLG_NONE;

static u32 feedMenuUntil = 0;
static int cardPage = 0;
static int dexPage = 0;
static int dexSel = 1;
static bool dexShinyView = false;
static bool gDirty = true;

// tocco
static bool tDown = false, tMoved = false, tLong = false;
static int tx0 = 0, ty0 = 0, tx = 0, ty = 0;
static u32 tStart = 0;

// comportamento del bicho
static struct { int mode; int act; u32 t0; u32 until; float x; float targetX; u32 last; } beh = { 0, 0, 0, 0, 120.0f, 120.0f, 0 };

// ---------------------------------------------------------------------------
// utilita'
// ---------------------------------------------------------------------------
static const char *F(const char *fmt, ...) {
  static char buf[4][128];
  static int k = 0;
  char *b = buf[k]; k = (k + 1) & 3;
  va_list ap;
  va_start(ap, fmt);
  _vsnprintf(b, 127, fmt, ap);
  va_end(ap);
  b[127] = 0;
  return b;
}

static int rnd(int n) { return plat_rand(n); }

static u32 nowEpoch() {
  SYSTEMTIME st;
  GetLocalTime(&st);
  FILETIME ft;
  SystemTimeToFileTime(&st, &ft);
  unsigned __int64 v = ((unsigned __int64)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
  v /= 10000000ULL;
  v -= 11644473600ULL;   // 1601 -> 1970
  return (u32)v;
}

static bool inRect(int x, int y, int rx, int ry, int rw, int rh) {
  return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}

static int maxi(int a, int b) { return a > b ? a : b; }
static int mini(int a, int b) { return a < b ? a : b; }

// ---------------------------------------------------------------------------
// piattaforma (platform.h)
// ---------------------------------------------------------------------------
u32 plat_millis() { return GetTickCount(); }

int plat_rand(int n) {
  if (n <= 1) return 0;
  gRng ^= gRng << 13; gRng ^= gRng >> 17; gRng ^= gRng << 5;
  return (int)(gRng % (u32)n);
}

void plat_sfx(int id) {
  if (!gSound) return;
  (void)id;
  MessageBeep(MB_ICONASTERISK);
}

static void filePath(const char *name, WCHAR *out) {
  int n = 0;
  while (gDir[n] && n < MAX_PATH - 40) { out[n] = gDir[n]; n++; }
  out[n++] = L'\\';
  for (int i = 0; name[i] && n < MAX_PATH - 1; i++) out[n++] = (WCHAR)(unsigned char)name[i];
  out[n] = 0;
}

bool plat_writeFile(const char *name, const void *buf, int n) {
  WCHAR p[MAX_PATH];
  filePath(name, p);
  HANDLE h = CreateFile(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
  if (h == INVALID_HANDLE_VALUE) return false;
  DWORD w = 0;
  BOOL ok = WriteFile(h, buf, (DWORD)n, &w, NULL);
  FlushFileBuffers(h);
  CloseHandle(h);
  return ok && (int)w == n;
}

int plat_readFile(const char *name, void *buf, int maxn) {
  WCHAR p[MAX_PATH];
  filePath(name, p);
  HANDLE h = CreateFile(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
  if (h == INVALID_HANDLE_VALUE) return -1;
  DWORD r = 0;
  BOOL ok = ReadFile(h, buf, (DWORD)maxn, &r, NULL);
  CloseHandle(h);
  return ok ? (int)r : -1;
}

bool plat_replaceFile(const char *tmp, const char *dst) {
  WCHAR a[MAX_PATH], b[MAX_PATH];
  filePath(tmp, a);
  filePath(dst, b);
  DeleteFile(b);
  return MoveFile(a, b) != 0;
}

void plat_deleteFile(const char *name) {
  WCHAR p[MAX_PATH];
  filePath(name, p);
  DeleteFile(p);
}

// legge un file intero in un buffer malloc() (max 3 MB); NULL se manca
static u8 *loadAlloc(const WCHAR *path, u32 *size) {
  HANDLE h = CreateFile(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
  if (h == INVALID_HANDLE_VALUE) return 0;
  DWORD sz = GetFileSize(h, NULL);
  if (sz == 0xFFFFFFFF || sz < 7 || sz > 3UL * 1024 * 1024) { CloseHandle(h); return 0; }
  u8 *b = (u8 *)malloc(sz);
  if (!b) { CloseHandle(h); return 0; }
  DWORD r = 0;
  if (!ReadFile(h, b, sz, &r, NULL) || r != sz) { free(b); CloseHandle(h); return 0; }
  CloseHandle(h);
  *size = sz;
  return b;
}

static bool loadMon(PmdMon &m, int dex, bool shiny) {
  WCHAR p[MAX_PATH];
  u32 sz = 0;
  u8 *b = 0;
  if (shiny) {
    wsprintf(p, L"%s\\mons\\ps%03d.bin", gDir, dex);
    b = loadAlloc(p, &sz);
  }
  if (!b) {
    wsprintf(p, L"%s\\mons\\p%03d.bin", gDir, dex);
    b = loadAlloc(p, &sz);
  }
  if (!b) { m.unload(); return false; }
  return m.parse(b, sz);
}

static void loadThumbs() {
  WCHAR p[MAX_PATH];
  wsprintf(p, L"%s\\mons\\thumbs.bin", gDir);
  u32 sz = 0;
  u8 *b = loadAlloc(p, &sz);
  if (b) thumbs.parse(b, sz);
}

// impostazioni (lingua, suono, schermo)
static void loadCfg() {
  u8 b[4];
  if (plat_readFile("tamapoke.cfg", b, 4) == 4 && b[0] == 0xA7) {
    gLang = b[1] < LANG_COUNT ? b[1] : 0;
    gSound = b[2] != 0;
    gAwake = b[3] != 0;
  }
}
static void saveCfg() {
  u8 b[4];
  b[0] = 0xA7; b[1] = (u8)gLang; b[2] = gSound ? 1 : 0; b[3] = gAwake ? 1 : 0;
  plat_writeFile("tamapoke.cfg", b, 4);
}

// sprite del bicho attuale (e della forma precedente durante l'evoluzione)
static void ensureMon() {
  if (pet.isEgg()) {
    if (monFor != -1) { mon.unload(); monFor = -1; }
    return;
  }
  if (monFor != pet.speciesId || monShinyFor != pet.shiny) {
    gSpritesMissing = !loadMon(mon, pet.speciesId, pet.shiny);
    monFor = pet.speciesId;
    monShinyFor = pet.shiny;
    beh.mode = 0; beh.until = 0; beh.t0 = plat_millis();
  }
  if (pet.evolving() && pet.prevSpeciesId > 0 && monPrevFor != pet.prevSpeciesId) {
    loadMon(monPrev, pet.prevSpeciesId, pet.shiny);
    monPrevFor = pet.prevSpeciesId;
  } else if (!pet.evolving() && monPrevFor != -2) {
    monPrev.unload();
    monPrevFor = -2;
  }
}

// ---------------------------------------------------------------------------
// elementi grafici comuni
// ---------------------------------------------------------------------------
static void drawButton(int x, int y, int w, int h, const char *label, int font, bool hi) {
  fillRoundRect(x, y, w, h, 6, hi ? C_BTN_HI : C_BTN);
  int ty = y + (h - (font == FONT_L ? 22 : font == FONT_M ? 16 : 13)) / 2;
  drawText(label, x + w / 2, ty, C_TEXT, font, AL_CENTER);
}

// testo a capo entro la larghezza w; restituisce l'altezza usata
static int drawWrapped(const char *s, int x, int y, int w, u16 col, int font, int lineH, int align) {
  char line[96];
  line[0] = 0;
  int ll = 0, yy = y;
  const char *p = s;
  while (*p) {
    // prossima parola
    char word[48];
    int wl = 0;
    while (*p && *p != ' ' && wl < 47) word[wl++] = *p++;
    word[wl] = 0;
    while (*p == ' ') p++;
    char trial[96];
    _snprintf(trial, 95, ll ? "%s %s" : "%s%s", line, word);
    trial[95] = 0;
    if (ll && textWidth(trial, font) > w) {
      drawText(line, align == AL_CENTER ? x + w / 2 : x, yy, col, font, align);
      yy += lineH;
      strncpy(line, word, 95); line[95] = 0;
      ll = (int)strlen(line);
    } else {
      strncpy(line, trial, 95); line[95] = 0;
      ll = (int)strlen(line);
    }
  }
  if (ll) { drawText(line, align == AL_CENTER ? x + w / 2 : x, yy, col, font, align); yy += lineH; }
  return yy - y;
}

static void drawHeader(const char *left, const char *right) {
  fillRect(0, 0, GW, 24, C_HDR);
  drawText(left, 6, 4, C_TEXT, FONT_M, AL_LEFT);
  if (right) drawText(right, GW - 6, 5, C_DIM, FONT_S, AL_RIGHT);
}

static void drawBackBtn() { drawButton(4, 288, 70, 28, T(S_BACK), FONT_M, false); }

static const u8 HEART[6][7] = {
  { 0,1,1,0,1,1,0 }, { 1,1,1,1,1,1,1 }, { 1,1,1,1,1,1,1 },
  { 0,1,1,1,1,1,0 }, { 0,0,1,1,1,0,0 }, { 0,0,0,1,0,0,0 }
};
static void drawHeart(int cx, int cy, int s, u16 col) {
  for (int r = 0; r < 6; r++)
    for (int c = 0; c < 7; c++)
      if (HEART[r][c]) fillRect(cx - 7 * s / 2 + c * s, cy + r * s, s, s, col);
}

static void drawBerry(int cx, int cy, int r, u16 col) {
  fillCircle(cx, cy, r, col);
  fillCircle(cx - r / 3, cy - r / 3, maxi(1, r / 4), C_WHITE);
  fillRect(cx - 1, cy - r - 3, 2, 4, rgb(60, 150, 70));
}

// ---------------------------------------------------------------------------
// scena (cielo, sole/luna, terreno)
// ---------------------------------------------------------------------------
#define SCENE_TOP 24
#define GROUND_Y 176
#define SCENE_BOTTOM 198

static int sceneHour() {
  SYSTEMTIME st;
  GetLocalTime(&st);
  return st.wHour;
}


// ---------------------------------------------------------------------------
// paesaggio a strati (colline, alberi, fiori...) con scorrimento
// ---------------------------------------------------------------------------
#define HP 480                       // periodo (px) dei profili delle colline
#define PI_F 3.14159265f
static float gScroll = 0.0f;         // spostamento del terreno vicino, in pixel
static int travelState = 0;          // 0 scena ferma, 1 va al centro, 2 cammina e lo sfondo scorre
static int travelDir = 1;            // +1 cammina verso destra (lo sfondo va a sinistra)
static u32 nextTravel = 0, travelUntil = 0, scrollLast = 0;
static u8 hillTbl[2][HP];
static int hillBiome = -1;

static int floorDiv(int a, int b) { int q = a / b; if ((a % b) != 0 && a < 0) q--; return q; }   // b > 0
static int posMod(int a, int b) { int m = a % b; return m < 0 ? m + b : m; }
static int scrollInt() { int i = (int)gScroll; if ((float)i > gScroll) i--; return i; }

// colore attenuato in base all'ora (0 giorno, 1 alba/tramonto, 2 notte)
static u16 dimColor(u16 c, int phase) {
  if (phase == 0) return c;
  if (phase == 1) return lerp565(c, rgb(110, 60, 100), 22, 100);
  return lerp565(c, C_BLACK, 55, 100);
}

struct HillCfg { u8 type, hb, amp; u16 p1, p2; };   // type 0 = colline morbide, 1 = montagne a punta
static const HillCfg HILLS[6][2] = {
  { {0, 18, 22, 240, 96}, {0, 10, 16, 120, 80} },   // prato
  { {0, 16, 18, 240, 96}, {0,  8, 12, 120, 80} },   // deserto
  { {1, 24, 34,  96,  0}, {1, 12, 24,  48,  0} },   // bosco
  { {1, 36, 56, 240,  0}, {1, 18, 30,  96,  0} },   // vulcano
  { {1, 36, 44, 120,  0}, {1, 16, 26,  60,  0} },   // roccia
  { {1, 36, 46, 120,  0}, {1, 18, 28,  80,  0} }    // neve
};

static u16 hillColor(int biome, int layer) {
  static const u8 C[6][2][3] = {
    { {120,190,130}, { 84,160, 96} }, { {236,214,150}, {222,194,124} }, { { 46,100, 84}, { 30, 78, 62} },
    { { 84, 48, 60}, { 60, 34, 44} }, { {150,150,160}, {110,110,122} }, { {205,220,240}, {170,190,222} } };
  return rgb(C[biome][layer][0], C[biome][layer][1], C[biome][layer][2]);
}

static void buildHills(int biome) {
  for (int l = 0; l < 2; l++) {
    const HillCfg &c = HILLS[biome][l];
    for (int x = 0; x < HP; x++) {
      int h;
      if (c.type == 0) {
        float a = 0.5f + 0.5f * (float)sin(2.0 * PI_F * x / c.p1);
        float b = 0.4f * (float)sin(2.0 * PI_F * x / c.p2 + 1.3);
        h = c.hb + (int)(c.amp * (a + b));
      } else {
        int t = (x % c.p1) * 200 / c.p1;          // 0..199
        h = c.hb + c.amp * (t < 100 ? t : 200 - t) / 100;
      }
      if (h < 2) h = 2;
      if (h > 120) h = 120;
      hillTbl[l][x] = (u8)h;
    }
  }
  hillBiome = biome;
}

static void drawHills(int biome, int phase) {
  if (hillBiome != biome) buildHills(biome);
  static const int SPEED[2] = { 15, 30 };           // % dello scorrimento del terreno vicino
  for (int l = 0; l < 2; l++) {
    u16 col = dimColor(hillColor(biome, l), phase);
    int pos = posMod(scrollInt() * SPEED[l] / 100, HP);
    for (int x = 0; x < GW; x++) {
      int h = hillTbl[l][(x + pos) % HP];
      fillRect(x, 160 - h, 1, h, col);
    }
  }
}

static void fillTri(int cx, int top, int bot, int hw, u16 c) {
  int hgt = bot - top;
  if (hgt <= 0) return;
  for (int y = top; y <= bot; y++) {
    int w = (y - top) * hw / hgt;
    fillRect(cx - w, y, 2 * w + 1, 1, c);
  }
}

static void objTree(int x, u32 k, int base, int phase) {
  int h = 22 + (int)(k * 7 % 9);
  fillRect(x - 2, base - h / 2, 5, h / 2 + 1, dimColor(rgb(110, 70, 40), phase));
  int top = base - h - 10, bot = base - h / 2 + 4;
  fillEllipse(x, (top + bot) / 2, 12, (bot - top) / 2, dimColor(rgb(48, 130, 64), phase));
  fillEllipse(x - 3, (top + bot) / 2 - 2, 7, (bot - top) / 3, dimColor(rgb(70, 160, 80), phase));
}

static void objPine(int x, u32 k, int base, u16 leaf, bool snow, int phase) {
  int h = 34 + (int)(k * 11 % 12);
  fillRect(x - 2, base - 5, 5, 6, dimColor(rgb(80, 56, 36), phase));
  u16 col = dimColor(leaf, phase);
  for (int j = 0; j < 3; j++) {
    int top = base - h + j * h / 4;
    int bot = base - 4 - (2 - j) * h / 7;
    int hw = 8 + j * 5;
    fillTri(x, top, bot, hw, col);
    if (snow) fillTri(x, top, top + (bot - top) / 2, hw / 2, dimColor(rgb(240, 246, 255), phase));
  }
}

static void objCactus(int x, u32 k, int base, int phase) {
  int h = 22 + (int)(k * 5 % 10);
  u16 c = dimColor(rgb(58, 130, 70), phase);
  fillRect(x - 3, base - h, 7, h + 1, c);
  fillRect(x - 11, base - h / 2 - 8, 5, 13, c);
  fillRect(x - 11, base - h / 2 + 2, 9, 4, c);
  fillRect(x + 7, base - h / 2 - 13, 5, 13, c);
  fillRect(x + 3, base - h / 2 - 3, 9, 4, c);
}

static void objBoulder(int x, u32 k, int y, u16 col, u16 col2, int phase) {
  int w = 10 + (int)(k * 3 % 9), h = 8 + (int)(k * 5 % 8);
  fillEllipse(x, y - h / 2, w, h / 2 + 1, dimColor(col, phase));
  fillEllipse(x - w / 3, y - h * 2 / 3, w / 3 + 1, h / 4 + 1, dimColor(col2, phase));
}

// strato medio (60% dello scorrimento): alberi, cactus, massi sul bordo lontano del terreno
static void drawMidLayer(int biome, int phase) {
  static const int PERIOD[6] = { 86, 110, 54, 96, 80, 70 };
  int per = PERIOD[biome];
  int pos = scrollInt() * 60 / 100;
  int mod = posMod(pos, per), fl = floorDiv(pos, per);
  for (int i = 0; i < GW / per + 3; i++) {
    int x = (i - 1) * per - mod;
    u32 k = (u32)(fl + i - 1);
    switch (biome) {
      case 0: objTree(x + 10, k, 157, phase); break;
      case 1: objCactus(x + 14, k, 158, phase); break;
      case 2: objPine(x + 10, k, 159, rgb(24, 86, 56), false, phase); break;
      case 3: objBoulder(x + 12, k, 159, rgb(70, 46, 48), rgb(100, 66, 64), phase); break;
      case 4: objBoulder(x + 12, k + 3, 159, rgb(120, 116, 112), rgb(150, 146, 140), phase); break;
      default: objPine(x + 10, k, 159, rgb(46, 92, 86), true, phase); break;
    }
  }
}

static void nearFlower(int x, int y, u32 k, int phase) {
  static const u8 C[4][3] = { {255,120,160}, {255,230,90}, {250,250,250}, {150,170,255} };
  fillRect(x, y, 1, 5, dimColor(rgb(40, 110, 50), phase));
  fillRect(x - 1, y - 2, 3, 3, dimColor(rgb(C[k % 4][0], C[k % 4][1], C[k % 4][2]), phase));
  fillRect(x, y - 1, 1, 1, dimColor(rgb(250, 200, 60), phase));
}
static void nearTuft(int x, int y, u16 col) {
  for (int dx = -3; dx <= 3; dx += 3) drawLine(x + dx, y, x + dx - 1, y - 5, col);
}
static void nearMushroom(int x, int y, int phase) {
  fillRect(x - 1, y - 3, 3, 4, dimColor(rgb(240, 230, 210), phase));
  fillEllipse(x, y - 5, 4, 3, dimColor(rgb(220, 60, 60), phase));
  fillRect(x - 1, y - 6, 1, 1, dimColor(C_WHITE, phase));
}

// strato vicino (100%): disegnato DOPO il Pokemon, e' il piu' veloce
static void drawNearLayer(int biome, int phase, u32 now) {
  const int per = 44;
  int pos = scrollInt();
  int mod = posMod(pos, per), fl = floorDiv(pos, per);
  for (int i = 0; i < GW / per + 3; i++) {
    int x = (i - 1) * per - mod + 5;
    u32 k = (u32)(fl + i - 1);
    int y = 180 + (int)(k * 13 % 14);
    switch (biome) {
      case 0: if (k % 3) nearFlower(x, y, k, phase); else nearTuft(x, y + 4, dimColor(rgb(50, 130, 60), phase)); break;
      case 1: if (k % 2) objBoulder(x + 3, k, y + 3, rgb(176, 150, 100), rgb(200, 176, 126), phase);
              else nearTuft(x, y + 4, dimColor(rgb(150, 130, 70), phase)); break;
      case 2: if (k % 3 == 0) nearMushroom(x, y + 2, phase); else nearTuft(x, y + 4, dimColor(rgb(24, 86, 56), phase)); break;
      case 3: if (k % 2) fillRect(x, y - (int)((now / 120 + k * 2) % 6), 2, 2, rgb(255, 170, 60));
              else objBoulder(x + 3, k, y + 3, rgb(84, 50, 48), rgb(112, 70, 64), phase); break;
      case 4: if (k % 2) objBoulder(x + 3, k, y + 3, rgb(110, 106, 102), rgb(136, 132, 126), phase);
              else nearTuft(x, y + 4, dimColor(rgb(84, 100, 70), phase)); break;
      default: if (k % 2) fillEllipse(x + 8, y, 8, 3, rgb(250, 252, 255));
               else nearTuft(x, y + 4, dimColor(rgb(180, 200, 225), phase)); break;
    }
  }
}

static int scenePhase(bool sleeping);
static void drawSceneFront(int biome, u32 now) {
  drawNearLayer((biome >= 0 && biome <= 5) ? biome : 0, scenePhase(false), now);
}

static int scenePhase(bool sleeping) {
  int hour = sceneHour();
  if (sleeping) return 2;
  if (hour >= 8 && hour <= 17) return 0;
  if (hour == 5 || hour == 6 || hour == 7 || hour == 18 || hour == 19) return 1;
  return 2;
}

static void drawScene(int biome, bool sleeping, u32 now) {
  int phase = scenePhase(sleeping);   // 0 giorno, 1 alba/tramonto, 2 notte
  if (biome < 0 || biome > 5) biome = 0;

  u16 top, hor;
  if (phase == 0)      { top = rgb(70, 140, 225); hor = rgb(175, 220, 250); }
  else if (phase == 1) { top = rgb(70, 80, 140);  hor = rgb(250, 175, 115); }
  else                 { top = rgb(8, 12, 36);    hor = rgb(30, 40, 92); }
  int skyH = 160 - SCENE_TOP;
  for (int y = 0; y < skyH; y++)
    fillRect(0, SCENE_TOP + y, GW, 1, lerp565(top, hor, y, skyH));

  if (phase == 2) {
    static const u8 STARS[8][2] = { {20,40},{70,60},{110,34},{150,70},{200,44},{35,100},{95,110},{215,96} };
    for (int i = 0; i < 8; i++) {
      u16 c = (((now / 400) + i) % 5 == 0) ? C_TEXT : rgb(150, 160, 200);
      fillRect(STARS[i][0], STARS[i][1], 2, 2, c);
    }
    fillCircle(190, 56, 12, rgb(235, 235, 215));
    fillCircle(196, 52, 11, lerp565(top, hor, 30, skyH));
  } else {
    fillCircle(190, 56, 12, phase == 0 ? rgb(255, 230, 90) : rgb(255, 150, 70));
    int cx = (int)((now / 120) % 340) - 50;
    fillEllipse(cx, 64, 22, 7, rgb(245, 248, 255));
    fillEllipse(cx + 14, 59, 14, 7, rgb(245, 248, 255));
    int c2 = (int)((now / 170 + 160) % 340) - 50;
    fillEllipse(c2, 100, 18, 6, rgb(240, 244, 252));
  }

  drawHills(biome, phase);

  u16 g1, g2;
  switch (biome) {
    case 1:  g1 = rgb(228, 208, 142); g2 = rgb(205, 180, 110); break;
    case 2:  g1 = rgb(54, 128, 64);   g2 = rgb(36, 96, 48);    break;
    case 3:  g1 = rgb(150, 72, 52);   g2 = rgb(110, 50, 38);   break;
    case 4:  g1 = rgb(132, 128, 124); g2 = rgb(100, 96, 94);   break;
    case 5:  g1 = rgb(236, 242, 252); g2 = rgb(200, 215, 235); break;
    default: g1 = rgb(96, 176, 84);   g2 = rgb(68, 140, 62);   break;
  }
  if (phase == 2) { g1 = lerp565(g1, C_BLACK, 55, 100); g2 = lerp565(g2, C_BLACK, 55, 100); }
  fillRect(0, 160, GW, SCENE_BOTTOM - 160, g2);
  fillRect(0, 160, GW, 6, g1);
  drawMidLayer(biome, phase);
}

// ---------------------------------------------------------------------------
// bicho
// ---------------------------------------------------------------------------
static int spriteScale4(const PmdMon &m, int targetH) {
  int h = m.acts[PMD_IDLE].h ? m.acts[PMD_IDLE].h : 32;
  int s = targetH * 4 / h;
  if (s < 4) s = 4;
  if (s > 16) s = 16;
  return s;
}

static void drawAct(const PmdMon &m, int actId, int cx, int groundY, u32 t, bool loop,
                    int scale4, bool sil, u16 silCol) {
  const PmdAct &a = m.acts[actId];
  if (!a.frames) return;
  u8 fi = pmdFrameAt(a, t, loop);
  const u8 *fr = a.data + (u32)fi * a.w * a.h;
  int x0 = cx - a.w * scale4 / 8;
  int y0 = groundY - (a.base ? a.base : a.h) * scale4 / 4;
  drawIndexed(fr, a.w, a.h, m.pal, m.palCount, x0, y0, scale4, false, sil, silCol);
}

static void behNext(u32 now) {
  beh.t0 = now;
  int r = rnd(100);
  if (r < 35 && (mon.has(PMD_WALKL) || mon.has(PMD_WALKR))) {
    beh.mode = 1;
    beh.targetX = (float)(55 + rnd(130));
    beh.until = now + 12000;
    beh.last = 0;
  } else if (r < 60) {
    static const u8 flair[3] = { PMD_POSE, PMD_NOD, PMD_BREATH };
    u8 pick[3]; int n = 0;
    for (int i = 0; i < 3; i++) if (mon.has(flair[i])) pick[n++] = flair[i];
    if (n) {
      beh.mode = 2;
      beh.act = pick[rnd(n)];
      beh.until = now + pmdActTotalMs(mon.acts[beh.act]);
      return;
    }
    beh.mode = 0;
    beh.until = now + 2000 + rnd(3000);
  } else {
    beh.mode = 0;
    beh.until = now + 2000 + rnd(3000);
  }
}

// ombra, uovo, cacche, cuori...
static void drawShadow(int cx, int rx) { fillEllipse(cx, GROUND_Y + 2, rx, 4, rgb(0, 0, 0)); }

static void drawEgg(int cx, u32 now) {
  static const s8 WOB[8] = { 0, 1, 2, 1, 0, -1, -2, -1 };
  int wob = pet.eggCracks() ? WOB[(now / 120) % 8] * 2 : WOB[(now / 300) % 8];
  int ex = cx + wob, ey = GROUND_Y - 36;
  int rar = pet.eggRarity();
  u16 base = rgb(242, 236, 216);
  u16 spot = rar == R_LEGENDARIO ? rgb(240, 190, 50) : rar == R_RARO ? rgb(90, 150, 230) : rgb(196, 176, 140);
  drawShadow(cx, 26);
  fillEllipse(ex, ey, 27, 35, base);
  fillEllipse(ex - 9, ey - 10, 6, 5, spot);
  fillEllipse(ex + 10, ey + 2, 7, 6, spot);
  fillEllipse(ex - 4, ey + 17, 5, 4, spot);
  fillEllipse(ex + 8, ey - 18, 4, 3, spot);
  int c = pet.eggCracks();
  if (c >= 1) { drawLine(ex - 6, ey - 24, ex, ey - 14, rgb(90, 70, 50)); drawLine(ex, ey - 14, ex - 5, ey - 6, rgb(90, 70, 50)); }
  if (c >= 2) { drawLine(ex + 8, ey - 10, ex + 2, ey, rgb(90, 70, 50)); drawLine(ex + 2, ey, ex + 10, ey + 8, rgb(90, 70, 50)); }
  if (rar == R_LEGENDARIO && ((now / 250) & 1)) {
    fillRect(ex + 26, ey - 30, 3, 3, rgb(255, 240, 150));
    fillRect(ex - 30, ey - 10, 3, 3, rgb(255, 240, 150));
  }
}

static void drawPoops() {
  static const int PX[3] = { 40, 196, 28 };
  for (int i = 0; i < pet.poops && i < 3; i++) {
    int x = PX[i], y = GROUND_Y - 2;
    fillEllipse(x, y, 9, 4, rgb(110, 70, 36));
    fillEllipse(x, y - 5, 7, 4, rgb(125, 82, 42));
    fillEllipse(x, y - 10, 4, 3, rgb(140, 92, 48));
    fillRect(x - 3, y - 6, 2, 2, C_WHITE);
    fillRect(x + 2, y - 6, 2, 2, C_WHITE);
  }
}

static void drawSleepZ(int cx, int top, u32 now) {
  int k = (int)((now / 500) % 3);
  drawText("z", cx + 22, top - 4 - k * 4, C_TEXT, FONT_M, AL_LEFT);
  drawText("Z", cx + 32, top - 16 - k * 4, C_TEXT, FONT_L, AL_LEFT);
}

static void drawEvolveFX(u32 now) {
  float t = pet.evolveT();
  int cx = 120, gy = GROUND_Y;
  int sNew = mon.loaded ? spriteScale4(mon, 105) : 8;
  int sOld = monPrev.loaded ? spriteScale4(monPrev, 105) : sNew;
  int cy = gy - 52;

  // alone e raggi
  int r = (int)(20 + t * 70);
  u16 halo = lerp565(rgb(255, 255, 255), rgb(255, 220, 120), (int)(t * 100), 100);
  fillCircle(cx, cy, r, lerp565(halo, rgb(20, 24, 40), (int)(t * 60), 100));
  for (int i = 0; i < 12; i++) {
    int a = (int)((now / 10) % 360) + i * 30;
    // seno/coseno approssimati con tabella a 12 direzioni ruotata a scatti
    static const int CO[12] = { 100, 87, 50, 0, -50, -87, -100, -87, -50, 0, 50, 87 };
    int ca = CO[(a / 30) % 12], sa = CO[((a / 30) + 9) % 12];
    int len = 40 + (int)(t * 90);
    drawLine(cx, cy, cx + ca * len / 100, cy + sa * len / 100, rgb(255, 245, 190));
  }

  bool showNew;
  bool sil = true;
  if (t < 0.15f) { showNew = false; sil = false; }
  else if (t > 0.85f) { showNew = true; sil = false; }
  else {
    int period = 220 - (int)(t * 150);
    if (period < 60) period = 60;
    showNew = ((now / period) & 1) != 0;
  }
  if (showNew) {
    if (mon.loaded) drawAct(mon, PMD_IDLE, cx, gy, now, true, sNew, sil, C_WHITE);
  } else {
    if (monPrev.loaded) drawAct(monPrev, PMD_IDLE, cx, gy, now, true, sOld, sil, C_WHITE);
    else if (mon.loaded) drawAct(mon, PMD_IDLE, cx, gy, now, true, sNew, sil, C_WHITE);
  }
}

static void drawPetFallback(int cx, const char *name) {
  u16 col = DEX_TBL[pet.speciesId > 0 ? pet.speciesId : 0].accent;
  fillCircle(cx, GROUND_Y - 30, 30, col);
  char ini[2] = { name[0], 0 };
  drawText(ini, cx, GROUND_Y - 44, C_WHITE, FONT_L, AL_CENTER);
}

static const char *petName() {
  if (pet.isEgg()) return T(S_EGG);
  if (pet.nick[0]) return pet.nick;
  return DEX_TBL[pet.speciesId].name;
}

static void drawPet(u32 now) {
  if (pet.isEgg()) { drawEgg(120, now); return; }

  if (pet.evolving()) { drawEvolveFX(now); return; }

  float cerT = pet.ceremonyT();
  int px = (int)beh.x;
  int gy = GROUND_Y;
  bool visible = true;
  bool plain = false;     // comportamento normale (non dorme, non mangia, niente cerimonie)
  int act = PMD_IDLE;
  bool loop = true;
  PetMood m = pet.mood();

  if (pet.ceremony == CER_FAREWELL) {
    gy -= (int)(cerT * 50);            // sale lentamente
    if (cerT > 0.92f) visible = false;
  } else if (pet.ceremony == CER_RUNAWAY) {
    px -= (int)(cerT * 220);           // scappa a sinistra
    act = PMD_WALKL;
  } else if (pet.ceremony == CER_RELEASE) {
    px += (int)(cerT * 220);           // torna libero, verso destra
    act = PMD_WALKR;
  } else if (m == MOOD_SLEEPING && mon.has(PMD_SLEEP)) {
    act = PMD_SLEEP; beh.mode = 0;
  } else if (m == MOOD_EATING && mon.has(PMD_EAT)) {
    act = PMD_EAT;
  } else if (m == MOOD_SAD && mon.has(PMD_HURT)) {
    act = PMD_HURT;
  } else {
    plain = true;
    if (travelState == 2) {
      // fase "in cammino": il Pokemon resta al centro e lo sfondo scorre
      u32 dt = scrollLast ? now - scrollLast : 100;
      if (dt > 300) dt = 300;
      scrollLast = now;
      gScroll += travelDir * 30.0f * dt / 1000.0f;
      beh.x = 120.0f; beh.mode = 0; beh.until = now + 1000;
      act = travelDir > 0 ? PMD_WALKR : PMD_WALKL;
      if (!mon.has(act)) act = travelDir > 0 ? PMD_WALKL : PMD_WALKR;
      if (now > travelUntil) {
        travelState = 0; scrollLast = 0;
        nextTravel = now + 20000 + rnd(25000);     // poi una fase ferma di 20-45 s
        behNext(now);
      }
    } else {
      if (travelState == 0) {
        if (!nextTravel) nextTravel = now + 12000 + rnd(12000);
        if (now > nextTravel && beh.mode != 2 && (mon.has(PMD_WALKL) || mon.has(PMD_WALKR))) {
          travelState = 1;                          // prima va al centro
          travelDir = rnd(2) ? 1 : -1;
          beh.mode = 1; beh.targetX = 120.0f; beh.until = now + 8000; beh.last = 0;
        }
      }
      if (now > beh.until) { if (travelState == 1) travelState = 0; behNext(now); }
      if (beh.mode == 1) {
        float d = beh.targetX - beh.x;
        if (d < 4 && d > -4) {
          if (travelState == 1) {
            travelState = 2;                        // arrivato al centro: parte lo scorrimento
            travelUntil = now + 10000 + rnd(10000); // 10-20 s di cammino
            scrollLast = 0; beh.x = 120.0f; beh.mode = 0; beh.until = now + 1000;
          } else behNext(now);
        } else {
          u32 dt = beh.last ? now - beh.last : 100;
          if (dt > 300) dt = 300;
          beh.last = now;
          float step = 30.0f * dt / 1000.0f;
          if (step > (d > 0 ? d : -d)) step = d > 0 ? d : -d;
          beh.x += d > 0 ? step : -step;
          act = d > 0 ? PMD_WALKR : PMD_WALKL;
        }
      } else if (beh.mode == 2) {
        act = beh.act; loop = false;
      }
    }
    px = (int)beh.x;
  }
  if (!plain) { travelState = 0; scrollLast = 0; }
  if (!mon.has(act)) act = PMD_IDLE;

  if (visible) {
    drawShadow(px, 24);
    if (mon.loaded) {
      int s4 = spriteScale4(mon, 105);
      drawAct(mon, act, px, gy, now - beh.t0, loop || act == PMD_IDLE, s4, false, C_WHITE);
      if (m == MOOD_SLEEPING) drawSleepZ(px, gy - mon.acts[PMD_IDLE].h * s4 / 4, now);
    } else {
      drawPetFallback(px, petName());
    }
  }

  if (pet.showHeart() || pet.ceremony == CER_FAREWELL || pet.ceremony == CER_RELEASE) {
    int base = pet.ceremony != CER_NONE ? (int)((now / 15) % 90) : (int)((now / 12) % 40);
    drawHeart(px + 40, gy - 90 - base / 2, 3, rgb(255, 90, 130));
    if (pet.ceremony != CER_NONE) drawHeart(px - 36, gy - 70 - ((base + 40) % 90) / 2, 2, rgb(255, 130, 170));
  }
  if (m == MOOD_EATING) {
    int fall = (int)((now / 20) % 50);
    drawBerry(px, gy - 120 + fall, 6, rgb(224, 72, 72));
  }
}

// ---------------------------------------------------------------------------
// schermata principale
// ---------------------------------------------------------------------------
static void drawBar(int y, const char *label, int val) {
  drawText(label, 6, y - 2, C_DIM, FONT_S, AL_LEFT);
  fillRoundRect(64, y, 150, 10, 3, C_BAR_BG);
  u16 col = val > 50 ? C_GRN : val > 25 ? C_YEL : C_RED;
  if (val > 0) fillRoundRect(64, y, maxi(4, 150 * val / 100), 10, 3, col);
  drawText(F("%d", val), 234, y - 2, C_DIM, FONT_S, AL_RIGHT);
}

static void drawBtnIcon(int i, int cx, int cy, bool sleeping) {
  switch (i) {
    case 0: drawBerry(cx, cy + 2, 8, rgb(224, 72, 72)); break;
    case 1:   // pokeball
      fillCircle(cx, cy, 10, C_WHITE);
      for (int r = -10; r < -1; r++) {
        int w = 0;
        while ((w + 1) * (w + 1) + r * r <= 100) w++;
        fillRect(cx - w, cy + r, 2 * w + 1, 1, rgb(224, 72, 72));
      }
      fillRect(cx - 10, cy - 1, 21, 2, C_BLACK);
      fillCircle(cx, cy, 4, C_BLACK);
      fillCircle(cx, cy, 2, C_WHITE);
      break;
    case 2:
      if (sleeping) {   // sole: sveglia
        fillCircle(cx, cy, 6, rgb(255, 220, 80));
        drawLine(cx - 11, cy, cx - 8, cy, rgb(255, 220, 80));
        drawLine(cx + 8, cy, cx + 11, cy, rgb(255, 220, 80));
        drawLine(cx, cy - 11, cx, cy - 8, rgb(255, 220, 80));
        drawLine(cx, cy + 8, cx, cy + 11, rgb(255, 220, 80));
      } else {          // luna: dormi
        fillCircle(cx, cy, 9, rgb(250, 230, 130));
        fillCircle(cx + 5, cy - 3, 8, C_BTN);
      }
      break;
    case 3:
      fillCircle(cx - 5, cy + 3, 6, rgb(200, 230, 255));
      fillCircle(cx + 6, cy - 2, 5, rgb(200, 230, 255));
      fillCircle(cx + 1, cy - 8, 3, rgb(200, 230, 255));
      break;
    default:
      fillRect(cx - 9, cy - 7, 18, 3, C_TEXT);
      fillRect(cx - 9, cy - 1, 18, 3, C_TEXT);
      fillRect(cx - 9, cy + 5, 18, 3, C_TEXT);
      break;
  }
}

static const char *statusMsg() {
  if (pet.isEgg()) {
    if (pet.eggCracks()) return T(S_EGG_CRACK);
    if (pet.eggRarity() == R_LEGENDARIO) return T(S_EGG_LEGEND);
    if (pet.eggRarity() == R_RARO) return T(S_EGG_RARE);
    return T(S_EGG_TAP);
  }
  if (pet.evolving()) return T(S_ST_EVOLVING);
  if (pet.sleeping) return T(S_ST_SLEEP);
  if (pet.eating()) return pet.showHeart() ? T(S_ST_LIKES) : T(S_ST_EATING);
  if (pet.fullness < 30) return T(S_ST_HUNGRY);
  if (pet.hygiene < 30 || pet.poops >= 2) return T(S_ST_BATH);
  if (pet.energy < 25) return T(S_ST_TIRED);
  if (pet.lowestStat() < 25) return T(S_ST_SAD);
  if (pet.weight > 50) return T(S_ST_CHUBBY);
  if (pet.shiny) return T(S_ST_SHINY);
  return T(S_ST_HAPPY);
}

static void specialButton(const char **label, u16 *col, int *kind) {
  *label = 0; *kind = 0; *col = C_RED;
  if (pet.ceremony != CER_NONE || pet.evolving() || pet.isEgg()) return;
  if (pet.canRunawayNow()) { *label = T(S_RUN_BTN); *col = rgb(70, 60, 90); *kind = 3; return; }
  if (pet.wantEvolveButton()) { *label = T(S_EVO_BTN); *col = C_RED; *kind = 1; return; }
  if (pet.wantFarewellButton()) { *label = T(S_FAR_BTN); *col = rgb(210, 160, 30); *kind = 2; return; }
}

static void drawFeedMenu() {
  fillRoundRect(8, 112, 224, 72, 8, C_BG);
  frameRect(8, 112, 224, 72, C_DIM);
  static const u16 COLS[3] = { rgb(224, 72, 72), rgb(70, 120, 230), rgb(80, 190, 90) };
  for (int i = 0; i < 4; i++) {
    int x = 16 + i * 54, y = 120;
    fillRoundRect(x, y, 50, 56, 6, C_BTN);
    if (i < 3) {
      drawBerry(x + 25, y + 26, 11, COLS[i]);
      if (pet.berryKnown && pet.lovesBerry((u8)i)) drawHeart(x + 40, y + 4, 2, rgb(255, 90, 130));
      drawText(i == 0 ? T(S_BERRY_RED) : i == 1 ? T(S_BERRY_BLUE) : T(S_BERRY_GREEN),
               x + 25, y + 42, C_DIM, FONT_S, AL_CENTER);
    } else {
      fillCircle(x + 25, y + 26, 10, rgb(240, 120, 190));
      fillRect(x + 12, y + 22, 5, 8, rgb(240, 120, 190));
      fillRect(x + 34, y + 22, 5, 8, rgb(240, 120, 190));
      drawText("+12", x + 25, y + 42, C_DIM, FONT_S, AL_CENTER);
    }
  }
}

static void drawDialog() {
  fillRoundRect(16, 84, 208, 112, 8, C_BG);
  frameRect(16, 84, 208, 112, C_TEXT);
  const char *q = "", *yes = "", *no = "";
  if (dlg == DLG_RELEASE) { q = F(T(S_Q_RELEASE), petName()); yes = T(S_YES); no = T(S_NO); }
  else if (dlg == DLG_EVOLVE) { q = F(T(S_Q_EVOLVE), petName()); yes = T(S_Q_EVOLVE_YES); no = T(S_Q_EVOLVE_NO); }
  else if (dlg == DLG_FAREWELL) { q = F(T(S_Q_FAREWELL), petName()); yes = T(S_Q_FAREWELL_YES); no = T(S_Q_FAREWELL_NO); }
  drawWrapped(q, 26, 96, 188, C_TEXT, FONT_M, 18, AL_CENTER);
  drawButton(26, 150, 90, 34, yes, FONT_M, true);
  drawButton(124, 150, 90, 34, no, FONT_M, false);
}

static void drawCeremonyText() {
  const char *m = 0;
  if (pet.ceremony == CER_FAREWELL) m = F(T(S_CER_FAREWELL), petName());
  else if (pet.ceremony == CER_RUNAWAY) m = F(T(S_CER_RUNAWAY), petName());
  else if (pet.ceremony == CER_RELEASE) m = F(T(S_CER_RELEASE), petName());
  if (!m) return;
  fillRect(0, 214, GW, 54, rgb(0, 0, 0));
  drawWrapped(m, 10, 220, 220, C_TEXT, FONT_M, 18, AL_CENTER);
}

static void renderMain(u32 now) {
  ensureMon();
  clearScreen(C_BG);

  int biome = pet.isEgg() ? 0 : DEX_TBL[pet.speciesId].biome;
  drawScene(biome, pet.sleeping && !pet.isEgg(), now);
  drawPoops();
  drawPet(now);
  drawSceneFront(biome, now);

  // runaway: pioggia
  if (pet.ceremony == CER_RUNAWAY) {
    fillRect(0, SCENE_TOP, GW, SCENE_BOTTOM - SCENE_TOP, rgb(10, 12, 24));
    for (int i = 0; i < 40; i++) {
      int x = (i * 37 + (int)(now / 8)) % GW;
      int y = SCENE_TOP + (i * 53 + (int)(now / 4)) % (SCENE_BOTTOM - SCENE_TOP);
      drawLine(x, y, x - 2, y + 7, rgb(120, 140, 190));
    }
    drawPet(now);
  }

  // intestazione
  SYSTEMTIME st; GetLocalTime(&st);
  const char *left = pet.isEgg() ? T(S_EGG)
      : F("%s  %s %d", petName(), T(S_LEVEL), pet.level());
  drawHeader(left, F("%02d:%02d", st.wHour, st.wMinute));
  if (pet.streak >= 2 && !pet.isEgg())
    drawText(F("%s %d", T(S_STREAK), pet.streak), 6, 28, C_ACC, FONT_S, AL_LEFT);

  // bottone speciale
  const char *sl; u16 sc; int kind;
  specialButton(&sl, &sc, &kind);
  if (sl) {
    fillRoundRect(55, 30, 130, 28, 8, sc);
    frameRect(55, 30, 130, 28, C_WHITE);
    drawText(sl, 120, 35, C_WHITE, FONT_M, AL_CENTER);
  }

  // messaggio
  if (pet.ceremony != CER_NONE) {
    drawCeremonyText();
  } else {
    int h = drawWrapped(statusMsg(), 4, 202, 232, rgb(200, 210, 230), FONT_S, 13, AL_CENTER);
    (void)h;
    if (gSpritesMissing && !pet.isEgg())
      drawWrapped(T(S_NO_SPRITES), 4, 188, 232, C_YEL, FONT_S, 12, AL_CENTER);

    if (!pet.isEgg()) {
      drawBar(224, T(S_BAR_FOOD), pet.fullness);
      drawBar(237, T(S_BAR_JOY), pet.joy);
      drawBar(250, T(S_BAR_ENE), pet.energy);
      drawBar(263, T(S_BAR_HYG), pet.hygiene);
    }
  }

  // pulsanti
  static const int LBL[5] = { S_BTN_FEED, S_BTN_PLAY, S_BTN_LIGHT, S_BTN_BATH, S_BTN_MENU };
  bool off = pet.ceremony != CER_NONE;
  for (int i = 0; i < 5; i++) {
    int x = 3 + i * 47;
    fillRoundRect(x, 276, 44, 42, 7, C_BTN);
    if (!(off && i < 4) && !(pet.isEgg() && i < 4)) drawBtnIcon(i, x + 22, 291, pet.sleeping);
    drawText(i == 2 && pet.sleeping ? T(S_BTN_LIGHT) : T(LBL[i]), x + 22, 302, C_DIM, FONT_S, AL_CENTER);
  }

  if (pet.showMilestone()) {
    fillRoundRect(30, 64, 180, 30, 8, rgb(60, 40, 100));
    drawText(F("%s %d!", T(S_STREAK), pet.lastMilestone), 120, 70, C_ACC, FONT_M, AL_CENTER);
  }
  if (pet.showMedal()) {
    int n = 0;
    for (int i = 0; i < MED_COUNT; i++) if (pet.newMedal & (1 << i)) n = i;
    fillRoundRect(20, 64, 200, 30, 8, rgb(70, 50, 20));
    drawText(medalName(n), 120, 70, C_ACC, FONT_M, AL_CENTER);
  }

  if (timeLeft(feedMenuUntil)) drawFeedMenu();
  if (dlg) drawDialog();
}

// ---------------------------------------------------------------------------
// scelta iniziale
// ---------------------------------------------------------------------------
static const s16 STARTERS[3] = { 1, 4, 7 };

static void drawThumbAt(int dex, int cx, int cy, int scale4, bool sil) {
  const u8 *t = thumbs.get(dex);
  if (!t) return;
  int w = t[0], h = t[1], n = t[2];
  u16 pal[256];
  for (int i = 0; i < n && i < 256; i++) pal[i] = thumbPal(t, i);
  const u8 *idx = t + 3 + n * 2;
  drawIndexed(idx, w, h, pal, n, cx - w * scale4 / 8, cy - h * scale4 / 8, scale4, false, sil, rgb(56, 62, 82));
}

static void renderStarter() {
  clearScreen(C_BG);
  drawHeader(T(S_CHOOSE_STARTER), 0);
  for (int i = 0; i < 3; i++) {
    int x = 6 + i * 78;
    fillRoundRect(x, 50, 72, 150, 8, C_BTN);
    fillRect(x + 8, 52, 56, 4, DEX_TBL[STARTERS[i]].accent);
    if (thumbs.loaded) drawThumbAt(STARTERS[i], x + 36, 118, 7, false);
    else fillCircle(x + 36, 118, 24, DEX_TBL[STARTERS[i]].accent);
    drawText(DEX_TBL[STARTERS[i]].name, x + 36, 176, C_TEXT, FONT_S, AL_CENTER);
  }
}

// ---------------------------------------------------------------------------
// menu, scheda, pokedex, tastiera
// ---------------------------------------------------------------------------
static char kbBuf[12] = "";
static int kbLen = 0;
static const char KB_KEYS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ .-";   // 29 + DEL, OK, X

static void renderMenu() {
  clearScreen(C_BG);
  drawHeader(T(S_MENU_TITLE), T(S_MENU_ABOUT));
  const char *items[9];
  items[0] = T(S_MENU_CARD);
  items[1] = T(S_MENU_DEX);
  items[2] = T(S_MENU_TRADE);
  items[3] = T(S_MENU_RENAME);
  items[4] = T(S_MENU_LANG);
  items[5] = gSound ? T(S_MENU_SND_ON) : T(S_MENU_SND_OFF);
  items[6] = gAwake ? T(S_MENU_AWAKE_ON) : T(S_MENU_AWAKE_OFF);
  items[7] = T(S_BACK);
  items[8] = T(S_MENU_EXIT);
  for (int i = 0; i < 9; i++)
    drawButton(20, 30 + i * 31, 200, 27, items[i], FONT_M, i == 8);
}

static void drawStatBar(int y, const char *label, int val, int maxv, u16 col) {
  drawText(label, 8, y, C_DIM, FONT_S, AL_LEFT);
  fillRoundRect(60, y + 1, 130, 10, 3, C_BAR_BG);
  int w = maxv > 0 ? 130 * val / maxv : 0;
  if (w > 130) w = 130;
  if (w > 0) fillRoundRect(60, y + 1, maxi(4, w), 10, 3, col);
  drawText(F("%d", val), 232, y, C_TEXT, FONT_S, AL_RIGHT);
}

static void renderCard() {
  clearScreen(C_BG);
  static const int TITLES[4] = { S_CARD_PROFILE, S_CARD_BATTLE, S_CARD_MEDALS, S_CARD_PROGRESS };
  drawHeader(T(TITLES[cardPage]), F("%d/4", cardPage + 1));
  const DexEntry &d = DEX_TBL[pet.speciesId > 0 ? pet.speciesId : 0];
  if (pet.isEgg()) {
    drawText(T(S_EGG), 120, 120, C_DIM, FONT_L, AL_CENTER);
  } else if (cardPage == 0) {
    drawText(petName(), 120, 34, C_TEXT, FONT_L, AL_CENTER);
    drawText(F("#%03d %s%s", pet.speciesId, d.name, pet.shiny ? "  *" : ""), 120, 58, d.accent, FONT_M, AL_CENTER);
    if (mon.loaded) drawAct(mon, PMD_IDLE, 120, 170, plat_millis(), true, spriteScale4(mon, 80), false, C_WHITE);
    int days = (int)(pet.ageMinutes / 1440), hrs = (int)((pet.ageMinutes / 60) % 24), mns = (int)(pet.ageMinutes % 60);
    drawText(F("%s %d", T(S_LEVEL), pet.level()), 8, 182, C_TEXT, FONT_M, AL_LEFT);
    drawText(F("%s %s", T(S_AGE), F(T(S_DAYS_FMT), days, hrs, mns)), 232, 184, C_DIM, FONT_S, AL_RIGHT);
    drawStatBar(206, T(S_BOND), pet.bond, 100, rgb(255, 120, 160));
    drawText(F("%s: %d", T(S_STREAK), pet.streak), 8, 224, C_ACC, FONT_S, AL_LEFT);
    const char *bn = !pet.berryKnown ? T(S_BERRY_UNK)
        : (pet.speciesId % 3 == 0 ? T(S_BERRY_RED) : pet.speciesId % 3 == 1 ? T(S_BERRY_BLUE) : T(S_BERRY_GREEN));
    drawText(F("%s: %s", T(S_FAV_BERRY), bn), 8, 240, C_DIM, FONT_S, AL_LEFT);
    drawButton(150, 236, 84, 26, T(S_RENAME), FONT_S, false);
  } else if (cardPage == 1) {
    drawStatBar(40, T(S_ATK), pet.atkStat(), 260, rgb(230, 90, 80));
    drawStatBar(60, T(S_DEF), pet.defStat(), 260, rgb(90, 150, 230));
    drawStatBar(80, T(S_SPE), pet.speStat(), 260, rgb(240, 200, 70));
    drawStatBar(100, T(S_WGT), pet.weight, 100, rgb(170, 130, 100));
    drawText(F("%s %d  %s %d  %s %d", T(S_ATK), pet.trAtk, T(S_DEF), pet.trDef, T(S_SPE), pet.trSpe),
             120, 126, C_DIM, FONT_S, AL_CENTER);
    drawText(F(T(S_GAME_REC), pet.gameHi), 8, 150, C_DIM, FONT_S, AL_LEFT);
    drawText(F(T(S_GAME_REC), pet.strHi), 232, 150, C_DIM, FONT_S, AL_RIGHT);
    drawButton(30, 180, 180, 34, T(S_TRAIN), FONT_M, true);
  } else if (cardPage == 2) {
    for (int i = 0; i < MED_COUNT; i++) {
      int y = 32 + i * 31;
      bool has = pet.hasMedal((u16)(1 << i));
      fillRoundRect(6, y, 228, 28, 6, has ? rgb(70, 56, 24) : C_BTN);
      fillCircle(22, y + 14, 9, has ? C_ACC : rgb(70, 76, 96));
      drawText(medalName(i), 40, y + 2, has ? C_TEXT : C_DIM, FONT_S, AL_LEFT);
      drawText(medalDesc(i), 40, y + 15, C_DIM, FONT_S, AL_LEFT);
    }
  } else {
    int mpl = MINUTES_PER_LEVEL;
    int left = mpl - (int)(pet.ageMinutes % mpl);
    drawText(F("%s %d", T(S_LEVEL), pet.level()), 8, 36, C_TEXT, FONT_M, AL_LEFT);
    drawText(F("%s: %d min", T(S_NEXT_LVL), left), 8, 56, C_DIM, FONT_S, AL_LEFT);
    if (d.evolvesTo == 0) {
      drawText(T(S_EVO_STATUS_FINAL), 8, 84, C_ACC, FONT_M, AL_LEFT);
    } else {
      drawText(F("%s %d  ->  %s", T(S_LEVEL), d.evolveLevel + pet.careMistakes, DEX_TBL[d.evolvesTo].name),
               8, 84, C_TEXT, FONT_M, AL_LEFT);
      drawText(pet.canEvolveNow() ? T(S_EVO_STATUS_READY) : T(S_EVO_STATUS_WAIT), 8, 106,
               pet.canEvolveNow() ? C_GRN : C_DIM, FONT_S, AL_LEFT);
    }
    drawText(F("%s: %d", T(S_MISTAKES), pet.careMistakes), 8, 134, C_DIM, FONT_S, AL_LEFT);
    drawText(F(T(S_DEX_COUNT), pet.registeredCount()), 8, 154, C_TEXT, FONT_M, AL_LEFT);
    int cnt = 0;
    for (int i = 1; i <= 151; i++) if (pet.isShinyRegistered((s16)i)) cnt++;
    drawText(F("%s: %d", T(S_SHINY), cnt), 8, 178, C_ACC, FONT_S, AL_LEFT);
  }
  drawBackBtn();
  drawButton(88, 288, 70, 28, "<", FONT_L, false);
  drawButton(164, 288, 72, 28, ">", FONT_L, false);
}

#define DEX_PER_PAGE 25
#define DEX_PAGES 7

static void renderDex() {
  clearScreen(C_BG);
  drawHeader(T(S_DEX_TITLE), F(T(S_DEX_COUNT), pet.registeredCount()));
  for (int i = 0; i < DEX_PER_PAGE; i++) {
    int dex = dexPage * DEX_PER_PAGE + i + 1;
    if (dex > 151) break;
    int x = 10 + (i % 5) * 44, y = 30 + (i / 5) * 46;
    bool reg = pet.isRegistered((s16)dex);
    fillRoundRect(x, y, 42, 44, 5, reg ? C_BTN : rgb(28, 34, 52));
    if (thumbs.loaded) drawThumbAt(dex, x + 21, y + 22, 4, !reg);
    drawText(F("%d", dex), x + 3, y + 1, C_DIM, FONT_S, AL_LEFT);
    if (reg && pet.isShinyRegistered((s16)dex)) fillCircle(x + 37, y + 6, 2, C_ACC);
  }
  drawText(F(T(S_DEX_PAGE), dexPage + 1, DEX_PAGES), 120, 266, C_DIM, FONT_S, AL_CENTER);
  drawBackBtn();
  drawButton(88, 288, 70, 28, "<", FONT_L, false);
  drawButton(164, 288, 72, 28, ">", FONT_L, false);
}

static void ensureDetail() {
  if (detailFor != dexSel || detailShinyFor != dexShinyView) {
    loadMon(monDetail, dexSel, dexShinyView);
    detailFor = dexSel;
    detailShinyFor = dexShinyView;
  }
}

static void renderDexDetail(u32 now) {
  clearScreen(C_BG);
  bool reg = pet.isRegistered((s16)dexSel);
  const DexEntry &d = DEX_TBL[dexSel];
  drawHeader(reg ? d.name : T(S_DEX_UNKNOWN), F("#%03d", dexSel));
  fillRoundRect(10, 30, 220, 150, 8, rgb(30, 38, 62));
  fillRect(10, 30, 220, 4, d.accent);
  if (reg) {
    ensureDetail();
    if (monDetail.loaded) drawAct(monDetail, PMD_IDLE, 120, 168, now, true, spriteScale4(monDetail, 110), false, C_WHITE);
    else if (thumbs.loaded) drawThumbAt(dexSel, 120, 105, 12, false);
  } else if (thumbs.loaded) {
    drawThumbAt(dexSel, 120, 105, 12, true);
  }
  if (reg) {
    drawStatBar(194, T(S_ATK), d.bAtk, 150, rgb(230, 90, 80));
    drawStatBar(210, T(S_DEF), d.bDef, 150, rgb(90, 150, 230));
    drawStatBar(226, T(S_SPE), d.bSpe, 150, rgb(240, 200, 70));
    if (d.evolvesTo) drawText(F("->  %s  (%s %d)", DEX_TBL[d.evolvesTo].name, T(S_LEVEL), d.evolveLevel), 8, 246, C_DIM, FONT_S, AL_LEFT);
    if (pet.isShinyRegistered((s16)dexSel)) drawButton(150, 256, 84, 26, T(S_SHINY), FONT_S, dexShinyView);
  }
  drawBackBtn();
  drawButton(88, 288, 70, 28, "<", FONT_L, false);
  drawButton(164, 288, 72, 28, ">", FONT_L, false);
}

static void renderKeyboard() {
  clearScreen(C_BG);
  drawHeader(T(S_KB_NAME), 0);
  fillRoundRect(10, 32, 220, 30, 6, C_BAR_BG);
  drawText(F("%s_", kbBuf), 120, 38, C_TEXT, FONT_L, AL_CENTER);
  for (int i = 0; i < 32; i++) {
    int x = 6 + (i % 8) * 29, y = 80 + (i / 8) * 40;
    const char *l;
    if (i < 29) l = F("%c", KB_KEYS[i] == ' ' ? '_' : KB_KEYS[i]);
    else if (i == 29) l = "<";
    else if (i == 30) l = "OK";
    else l = "X";
    fillRoundRect(x, y, 27, 36, 5, i == 30 ? C_GRN : (i == 31 ? C_RED : C_BTN));
    drawText(l, x + 13, y + 9, C_TEXT, FONT_M, AL_CENTER);
  }
}

// ---------------------------------------------------------------------------
// minigioco: prendi le bacche
// ---------------------------------------------------------------------------
static int gameState = 0;   // 0 pronto, 1 in corso, 2 finito
static int gameScore = 0, gameMisses = 0, gamePad = 120;
static float berryX = 120, berryY = 40;
static int berryCol = 0;
static u32 gameLast = 0, gameOverUntil = 0, berryWait = 0;
static bool gameNewHi = false;
#define PAD_GROUND 300
// tasto X di uscita (minigiochi): in alto a destra, sotto l'intestazione
#define XBTN_X 204
#define XBTN_Y 28
#define XBTN_W 32
#define XBTN_H 28

static void gameSpawn() {
  berryX = (float)(20 + rnd(200));
  berryY = (float)(XBTN_Y + XBTN_H + 6);
  berryCol = rnd(3);
}

static void startGame() {
  scr = SC_GAME;
  gameState = 0; gameScore = 0; gameMisses = 0; gameNewHi = false;
  gamePad = 120; berryWait = 0;
  gameSpawn();
}

static void finishGame() {
  if (gameState == 1) {
    gameNewHi = gameScore > pet.gameHi;
    pet.playResult((u8)(gameScore > 250 ? 250 : gameScore));
  }
  gameState = 2;
  gameOverUntil = plat_millis() + 2500;
}

static void stepGame(u32 now) {
  if (gameState != 1) return;
  u32 dt = gameLast ? now - gameLast : 50;
  if (dt > 100) dt = 100;
  gameLast = now;
  if (berryWait) { if (now < berryWait) return; berryWait = 0; gameSpawn(); }
  float speed = 80.0f + gameScore * 6.0f;
  if (speed > 240.0f) speed = 240.0f;
  berryY += speed * dt / 1000.0f;
  int catchY = PAD_GROUND - 40;
  if (berryY >= catchY) {
    int dx = (int)berryX - gamePad;
    if (dx < 0) dx = -dx;
    if (dx <= 28) { gameScore++; plat_sfx(SFX_LEVEL); }
    else gameMisses++;
    berryWait = now + 250;
    berryY = -50;
    if (gameMisses >= 3) finishGame();
  }
}

static void renderGame(u32 now) {
  ensureMon();
  clearScreen(rgb(120, 190, 240));
  fillRect(0, PAD_GROUND, GW, GH - PAD_GROUND, rgb(86, 160, 80));
  drawHeader(T(S_GAME_TITLE), F(T(S_GAME_SCORE), gameScore));
  for (int i = 0; i < 3; i++) drawHeart(18 + i * 20, 30, 2, i < 3 - gameMisses ? rgb(255, 90, 130) : rgb(90, 90, 110));
  if (gameState == 1 && berryY > 0) {
    static const u16 COLS[3] = { rgb(224, 72, 72), rgb(70, 120, 230), rgb(80, 190, 90) };
    drawBerry((int)berryX, (int)berryY, 9, COLS[berryCol]);
  }
  if (mon.loaded) drawAct(mon, PMD_IDLE, gamePad, PAD_GROUND, now, true, spriteScale4(mon, 60), false, C_WHITE);
  else fillCircle(gamePad, PAD_GROUND - 24, 24, C_ACC);
  if (gameState == 0) {
    fillRoundRect(30, 120, 180, 60, 8, C_BG);
    drawText(T(S_GAME_TITLE), 120, 130, C_TEXT, FONT_M, AL_CENTER);
    drawText(T(S_SACK_START), 120, 154, C_DIM, FONT_S, AL_CENTER);
  } else if (gameState == 2) {
    fillRoundRect(30, 110, 180, 90, 8, C_BG);
    drawText(T(S_GAME_OVER), 120, 120, C_TEXT, FONT_L, AL_CENTER);
    drawText(F(T(S_GAME_SCORE), gameScore), 120, 150, C_ACC, FONT_M, AL_CENTER);
    drawText(gameNewHi ? T(S_GAME_NEWREC) : F(T(S_GAME_REC), pet.gameHi), 120, 172, C_DIM, FONT_S, AL_CENTER);
  }
  drawButton(XBTN_X, XBTN_Y, XBTN_W, XBTN_H, "X", FONT_M, false);
}

// ---------------------------------------------------------------------------
// sacco da allenamento
// ---------------------------------------------------------------------------
static int sackState = 0, sackHits = 0, sackGain = 0;
static u32 sackEnd = 0, sackOverUntil = 0, sackShake = 0;
static bool sackNewHi = false;

static void startSack() {
  scr = SC_SACK; sackState = 0; sackHits = 0; sackGain = 0; sackNewHi = false;
}

static void stepSack(u32 now) {
  if (sackState == 1 && now >= sackEnd) {
    sackNewHi = sackHits > pet.strHi;
    sackGain = pet.trainStrength((u16)sackHits);
    sackState = 2;
    sackOverUntil = now + 2800;
  }
}

static void renderSack(u32 now) {
  clearScreen(rgb(60, 52, 70));
  drawHeader(T(S_SACK_TITLE), F(T(S_SACK_HITS), sackHits));
  fillRect(0, 262, GW, 58, rgb(90, 74, 60));
  int shake = timeLeft(sackShake) ? ((now / 40) & 1 ? 6 : -6) : 0;
  fillRect(119 + shake / 2, 28, 3, 40, rgb(150, 150, 160));
  fillRoundRect(80 + shake, 66, 80, 150, 16, rgb(160, 100, 60));
  fillRect(80 + shake, 96, 80, 6, rgb(110, 66, 38));
  fillRect(80 + shake, 170, 80, 6, rgb(110, 66, 38));
  if (timeLeft(sackShake)) drawText("POW!", 120 + shake, 120, C_ACC, FONT_L, AL_CENTER);
  if (sackState == 0) {
    fillRoundRect(30, 226, 180, 30, 8, C_BG);
    drawText(T(S_SACK_START), 120, 232, C_TEXT, FONT_M, AL_CENTER);
  } else if (sackState == 1) {
    int left = (int)(sackEnd - now);
    if (left < 0) left = 0;
    fillRoundRect(20, 236, 200, 12, 4, C_BAR_BG);
    fillRoundRect(20, 236, maxi(4, 200 * left / 10000), 12, 4, C_ACC);
  } else {
    fillRoundRect(30, 222, 180, 54, 8, C_BG);
    drawText(F(T(S_SACK_GAIN), sackGain), 120, 228, C_GRN, FONT_L, AL_CENTER);
    drawText(sackNewHi ? T(S_GAME_NEWREC) : F(T(S_GAME_REC), pet.strHi), 120, 254, C_DIM, FONT_S, AL_CENTER);
  }
  drawButton(XBTN_X, XBTN_Y, XBTN_W, XBTN_H, "X", FONT_M, false);
}

// ---------------------------------------------------------------------------
// bagno
// ---------------------------------------------------------------------------
static u32 bathEnd = 0;
static void startBath() {
  scr = SC_BATH;
  bathEnd = plat_millis() + 2400;
}

static void renderBath(u32 now) {
  ensureMon();
  clearScreen(C_BG);
  drawScene(pet.isEgg() ? 0 : DEX_TBL[pet.speciesId].biome, false, now);
  drawPet(now);
  drawSceneFront(pet.isEgg() ? 0 : DEX_TBL[pet.speciesId].biome, now);
  float t = 1.0f - (float)timeLeft(bathEnd) / 2400.0f;
  int n = 8 + (int)(t * 28);
  for (int i = 0; i < n; i++) {
    int x = 20 + (i * 53) % 200;
    int y = 60 + (i * 37) % 130 - (int)(((now / 30) + i * 11) % 40);
    int r = 5 + (i * 7) % 9;
    fillCircle(x, y, r, rgb(205, 235, 255));
    fillCircle(x - r / 3, y - r / 3, maxi(1, r / 4), C_WHITE);
  }
  drawText(T(S_BATH_MSG), 120, 206, C_TEXT, FONT_M, AL_CENTER);
}

// ---------------------------------------------------------------------------
// render
// ---------------------------------------------------------------------------
// scambio di Pokemon con codice QR. Logica e messaggi in trade.cpp (uguale all'app Android);
// qui ci sono schermate, codice QR da mostrare e fotocamera per leggere quello dell'altro.
// L'animazione richiama quelle di Gen III/IV: i due Pokemon entrano nelle sfere, che si incrociano
// lungo il collegamento, poi la sfera si apre e compare il nuovo Pokemon.
// ---------------------------------------------------------------------------
static float tp_sinf(float x) { return (float)sin((double)x); }
static float tp_cosf(float x) { return (float)cos((double)x); }
static float tp_sqrtf(float x) { return (float)sqrt((double)x); }

enum {
  TX_TITLE, TX_NEARBY, TX_QR, TX_BOX, TX_EGG, TX_SEARCH, TX_SEARCH2, TX_SHOW, TX_SCAN, TX_SHOWN, TX_TOSHOW,
  TX_GOT, TX_TOGET, TX_QRHINT, TX_GIVE, TX_RECEIVE, TX_CONFIRM, TX_CANCEL, TX_WAIT, TX_WAIT2, TX_RUNNING,
  TX_DONE, TX_YOURS, TX_NEWDEX, TX_FINE, TX_SHINY, TX_PREV1, TX_PREV2, TX_BOXOK, TX_E_BAD, TX_E_LOST,
  TX_E_CANCEL, TX_E_NOSERV, TX_E_NOPERM, TX_E_OWNQR, TX_E_TOOMANY, TX_E_OTHER, TX_QRWAIT, TX_QRWAIT2, TX_PREV3, TX_E_NOCODE, TX_E_NOCAM, TX_READING, TX_COUNT
};
static const char *const TRS[2][TX_COUNT] = {
  { "SCAMBIA POK\xC9MON", "Vicino (Nearby)", "Codice QR", "Riprendi: %s Lv %d", "Un uovo non si pu\xF2 scambiare.",
    "Cerco un altro giocatore...", "L'altro deve scegliere Vicino.", "Mostra il mio codice", "Scansiona il suo codice",
    "Il tuo codice: mostrato", "Il tuo codice: da mostrare", "Codice dell'altro: ricevuto", "Codice dell'altro: da scansionare",
    "Uno mostra il codice e l'altro lo scansiona; poi ci si inverte.", "TU DAI", "RICEVI", "Conferma", "Annulla",
    "In attesa dell'altro...", "Anche l'altro deve confermare.", "Scambio in corso...", "Scambio completato!", "%s \xE8 tuo!",
    "Nuovo nel Pok\xE9" "dex!", "Fine", "Cromatico!", "Confermi: poi mostri il tuo codice e lo scambio parte.",
    "Si scambia solo se confermate entrambi.", "Ripreso dalla scatola.",
    "Dati non validi o modificati.", "Connessione persa. Nessuno ha perso il Pok\xE9mon.", "L'altro ha annullato.",
    "Servono i Google Play Services: usa il codice QR.", "Servono i permessi per cercare vicino: Bluetooth, dispositivi vicini e posizione (attiva anche il GPS).",
    "Questo \xE8 il tuo codice: scansiona quello dell'altro.", "Hai gi\xE0 scansionato un altro codice.",
    "Nearby non \xE8 partito. Attiva Bluetooth, Wi-Fi e posizione (GPS) e riprova.", "Mostra il tuo codice",
    "Poi tocca Fine", "Confermi e lo scambio parte subito.",
    "Nessun codice trovato. Avvicina la fotocamera, codice grande e ben illuminato, e riprova.",
    "Fotocamera non disponibile: scatta una foto al codice con l'app Fotocamera, poi tocca Scansiona.", "Leggo il codice..." },
  { "TRADE POK\xC9MON", "Nearby", "QR code", "Take back: %s Lv %d", "An egg can't be traded.",
    "Looking for another player...", "The other must choose Nearby.", "Show my code", "Scan their code",
    "Your code: shown", "Your code: to show", "Other's code: received", "Other's code: to scan",
    "One shows the code and the other scans it; then you swap roles.", "YOU GIVE", "YOU GET", "Confirm", "Cancel",
    "Waiting for the other...", "The other must confirm too.", "Trading...", "Trade complete!", "%s is yours!",
    "New in the Pok\xE9" "dex!", "Done", "Shiny!", "Confirm: then show your code and the trade starts.",
    "Trades only if both confirm.", "Taken back from the box.",
    "Invalid or modified data.", "Connection lost. Nobody lost their Pok\xE9mon.", "The other cancelled.",
    "Google Play Services needed: use the QR code.", "Permissions needed to search nearby: Bluetooth, nearby devices and location (turn GPS on too).",
    "That's your own code: scan the other's.", "You already scanned another code.",
    "Nearby didn't start. Turn on Bluetooth, Wi-Fi and location (GPS) and try again.", "Show your code",
    "Then tap Done", "Confirm and the trade starts right away.",
    "No code found. Get closer, big and well lit code, and try again.",
    "Camera not available: take a photo of the code with the Camera app, then tap Scan.", "Reading the code..." }
};
static const char *TR(int id) { return TRS[gLang < 2 ? gLang : 0][id]; }

static PmdMon gTrGive, gTrGet;
static int gTrGiveFor = -1, gTrGetFor = -1;
static bool gTrGiveShiny = false, gTrGetShiny = false;
static u32 gTrSfxFor = 0;
static int gTrSfxStage = 0;
static bool gTrBoxMsg = false;
static bool gQrShow = false;                 // schermata con il mio codice QR
static u8 gQrMods[QR_MAX_SIZE * QR_MAX_SIZE];
static int gQrN = 0;
static int gScanMsg = 0;                     // 1 = codice non trovato, 2 = fotocamera non disponibile
static bool gScanning = false;               // fotocamera o lettura in corso: il timer sta fermo
static bool gReading = false;                // "Leggo il codice..."
static void render(u32 now);
static void goMain();
static void goFullScreen();
static void renderQrShow();

static void openTrade() {
  tradeOpen(pet);
  gTrGiveFor = gTrGetFor = -1;
  gTrBoxMsg = false;
  scr = SC_TRADE;
}

static const char *offerName(const TradeOffer &o) {
  return o.nick[0] ? o.nick : DEX_TBL[o.species].name;
}

// carica gli sprite che servono (il mio solo prima dello scambio, cosi' resta quello dato)
static void trLoad() {
  int st = tradeState();
  if ((st == TS_MENU || st == TS_NEARBY || st == TS_QR || st == TS_PREVIEW || st == TS_WAIT) && pet.speciesId >= 1 &&
      (gTrGiveFor != pet.speciesId || gTrGiveShiny != pet.shiny)) {
    loadMon(gTrGive, pet.speciesId, pet.shiny);
    gTrGiveFor = pet.speciesId; gTrGiveShiny = pet.shiny;
  }
  if (tradeHaveOffer() && (st == TS_PREVIEW || st == TS_WAIT || st == TS_ANIM || st == TS_DONE)) {
    const TradeOffer &p = (st == TS_PREVIEW || st == TS_WAIT) ? tradePeer() : tradeGet();
    if (gTrGetFor != p.species || gTrGetShiny != (p.shiny != 0)) {
      loadMon(gTrGet, p.species, p.shiny != 0);
      gTrGetFor = p.species; gTrGetShiny = p.shiny != 0;
    }
  }
}

static void drawBall(int cx, int cy, int r) {
  const u16 red = rgb(222, 48, 52), white = rgb(244, 244, 248), dark = rgb(22, 22, 30);
  for (int y = -r; y <= r; y++) {
    int hw = (int)tp_sqrtf((float)(r * r - y * y));
    u16 c = y < -1 ? red : (y > 1 ? white : dark);
    fillRect(cx - hw, cy + y, hw * 2 + 1, 1, c);
    fillRect(cx - hw, cy + y, 1, 1, dark);          // contorno
    fillRect(cx + hw, cy + y, 1, 1, dark);
  }
  for (int x = -2; x <= 2; x++) { fillRect(cx + x, cy - r, 1, 1, dark); fillRect(cx + x, cy + r, 1, 1, dark); }
  fillCircle(cx, cy, r / 3 + 1, dark);
  fillCircle(cx, cy, r / 3 - 1 > 0 ? r / 3 - 1 : 1, white);
  fillRect(cx - r / 2, cy - r / 2, r / 4 + 1, 1, rgb(250, 170, 170));   // riflesso
}

static void drawRing(int cx, int cy, int r, u16 col) {
  int x = r, y = 0, e = 1 - r;
  while (x >= y) {
    putPx(cx + x, cy + y, col); putPx(cx - x, cy + y, col); putPx(cx + x, cy - y, col); putPx(cx - x, cy - y, col);
    putPx(cx + y, cy + x, col); putPx(cx - y, cy + x, col); putPx(cx + y, cy - x, col); putPx(cx - y, cy - x, col);
    y++;
    if (e < 0) e += 2 * y + 1; else { x--; e += 2 * (y - x) + 1; }
  }
}

static void drawStar(int cx, int cy, int s, u16 col) {
  fillRect(cx - s, cy, 2 * s + 1, 1, col);
  fillRect(cx, cy - s, 1, 2 * s + 1, col);
  if (s > 1) { putPx(cx - 1, cy - 1, col); putPx(cx + 1, cy - 1, col); putPx(cx - 1, cy + 1, col); putPx(cx + 1, cy + 1, col); }
}

static void flashScreen(int alpha) {
  if (alpha <= 0) return;
  for (int y = 0; y < GH; y++) {
    u16 *p = gFB + y * GW;
    for (int x = 0; x < GW; x++) p[x] = lerp565(p[x], C_WHITE, alpha, 100);
  }
}

static void drawSpinner(int cx, int cy, u32 now) {
  for (int i = 0; i < 8; i++) {
    float a = (float)i * 0.785398f;
    int k = (int)((now / 110 + (u32)i) % 8);
    int sz = k < 2 ? 3 : 2;
    u16 c = k < 2 ? C_TEXT : (k < 4 ? C_DIM : C_BAR_BG);
    fillRect(cx + (int)(tp_cosf(a) * 12) - 1, cy + (int)(tp_sinf(a) * 12) - 1, sz, sz, c);
  }
}

static float easeIO(float t) { t = t < 0 ? 0 : (t > 1 ? 1 : t); return t * t * (3 - 2 * t); }

// animazione dello scambio (8,2 s): il mio Pokemon entra in una sfera e sale lungo il collegamento
// mentre quella dell'altro scende (si incrociano), la sfera si apre con un lampo e compare il nuovo.
static void drawTradeAnim(u32 now) {
  u32 T = now - tradeAnimStart();
  if (tradeAnimStart() != gTrSfxFor) { gTrSfxFor = tradeAnimStart(); gTrSfxStage = 0; }
  // sfondo: spazio con stelle che scorrono e due cavi con impulsi
  fillRect(0, 24, GW, GH - 24, rgb(4, 6, 20));
  for (int i = 0; i < 46; i++) {
    u32 h = (u32)(i * 2654435761u);
    int x = (int)(h % GW);
    int y = 24 + (int)(((h >> 8) % 296 + (now / (14 + (u32)(i % 3) * 6))) % 296);
    fillRect(x, y, 1 + (i % 4 == 0), 1, i % 5 == 0 ? rgb(150, 170, 230) : rgb(70, 84, 140));
  }
  const int topY = 44, botY = 276, midY = 160;
  for (int k = 0; k < 2; k++) {                      // i due cavi
    int cx = 120 + (k ? 16 : -16);
    for (int y = topY + 10; y < botY - 10; y += 2) fillRect(cx, y, 1, 1, rgb(30, 40, 84));
    int dir = k ? 1 : -1;                            // impulsi che salgono / scendono
    for (int j = 0; j < 6; j++) {
      int y = topY + 14 + (int)(((now / 6) * dir + (u32)j * 40 + 4000) % (u32)(botY - topY - 28));
      fillRect(cx - 1, y, 3, 4, rgb(90, 140, 255));
    }
  }
  // i due apparecchi (in alto l'altro, in basso io)
  fillRoundRect(100, topY - 16, 40, 16, 4, rgb(40, 52, 96)); fillRect(112, topY - 9, 16, 2, rgb(120, 150, 255));
  fillRoundRect(100, botY, 40, 16, 4, rgb(40, 52, 96));     fillRect(112, botY + 7, 16, 2, rgb(120, 150, 255));

  int gv = spriteScale4(gTrGive, 92), gt = spriteScale4(gTrGet, 92);
  const u16 W = C_WHITE;
  if (T < 1400) {                                    // 1) il mio Pokemon diventa luce e entra nella sfera
    float k = easeIO((float)((int)T - 500) / 900.0f);
    int sc = (int)(gv * (1.0f - k));
    if (sc >= 4) drawAct(gTrGive, PMD_IDLE, 120, midY + 46, now, true, sc, k > 0.0f, W);
    if (k > 0.55f) drawBall(120, midY, (int)(4 + 8 * (k - 0.55f) / 0.45f));
    if (k > 0.0f) for (int i = 0; i < 6; i++) drawStar(120 + (int)(tp_cosf(i * 1.05f + T / 160.0f) * (30 - 26 * k)), midY + (int)(tp_sinf(i * 1.05f + T / 160.0f) * (30 - 26 * k)), 1, rgb(255, 240, 160));
    if (T > 600 && gTrSfxStage < 1) { gTrSfxStage = 1; plat_sfx(SFX_BYE); }
  } else if (T < 3800) {                             // 2) le sfere si incrociano lungo il collegamento
    float u = easeIO((float)(T - 1400) / 2400.0f);
    int mx = 120 - (int)(tp_sinf(u * PI_F) * 16.0f), my = midY - (int)(u * (float)(midY - topY));
    int px = 120 + (int)(tp_sinf(u * PI_F) * 16.0f), py = topY + (int)(u * (float)(midY - topY + 4));
    for (int i = 1; i <= 7; i++) {                   // scia
      float uu = u - i * 0.02f;
      if (uu < 0) break;
      int tx = 120 - (int)(tp_sinf(uu * PI_F) * 16.0f), ty = midY - (int)(uu * (float)(midY - topY));
      drawStar(tx, ty, i < 3 ? 2 : 1, i < 3 ? rgb(255, 230, 150) : rgb(120, 150, 255));
      int qx = 120 + (int)(tp_sinf(uu * PI_F) * 16.0f), qy = topY + (int)(uu * (float)(midY - topY + 4));
      drawStar(qx, qy, i < 3 ? 2 : 1, i < 3 ? rgb(255, 230, 150) : rgb(120, 150, 255));
    }
    drawBall(mx, my, 12);
    drawBall(px, py, 12);
  } else if (T < 5000) {                             // 3) la sfera dell'altro arriva e oscilla
    if (T < 4200) drawRing(120, topY, (int)((T - 3800) / 12), rgb(255, 255, 255));   // la mia e' arrivata
    float damp = 1.0f - (float)(T - 3800) / 1200.0f;
    int sw = (int)(tp_sinf(T / 70.0f) * 5.0f * damp);
    drawBall(120 + sw, midY + 4, 12);
    if (T > 3900 && gTrSfxStage < 2) { gTrSfxStage = 2; plat_sfx(SFX_LEVEL); }
  } else if (T < 5400) {                             // 4) la sfera si apre con un lampo
    drawBall(120, midY + 4, 12);
    float f = T < 5200 ? (float)(T - 5000) / 200.0f : 1.0f - (float)(T - 5200) / 200.0f;
    flashScreen((int)(easeIO(f) * 100));
    if (T > 5100 && gTrSfxStage < 3) { gTrSfxStage = 3; plat_sfx(SFX_EVOLVE); }
  } else if (T < 6800) {                             // 5) compare il nuovo Pokemon (prima come sagoma)
    float k = easeIO((float)(T - 5400) / 700.0f);
    int sc = (int)(gt * (0.45f + 0.55f * k));
    bool sil = T < 6100;
    drawAct(gTrGet, PMD_IDLE, 120, midY + 46, now, true, sc, sil, W);
    for (int i = 0; i < 8; i++) {
      float a = i * 0.785398f + T / 400.0f, rr = 44 + 6 * tp_sinf(T / 120.0f + i);
      drawStar(120 + (int)(tp_cosf(a) * rr), midY + (int)(tp_sinf(a) * rr), 1 + (i & 1), i & 1 ? rgb(255, 240, 160) : W);
    }
    if (T > 5900 && gTrSfxStage < 4) { gTrSfxStage = 4; plat_sfx(SFX_HATCH); }
  } else {                                           // 6) il nuovo Pokemon e il messaggio
    drawAct(gTrGet, PMD_IDLE, 120, midY + 46, now, true, gt, false, W);
    float k = easeIO((float)(T - 6800) / 500.0f);
    if (k > 0.1f) {
      const TradeOffer &g = tradeGet();
      drawText(F(TR(TX_YOURS), offerName(g)), 120, 234, C_TEXT, FONT_M, AL_CENTER);
      drawText(F("Lv %d", Pet::tradeLevel(g)), 120, 258, C_ACC, FONT_M, AL_CENTER);
    }
  }
  drawHeader(TR(TX_RUNNING), 0);
}

static void drawOfferCard(int x, int y, int w, int h, const char *title, const TradeOffer &o, PmdMon &m, u32 now, bool details) {
  fillRoundRect(x, y, w, h, 8, C_BTN);
  drawText(title, x + 8, y + 5, C_ACC, FONT_S, AL_LEFT);
  int th = details ? 70 : 38;
  if (m.loaded) drawAct(m, PMD_IDLE, x + 40, y + h - 12, now, true, spriteScale4(m, th), false, C_WHITE);
  int tx = x + 84;
  drawText(offerName(o), tx, y + 20, C_TEXT, FONT_M, AL_LEFT);
  drawText(F("Lv %d", Pet::tradeLevel(o)), tx, y + 38, C_DIM, FONT_S, AL_LEFT);
  if (details) {
    u16 a, d, s;
    Pet::tradeStats(o, &a, &d, &s);
    drawText(F("ATT %d   DIF %d", a, d), tx, y + 54, C_TEXT, FONT_S, AL_LEFT);
    drawText(F("VEL %d", s), tx, y + 68, C_TEXT, FONT_S, AL_LEFT);
    if (o.shiny) drawText(TR(TX_SHINY), tx, y + 84, C_ACC, FONT_S, AL_LEFT);
    if (tradeIsNew() || !pet.isRegistered(o.species)) drawText(TR(TX_NEWDEX), x + w - 8, y + h - 18, C_GRN, FONT_S, AL_RIGHT);
  }
}

static const char *tradeErrText() {
  switch (tradeError()) {
    case TE_BAD: return TR(TX_E_BAD);
    case TE_LOST: return TR(TX_E_LOST);
    case TE_CANCEL: return TR(TX_E_CANCEL);
    case TE_NOSERV: return TR(TX_E_NOSERV);
    case TE_NOPERM: return TR(TX_E_NOPERM);
    case TE_OWNQR: return TR(TX_E_OWNQR);
    case TE_TOOMANY: return TR(TX_E_TOOMANY);
    case TE_OTHER: return TR(TX_E_OTHER);
  }
  return "";
}

static void renderTrade(u32 now) {
  if (gQrShow) { renderQrShow(); return; }
  trLoad();
  clearScreen(C_BG);
  if (gReading) {
    drawHeader(TR(TX_TITLE), 0);
    drawSpinner(120, 130, now);
    drawText(TR(TX_READING), 120, 160, C_TEXT, FONT_M, AL_CENTER);
    return;
  }
  int st = tradeState();
  if (st == TS_ANIM) { drawTradeAnim(now); return; }
  drawHeader(TR(TX_TITLE), 0);
  if (st == TS_MENU || st == TS_IDLE) {
    if (gTrGive.loaded && pet.speciesId >= 1) drawAct(gTrGive, PMD_IDLE, 120, 142, now, true, spriteScale4(gTrGive, 80), false, C_WHITE);
    drawText(F("%s   Lv %d", petName(), pet.level()), 120, 150, C_TEXT, FONT_M, AL_CENTER);
    if (!pet.canTrade()) {
      drawWrapped(TR(TX_EGG), 20, 200, 200, C_RED, FONT_M, 18, AL_CENTER);
    } else {
      drawButton(20, 180, 200, 30, TR(TX_QR), FONT_M, false);
      TradeOffer box;
      if (tradeBoxPeek(&box)) drawButton(20, 222, 200, 28, F(TR(TX_BOX), offerName(box), Pet::tradeLevel(box)), FONT_S, false);
      if (gTrBoxMsg) drawText(TR(TX_BOXOK), 120, 168, C_GRN, FONT_S, AL_CENTER);
    }
    drawBackBtn();
  } else if (st == TS_NEARBY) {
    for (int k = 0; k < 3; k++) {
      int r = (int)((now / 16 + (u32)k * 40) % 120) + 8;
      drawRing(120, 110, r, lerp565(rgb(120, 160, 255), 0, r, 130));
    }
    drawBall(120, 110, 12);
    drawText(TR(TX_SEARCH), 120, 190, C_TEXT, FONT_M, AL_CENTER);
    drawWrapped(TR(TX_SEARCH2), 20, 214, 200, C_DIM, FONT_S, 14, AL_CENTER);
    drawButton(4, 288, 90, 28, TR(TX_CANCEL), FONT_M, false);
  } else if (st == TS_QR) {
    drawText(tradeShownQr() ? TR(TX_SHOWN) : TR(TX_TOSHOW), 20, 50, tradeShownQr() ? C_GRN : C_DIM, FONT_S, AL_LEFT);
    drawText(tradeHaveOffer() ? TR(TX_GOT) : TR(TX_TOGET), 20, 66, tradeHaveOffer() ? C_GRN : C_DIM, FONT_S, AL_LEFT);
    drawButton(20, 100, 200, 32, TR(TX_SHOW), FONT_M, false);
    drawButton(20, 140, 200, 32, TR(TX_SCAN), FONT_M, false);
    if (tradeError() != TE_NONE) drawWrapped(tradeErrText(), 20, 184, 200, C_RED, FONT_S, 14, AL_CENTER);
    else if (gScanMsg) drawWrapped(TR(gScanMsg == 1 ? TX_E_NOCODE : TX_E_NOCAM), 14, 178, 212, C_RED, FONT_S, 13, AL_CENTER);
    drawWrapped(TR(TX_QRHINT), 20, 224, 200, C_DIM, FONT_S, 14, AL_CENTER);
    drawButton(4, 288, 90, 28, TR(TX_CANCEL), FONT_M, false);
  } else if (st == TS_PREVIEW || st == TS_WAIT) {
    drawOfferCard(10, 30, 220, 118, TR(TX_RECEIVE), tradePeer(), gTrGet, now, true);
    for (int i = 0; i < 4; i++) fillRect(114 + i, 154 + i, 13 - 2 * i, 1, C_DIM);        // freccia in giu'
    drawOfferCard(10, 162, 220, 62, TR(TX_GIVE), tradeMine(), gTrGive, now, false);
    if (st == TS_PREVIEW) {
      drawButton(10, 234, 106, 30, TR(TX_CONFIRM), FONT_M, true);
      drawButton(124, 234, 106, 30, TR(TX_CANCEL), FONT_M, false);
      drawWrapped(tradeMode() == 0 ? TR(TX_PREV2) : (tradeShownQr() ? TR(TX_PREV3) : TR(TX_PREV1)), 10, 270, 220, C_DIM, FONT_S, 12, AL_CENTER);
    } else {
      drawSpinner(40, 252, now);
      drawText(tradeMode() == 0 ? TR(TX_WAIT) : TR(TX_QRWAIT), 62, 238, C_TEXT, FONT_M, AL_LEFT);
      drawText(tradeMode() == 0 ? TR(TX_WAIT2) : TR(TX_QRWAIT2), 62, 256, C_DIM, FONT_S, AL_LEFT);
      drawButton(4, 288, 90, 28, TR(TX_CANCEL), FONT_M, false);
    }
  } else if (st == TS_DONE) {
    const TradeOffer &g = tradeGet();
    drawText(TR(TX_DONE), 120, 40, C_ACC, FONT_L, AL_CENTER);
    if (gTrGet.loaded) drawAct(gTrGet, PMD_IDLE, 120, 170, now, true, spriteScale4(gTrGet, 90), false, C_WHITE);
    drawText(F(TR(TX_YOURS), offerName(g)), 120, 184, C_TEXT, FONT_M, AL_CENTER);
    drawText(F("Lv %d", Pet::tradeLevel(g)), 120, 204, C_DIM, FONT_S, AL_CENTER);
    if (tradeIsNew()) drawText(TR(TX_NEWDEX), 120, 224, C_GRN, FONT_M, AL_CENTER);
    drawButton(60, 252, 120, 32, TR(TX_FINE), FONT_M, true);
  } else if (st == TS_ERROR) {
    drawWrapped(tradeErrText(), 20, 90, 200, C_RED, FONT_M, 18, AL_CENTER);
    if (tradeErrorDetail()[0]) drawWrapped(F("(%s)", tradeErrorDetail()), 14, 190, 212, C_DIM, FONT_S, 12, AL_CENTER);
    drawButton(60, 240, 120, 32, T(S_BACK), FONT_M, false);
  }
}

static void tapTrade(int x, int y) {
  if (gQrShow) {                                  // schermata del mio codice: Fine / Indietro
    if (inRect(x, y, 10, 282, 106, 28)) { gQrShow = false; tradeEvent(TV_QR_SHOWN, 0, 0, pet); }
    else if (inRect(x, y, 124, 282, 106, 28)) { gQrShow = false; tradeEvent(TV_QR_CANCELLED, 0, 0, pet); }
    return;
  }
  int st = tradeState();
  if (st == TS_MENU || st == TS_IDLE) {
    if (inRect(x, y, 4, 288, 70, 28)) { tradeLeave(); scr = SC_MENU; return; }
    if (!pet.canTrade()) return;
    if (inRect(x, y, 20, 180, 200, 30)) { gScanMsg = 0; tradeStartQr(pet); return; }
    TradeOffer box;
    if (inRect(x, y, 20, 222, 200, 28) && tradeBoxPeek(&box)) { if (tradeBoxRestore(pet)) { gTrBoxMsg = true; gTrGiveFor = -1; } return; }
  } else if (st == TS_NEARBY) {
    if (inRect(x, y, 4, 288, 90, 28)) tradeCancel();
  } else if (st == TS_QR) {
    if (inRect(x, y, 4, 288, 90, 28)) { tradeCancel(); return; }
    if (inRect(x, y, 20, 100, 200, 32)) tradeQrShow();
    else if (inRect(x, y, 20, 140, 200, 32)) tradeQrScan();
  } else if (st == TS_PREVIEW) {
    if (inRect(x, y, 10, 234, 106, 30)) tradeConfirm(pet);
    else if (inRect(x, y, 124, 234, 106, 30)) tradeCancel();
  } else if (st == TS_WAIT) {
    if (inRect(x, y, 4, 288, 90, 28)) tradeCancel();
  } else if (st == TS_DONE) {
    if (inRect(x, y, 60, 252, 120, 32)) { tradeLeave(); goMain(); }
  } else if (st == TS_ERROR) {
    if (inRect(x, y, 60, 240, 120, 32)) openTrade();
  }
}

// il mio codice QR a tutto schermo, su fondo bianco, con moduli grandi per la fotocamera dell'altro
static void renderQrShow() {
  clearScreen(C_WHITE);
  int n = gQrN, qz = 2;
  int sc = (GW - 8) / (n + 2 * qz);
  if (sc < 1) sc = 1;
  int side = (n + 2 * qz) * sc;
  int ox = (GW - side) / 2, oy = 6;
  for (int y = 0; y < n; y++)
    for (int x = 0; x < n; x++)
      if (gQrMods[y * n + x]) fillRect(ox + (x + qz) * sc, oy + (y + qz) * sc, sc, sc, C_BLACK);
  drawText(TR(TX_QRWAIT), 120, oy + side + 4, C_BLACK, FONT_M, AL_CENTER);
  drawText(TR(TX_QRWAIT2), 120, oy + side + 22, rgb(70, 70, 80), FONT_S, AL_CENTER);
  drawButton(10, 282, 106, 28, TR(TX_FINE), FONT_M, true);
  drawButton(124, 282, 106, 28, T(S_BACK), FONT_M, false);
}

// comando "mostra il mio codice": msg[0] = flag (lo gestisce trade.cpp), poi il messaggio
static void showQr(const u8 *msg, int n) {
  char text[200];
  int tl = qrMakeText(msg + 1, n - 1, text, sizeof(text));
  gQrN = tl ? qrEncode((const u8 *)text, tl, gQrMods) : 0;
  if (gQrN) { gQrShow = true; gScanMsg = 0; }
  else tradeEvent(TV_QR_CANCELLED, 0, 0, pet);
  gDirty = true;
}

// comando "scansiona il suo codice": apre la fotocamera, legge la foto
static void doScan() {
  gScanMsg = 0;
  gScanning = true;
  WCHAR path[MAX_PATH];
  bool temp = false;
  int st = camShoot(gHwnd, path);
  if (st == 1) {                                   // ha chiuso la fotocamera senza scattare
    gScanning = false;
    tradeEvent(TV_QR_CANCELLED, 0, 0, pet);
    goFullScreen(); gDirty = true;
    return;
  }
  if (st == 0) temp = true;
  else if (!camLatestPhoto(path)) {                // niente fotocamera e niente foto
    gScanning = false; gScanMsg = 2;
    tradeEvent(TV_QR_CANCELLED, 0, 0, pet);
    goFullScreen(); gDirty = true;
    return;
  }
  goFullScreen();
  gReading = true;
  render(plat_millis());                           // mostra "Leggo il codice..." mentre decodifica
  u8 msg[200];
  int len = camScanFile(path, msg, sizeof(msg));
  if (temp) DeleteFile(path);                      // la foto del codice non serve piu'
  gReading = false;
  gScanning = false;
  gDirty = true;
  if (len > 0) tradeEvent(TV_QR_SCANNED, msg, len, pet);
  else { gScanMsg = 1; tradeEvent(TV_QR_CANCELLED, 0, 0, pet); }
}

// comandi che la logica dello scambio manda al "trasporto"
static void pumpTrade() {
  u8 buf[200];
  int n;
  while (!gScanning && tradePoll(buf, &n)) {
    switch (buf[0]) {
      case TC_QR_SHOW: showQr(buf + 1, n - 1); break;
      case TC_QR_SCAN: doScan(); break;
      case TC_QR_CLOSE:
      case TC_STOP: gQrShow = false; gDirty = true; break;
      default: break;                              // Nearby non c'e' su Windows Mobile
    }
  }
}


static void render(u32 now) {
  switch (scr) {
    case SC_MAIN: renderMain(now); break;
    case SC_STARTER: renderStarter(); break;
    case SC_MENU: renderMenu(); break;
    case SC_CARD: ensureMon(); renderCard(); break;
    case SC_DEX: renderDex(); break;
    case SC_DEXDETAIL: renderDexDetail(now); break;
    case SC_KEYB: renderKeyboard(); break;
    case SC_GAME: renderGame(now); break;
    case SC_SACK: renderSack(now); break;
    case SC_BATH: renderBath(now); break;
    case SC_TRADE: renderTrade(now); break;
  }
  HDC dc = GetDC(gHwnd);
  if (dc) { gfxPresent(dc, gClientW, gClientH); ReleaseDC(gHwnd, dc); }
}

// ---------------------------------------------------------------------------
// input
// ---------------------------------------------------------------------------
static void goMain() { scr = SC_MAIN; dlg = DLG_NONE; gDirty = true; }

static bool inPetZone(int x, int y) { return inRect(x, y, 30, 40, 180, 140); }

static void tapMain(int x, int y) {
  u32 now = plat_millis();
  if (dlg) {
    if (inRect(x, y, 26, 150, 90, 34)) {
      if (dlg == DLG_RELEASE) pet.release();
      else if (dlg == DLG_EVOLVE) pet.evolve();
      else if (dlg == DLG_FAREWELL) pet.startFarewell();
      dlg = DLG_NONE;
    } else if (inRect(x, y, 124, 150, 90, 34)) {
      if (dlg == DLG_EVOLVE) pet.declineEvolve();
      else if (dlg == DLG_FAREWELL) pet.declineFarewell();
      dlg = DLG_NONE;
    }
    return;
  }
  if (pet.ceremony != CER_NONE || pet.evolving()) return;

  if (timeLeft(feedMenuUntil)) {
    for (int i = 0; i < 4; i++) {
      if (inRect(x, y, 16 + i * 54, 120, 50, 56)) {
        if (i < 3) pet.feedBerry((u8)i); else pet.feedCandy();
        feedMenuUntil = 0;
        return;
      }
    }
    feedMenuUntil = 0;
    return;
  }

  const char *sl; u16 sc; int kind;
  specialButton(&sl, &sc, &kind);
  if (sl && inRect(x, y, 55, 30, 130, 28)) {
    if (kind == 1) dlg = DLG_EVOLVE;
    else if (kind == 2) dlg = DLG_FAREWELL;
    else if (kind == 3) pet.startRunaway();
    return;
  }

  if (y >= 276) {
    int i = (x - 3) / 47;
    if (i < 0 || i > 4) return;
    switch (i) {
      case 0: if (!pet.isEgg() && !pet.sleeping) feedMenuUntil = now + 6000; break;
      case 1: if (!pet.isEgg() && !pet.sleeping) startGame(); break;
      case 2: pet.toggleLight(); break;
      case 3: if (!pet.isEgg()) startBath(); break;
      case 4: scr = SC_MENU; break;
    }
    return;
  }
  if (inPetZone(x, y)) {
    if (pet.isEgg()) pet.eggTap();
    else pet.caress();
  }
}

static void tapStarter(int x, int y) {
  for (int i = 0; i < 3; i++) {
    if (inRect(x, y, 6 + i * 78, 50, 72, 150)) {
      pet.chooseStarter(STARTERS[i]);
      goMain();
      return;
    }
  }
}

static void tapMenu(int x, int y) {
  for (int i = 0; i < 9; i++) {
    if (!inRect(x, y, 20, 30 + i * 31, 200, 27)) continue;
    switch (i) {
      case 0: cardPage = 0; scr = SC_CARD; break;
      case 1: dexPage = 0; scr = SC_DEX; break;
      case 2: openTrade(); break;
      case 3:
        if (!pet.isEgg()) {
          strncpy(kbBuf, pet.nick, 11); kbBuf[11] = 0; kbLen = (int)strlen(kbBuf);
          scr = SC_KEYB;
        }
        break;
      case 4: gLang = (gLang + 1) % LANG_COUNT; saveCfg(); break;
      case 5: gSound = !gSound; saveCfg(); break;
      case 6: gAwake = !gAwake; saveCfg(); break;
      case 7: goMain(); break;
      case 8: DestroyWindow(gHwnd); break;
    }
    return;
  }
}

static void pageNav(int x, int y, int &page, int count) {
  if (inRect(x, y, 88, 288, 70, 28)) page = (page + count - 1) % count;
  else if (inRect(x, y, 164, 288, 72, 28)) page = (page + 1) % count;
}

static void tapCard(int x, int y) {
  if (inRect(x, y, 4, 288, 70, 28)) { scr = SC_MENU; return; }
  pageNav(x, y, cardPage, 4);
  if (cardPage == 0 && !pet.isEgg() && inRect(x, y, 150, 236, 84, 26)) {
    strncpy(kbBuf, pet.nick, 11); kbBuf[11] = 0; kbLen = (int)strlen(kbBuf);
    scr = SC_KEYB;
  } else if (cardPage == 1 && !pet.isEgg() && inRect(x, y, 30, 180, 180, 34)) {
    startSack();
  }
}

static void tapDex(int x, int y) {
  if (inRect(x, y, 4, 288, 70, 28)) { scr = SC_MENU; return; }
  pageNav(x, y, dexPage, DEX_PAGES);
  for (int i = 0; i < DEX_PER_PAGE; i++) {
    int dex = dexPage * DEX_PER_PAGE + i + 1;
    if (dex > 151) break;
    if (inRect(x, y, 10 + (i % 5) * 44, 30 + (i / 5) * 46, 42, 44)) {
      dexSel = dex; dexShinyView = false; scr = SC_DEXDETAIL;
      return;
    }
  }
}

static void tapDexDetail(int x, int y) {
  if (inRect(x, y, 4, 288, 70, 28)) { scr = SC_DEX; return; }
  if (inRect(x, y, 88, 288, 70, 28)) { dexSel = dexSel > 1 ? dexSel - 1 : 151; dexShinyView = false; }
  else if (inRect(x, y, 164, 288, 72, 28)) { dexSel = dexSel < 151 ? dexSel + 1 : 1; dexShinyView = false; }
  else if (inRect(x, y, 150, 256, 84, 26) && pet.isShinyRegistered((s16)dexSel)) dexShinyView = !dexShinyView;
}

static void tapKeyboard(int x, int y) {
  for (int i = 0; i < 32; i++) {
    int kx = 6 + (i % 8) * 29, ky = 80 + (i / 8) * 40;
    if (!inRect(x, y, kx, ky, 27, 36)) continue;
    if (i < 29) {
      if (kbLen < 10) { kbBuf[kbLen++] = KB_KEYS[i]; kbBuf[kbLen] = 0; }
    } else if (i == 29) {
      if (kbLen > 0) kbBuf[--kbLen] = 0;
    } else if (i == 30) {
      pet.rename(kbBuf);
      scr = SC_CARD;
    } else {
      scr = SC_CARD;
    }
    return;
  }
}

static bool onXBtn(int x, int y) {
  return inRect(x, y, XBTN_X, XBTN_Y, XBTN_W, XBTN_H) &&
         inRect(tx0, ty0, XBTN_X, XBTN_Y, XBTN_W, XBTN_H);
}

static void tapGame(int x, int y) {
  if (onXBtn(x, y)) { finishGame(); goMain(); gameState = 0; return; }
  if (gameState == 0) { gameState = 1; gameLast = plat_millis(); gamePad = x; }
}

static void tapSack(int x, int y) {
  u32 now = plat_millis();
  if (onXBtn(x, y)) {
    if (sackState == 1) { sackEnd = 0; stepSack(now); }
    scr = SC_CARD; return;
  }
  if (sackState == 0) { sackState = 1; sackHits = 0; sackEnd = now + 10000; return; }
  if (sackState == 1 && inRect(x, y, 70, 60, 100, 160)) {
    sackHits++;
    sackShake = now + 90;
  }
}

static void onTap(int x, int y) {
  gDirty = true;
  switch (scr) {
    case SC_MAIN: if (pet.awaitingStarter()) scr = SC_STARTER; else tapMain(x, y); break;
    case SC_STARTER: tapStarter(x, y); break;
    case SC_MENU: tapMenu(x, y); break;
    case SC_CARD: tapCard(x, y); break;
    case SC_DEX: tapDex(x, y); break;
    case SC_DEXDETAIL: tapDexDetail(x, y); break;
    case SC_KEYB: tapKeyboard(x, y); break;
    case SC_GAME: tapGame(x, y); break;
    case SC_SACK: tapSack(x, y); break;
    case SC_BATH: break;
    case SC_TRADE: tapTrade(x, y); break;
  }
}

static void toLogical(int mx, int my, int *x, int *y) {
  *x = (mx - gOx) / (gScale > 0 ? gScale : 1);
  *y = (my - gOy) / (gScale > 0 ? gScale : 1);
}

static void calcScale() {
  int s = gClientW / GW, s2 = gClientH / GH;
  if (s2 < s) s = s2;
  if (s < 1) s = 1;
  gScale = s;
  gOx = (gClientW - GW * s) / 2;
  gOy = (gClientH - GH * s) / 2;
}

// ---------------------------------------------------------------------------
// tick / finestra
// ---------------------------------------------------------------------------
static u32 prevEpoch = 0, prevMs = 0, lastSec = 0;

// Windows Mobile rimette la barra in basso dopo notifiche, popup o cambi di focus:
// va nascosta di nuovo ogni volta, non solo all'avvio.
static void goFullScreen() {
  if (!gHwnd) return;
  SHFullScreen(gHwnd, SHFS_HIDETASKBAR | SHFS_HIDESIPBUTTON | SHFS_HIDESTARTICON);
  int w = GetSystemMetrics(SM_CXSCREEN), h = GetSystemMetrics(SM_CYSCREEN);
  RECT r;
  GetWindowRect(gHwnd, &r);
  if (r.left != 0 || r.top != 0 || r.right - r.left != w || r.bottom - r.top != h)
    MoveWindow(gHwnd, 0, 0, w, h, TRUE);
}

static void secondTick(u32 now) {
  u32 e = nowEpoch();
  // dispositivo sospeso: il tempo reale e' passato anche se GetTickCount no
  if (prevEpoch && e > prevEpoch) {
    u32 dE = e - prevEpoch, dM = (now - prevMs) / 1000;
    if (dE > dM + 120) pet.advanceMinutes((dE - dM) / 60);
  }
  prevEpoch = e; prevMs = now;
  pet.lastSeenEpoch = e;
  if (gAwake) SystemIdleTimerReset();
  if (GetForegroundWindow() == gHwnd) goFullScreen();
}

static void onTimer() {
  if (gScanning) return;                       // fotocamera aperta
  u32 now = plat_millis();
  if (now - lastSec >= 1000) { lastSec = now; secondTick(now); }

  pet.update(now);
  if (pet.savePending() && scr == SC_MAIN) pet.flushSave();

  if (scr == SC_MAIN && pet.awaitingStarter()) scr = SC_STARTER;
  if (scr == SC_STARTER && !pet.awaitingStarter()) scr = SC_MAIN;

  // pressione lunga sul bicho = lasciarlo andare
  if (tDown && !tMoved && !tLong && scr == SC_MAIN && !dlg && !pet.isEgg() &&
      pet.ceremony == CER_NONE && now - tStart > 1800 && inPetZone(tx0, ty0)) {
    tLong = true;
    dlg = DLG_RELEASE;
  }

  if (scr == SC_GAME) {
    stepGame(now);
    if (gameState == 2 && now >= gameOverUntil) { goMain(); gameState = 0; }
  }
  if (scr == SC_SACK) {
    stepSack(now);
    if (sackState == 2 && now >= sackOverUntil) { scr = SC_CARD; sackState = 0; }
  }
  if (scr == SC_BATH && now >= bathEnd) { pet.clean(); goMain(); }

  if (scr == SC_TRADE) tradeTick(now);
  pumpTrade();

  bool animated = (scr == SC_TRADE || scr == SC_MAIN || scr == SC_GAME || scr == SC_SACK || scr == SC_BATH ||
                   scr == SC_DEXDETAIL || scr == SC_CARD);
  if (animated || gDirty) { render(now); gDirty = false; }
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  switch (msg) {
    case WM_CREATE:
      return 0;
    case WM_SIZE:
      gClientW = LOWORD(lp); gClientH = HIWORD(lp);
      calcScale();
      gDirty = true;
      return 0;
    case WM_ERASEBKGND:
      return 1;
    case WM_PAINT: {
      PAINTSTRUCT ps;
      HDC dc = BeginPaint(hwnd, &ps);
      gfxPresent(dc, gClientW, gClientH);
      EndPaint(hwnd, &ps);
      return 0;
    }
    case WM_TIMER:
      onTimer();
      return 0;
    case WM_LBUTTONDOWN: {
      int x, y;
      toLogical((short)LOWORD(lp), (short)HIWORD(lp), &x, &y);
      tDown = true; tMoved = false; tLong = false;
      tx0 = tx = x; ty0 = ty = y; tStart = plat_millis();
      if (scr == SC_GAME && gameState == 1) gamePad = x;
      return 0;
    }
    case WM_MOUSEMOVE: {
      if (!tDown) return 0;
      int x, y;
      toLogical((short)LOWORD(lp), (short)HIWORD(lp), &x, &y);
      tx = x; ty = y;
      if (abs(x - tx0) > 8 || abs(y - ty0) > 8) tMoved = true;
      if (scr == SC_GAME && gameState == 1) gamePad = x < 20 ? 20 : (x > 220 ? 220 : x);
      return 0;
    }
    case WM_LBUTTONUP: {
      int x, y;
      toLogical((short)LOWORD(lp), (short)HIWORD(lp), &x, &y);
      bool wasDown = tDown;
      tDown = false;
      if (wasDown && !tLong && (!tMoved || scr == SC_GAME)) onTap(x, y);
      return 0;
    }
    case WM_KEYDOWN:
      if (scr == SC_CARD) { if (wp == VK_LEFT) cardPage = (cardPage + 3) % 4; else if (wp == VK_RIGHT) cardPage = (cardPage + 1) % 4; }
      else if (scr == SC_DEX) { if (wp == VK_LEFT) dexPage = (dexPage + DEX_PAGES - 1) % DEX_PAGES; else if (wp == VK_RIGHT) dexPage = (dexPage + 1) % DEX_PAGES; }
      else if (scr == SC_GAME && gameState == 1) { if (wp == VK_LEFT) gamePad = maxi(20, gamePad - 16); else if (wp == VK_RIGHT) gamePad = mini(220, gamePad + 16); }
      else if (scr == SC_MAIN && wp == VK_RETURN && !dlg) { if (pet.isEgg()) pet.eggTap(); else pet.caress(); }
      gDirty = true;
      return 0;
    case WM_ACTIVATE:
      if (LOWORD(wp) == WA_INACTIVE) pet.setClock(nowEpoch());   // salva
      else { prevEpoch = 0; gDirty = true; goFullScreen(); }
      return 0;
    case WM_SETTINGCHANGE:
      goFullScreen();
      gDirty = true;
      return 0;
    case WM_CLOSE:
      DestroyWindow(hwnd);
      return 0;
    case WM_DESTROY:
      KillTimer(hwnd, 1);
      pet.setClock(nowEpoch());
      SHFullScreen(hwnd, SHFS_SHOWTASKBAR | SHFS_SHOWSIPBUTTON | SHFS_SHOWSTARTICON);
      PostQuitMessage(0);
      return 0;
  }
  return DefWindowProc(hwnd, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPTSTR lpCmd, int nShow) {
  (void)hPrev; (void)lpCmd; (void)nShow;
  static const WCHAR CLS[] = L"TamaPokeWM";

  // una sola istanza
  HWND other = FindWindow(CLS, NULL);
  if (other) { SetForegroundWindow(other); return 0; }

  // cartella dell'eseguibile (sprite, salvataggi)
  GetModuleFileName(NULL, gDir, MAX_PATH);
  int n = (int)lstrlen(gDir);
  while (n > 0 && gDir[n - 1] != L'\\') n--;
  if (n > 0) gDir[n - 1] = 0;

  gRng ^= GetTickCount() * 2654435761UL;
  if (!gRng) gRng = 88172645UL;

  loadCfg();

  WNDCLASS wc;
  memset(&wc, 0, sizeof(wc));
  wc.lpfnWndProc = WndProc;
  wc.hInstance = hInst;
  wc.hIcon = LoadIcon(hInst, MAKEINTRESOURCE(IDI_APPICON));
  wc.hCursor = NULL;
  wc.hbrBackground = NULL;
  wc.lpszClassName = CLS;
  if (!RegisterClass(&wc)) return 1;

  gClientW = GetSystemMetrics(SM_CXSCREEN);
  gClientH = GetSystemMetrics(SM_CYSCREEN);
  calcScale();
  gHwnd = CreateWindowEx(0, CLS, L"TamaPoke", WS_VISIBLE, 0, 0, gClientW, gClientH, NULL, NULL, hInst, NULL);
  if (!gHwnd) return 2;
  SetForegroundWindow(gHwnd);
  goFullScreen();

  if (!gfxInit(gHwnd)) {
    MessageBox(NULL, L"Impossibile creare il framebuffer", L"TamaPoke", MB_OK);
    return 3;
  }

  loadThumbs();
  pet.begin();
  pet.syncClock(nowEpoch());
  prevEpoch = nowEpoch(); prevMs = plat_millis(); lastSec = prevMs;
  if (pet.awaitingStarter()) scr = SC_STARTER;

  SetTimer(gHwnd, 1, 100, NULL);

  MSG m;
  while (GetMessage(&m, NULL, 0, 0)) {
    TranslateMessage(&m);
    DispatchMessage(&m);
  }
  gfxShutdown();
  return (int)m.wParam;
}
