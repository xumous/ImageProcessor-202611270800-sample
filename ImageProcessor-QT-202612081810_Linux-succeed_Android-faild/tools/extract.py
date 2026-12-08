#!/usr/bin/env python3
# 通用解压脚本：支持 .zip / .tar.xz / .tar.bz2 / .tar.gz
# 作者：徐某
# 说明：Linux 交叉工具链里含有指向 /lib 的绝对符号链接，Windows 无法创建；
#       这里手动解压普通文件与目录，符号链接跳过（编译静态程序不需要），
#       硬链接复制为目标文件内容，避免权限/路径问题。
import os
import shutil
import sys
import tarfile
import zipfile


def safe_join(root: str, name: str) -> str:
    path = os.path.abspath(os.path.join(root, name))
    if not path.startswith(os.path.abspath(root)):
        raise RuntimeError("unsafe path: " + name)
    return path


def extract_tar(src: str, dst: str) -> None:
    with tarfile.open(src, "r:*") as t:
        for m in t:
            out = safe_join(dst, m.name)
            if m.isdir():
                os.makedirs(out, exist_ok=True)
            elif m.isfile():
                os.makedirs(os.path.dirname(out), exist_ok=True)
                f = t.extractfile(m)
                if f is not None:
                    with open(out, "wb") as w:
                        shutil.copyfileobj(f, w)
                try:
                    os.chmod(out, m.mode & 0o777)
                except OSError:
                    pass
            elif m.islnk():
                target = safe_join(dst, m.linkname)
                if os.path.exists(target):
                    os.makedirs(os.path.dirname(out), exist_ok=True)
                    shutil.copy2(target, out)
            # 符号链接（包括指向 /lib 的绝对链接）在 Windows 下跳过


def extract(src: str, dst: str) -> None:
    os.makedirs(dst, exist_ok=True)
    if src.lower().endswith(".zip"):
        with zipfile.ZipFile(src) as z:
            z.extractall(dst)
    else:
        extract_tar(src, dst)


if __name__ == "__main__":
    extract(sys.argv[1], sys.argv[2])
    print("OK", sys.argv[1], "->", sys.argv[2])
