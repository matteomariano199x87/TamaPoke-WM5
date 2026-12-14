#include "../strings.h"
#include <stdio.h>
#include <string.h>
int main() {
  int bad = 0;
  for (int l = 0; l < LANG_COUNT; l++) {
    gLang = l;
    for (int i = 0; i < STR_COUNT; i++) {
      const char *s = 0;
      // T() non deve mai dare NULL (un elenco troppo corto lascerebbe NULL)
      s = T(i);
      if (!s) { printf("NULL lang %d id %d\n", l, i); bad++; continue; }
      if (!*s) { printf("vuota lang %d id %d\n", l, i); bad++; }
    }
    for (int i = 0; i < 8; i++) if (!*medalName(i) || !*medalDesc(i)) bad++;
  }
  printf("stringhe: %d id x %d lingue, errori %d\n", STR_COUNT, LANG_COUNT, bad);
  return bad ? 1 : 0;
}
