import os

base = r"c:\Users\Happy\Pictures\watermark\ImageProcessor-202611302156-kuapingtai1\tools"
musl = r"C:/linux-toolchain/x86_64-linux-musl-cross/x86_64-linux-musl"
gcc = r"C:/linux-toolchain/x86_64-linux-musl-cross/lib/gcc/x86_64-linux-musl/11.2.1"
ndk = r"C:/Android/android-ndk-r21e/toolchains/llvm/prebuilt/windows-x86_64/bin"
clangres = r"C:/Android/android-ndk-r21e/toolchains/llvm/prebuilt/windows-x86_64/lib64/clang/9.0.9"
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
