package net2

import std.net.*

main() {
    let server = TcpServerSocket(bindAt: 18120)
    println("listening")
    let client = server.accept()
    let buf = Array<UInt8>(4096, repeat: 0)
    let n = client.read(buf)
    println("read=${n}")
    let s = String.fromUtf8(buf[0..n])
    println("data=${s}")
    let resp = "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhello"
    client.write(resp.toArray())
    client.close()
    server.close()
}
