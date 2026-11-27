// =============================================================================
// app.js —— Electron 渲染进程：界面、参数、渲染、文件、预设、导出、批处理
// 作者：徐某
// 说明：像素算法全在 core.js；本文件只做“把参数接到界面、把结果画到画布”。
//       徐某把状态集中到 state，任何改动都走 pushUndo() + scheduleRender()，
//       这样撤销/重做、预设、批量、导出都能复用同一条渲染链。
// =============================================================================
"use strict";

const core = window.XuCore;                                  // 算法核心
const $ = (id) => document.getElementById(id);               // 取元素简写

// 页签名（10 个，与规格一致）。
const TABS = ["导入", "快速", "胶片", "明暗", "颜色", "细节", "特效", "几何", "视觉", "预设"];
// 8 个 HSL 色区。
const HSL_NAMES = ["红", "橙", "黄", "绿", "青", "蓝", "紫", "洋红"];
// 水印九宫格。
const WM_NAMES = ["左上", "上中", "右上", "左中", "正中", "右中", "左下", "下中", "右下"];
// 效果名。
const EFFECT_NAMES = ["无", "高斯模糊", "动感模糊", "径向模糊", "像素化", "色调分离", "伪彩色", "Sobel 边缘", "二值化", "浮雕", "柔光", "双色调", "素描", "反色"];
// CV 函数名。
const TONE_NAMES = ["对数变换", "反色", "分段线性拉伸", "色调分离", "伪彩色"];

// 全局状态：参数、文件、画布尺寸、缩放、撤销栈等。
const state = {
    params: core.defaultParams(),        // 当前参数
    files: [],                           // [{name,path,img,thumb}]
    index: -1,                           // 当前文件
    img: null,                           // 当前原图 Image
    geoW: 0, geoH: 0,                    // 几何图像素尺寸
    origCanvas: null,                    // 几何后原图
    procCanvas: null,                    // 处理结果
    origData: null,                      // 原图 ImageData
    procData: null,                      // 结果像素
    zoom: 1, ox: 0, oy: 0,               // 查看器缩放/平移
    compare: false,                       // 对比
    pickMode: false,                      // 吸管
    activeTab: 1,                         // 当前页（默认快速）
    curveChannel: 0,                      // 曲线通道 0RGB 1R 2G 3B
    curveDrag: -1,                        // 正在拖的点
    undo: [], redo: [],                   // 撤销/重做
    lastUndo: 0,                          // 上次入栈时间
    clipboard: null,                      // 复制的参数
    faceRect: null,                       // 人脸区域
    previewEdge: 1400,                    // 预览长边
    undoDepth: 60,                        // 撤销层数
    renderTimer: null,                    // 防抖
    settings: {theme: "dark", previewEdge: 1400, undoDepth: 60} // 持久化设置
};

// ------------------------------ 小工具 --------------------------------------

// 深拷贝参数（只含 JSON 可序列化内容）。
function cloneParams(p) {
    return JSON.parse(JSON.stringify(p));
}

// 读取/写入嵌套路径。
function getPath(obj, path) {
    return path.split(".").reduce((o, k) => (o ? o[k] : undefined), obj);
}

function setPath(obj, path, value) {
    const keys = path.split(".");                            // 拆分
    let o = obj;                                             // 当前
    for (let i = 0; i < keys.length - 1; i++) o = o[keys[i]]; // 下钻
    o[keys[keys.length - 1]] = value;                        // 赋值
}

