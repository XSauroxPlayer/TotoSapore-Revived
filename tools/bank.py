"""List or extract an Artematica BANK archive (Artematica.dat after SZDD expansion).

Layout: b"BANK", u32 count, then count entries {u32 index, u16 name_len, name, u32 size, u32 offset};
offsets are relative to the end of the directory.

usage: bank.py list BANK | bank.py extract BANK OUTDIR
"""
import struct
import sys
from pathlib import Path


def read_dir(data: bytes):
    if data[:4] != b"BANK":
        raise SystemExit("not a BANK file")
    (count,) = struct.unpack_from("<I", data, 4)
    pos, entries = 8, []
    for _ in range(count):
        idx, n = struct.unpack_from("<IH", data, pos)
        name = data[pos + 6:pos + 6 + n].decode("cp1252")
        size, off = struct.unpack_from("<II", data, pos + 6 + n)
        entries.append((idx, name, size, off))
        pos += 14 + n
    return pos, entries


def main() -> None:
    cmd, path = sys.argv[1], sys.argv[2]
    data = Path(path).read_bytes()
    base, entries = read_dir(data)
    if cmd == "list":
        for idx, name, size, off in entries:
            print(f"{idx:5} {base + off:10X} {size:10} {name}")
    else:
        out = Path(sys.argv[3])
        for _, name, size, off in entries:
            p = out / name.replace("\\", "/")
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_bytes(data[base + off:base + off + size])


if __name__ == "__main__":
    main()
