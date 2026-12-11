# Totò Sapore Revived

*[Leggi in italiano](README.it.md)*

[![Support me on Ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/xsauroxplayer)

![The first level, scaled](docs/screenshot.png)

**Totò Sapore e la magica storia della pizza** (Artematica / Medusa Games, 2003), the Italian platform game about
the boy minstrel of 1700s Naples, running on Windows 10 and 11 from a folder, scaled to any resolution.

The game expects to be installed from its CD by Artematica's own installer, draws with DirectDraw in an exclusive
640x480 mode, plays its movies with MCI inside its window, writes its settings to the registry, changes the
desktop's system colours and, on today's Windows, runs at half speed. This project gives it its own `ddraw.dll`
that takes care of all of that. `Artematica.exe` and the game data are the original ones.

## Play

1. Download `TotoSapore-Revived.zip` from the [Releases](../../releases) page and unzip it.
2. Run `TotoSapore\Artematica.exe`.

You don't need to install anything or have the CD. The game runs in a borderless full-screen window scaled to your
monitor; Alt+Enter switches to a window and back. Esc, space, Enter or a click skip the movies. Keys: arrows, X, Z,
C (shown in the game's Opzioni); a joypad works too. Saves (`SavedGames`) and high scores (`Record.dat`) stay in
the game folder, so keep it somewhere you can write to (not Program Files).

## What it fixes

- **Display.** The new `ddraw.dll` implements the DirectDraw 4 the game uses (32-bit surfaces, colour keys, GDI
  text on surfaces) and shows the picture with Direct3D 11 (GDI as a fallback), scaled to the monitor with a sharp
  filter, in full screen or a window. The display mode of the monitor is never changed.
- **Speed.** Each frame the game waits 16 ms with `timeGetTime`, which on Windows 10 and 11 advances in 15.6 ms
  steps: the game ran at 32 frames a second. The DLL asks for 1 ms steps for the game's process, and the game runs
  at 60, as on the PCs it was made for.
- **Movies.** The game played them through MCI in its own window, which cannot mix with the new picture. The DLL
  plays them itself (Video for Windows, MS Video 1 including the 8-bit credits), scaled like the game.
- **No installation, nothing written to Windows.** The data archive is expanded straight from the CD when the
  folder is built; the game's settings key (`HKCU\Software\Artematica\TotoSapore`) is kept in the ini; the system
  colour changes meant for 256-colour desktops and a broadcast message to every window are dropped.

## Status

Tested on Windows 11: the intro movies, the menus, a new game (save slot, difficulty, story, first level: walking,
jumping, scrolling), the options with a joypad connected, the credits, quitting, window mode. Not tested yet:
whole levels, loading a saved game, long sessions. Reports are welcome.

## Settings

`TotoSaporeRevived.ini`, next to the game:

| Section | Key | Values (default first) | Effect |
| --- | --- | --- | --- |
| `[display]` | `mode` | `fullscreen`, `window` | fullscreen is a borderless window covering the monitor |
| `[display]` | `filter` | `sharp`, `smooth`, `nearest` | scaling: crisp even pixels, bilinear, or plain pixel repetition |
| `[display]` | `integer_scale` | `0`, `1` | scale by whole numbers only (black borders) |
| `[display]` | `renderer` | `gpu`, `gdi` | Direct3D 11, or GDI if the graphics card gives trouble |
| `[mouse]` | `capture` | `1`, `0` | in full screen, keep the cursor inside the picture while the game is in front |
| `[debug]` | `log` | `1`, `0`, `2` | `ddraw_log.txt`: 0 none, 1 setup and problems, 2 everything |
| `[settings]` | `KeyJoyFlag` | written by the game | keyboard (0) or joypad (1), chosen in the game's Opzioni |

## Building

Needs Python 3 (with Pillow for the test tools), 7-Zip and Visual Studio 2022 with C++. The disc is not in this
repository: put its image (`.iso`, or a `.zip` holding it) in the repository folder, or pass it.

```
pwsh -File tools/make_dist.ps1 [-Disc "path\to\disc folder, .iso or .zip"]
```

It runs `build.bat` (the DLL), `tools\build.py` (the game folder, straight from the disc: the exe is copied and
the SZDD-compressed data archive expanded with Windows' `expand.exe`; the installer never runs), then writes
`dist\TotoSapore\` and `dist\TotoSapore-Revived.zip`. `build.bat` followed by `python tools/build.py` makes the
test folder `game\`.

| Path | Contents |
| --- | --- |
| `wrapper\src\` | the `ddraw.dll` sources (C): `ddraw.c`, `surface.c` DirectDraw; `present.c` the window and Direct3D 11 / GDI presentation; `video.c` movies; `registry.c`; `sound.c`; `input.c`; `dd_main.c` hooks and timer |
| `wrapper\TotoSaporeRevived.ini` | the default settings |
| `tools\` | `build.py`, `make_dist.ps1`, `bank.py` (the game's data archive), `run_test.ps1` with `deskrun.c`, Ghidra export script and disassembly helpers |
| `NOTES.md` | how the game and the port work, and the findings behind each fix |

## Testing

`tools\run_test.ps1` runs the game on a hidden desktop of its own (`tools\deskrun.c`), so nothing appears on the
screen and the real keyboard and mouse are untouched, with scripted keys and clicks, silent; it saves the frames
the DLL shows and prints the log:

```
pwsh -File tools/run_test.ps1 -Seconds 60 -Keys "1:Esc 45:Right+3000" -Clicks "12:560,330 16:160,50 21:115,245"
```

Clicks are in the game's 640x480 coordinates; key names are DirectInput's. Environment variables read by
`ddraw.dll`:

| Variable | Effect |
| --- | --- |
| `TOTO_LOG_LEVEL=n` | log level, overrides `[debug] log`; 2 adds screen update statistics every 2 s |
| `TOTO_LOG=path` | log file instead of `ddraw_log.txt` |
| `TOTO_SHOTS=n` | save the shown frame every n seconds in `shots\` |
| `TOTO_TEST_INPUT=1` | never activate the window; keyboard from `TOTO_TEST_KEYS`, clicks from `TOTO_TEST_CLICKS` |
| `TOTO_MUTE=1` | no sound |

## License

The code in this repository is under the [MIT License](LICENSE). Totò Sapore and its data belong to their rights
holders.

## Support

This project is free. If it is useful to you, you can [buy me a coffee on Ko-fi](https://ko-fi.com/xsauroxplayer).
