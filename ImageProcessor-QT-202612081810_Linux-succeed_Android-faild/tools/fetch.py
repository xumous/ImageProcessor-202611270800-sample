#!/usr/bin/env python3
# 简单下载器：带浏览器 UA，支持断点续传，用于获取 Qt/LibRaw/NDK 等构建依赖
# 作者：徐某
import os
import re
import sys
import time
import urllib.request

UA = "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 Chrome/120 Safari/537.36"


def list_dir(url: str) -> None:
    req = urllib.request.Request(url, headers={"User-Agent": UA})
    html = urllib.request.urlopen(req, timeout=60).read().decode("utf-8", "ignore")
    for href in re.findall(r'href="([^"]+)"', html):
        print(href)


def download(url: str, dst: str) -> None:
    os.makedirs(os.path.dirname(os.path.abspath(dst)), exist_ok=True)
    pos = os.path.getsize(dst) if os.path.exists(dst) else 0
    headers = {"User-Agent": UA}
    if pos:
        headers["Range"] = f"bytes={pos}-"
    req = urllib.request.Request(url, headers=headers)
    with urllib.request.urlopen(req, timeout=120) as r:
        total = int(r.headers.get("Content-Length", "0")) + (pos if r.status == 206 else 0)
        mode = "ab" if r.status == 206 else "wb"
        if mode == "wb":
            pos = 0
        done = pos
        t0 = time.time()
        with open(dst, mode) as f:
            while True:
                chunk = r.read(1 << 20)
                if not chunk:
                    break
                f.write(chunk)
                done += len(chunk)
                if total:
                    pct = done * 100.0 / total
                    speed = done / max(0.001, time.time() - t0) / 1048576.0
                    sys.stdout.write(
                        f"\r{pct:5.1f}%  {done / 1048576.0:8.1f}/{total / 1048576.0:8.1f} MiB  {speed:6.2f} MiB/s")
                    sys.stdout.flush()
    sys.stdout.write("\n")


if __name__ == "__main__":
    if len(sys.argv) >= 2 and sys.argv[1] == "--list":
        list_dir(sys.argv[2])
    elif len(sys.argv) >= 3:
        download(sys.argv[1], sys.argv[2])
    else:
        print("usage: fetch.py <url> <dst> | --list <url>")
