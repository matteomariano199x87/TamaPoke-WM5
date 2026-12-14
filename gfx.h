// Grafica 2D software per Windows Mobile: framebuffer RGB565 240x320
// (DIB section) + testo GDI. Tutto il disegno va nel framebuffer, poi
// gfxPresent() lo copia sullo schermo.
#ifndef TP_GFX_H
#define TP_GFX_H

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include "types.h"

#define GW 240
#define GH 320

enum { FONT_S = 0, FONT_M, FONT_L, FONT_COUNT };
enum { AL_LEFT = 0, AL_CENTER, AL_RIGHT };

extern u16 *gFB;

bool gfxInit(HWND hwnd);
void gfxShutdown();
void gfxPresent(HDC dc, int dstW, int dstH);

inline u16 rgb(int r, int g, int b) {
  return (u16)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | ((b & 0xF8) >> 3));
}
u16 lerp565(u16 a, u16 b, int i, int n);

void putPx(int x, int y, u16 c);
void fillRect(int x, int y, int w, int h, u16 c);
void frameRect(int x, int y, int w, int h, u16 c);
void fillRoundRect(int x, int y, int w, int h, int r, u16 c);
void fillCircle(int cx, int cy, int r, u16 c);
void fillEllipse(int cx, int cy, int rx, int ry, u16 c);
void drawLine(int x0, int y0, int x1, int y1, u16 c);
void clearScreen(u16 c);

// testo ASCII/Latin-1 (convertito con la code page di sistema)
void drawText(const char *s, int x, int y, u16 color, int font, int align);
int  textWidth(const char *s, int font);

// sprite indicizzato (0xFF = trasparente); (x,y) = angolo in alto a sinistra.
// scale4 = ingrandimento in quarti (4 = 1x, 10 = 2,5x, 16 = 4x)
void drawIndexed(const u8 *idx, int w, int h, const u16 *pal, int palCount,
                 int x, int y, int scale4, bool flip, bool silhouette, u16 silColor);

#endif
