#!/usr/bin/env python3
# 徐某：用 NDK Clang 交叉编译 LibRaw 的 Linux x86_64 静态库
import concurrent.futures as cf
import os
import re
import subprocess
import sys

ROOT = r"c:\Users\Happy\Pictures\watermark\ImageProcessor-202611302156-kuapingtai1"
LIBRAW = os.path.join(ROOT, "XuVisionStudio", "third_party", "libraw", "LibRaw-0.21.2")
BUILD = os.path.join(ROOT, "build_libraw_linux")
OUT = os.path.join(LIBRAW, "buildfiles", "release-linux-x86_64")
CXX = os.path.join(ROOT, "tools", "linuxcxx_ndk_compile.bat")
AR = os.path.join(ROOT, "tools", "linuxar_ndk.bat")


def sources():
    text = open(os.path.join(LIBRAW, "buildfiles", "libraw.pro"), encoding="utf-8", errors="ignore").read()
    text = text.replace("\\\n", " ")
    m = re.search(r"SOURCES\s*\+?=\s*(.*?)(?:\n[A-Z_]+|\Z)", text, re.S)
    raw = m.group(1) if m else ""
    files = []
    for tok in raw.split():
        tok = tok.strip()
        if tok.endswith(".cpp"):
            files.append(os.path.normpath(os.path.join(LIBRAW, "buildfiles", tok)))
    return files


def compile_one(src):
    obj = os.path.join(BUILD, os.path.splitext(os.path.basename(src))[0] + ".o")
    cmd = [CXX, "-c", "-O2", "-fPIC", "-w", "-DLIBRAW_BUILDLIB",
           "-I" + LIBRAW, "-I" + os.path.join(LIBRAW, "buildfiles"), src, "-o", obj]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        print("FAIL", src)
        print(r.stdout[-2000:])
        print(r.stderr[-2000:])
    return r.returncode == 0, obj


if __name__ == "__main__":
    os.makedirs(BUILD, exist_ok=True)
    os.makedirs(OUT, exist_ok=True)
    files = sources()
    print("sources:", len(files))
    objs = []
    ok = True
    with cf.ThreadPoolExecutor(max_workers=8) as ex:
        for good, obj in ex.map(compile_one, files):
            ok = ok and good
            if good:
                objs.append(obj)
    if not ok:
        sys.exit(1)
    lib = os.path.join(OUT, "liblibraw.a")
    if os.path.exists(lib):
        os.remove(lib)
    # 用相对对象名 + 工作目录，避免 Windows 命令行 8191 字符上限
    rel_objs = [os.path.basename(o) for o in objs]
    r = subprocess.run([AR, "rcs", lib] + rel_objs, cwd=BUILD, capture_output=True, text=True)
    print("ar exit", r.returncode, r.stdout[-500:], r.stderr[-500:])
    print("lib", lib, os.path.getsize(lib))
