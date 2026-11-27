package fs1

import std.fs.*
import std.env.*

main() {
    let home = getVariable("USERPROFILE").getOrThrow()
    println("home=${home}")
    let dir = home + "\\XuVisionStudioTest\\logs"
    if (!exists(dir)) { Directory.create(dir, recursive: true) }
    let f = dir + "\\a.txt"
    File.writeTo(f, "hello".toArray())
    println("exists=${exists(f)} len=${File.readFrom(f).size}")
}

