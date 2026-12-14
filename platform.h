// Interfaccia di piattaforma: la logica di gioco (pet.cpp) usa SOLO queste
// funzioni. Su Windows Mobile sono implementate in tp_main.cpp; sul PC di
// prova (test/test_pet.cpp) con un orologio simulato.
#ifndef TP_PLATFORM_H
#define TP_PLATFORM_H

#include "types.h"

u32  plat_millis();                 // millisecondi (come millis() di Arduino)
int  plat_rand(int n);              // intero casuale in [0, n)
void plat_sfx(int id);              // effetto sonoro (vedi SFX_* in pet.h)

// file nella cartella dell'app (nome semplice ASCII)
bool plat_writeFile(const char *name, const void *buf, int n);
int  plat_readFile(const char *name, void *buf, int maxn);   // -1 se non esiste
bool plat_replaceFile(const char *tmp, const char *dst);     // sostituisce dst con tmp
void plat_deleteFile(const char *name);

#endif
