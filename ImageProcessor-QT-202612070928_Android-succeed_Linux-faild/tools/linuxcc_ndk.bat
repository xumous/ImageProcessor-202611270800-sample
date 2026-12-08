@echo off
"C:/Android/android-ndk-r21e/toolchains/llvm/prebuilt/windows-x86_64/bin/clang.exe" --target=x86_64-linux-musl --sysroot=C:/linux-toolchain/x86_64-linux-musl-cross/x86_64-linux-musl -B C:/linux-toolchain/x86_64-linux-musl-cross/x86_64-linux-musl/lib %*