// 数值钳制。
function clamp(v, lo, hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

// 数字格式化。
function fmt(v, dec) {
    return Number(v).toFixed(dec);
}

// 状态栏文字。
function setStatus(text) {
    $("status").textContent = text;
}

// 轻提示。
let toastTimer = null;

function toast(text) {
    const el = $("toast");                                    // 提示元素
    el.textContent = text;                                    // 文字
    el.classList.remove("hidden");                            // 显示
    if (toastTimer) clearTimeout(toastTimer);                 // 清除旧计时
    toastTimer = setTimeout(() => el.classList.add("hidden"), 1800); // 自动隐藏
}

// ------------------------------ 初始化 --------------------------------------

// 页面启动。
window.addEventListener("DOMContentLoaded", async () => {
    loadSettings();                                           // 读设置
    buildTabs();                                              // 页签
    buildChannels();                                          // 曲线通道
    bindToolbar();                                            // 工具栏
    bindViewer();                                             // 查看器
    bindCurve();                                              // 曲线编辑器
    bindExportModal();                                        // 导出对话框
    bindKeyboard();                                           // 快捷键
    bindDrop();                                               // 拖放
    buildPanel();                                             // 参数面板
    applyTheme(state.settings.theme);                         // 主题
    const ver = await window.xuApi.version();                 // 版本
    setStatus("就绪 · Electron " + ver.electron + " · 作者：徐某"); // 状态
});

// 读取本地设置。
function loadSettings() {
    try {
        const s = JSON.parse(localStorage.getItem("xu_settings") || "{}"); // 解析
        state.settings = Object.assign(state.settings, s);                 // 合并
        state.previewEdge = state.settings.previewEdge;                    // 预览
        state.undoDepth = state.settings.undoDepth;                        // 撤销层数
        $("themeSelect").value = state.settings.theme;                     // 主题下拉
        const savedParams = localStorage.getItem("xu_params");             // 上次参数
        if (savedParams) state.params = Object.assign(core.defaultParams(), JSON.parse(savedParams)); // 恢复
    } catch (e) { /* 忽略损坏的设置 */
    }
}

// 保存设置。
function saveSettings() {
    localStorage.setItem("xu_settings", JSON.stringify(state.settings)); // 设置
    localStorage.setItem("xu_params", JSON.stringify(state.params));     // 参数
}

// 构建页签。
function buildTabs() {
    const nav = $("tabs");                                    // 容器
    nav.innerHTML = "";                                       // 清空
    TABS.forEach((name, i) => {
        const b = document.createElement("div");                // 页签
        b.className = "tab" + (i === state.activeTab ? " on" : ""); // 样式
        b.textContent = name;                                   // 文字
        b.onclick = () => {
            state.activeTab = i;
            buildTabs();
            buildPanel();
        }; // 切换
        nav.appendChild(b);                                     // 加入
    });
}

// 构建曲线通道按钮。
function buildChannels() {
    const box = $("channels");                                // 容器
    box.innerHTML = "";                                       // 清空
    ["RGB", "R", "G", "B"].forEach((name, i) => {
        const b = document.createElement("button");             // 按钮
        b.textContent = name;                                   // 文字
        b.className = state.curveChannel === i ? "on" : "";     // 当前
        b.onclick = () => {
            state.curveChannel = i;
            buildChannels();
            drawCurve();
        }; // 切换
        box.appendChild(b);                                     // 加入
    });
}

// 工具栏事件。
function bindToolbar() {
    $("btnOpen").onclick = () => $("fileInput").click();      // 打开
    $("btnFolder").onclick = async () => {
        const list = await window.xuApi.openFolder();
        await loadEntries(list);
    }; // 文件夹
    $("btnSave").onclick = () => quickSave();                 // 保存
    $("btnExport").onclick = () => showExport();              // 导出
    $("btnBatch").onclick = () => batchProcess();             // 批处理
    $("btnUndo").onclick = () => undo();                      // 撤销
    $("btnRedo").onclick = () => redo();                      // 重做
    $("btnCompare").onclick = () => {
        state.compare = !state.compare;
        drawViewer();
    }; // 对比
    $("btnFit").onclick = () => fitViewer();                  // 适应
    $("btn100").onclick = () => {
        state.zoom = 1;
        centerViewer();
        drawViewer();
    }; // 100%
    $("btnPick").onclick = () => {
        state.pickMode = !state.pickMode;
        $("viewer").style.cursor = state.pickMode ? "crosshair" : "default";
        setStatus(state.pickMode ? "吸管模式：点击中性灰区域" : "普通模式");
    }; // 吸管
    $("btnFace").onclick = () => detectFace(true);            // 人脸
    $("btnAbout").onclick = () => $("aboutModal").classList.remove("hidden"); // 关于
    $("aboutClose").onclick = () => $("aboutModal").classList.add("hidden");   // 关闭关于
    $("themeSelect").onchange = (e) => {
        applyTheme(e.target.value);
        state.settings.theme = e.target.value;
        saveSettings();
    }; // 主题
    $("fileInput").onchange = async (e) => {
        const list = [];                                        // 临时
        for (const f of e.target.files) {
            const buf = await f.arrayBuffer();                    // 读字节
            const b64 = arrayBufferToBase64(buf);                 // base64
            list.push({name: f.name, path: f.path || f.name, dataUrl: "data:application/octet-stream;base64," + b64}); // 统一格式
        }
        await loadEntries(list);                                // 加载
        e.target.value = "";                                    // 允许再次选同一文件
    };
}

// 应用主题。
function applyTheme(theme) {
    document.body.dataset.theme = theme;                      // CSS 变量
    $("themeSelect").value = theme;                           // 同步下拉
}

// ------------------------------ 参数面板 ------------------------------------

// 当前页的控件定义。
function panelDefs(tab) {
    const add = (label, key, min, max, step, dec) => ({type: "slider", label, key, min, max, step, dec});
    const toggle = (label, key) => ({type: "toggle", label, key});
    const select = (label, key, options) => ({type: "select", label, key, options});
    switch (tab) {
        case 1:
            return [
                add("曝光 EV", "exposure", -5, 5, 0.01, 2), add("对比度", "contrast", -100, 100, 1, 0),
                add("高光", "highlights", -100, 100, 1, 0), add("阴影", "shadows", -100, 100, 1, 0),
                add("白色色阶", "whites", -100, 100, 1, 0), add("黑色色阶", "blacks", -100, 100, 1, 0),
                add("亮度", "brightness", -100, 100, 1, 0), add("伽马", "gamma", 0.1, 3, 0.01, 2),
                add("饱和度", "saturation", -100, 100, 1, 0), add("自然饱和度", "vibrance", -100, 100, 1, 0),
                add("清晰度", "clarity", -100, 100, 1, 0), add("锐化", "sharpen", 0, 200, 1, 0),
                add("亮度降噪", "denoiseLuma", 0, 100, 1, 0), toggle("启用暗角", "vignetteEnabled"),
                add("暗角强度", "vignetteAmount", -100, 100, 1, 0), add("暗角中心", "vignetteMidpoint", 0, 100, 1, 0),
                add("暗角羽化", "vignetteFeather", 0, 100, 1, 0)
            ];
        case 2:
            return [
                {type: "film"}, {type: "print"},
                add("胶片强度", "filmStrength", 0, 1, 0.01, 2), add("胶片曝光", "filmExposure", -3, 3, 0.01, 2),
                add("放大曝光", "printExposure", -3, 3, 0.01, 2), add("黄滤镜", "printY", -100, 100, 1, 0),
                add("洋红滤镜", "printM", -100, 100, 1, 0), add("预闪", "preflash", 0, 100, 1, 0),
                toggle("自动测光", "autoExposure"), toggle("扩展动态范围 EDR", "edrEnabled"),
                {type: "section", label: "颗粒"}, toggle("启用颗粒", "grainEnabled"),
                add("颗粒强度", "grainAmount", 0, 100, 1, 0), add("颗粒大小", "grainSize", 0.5, 4, 0.1, 1),
                add("颗粒粗糙度", "grainRoughness", 0, 100, 1, 0), add("彩色颗粒", "grainColor", 0, 100, 1, 0),
                {type: "section", label: "空间效果"}, toggle("光晕 Halation", "halationEnabled"),
                add("光晕强度", "halationAmount", 0, 100, 1, 0), add("光晕范围", "halationScale", 0.2, 3, 0.05, 2),
                add("高光保护", "halationProtect", 0, 10, 0.1, 1), toggle("眩光 Glare", "glareEnabled"),
                add("眩光强度", "glareAmount", 0, 100, 1, 0), add("眩光阈值", "glareThreshold", 0, 100, 1, 0),
                toggle("柔光镜", "diffusionEnabled"), select("柔光类型", "diffusionType", ["黑柔", "白柔", "珠光"]),
                add("柔光强度", "diffusionStrength", 0, 100, 1, 0), toggle("对比遮罩", "contrastMaskEnabled"),
                add("高光扩展", "contrastMaskHighlights", -100, 100, 1, 0), add("阴影压缩", "contrastMaskShadows", -100, 100, 1, 0),
                toggle("场景宽容度", "sceneLatitudeEnabled"), add("高光容纳", "sceneHighRoom", 0, 4, 0.1, 1),
                add("阴影容纳", "sceneShadowRoom", 0, 4, 0.1, 1), add("过渡柔和", "sceneRolloff", 1, 6, 0.1, 1),
                add("镜头柔化", "lensBlur", 0, 100, 1, 0)
            ];
        case 3:
            return [
                toggle("启用曲线", "curveEnabled"),
                add("输入黑场", "blackPoint", 0, 0.5, 0.001, 3), add("输入白场", "whitePoint", 0.5, 1, 0.001, 3),
                add("伽马", "gamma", 0.1, 3, 0.01, 2), add("白色色阶", "whites", -100, 100, 1, 0),
                add("黑色色阶", "blacks", -100, 100, 1, 0),
                {type: "hint", label: "曲线编辑器在右侧：左键空白新增点、拖动点、右键删除；通道按钮 RGB/R/G/B。"}
            ];
        case 4:
            return [
                toggle("启用白平衡", "wbEnabled"),
                add("色温 K", "temperature", 2000, 12000, 10, 0), add("色调", "tint", -100, 100, 1, 0),
                add("红微调", "wbShiftR", -100, 100, 1, 0), add("绿微调", "wbShiftG", -100, 100, 1, 0),
                add("蓝微调", "wbShiftB", -100, 100, 1, 0),
                {type: "button", label: "灰世界自动白平衡", action: autoWhiteBalance},
                add("饱和度", "saturation", -100, 100, 1, 0), add("自然饱和度", "vibrance", -100, 100, 1, 0),
                add("色相偏移", "hueShift", -180, 180, 1, 0),
                {type: "section", label: "HSL 八色区"},
                {type: "hsl"},
                {type: "section", label: "三色调平衡"},
                ...[0, 1, 2].map((c) => add("阴影" + ["红", "绿", "蓝"][c], "colorBalanceShadow." + c, -100, 100, 1, 0)),
                ...[0, 1, 2].map((c) => add("中间调" + ["红", "绿", "蓝"][c], "colorBalanceMid." + c, -100, 100, 1, 0)),
                ...[0, 1, 2].map((c) => add("高光" + ["红", "绿", "蓝"][c], "colorBalanceHigh." + c, -100, 100, 1, 0)),
                {type: "section", label: "分离色调"}, toggle("启用分离色调", "splitToneEnabled"),
                add("阴影色相", "splitShadowHue", 0, 360, 1, 0), add("阴影饱和", "splitShadowSat", 0, 100, 1, 0),
                add("高光色相", "splitHighlightHue", 0, 360, 1, 0), add("高光饱和", "splitHighlightSat", 0, 100, 1, 0),
                add("分离平衡", "splitBalance", -100, 100, 1, 0)
            ];
        case 5:
            return [
                add("清晰度", "clarity", -100, 100, 1, 0), add("纹理", "texture", -100, 100, 1, 0),
                add("去雾", "dehaze", -100, 100, 1, 0), add("锐化强度", "sharpen", 0, 200, 1, 0),
                add("锐化半径", "sharpenRadius", 0.3, 10, 0.1, 1), add("锐化阈值", "sharpenThreshold", 0, 100, 1, 0),
                add("亮度降噪", "denoiseLuma", 0, 100, 1, 0), add("色彩降噪", "denoiseChroma", 0, 100, 1, 0)
            ];
        case 6:
            return [
                select("特效", "effectType", EFFECT_NAMES),
                add("强度", "effectAmount", 0, 100, 1, 0), add("半径/长度", "effectRadius", 0, 64, 0.1, 1),
                add("角度", "effectAngle", -180, 180, 1, 0), add("色调分离级数", "posterizeLevels", 2, 32, 1, 0),
                add("二值化阈值", "thresholdValue", 0, 255, 1, 0), add("像素块大小", "pixelSize", 2, 128, 1, 0),
                add("柔光阈值", "softGlowThreshold", 0, 100, 1, 0), toggle("自适应阈值", "thresholdAdaptive"),
                toggle("Sobel 叠加到彩图", "sobelOverlay"),
                {type: "section", label: "水印"}, toggle("启用水印", "wmEnabled"),
                {type: "text", label: "水印文字", key: "wmText"},
                select("位置", "wmPosition", WM_NAMES), add("字号%短边", "wmSize", 1, 20, 0.1, 1),
                add("不透明度", "wmOpacity", 0, 100, 1, 0), add("旋转角度", "wmRotation", -90, 90, 1, 0),
                add("边距%", "wmMargin", 0, 20, 0.1, 1), toggle("平铺", "wmTile"),
                add("图片水印宽度%", "wmImageScale", 1, 100, 1, 0)
            ];
        case 7:
            return [
                {type: "rowButtons", buttons: [["左转 90°", rotateLeft], ["右转 90°", rotateRight]]},
                add("任意角度校正", "straighten", -45, 45, 0.1, 1), toggle("水平翻转", "flipH"), toggle("垂直翻转", "flipV"),
                {type: "section", label: "裁剪（归一化）"}, toggle("启用裁剪", "cropEnabled"),
                add("左边界", "cropX", 0, 0.99, 0.001, 3), add("上边界", "cropY", 0, 0.99, 0.001, 3),
                add("宽度", "cropW", 0.01, 1, 0.001, 3), add("高度", "cropH", 0.01, 1, 0.001, 3),
                {type: "section", label: "输出缩放"}, toggle("启用输出缩放", "resizeEnabled"),
                add("目标宽度", "resizeWidth", 0, 12000, 1, 0), add("目标高度", "resizeHeight", 0, 12000, 1, 0),
                toggle("保持宽高比", "resizeKeepAspect"), select("色彩空间", "colorSpace", ["sRGB", "AdobeRGB", "ProPhoto", "DisplayP3", "Rec2020"])
            ];
        case 8:
            return [
                toggle("启用 CV 工具链", "cvEnabled"), toggle("先灰度化", "cvUseGray"),
                add("灰度权重 R", "grayWeightR", 0, 10, 1, 0), add("灰度权重 G", "grayWeightG", 0, 10, 1, 0),
                add("灰度权重 B", "grayWeightB", 0, 10, 1, 0), add("均值滤波半径", "meanRadius", 0, 20, 1, 0),
                add("CV 伽马", "cvGamma", 0.1, 3, 0.01, 2), select("函数变换", "cvToneFunction", TONE_NAMES),
                add("函数参数", "cvToneParam", 0, 100, 1, 0), toggle("人脸定位", "faceDetectEnabled"),
                toggle("人脸区域柔化提亮", "faceEnhance"),
                {type: "button", label: "立即检测人脸", action: () => detectFace(true)},
                {type: "hint", label: "人脸定位为纯手写：缩略图肤色分割 + 连通域 + 长宽比/面积打分。"}
            ];
        case 9:
            return [{type: "presets"}];
        default:
            return [{type: "import"}];
    }
}

// 构建参数面板。
function buildPanel() {
    const host = $("panel");                                  // 容器
    host.innerHTML = "";                                      // 清空
    const defs = panelDefs(state.activeTab);                  // 定义
    for (const d of defs) {
        if (d.type === "slider") host.appendChild(buildSlider(d));     // 滑块
        else if (d.type === "toggle") host.appendChild(buildToggle(d));// 开关
        else if (d.type === "select") host.appendChild(buildSelect(d));// 下拉
        else if (d.type === "section") {
            const el = document.createElement("div");
            el.className = "section";
            el.textContent = d.label;
            host.appendChild(el);
        } // 分组
        else if (d.type === "hint") {
            const el = document.createElement("div");
            el.className = "hintText";
            el.textContent = d.label;
            host.appendChild(el);
        } // 说明
        else if (d.type === "button") {
            const b = document.createElement("button");
            b.textContent = d.label;
            b.style.width = "100%";
            b.style.margin = "6px 0";
            b.onclick = d.action;
            host.appendChild(b);
        } // 按钮
        else if (d.type === "rowButtons") {
            const row = document.createElement("div");
            row.className = "row";
            d.buttons.forEach(([t, fn]) => {
                const b = document.createElement("button");
                b.textContent = t;
                b.onclick = fn;
                row.appendChild(b);
            });
            host.appendChild(row);
        } // 两按钮
        else if (d.type === "film") host.appendChild(buildFilmSelect());      // 胶片
        else if (d.type === "print") host.appendChild(buildPrintSelect());    // 相纸
        else if (d.type === "text") host.appendChild(buildText(d));          // 文本
        else if (d.type === "hsl") host.appendChild(buildHsl());             // HSL
        else if (d.type === "presets") host.appendChild(buildPresets());     // 预设
        else if (d.type === "import") host.appendChild(buildImport());       // 导入
    }
}

// 滑块控件。
function buildSlider(d) {
    const wrap = document.createElement("div");
    wrap.className = "ctl";     // 容器
    const top = document.createElement("div");
    top.className = "ctlTop";    // 标签行
    const label = document.createElement("span");
    label.className = "ctlLabel";
    label.textContent = d.label; // 标签
    const val = document.createElement("span");
    val.className = "ctlVal";
    val.textContent = fmt(getPath(state.params, d.key), d.dec); // 值
    top.appendChild(label);
    top.appendChild(val);                            // 加入
    const input = document.createElement("input");                           // 滑块
    input.type = "range";
    input.min = d.min;
    input.max = d.max;
    input.step = d.step;
    input.value = getPath(state.params, d.key); // 属性
    input.onpointerdown = () => pushUndo();                                  // 按下即记撤销
    input.oninput = () => {
        const v = Number(input.value);                                         // 新值
        setPath(state.params, d.key, v);                                       // 写入
        val.textContent = fmt(v, d.dec);                                       // 显示
        scheduleRender();                                                      // 渲染
    };
    input.onchange = () => saveSettings();                                   // 松开保存
    wrap.appendChild(top);
    wrap.appendChild(input);                          // 加入
    return wrap;
}

// 开关控件。
function buildToggle(d) {
    const row = document.createElement("div");
    row.className = "row";       // 行
    const label = document.createElement("span");
    label.className = "rowLabel";
    label.textContent = d.label; // 标签
    const input = document.createElement("input");
    input.type = "checkbox";
    input.checked = !!getPath(state.params, d.key); // 开关
    input.onchange = () => {
        pushUndo();
        setPath(state.params, d.key, input.checked);
        scheduleRender();
        saveSettings();
    }; // 变化
    row.appendChild(label);
    row.appendChild(input);                          // 加入
    return row;
}

// 下拉控件：值为索引。
function buildSelect(d) {
    const row = document.createElement("div");
    row.className = "row";       // 行
    const label = document.createElement("span");
    label.className = "rowLabel";
    label.textContent = d.label; // 标签
    const sel = document.createElement("select");                            // 下拉
    d.options.forEach((name, i) => {
        const o = document.createElement("option");
        o.value = i;
        o.textContent = name;
        sel.appendChild(o);
    }); // 选项
    sel.value = getPath(state.params, d.key) | 0;                            // 当前
    sel.onchange = () => {
        pushUndo();
        setPath(state.params, d.key, Number(sel.value));
        scheduleRender();
        saveSettings();
    }; // 变化
    row.appendChild(label);
    row.appendChild(sel);                            // 加入
    return row;
}

// 文本控件。
function buildText(d) {
    const row = document.createElement("div");
    row.className = "row";       // 行
    const label = document.createElement("span");
    label.className = "rowLabel";
    label.textContent = d.label; // 标签
    const input = document.createElement("input");
    input.type = "text";
    input.value = getPath(state.params, d.key) || "";
    input.style.flex = "1"; // 输入
    input.oninput = () => {
        setPath(state.params, d.key, input.value);
        scheduleRender();
    }; // 输入
    input.onchange = () => saveSettings();                                   // 保存
    row.appendChild(label);
    row.appendChild(input);                          // 加入
    return row;
}

// 胶片选择。
function buildFilmSelect() {
    const row = document.createElement("div");
    row.className = "row";       // 行
    const label = document.createElement("span");
    label.className = "rowLabel";
    label.textContent = "胶片"; // 标签
    const sel = document.createElement("select");                            // 下拉
    core.FILMS.forEach((f) => {
        const o = document.createElement("option");
        o.value = f.id;
        o.textContent = f.name;
        sel.appendChild(o);
    }); // 选项
    sel.value = state.params.filmStock;                                      // 当前
    sel.onchange = () => {
        pushUndo();
        state.params.filmStock = sel.value;
        scheduleRender();
        saveSettings();
    }; // 变化
    row.appendChild(label);
    row.appendChild(sel);                            // 加入
    return row;
}

// 相纸选择。
function buildPrintSelect() {
    const row = document.createElement("div");
    row.className = "row";       // 行
    const label = document.createElement("span");
    label.className = "rowLabel";
    label.textContent = "相纸"; // 标签
    const sel = document.createElement("select");                            // 下拉
    core.PRINTS.forEach((f) => {
        const o = document.createElement("option");
        o.value = f.id;
        o.textContent = f.name;
        sel.appendChild(o);
    }); // 选项
    sel.value = state.params.printStock;                                     // 当前
    sel.onchange = () => {
        pushUndo();
        state.params.printStock = sel.value;
        scheduleRender();
        saveSettings();
    }; // 变化
    row.appendChild(label);
    row.appendChild(sel);                            // 加入
    return row;
}

// HSL 八色区：色区下拉 + 三个滑块。
function buildHsl() {
    const box = document.createElement("div");                               // 容器
    const row = document.createElement("div");
    row.className = "row";        // 行
    const label = document.createElement("span");
    label.className = "rowLabel";
    label.textContent = "色区"; // 标签
    const sel = document.createElement("select");                            // 下拉
    HSL_NAMES.forEach((n, i) => {
        const o = document.createElement("option");
        o.value = i;
        o.textContent = n;
        sel.appendChild(o);
    }); // 选项
    sel.value = state.hslBand || 0;                                          // 当前
    row.appendChild(label);
    row.appendChild(sel);                             // 加入
    const host = document.createElement("div");                              // 滑块容器
    const rebuild = () => {
        host.innerHTML = "";                                                   // 清空
        const band = Number(sel.value);                                        // 当前区
        state.hslBand = band;                                                  // 记录
        ["h", "s", "l"].forEach((k, i) => {
            host.appendChild(buildSlider({
                type: "slider",
                label: ["色相", "饱和", "明度"][i],
                key: "hsl." + band + "." + k,
                min: -100,
                max: 100,
                step: 1,
                dec: 0
            })); // 滑块
        });
    };
    sel.onchange = () => {
        state.hslBand = Number(sel.value);
        rebuild();
    };  // 切换色区
    rebuild();                                                               // 首次
    box.appendChild(row);
    box.appendChild(host);                              // 加入
    return box;
}

// 导入页。
function buildImport() {
    const box = document.createElement("div");                               // 容器
    const b1 = document.createElement("button");
    b1.textContent = "打开图片…";
    b1.style.width = "100%";
    b1.style.margin = "6px 0";
    b1.onclick = () => $("fileInput").click(); // 打开
    const b2 = document.createElement("button");
    b2.textContent = "打开文件夹…";
    b2.style.width = "100%";
    b2.style.margin = "6px 0";
    b2.onclick = async () => {
        await loadEntries(await window.xuApi.openFolder());
    }; // 文件夹
    const b3 = document.createElement("button");
    b3.textContent = "从剪贴板粘贴";
    b3.style.width = "100%";
    b3.style.margin = "6px 0";
    b3.onclick = pasteClipboard; // 粘贴
    const info = document.createElement("div");
    info.className = "info";
    info.id = "importInfo";
    info.textContent = "尚未打开图片"; // 信息
    const recentTitle = document.createElement("div");
    recentTitle.className = "section";
    recentTitle.textContent = "最近文件"; // 标题
    const recent = document.createElement("div");
    recent.className = "info";
    recent.id = "recentList";
    recent.textContent = (JSON.parse(localStorage.getItem("xu_recent") || "[]")).join("\n") || "无"; // 最近
    box.appendChild(b1);
    box.appendChild(b2);
    box.appendChild(b3);
    box.appendChild(info);
    box.appendChild(recentTitle);
    box.appendChild(recent); // 加入
    return box;
}

// 预设页。
function buildPresets() {
    const box = document.createElement("div");                                // 容器
    const list = document.createElement("div");                               // 列表
    const all = allPresets();                                                // 全部
    all.forEach((p) => {
        const row = document.createElement("div");
        row.className = "row";      // 行
        const name = document.createElement("span");
        name.className = "rowLabel";
        name.textContent = p.name; // 名称
        const btn = document.createElement("button");
        btn.textContent = "套用";
        btn.onclick = () => applyPreset(p); // 套用
        row.appendChild(name);
        row.appendChild(btn);                            // 加入
        list.appendChild(row);                                                  // 加入
    });
    const bSave = document.createElement("button");
    bSave.textContent = "保存当前为预设…";
    bSave.style.width = "100%";
    bSave.style.margin = "6px 0";
    bSave.onclick = savePreset; // 保存
    const bDel = document.createElement("button");
    bDel.textContent = "删除用户预设…";
    bDel.style.width = "100%";
    bDel.style.margin = "6px 0";
    bDel.onclick = deletePreset; // 删除
    const bExp = document.createElement("button");
    bExp.textContent = "导出当前预设…";
    bExp.style.width = "100%";
    bExp.style.margin = "6px 0";
    bExp.onclick = exportPreset; // 导出
    const bCopy = document.createElement("button");
    bCopy.textContent = "复制设置";
    bCopy.style.width = "100%";
    bCopy.style.margin = "6px 0";
    bCopy.onclick = () => {
        state.clipboard = cloneParams(state.params);
        toast("已复制设置");
    }; // 复制
    const bPaste = document.createElement("button");
    bPaste.textContent = "粘贴设置";
    bPaste.style.width = "100%";
    bPaste.style.margin = "6px 0";
    bPaste.onclick = () => {
        if (!state.clipboard) return toast("剪贴板为空");
        pushUndo();
        state.params = cloneParams(state.clipboard);
        buildPanel();
        renderNow();
    }; // 粘贴
    const bReset = document.createElement("button");
    bReset.textContent = "重置全部";
    bReset.style.width = "100%";
    bReset.style.margin = "6px 0";
    bReset.onclick = resetAll; // 重置
    box.appendChild(list);
    box.appendChild(bSave);
    box.appendChild(bDel);
    box.appendChild(bExp);
    box.appendChild(bCopy);
    box.appendChild(bPaste);
    box.appendChild(bReset); // 加入
    return box;
}

// ------------------------------ 文件加载 ------------------------------------

// 把 ArrayBuffer 转 base64（分块，避免超长参数栈）。
function arrayBufferToBase64(buf) {
    const bytes = new Uint8Array(buf);                       // 字节
    let binary = "";                                         // 结果
    const chunk = 0x8000;                                    // 每块
    for (let i = 0; i < bytes.length; i += chunk) {
        binary += String.fromCharCode.apply(null, bytes.subarray(i, i + chunk)); // 拼接
    }
    return btoa(binary);                                     // base64
}

// base64 转 Uint8Array。
function base64ToBytes(b64) {
    const bin = atob(b64);                                   // 解码
    const out = new Uint8Array(bin.length);                  // 结果
    for (let i = 0; i < bin.length; i++) out[i] = bin.charCodeAt(i); // 逐字节
    return out;
}

// 在字节里扫描最大的 JPEG（RAW 兜底）。
function extractEmbeddedJpeg(bytes) {
    let best = null, bestLen = 0;                            // 最优
    for (let i = 0; i < bytes.length - 1; i++) {
        if (bytes[i] === 0xFF && bytes[i + 1] === 0xD8) {      // SOI
            for (let j = i + 2; j < bytes.length - 1; j++) {
                if (bytes[j] === 0xFF && bytes[j + 1] === 0xD9) {  // EOI
                    const len = j + 2 - i;                           // 长度
                    if (len > bestLen) {
                        best = bytes.subarray(i, j + 2);
                        bestLen = len;
                    } // 更新
                    i = j;                                           // 跳过
                    break;
                }
            }
        }
    }
    return best;                                             // 返回
}

// 从 dataURL 解码图片：常规失败则扫描内嵌 JPEG。
async function decodeEntry(entry) {
    const comma = entry.dataUrl.indexOf(",");                // 前缀
    const b64 = entry.dataUrl.slice(comma + 1);              // base64
    const bytes = base64ToBytes(b64);                        // 字节
    // 先尝试浏览器原生解码。
    try {
        const blob = new Blob([bytes]);                        // 原始字节
        const url = URL.createObjectURL(blob);                 // URL
        const img = await loadImage(url);                       // 加载
        URL.revokeObjectURL(url);                              // 释放
        return img;                                             // 成功
    } catch (e) {
        // 再尝试内嵌 JPEG。
        const jpeg = extractEmbeddedJpeg(bytes);               // 扫描
        if (!jpeg) throw e;                                    // 没有
        const blob = new Blob([jpeg], {type: "image/jpeg"}); // JPEG blob
        const url = URL.createObjectURL(blob);                 // URL
        const img = await loadImage(url);                       // 加载
        URL.revokeObjectURL(url);                              // 释放
        return img;                                             // 返回
    }
}

// Promise 化 Image 加载。
function loadImage(url) {
    return new Promise((resolve, reject) => {
        const img = new Image();                               // 图片
        img.onload = () => resolve(img);                       // 成功
        img.onerror = () => reject(new Error("decode failed"));// 失败
        img.src = url;                                         // 赋值
    });
}

// 加载一组条目。
async function loadEntries(entries) {
    if (!entries || !entries.length) return;                 // 空
    setStatus("正在读取 " + entries.length + " 个文件…");     // 状态
    for (const entry of entries) {
        try {
            const img = await decodeEntry(entry);                // 解码
            const thumb = makeThumb(img);                        // 缩略图
            state.files.push({name: entry.name, path: entry.path, img, thumb}); // 保存
            addRecent(entry.name);                               // 最近
        } catch (e) {
            toast("无法打开：" + entry.name);                     // 提示
        }
    }
    drawFilmstrip();                                         // 胶片条
    if (state.index < 0 && state.files.length) selectIndex(0); // 自动打开第一张
    setStatus("共 " + state.files.length + " 张");            // 状态
}

// 生成缩略图。
function makeThumb(img) {
    const c = document.createElement("canvas");              // 画布
    const scale = Math.min(1, 120 / Math.max(img.width, img.height)); // 比例
    c.width = Math.max(1, Math.round(img.width * scale));     // 宽
    c.height = Math.max(1, Math.round(img.height * scale));   // 高
    c.getContext("2d").drawImage(img, 0, 0, c.width, c.height); // 绘制
    return c;                                                 // 返回
}

// 最近文件。
function addRecent(name) {
    const list = JSON.parse(localStorage.getItem("xu_recent") || "[]"); // 读
    const next = [name].concat(list.filter((x) => x !== name)).slice(0, 12); // 去重前 12
    localStorage.setItem("xu_recent", JSON.stringify(next));    // 保存
}

// 选择第 index 张。
function selectIndex(i) {
    if (i < 0 || i >= state.files.length) return;            // 越界
    state.index = i;                                         // 记录
    state.img = state.files[i].img;                          // 原图
    $("emptyHint").style.display = "none";                   // 隐藏提示
    drawFilmstrip();                                         // 刷新胶片条
    fitViewer();                                             // 适应
    renderNow();                                             // 渲染
    setStatus("已打开 " + state.files[i].name + "（" + state.img.width + "×" + state.img.height + "）"); // 状态
}

// 从剪贴板粘贴。
async function pasteClipboard() {
    try {
        const items = await navigator.clipboard.read();        // 读取
        for (const item of items) {
            for (const type of item.types) {
                if (type.startsWith("image/")) {
                    const blob = await item.getType(type);           // 图片
                    const url = URL.createObjectURL(blob);            // URL
                    const img = await loadImage(url);                 // 加载
                    URL.revokeObjectURL(url);                        // 释放
                    const b64 = arrayBufferToBase64(await blob.arrayBuffer()); // base64
                    await loadEntries([{
                        name: "clipboard.png",
                        path: "clipboard",
                        dataUrl: "data:image/png;base64," + b64
                    }]); // 走统一入口
                    return;                                          // 完成
                }
            }
        }
        toast("剪贴板里没有图片");                              // 没找到
    } catch (e) {
        toast("剪贴板读取失败：" + e.message);
    }     // 失败
}

// ------------------------------ 渲染 ----------------------------------------

// 几何变换：裁剪 → 旋转/翻转/校正。maxEdge 控制加速。
function buildGeometry(maxEdge) {
    const img = state.img;                                   // 原图
    const p = state.params;                                  // 参数
    if (!img) return null;                                   // 防空
    const cx = p.cropEnabled ? clamp(p.cropX, 0, 0.999) : 0; // 左
    const cy = p.cropEnabled ? clamp(p.cropY, 0, 0.999) : 0; // 上
    const cw = p.cropEnabled ? clamp(p.cropW, 0.01, 1 - cx) : 1; // 宽
    const ch = p.cropEnabled ? clamp(p.cropH, 0.01, 1 - cy) : 1; // 高
    const sw = Math.max(1, Math.floor(cw * img.width));      // 源宽
    const sh = Math.max(1, Math.floor(ch * img.height));     // 源高
    const sx = Math.floor(cx * img.width);                   // 源 x
    const sy = Math.floor(cy * img.height);                  // 源 y
    const limit = maxEdge || state.previewEdge;              // 长边限制
    const scale = Math.min(1, limit / Math.max(sw, sh));     // 缩放
    const pw = Math.max(1, Math.round(sw * scale));          // 预览宽
    const ph = Math.max(1, Math.round(sh * scale));          // 预览高
    const odd = Math.abs(p.quarterTurns) % 2 === 1;          // 是否奇数次 90°
    const gw = odd ? ph : pw, gh = odd ? pw : ph;            // 目标
    const c = document.createElement("canvas");              // 画布
    c.width = gw;
    c.height = gh;                             // 尺寸
    const g = c.getContext("2d", {willReadFrequently: true}); // 上下文
    g.clearRect(0, 0, gw, gh);                               // 清空
    g.save();                                                // 保存
    g.translate(gw / 2, gh / 2);                             // 中心
    g.rotate(((-p.straighten) + p.quarterTurns * 90) * Math.PI / 180); // 旋转
    g.scale(p.flipH ? -1 : 1, p.flipV ? -1 : 1);             // 翻转
    g.imageSmoothingQuality = "high";                        // 质量
    g.drawImage(img, sx, sy, sw, sh, -pw / 2, -ph / 2, pw, ph); // 绘制
    g.restore();                                             // 恢复
    return {canvas: c, w: gw, h: gh};                      // 返回
}

// 安排渲染（防抖 90ms）。
function scheduleRender() {
    if (state.renderTimer) clearTimeout(state.renderTimer);  // 清旧
    state.renderTimer = setTimeout(renderNow, 90);           // 安排
}

// 立即渲染。
function renderNow() {
    if (!state.img) return;                                  // 防空
    const t0 = performance.now();                            // 计时
    const geo = buildGeometry();                             // 几何
    if (!geo) return;
    const gctx = geo.canvas.getContext("2d", {willReadFrequently: true}); // 上下文
    const orig = gctx.getImageData(0, 0, geo.w, geo.h);      // 原像素
    state.origData = orig;                                   // 保存
    state.geoW = geo.w;
    state.geoH = geo.h;                  // 尺寸
    state.origCanvas = geo.canvas;                           // 原图画布
    const out = core.processImageData(orig.data, geo.w, geo.h, state.params); // 算法
    const outData = new ImageData(new Uint8ClampedArray(out), geo.w, geo.h); // 包装
    state.procData = outData;                                // 保存
    const pc = document.createElement("canvas");             // 结果画布
    pc.width = geo.w;
    pc.height = geo.h;                     // 尺寸
    const pctx = pc.getContext("2d");                        // 上下文
    pctx.putImageData(outData, 0, 0);                        // 写像素
    drawWatermark(pctx, geo.w, geo.h);                       // 水印
    if (state.params.faceEnhance) applyFaceEnhance(pctx, geo.w, geo.h); // 人脸增强
    state.procCanvas = pc;                                   // 保存
    drawViewer();                                            // 显示
    drawHistogram(out, geo.w, geo.h);                        // 直方图
    drawCurve();                                             // 曲线
    const ms = Math.round(performance.now() - t0);           // 耗时
    setStatus("渲染 " + ms + " ms · " + geo.w + "×" + geo.h + " · 胶片：" + filmName(state.params.filmStock)); // 状态
    updateInfo();                                            // 信息
    saveSettings();                                          // 保存
}

// 胶片名。
function filmName(id) {
    const f = core.FILMS.find((x) => x.id === id);
    return f ? f.name : "无";
}

// 查看器：适应窗口。
function fitViewer() {
    if (!state.procCanvas) return;                           // 防空
    const wrap = $("viewerWrap");                            // 容器
    const fit = Math.min((wrap.clientWidth - 24) / state.geoW, (wrap.clientHeight - 24) / state.geoH); // 比例
    state.zoom = clamp(fit, 0.02, 20);                       // 缩放
    centerViewer();                                          // 居中
    drawViewer();                                            // 重绘
}

// 居中。
function centerViewer() {
    const wrap = $("viewerWrap");                            // 容器
    state.ox = (wrap.clientWidth - state.geoW * state.zoom) / 2; // 偏移
    state.oy = (wrap.clientHeight - state.geoH * state.zoom) / 2;
}

// 绘制查看器。
function drawViewer() {
    const wrap = $("viewerWrap");                            // 容器
    const canvas = $("viewer");                              // 画布
    const dpr = window.devicePixelRatio || 1;                // 高分屏
    if (canvas.width !== Math.floor(wrap.clientWidth * dpr) || canvas.height !== Math.floor(wrap.clientHeight * dpr)) {
        canvas.width = Math.floor(wrap.clientWidth * dpr);     // 宽
        canvas.height = Math.floor(wrap.clientHeight * dpr);   // 高
    }
    canvas.style.width = wrap.clientWidth + "px";            // CSS 宽
    canvas.style.height = wrap.clientHeight + "px";          // CSS 高
    const ctx = canvas.getContext("2d");                     // 上下文
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);                  // 缩放
    ctx.clearRect(0, 0, wrap.clientWidth, wrap.clientHeight); // 清空
    if (!state.procCanvas) return;                           // 无图
    const w = state.geoW * state.zoom, h = state.geoH * state.zoom; // 目标尺寸
    ctx.imageSmoothingEnabled = state.zoom < 1;              // 放大不糊
    if (state.compare && state.origCanvas) {                 // 对比分屏
        const split = state.ox + w / 2;                        // 分界
        ctx.save();
        ctx.beginPath();
        ctx.rect(state.ox, state.oy, w / 2, h);
        ctx.clip(); // 左半
        ctx.drawImage(state.origCanvas, state.ox, state.oy, w, h); // 原图
        ctx.restore();
        ctx.save();
        ctx.beginPath();
        ctx.rect(split, state.oy, w / 2, h);
        ctx.clip(); // 右半
        ctx.drawImage(state.procCanvas, state.ox, state.oy, w, h); // 效果
        ctx.restore();
        ctx.strokeStyle = "rgba(255,255,255,0.8)";
        ctx.beginPath();
        ctx.moveTo(split, state.oy);
        ctx.lineTo(split, state.oy + h);
        ctx.stroke(); // 分界线
    } else {
        ctx.drawImage(state.procCanvas, state.ox, state.oy, w, h); // 普通
    }
}

