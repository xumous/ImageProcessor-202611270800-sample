package net3

import std.net.*

main() {
    let server = TcpServerSocket(bindAt: 18121)
    server.bind()
    println("listening")
    let client = server.accept()
    let buf = Array<UInt8>(8192, repeat: 0)
    let n = client.read(buf)
    println("read=${n}")
    let resp = "HTTP/1.1 200 OK\r\nContent-Length: 5\r\nConnection: close\r\n\r\nhello"
    client.write(resp.toArray())
    client.close()
    server.close()
}
