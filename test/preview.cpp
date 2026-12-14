// Anteprima su PC: compila il VERO tp_main.cpp con uno strato Windows finto,
// disegna le schermate nel framebuffer e le scrive su disco (+ elenco testi).
// Serve solo a controllare il layout; non e' il programma per il palmare.
#include <wchar.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "../tp_main.cpp"

// ------------- fotocamera finta (qrcam.cpp e' solo per Windows Mobile) -------------
int camShoot(HWND, WCHAR *p) { p[0] = 0; return 2; }
bool camLatestPhoto(WCHAR *) { return false; }
int camScanFile(const WCHAR *, u8 *, int) { return 0; }

// ------------- strato Windows finto -------------
static DWORD g_tick = 5000;
static int g_fontH[8]; static int g_nfont = 0; static int g_curFontH = 11; static COLORREF g_col = 0;
struct TextCall { int x, y, h; unsigned long col; char s[200]; };
static TextCall g_calls[600]; static int g_ncalls = 0;

HDC GetDC(HWND) { return (HDC)1; }
int ReleaseDC(HWND, HDC) { return 0; }
HDC CreateCompatibleDC(HDC) { return (HDC)2; }
BOOL DeleteDC(HDC) { return 1; }
HBITMAP CreateDIBSection(HDC, const BITMAPINFO *, UINT, void **bits, HANDLE, DWORD) {
  *bits = calloc(GW * GH, 2); return (HBITMAP)*bits;
}
HGDIOBJ SelectObject(HDC, HGDIOBJ o) {
  for (int i = 0; i < g_nfont; i++) if ((HGDIOBJ)(long)(i + 100) == o) g_curFontH = g_fontH[i];
  return o;
}
BOOL DeleteObject(HGDIOBJ) { return 1; }
HFONT CreateFontIndirect(const LOGFONT *lf) { g_fontH[g_nfont] = (int)(lf->lfHeight < 0 ? -lf->lfHeight : lf->lfHeight); return (HFONT)(long)(100 + g_nfont++); }
int SetBkMode(HDC, int) { return 0; }
COLORREF SetTextColor(HDC, COLORREF c) { g_col = c; return 0; }
BOOL BitBlt(HDC, int, int, int, int, HDC, int, int, DWORD) { return 1; }
BOOL StretchBlt(HDC, int, int, int, int, HDC, int, int, int, int, DWORD) { return 1; }
int lstrlen(const WCHAR *s) { return (int)wcslen(s); }
BOOL GetTextExtentPoint32(HDC, const WCHAR *w, int n, SIZE *sz) { sz->cx = n * g_curFontH * 52 / 100; sz->cy = g_curFontH + 3; return 1; }
BOOL ExtTextOut(HDC, int x, int y, UINT, const RECT *, const WCHAR *w, UINT n, const int *) {
  if (g_ncalls >= 600) return 1;
  TextCall &c = g_calls[g_ncalls++]; c.x = x; c.y = y; c.h = g_curFontH; c.col = g_col;
  int k = 0;   // Latin-1 -> UTF-8
  for (UINT i = 0; i < n && k < 190; i++) {
    unsigned v = (unsigned)w[i];
    if (v < 0x80) c.s[k++] = (char)v;
    else { c.s[k++] = (char)(0xC0 | (v >> 6)); c.s[k++] = (char)(0x80 | (v & 0x3F)); }
  }
  c.s[k] = 0; return 1;
}
int MultiByteToWideChar(UINT, DWORD, const char *s, int, WCHAR *o, int max) {
  int i = 0; for (; s[i] && i < max - 1; i++) o[i] = (WCHAR)(unsigned char)s[i]; o[i] = 0; return i + 1;
}
static void narrow(const WCHAR *w, char *o, int max) { int i = 0; for (; w[i] && i < max - 1; i++) o[i] = (w[i] == L'\\') ? '/' : (char)w[i]; o[i] = 0; }
int wsprintf(WCHAR *out, const WCHAR *fmt, ...) {
  WCHAR f2[200]; int k = 0;
  for (int i = 0; fmt[i] && k < 195; i++) { f2[k++] = fmt[i]; if (fmt[i] == L'%' && fmt[i + 1] == L's') { f2[k++] = L'l'; } }
  f2[k] = 0; va_list ap; va_start(ap, fmt); int r = vswprintf(out, 260, f2, ap); va_end(ap); return r;
}
HANDLE CreateFile(const WCHAR *p, DWORD acc, DWORD, void *, DWORD, DWORD, HANDLE) {
  char n[400]; narrow(p, n, 400); FILE *f = fopen(n, (acc & GENERIC_WRITE) ? "wb" : "rb"); return f ? (HANDLE)f : INVALID_HANDLE_VALUE;
}
BOOL WriteFile(HANDLE h, const void *b, DWORD n, DWORD *w, void *) { *w = (DWORD)fwrite(b, 1, n, (FILE *)h); return 1; }
BOOL ReadFile(HANDLE h, void *b, DWORD n, DWORD *r, void *) { *r = (DWORD)fread(b, 1, n, (FILE *)h); return 1; }
BOOL FlushFileBuffers(HANDLE h) { fflush((FILE *)h); return 1; }
BOOL CloseHandle(HANDLE h) { fclose((FILE *)h); return 1; }
DWORD GetFileSize(HANDLE h, DWORD *) { FILE *f = (FILE *)h; long p = ftell(f); fseek(f, 0, SEEK_END); long s = ftell(f); fseek(f, p, SEEK_SET); return (DWORD)s; }
BOOL DeleteFile(const WCHAR *p) { char n[400]; narrow(p, n, 400); return remove(n) == 0; }
BOOL MoveFile(const WCHAR *a, const WCHAR *b) { char x[400], y[400]; narrow(a, x, 400); narrow(b, y, 400); return rename(x, y) == 0; }
DWORD GetTickCount() { return g_tick; }
void GetLocalTime(SYSTEMTIME *t) { memset(t, 0, sizeof(*t)); t->wYear = 2026; t->wMonth = 11; t->wDay = 5; t->wHour = 14; t->wMinute = 30; }
BOOL SystemTimeToFileTime(const SYSTEMTIME *, FILETIME *f) { unsigned __int64 v = (1793000000ULL + 11644473600ULL) * 10000000ULL; f->dwLowDateTime = (DWORD)v; f->dwHighDateTime = (DWORD)(v >> 32); return 1; }
BOOL MessageBeep(UINT) { return 1; }
void SystemIdleTimerReset() {}
DWORD GetModuleFileName(HINSTANCE, WCHAR *, DWORD) { return 0; }
HWND FindWindow(const WCHAR *, const WCHAR *) { return 0; }
BOOL SetForegroundWindow(HWND) { return 1; }
WORD RegisterClass(const WNDCLASS *) { return 1; }
HWND CreateWindowEx(DWORD, const WCHAR *, const WCHAR *, DWORD, int, int, int, int, HWND, void *, HINSTANCE, void *) { return 0; }
int GetSystemMetrics(int) { return 240; }
BOOL MoveWindow(HWND, int, int, int, int, BOOL) { return 1; }
UINT SetTimer(HWND, UINT, UINT, void *) { return 1; }
BOOL KillTimer(HWND, UINT) { return 1; }
BOOL DestroyWindow(HWND) { return 1; }
void PostQuitMessage(int) {}
LRESULT DefWindowProc(HWND, UINT, WPARAM, LPARAM) { return 0; }
HDC BeginPaint(HWND, PAINTSTRUCT *) { return (HDC)1; }
BOOL EndPaint(HWND, const PAINTSTRUCT *) { return 1; }
BOOL GetMessage(MSG *, HWND, UINT, UINT) { return 0; }
BOOL TranslateMessage(const MSG *) { return 1; }
LRESULT DispatchMessage(const MSG *) { return 0; }
int MessageBox(HWND, const WCHAR *, const WCHAR *, UINT) { return 0; }
BOOL SHFullScreen(HWND, DWORD) { return 1; }
BOOL GetWindowRect(HWND, RECT *r) { r->left = r->top = 0; r->right = 240; r->bottom = 320; return 1; }
HWND GetForegroundWindow() { return 0; }
HICON LoadIcon(HINSTANCE, const WCHAR *) { return 0; }

