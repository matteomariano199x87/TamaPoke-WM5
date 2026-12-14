// Generatore di codici QR (modalita' byte, correzione errori L, versioni 1-6) e collegamento a quirc.
// C++03, nessuna libreria: serve anche su Windows Mobile 5 / Visual Studio 2008.
#include "qrcode.h"
#include <string.h>
#include <stdlib.h>
#include "quirc/quirc.h"

namespace {
struct Ver { int total, ec, blocks, dataPer; };   // codeword totali, EC per blocco, blocchi, dati per blocco
const Ver VER[7] = { {0,0,0,0}, {26,7,1,19}, {44,10,1,34}, {70,15,1,55}, {100,20,1,80}, {134,26,1,108}, {172,18,2,68} };
const int ALIGN[7] = { 0, 0, 18, 22, 26, 30, 34 };

u8 gExp[512], gLog[256];
bool gInit = false;
void gfInit() {
  if (gInit) return;
  int x = 1;
  for (int i = 0; i < 255; i++) { gExp[i] = (u8)x; gLog[x] = (u8)i; x <<= 1; if (x & 0x100) x ^= 0x11D; }
  for (int i = 255; i < 512; i++) gExp[i] = gExp[i - 255];
  gInit = true;
}
u8 gfMul(int a, int b) { return (a == 0 || b == 0) ? 0 : gExp[gLog[a] + gLog[b]]; }

// resto della divisione di Reed-Solomon
void rsEc(const u8 *data, int n, int ec, u8 *out) {
  u8 gen[32];
  memset(gen, 0, sizeof(gen));
  gen[0] = 1;
  int deg = 0;
  for (int i = 0; i < ec; i++) {                  // gen = gen * (x - a^i)
    for (int j = deg + 1; j >= 1; j--) gen[j] = (u8)(gen[j - 1] ^ gfMul(gen[j], gExp[i]));
    gen[0] = gfMul(gen[0], gExp[i]);
    deg++;
  }
  // gen[0..ec-1] = coefficienti da x^0 a x^(ec-1) (il termine di grado ec e' 1)
  u8 rem[32];
  memset(rem, 0, sizeof(rem));
  for (int i = 0; i < n; i++) {
    int f = data[i] ^ rem[0];
    for (int j = 0; j < ec - 1; j++) rem[j] = rem[j + 1];
    rem[ec - 1] = 0;
    if (f) for (int j = 0; j < ec; j++) rem[j] ^= gfMul(gen[ec - 1 - j], f);
  }
  memcpy(out, rem, ec);
}

struct Mat {
  int n;
  u8 m[QR_MAX_SIZE * QR_MAX_SIZE];
  u8 fn[QR_MAX_SIZE * QR_MAX_SIZE];
  void set(int x, int y, bool d) { if (x >= 0 && y >= 0 && x < n && y < n) { m[y * n + x] = d; fn[y * n + x] = 1; } }
  bool get(int x, int y) const { return m[y * n + x] != 0; }
};

void finder(Mat &t, int cx, int cy) {
  for (int dy = -4; dy <= 4; dy++)
    for (int dx = -4; dx <= 4; dx++) {
      int d = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
      t.set(cx + dx, cy + dy, d != 2 && d != 4);
    }
}

void formatBits(Mat &t, int mask) {
  int data = (1 << 3) | mask;                     // livello L = 01
  int rem = data;
  for (int i = 0; i < 10; i++) rem = (rem << 1) ^ ((rem >> 9) * 0x537);
  int bits = ((data << 10) | rem) ^ 0x5412;
  int n = t.n;
  for (int i = 0; i <= 5; i++) t.set(8, i, ((bits >> i) & 1) != 0);
  t.set(8, 7, ((bits >> 6) & 1) != 0);
  t.set(8, 8, ((bits >> 7) & 1) != 0);
  t.set(7, 8, ((bits >> 8) & 1) != 0);
  for (int i = 9; i < 15; i++) t.set(14 - i, 8, ((bits >> i) & 1) != 0);
  for (int i = 0; i < 8; i++) t.set(n - 1 - i, 8, ((bits >> i) & 1) != 0);
  for (int i = 8; i < 15; i++) t.set(8, n - 15 + i, ((bits >> i) & 1) != 0);
  t.set(8, n - 8, true);                          // modulo scuro fisso
}

bool maskBit(int mask, int x, int y) {
  switch (mask) {
    case 0: return (x + y) % 2 == 0;
    case 1: return y % 2 == 0;
    case 2: return x % 3 == 0;
    case 3: return (x + y) % 3 == 0;
    case 4: return (x / 3 + y / 2) % 2 == 0;
    case 5: return (x * y) % 2 + (x * y) % 3 == 0;
    case 6: return ((x * y) % 2 + (x * y) % 3) % 2 == 0;
  }
  return ((x + y) % 2 + (x * y) % 3) % 2 == 0;
}

int penalty(const Mat &t) {
  int n = t.n, score = 0;
  for (int pass = 0; pass < 2; pass++) {          // 1) serie di 5+ uguali; 3) schema simile a un finder
    for (int a = 0; a < n; a++) {
      int run = 1; bool prev = pass ? t.get(a, 0) : t.get(0, a);
      u32 win = 0;
      for (int b = 0; b < n; b++) {
        bool c = pass ? t.get(a, b) : t.get(b, a);
        if (b > 0) {
          if (c == prev) { run++; if (run == 5) score += 3; else if (run > 5) score++; }
          else { run = 1; prev = c; }
        }
        win = ((win << 1) | (c ? 1u : 0u)) & 0x7FF;
        if (b >= 10 && (win == 0x05D || win == 0x5D0)) score += 40;
      }
    }
  }
  for (int y = 0; y + 1 < n; y++)                 // 2) blocchi 2x2
    for (int x = 0; x + 1 < n; x++) {
      bool c = t.get(x, y);
      if (c == t.get(x + 1, y) && c == t.get(x, y + 1) && c == t.get(x + 1, y + 1)) score += 3;
    }
  int dark = 0;                                   // 4) proporzione di scuri
  for (int i = 0; i < n * n; i++) dark += t.m[i];
  int total = n * n;
  int k = (abs(dark * 20 - total * 10) + total - 1) / total - 1;
  if (k > 0) score += k * 10;
  return score;
}
}  // namespace

