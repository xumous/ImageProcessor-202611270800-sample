package syntax

import std.math.*
import std.fs.*
import std.collection.*

class Foo {
    var n: Int64 = 0
    init(n: Int64) { this.n = n }
    func add(x: Int64): Int64 { return n + x }
}

main() {
    let sb = StringBuilder()
    sb.append("a")
    sb.append("b")
    println("sb=${sb.toString()}")
    let f = Foo(3)
    println("foo=${f.add(4)}")
    let d = 2.6
    println("int=${Int64(d)} round=${Int64(round(d))}")
    println("pow=${pow(2.0, 3.0)}")
    let arr = Array<UInt8>(4, repeat: 7)
    println("arr=${arr[0]}")
    let a2 = arr.clone()
    a2[0] = 9
    println("clone=${a2[0]} orig=${arr[0]}")
    let s = "1,2,3"
    let parts = s.split(",")
    println("parts=${parts.size} ${parts[0]}")
    let txt = "hello"
    let bytes = txt.toArray()
    println("bytes=${bytes.size}")
    let s2 = String.fromUtf8(bytes)
    println("s2=${s2}")
    File.writeTo("./versions/v19_cangjie/build/syntax.txt", "ok".toArray())
    let back = String.fromUtf8(File.readFrom("./versions/v19_cangjie/build/syntax.txt"))
    println("back=${back}")
    println("sub=${s[0..2]}")
}
