# 徐某：生成 Linux musl 静态交叉编译包装脚本
# 说明：Windows 主机上无法直接运行 musl ELF 版 gcc，因此用 Android NDK 自带的
#       Clang 指定 --target=x86_64-linux-musl + musl sysroot，得到纯静态 ELF。
#       脚本路径全部相对本文件推导，换目录后无需修改（修复旧版硬编码路径问题）。
import os

base = os.path.dirname(os.path.abspath(__file__))  # 当前 tools 目录

musl = r"C:/linux-toolchain/x86_64-linux-musl-cross/x86_64-linux-musl"
gcc = r"C:/linux-toolchain/x86_64-linux-musl-cross/lib/gcc/x86_64-linux-musl/11.2.1"

# Android NDK：优先环境变量，其次常见安装位置
ndk_root = os.environ.get("ANDROID_NDK_ROOT") or os.environ.get("ANDROID_NDK_HOME")
if not ndk_root:
    candidates = [
        r"C:/Users/Happy/AppData/Local/Android/Sdk/ndk/27.0.12077973",
        r"C:/Android/android-ndk-r21e",
    ]
    for candidate in candidates:
        if os.path.isdir(candidate):
            ndk_root = candidate
            break
if not ndk_root:
    raise SystemExit("找不到 Android NDK，请设置 ANDROID_NDK_ROOT")

ndk = ndk_root.replace("\\", "/") + "/toolchains/llvm/prebuilt/windows-x86_64/bin"
clang_base = ndk_root.replace("\\", "/") + "/toolchains/llvm/prebuilt/windows-x86_64/lib/clang"
clang_versions = sorted(os.listdir(clang_base)) if os.path.isdir(clang_base) else ["18"]
clangres = clang_base + "/" + clang_versions[-1]  # 取最新版本的头文件目录

cc = ndk + "/clang.exe"
cxx = ndk + "/clang++.exe"

files = {
    "linuxcc_ndk.bat": f'''@echo off
"{cc}" --target=x86_64-linux-musl --sysroot={musl} -B {musl}/lib %*
''',
    "linuxcxx_ndk_compile.bat": f'''@echo off
"{cxx}" --target=x86_64-linux-musl --sysroot={musl} -nostdinc -nostdinc++ -isystem {clangres}/include -isystem {musl}/include/c++/11.2.1 -isystem {musl}/include/c++/11.2.1/x86_64-linux-musl -isystem {musl}/include -B {musl}/lib %*
''',
    "linuxlink_ndk.bat": f'''@echo off
"{cxx}" --target=x86_64-linux-musl --sysroot={musl} -nostdinc -nostdinc++ -isystem {clangres}/include -isystem {musl}/include/c++/11.2.1 -isystem {musl}/include/c++/11.2.1/x86_64-linux-musl -isystem {musl}/include -nostdlib -B {musl}/lib -L {musl}/lib -L {gcc} {musl}/lib/crt1.o {musl}/lib/crti.o {gcc}/crtbeginT.o %* {gcc}/crtend.o {musl}/lib/crtn.o -static -lgcc -lgcc_eh -lstdc++ -lgcc -lgcc_eh -lm -lc
''',
    "linuxar_ndk.bat": f'''@echo off
"{ndk}/llvm-ar.exe" %*
''',
    "linuxranlib_ndk.bat": f'''@echo off
"{ndk}/llvm-ranlib.exe" %*
''',
    "linuxnm_ndk.bat": f'''@echo off
"{ndk}/llvm-nm.exe" %*
''',
    "linuxstrip_ndk.bat": f'''@echo off
"{ndk}/llvm-strip.exe" %*
''',
}

for name, text in files.items():
    with open(os.path.join(base, name), "w", encoding="ascii", newline="\r\n") as f:
        f.write(text)
    print("wrote", name)
