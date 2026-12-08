@echo off
rem 徐某：Zig 归档工具包装（qmake 会以 ar cqs 形式调用）
"C:\linux-toolchain\zig\zig.exe" ar %*