// 水印：在结果画布上绘制文字。
function drawWatermark(ctx, w, h) {
    const p = state.params;                                   // 参数
    if (!p.wmEnabled || !p.wmText) return;                    // 无内容
    const shortEdge = Math.max(1, Math.min(w, h));            // 短边
    const margin = (p.wmMargin / 100) * shortEdge;             // 边距
    const fontPx = Math.max(8, (shortEdge * p.wmSize) / 100);  // 字号
    const alpha = clamp(p.wmOpacity / 100, 0, 1);              // 透明度
    ctx.save();                                                // 保存
    ctx.font = "bold " + fontPx + "px 'Microsoft YaHei', sans-serif"; // 字体
    ctx.fillStyle = "rgba(255,255,255," + alpha + ")";         // 白字
    ctx.textBaseline = "top";                                  // 基线
    const tw = ctx.measureText(p.wmText).width;                // 文字宽
    const th = fontPx;                                         // 文字高
    if (p.wmTile) {                                            // 平铺
        const stepX = tw + shortEdge / 18;                       // 横步长
        const stepY = fontPx * 3;                                // 纵步长
        const span = Math.hypot(w, h);                           // 对角线
        ctx.translate(w / 2, h / 2);                             // 中心
        ctx.rotate((p.wmRotation * Math.PI) / 180);              // 旋转
        for (let y = -span; y <= span; y += stepY) for (let x = -span; x <= span; x += stepX) ctx.fillText(p.wmText, x, y); // 铺满
    } else {                                                   // 单点
        let x = margin, y = margin;                              // 初始
        const pos = clamp(p.wmPosition | 0, 0, 8);               // 位置
        if (pos === 1 || pos === 4 || pos === 7) x = (w - tw) / 2; // 居中
        else if (pos === 2 || pos === 5 || pos === 8) x = w - tw - margin; // 靠右
        if (pos === 3 || pos === 4 || pos === 5) y = (h - th) / 2; // 垂直居中
        else if (pos === 6 || pos === 7 || pos === 8) y = h - th - margin; // 靠下
        ctx.translate(x + tw / 2, y + th / 2);                   // 中心
        ctx.rotate((p.wmRotation * Math.PI) / 180);              // 旋转
        ctx.fillText(p.wmText, -tw / 2, -th / 2);                // 绘制
    }
    ctx.restore();                                             // 恢复
}

