import gzip
import os
import struct

ROOT = r"c:\Users\Happy\Pictures\watermark\ImageProcessor-202611302156-kuapingtai1"
OUT = os.path.join(ROOT, "deps", "initrd.cpio.gz")


def pad4(data: bytes) -> bytes:
    return data + b"\x00" * ((4 - len(data) % 4) % 4)


def entry(name: str, data: bytes, mode: int, ino: int) -> bytes:
    namez = name.encode() + b"\x00"
    hdr = ("070701" + "".join(
        f"{v:08X}" for v in (
            ino, mode, 0, 0, 1, 0, len(data), 0, 0, 0, 0, len(namez), 0)))
    return hdr.encode() + pad4(namez) + pad4(data)


def main() -> None:
    items = [
        ("dev", b"", 0o040755, 1),
        ("proc", b"", 0o040755, 2),
        ("sys", b"", 0o040755, 3),
        ("tmp", b"", 0o040755, 4),
        ("root", b"", 0o040755, 5),
        ("init", open(os.path.join(ROOT, "deps", "linux_init"), "rb").read(), 0o100755, 6),
        ("XuVisionStudio", open(os.path.join(ROOT, "dist", "linux", "XuVisionStudio"), "rb").read(), 0o100755, 7),
        ("test.jpg", open(os.path.join(ROOT, "deps", "test_small.jpg"), "rb").read(), 0o100644, 8),
    ]
    blob = b"".join(entry(n, d, m, i) for n, d, m, i in items)
    blob += entry("TRAILER!!!", b"", 0, 9)
    with gzip.open(OUT, "wb", compresslevel=6) as f:
        f.write(blob)
    print("initrd", OUT, os.path.getsize(OUT))


if __name__ == "__main__":
    main()
