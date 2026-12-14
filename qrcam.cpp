// Fotocamera + decodifica della foto. Windows Mobile 5, C++03.
// - SHCameraCapture e' caricata a runtime da aygshell.dll: se il palmare non ce l'ha il programma parte lo stesso.
// - La foto (JPEG) viene letta con l'API Imaging di Windows Mobile (imaging.h) e ridotta in toni di grigio.
#include <windows.h>
#include <initguid.h>
#include <imaging.h>
#include <string.h>
#include <stdlib.h>
#include "qrcam.h"
#include "qrcode.h"

// struttura di SHCameraCapture (SHCAMERACAPTURE): la ridefinisco per non dipendere dall'header dell'SDK
struct TpCamCap {
  DWORD cbSize;
  HWND hwndOwner;
  WCHAR szFile[MAX_PATH];
  LPCWSTR pszInitialDir;
  LPCWSTR pszDefaultFileName;
  LPCWSTR pszTitle;
  int StillQuality;          // 0 = predefinita
  int VideoTypes;
  DWORD nResolutionWidth;    // 0 = predefinita
  DWORD nResolutionHeight;
  DWORD nVideoTimeLimit;
  int Mode;                  // 0 = foto
};
typedef HRESULT (WINAPI *PFN_CAMCAP)(TpCamCap *);

int camShoot(HWND owner, WCHAR *path) {
  path[0] = 0;
  HMODULE h = LoadLibrary(L"aygshell.dll");
  if (!h) return 2;
  PFN_CAMCAP pf = (PFN_CAMCAP)GetProcAddress(h, L"SHCameraCapture");
  if (!pf) { FreeLibrary(h); return 2; }
  TpCamCap c;
  memset(&c, 0, sizeof(c));
  c.cbSize = sizeof(c);
  c.hwndOwner = owner;
  c.pszTitle = L"TamaPoke";
  HRESULT hr = pf(&c);
  FreeLibrary(h);
  if (hr == S_OK && c.szFile[0]) { wcsncpy(path, c.szFile, MAX_PATH - 1); path[MAX_PATH - 1] = 0; return 0; }
  if (hr == (HRESULT)0x800704C7L) return 1;          // ERROR_CANCELLED: ha chiuso la fotocamera
  return 2;
}

bool camLatestPhoto(WCHAR *path) {
  static const WCHAR *const DIRS[] = {
    L"\\My Documents\\My Pictures", L"\\Storage Card\\My Documents\\My Pictures",
    L"\\Storage Card\\DCIM", L"\\My Documents", L"\\Storage Card"
  };
  FILETIME best;
  best.dwLowDateTime = 0; best.dwHighDateTime = 0;
  bool found = false;
  for (int d = 0; d < 5; d++) {
    WCHAR pat[MAX_PATH];
    wsprintf(pat, L"%s\\*.jpg", DIRS[d]);
    WIN32_FIND_DATA fd;
    HANDLE h = FindFirstFile(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) continue;
    do {
      if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
      if (!found || CompareFileTime(&fd.ftLastWriteTime, &best) > 0) {
        best = fd.ftLastWriteTime;
        wsprintf(path, L"%s\\%s", DIRS[d], fd.cFileName);
        found = true;
      }
    } while (FindNextFile(h, &fd));
    FindClose(h);
  }
  return found;
}

// disegna la foto in una bitmap 24 bit al massimo di maxSide pixel sul lato lungo e la converte in grigio
static bool grabGray(IImage *img, int iw, int ih, int maxSide, u8 **gray, int *gw, int *gh) {
  int w = iw, h = ih;
  if (w > maxSide || h > maxSide) {
    if (w >= h) { h = h * maxSide / w; w = maxSide; } else { w = w * maxSide / h; h = maxSide; }
  }
  if (w < 32 || h < 32) return false;
  BITMAPINFO bi;
  memset(&bi, 0, sizeof(bi));
  bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bi.bmiHeader.biWidth = w;
  bi.bmiHeader.biHeight = -h;                       // dall'alto in basso
  bi.bmiHeader.biPlanes = 1;
  bi.bmiHeader.biBitCount = 24;
  bi.bmiHeader.biCompression = BI_RGB;
  HDC sdc = GetDC(NULL);
  HDC mdc = CreateCompatibleDC(sdc);
  void *bits = NULL;
  HBITMAP bmp = CreateDIBSection(mdc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
  bool ok = false;
  if (bmp && bits) {
    HGDIOBJ old = SelectObject(mdc, bmp);
    int stride = (w * 3 + 3) & ~3;
    memset(bits, 255, (size_t)stride * h);
    RECT rc;
    rc.left = 0; rc.top = 0; rc.right = w; rc.bottom = h;
    if (SUCCEEDED(img->Draw(mdc, &rc, NULL))) {
      u8 *g = (u8 *)malloc((size_t)w * h);
      if (g) {
        for (int y = 0; y < h; y++) {
          const u8 *s = (const u8 *)bits + (size_t)y * stride;
          u8 *d = g + (size_t)y * w;
          for (int x = 0; x < w; x++, s += 3) d[x] = (u8)((s[2] * 77 + s[1] * 151 + s[0] * 28) >> 8);   // BGR
        }
        *gray = g; *gw = w; *gh = h; ok = true;
      }
    }
    SelectObject(mdc, old);
  }
  if (bmp) DeleteObject(bmp);
  DeleteDC(mdc);
  ReleaseDC(NULL, sdc);
  return ok;
}

int camScanFile(const WCHAR *path, u8 *out, int maxn) {
  bool com = SUCCEEDED(CoInitializeEx(NULL, COINIT_MULTITHREADED));
  int res = 0;
  IImagingFactory *fac = NULL;
  if (SUCCEEDED(CoCreateInstance(CLSID_ImagingFactory, NULL, CLSCTX_INPROC_SERVER, IID_IImagingFactory, (void **)&fac)) && fac) {
    IImage *img = NULL;
    if (SUCCEEDED(fac->CreateImageFromFile(path, &img)) && img) {
      ImageInfo info;
      memset(&info, 0, sizeof(info));
      if (SUCCEEDED(img->GetImageInfo(&info))) {
        int iw = (int)info.Width, ih = (int)info.Height;
        static const int SIDES[2] = { 800, 1600 };          // prima piccola (veloce), poi grande (piu' dettagli)
        int prevW = 0;
        for (int p = 0; p < 2 && !res; p++) {
          u8 *g = NULL; int gw = 0, gh = 0;
          if (!grabGray(img, iw, ih, SIDES[p], &g, &gw, &gh)) continue;
          if (gw == prevW) { free(g); break; }               // la foto e' gia' piu' piccola: stesso tentativo
          prevW = gw;
          res = qrDecodeGray(g, gw, gh, out, maxn);
          free(g);
        }
      }
      img->Release();
    }
    fac->Release();
  }
  if (com) CoUninitialize();
  return res;
}