// 人脸定位与增强。
function detectFace(show) {
    if (!state.origData) return null;                          // 无图
    const {data} = state.origData;                           // 像素
    const w = state.geoW, h = state.geoH;                      // 尺寸
    const step = Math.max(2, Math.floor(Math.min(w, h) / 120)); // 采样步长
    let minX = w, minY = h, maxX = 0, maxY = 0, count = 0;     // 边界
    for (let y = 0; y < h; y += step) for (let x = 0; x < w; x += step) {
        const o = (y * w + x) * 4;                               // 偏移
        const r = data[o], g = data[o + 1], b = data[o + 2];     // RGB
        const cb = 128 - 0.168736 * r - 0.331264 * g + 0.5 * b;  // YCbCr
        const cr = 128 + 0.5 * r - 0.418688 * g - 0.081312 * b;
        if (cb >= 77 && cb <= 127 && cr >= 133 && cr <= 173 && r > 60 && g > 30) { // 肤色
            minX = Math.min(minX, x);
            maxX = Math.max(maxX, x);     // 更新
            minY = Math.min(minY, y);
            maxY = Math.max(maxY, y);
            count++;
        }
    }
    if (count < 10) {
        state.faceRect = null;
        if (show) toast("未检测到可信人脸");
        return null;
    } // 没找到
    const rect = {x: minX, y: minY, w: maxX - minX + 1, h: maxY - minY + 1}; // 区域
    state.faceRect = rect;                                     // 保存
    if (show) toast("人脸区域：" + rect.x + "," + rect.y + " " + rect.w + "×" + rect.h); // 提示
    return rect;                                               // 返回
}

