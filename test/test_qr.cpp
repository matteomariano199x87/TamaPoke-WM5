#include "qrcode.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
// qrtool gen <hexmsg> <scale> <quiet> out.pgm   |   qrtool dec in.pgm   |   qrtool roundtrip
static void pgm(const char *f, const u8 *g, int w, int h) { FILE *o = fopen(f, "wb"); fprintf(o, "P5\n%d %d\n255\n", w, h); fwrite(g, 1, w * h, o); fclose(o); }
int main(int argc, char **argv) {
  if (!strcmp(argv[1], "gen")) {
    u8 msg[200]; int n = (int)strlen(argv[2]) / 2;
    for (int i = 0; i < n; i++) { unsigned v; sscanf(argv[2] + 2 * i, "%2x", &v); msg[i] = (u8)v; }
    char txt[300]; int tl = qrMakeText(msg, n, txt, 300);
    static u8 mods[QR_MAX_SIZE * QR_MAX_SIZE]; int N = qrEncode((u8 *)txt, tl, mods);
    int sc = atoi(argv[3]), qz = atoi(argv[4]); int W = (N + 2 * qz) * sc;
    u8 *g = (u8 *)malloc(W * W); memset(g, 255, W * W);
    for (int y = 0; y < N * sc; y++) for (int x = 0; x < N * sc; x++) if (mods[(y / sc) * N + x / sc]) g[(y + qz * sc) * W + x + qz * sc] = 0;
    pgm(argv[5], g, W, W); printf("version-size %d text %d: %s\n", N, tl, txt); return 0;
  }
  if (!strcmp(argv[1], "dec")) {
    FILE *f = fopen(argv[2], "rb"); int w, h, mx; if (fscanf(f, "P5 %d %d %d", &w, &h, &mx) != 3) return 2; fgetc(f);
    u8 *g = (u8 *)malloc(w * h); if ((int)fread(g, 1, w * h, f) != w * h) return 2;
    u8 out[200]; int n = qrDecodeGray(g, w, h, out, 200);
    if (!n) { printf("NONE\n"); return 1; }
    for (int i = 0; i < n; i++) printf("%02x", out[i]); printf("\n"); return 0;
  }
  // roundtrip: lunghezze 1..95, dati casuali
  srand(7); int bad = 0, tot = 0;
  for (int L = 1; L <= 95; L++) for (int rep = 0; rep < 3; rep++) {
    u8 msg[200]; for (int i = 0; i < L; i++) msg[i] = (u8)(rand() & 255);
    char txt[300]; int tl = qrMakeText(msg, L, txt, 300);
    static u8 mods[QR_MAX_SIZE * QR_MAX_SIZE]; int N = qrEncode((u8 *)txt, tl, mods);
    if (!N) { printf("enc fail L=%d\n", L); bad++; continue; }
    int sc = 4, qz = 4, W = (N + 2 * qz) * sc; u8 *g = (u8 *)malloc(W * W); memset(g, 255, W * W);
    for (int y = 0; y < N * sc; y++) for (int x = 0; x < N * sc; x++) if (mods[(y / sc) * N + x / sc]) g[(y + qz * sc) * W + x + qz * sc] = 0;
    u8 out[200]; int n = qrDecodeGray(g, W, W, out, 200); tot++;
    if (n != L || memcmp(out, msg, L)) { printf("MISMATCH L=%d n=%d\n", L, n); bad++; }
    free(g);
  }
  printf("roundtrip: %d/%d ok\n", tot - bad, tot); return bad != 0;
}
