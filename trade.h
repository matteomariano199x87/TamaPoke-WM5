// Scambio di Pokemon tra due app TamaPoke: messaggi, controlli dei dati e stato dello scambio.
// Il trasporto (Nearby Connections o codice QR) e' in Kotlin: qui si parla solo di byte.
#ifndef TP_TRADE_H
#define TP_TRADE_H
#include "types.h"
#include "pet.h"

enum { TS_IDLE = 0, TS_MENU, TS_NEARBY, TS_QR, TS_PREVIEW, TS_WAIT, TS_ANIM, TS_DONE, TS_ERROR };
enum { TE_NONE = 0, TE_BAD, TE_LOST, TE_CANCEL, TE_NOSERV, TE_NOPERM, TE_OWNQR, TE_TOOMANY, TE_OTHER };

// comandi per Kotlin (tradePoll)
enum { TC_NEARBY_START = 1, TC_NEARBY_SEND, TC_STOP, TC_QR_SHOW, TC_QR_SCAN, TC_QR_CLOSE };
// TC_QR_SHOW: primo byte 1 = dopo bisogna scansionare il codice dell'altro, 0 = fine; poi il messaggio
// eventi da Kotlin (tradeEvent)
enum { TV_CONNECTED = 1, TV_LOST, TV_RECV, TV_QR_SCANNED, TV_QR_SHOWN, TV_FAILED_SERV, TV_FAILED_PERM, TV_QR_CANCELLED, TV_FAILED_OTHER };
// TV_FAILED_*: i dati possono contenere un breve testo ASCII con il dettaglio dell'errore

#define TRADE_ANIM_MS 8200UL

void tradeOpen(const Pet &me);                 // apre il menu dello scambio
void tradeLeave();                             // esce (ferma il trasporto)
void tradeStartNearby(const Pet &me);
void tradeStartQr(const Pet &me);
void tradeQrShow();                            // mostra il mio codice QR
void tradeQrScan();                            // scansiona il codice dell'altro
void tradeConfirm(Pet &me);                    // "Conferma" nell'anteprima
void tradeCancel();                            // "Annulla"
void tradeEvent(int ev, const u8 *data, int n, Pet &me);
bool tradePoll(u8 *out, int *n);               // prossimo comando per Kotlin (out >= 200 byte)
void tradeTick(u32 now);                       // fine animazione

// scatola: l'ultimo Pokemon dato via; si puo' riprendere (scambiandolo con quello attuale)
bool tradeBoxPeek(TradeOffer *o);
bool tradeBoxRestore(Pet &me);

int  tradeState();
int  tradeError();
const char *tradeErrorDetail();                // dettaglio tecnico dell'ultimo errore (puo' essere vuoto)
int  tradeMode();                              // 0 vicino, 1 QR
bool tradeHaveOffer();
bool tradeShownQr();
bool tradeMyConfirmed();
const TradeOffer &tradeMine();                 // il mio Pokemon (prima dello scambio)
const TradeOffer &tradePeer();                 // quello offerto dall'altro (anteprima)
const TradeOffer &tradeGive();                 // il mio Pokemon dato via (dopo lo scambio)
const TradeOffer &tradeGet();                  // quello dell'altro
bool tradeIsNew();                             // specie nuova per il Pokedex
u32  tradeAnimStart();

// controllo dei dati ricevuti (nome sicuro, statistiche nei limiti...). true = valido
bool tradeValidOffer(const TradeOffer &o);

#endif
