// =============================================================================
// selftest.js —— 无界面自检：完整跑一遍胶片管线并输出图片 / LUT
// 作者：徐某
// 用法：node selftest.js --self-test 输入 输出 [--16bit]
//       node selftest.js --lut-test 输出.cube
// 说明：Electron 渲染进程有 Canvas；Node 里没有，所以自检用 jpeg-js / pngjs
//       解码编码，像素算法仍然调用同一个 core.js，保证与界面一致。
// =============================================================================
const fs = require("fs");                                    // 文件
const path = require("path");                                // 路径
const jpeg = require("jpeg-js");                             // JPEG 编解码
const {PNG} = require("pngjs");                            // PNG 编解码
const core = require("./core.js");                           // 算法核心

// 自检参数：电影青橙 + 完整胶片链。
function selfTestParams() {
    const p = core.defaultParams();                            // 默认
    p.contrast = 18;
    p.highlights = -25;
    p.shadows = 18;
    p.saturation = -8; // 影调
    p.filmStock = "kodak_portra_400";
    p.filmStrength = 0.6;    // 胶片
    p.grainEnabled = true;
    p.grainAmount = 14;                 // 颗粒
    p.vignetteEnabled = true;
    p.vignetteAmount = 22;           // 暗角
    p.splitToneEnabled = true;
    p.splitShadowHue = 200;
    p.splitShadowSat = 22;
    p.splitHighlightHue = 35;
    p.splitHighlightSat = 18; // 分离色调
    return p;                                                  // 返回
}

// 读取图片为 {width,height,data(RGBA)}。
function readImage(file) {
    const buf = fs.readFileSync(file);                         // 读字节
    const ext = path.extname(file).toLowerCase();              // 扩展名
    if (ext === ".png") {
        const png = PNG.sync.read(buf);                          // 解码 PNG
        return {width: png.width, height: png.height, data: new Uint8ClampedArray(png.data)}; // 返回
    }
    const raw = jpeg.decode(buf, {useTArray: true});         // 解码 JPEG
    return {width: raw.width, height: raw.height, data: new Uint8ClampedArray(raw.data)}; // 返回
}

// 写出图片。
function writeImage(file, width, height, data) {
    const ext = path.extname(file).toLowerCase();              // 扩展名
    if (ext === ".png") {
        const png = new PNG({width, height});                  // PNG
        png.data = Buffer.from(data);                            // 像素
        fs.writeFileSync(file, PNG.sync.write(png));             // 写
        return;
    }
    const encoded = jpeg.encode({data: Buffer.from(data), width, height}, 95); // JPEG
    fs.writeFileSync(file, encoded.data);                      // 写
}

// 导出 LUT（与界面里的算法一致）。
function exportLut(file) {
    const n = 33;                                              // 边长
    const grid = new Uint8ClampedArray(n * n * n * 4);          // 网格
    for (let b = 0; b < n; b++) for (let g = 0; g < n; g++) for (let r = 0; r < n; r++) {
        const i = ((g * n) + b) * n + r, o = i * 4;              // 索引
        grid[o] = Math.round(255 * r / (n - 1));                 // 红
        grid[o + 1] = Math.round(255 * g / (n - 1));             // 绿
        grid[o + 2] = Math.round(255 * b / (n - 1));             // 蓝
        grid[o + 3] = 255;                                       // alpha
    }
    const p = selfTestParams();                                // 参数
    p.grainEnabled = false;
    p.vignetteEnabled = false;
    p.halationEnabled = false;
    p.glareEnabled = false;
    p.diffusionEnabled = false;
    p.sharpen = 0;
    p.denoiseLuma = 0;
    p.denoiseChroma = 0;
    p.clarity = 0;
    p.texture = 0;
    p.dehaze = 0;
    const out = core.processImageData(grid, n * n, n, p);       // 跑管线
    let text = 'TITLE "XuVision Studio LUT"\nLUT_3D_SIZE ' + n + "\nDOMAIN_MIN 0.0 0.0 0.0\nDOMAIN_MAX 1.0 1.0 1.0\n"; // 头
    for (let b = 0; b < n; b++) for (let g = 0; g < n; g++) for (let r = 0; r < n; r++) {
        const i = ((g * n) + b) * n + r, o = i * 4;              // 索引
        text += (out[o] / 255).toFixed(6) + " " + (out[o + 1] / 255).toFixed(6) + " " + (out[o + 2] / 255).toFixed(6) + "\n";
    }
    fs.writeFileSync(file, text, "utf8");                       // 写文件
}

// 入口。
const args = process.argv.slice(2);                          // 参数
try {
    if (args[0] === "--self-test" && args.length >= 3) {
        const input = args[1], output = args[2];                 // 输入输出
        const img = readImage(input);                            // 读
        const out = core.processImageData(img.data, img.width, img.height, selfTestParams()); // 处理
        writeImage(output, img.width, img.height, out);          // 写
        console.log("SELF_TEST_OK " + output + " " + img.width + "x" + img.height); // 标记
        process.exit(0);                                         // 成功
    }
    if (args[0] === "--lut-test" && args.length >= 2) {
        exportLut(args[1]);                                      // 导出
        console.log("LUT_TEST_OK " + args[1]);                   // 标记
        process.exit(0);                                         // 成功
    }
    console.log("usage: node selftest.js --self-test in out | --lut-test out.cube"); // 帮助
    process.exit(2);                                           // 参数错误
} catch (e) {
    console.error("SELF_TEST_FAIL " + e.stack);                // 失败
    process.exit(1);                                           // 返回码
}
