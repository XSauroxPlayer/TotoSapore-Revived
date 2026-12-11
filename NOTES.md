# Totò Sapore e la magica storia della pizza: how the game and the port work

Italian children's platform game (Artematica for Medusa Games, 2003; Artematica's "Platform V4.02m" engine).
Port goal: the original game runs on Windows 10/11 from a folder, scaled to any resolution, with nothing installed
and nothing written to Windows or its registry. Route: our own `ddraw.dll` next to the unchanged game exe.

## Material

| Path | Contents |
| --- | --- |
| `*.zip` / `*.iso` | the CD image (`.iso` MD5 943104c1f7be0c2b8dcf58dc92eb3a28, 516,300,800 bytes, volume of 2003-11-27), here inside a zip. **The only source.** |
| `game/` | test game folder (`tools/build.py`) |
| `decomp/` | `Artematica.exe` (= `ARTEMATICA.EEE`) and its Ghidra export `decomp/exe/` (`all.c`, `functions.tsv`, `strings.tsv`) |
| `scratch/` | temporary: the unpacked disc, `bank.bin` (expanded data), `data/` (the archive's files), Ghidra project, test output |
| `wrapper/` | our `ddraw.dll` and `deskrun.exe` (C, CMake, Visual Studio 2022, Win32) |

Ghidra (headless, JAVA_HOME = a JDK 21):
`analyzeHeadless scratch\ghidra_proj toto -import decomp\Artematica.exe -scriptPath tools\ghidra -postScript ExportDecomp.java decomp\exe`.
`tools/fn.py <addr>` prints a function of the export, `tools/disasm.py <addr> [n]` disassembles (capstone),
`tools/bank.py list|extract` reads the data archive, `tools/strings.py`, `tools/peinfo.py`.

## The disc

`AUTORUN.INF` (runs `setup.exe`), `LEGGIMI.TXT`, `Toto.ico`, `Setup.exe` (Artematica's own installer,
"ArtematicaInstall", MD5 71ef10372c085d5e5fdcef80202f9862) with its pictures `Setup.bnk`, `ARTEMATICA.EEE` (the game
exe) and `artematica.dat` (513,359,871 bytes). The installer copies `Artematica.eee` as `Artematica.exe` and
`Artematica.dat` (expanding it), makes shortcuts and an Uninstall entry, writes `HKCU\Software\Artematica\TotoSapore`
and offers `wmpcdcs8.exe` (Windows Media codecs, not on this disc, not needed).

- `artematica.dat` is one SZDD file (`SZDD\x88\xf0\x27\x33`, "compress.exe" LZSS, missing character `t`) of the
  data archive, 788,348,312 bytes expanded. Windows' own `expand.exe` expands it (2 s).
- The archive: `BANK`, u32 count (3975), then entries `{u32 index, u16 name length, name, u32 size, u32 offset}`;
  offsets from the end of the directory; names sorted (the game finds them by binary search with `lstrcmpiA`,
  `FUN_00402c80`). Contents: `Anim\` (2652 24-bit BMPs + `.ofs` offsets), `Dialogs\*.DLG`, `Film\` (4 AVIs),
  `Intro\` (menus: `StartMenu.txt`, `Menu_NN.txt` scripts, screens, `Game.GLF`, `Testi.txt`, `TabRecord.txt`),
  `Levels\<n>\Livello_<k>.LLF/.map/.tls.bmp` (28 levels), `Wav\` (318 sounds), `FileType.txt`.
- Without the archive the engine reads the same names as loose files.

## The game

`Artematica.exe`: 196,608 bytes, PE time stamp 0x3F93ECF6 (2003-10-20), MD5 ea30a025b0d8207b0006a58976677d0d,
image base 0x400000, MSVC. Imports DDRAW `DirectDrawCreate`, DINPUT `DirectInputCreateA`, DSOUND ordinal 1, WINMM
(MCI, `timeGetTime`), ADVAPI32 registry, GDI text. No CD check, no install path: every path is relative to the
current folder.

- **Start** (`FUN_004169f0`): mutex "Platform V4.02m" (a second copy brings the first to the front), DirectX check
  `FUN_0040bf30` (DirectDraw 1/2 objects and a primary surface: our ddraw answers), `ArcadeConfig.txt` (optional
  debug switches: `RETTANGOLO_COLPO`, `SCRITTE_DEBUG`, `FILES_MANCANTI`, `ABILITA_CHEATS`, `LOGO_ANIMATO`),
  `SendMessage(HWND_BROADCAST, WM_FONTCHANGE)` (no font is added), then `FUN_00416130`: opens `Artematica.dat`
  (`FUN_00402a70`), reads `Intro\Game.GLF` (`PGLF`: physics, the screen 640x480, the game name "TotoSapore"),
  creates the window (class and title "Platform V4.02m", popup, 640x480), DirectDraw, DirectInput, the Arial
  fonts (sizes scaled by width/1024) and `Intro\TabRecord.txt`.
- **Display** (`FUN_00415830`, `FUN_0040fa10`): `IDirectDraw4` (QueryInterface 9c59509a-...), `SetCooperativeLevel
  (hwnd, 0x11)`, `SetDisplayMode(640, 480, 32)` (24 if that fails; 8 bits only if `Game.GLF` asks), a primary
  surface with one back buffer, `GetPixelFormat` decides how the 24-bit BMPs are converted (no 16-bit support:
  32-bit 0xFF0000 is format 2). Offscreen surfaces per picture, `BltFast`/`Blt` with colour keys, `GetDC` +
  `TextOutA` on the back buffer for the texts, `Flip(0, 0)` (`FUN_0040e960`). Then `FUN_0041ecc0(1)` takes the
  system palette and changes 20 system colours (`SetSysColors`) for 256-colour desktops.
- **Frame pacing**: after each Flip the game spins until `timeGetTime()` is 16 ms past the time before it
  (0x413b5c and three more loops). With Windows 10/11's default 15.6 ms timer that took 31 ms: 32 fps.
- **Settings**: `HKCU\Software\Artematica\TotoSapore`, DWORD `KeyJoyFlag` (keyboard 0 / joystick 1), read and
  written by `FUN_0041de10` / `FUN_0041dee0` at start and exit. Saves: `SavedGames\<1-10>.sav`; high scores:
  `Record.dat`; both in the game folder.
- **Input**: DirectInput keyboard (`FUN_0040b750`: `c_dfDIKeyboard`, `DISCL_NONEXCLUSIVE | DISCL_FOREGROUND`,
  `GetDeviceState`), the joystick when chosen; the mouse (menus, own cursor `Intro\Cursor`) from the window's
  `WM_MOUSEMOVE`/`WM_LBUTTONDOWN`/`WM_LBUTTONUP` (window procedure at 0x40f3e0, polled once per frame), the cursor
  hidden with `ShowCursor(0)`. Keys (Opzioni screen): arrows, X, Z, C and a fourth action. The game runs only while
  its active flag (0x52fcd5) is set, by `WM_ACTIVATE` (`WM_ACTIVATEAPP` restores the surfaces).
- **Menus**: script files `Intro\StartMenu.txt` and `Menu_NN.txt` (`PlayFilm=`, `Screen=`, `Button=x,y,'name',
  'sound'=label`, `Sound=`, `goto=` ...; `FUN_00411810`). Start: Medusaintro, ARTintro and toto films, title
  screen, main menu (Nuovo gioco: save slot, difficulty, story screens, level 1; Carica gioco; Opzioni; Record;
  Credits film; Esci).
- **Films** (`FUN_0040ca10`): `Film\<name>.avi` from the archive is copied to `tmp.avi` (`FUN_00402d30`), the
  DirectSound object released, then MCI (`FUN_0041eb70`, `FUN_0041e930`): `open ./tmp.avi alias film wait` (the
  answer is the device id), `window film handle <hwnd>`, `put film destination at 0 0 640 480`, `set film time
  format ms`, `realize film normal wait`, `play film from 0 notify`; the game pumps messages until
  `MM_MCINOTIFY(MCI_NOTIFY_SUCCESSFUL, device id)` or Esc (window procedure: `stop film wait`), then `close film
  wait`, deletes `tmp.avi`, makes DirectSound again. The AVIs are MS Video 1 (`CRAM`, in Windows' msvidc32):
  Medusaintro 640x480 16-bit 4 s, ARTINTRO 7 s, toto 16 s (640x480 16-bit, 22 kHz mono PCM), Credits 320x240
  8-bit (palettized) 43 s.

## Windows 11 with the system DirectDraw

Not tried on purpose (it would change the display mode to 640x480 on the user's screen); MCI's AVI window and the
exclusive DirectDraw primary do not mix, and the game would run at 32 fps (timer).

## The port: `ddraw.dll` (`wrapper/src`, from the Le terre dell'oro port)

- `ddraw.c`, `surface.c`: DirectDraw 1/2/4/7 in system memory (DIB sections, so GetDC works). IDirectDraw4 and
  IDirectDrawSurface4 use the version 7 vtables (same methods, 7 adds some at the end). Modes 640x480 at 8 or
  32 bits.
- `present.c`: the 32-bit primary converted on our thread and shown with Direct3D 11 (or GDI), scaled (sharp
  filter by default), borderless full screen or a window (Alt+Enter); user32 queries and mouse messages in the
  game's 640x480 coordinates; the window titled "Totò Sapore ..." with the exe's icon.
- `dd_main.c`: `timeBeginPeriod(1)` (60 fps, as on the original PCs), `SetSysColors`/`SetSystemPaletteUse` ignored,
  broadcast `SendMessageA` dropped, the current folder set to the game folder, crash report in the log.
- `registry.c`: `HKCU\Software\Artematica\*` answered from `[settings]` of `TotoSaporeRevived.ini`
  (`KeyJoyFlag`); nothing reaches the registry.
- `video.c`: the MCI film commands are ours: AVIFile decodes (32/24-bit output, or the 8-bit palettized output for
  Credits), `present.c` shows the frames in the game window (4:3), waveOut plays the sound and is the clock;
  Esc/space/Enter/click skip (those messages do not reach the game); `MM_MCINOTIFY` posted at the end.
- `sound.c`: DirectSound lost-buffer fix (from the Le terre dell'oro port).
- `input.c`: the DirectInput keyboard; tests get scripted keys.
- Log `ddraw_log.txt` next to the game (`[debug] log`, `TOTO_LOG_LEVEL`).

## Tests (in the background)

`tools/run_test.ps1` runs the game on a hidden desktop (`tools/deskrun.c`): nothing on the user's screen, the real
keyboard and mouse untouched. Environment: `TOTO_TEST_INPUT=1` (the window is never activated; posted
`WM_ACTIVATE`; scripted keys `TOTO_TEST_KEYS="1:Esc 45:Right+3000"`, DirectInput names; clicks
`TOTO_TEST_CLICKS="12:560,330"` in game coordinates, move, 300 ms, press, 150 ms, release), `TOTO_MUTE=1` (no
DirectSound, no film sound), `TOTO_SHOTS=n` (the shown frame saved to `game\shots` every n s, films included).
`-WinShots n` captures the real window (PrintWindow), `-Actions "12:syskey * 13"` posts Alt+Enter.
Useful clicks: Nuovo gioco 560,330; slot 1 160,50; difficulty "normale" 115,245; Opzioni 90,255; Credits 380,40;
Esci 50,400. `tools/sheet.py` makes a contact sheet of shots.

Verified this way (2026-12-11): the three intro films (skippable), title, main menu, new game to level 1 with
walking/jumping and scrolling, Opzioni (a connected joypad is found), Credits film (8-bit), Esci (clean exit),
Alt+Enter window mode, the presented window picture, 60 fps, no registry key written.
Not verified by tests: sound (muted), real keyboard/joypad play, saving/loading by the player.