// 人脸增强：区域轻微模糊、提亮，再混回。
function applyFaceEnhance(ctx, w, h) {
    const rect = state.faceRect || detectFace(false);          // 检测
    if (!rect || rect.w < 6 || rect.h < 6) return;             // 无效
    const tmp = document.createElement("canvas");              // 临时
    tmp.width = rect.w;
    tmp.height = rect.h;                   // 尺寸
    const tctx = tmp.getContext("2d");                         // 上下文
    tctx.drawImage(ctx.canvas, rect.x, rect.y, rect.w, rect.h, 0, 0, rect.w, rect.h); // 取区域
    ctx.save();                                                // 保存
    ctx.globalAlpha = 0.35;                                    // 混合
    ctx.filter = "brightness(1.08) blur(2px)";                 // 提亮柔化
    ctx.drawImage(tmp, rect.x, rect.y);                        // 绘制
    ctx.restore();                                             // 恢复
}

// 直方图。
function drawHistogram(data, w, h) {
    const canvas = $("hist");                                  // 画布
    const dpr = window.devicePixelRatio || 1;                  // 高分屏
    const cw = canvas.clientWidth || 280, ch = canvas.clientHeight || 120; // 尺寸
    if (canvas.width !== Math.floor(cw * dpr)) {
        canvas.width = Math.floor(cw * dpr);
        canvas.height = Math.floor(ch * dpr);
    } // 设定
    const ctx = canvas.getContext("2d");                       // 上下文
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);                    // 缩放
    ctx.fillStyle = "#0d1118";
    ctx.fillRect(0, 0, cw, ch);     // 背景
    const hist = core.histogram(data, w, h);                    // 统计
    let max = 1;                                               // 最大
    for (let i = 0; i < 256; i++) max = Math.max(max, hist.r[i], hist.g[i], hist.b[i]); // 归一
    const draw = (arr, color) => {                             // 画一条
        ctx.beginPath();
        ctx.strokeStyle = color;
        ctx.lineWidth = 1.4; // 样式
        for (let x = 0; x < cw; x++) {
            const idx = Math.floor((x / cw) * 255);                // 桶
            const y = ch - (arr[idx] / max) * (ch - 4) - 2;        // 高度
            if (x === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);  // 连线
        }
        ctx.stroke();                                            // 描边
    };
    draw(hist.r, "rgba(255,90,90,0.85)");                      // 红
    draw(hist.g, "rgba(90,240,120,0.85)");                     // 绿
    draw(hist.b, "rgba(100,160,255,0.85)");                    // 蓝
}

// ------------------------------ 曲线编辑器 --------------------------------

// 当前通道的点数组。
function curvePoints() {
    if (state.curveChannel === 1) return state.params.curveRed; // 红
    if (state.curveChannel === 2) return state.params.curveGreen; // 绿
    if (state.curveChannel === 3) return state.params.curveBlue;  // 蓝
    return state.params.curve;                                    // 主
}

// 屏幕 ↔ 归一坐标。
function curveToScreen(x, y, w, h) {
    return [8 + x * (w - 16), 8 + (1 - y) * (h - 16)];
}

function curveToUnit(px, py, w, h) {
    return [(px - 8) / (w - 16), 1 - (py - 8) / (h - 16)];
}

// 绘制曲线。
function drawCurve() {
    const canvas = $("curve");                                  // 画布
    const dpr = window.devicePixelRatio || 1;                   // 高分屏
    const cw = canvas.clientWidth || 280, ch = canvas.clientHeight || 190; // 尺寸
    if (canvas.width !== Math.floor(cw * dpr)) {
        canvas.width = Math.floor(cw * dpr);
        canvas.height = Math.floor(ch * dpr);
    } // 设定
    const ctx = canvas.getContext("2d");                        // 上下文
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);                     // 缩放
    ctx.fillStyle = "#0d1118";
    ctx.fillRect(0, 0, cw, ch);      // 背景
    ctx.strokeStyle = "rgba(255,255,255,0.18)";                 // 网格
    for (let i = 0; i <= 4; i++) {
        const x = 8 + (i * (cw - 16)) / 4, y = 8 + (i * (ch - 16)) / 4;
        ctx.beginPath();
        ctx.moveTo(x, 8);
        ctx.lineTo(x, ch - 8);
        ctx.stroke(); // 竖线
        ctx.beginPath();
        ctx.moveTo(8, y);
        ctx.lineTo(cw - 8, y);
        ctx.stroke(); // 横线
    }
    const pts = curvePoints();                                  // 点
    const color = state.curveChannel === 1 ? "#ff5a5a" : state.curveChannel === 2 ? "#5af078" : state.curveChannel === 3 ? "#64a0ff" : "#ffffff"; // 颜色
    ctx.strokeStyle = color;
    ctx.lineWidth = 1.6;               // 样式
    ctx.beginPath();                                            // 曲线
    for (let i = 0; i <= 128; i++) {
        const x = i / 128;                                        // 输入
        const y = core.sampleCurve(pts, x);                       // 输出
        const [sx, sy] = curveToScreen(x, y, cw, ch);             // 屏幕
        if (i === 0) ctx.moveTo(sx, sy); else ctx.lineTo(sx, sy);// 连线
    }
    ctx.stroke();                                               // 描边
    ctx.fillStyle = "#fff";                                     // 点
    pts.forEach((p) => {
        const [sx, sy] = curveToScreen(p[0], p[1], cw, ch);
        ctx.beginPath();
        ctx.arc(sx, sy, 3, 0, Math.PI * 2);
        ctx.fill();
    }); // 画点
    ctx.fillStyle = "rgba(255,255,255,0.65)";
    ctx.font = "11px sans-serif";
    ctx.fillText(["RGB", "R", "G", "B"][state.curveChannel], 12, 16); // 通道名
}

