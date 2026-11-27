// =============================================================================
// main.js —— Electron 主进程
// 作者：徐某
// 说明：主进程只负责窗口、文件对话框、落盘与日志；所有像素运算都在渲染进程
//       的 core.js 里完成，主进程保持轻量，界面才不会卡。
// =============================================================================
const {app, BrowserWindow, ipcMain, dialog, shell, Menu, screen} = require("electron"); // Electron 核心
const fs = require("fs");                                                     // 文件
const path = require("path");                                                 // 路径

let mainWindow = null;                                                        // 主窗口引用

// 日志文件：放在用户目录，便于目标机器排查。
function log(message) {
    try {
        const dir = path.join(app.getPath("userData"), "logs");                  // 日志目录
        fs.mkdirSync(dir, {recursive: true});                                  // 创建
        fs.appendFileSync(path.join(dir, "xu_vision.log"), new Date().toISOString() + "  " + message + "\n"); // 追加
    } catch (e) { /* 日志失败不影响主流程 */
    }
}

// 创建主窗口。
function createWindow() {
    Menu.setApplicationMenu(null);                                             // 去掉系统菜单，直接用自绘工具栏
    const disp = screen.getPrimaryDisplay();                                   // 当前显示器
    const sf = disp.scaleFactor || 1;                                          // 缩放比例
    // workAreaSize 可能是物理像素，先换算成 DIP，避免高 DPI 下窗口超出屏幕。
    const waW = Math.floor(disp.workAreaSize.width / sf);                      // 工作区宽（DIP）
    const waH = Math.floor(disp.workAreaSize.height / sf);                     // 工作区高（DIP）
    mainWindow = new BrowserWindow({
        width: Math.min(1400, Math.max(900, waW - 20)),                          // 不超出屏幕
        height: Math.min(900, Math.max(520, waH - 100)),                         // 留出标题栏与任务栏
        minWidth: 900,                                                           // 最小宽
        minHeight: 520,                                                          // 最小高
        center: true,                                                            // 居中，避免顶到屏幕外
        backgroundColor: "#10141d",                                              // 深色背景
        title: "光影工坊 XuVision Studio · Node 版 · 徐某",                        // 标题
        icon: path.join(__dirname, "..", "..", "app.ico"),                       // 图标
        webPreferences: {
            preload: path.join(__dirname, "preload.js"),                           // 预加载桥
            contextIsolation: true,                                                // 隔离
            nodeIntegration: false,                                                // 不暴露 Node
            sandbox: false                                                         // 允许 preload 用 require
        }
    });
    mainWindow.loadFile(path.join(__dirname, "renderer", "index.html"));       // 加载界面
    mainWindow.on("closed", () => {
        mainWindow = null;
    });                     // 释放
    log("window created");                                                     // 记录
}

// 应用就绪。
app.whenReady().then(() => {
    createWindow();                                                            // 建窗
    app.on("activate", () => {
        if (BrowserWindow.getAllWindows().length === 0) createWindow();
    }); // macOS 习惯
});
// 所有窗口关闭即退出（Windows 行为）。
app.on("window-all-closed", () => {
    if (process.platform !== "darwin") app.quit();
});

// ---------------------------- IPC：文件对话框 ----------------------------

// 打开图片：返回 [{name, path, dataUrl}]，RAW 直接返回原始字节的 base64 由渲染进程扫描。
ipcMain.handle("xu-open-files", async () => {
    const result = await dialog.showOpenDialog(mainWindow, {
        title: "打开图片",
        properties: ["openFile", "multiSelections"],
        filters: [
            {
                name: "图片与 RAW",
                extensions: ["jpg", "jpeg", "png", "bmp", "gif", "tif", "tiff", "webp", "arw", "nef", "dng", "cr2", "cr3", "raf", "orf", "rw2", "pef"]
            },
            {name: "所有文件", extensions: ["*"]}
        ]
    });
    if (result.canceled) return [];                                            // 取消
    return result.filePaths.map((p) => {
        const buf = fs.readFileSync(p);                                          // 读文件
        return {
            name: path.basename(p),
            path: p,
            dataUrl: "data:application/octet-stream;base64," + buf.toString("base64")
        }; // 交给渲染
    });
});

// 打开文件夹：返回文件夹里所有图片。
ipcMain.handle("xu-open-folder", async () => {
    const result = await dialog.showOpenDialog(mainWindow, {title: "打开文件夹", properties: ["openDirectory"]});
    if (result.canceled) return [];                                            // 取消
    const exts = [".jpg", ".jpeg", ".png", ".bmp", ".gif", ".tif", ".tiff", ".webp", ".arw", ".nef", ".dng", ".cr2", ".cr3", ".raf", ".orf", ".rw2", ".pef"];
    return fs.readdirSync(result.filePaths[0])
        .filter((f) => exts.includes(path.extname(f).toLowerCase()))             // 只取图片
        .map((f) => {
            const p = path.join(result.filePaths[0], f);                           // 完整路径
            const buf = fs.readFileSync(p);                                        // 读取
            return {name: f, path: p, dataUrl: "data:application/octet-stream;base64," + buf.toString("base64")}; // 返回
        });
});

// 保存单个文件（base64 dataURL 或文本）。
ipcMain.handle("xu-save-file", async (event, payload) => {
    const {defaultName, dataUrl, text, filterName, filterExt} = payload;     // 参数
    const result = await dialog.showSaveDialog(mainWindow, {
        title: "保存",
        defaultPath: defaultName || "output.png",
        filters: [{name: filterName || "图片", extensions: [filterExt || "png"]}]
    });
    if (result.canceled || !result.filePath) return {ok: false};             // 取消
    if (typeof text === "string") fs.writeFileSync(result.filePath, text, "utf8"); // 文本
    else {
        const base64 = String(dataUrl).split(",")[1] || "";                      // 去掉前缀
        fs.writeFileSync(result.filePath, Buffer.from(base64, "base64"));        // 写二进制
    }
    log("saved " + result.filePath);                                           // 记录
    return {ok: true, path: result.filePath};                                // 成功
});

// 批量保存：选择目录，接收 [{name, dataUrl}] 数组，逐个落盘。
ipcMain.handle("xu-save-batch", async (event, payload) => {
    const result = await dialog.showOpenDialog(mainWindow, {
        title: "选择输出目录",
        properties: ["openDirectory", "createDirectory"]
    });
    if (result.canceled) return {ok: false, count: 0};                       // 取消
    const dir = result.filePaths[0];                                           // 目录
    let count = 0;                                                             // 计数
    for (const item of payload.files || []) {
        const base64 = String(item.dataUrl).split(",")[1] || "";                 // 像素
        fs.writeFileSync(path.join(dir, item.name), Buffer.from(base64, "base64")); // 写
        count++;                                                                 // 计数
    }
    log("batch saved " + count + " to " + dir);                                // 记录
    return {ok: true, count, dir};                                           // 返回
});

// 打开外部链接（关于页的许可链接等）。
ipcMain.handle("xu-open-external", async (event, url) => {
    await shell.openExternal(url);
    return true;
});

// 返回版本信息。
ipcMain.handle("xu-version", () => ({
    app: app.getVersion(),
    electron: process.versions.electron,
    chrome: process.versions.chrome
}));
