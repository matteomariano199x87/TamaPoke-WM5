// Header Windows CE minimale e FINTO: serve solo a controllare la sintassi su Linux.
#ifndef WINSTUB_H
#define WINSTUB_H
#include <wchar.h>
#include <stdio.h>
#include <stdarg.h>
#define __int64 long long
#define _vsnprintf vsnprintf
#define _snprintf snprintf
#define WINAPI
#define CALLBACK
typedef wchar_t WCHAR; typedef WCHAR *LPTSTR; typedef const WCHAR *LPCWSTR; typedef WCHAR TCHAR;
typedef unsigned long DWORD; typedef int BOOL; typedef unsigned int UINT; typedef unsigned short WORD;
typedef long LONG; typedef long LRESULT; typedef unsigned long WPARAM; typedef long LPARAM;
typedef void *HANDLE; typedef void *HWND; typedef void *HDC; typedef void *HBITMAP; typedef void *HFONT;
typedef void *HINSTANCE; typedef void *HGDIOBJ; typedef void *HBRUSH; typedef void *HCURSOR; typedef void *LPVOID; typedef const void *LPCVOID;
typedef unsigned char BYTE; typedef unsigned long COLORREF;
#define TRUE 1
#define FALSE 0
#define NULL 0
#define MAX_PATH 260
#define INVALID_HANDLE_VALUE ((HANDLE)-1)
#define GENERIC_WRITE 1
#define GENERIC_READ 2
#define FILE_SHARE_READ 1
#define CREATE_ALWAYS 2
#define OPEN_EXISTING 3
#define FILE_ATTRIBUTE_NORMAL 0x80
#define LOWORD(x) ((WORD)((x) & 0xffff))
#define HIWORD(x) ((WORD)(((x) >> 16) & 0xffff))
#define RGB(r,g,b) ((COLORREF)((r)|((g)<<8)|((b)<<16)))
#define BI_BITFIELDS 3
#define DIB_RGB_COLORS 0
#define SRCCOPY 0xCC0020
#define TRANSPARENT 1
#define FW_NORMAL 400
#define FW_BOLD 700
#define DEFAULT_CHARSET 1
#define DEFAULT_QUALITY 0
#define CP_ACP 0
#define WS_VISIBLE 0x10000000
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define MB_OK 0
#define MB_ICONASTERISK 0x40
#define WA_INACTIVE 0
#define VK_LEFT 0x25
#define VK_RIGHT 0x27
#define VK_RETURN 0x0D
#define WM_CREATE 1
#define WM_DESTROY 2
#define WM_SIZE 5
#define WM_ACTIVATE 6
#define WM_PAINT 15
#define WM_CLOSE 16
#define WM_ERASEBKGND 20
#define WM_KEYDOWN 0x100
#define WM_TIMER 0x113
#define WM_MOUSEMOVE 0x200
#define WM_LBUTTONDOWN 0x201
#define WM_LBUTTONUP 0x202
#define TEXT(x) L##x
#define SHFS_SHOWTASKBAR 1
#define SHFS_HIDETASKBAR 2
#define SHFS_SHOWSIPBUTTON 4
#define SHFS_HIDESIPBUTTON 8
#define SHFS_SHOWSTARTICON 16
#define SHFS_HIDESTARTICON 32
struct BITMAPINFOHEADER { DWORD biSize; LONG biWidth, biHeight; WORD biPlanes, biBitCount; DWORD biCompression, biSizeImage; LONG biXPelsPerMeter, biYPelsPerMeter; DWORD biClrUsed, biClrImportant; };
struct RGBQUAD { BYTE b, g, r, x; };
struct BITMAPINFO { BITMAPINFOHEADER bmiHeader; RGBQUAD bmiColors[1]; };
struct LOGFONT { LONG lfHeight, lfWidth, lfEscapement, lfOrientation, lfWeight; BYTE lfItalic, lfUnderline, lfStrikeOut, lfCharSet, lfOutPrecision, lfClipPrecision, lfQuality, lfPitchAndFamily; WCHAR lfFaceName[32]; };
struct SIZE { LONG cx, cy; };
struct SYSTEMTIME { WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds; };
struct FILETIME { DWORD dwLowDateTime, dwHighDateTime; };
struct RECT { LONG left, top, right, bottom; };
struct POINT { LONG x, y; };
struct MSG { HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; DWORD time; POINT pt; };
struct PAINTSTRUCT { HDC hdc; BOOL fErase; RECT rcPaint; BOOL fRestore, fIncUpdate; BYTE rgb[32]; };
typedef LRESULT (CALLBACK *WNDPROC)(HWND, UINT, WPARAM, LPARAM);
struct WNDCLASS { UINT style; WNDPROC lpfnWndProc; int cbClsExtra, cbWndExtra; HINSTANCE hInstance; void *hIcon; HCURSOR hCursor; HBRUSH hbrBackground; LPCWSTR lpszMenuName, lpszClassName; };
HDC GetDC(HWND); int ReleaseDC(HWND, HDC); HDC CreateCompatibleDC(HDC); BOOL DeleteDC(HDC);
HBITMAP CreateDIBSection(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD);
HGDIOBJ SelectObject(HDC, HGDIOBJ); BOOL DeleteObject(HGDIOBJ);
HFONT CreateFontIndirect(const LOGFONT *); int SetBkMode(HDC, int); COLORREF SetTextColor(HDC, COLORREF);
BOOL BitBlt(HDC, int, int, int, int, HDC, int, int, DWORD);
BOOL StretchBlt(HDC, int, int, int, int, HDC, int, int, int, int, DWORD);
BOOL GetTextExtentPoint32(HDC, const WCHAR *, int, SIZE *);
BOOL ExtTextOut(HDC, int, int, UINT, const RECT *, const WCHAR *, UINT, const int *);
int MultiByteToWideChar(UINT, DWORD, const char *, int, WCHAR *, int);
int lstrlen(const WCHAR *); int wsprintf(WCHAR *, const WCHAR *, ...);
HANDLE CreateFile(const WCHAR *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
BOOL WriteFile(HANDLE, const void *, DWORD, DWORD *, void *); BOOL ReadFile(HANDLE, void *, DWORD, DWORD *, void *);
BOOL FlushFileBuffers(HANDLE); BOOL CloseHandle(HANDLE); DWORD GetFileSize(HANDLE, DWORD *);
BOOL DeleteFile(const WCHAR *); BOOL MoveFile(const WCHAR *, const WCHAR *);
DWORD GetTickCount(); void GetLocalTime(SYSTEMTIME *); BOOL SystemTimeToFileTime(const SYSTEMTIME *, FILETIME *);
BOOL MessageBeep(UINT); void SystemIdleTimerReset();
DWORD GetModuleFileName(HINSTANCE, WCHAR *, DWORD);
HWND FindWindow(const WCHAR *, const WCHAR *); BOOL SetForegroundWindow(HWND);
WORD RegisterClass(const WNDCLASS *);
HWND CreateWindowEx(DWORD, const WCHAR *, const WCHAR *, DWORD, int, int, int, int, HWND, void *, HINSTANCE, void *);
int GetSystemMetrics(int); BOOL MoveWindow(HWND, int, int, int, int, BOOL);
UINT SetTimer(HWND, UINT, UINT, void *); BOOL KillTimer(HWND, UINT);
BOOL DestroyWindow(HWND); void PostQuitMessage(int); LRESULT DefWindowProc(HWND, UINT, WPARAM, LPARAM);
HDC BeginPaint(HWND, PAINTSTRUCT *); BOOL EndPaint(HWND, const PAINTSTRUCT *);
BOOL GetMessage(MSG *, HWND, UINT, UINT); BOOL TranslateMessage(const MSG *); LRESULT DispatchMessage(const MSG *);
int MessageBox(HWND, const WCHAR *, const WCHAR *, UINT);
BOOL SHFullScreen(HWND, DWORD);
BOOL GetWindowRect(HWND, RECT *);
HWND GetForegroundWindow();
#define WM_SETTINGCHANGE 0x1A
typedef void *HICON;
#define MAKEINTRESOURCE(i) ((const WCHAR *)(unsigned long)(unsigned short)(i))
HICON LoadIcon(HINSTANCE, const WCHAR *);
#endif