int qrEncode(const u8 *data, int len, u8 *mods) {
  gfInit();
  int v = 0;
  for (int i = 1; i <= 6; i++) {
    int cap = VER[i].blocks * VER[i].dataPer;
    if (4 + 8 + len * 8 <= cap * 8) { v = i; break; }
  }
  if (!v || len < 0) return 0;
  const Ver &vi = VER[v];
  int dataCw = vi.blocks * vi.dataPer;

  // flusso di bit: modo byte (0100), lunghezza (8 bit), dati, terminatore, riempimento
  u8 cw[140];
  memset(cw, 0, sizeof(cw));
  int bit = 0;
#define PUT(val, cnt) do { for (int _k = (cnt) - 1; _k >= 0; _k--) { if (((val) >> _k) & 1) cw[bit >> 3] |= (u8)(0x80 >> (bit & 7)); bit++; } } while (0)
  PUT(4, 4);
  PUT(len, 8);
  for (int i = 0; i < len; i++) PUT(data[i], 8);
  int cap = dataCw * 8;
  int term = cap - bit; if (term > 4) term = 4;
  bit += term;
  bit = (bit + 7) & ~7;
  for (int pad = 0, i = bit >> 3; i < dataCw; i++, pad ^= 1) cw[i] = pad ? 0x11 : 0xEC;
#undef PUT

  // blocchi + correzione errori, poi interleaving
  u8 ecb[2][32];
  for (int b = 0; b < vi.blocks; b++) rsEc(cw + b * vi.dataPer, vi.dataPer, vi.ec, ecb[b]);
  u8 fin[180];
  int fn = 0;
  for (int i = 0; i < vi.dataPer; i++) for (int b = 0; b < vi.blocks; b++) fin[fn++] = cw[b * vi.dataPer + i];
  for (int i = 0; i < vi.ec; i++) for (int b = 0; b < vi.blocks; b++) fin[fn++] = ecb[b][i];

  static Mat base, best, cur;
  memset(&base, 0, sizeof(base));
  int n = 17 + 4 * v;
  base.n = n;
  for (int i = 0; i < n; i++) { base.set(6, i, i % 2 == 0); base.set(i, 6, i % 2 == 0); }   // timing
  finder(base, 3, 3); finder(base, n - 4, 3); finder(base, 3, n - 4);
  if (v >= 2) {                                    // un solo allineamento
    int c = ALIGN[v];
    for (int dy = -2; dy <= 2; dy++)
      for (int dx = -2; dx <= 2; dx++) {
        int d = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
        base.set(c + dx, c + dy, d != 1);
      }
  }
  formatBits(base, 0);                             // riserva le aree del formato

  // dati a zig-zag
  int i = 0, totalBits = fn * 8;
  for (int right = n - 1; right >= 1; right -= 2) {
    if (right == 6) right = 5;
    for (int vert = 0; vert < n; vert++)
      for (int j = 0; j < 2; j++) {
        int x = right - j;
        bool up = ((right + 1) & 2) == 0;
        int y = up ? n - 1 - vert : vert;
        if (!base.fn[y * n + x] && i < totalBits) {
          base.m[y * n + x] = (fin[i >> 3] >> (7 - (i & 7))) & 1;
          i++;
        }
      }
  }

  int bestScore = 0x7FFFFFFF;
  for (int mask = 0; mask < 8; mask++) {
    cur = base;
    for (int y = 0; y < n; y++)
      for (int x = 0; x < n; x++)
        if (!cur.fn[y * n + x] && maskBit(mask, x, y)) cur.m[y * n + x] ^= 1;
    formatBits(cur, mask);
    int s = penalty(cur);
    if (s < bestScore) { bestScore = s; best = cur; }
  }
  for (int k = 0; k < n * n; k++) mods[k] = best.m[k] ? 1 : 0;
  return n;
}

