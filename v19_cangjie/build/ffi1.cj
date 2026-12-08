package ffi1

foreign func GetTickCount64(): UInt64

main() {
    let t = unsafe { GetTickCount64() }
    println("tick=${t}")
}
