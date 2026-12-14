#include "gfx.h"
#include <string.h>

u16 *gFB = 0;
static HBITMAP gBmp = 0;
static HBITMAP gOldBmp = 0;
static HDC gDC = 0;
static HFONT gFont[FONT_COUNT] = { 0, 0, 0 };
static HFONT gOldFont = 0;

bool gfxInit(HWND hwnd) {
  HDC wdc = GetDC(hwnd);
  gDC = CreateCompatibleDC(wdc);
  ReleaseDC(hwnd, wdc);
  if (!gDC) return false;

  struct { BITMAPINFOHEADER h; DWORD mask[3]; } bi;
  memset(&bi, 0, sizeof(bi));
  bi.h.biSize = sizeof(BITMAPINFOHEADER);
  bi.h.biWidth = GW;
  bi.h.biHeight = -GH;               // top-down
  bi.h.biPlanes = 1;
  bi.h.biBitCount = 16;
  bi.h.biCompression = BI_BITFIELDS; // RGB565
  bi.mask[0] = 0xF800; bi.mask[1] = 0x07E0; bi.mask[2] = 0x001F;

  void *bits = 0;
  gBmp = CreateDIBSection(gDC, (BITMAPINFO *)&bi, DIB_RGB_COLORS, &bits, NULL, 0);
  if (!gBmp || !bits) return false;
  gFB = (u16 *)bits;
  gOldBmp = (HBITMAP)SelectObject(gDC, gBmp);

  static const int hgt[FONT_COUNT] = { -11, -14, -20 };
  static const int wgt[FONT_COUNT] = { FW_NORMAL, FW_NORMAL, FW_BOLD };
  for (int i = 0; i < FONT_COUNT; i++) {
    LOGFONT lf;
    memset(&lf, 0, sizeof(lf));
    lf.lfHeight = hgt[i];
    lf.lfWeight = wgt[i];
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = DEFAULT_QUALITY;
    gFont[i] = CreateFontIndirect(&lf);
  }
  SetBkMode(gDC, TRANSPARENT);
  gOldFont = (HFONT)SelectObject(gDC, gFont[FONT_M]);
  memset(gFB, 0, GW * GH * 2);
  return true;
}

void gfxShutdown() {
  if (gDC) {
    if (gOldFont) SelectObject(gDC, gOldFont);
    if (gOldBmp) SelectObject(gDC, gOldBmp);
  }
  for (int i = 0; i < FONT_COUNT; i++)
    if (gFont[i]) { DeleteObject(gFont[i]); gFont[i] = 0; }
  if (gBmp) { DeleteObject(gBmp); gBmp = 0; }
  if (gDC) { DeleteDC(gDC); gDC = 0; }
  gFB = 0;
}

void gfxPresent(HDC dc, int dstW, int dstH) {
  if (!gDC) return;
  int s = dstW / GW;
  int s2 = dstH / GH;
  if (s2 < s) s = s2;
  if (s < 1) s = 1;
  int ox = (dstW - GW * s) / 2;
  int oy = (dstH - GH * s) / 2;
  if (s == 1) BitBlt(dc, ox, oy, GW, GH, gDC, 0, 0, SRCCOPY);
  else StretchBlt(dc, ox, oy, GW * s, GH * s, gDC, 0, 0, GW, GH, SRCCOPY);
}

u16 lerp565(u16 a, u16 b, int i, int n) {
  if (n <= 0) return a;
  int ar = (a >> 11) & 31, ag = (a >> 5) & 63, ab = a & 31;
  int br = (b >> 11) & 31, bg = (b >> 5) & 63, bb = b & 31;
  int r = ar + (br - ar) * i / n;
  int g = ag + (bg - ag) * i / n;
  int bl = ab + (bb - ab) * i / n;
  return (u16)((r << 11) | (g << 5) | bl);
}

void putPx(int x, int y, u16 c) {
  if ((unsigned)x < (unsigned)GW && (unsigned)y < (unsigned)GH) gFB[y * GW + x] = c;
}

void fillRect(int x, int y, int w, int h, u16 c) {
  if (w <= 0 || h <= 0) return;
  int x1 = x + w, y1 = y + h;
  if (x < 0) x = 0;
  if (y < 0) y = 0;
  if (x1 > GW) x1 = GW;
  if (y1 > GH) y1 = GH;
  for (int j = y; j < y1; j++) {
    u16 *p = gFB + j * GW + x;
    for (int i = x; i < x1; i++) *p++ = c;
  }
}

