package ffi3

import std.posix.*

foreign func GdiplusStartup(token: CPointer<UInt64>, input: CPointer<UInt8>, output: CPointer<UInt8>): Int32
foreign func GdiplusShutdown(token: UInt64): Unit
foreign func GdipCreateBitmapFromFile(name: CPointer<UInt16>, bmp: CPointer<CPointer<UInt8>>): Int32
foreign func GdipGetImageWidth(img: CPointer<UInt8>, w: CPointer<UInt32>): Int32
foreign func GdipGetImageHeight(img: CPointer<UInt8>, h: CPointer<UInt32>): Int32
foreign func GdipCreateBitmapFromScan0(w: Int32, h: Int32, stride: Int32, fmt: Int32, scan0: CPointer<UInt8>, bmp: CPointer<CPointer<UInt8>>): Int32
foreign func GdipGetImageGraphicsContext(img: CPointer<UInt8>, g: CPointer<CPointer<UInt8>>): Int32
foreign func GdipSetInterpolationMode(g: CPointer<UInt8>, mode: Int32): Int32
foreign func GdipSetPixelOffsetMode(g: CPointer<UInt8>, mode: Int32): Int32
foreign func GdipSetCompositingMode(g: CPointer<UInt8>, mode: Int32): Int32
foreign func GdipDrawImageRectI(g: CPointer<UInt8>, img: CPointer<UInt8>, x: Int32, y: Int32, w: Int32, h: Int32): Int32
foreign func GdipDeleteGraphics(g: CPointer<UInt8>): Int32
foreign func GdipDisposeImage(img: CPointer<UInt8>): Int32
foreign func GdipSaveImageToFile(img: CPointer<UInt8>, name: CPointer<UInt16>, clsid: CPointer<UInt8>, params: CPointer<UInt8>): Int32
foreign func MultiByteToWideChar(cp: UInt32, flags: UInt32, src: CPointer<UInt8>, slen: Int32, dst: CPointer<UInt16>, dlen: Int32): Int32

func zero(p: CPointer<UInt8>, n: Int64) {
    for (i in 0..n) { unsafe { (p + i).write(0) } }
}
func toWide(s: String): CPointer<UInt16> {
    let bytes = s.toArray()
    let src = LibC.malloc<UInt8>(count: bytes.size)
    for (i in 0..bytes.size) { unsafe { (src + i).write(bytes[i]) } }
    let need = unsafe { MultiByteToWideChar(65001, 0, src, Int32(bytes.size), CPointer<UInt16>(), 0) }
    let dst = LibC.malloc<UInt16>(count: Int64(need) + 1)
    unsafe { MultiByteToWideChar(65001, 0, src, Int32(bytes.size), dst, need + 1) }
    unsafe { (dst + Int64(need)).write(0) }
    unsafe { LibC.free(src) }
    return dst
}
func clsidPng(): CPointer<UInt8> {
    let p = LibC.malloc<UInt8>(count: 16)
    zero(p, 16)
    unsafe {
        CPointer<UInt32>(p).write(0x557CF406)
        CPointer<UInt16>(p + 4).write(0x1A04)
        CPointer<UInt16>(p + 6).write(0x11D3)
        for (i in 0..8) { (p + 8 + i).write(UInt8([0x9A, 0x73, 0x00, 0x00, 0xF8, 0x1E, 0xF3, 0x2E][i])) }
    }
    return p
}

main() {
    let token = LibC.malloc<UInt64>(count: 1)
    let input = LibC.malloc<UInt8>(count: 32)
    zero(input, 32)
    unsafe { CPointer<UInt32>(input).write(1) }
    let st = unsafe { GdiplusStartup(token, input, CPointer<UInt8>()) }
    println("startup=${st}")
    let widePath = toWide("versions\\v03_c_win32\\sample.jpg")
    let holder = LibC.malloc<CPointer<UInt8>>(count: 1)
    let load = unsafe { GdipCreateBitmapFromFile(widePath, holder) }
    println("load=${load}")
    let img = unsafe { holder.read() }
    let wp = LibC.malloc<UInt32>(count: 1)
    let hp = LibC.malloc<UInt32>(count: 1)
    unsafe {
        GdipGetImageWidth(img, wp)
        GdipGetImageHeight(img, hp)
    }
    let w = Int64(unsafe { wp.read() })
    let h = Int64(unsafe { hp.read() })
    println("size=${w}x${h}")
    let pixels = LibC.malloc<UInt8>(count: w * h * 4)
    zero(pixels, w * h * 4)
    let destHolder = LibC.malloc<CPointer<UInt8>>(count: 1)
    let cst = unsafe { GdipCreateBitmapFromScan0(Int32(w), Int32(h), Int32(w * 4), 0x26200A, pixels, destHolder) }
    println("scan0=${cst}")
    let dest = unsafe { destHolder.read() }
    let gh = LibC.malloc<CPointer<UInt8>>(count: 1)
    unsafe { GdipGetImageGraphicsContext(dest, gh) }
    let g = unsafe { gh.read() }
    unsafe {
        GdipSetInterpolationMode(g, 7)
        GdipSetPixelOffsetMode(g, 2)
        GdipSetCompositingMode(g, 0)
        GdipDrawImageRectI(g, img, 0, 0, Int32(w), Int32(h))
    }
    println("pixel0=${unsafe { pixels.read() }},${unsafe { (pixels + 1).read() }},${unsafe { (pixels + 2).read() }},${unsafe { (pixels + 3).read() }}")
    unsafe { GdipDeleteGraphics(g); GdipDisposeImage(dest); GdipDisposeImage(img) }
    let outPath = toWide("versions\\v19_cangjie\\build\\ffi3_out.png")
    let outline = LibC.malloc<UInt8>(count: w * h * 4)
    for (i in 0..(w * h * 4)) { unsafe { (outline + i).write((pixels + i).read()) } }
    let outHolder = LibC.malloc<CPointer<UInt8>>(count: 1)
    unsafe { GdipCreateBitmapFromScan0(Int32(w), Int32(h), Int32(w * 4), 0x26200A, outline, outHolder) }
    let outImg = unsafe { outHolder.read() }
    let cid = clsidPng()
    let save = unsafe { GdipSaveImageToFile(outImg, outPath, cid, CPointer<UInt8>()) }
    println("save=${save}")
    unsafe { GdipDisposeImage(outImg); GdiplusShutdown(token.read()) }
    unsafe { LibC.free(pixels); LibC.free(outline); LibC.free(cid); LibC.free(token); LibC.free(input) }
}


