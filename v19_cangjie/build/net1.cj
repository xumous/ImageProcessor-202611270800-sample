package net1

import std.net.*

main() {
    let server = TcpServerSocket(bindAt: 18119)
    println("listening")
    let client = server.accept()
    println("client ${client}")
}