void clearScreen(u16 c) { fillRect(0, 0, GW, GH, c); }

void frameRect(int x, int y, int w, int h, u16 c) {
  fillRect(x, y, w, 1, c);
  fillRect(x, y + h - 1, w, 1, c);
  fillRect(x, y, 1, h, c);
  fillRect(x + w - 1, y, 1, h, c);
}

void fillRoundRect(int x, int y, int w, int h, int r, u16 c) {
  if (r * 2 > w) r = w / 2;
  if (r * 2 > h) r = h / 2;
  fillRect(x + r, y, w - 2 * r, h, c);
  fillRect(x, y + r, r, h - 2 * r, c);
  fillRect(x + w - r, y + r, r, h - 2 * r, c);
  fillCircle(x + r, y + r, r, c);
  fillCircle(x + w - r - 1, y + r, r, c);
  fillCircle(x + r, y + h - r - 1, r, c);
  fillCircle(x + w - r - 1, y + h - r - 1, r, c);
}

void fillCircle(int cx, int cy, int r, u16 c) { fillEllipse(cx, cy, r, r, c); }

void fillEllipse(int cx, int cy, int rx, int ry, u16 c) {
  if (rx <= 0 || ry <= 0) return;
  for (int dy = -ry; dy <= ry; dy++) {
    // semi-larghezza alla riga dy: rx * sqrt(1 - (dy/ry)^2), in interi
    long t = (long)ry * ry - (long)dy * dy;
    long w2 = (long)rx * rx * t / ((long)ry * ry);
    int w = 0;
    while ((long)(w + 1) * (w + 1) <= w2) w++;
    fillRect(cx - w, cy + dy, 2 * w + 1, 1, c);
  }
}

void drawLine(int x0, int y0, int x1, int y1, u16 c) {
  int dx = x1 > x0 ? x1 - x0 : x0 - x1;
  int dy = y1 > y0 ? y0 - y1 : y1 - y0;   // -|dy|
  int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  for (;;) {
    putPx(x0, y0, c);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

static void toWide(const char *s, WCHAR *out, int max) {
  int n = MultiByteToWideChar(CP_ACP, 0, s, -1, out, max);
  if (n <= 0) out[0] = 0;
}

int textWidth(const char *s, int font) {
  WCHAR w[96];
  toWide(s, w, 96);
  SIZE sz;
  HFONT old = (HFONT)SelectObject(gDC, gFont[font]);
  GetTextExtentPoint32(gDC, w, lstrlen(w), &sz);
  SelectObject(gDC, old);
  return sz.cx;
}

void drawText(const char *s, int x, int y, u16 color, int font, int align) {
  if (!s || !*s) return;
  WCHAR w[96];
  toWide(s, w, 96);
  HFONT old = (HFONT)SelectObject(gDC, gFont[font]);
  SIZE sz;
  GetTextExtentPoint32(gDC, w, lstrlen(w), &sz);
  if (align == AL_CENTER) x -= sz.cx / 2;
  else if (align == AL_RIGHT) x -= sz.cx;
  // GDI vuole COLORREF (BGR 8 bit): ricostruito dal 565
  int r = ((color >> 11) & 31) << 3, g = ((color >> 5) & 63) << 2, b = (color & 31) << 3;
  SetTextColor(gDC, RGB(r, g, b));
  ExtTextOut(gDC, x, y, 0, NULL, w, lstrlen(w), NULL);
  SelectObject(gDC, old);
}

void drawIndexed(const u8 *idx, int w, int h, const u16 *pal, int palCount,
                 int x, int y, int scale4, bool flip, bool silhouette, u16 silColor) {
  if (!idx || scale4 < 1) return;
  for (int r = 0; r < h; r++) {
    int py0 = y + r * scale4 / 4;
    int py1 = y + (r + 1) * scale4 / 4;
    if (py1 <= 0 || py0 >= GH) continue;
    const u8 *row = idx + r * w;
    for (int c = 0; c < w; c++) {
      u8 v = row[flip ? (w - 1 - c) : c];
      if (v == 0xFF) continue;
      u16 col = silhouette ? silColor : ((v < palCount) ? pal[v] : (u16)0);
      int px0 = x + c * scale4 / 4;
      int px1 = x + (c + 1) * scale4 / 4;
      if (px1 - px0 == 1 && py1 - py0 == 1) putPx(px0, py0, col);
      else fillRect(px0, py0, px1 - px0, py1 - py0, col);
    }
  }
}