// ----- testo del codice -----
static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

int qrMakeText(const u8 *msg, int n, char *out, int maxn) {
  int need = 5 + (n * 4 + 2) / 3;
  if (need + 1 > maxn) return 0;
  memcpy(out, "TPK1:", 5);
  int o = 5;
  for (int i = 0; i < n; i += 3) {
    u32 v = (u32)msg[i] << 16;
    if (i + 1 < n) v |= (u32)msg[i + 1] << 8;
    if (i + 2 < n) v |= msg[i + 2];
    out[o++] = B64[(v >> 18) & 63];
    out[o++] = B64[(v >> 12) & 63];
    if (i + 1 < n) out[o++] = B64[(v >> 6) & 63];
    if (i + 2 < n) out[o++] = B64[v & 63];
  }
  out[o] = 0;
  return o;
}

static int b64val(char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '-' || c == '+') return 62;
  if (c == '_' || c == '/') return 63;
  return -1;
}

int qrParseText(const char *text, int len, u8 *out, int maxn) {
  if (len < 6 || memcmp(text, "TPK1:", 5) != 0) return 0;
  int o = 0; u32 acc = 0; int bits = 0;
  for (int i = 5; i < len; i++) {
    char c = text[i];
    if (c == '=' || c == '\n' || c == '\r') continue;
    int v = b64val(c);
    if (v < 0) return 0;
    acc = (acc << 6) | (u32)v; bits += 6;
    if (bits >= 8) {
      bits -= 8;
      if (o >= maxn) return 0;
      out[o++] = (u8)((acc >> bits) & 0xFF);
    }
  }
  return o;
}

// ----- lettura (quirc) -----
int qrDecodeGray(const u8 *gray, int w, int h, u8 *out, int maxn) {
  struct quirc *q = quirc_new();
  if (!q) return 0;
  if (quirc_resize(q, w, h) < 0) { quirc_destroy(q); return 0; }
  int qw = 0, qh = 0;
  uint8_t *buf = quirc_begin(q, &qw, &qh);
  memcpy(buf, gray, (size_t)w * h);
  quirc_end(q);
  static struct quirc_code code;
  static struct quirc_data data;
  int res = 0;
  int count = quirc_count(q);
  for (int i = 0; i < count && !res; i++) {
    quirc_extract(q, i, &code);
    if (quirc_decode(&code, &data) != QUIRC_SUCCESS) continue;
    res = qrParseText((const char *)data.payload, data.payload_len, out, maxn);
  }
  quirc_destroy(q);
  return res;
}
