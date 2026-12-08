@echo off
"C:/Users/Happy/AppData/Local/Android/Sdk/ndk/27.0.12077973/toolchains/llvm/prebuilt/windows-x86_64/bin/clang.exe" --target=x86_64-linux-musl --sysroot=C:/linux-toolchain/x86_64-linux-musl-cross/x86_64-linux-musl -B C:/linux-toolchain/x86_64-linux-musl-cross/x86_64-linux-musl/lib %*
