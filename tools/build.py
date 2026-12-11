"""Builds the playable game folder straight from the original CD (Totò Sapore e la magica storia della pizza,
Artematica 2003): no installer, no mounting, nothing written to Windows.

    python tools/build.py [--disc DISC] [--out game] [--force]

DISC is the CD's contents as a folder (it holds ARTEMATICA.EEE and artematica.dat), its image (.iso) or a .zip
holding the image; default: the first .iso or .zip in the project folder. The folder gets what the installer
(Setup.exe) would copy: ARTEMATICA.EEE as Artematica.exe and artematica.dat expanded (it is one SZDD file,
"compress.exe" format, of the BANK archive the game reads), plus our ddraw.dll (build it first with build.bat) and
TotoSaporeRevived.ini. Temporary files go to scratch/build.
"""
import argparse
import hashlib
import shutil
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TMP = ROOT / 'scratch' / 'build'
SEVEN_ZIP = (shutil.which('7z'), r'C:\Program Files\7-Zip\7z.exe', r'C:\Program Files (x86)\7-Zip\7z.exe')
EXPAND = Path(r'C:\Windows\System32\expand.exe')
DLL = ROOT / 'wrapper' / 'build' / 'ddraw' / 'Release' / 'ddraw.dll'
INI = ROOT / 'wrapper' / 'TotoSaporeRevived.ini'
PE_STAMP = 0x3F93ECF6           # ARTEMATICA.EEE of this disc (2003-10-20), the build the notes describe
BANK_SIZE = 788348312           # Artematica.dat expanded
KEEP = ('TotoSaporeRevived.ini', 'SavedGames', 'Record.dat')   # the player's files, kept by --force


def seven_zip():
    seven = next((p for p in SEVEN_ZIP if p and Path(p).exists()), None)
    if not seven:
        sys.exit('7-Zip is needed to read the disc image')
    return seven


def find_ci(folder, name):
    """folder/name without regard to case."""
    for p in folder.iterdir():
        if p.name.lower() == name.lower():
            return p
    return None


def disc_folder(disc):
    """The disc's files as a folder: disc itself, or extracted from its image (in a zip or not)."""
    if disc.is_dir():
        return disc
    out = TMP / 'disc'
    shutil.rmtree(out, ignore_errors=True)
    if disc.suffix.lower() == '.zip':
        zdir = TMP / 'zip'
        shutil.rmtree(zdir, ignore_errors=True)
        subprocess.run([seven_zip(), 'x', '-y', f'-o{zdir}', str(disc), '*.iso', '-r'], check=True,
                       stdout=subprocess.DEVNULL)
        isos = sorted(zdir.rglob('*.iso'))
        if not isos:
            sys.exit(f'no .iso inside {disc}')
        disc = isos[0]
    subprocess.run([seven_zip(), 'x', '-y', f'-o{out}', str(disc)], check=True, stdout=subprocess.DEVNULL)
    return out


def pe_stamp(path):
    d = path.read_bytes()[:0x400]
    pe = struct.unpack_from('<I', d, 0x3C)[0]
    return struct.unpack_from('<I', d, pe + 8)[0]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--disc', type=Path)
    ap.add_argument('--out', type=Path, default=ROOT / 'game')
    ap.add_argument('--force', action='store_true', help='rebuild an existing folder (keeps settings and saves)')
    a = ap.parse_args()

    disc = a.disc
    if not disc:
        disc = next((p for ext in ('*.iso', '*.zip') for p in sorted(ROOT.glob(ext))), None)
        if not disc:
            sys.exit('give --disc (the CD folder, its .iso or a .zip holding it)')
    if not DLL.exists():
        sys.exit(f'{DLL} is missing: run build.bat first')
    out = a.out.resolve()
    if out.exists() and any(out.iterdir()) and not a.force:
        sys.exit(f'{out} exists: use --force to rebuild it')
    TMP.mkdir(parents=True, exist_ok=True)

    print(f'disc: {disc}')
    src = disc_folder(disc.resolve())
    exe, dat = find_ci(src, 'ARTEMATICA.EEE'), find_ci(src, 'artematica.dat')
    if not exe or not dat:
        sys.exit(f'{src} is not the Toto Sapore CD (ARTEMATICA.EEE and artematica.dat missing)')
    stamp = pe_stamp(exe)
    if stamp != PE_STAMP:
        print(f'warning: ARTEMATICA.EEE has PE time stamp 0x{stamp:08X}, not 0x{PE_STAMP:08X}: another build')
    if dat.read_bytes()[:8] != b'SZDD\x88\xf0\x27\x33':
        sys.exit(f'{dat} is not an SZDD file')

    keep = TMP / 'keep'
    shutil.rmtree(keep, ignore_errors=True)
    keep.mkdir()
    if out.exists():
        for name in KEEP:
            p = out / name
            if p.exists():
                (shutil.copytree if p.is_dir() else shutil.copy2)(p, keep / name)
        shutil.rmtree(out)
    out.mkdir(parents=True)

    shutil.copy2(exe, out / 'Artematica.exe')
    print('expanding artematica.dat ...')
    tmp = out / 'expand.tmp'       # expand.exe names its output after the source's case: renamed after
    subprocess.run([str(EXPAND), str(dat), str(tmp)], check=True, stdout=subprocess.DEVNULL)
    bank = tmp.rename(out / 'Artematica.dat')
    with open(bank, 'rb') as f:
        magic = f.read(4)
    if magic != b'BANK' or bank.stat().st_size != BANK_SIZE:
        sys.exit(f'{bank}: expanding failed ({magic!r}, {bank.stat().st_size} bytes)')
    shutil.copy2(DLL, out / 'ddraw.dll')
    shutil.copy2(INI, out / INI.name)
    for p in keep.iterdir():
        dst = out / p.name
        if dst.exists() and dst.is_file():
            dst.unlink()
        (shutil.copytree if p.is_dir() else shutil.copy2)(p, dst)

    h = hashlib.md5()
    with open(out / 'Artematica.exe', 'rb') as f:
        h.update(f.read())
    print(f'{out}: Artematica.exe (MD5 {h.hexdigest()}), Artematica.dat ({BANK_SIZE} bytes), ddraw.dll, {INI.name}')


if __name__ == '__main__':
    main()