// 曲线鼠标事件。
function bindCurve() {
    const canvas = $("curve");                                  // 画布
    const hit = (mx, my) => {
        const cw = canvas.clientWidth, ch = canvas.clientHeight;  // 尺寸
        const pts = curvePoints();                                // 点
        for (let i = 0; i < pts.length; i++) {
            const [sx, sy] = curveToScreen(pts[i][0], pts[i][1], cw, ch); // 屏幕
            if (Math.abs(sx - mx) <= 7 && Math.abs(sy - my) <= 7) return i; // 命中
        }
        return -1;                                                // 未命中
    };
    canvas.addEventListener("contextmenu", (e) => e.preventDefault()); // 禁止右键菜单
    canvas.addEventListener("mousedown", (e) => {
        const rect = canvas.getBoundingClientRect();              // 位置
        const mx = e.clientX - rect.left, my = e.clientY - rect.top; // 坐标
        const pts = curvePoints();                                // 点
        const idx = hit(mx, my);                                  // 命中
        if (e.button === 2) {                                     // 右键删除
            if (idx > 0 && idx < pts.length - 1) {
                pts.splice(idx, 1);
                state.params.curveEnabled = true;
                pushUndo();
                renderNow();
            } // 删除
            return;
        }
        if (idx >= 0) {
            state.curveDrag = idx;
            return;
        }          // 开始拖
        const [x, y] = curveToUnit(mx, my, canvas.clientWidth, canvas.clientHeight); // 归一
        pts.push([clamp(x, 0, 1), clamp(y, 0, 1)]);                // 新增
        pts.sort((a, b) => a[0] - b[0]);                          // 排序
        state.curveDrag = hit(mx, my);                            // 选中
        state.params.curveEnabled = true;                         // 启用
        pushUndo();
        renderNow();                                  // 渲染
    });
    canvas.addEventListener("mousemove", (e) => {
        if (state.curveDrag < 0) return;                          // 没在拖
        const rect = canvas.getBoundingClientRect();              // 位置
        const [x, y] = curveToUnit(e.clientX - rect.left, e.clientY - rect.top, canvas.clientWidth, canvas.clientHeight); // 归一
        const pts = curvePoints();                                // 点
        const i = state.curveDrag;                                // 索引
        let nx = clamp(x, 0, 1), ny = clamp(y, 0, 1);             // 钳制
        if (i === 0) nx = 0; else if (i === pts.length - 1) nx = 1; // 端点固定 x
        else nx = clamp(nx, pts[i - 1][0] + 0.005, pts[i + 1][0] - 0.005); // 保持顺序
        pts[i][0] = nx;
        pts[i][1] = ny;                            // 更新
        state.params.curveEnabled = true;                         // 启用
        drawCurve();
        scheduleRender();                            // 重绘
    });
    window.addEventListener("mouseup", () => {
        state.curveDrag = -1;
    }); // 松开
}

// ------------------------------ 查看器交互 --------------------------------

function bindViewer() {
    const wrap = $("viewerWrap");                               // 容器
    let panning = false, px = 0, py = 0;                         // 平移
    wrap.addEventListener("wheel", (e) => {
        if (!state.procCanvas) return;                            // 无图
        e.preventDefault();                                        // 阻止滚动
        const rect = wrap.getBoundingClientRect();                 // 位置
        const mx = e.clientX - rect.left, my = e.clientY - rect.top; // 鼠标
        const old = state.zoom;                                   // 旧缩放
        state.zoom = clamp(state.zoom * (e.deltaY > 0 ? 1 / 1.15 : 1.15), 0.02, 40); // 新缩放
        state.ox = mx - (mx - state.ox) * (state.zoom / old);      // 保持鼠标点
        state.oy = my - (my - state.oy) * (state.zoom / old);
        drawViewer();                                              // 重绘
    }, {passive: false});
    wrap.addEventListener("mousedown", (e) => {
        if (state.pickMode) {
            pickWhiteBalance(e);
            return;
        }       // 吸管
        panning = true;
        px = e.clientX;
        py = e.clientY;
        wrap.style.cursor = "grabbing"; // 开始平移
    });
    wrap.addEventListener("mousemove", (e) => {
        if (!panning) return;                                      // 没在拖
        state.ox += e.clientX - px;
        state.oy += e.clientY - py;    // 平移
        px = e.clientX;
        py = e.clientY;                            // 更新
        drawViewer();                                              // 重绘
    });
    window.addEventListener("mouseup", () => {
        panning = false;
        wrap.style.cursor = state.pickMode ? "crosshair" : "default";
    }); // 松开
    window.addEventListener("resize", () => {
        drawViewer();
        drawHistogram(state.procData ? state.procData.data : new Uint8ClampedArray(0), state.geoW, state.geoH);
        drawCurve();
    }); // 尺寸变化
}

// 吸管白平衡。
function pickWhiteBalance(e) {
    if (!state.origData) return;                                 // 无图
    const wrap = $("viewerWrap");                                // 容器
    const rect = wrap.getBoundingClientRect();                   // 位置
    const ix = (e.clientX - rect.left - state.ox) / state.zoom;  // 图坐标
    const iy = (e.clientY - rect.top - state.oy) / state.zoom;
    if (ix < 0 || iy < 0 || ix >= state.geoW || iy >= state.geoH) return; // 图外
    const o = (Math.floor(iy) * state.geoW + Math.floor(ix)) * 4; // 偏移
    const r = state.origData.data[o], g = state.origData.data[o + 1], b = state.origData.data[o + 2]; // RGB
    const target = (r + g + b) / 3;                              // 目标灰
    if (target < 10) {
        toast("取样过暗，换一个中性区域");
        return;
    } // 太暗
    pushUndo();                                                  // 撤销
    state.params.wbEnabled = true;                               // 打开
    state.params.wbShiftR = clamp(Math.log(Math.max(1, target) / Math.max(1, r)) * 100, -100, 100); // 红
    state.params.wbShiftG = clamp(Math.log(Math.max(1, target) / Math.max(1, g)) * 100, -100, 100); // 绿
    state.params.wbShiftB = clamp(Math.log(Math.max(1, target) / Math.max(1, b)) * 100, -100, 100); // 蓝
    buildPanel();
    renderNow();                                   // 刷新
    toast("吸管白平衡：RGB(" + r + "," + g + "," + b + ")");      // 提示
}

// ------------------------------ 撤销/重做 ----------------------------------

function pushUndo() {
    const now = Date.now();                                      // 当前
    if (now - state.lastUndo < 500) return;                      // 500ms 合并
    state.undo.push(cloneParams(state.params));                  // 入栈
    while (state.undo.length > state.undoDepth) state.undo.shift(); // 限制
    state.redo = [];                                             // 清重做
    state.lastUndo = now;                                        // 记录
}

function undo() {
    if (!state.undo.length) return toast("没有可撤销的操作");      // 空
    state.redo.push(cloneParams(state.params));                  // 当前进重做
    state.params = state.undo.pop();                             // 取上一个
    buildPanel();
    renderNow();                                   // 应用
    toast("已撤销");                                             // 提示
}

function redo() {
    if (!state.redo.length) return toast("没有可重做的操作");      // 空
    state.undo.push(cloneParams(state.params));                  // 当前进撤销
    state.params = state.redo.pop();                             // 取重做
    buildPanel();
    renderNow();                                   // 应用
    toast("已重做");                                             // 提示
}

function resetAll() {
    pushUndo();                                                  // 记
    state.params = core.defaultParams();                         // 默认
    buildPanel();
    renderNow();
    toast("已重置全部参数");            // 应用
}

function rotateLeft() {
    pushUndo();
    state.params.quarterTurns = (state.params.quarterTurns + 3) % 4;
    renderNow();
}

function rotateRight() {
    pushUndo();
    state.params.quarterTurns = (state.params.quarterTurns + 1) % 4;
    renderNow();
}

// 自动白平衡。
function autoWhiteBalance() {
    if (!state.origData) return toast("请先打开图片");             // 校验
    const {data} = state.origData;
    const n = state.geoW * state.geoH; // 像素
    let sr = 0, sg = 0, sb = 0, count = 0;                        // 累加
    const step = Math.max(1, Math.floor(Math.sqrt(n / 20000)));    // 采样
    for (let i = 0; i < n; i += step) {
        const o = i * 4;
        const l = core.luma709(data[o], data[o + 1], data[o + 2]);   // 亮度
        if (l < 20 || l > 240) continue;                             // 排除极值
        sr += data[o];
        sg += data[o + 1];
        sb += data[o + 2];
        count++;
    }
    if (!count) return toast("画面过暗或过亮，无法测光");           // 无样本
    const ar = sr / count, ag = sg / count, ab = sb / count;       // 平均
    const gray = (ar + ag + ab) / 3;                               // 目标
    pushUndo();                                                    // 撤销
    state.params.wbEnabled = true;                                 // 打开
    state.params.wbShiftR = clamp(Math.log(gray / Math.max(1, ar)) * 100, -100, 100); // 红
    state.params.wbShiftG = clamp(Math.log(gray / Math.max(1, ag)) * 100, -100, 100); // 绿
    state.params.wbShiftB = clamp(Math.log(gray / Math.max(1, ab)) * 100, -100, 100); // 蓝
    buildPanel();
    renderNow();
    toast("灰世界自动白平衡完成");        // 应用
}

// ------------------------------ 预设 ----------------------------------------

// 全部预设：内置 + 用户。
function allPresets() {
    const user = JSON.parse(localStorage.getItem("xu_presets") || "[]"); // 用户
    return core.PRESETS.map((p) => ({name: p.name, builtin: true, p: p.p})).concat(user.map((u) => ({
        name: u.name,
        builtin: false,
        p: u.p
    }))); // 合并
}

