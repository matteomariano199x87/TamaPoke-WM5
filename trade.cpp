#include "trade.h"
#include "dex_wm.h"
#include "platform.h"
#include <string.h>

#define TP_MAGIC 0x544B5054UL      // "TPKT"
#define TP_VER 1
#define BOX_FILE "tamapoke.box"
enum { MSG_OFFER = 1, MSG_CONFIRM = 2, MSG_CANCEL = 3, MSG_BOX = 9 };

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
  void raw(void *d, int l) { if (n + l > len) { bad = true; memset(d, 0, l); return; } memcpy(d, p + n, l); n += l; }
};
u32 fnv(const u8 *d, int n) {
  u32 h = 2166136261UL;
  for (int i = 0; i < n; i++) { h ^= d[i]; h *= 16777619UL; }
  return h;
}

struct Cmd { u8 cmd; u8 data[160]; int n; };
Cmd g_q[8];
int g_qn = 0;

int g_state = TS_IDLE, g_err = TE_NONE, g_mode = 0;
u32 g_myNonce = 0, g_peerNonce = 0;
bool g_haveOffer = false, g_myConf = false, g_peerConf = false, g_shownQr = false, g_connected = false, g_isNew = false;
bool g_qrPendingShow = false;      // QR: confermato, aspetto che mostri il mio codice prima di scambiare
char g_detail[64] = "";
TradeOffer g_my, g_peer, g_give, g_get;
u32 g_animStart = 0;
}  // namespace

static void queue(u8 cmd, const u8 *data, int n) {
  if (g_qn >= 8) { g_qn = 7; }     // se Kotlin e' in ritardo si butta il piu' vecchio
  Cmd &c = g_q[g_qn++];
  c.cmd = cmd;
  c.n = n > 160 ? 160 : n;
  if (c.n) memcpy(c.data, data, c.n);
}

bool tradePoll(u8 *out, int *n) {
  if (g_qn == 0) return false;
  out[0] = g_q[0].cmd;
  memcpy(out + 1, g_q[0].data, g_q[0].n);
  *n = 1 + g_q[0].n;
  for (int i = 1; i < g_qn; i++) g_q[i - 1] = g_q[i];
  g_qn--;
  return true;
}

// ----- controllo dei dati -----
bool tradeValidOffer(const TradeOffer &o) {
  if (o.species < 1 || o.species > 151) return false;
  if (o.shiny > 1 || o.berryKnown > 1) return false;
  if (o.ageMinutes > 999UL * MINUTES_PER_LEVEL) return false;
  // nome: solo caratteri stampabili ASCII, terminato entro 11 caratteri
  int len = -1;
  for (int i = 0; i < 12; i++) {
    unsigned char ch = (unsigned char)o.nick[i];
    if (ch == 0) { len = i; break; }
    if (ch < 0x20 || ch > 0x7E) return false;
  }
  if (len < 0) return false;
  if (o.fullness > 100 || o.joy > 100 || o.energy > 100 || o.hygiene > 100) return false;
  if (o.weight > 100 || o.bond > 100) return false;
  if (o.trAtk > 100 || o.trDef > 100 || o.trSpe > 100) return false;
  // i geni nascono tra 90 e 110
  if (o.geneAtk < 90 || o.geneAtk > 110 || o.geneDef < 90 || o.geneDef > 110 || o.geneSpe < 90 || o.geneSpe > 110) return false;
  return true;
}

// ----- messaggi -----
static int buildMsg(u8 *out, u8 type, u32 a, u32 b, const TradeOffer *o) {
  Wr w(out);
  w.b32(TP_MAGIC); w.b8(TP_VER); w.b8(type); w.b32(a); w.b32(b);
  if (o) {
    w.b16((u16)o->species); w.b8(o->shiny); w.b32(o->ageMinutes);
    w.raw(o->nick, 12);
    w.b8(o->berryKnown); w.b8(o->weight);
    w.b8(o->geneAtk); w.b8(o->geneDef); w.b8(o->geneSpe);
    w.b8(o->trAtk); w.b8(o->trDef); w.b8(o->trSpe);
    w.b8(o->bond); w.b8(o->careMistakes);
    w.b8(o->fullness); w.b8(o->joy); w.b8(o->energy); w.b8(o->hygiene);
  }
  w.b32(fnv(out, w.n));
  return w.n;
}

