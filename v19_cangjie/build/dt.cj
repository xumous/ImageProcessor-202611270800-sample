package dt

import std.time.*

main() {
    let n = DateTime.now()
    println("${n.year} ${n.month} ${n.dayOfMonth} ${n.hour} ${n.minute} ${n.second}")
    println("${n.toUnixTimeStamp().toMilliseconds()}")
}
