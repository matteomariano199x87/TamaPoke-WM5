// Fotocamera e lettura del codice QR dalla foto (solo Windows Mobile).
#ifndef TP_QRCAM_H
#define TP_QRCAM_H
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include "types.h"

// Apre l'app Fotocamera di Windows Mobile (SHCameraCapture) e aspetta la foto.
// 0 = foto scattata (path = file), 1 = annullato, 2 = fotocamera non disponibile
int camShoot(HWND owner, WCHAR *path);

// La foto piu' recente nelle cartelle immagini (\My Documents\My Pictures, scheda SD...). false se non ce ne sono.
bool camLatestPhoto(WCHAR *path);

// Legge la foto e cerca un codice TamaPoke. Torna i byte del messaggio, o 0 se non lo trova.
int camScanFile(const WCHAR *path, u8 *out, int maxn);

#endif
