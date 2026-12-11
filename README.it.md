# Totò Sapore Revived

*[Read in English](README.md)*

[![Support me on Ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/xsauroxplayer)

![Il primo livello, scalato](docs/screenshot.png)

**Totò Sapore e la magica storia della pizza** (Artematica / Medusa Games, 2003), il platform italiano del giovane
cantastorie nella Napoli del Settecento, su Windows 10 e 11 da una cartella, scalato a qualsiasi risoluzione.

Il gioco vuole essere installato dal CD con l'installer di Artematica, disegna con DirectDraw in una modalità
esclusiva 640x480, riproduce i filmati con MCI dentro la sua finestra, scrive le impostazioni nel registro, cambia
i colori di sistema del desktop e, sul Windows di oggi, va a metà velocità. Questo progetto gli dà una sua
`ddraw.dll` che risolve tutto questo. `Artematica.exe` e i dati del gioco sono quelli originali.

## Giocare

1. Scarica `TotoSapore-Revived.zip` dalla pagina [Releases](../../releases) ed estrailo.
2. Avvia `TotoSapore\Artematica.exe`.

Non serve installare niente né avere il CD. Il gioco va in una finestra senza bordi a schermo intero, scalata sul
monitor; Alt+Invio passa a una finestra e viceversa. Esc, spazio, Invio o un clic saltano i filmati. Tasti:
frecce, X, Z, C (indicati nelle Opzioni del gioco); va anche il joypad. I salvataggi (`SavedGames`) e i record
(`Record.dat`) restano nella cartella del gioco: tienila in un posto dove si può scrivere (non in Programmi).

## Cosa sistema

- **Grafica.** La nuova `ddraw.dll` implementa il DirectDraw 4 usato dal gioco (superfici a 32 bit, color key,
  testo GDI sulle superfici) e mostra l'immagine con Direct3D 11 (GDI di riserva), scalata sul monitor con un filtro
  nitido, a schermo intero o in finestra. La risoluzione del monitor non viene mai cambiata.
- **Velocità.** A ogni frame il gioco aspetta 16 ms con `timeGetTime`, che su Windows 10 e 11 avanza a scatti di
  15,6 ms: il gioco andava a 32 frame al secondo. La DLL chiede scatti di 1 ms per il processo del gioco, che così
  va a 60, come sui PC per cui era fatto.
- **Filmati.** Il gioco li riproduceva con MCI nella sua finestra, cosa che non si concilia con la nuova
  immagine. Li riproduce la DLL (Video for Windows, MS Video 1 compresi i credits a 8 bit), scalati come il gioco.
- **Niente installazione, niente scritto in Windows.** L'archivio dei dati viene espanso direttamente dal CD
  quando si costruisce la cartella; la chiave delle impostazioni (`HKCU\Software\Artematica\TotoSapore`) sta
  nell'ini; il cambio dei colori di sistema pensato per i desktop a 256 colori e un messaggio inviato a tutte le
  finestre vengono scartati.

## Stato

Provato su Windows 11: filmati iniziali, menu, nuova partita (slot, difficoltà, storia, primo livello: camminata,
salti, scorrimento), opzioni con un joypad collegato, credits, uscita, modalità finestra. Non ancora provati:
livelli interi, caricamento di una partita salvata, sessioni lunghe. Le segnalazioni sono benvenute.

## Impostazioni

`TotoSaporeRevived.ini`, accanto al gioco:

| Sezione | Chiave | Valori (predefinito per primo) | Effetto |
| --- | --- | --- | --- |
| `[display]` | `mode` | `fullscreen`, `window` | fullscreen è una finestra senza bordi che copre il monitor |
| `[display]` | `filter` | `sharp`, `smooth`, `nearest` | scalatura: pixel netti e uniformi, bilineare, o semplice ripetizione dei pixel |
| `[display]` | `integer_scale` | `0`, `1` | solo multipli interi (bordi neri) |
| `[display]` | `renderer` | `gpu`, `gdi` | Direct3D 11, o GDI se la scheda video dà problemi |
| `[mouse]` | `capture` | `1`, `0` | a schermo intero tiene il cursore dentro l'immagine mentre il gioco è in primo piano |
| `[debug]` | `log` | `1`, `0`, `2` | `ddraw_log.txt`: 0 niente, 1 avvio e problemi, 2 tutto |
| `[settings]` | `KeyJoyFlag` | scritto dal gioco | tastiera (0) o joypad (1), scelto nelle Opzioni del gioco |

## Compilare

Servono Python 3 (con Pillow per gli strumenti di test), 7-Zip e Visual Studio 2022 con C++. Il disco non è in
questo repository: metti la sua immagine (`.iso`, o uno `.zip` che la contiene) nella cartella del repository,
oppure passala.

```
pwsh -File tools/make_dist.ps1 [-Disc "percorso\cartella del disco, .iso o .zip"]
```

Esegue `build.bat` (la DLL), `tools\build.py` (la cartella del gioco, direttamente dal disco: l'exe viene copiato e
l'archivio dei dati compresso SZDD espanso con `expand.exe` di Windows; l'installer non parte mai), poi scrive
`dist\TotoSapore\` e `dist\TotoSapore-Revived.zip`. `build.bat` seguito da `python tools/build.py` prepara la
cartella di prova `game\`.

| Percorso | Contenuto |
| --- | --- |
| `wrapper\src\` | i sorgenti della `ddraw.dll` (C): `ddraw.c`, `surface.c` DirectDraw; `present.c` finestra e presentazione Direct3D 11 / GDI; `video.c` filmati; `registry.c`; `sound.c`; `input.c`; `dd_main.c` hook e timer |
| `wrapper\TotoSaporeRevived.ini` | le impostazioni predefinite |
| `tools\` | `build.py`, `make_dist.ps1`, `bank.py` (l'archivio dei dati del gioco), `run_test.ps1` con `deskrun.c`, script di esportazione Ghidra e aiuti per il disassemblato |
| `NOTES.md` | come funzionano il gioco e il port, e le scoperte dietro ogni correzione (in inglese) |

## Test

`tools\run_test.ps1` avvia il gioco su un desktop nascosto tutto suo (`tools\deskrun.c`), così sullo schermo non
compare niente e tastiera e mouse veri restano liberi, con tasti e clic programmati, senza audio; salva i frame
mostrati dalla DLL e stampa il log:

```
pwsh -File tools/run_test.ps1 -Seconds 60 -Keys "1:Esc 45:Right+3000" -Clicks "12:560,330 16:160,50 21:115,245"
```

I clic sono nelle coordinate 640x480 del gioco; i nomi dei tasti sono quelli di DirectInput. Variabili d'ambiente
lette dalla `ddraw.dll`:

| Variabile | Effetto |
| --- | --- |
| `TOTO_LOG_LEVEL=n` | livello del log, sostituisce `[debug] log`; 2 aggiunge statistiche ogni 2 s |
| `TOTO_LOG=percorso` | file di log al posto di `ddraw_log.txt` |
| `TOTO_SHOTS=n` | salva il frame mostrato ogni n secondi in `shots\` |
| `TOTO_TEST_INPUT=1` | la finestra non viene mai attivata; tastiera da `TOTO_TEST_KEYS`, clic da `TOTO_TEST_CLICKS` |
| `TOTO_MUTE=1` | niente audio |

## Licenza

Il codice di questo repository è sotto [licenza MIT](LICENSE). Totò Sapore e i suoi dati appartengono ai
rispettivi titolari dei diritti.

## Supporto

Questo progetto è gratuito. Se ti è utile, puoi [offrirmi un caffè su Ko-fi](https://ko-fi.com/xsauroxplayer).
