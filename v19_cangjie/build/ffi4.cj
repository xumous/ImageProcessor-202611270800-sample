package ffi4

import std.posix.*

main() {
    let p = LibC.malloc<UInt8>(count: 16)
    unsafe {
        p.write(65)
        let q = p + 1
        q.write(66)
        println("a=${p.read()} b=${q.read()}")
        let i: Int64 = 0
        let r = p + i
        println("r=${r.read()}")
    }
    unsafe { LibC.free(p) }
}