// 套用预设。
function applyPreset(preset) {
    pushUndo();                                                  // 撤销
    const base = core.defaultParams();                           // 默认
    const merged = Object.assign(base, JSON.parse(JSON.stringify(preset.p))); // 合并
    merged.wmEnabled = state.params.wmEnabled;
    merged.wmText = state.params.wmText; // 保留水印
    state.params = merged;                                       // 应用
    buildPanel();
    renderNow();
    toast("已套用预设：" + preset.name); // 提示
}

// 保存预设。
function savePreset() {
    const name = prompt("预设名称", "我的预设");                  // 输入
    if (!name) return;                                           // 取消
    const user = JSON.parse(localStorage.getItem("xu_presets") || "[]"); // 读
    const next = user.filter((u) => u.name !== name);             // 去重
    next.push({name, p: cloneParams(state.params)});            // 追加
    localStorage.setItem("xu_presets", JSON.stringify(next));     // 保存
    buildPanel();
    toast("已保存预设：" + name);                    // 提示
}

// 删除预设。
function deletePreset() {
    const name = prompt("要删除的用户预设名称");                  // 输入
    if (!name) return;                                           // 取消
    const user = JSON.parse(localStorage.getItem("xu_presets") || "[]"); // 读
    const next = user.filter((u) => u.name !== name);             // 过滤
    localStorage.setItem("xu_presets", JSON.stringify(next));     // 保存
    buildPanel();
    toast("已删除预设：" + name);                    // 提示
}

// 导出预设。
async function exportPreset() {
    const name = prompt("导出预设名称", "我的预设");              // 输入
    if (!name) return;                                           // 取消
    const text = JSON.stringify({name, author: "徐某", params: state.params}, null, 2); // JSON
    await window.xuApi.saveFile({defaultName: name + ".json", text, filterName: "预设 JSON", filterExt: "json"}); // 保存
    toast("已导出预设");                                          // 提示
}

// ------------------------------ 导出 ----------------------------------------

// 显示导出对话框。
function showExport() {
    if (!state.img) return toast("请先打开图片");                  // 校验
    $("exportModal").classList.remove("hidden");                 // 显示
}

// 绑定导出对话框。
function bindExportModal() {
    $("expQuality").oninput = () => {
        $("expQualityVal").textContent = $("expQuality").value;
    }; // 质量显示
    $("expCancel").onclick = () => $("exportModal").classList.add("hidden"); // 取消
    $("expOk").onclick = async () => {
        await exportCurrent();
    }; // 导出
}

// 文件名模板。
function buildFileName(pattern, index) {
    const name = state.files[state.index] ? state.files[state.index].name.replace(/\.[^.]+$/, "") : "image"; // 原名
    const film = state.params.filmStock;                          // 胶片
    const d = new Date();                                         // 时间
    return (pattern || "%name%")
        .replace(/%name%/g, name)
        .replace(/%film%/g, film)
        .replace(/%paper%/g, state.params.printStock)
        .replace(/%date%/g, d.toISOString().slice(0, 10).replace(/-/g, ""))
        .replace(/%time%/g, d.toTimeString().slice(0, 8).replace(/:/g, ""))
        .replace(/%index%/g, String(index + 1).padStart(4, "0"));
}

// 渲染到指定长边（导出/批量共用）。
function renderToCanvas(maxEdge) {
    const geo = buildGeometry(maxEdge);                           // 几何
    if (!geo) return null;
    const gctx = geo.canvas.getContext("2d", {willReadFrequently: true}); // 上下文
    const orig = gctx.getImageData(0, 0, geo.w, geo.h);           // 像素
    const out = core.processImageData(orig.data, geo.w, geo.h, state.params); // 处理
    const canvas = document.createElement("canvas");              // 结果画布
    canvas.width = geo.w;
    canvas.height = geo.h;                  // 尺寸
    const ctx = canvas.getContext("2d");                          // 上下文
    ctx.putImageData(new ImageData(new Uint8ClampedArray(out), geo.w, geo.h), 0, 0); // 写
    drawWatermark(ctx, geo.w, geo.h);                             // 水印
    if (state.params.faceEnhance) {
        state.origData = orig;
        applyFaceEnhance(ctx, geo.w, geo.h);
    } // 人脸
    return {canvas, data: out, w: geo.w, h: geo.h};             // 返回
}

// 导出当前图片。
async function exportCurrent() {
    $("exportModal").classList.add("hidden");                    // 关对话框
    setStatus("正在全尺寸渲染…");                                  // 状态
    await new Promise((r) => setTimeout(r, 30));                  // 让 UI 刷新
    const format = $("expFormat").value;                          // 格式
    const quality = Number($("expQuality").value) / 100;          // 质量
    const edge = Number($("expEdge").value) || 0;                 // 长边
    const sixteen = $("exp16").checked;                           // 16 位
    const pattern = $("expPattern").value;                        // 模板
    const result = renderToCanvas(edge || Math.max(state.img.width, state.img.height)); // 渲染
    if (!result) return;                                          // 失败
    const name = buildFileName(pattern, state.index) + "." + format; // 文件名
    const payload = encodeResult(result, format, quality, sixteen); // 编码
    const saved = await window.xuApi.saveFile({
        defaultName: name,
        dataUrl: payload,
        filterName: format.toUpperCase(),
        filterExt: format
    }); // 保存
    if (saved && saved.ok) {
        setStatus("已导出 " + saved.path);
        toast("导出完成");
    } else setStatus("已取消导出"); // 状态
    if ($("expLut").checked) await exportLut();                    // LUT
}

// 编码为 dataURL。
function encodeResult(result, format, quality, sixteen) {
    if (format === "jpg" || format === "jpeg") return result.canvas.toDataURL("image/jpeg", quality); // JPEG
    if (format === "png") return result.canvas.toDataURL("image/png");                               // PNG
    if (format === "bmp") return "data:image/bmp;base64," + bytesToBase64(encodeBMP(result.data, result.w, result.h)); // BMP
    if (format === "tif" || format === "tiff") return "data:image/tiff;base64," + bytesToBase64(encodeTIFF(result.data, result.w, result.h, sixteen ? 16 : 8)); // TIFF
    return result.canvas.toDataURL("image/png");                                                     // 默认 PNG
}

// Uint8Array → base64。
function bytesToBase64(bytes) {
    let binary = "";                                             // 结果
    const chunk = 0x8000;                                        // 块
    for (let i = 0; i < bytes.length; i += chunk) binary += String.fromCharCode.apply(null, bytes.subarray(i, i + chunk)); // 拼接
    return btoa(binary);                                         // 返回
}

// 手写 BMP（24 位，自底向上）。
function encodeBMP(rgba, w, h) {
    const rowSize = Math.floor((24 * w + 31) / 32) * 4;          // 行字节
    const pixelSize = rowSize * h;                               // 像素区
    const fileSize = 54 + pixelSize;                             // 文件大小
    const buf = new Uint8Array(fileSize);                        // 缓冲
    const dv = new DataView(buf.buffer);                         // 视图
    buf[0] = 0x42;
    buf[1] = 0x4D;                                // "BM"
    dv.setUint32(2, fileSize, true);                             // 文件大小
    dv.setUint32(10, 54, true);                                  // 数据偏移
    dv.setUint32(14, 40, true);                                  // DIB 头大小
    dv.setInt32(18, w, true);                                    // 宽
    dv.setInt32(22, h, true);                                    // 高（正=自底向上）
    dv.setUint16(26, 1, true);                                   // 平面
    dv.setUint16(28, 24, true);                                  // 位深
    dv.setUint32(34, pixelSize, true);                           // 像素字节
    for (let y = 0; y < h; y++) {
        const srcRow = (h - 1 - y) * w;                            // 源行（翻转）
        let off = 54 + y * rowSize;                                // 目标偏移
        for (let x = 0; x < w; x++) {
            const o = (srcRow + x) * 4;                              // 源偏移
            buf[off++] = rgba[o + 2];
            buf[off++] = rgba[o + 1];
            buf[off++] = rgba[o]; // BGR
        }
    }
    return buf;                                                  // 返回
}

// 手写未压缩 TIFF（8/16 位 RGB，小端）。
function encodeTIFF(rgba, w, h, bits) {
    const bps = bits === 16 ? 2 : 1;                             // 每样本字节
    const dataSize = w * h * 3 * bps;                            // 数据字节
    const entries = 11;                                          // IFD 条目
    const ifdOffset = 8;                                         // IFD 偏移
    const extra = ifdOffset + 2 + entries * 12 + 4;              // 附加区
    const bitsOffset = extra;                                    // BitsPerSample
    const stripOffset = bitsOffset + 6;                          // 数据
    const total = stripOffset + dataSize;                        // 总大小
    const buf = new Uint8Array(total);                           // 缓冲
    const dv = new DataView(buf.buffer);                         // 视图
    buf[0] = 0x49;
    buf[1] = 0x49;                                // 小端
    dv.setUint16(2, 42, true);                                   // 魔数
    dv.setUint32(4, ifdOffset, true);                            // IFD 偏移
    dv.setUint16(ifdOffset, entries, true);                      // 条目数
    let off = ifdOffset + 2;                                     // 游标
    const entry = (tag, type, count, value) => {
        dv.setUint16(off, tag, true);
        dv.setUint16(off + 2, type, true);
        dv.setUint32(off + 4, count, true);
        dv.setUint32(off + 8, value, true);
        off += 12;
    }; // 写条目
    entry(256, 4, 1, w);
    entry(257, 4, 1, h);
    entry(258, 3, 3, bitsOffset);
    entry(259, 3, 1, 1);
    entry(262, 3, 1, 2); // 基础
    entry(273, 4, 1, stripOffset);
    entry(277, 3, 1, 3);
    entry(278, 4, 1, h);
    entry(279, 4, 1, dataSize);
    entry(284, 3, 1, 1);
    entry(274, 3, 1, 1); // 其余
    dv.setUint32(off, 0, true);                                  // 下一个 IFD
    dv.setUint16(bitsOffset, bits, true);
    dv.setUint16(bitsOffset + 2, bits, true);
    dv.setUint16(bitsOffset + 4, bits, true); // 位深
    let p = stripOffset;                                         // 像素游标
    for (let i = 0; i < w * h; i++) {
        const o = i * 4;                                           // 源偏移
        if (bits === 16) {
            dv.setUint16(p, rgba[o] * 257, true);
            dv.setUint16(p + 2, rgba[o + 1] * 257, true);
            dv.setUint16(p + 4, rgba[o + 2] * 257, true);
            p += 6; // 16 位
        } else {
            buf[p++] = rgba[o];
            buf[p++] = rgba[o + 1];
            buf[p++] = rgba[o + 2]; // 8 位
        }
    }
    return buf;                                                  // 返回
}

