package coll1

import std.collection.*

main() {
    let a = ArrayList<Int64>()
    a.add(2)
    println("size=${a.size} v=${a[1]}")
    let m = HashMap<String, Int64>()
    m["x"] = 5
    println("m=${m["x"]}")
    let q = ArrayList<String>()
    q.add("k")
    println("${q.contains("k")}")
}

