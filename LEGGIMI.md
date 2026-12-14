# TamaPoke per HTC P3600 (Windows Mobile 5)

Porting del Tamagotchi Pokemon di [socquique/TamaPoke](https://github.com/socquique/TamaPoke)
(nato per una scheda ESP32-S3 con display tondo) sul palmare Windows Mobile 5.
C++ Win32 puro, Visual Studio 2008, schermo 240x320 con pennino.

> **Scambio (QR, fotocamera):** la logica e il codice QR sono provati su PC (andata e ritorno, foto simulate, scambio completo tra due
> giocatori simulati); la parte della fotocamera e della lettura della foto (`qrcam.cpp`) usa API di Windows Mobile e
> **non e' stata provata sul palmare**.
>
> **Stato:** la logica di gioco, il lettore degli sprite e i testi sono stati provati sul PC
> (test automatici, vedi in fondo) e l'interfaccia e' stata disegnata e controllata
> con un'anteprima su PC. **Non e' stato ancora compilato per ARM ne' provato sul palmare**:
> se il compilatore o il telefono danno problemi, mandami l'errore e lo sistemo.

## Cosa c'e' dentro

| File | Cosa fa |
|---|---|
| `pet.cpp/.h` | Tutta la logica del Tamagotchi (statistiche, evoluzioni, uova, rarita', shiny, streak, legame, medaglie, progressione a app chiusa). Derivata dall'originale, senza Arduino. Salvataggio su file con checksum. |
| `dex_wm.h` | Tabella dei 151 Pokemon (generata dall'originale con `tools/gen_dex_wm.py`) |
| `sprites.cpp/.h` | Lettore degli sprite PMD (formato TPK2) e delle miniature del Pokedex |
| `gfx.cpp/.h` | Disegno 2D su framebuffer RGB565 240x320 + testo GDI |
| `strings.cpp/.h` | Testi in italiano e inglese |
| `tp_main.cpp` | Interfaccia, minigiochi, tocco, finestra a schermo intero |
| `trade.cpp/.h` | Logica dello scambio (messaggi, controlli dei dati, scatola). Identica a quella dell'app Android. |
| `qrcode.cpp/.h` | Generatore di codici QR (scritto per questo progetto) + lettura dalla foto con quirc |
| `qrcam.cpp/.h` | Fotocamera (SHCameraCapture) e lettura della foto (API Imaging di Windows Mobile) |
| `quirc/` | Libreria quirc (ISC, vedi `quirc/LICENSE-quirc.txt`) adattata a C++ per Visual Studio 2008 |
| `TamaPokeWM.sln/.vcproj` | Progetto Visual Studio 2008 (Windows Mobile 5.0 Pocket PC, ARMV4I) |
| `tools/prepara_sprite.py` | Prepara la cartella `mons` con gli sprite |
| `test/` | Test su PC e anteprima delle schermate |

## 1. Compilare

1. Apri `TamaPokeWM.sln` con Visual Studio 2008.
2. Scegli **Release** e piattaforma **Windows Mobile 5.0 Pocket PC SDK (ARMV4I)**.
3. Compila: esce `TamaPokeWM.exe`.

Se il progetto non si apre o non compila, crea a mano (e' quello che di solito si fa):
*File > Nuovo > Progetto > Visual C++ > Smart Device > Win32 Smart Device Project*, piattaforma
**Windows Mobile 5.0 Pocket PC SDK**, **Empty project**; aggiungi tutti i `.cpp` e `.h`;
in *Linker > Input > Additional Dependencies* aggiungi `aygshell.lib ole32.lib`; aggiungi anche i `.cpp` della cartella `quirc`; in
*C/C++ > Preprocessor* aggiungi `UNICODE;_UNICODE;_CRT_SECURE_NO_WARNINGS`.

Errori noti con l'SDK di Windows Mobile 5.0:

- `LNK1112: module machine type 'THUMB' conflicts with target machine type 'ARM'`: in
  *Linker > Avanzate > Macchina di destinazione* deve essere **Non impostato** (non ARM). Il progetto
  incluso e' gia' cosi'; se l'hai creato a mano e vedi l'errore, cambia quel campo.
- Errori in `winnt.h` su `ContextRecord`/`PCONTEXT`: mancano le define dell'architettura. In
  *C/C++ > Preprocessore* servono `ARM;_ARM_;ARMV4I;UNDER_CE;WINCE;_WIN32_WCE=$(CEVER)`.

Icona: `tamapoke.ico` (16/32/48 px) e' inclusa dal file `tamapoke.rc`; se la vuoi cambiare basta
sostituire l'ico (o rigenerarla con `python tools/make_icon.py`) e ricompilare. Se il progetto lo
hai gia' aperto: *Progetto > Aggiungi elemento esistente* con `tamapoke.rc`, `tamapoke.ico` e
`resource.h`. Sul palmare l'icona compare nel menu/Esplora file; se vedi ancora quella vecchia,
cancella e ricopia l'exe (la shell mette l'icona in cache).

## 2. Sprite (cartella `mons`)

Gli sprite non sono nel progetto (circa 41 MB). Prendili dal repository originale:

```
git clone https://github.com/socquique/TamaPoke
python tools/prepara_sprite.py TamaPoke/tools/sdcard/mons dist/mons
python tools/prepara_sprite.py TamaPoke/tools/sdcard/mons dist/mons --no-shiny   # solo 21 MB
```

(In alternativa scarica lo ZIP del repository da GitHub e copia la cartella `tools/sdcard/mons`.)
Gli sprite shiny (`psNNN.bin`) sono facoltativi: senza, gli shiny usano lo sprite normale.

## 3. Installare sul palmare

Metti **nella stessa cartella** (meglio sulla scheda SD, per non consumare la flash):

```
\Storage Card\TamaPoke\TamaPokeWM.exe
\Storage Card\TamaPoke\mons\          (p001.bin ... p151.bin, thumbs.bin)
```

Il salvataggio (`tamapoke.sav`) e le impostazioni (`tamapoke.cfg`) vengono scritti nella
stessa cartella. Se manca `mons`, l'app parte lo stesso (pallino colorato al posto dello sprite,
con un avviso).

## Come si gioca

Tutto col pennino. Alla prima partita scegli l'iniziale (Bulbasaur, Charmander o Squirtle);
poi tocca l'uovo 3 volte (o aspetta 3 minuti).

| Pulsante | Cosa fa |
|---|---|
| **Cibo** | Bacche (+25 cibo; la preferita +35 e gioia) o caramella (+gioia, ma ingrassa) |
| **Gioca** | Minigioco: sposta il Pokemon col pennino per prendere le bacche che cadono (3 errori e finisce). Allena la velocita' |
| **Luce** | Dorme / si sveglia (ricarica energia, i bisogni calano molto piu' piano) |
| **Bagno** | Toglie le cacche e riporta la pulizia a 100 |
| **Menu** | Scheda (4 pagine: profilo, combattimento, medaglie, progressi), Pokedex, rinomina, lingua, suono, schermo sempre acceso, esci |

- **Tocca il Pokemon** = coccole. **Tienilo premuto ~2 secondi** = lasciarlo andare.
- Nella pagina *Combattimento* della scheda, **Allena forza** apre il sacco da boxe (10 secondi di colpi).
- Compaiono da soli i pulsanti **EVOLVI!** (livello e statistiche tutte >= 40), **SALUTA** (forma finale
  dopo 3 giorni, benedice l'uovo successivo) e **SCAPPA...** (se lo trascuri a zero per un'ora).
- Il tempo passa anche con l'app chiusa o il palmare spento (fino a 2 settimane), con la stessa
  "pieta'" dell'originale: le barre non scendono sotto 15 e niente fughe in tua assenza.
- Tasti: sinistra/destra cambiano pagina in Scheda e Pokedex; Invio = coccole.

Le regole numeriche (consumo barre, probabilita' di rarita', shiny 1/48, ecc.) sono quelle
del README originale.

## Scambio di Pokemon (codice QR)

**Menu > Scambia Pokemon.** Funziona con un altro palmare TamaPoke **e con l'app Android** (stesso codice,
stesso formato `TPK1:`). Un uovo non si puo' scambiare.

Si fa cosi' (uno dei due inizia, poi ci si inverte):

1. Entrambi aprono *Scambia Pokemon > Codice QR*.
2. **A** tocca *Mostra il mio codice* e lo tiene davanti a **B**; **B** tocca *Scansiona il suo codice*
   e fotografa lo schermo di A.
3. B vede l'anteprima (cosa riceve e cosa da') e tocca *Conferma*: ora mostra il proprio codice.
4. A, finito di mostrare, tocca *Fine*: si apre la fotocamera, fotografa il codice di B, vede l'anteprima e conferma.
5. Quando il proprio codice e' stato mostrato e quello dell'altro scansionato, lo scambio parte con l'animazione.

Note:

- Il Pokemon dato via finisce nella **scatola** (*Riprendi: ...* nel menu dello scambio): si puo' riprendere
  scambiandolo con quello attuale. Pokedex, medaglie e record restano al proprietario.
- Per scansionare si apre la **Fotocamera di Windows Mobile**: inquadra il codice (schermo dell'altro al massimo
  della luminosita', circa 15-25 cm, codice intero e fermo) e scatta. L'app legge la foto da sola e poi la cancella.
  Se il codice non viene trovato compare un avviso: avvicinati o cambia luce e riprova.
- Se il palmare non permette di aprire la fotocamera da un programma, l'app usa **l'ultima foto** nelle cartelle
  immagini (`\My Documents\My Pictures`, scheda SD): scatta la foto col programma Fotocamera, torna in TamaPoke
  e tocca *Scansiona il suo codice*.
- Non c'e' "Vicino (Nearby)": e' una funzione di Android.

Programmi di prova su PC (generatore e lettore del QR, andata e ritorno):

```
g++ -std=c++98 -O2 -iquote . -iquote quirc test/test_qr.cpp qrcode.cpp quirc/quirc.cpp quirc/identify.cpp quirc/decode.cpp quirc/version_db.cpp -o test_qr && ./test_qr roundtrip
```

## Differenze rispetto all'originale

- Interfaccia a pulsanti invece dei gesti di swipe; schermo 240x320 rettangolare.
- Minigioco "prendi le bacche" al posto di quello con la Pokeball.
- Suoni: solo un beep di sistema (si disattiva dal Menu). Niente sintetizzatore.
- Lingue: italiano e inglese (i nomi dei Pokemon sono quelli inglesi, come per l'italiano ufficiale gen 1).
- Niente batteria/RTC dedicati: usa l'orologio di sistema del palmare.
- Le battaglie non ci sono (non sono implementate neanche nell'originale).
- Salvataggio su file `tamapoke.sav` (non e' compatibile con quello dell'ESP32).

## Test su PC (facoltativi)

```
g++ -std=c++98 -Wall -Wextra pet.cpp test/test_pet.cpp -o test_pet && ./test_pet /tmp
g++ -std=c++98 sprites.cpp test/test_sprites.cpp -o test_sprites && ./test_sprites TamaPoke/tools/sdcard/mons
g++ -std=c++98 strings.cpp test/test_strings.cpp -o test_strings && ./test_strings
```
`test/preview.cpp` compila l'interfaccia vera su PC con un Windows "finto" e scrive le schermate
(serve solo per controllare il layout).

## Licenze e crediti

- Codice: MIT, basato su TamaPoke di socquique (vedi `LICENSE-TamaPoke.txt`).
- Sprite: [PMD SpriteCollab](https://github.com/PMDCollab/SpriteCollab), **CC BY-NC**: solo uso personale/non commerciale.
- Pokemon e' un marchio di Nintendo / Game Freak / The Pokemon Company. Progetto amatoriale non ufficiale.

## Sfondo
- Nella schermata principale lo sfondo alterna fasi ferme (20-45 s) e fasi di cammino (10-20 s): il Pokémon va al centro e il paesaggio (colline, alberi, fiori, massi) scorre su tre strati con parallasse.