// ------------- scenari -------------
static void dump(const char *dir, const char *name) {
  char p[300]; snprintf(p, sizeof(p), "%s/%s.raw", dir, name);
  FILE *f = fopen(p, "wb"); fwrite(gFB, 2, GW * GH, f); fclose(f);
  snprintf(p, sizeof(p), "%s/%s.txt", dir, name);
  f = fopen(p, "w");
  for (int i = 0; i < g_ncalls; i++) fprintf(f, "%d\t%d\t%d\t%lu\t%s\n", g_calls[i].x, g_calls[i].y, g_calls[i].h, g_calls[i].col, g_calls[i].s);
  fclose(f); g_ncalls = 0;
}
static void shot(const char *dir, const char *name, Scr s, u32 now) {
  scr = s; g_tick = now; g_ncalls = 0; render(now); dump(dir, name);
}

int main(int argc, char **argv) {
  const char *dir = argv[1];                       // dove scrivere
  const char *root = argv[2];                      // contiene mons/
  mbstowcs(gDir, root, MAX_PATH);
  plat_deleteFile("tamapoke.sav"); plat_deleteFile("tamapoke.sav.tmp");
  gfxInit(0);
  loadThumbs();
  pet.begin();
  pet.syncClock(nowEpoch());
  shot(dir, "01_starter", SC_STARTER, 5000);
  pet.chooseStarter(4); scr = SC_MAIN;
  shot(dir, "02_uovo", SC_MAIN, 5000);
  pet.eggTap(); pet.eggTap();
  shot(dir, "03_uovo_crepa", SC_MAIN, 5100);
  pet.eggTap();                                     // si schiude (Charmander)
  pet.ageMinutes = 5 * 60;
  g_tick = 6000; shot(dir, "04_main", SC_MAIN, 6000);
  g_tick = 9000; shot(dir, "04b_main", SC_MAIN, 9000);
  pet.fullness = 20; pet.hygiene = 25; pet.poops = 2;
  shot(dir, "05_fame_cacche", SC_MAIN, 9500);
  pet.fullness = 80; pet.hygiene = 90; pet.poops = 0;
  feedMenuUntil = 9999999; shot(dir, "06_menu_cibo", SC_MAIN, 10000); feedMenuUntil = 0;
  pet.ageMinutes = 17 * 60; pet.joy = pet.energy = 80;
  shot(dir, "07_bottone_evolvi", SC_MAIN, 11000);
  dlg = DLG_EVOLVE; shot(dir, "08_dialogo_evolvi", SC_MAIN, 11100); dlg = DLG_NONE;
  shot(dir, "09_menu", SC_MENU, 11200);
  for (int p = 0; p < 4; p++) { cardPage = p; char n[32]; sprintf(n, "10_scheda_%d", p); shot(dir, n, SC_CARD, 11300); }
  pet.evolve(); g_tick = 11400; ensureMon();
  g_tick = 12500; shot(dir, "11_evoluzione", SC_MAIN, 12500);
  g_tick = 13500; shot(dir, "11b_evoluzione", SC_MAIN, 13500);
  g_tick = 20000; pet.update(20000); shot(dir, "12_dopo_evo", SC_MAIN, 20000);
  dexPage = 0; shot(dir, "13_pokedex", SC_DEX, 20100);
  dexSel = 5; shot(dir, "14_dettaglio", SC_DEXDETAIL, 20200);
  dexSel = 40; shot(dir, "14b_dettaglio_ignoto", SC_DEXDETAIL, 20200);
  strcpy(kbBuf, "FIAMMA"); kbLen = 6; shot(dir, "15_tastiera", SC_KEYB, 20300);
  startGame(); shot(dir, "16a_gioco_pronto", SC_GAME, 20350); gameState = 1; gameScore = 7; berryY = 120; berryX = 150; gamePad = 100; gameLast = 20400;
  shot(dir, "16_gioco", SC_GAME, 20400);
  startSack(); sackState = 1; sackHits = 12; sackEnd = 27000; sackShake = 20500;
  shot(dir, "17_sacco", SC_SACK, 20500);
  startBath(); bathEnd = 22000; shot(dir, "18_bagno", SC_BATH, 21000);
  pet.sleeping = true; shot(dir, "19_sonno", SC_MAIN, 21500); shot(dir, "19b_sonno", SC_MAIN, 21900); pet.sleeping = false;
  // ---- scambio via QR: schermate + un "altro giocatore" simulato (messaggio con altro nonce e altro Pokemon) ----
  {
    pet.ageMinutes = 5 * 60; pet.speciesId = 5; pet.shiny = false;
    openTrade(); shot(dir, "30_scambio_menu", SC_TRADE, 23000);
    tradeStartQr(pet); shot(dir, "31_scambio_qr", SC_TRADE, 23100);
    tradeQrScan(); pumpTrade(); shot(dir, "32_scansione_fallita", SC_TRADE, 23200);      // fotocamera finta: nessun codice
    tradeQrShow(); pumpTrade(); shot(dir, "33_mio_codice", SC_TRADE, 23300);            // il mio codice a tutto schermo
    FILE *qf = fopen("/tmp/my_qr_dump.txt", "wb");
    if (qf) { for (int i = 0; i < gQrN * gQrN; i++) fputc(gQrMods[i] ? '#' : '.', qf); fclose(qf); }
    tradeEvent(TV_QR_CANCELLED, 0, 0, pet); gQrShow = false;
    // messaggio dell'altro: copio il mio, cambio nonce e Pokemon e ricalcolo il checksum
    tradeQrShow(); u8 cmd[200]; int cn = 0; tradePoll(cmd, &cn);                         // cmd[0]=TC_QR_SHOW, cmd[1]=flag, poi il messaggio
    u8 peer[200]; int pn = cn - 2; memcpy(peer, cmd + 2, pn);
    peer[6] ^= 0x5A; peer[7] ^= 0xA5; peer[8] ^= 0x33; peer[9] ^= 0x77;                  // nonce diverso
    peer[14] = 25; peer[15] = 0; peer[16] = 1;                                           // specie 25, shiny
    u32 h = 2166136261UL; for (int i = 0; i < pn - 4; i++) { h ^= peer[i]; h *= 16777619UL; }
    peer[pn - 4] = (u8)h; peer[pn - 3] = (u8)(h >> 8); peer[pn - 2] = (u8)(h >> 16); peer[pn - 1] = (u8)(h >> 24);
    tradeEvent(TV_QR_SCANNED, peer, pn, pet);
    shot(dir, "34_anteprima", SC_TRADE, 23400);
    tradeConfirm(pet); pumpTrade(); shot(dir, "35_conferma_mostra_codice", SC_TRADE, 23500);   // ora mostro il mio codice
    printf("stato dopo conferma: %d (TS_WAIT=%d)\n", tradeState(), (int)TS_WAIT);
    gQrShow = false; tradeEvent(TV_QR_SHOWN, 0, 0, pet);                                  // tocco "Fine": lo scambio parte
    printf("stato dopo Fine: %d (TS_ANIM=%d), specie ora %d, nuova nel dex: %d\n", tradeState(), (int)TS_ANIM, (int)pet.speciesId, (int)tradeIsNew());
    u32 t0 = tradeAnimStart();
    shot(dir, "36_anim_1", SC_TRADE, t0 + 900); shot(dir, "37_anim_2", SC_TRADE, t0 + 2600);
    shot(dir, "38_anim_3", SC_TRADE, t0 + 5200); shot(dir, "39_anim_4", SC_TRADE, t0 + 6200); shot(dir, "40_anim_5", SC_TRADE, t0 + 7900);
    tradeTick(t0 + 8300); shot(dir, "41_scambio_fatto", SC_TRADE, t0 + 8400);
    TradeOffer bx; printf("scatola contiene: %d\n", tradeBoxPeek(&bx) ? (int)bx.species : -1);
    tradeLeave(); gQrShow = false; scr = SC_MAIN;
  }
  gScroll = 0; shot(dir, "22_scroll0", SC_MAIN, 22000);
  gScroll = 137; travelState = 2; shot(dir, "22_scroll1", SC_MAIN, 22100);
  gScroll = 400; shot(dir, "22_scroll2", SC_MAIN, 22200);
  travelState = 0;
  pet.release(); shot(dir, "20_addio", SC_MAIN, 21600);
  gLang = LANG_EN; shot(dir, "21_addio_en", SC_MAIN, 21700);
  printf("anteprime scritte\n");
  return 0;
}
