package ffi2

import std.posix.*

foreign func GetSystemDirectoryW(buf: CPointer<UInt16>, size: UInt32): UInt32

main() {
    let p = unsafe { malloc(1024) }
    if (p.isNull()) { println("malloc failed"); return }
    unsafe {
        let q = CPointer<UInt16>(p)
        let n = GetSystemDirectoryW(q, 512)
        var s = ""
        var i: Int64 = 0
        while (i < Int64(n)) {
            s += String.fromUtf16(q[i])
            i++
        }
        println("dir=${s}")
        free(p)
    }
}
