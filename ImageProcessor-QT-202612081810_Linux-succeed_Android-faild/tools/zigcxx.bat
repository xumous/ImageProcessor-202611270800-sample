@echo off
rem 徐某：Windows 主机上用 Zig 交叉编译 Linux x86_64（C++）
"C:\linux-toolchain\zig\zig.exe" c++ -target x86_64-linux-musl %*