// legge un messaggio: controlla firma, versione e checksum. type = 0 se non valido
static int parseMsg(const u8 *in, int n, u32 *a, u32 *b, TradeOffer *o) {
  if (n < 18 || n > 160) return 0;
  u32 want = in[n - 4] | ((u32)in[n - 3] << 8) | ((u32)in[n - 2] << 16) | ((u32)in[n - 1] << 24);
  if (fnv(in, n - 4) != want) return 0;
  Rd r(in, n - 4);
  if (r.b32() != TP_MAGIC) return 0;
  if (r.b8() != TP_VER) return 0;
  int type = (int)r.b8();
  *a = r.b32(); *b = r.b32();
  if (type == MSG_OFFER || type == MSG_BOX) {
    memset(o, 0, sizeof(*o));
    o->species = (s16)r.b16(); o->shiny = (u8)r.b8(); o->ageMinutes = r.b32();
    r.raw(o->nick, 12);
    o->berryKnown = (u8)r.b8(); o->weight = (u8)r.b8();
    o->geneAtk = (u8)r.b8(); o->geneDef = (u8)r.b8(); o->geneSpe = (u8)r.b8();
    o->trAtk = (u8)r.b8(); o->trDef = (u8)r.b8(); o->trSpe = (u8)r.b8();
    o->bond = (u8)r.b8(); o->careMistakes = (u8)r.b8();
    o->fullness = (u8)r.b8(); o->joy = (u8)r.b8(); o->energy = (u8)r.b8(); o->hygiene = (u8)r.b8();
    if (r.bad || r.n != n - 4) return 0;
    if (!tradeValidOffer(*o)) return 0;
  } else if (r.bad || r.n != n - 4) {
    return 0;
  }
  return type;
}

static u32 newNonce() {
  u32 v = 0;
  while (v == 0) v = ((u32)plat_rand(65536) << 16) ^ (u32)plat_rand(65536) ^ plat_millis();
  return v;
}

static void reset(const Pet &me) {
  g_state = TS_MENU; g_err = TE_NONE; g_mode = 0;
  g_haveOffer = g_myConf = g_peerConf = g_shownQr = g_connected = g_isNew = g_qrPendingShow = false;
  g_detail[0] = 0;
  g_myNonce = newNonce(); g_peerNonce = 0;
  memset(&g_my, 0, sizeof(g_my)); memset(&g_peer, 0, sizeof(g_peer));
  memset(&g_give, 0, sizeof(g_give)); memset(&g_get, 0, sizeof(g_get));
  if (me.canTrade()) me.tradeExport(g_my);
}

static void setDetail(const u8 *d, int n) {
  int k = 0;
  for (int i = 0; i < n && k < 62; i++) if (d[i] >= 0x20 && d[i] < 0x7F) g_detail[k++] = (char)d[i];
  g_detail[k] = 0;
}

static void fail(int err) {
  g_err = err;
  g_state = TS_ERROR;
  queue(TC_STOP, 0, 0);
}

// ----- scatola -----
static void boxWrite(const TradeOffer &o) {
  u8 buf[160];
  int n = buildMsg(buf, MSG_BOX, 0, 0, &o);
  plat_writeFile(BOX_FILE, buf, n);
}

bool tradeBoxPeek(TradeOffer *o) {
  u8 buf[160];
  int n = plat_readFile(BOX_FILE, buf, sizeof(buf));
  if (n <= 0) return false;
  u32 a, b;
  TradeOffer t;
  if (parseMsg(buf, n, &a, &b, &t) != MSG_BOX) return false;
  if (o) *o = t;
  return true;
}

bool tradeBoxRestore(Pet &me) {
  TradeOffer box;
  if (!tradeBoxPeek(&box) || !me.canTrade()) return false;
  TradeOffer cur;
  me.tradeExport(cur);
  me.tradeImport(box);          // riprende quello nella scatola
  boxWrite(cur);                // e quello di prima va nella scatola
  return true;
}

// ----- avvio e uscita -----
void tradeOpen(const Pet &me) {
  g_qn = 0;
  reset(me);
}

void tradeLeave() {
  if (g_state != TS_IDLE && g_state != TS_MENU) queue(TC_STOP, 0, 0);
  g_state = TS_IDLE;
}

void tradeStartNearby(const Pet &me) {
  if (!me.canTrade()) return;
  reset(me);
  g_mode = 0;
  g_state = TS_NEARBY;
  queue(TC_NEARBY_START, 0, 0);
}

void tradeStartQr(const Pet &me) {
  if (!me.canTrade()) return;
  reset(me);
  g_mode = 1;
  g_state = TS_QR;
}

void tradeQrShow() {
  u8 buf[160];
  buf[0] = g_haveOffer ? 0 : 1;               // 1 = dopo averlo mostrato tocca scansionare il suo
  int n = buildMsg(buf + 1, MSG_OFFER, g_myNonce, 0, &g_my);
  queue(TC_QR_SHOW, buf, n + 1);
}

void tradeQrScan() { queue(TC_QR_SCAN, 0, 0); }

static void tryPreview() {
  // QR: appena ho il codice dell'altro parte l'anteprima (il mio codice lo mostro dopo la conferma)
  if (g_state == TS_QR && g_haveOffer) { g_state = TS_PREVIEW; queue(TC_QR_CLOSE, 0, 0); }
}

// scambio effettivo: il mio Pokemon va nella scatola, quello dell'altro diventa il mio
static void apply(Pet &me) {
  me.tradeExport(g_give);
  g_get = g_peer;
  g_isNew = !me.isRegistered(g_peer.species);
  boxWrite(g_give);
  me.tradeImport(g_peer);
  g_state = TS_ANIM;
  g_animStart = plat_millis();
  g_qrPendingShow = false;
  queue(TC_QR_CLOSE, 0, 0);
}

