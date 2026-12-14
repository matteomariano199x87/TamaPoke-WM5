// Codice QR per lo scambio: generatore (versioni 1-6, correzione errori L) e lettore (quirc).
// Il testo del codice e' "TPK1:" + messaggio in base64 URL-safe senza padding, identico all'app Android.
#ifndef TP_QRCODE_H
#define TP_QRCODE_H
#include "types.h"

#define QR_MAX_SIZE 41                 // lato massimo (versione 6) = 41 moduli

// Codifica data[0..len) in modalita' byte. Scrive size*size moduli in mods (1 = scuro, riga per riga).
// Torna il lato (21..41) o 0 se i dati sono troppo lunghi (max 134 byte).
int qrEncode(const u8 *data, int len, u8 *mods);

// messaggio dello scambio <-> testo "TPK1:...."
int qrMakeText(const u8 *msg, int n, char *out, int maxn);        // torna la lunghezza del testo, 0 se non entra
int qrParseText(const char *text, int len, u8 *out, int maxn);    // torna i byte del messaggio, 0 se non e' un codice TamaPoke

// Cerca un codice TamaPoke in un'immagine in toni di grigio (w*h byte). Torna i byte del messaggio o 0.
int qrDecodeGray(const u8 *gray, int w, int h, u8 *out, int maxn);

#endif