// 导出 33³ LUT。
async function exportLut() {
    setStatus("正在烘焙 33³ LUT…");                               // 状态
    await new Promise((r) => setTimeout(r, 30));                  // 让 UI 刷新
    const n = 33;                                                // 边长
    const grid = new Uint8ClampedArray(n * n * n * 4);            // 像素
    for (let b = 0; b < n; b++) for (let g = 0; g < n; g++) for (let r = 0; r < n; r++) {
        const i = ((g * n) + b) * n + r;                            // 网格索引
        const o = i * 4;
        grid[o] = Math.round(255 * r / (n - 1));                   // 红
        grid[o + 1] = Math.round(255 * g / (n - 1));               // 绿
        grid[o + 2] = Math.round(255 * b / (n - 1));               // 蓝
        grid[o + 3] = 255;                                         // 透明
    }
    const p = cloneParams(state.params);                          // 只保留逐像素
    p.quarterTurns = 0;
    p.straighten = 0;
    p.flipH = false;
    p.flipV = false;
    p.cropEnabled = false;
    p.resizeEnabled = false;
    p.grainEnabled = false;
    p.halationEnabled = false;
    p.glareEnabled = false;
    p.diffusionEnabled = false;
    p.contrastMaskEnabled = false;
    p.sceneLatitudeEnabled = false;
    p.vignetteEnabled = false;
    p.lensBlur = 0;
    p.sharpen = 0;
    p.denoiseLuma = 0;
    p.denoiseChroma = 0;
    p.clarity = 0;
    p.texture = 0;
    p.dehaze = 0;
    p.wmEnabled = false;
    p.effectType = 0;
    p.cvEnabled = false;
    p.faceEnhance = false;
    const out = core.processImageData(grid, n * n, n, p);         // 跑管线
    let text = 'TITLE "XuVision Studio LUT"\nLUT_3D_SIZE ' + n + '\nDOMAIN_MIN 0.0 0.0 0.0\nDOMAIN_MAX 1.0 1.0 1.0\n'; // 头
    for (let b = 0; b < n; b++) for (let g = 0; g < n; g++) for (let r = 0; r < n; r++) {
        const i = ((g * n) + b) * n + r;                            // 索引
        const o = i * 4;
        text += (out[o] / 255).toFixed(6) + " " + (out[o + 1] / 255).toFixed(6) + " " + (out[o + 2] / 255).toFixed(6) + "\n"; // 一行
    }
    await window.xuApi.saveFile({defaultName: "look.cube", text, filterName: "Cube LUT", filterExt: "cube"}); // 保存
    setStatus("LUT 已导出");                                       // 状态
}

// ------------------------------ 保存/批量 ----------------------------------

// 快速保存：导出当前参数到 PNG/JPEG。
async function quickSave() {
    if (!state.img) return toast("请先打开图片");                  // 校验
    setStatus("正在渲染并保存…");                                  // 状态
    await new Promise((r) => setTimeout(r, 20));                    // 刷新
    const res = renderToCanvas(Math.max(state.img.width, state.img.height)); // 全尺寸
    if (!res) return;
    const url = res.canvas.toDataURL("image/jpeg", state.params.exportQuality / 100); // JPEG
    const saved = await window.xuApi.saveFile({
        defaultName: buildFileName(state.params.exportFileNamePattern || "%name%_xu", state.index) + ".jpg",
        dataUrl: url,
        filterName: "JPEG",
        filterExt: "jpg"
    }); // 保存
    if (saved && saved.ok) {
        setStatus("已保存 " + saved.path);
        toast("已保存");
    } // 成功
}

// 批量处理：选择多张 → 逐张渲染 → 选择目录保存。
async function batchProcess() {
    const entries = await window.xuApi.openFiles();                // 选文件
    if (!entries || !entries.length) return;                       // 取消
    const imgs = [];                                               // 图片
    for (const entry of entries) {
        try {
            imgs.push({name: entry.name, img: await decodeEntry(entry)});
        } catch (e) { /* 跳过坏文件 */
        }
    }
    if (!imgs.length) return toast("没有可处理的图片");             // 空
    const format = "jpg";                                          // 批量统一 JPEG
    const files = [];                                              // 结果
    for (let i = 0; i < imgs.length; i++) {
        setStatus("批量处理 " + (i + 1) + "/" + imgs.length + "：" + imgs[i].name); // 进度
        const oldImg = state.img, oldIndex = state.index;            // 备份
        state.img = imgs[i].img;
        state.index = i;                    // 临时
        const res = renderToCanvas(3000);                             // 渲染到 3000 长边
        const url = res.canvas.toDataURL("image/jpeg", state.params.exportQuality / 100); // 编码
        files.push({
            name: buildFileName(state.params.exportFileNamePattern || "%name%", i) + "." + format,
            dataUrl: url
        }); // 加入
        state.img = oldImg;
        state.index = oldIndex;                  // 恢复
    }
    const saved = await window.xuApi.saveBatch({files});          // 选目录保存
    if (saved && saved.ok) {
        setStatus("批量完成：" + saved.count + " 张 → " + saved.dir);
        toast("批量完成");
    } // 完成
}

// ------------------------------ 信息/胶片条 --------------------------------

// 信息面板。
function updateInfo() {
    const el = $("info");                                          // 元素
    if (!state.img) {
        el.textContent = "未打开图片";
        return;
    }      // 空
    const c = core.histogram(state.procData.data, state.geoW, state.geoH); // 直方图
    el.textContent = "文件：" + (state.files[state.index] ? state.files[state.index].name : "") + "\n" +
        "尺寸：" + state.img.width + " × " + state.img.height + "\n" +
        "预览：" + state.geoW + " × " + state.geoH + "\n" +
        "胶片：" + filmName(state.params.filmStock) + "\n" +
        "相纸：" + (core.PRINTS.find((p) => p.id === state.params.printStock) || {}).name + "\n" +
        "人脸：" + (state.faceRect ? state.faceRect.x + "," + state.faceRect.y + " " + state.faceRect.w + "×" + state.faceRect.h : "未检测"); // 信息
}

// 胶片条。
function drawFilmstrip() {
    const canvas = $("filmstrip");                                 // 画布
    const dpr = window.devicePixelRatio || 1;                      // 高分屏
    const cw = canvas.clientWidth || 800, ch = canvas.clientHeight || 86; // 尺寸
    if (canvas.width !== Math.floor(cw * dpr)) {
        canvas.width = Math.floor(cw * dpr);
        canvas.height = Math.floor(ch * dpr);
    } // 设定
    const ctx = canvas.getContext("2d");                           // 上下文
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);                        // 缩放
    ctx.fillStyle = "#1a2230";
    ctx.fillRect(0, 0, cw, ch);         // 背景
    state.files.forEach((f, i) => {
        const x = 6 + i * 86, y = 6;                                 // 位置
        ctx.drawImage(f.thumb, x, y, 78, 60);                        // 缩略图
        ctx.strokeStyle = i === state.index ? "#78beff" : "#3a4a60"; // 边框
        ctx.lineWidth = i === state.index ? 2 : 1;                   // 线宽
        ctx.strokeRect(x, y, 78, 60);                                // 画框
    });
    if (!state.files.length) {
        ctx.fillStyle = "#93a4ba";
        ctx.font = "12px sans-serif";
        ctx.fillText("胶片条：打开图片后显示缩略图", 12, 46);
    } // 提示
    canvas.onclick = (e) => {
        const rect = canvas.getBoundingClientRect();                 // 位置
        const idx = Math.floor((e.clientX - rect.left - 6) / 86);     // 索引
        if (idx >= 0 && idx < state.files.length) selectIndex(idx);   // 切换
    };
}

// ------------------------------ 快捷键 ------------------------------------

function bindKeyboard() {
    window.addEventListener("keydown", (e) => {
        if (e.ctrlKey && e.key.toLowerCase() === "o") {
            e.preventDefault();
            $("fileInput").click();
        } // 打开
        else if (e.ctrlKey && e.key.toLowerCase() === "s") {
            e.preventDefault();
            quickSave();
        }       // 保存
        else if (e.ctrlKey && e.key.toLowerCase() === "e") {
            e.preventDefault();
            showExport();
        }      // 导出
        else if (e.ctrlKey && e.key.toLowerCase() === "b") {
            e.preventDefault();
            batchProcess();
        }    // 批处理
        else if (e.ctrlKey && e.key.toLowerCase() === "z") {
            e.preventDefault();
            undo();
        }            // 撤销
        else if (e.ctrlKey && e.key.toLowerCase() === "y") {
            e.preventDefault();
            redo();
        }            // 重做
        else if (e.ctrlKey && e.key === "0") {
            e.preventDefault();
            fitViewer();
        }                     // 适应
        else if (e.ctrlKey && e.key === "1") {
            e.preventDefault();
            state.zoom = 1;
            centerViewer();
            drawViewer();
        } // 100%
        else if (e.ctrlKey && (e.key === "+" || e.key === "=")) {
            e.preventDefault();
            state.zoom *= 1.2;
            drawViewer();
        } // 放大
        else if (e.ctrlKey && e.key === "-") {
            e.preventDefault();
            state.zoom /= 1.2;
            drawViewer();
        } // 缩小
        else if (e.key === "\\") {
            state.compare = !state.compare;
            drawViewer();
        }                    // 对比
        else if (e.key.toLowerCase() === "w") {
            state.pickMode = !state.pickMode;
            $("viewer").style.cursor = state.pickMode ? "crosshair" : "default";
        } // 吸管
        else if (e.key.toLowerCase() === "f") {
            detectFace(true);
        }                                    // 人脸
        else if (e.key === "F11") {
            e.preventDefault();
        } else if (e.key === "ArrowLeft") {
            selectIndex(state.index - 1);
        }                              // 上一张
        else if (e.key === "ArrowRight") {
            selectIndex(state.index + 1);
        }                             // 下一张
    });
}

// 拖放。
function bindDrop() {
    const wrap = $("viewerWrap");                                   // 容器
    ["dragenter", "dragover"].forEach((ev) => wrap.addEventListener(ev, (e) => {
        e.preventDefault();
    })); // 允许
    wrap.addEventListener("drop", async (e) => {
        e.preventDefault();                                           // 阻止默认
        const list = [];                                              // 条目
        for (const f of e.dataTransfer.files) {
            const buf = await f.arrayBuffer();                           // 字节
            list.push({
                name: f.name,
                path: f.path || f.name,
                dataUrl: "data:application/octet-stream;base64," + arrayBufferToBase64(buf)
            }); // 统一
        }
        await loadEntries(list);                                      // 加载
    });
}