void tradeConfirm(Pet &me) {
  if (g_state != TS_PREVIEW || !g_haveOffer || g_myConf) return;
  g_myConf = true;
  if (g_mode == 0) {
    u8 buf[160];
    int n = buildMsg(buf, MSG_CONFIRM, g_myNonce, g_peerNonce, 0);
    queue(TC_NEARBY_SEND, buf, n);
    if (g_peerConf) apply(me); else g_state = TS_WAIT;
  } else if (g_shownQr) {
    apply(me);                  // via QR non c'e' un canale: l'altro ha gia' il mio codice
  } else {
    // mostro il mio codice (l'altro lo scansiona) e scambio quando tocco "Fatto"
    g_qrPendingShow = true;
    g_state = TS_WAIT;
    tradeQrShow();
  }
}

void tradeCancel() {
  if (g_mode == 0 && g_connected) {
    u8 buf[160];
    int n = buildMsg(buf, MSG_CANCEL, g_myNonce, g_peerNonce, 0);
    queue(TC_NEARBY_SEND, buf, n);
  }
  queue(TC_STOP, 0, 0);
  g_state = TS_MENU;
  g_haveOffer = g_myConf = g_peerConf = g_shownQr = g_connected = g_qrPendingShow = false;
}

void tradeEvent(int ev, const u8 *data, int n, Pet &me) {
  if (g_state == TS_IDLE) return;
  switch (ev) {
    case TV_CONNECTED:
      if (g_state != TS_NEARBY) return;
      g_connected = true;
      {
        u8 buf[160];
        int m = buildMsg(buf, MSG_OFFER, g_myNonce, 0, &g_my);
        queue(TC_NEARBY_SEND, buf, m);
      }
      break;
    case TV_LOST:
      g_connected = false;
      if (g_state == TS_NEARBY || g_state == TS_PREVIEW || g_state == TS_WAIT) fail(TE_LOST);
      break;
    case TV_FAILED_SERV: setDetail(data, n); if (g_state == TS_NEARBY) fail(TE_NOSERV); break;
    case TV_FAILED_PERM: setDetail(data, n); if (g_state == TS_NEARBY) fail(TE_NOPERM); break;
    case TV_FAILED_OTHER: setDetail(data, n); if (g_state == TS_NEARBY) fail(TE_OTHER); break;
    case TV_QR_CANCELLED:
      if (g_qrPendingShow) { g_qrPendingShow = false; g_myConf = false; g_state = TS_PREVIEW; }   // ci ripensa: torna all'anteprima
      break;
    case TV_QR_SHOWN:
      if (g_mode != 1) break;
      g_shownQr = true;
      if (g_qrPendingShow && g_haveOffer && g_myConf) apply(me);                 // l'altro ha il mio codice: scambio
      else if (g_state == TS_QR && !g_haveOffer) queue(TC_QR_SCAN, 0, 0);       // ora tocca a me scansionare il suo
      break;
    case TV_RECV:
    case TV_QR_SCANNED: {
      if (g_state != TS_NEARBY && g_state != TS_QR && g_state != TS_PREVIEW && g_state != TS_WAIT) return;
      u32 a = 0, b = 0;
      TradeOffer o;
      int type = parseMsg(data, n, &a, &b, &o);
      if (type == 0) { if (g_state == TS_QR) { g_err = TE_BAD; } else fail(TE_BAD); return; }
      if (type == MSG_OFFER) {
        if (a == g_myNonce) { g_err = TE_OWNQR; return; }       // e' il mio stesso codice
        if (g_haveOffer && a != g_peerNonce) { if (g_state == TS_QR) g_err = TE_TOOMANY; return; }
        g_peerNonce = a; g_peer = o; g_haveOffer = true; g_err = TE_NONE;
        if (g_state == TS_NEARBY) g_state = TS_PREVIEW;
        else tryPreview();
      } else if (type == MSG_CONFIRM) {
        if (g_mode != 0 || !g_haveOffer || a != g_peerNonce || b != g_myNonce) return;
        g_peerConf = true;
        if (g_myConf && g_state == TS_WAIT) apply(me);
      } else if (type == MSG_CANCEL) {
        if (g_mode == 0 && g_haveOffer && a == g_peerNonce) fail(TE_CANCEL);
      }
      break;
    }
  }
}

void tradeTick(u32 now) {
  if (g_state == TS_ANIM && (u32)(now - g_animStart) >= TRADE_ANIM_MS) {
    g_state = TS_DONE;
    queue(TC_STOP, 0, 0);
  }
}

int tradeState() { return g_state; }
int tradeError() { return g_err; }
const char *tradeErrorDetail() { return g_detail; }
int tradeMode() { return g_mode; }
bool tradeHaveOffer() { return g_haveOffer; }
bool tradeShownQr() { return g_shownQr; }
bool tradeMyConfirmed() { return g_myConf; }
const TradeOffer &tradeMine() { return g_my; }
const TradeOffer &tradePeer() { return g_peer; }
const TradeOffer &tradeGive() { return g_give; }
const TradeOffer &tradeGet() { return g_get; }
bool tradeIsNew() { return g_isNew; }
u32 tradeAnimStart() { return g_animStart; }
