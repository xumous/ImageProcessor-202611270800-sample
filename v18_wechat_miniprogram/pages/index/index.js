// =============================================================================
// pages/index/index.js —— 光影工坊小程序主页面逻辑
// 作者：徐某
// 说明：本文件负责：加载图片 → 几何变换 → 调用 xu_core 的像素管线 → 画到
//       Canvas 2D → 画直方图 → 水印 → 保存到相册；同时维护全部参数控件。
//       徐某刻意把“参数表”与“界面控件”分开：控件只改 params，渲染统一走
//       scheduleRender()，这样撤销、预设、重置都只需要替换 params。
// =============================================================================
const core = require("../../utils/xu_core.js"); // 引入算法核心

// 数值钳制：页面里也常用，徐某在顶部放一份，避免重复写三目运算。
function clamp(v, lo, hi) {
    return v < lo ? lo : (v > hi ? hi : v); // 钳制到区间
}

// 页签名：与 WXML 顺序一致。
const TABS = ["快速", "胶片", "明暗", "颜色", "细节", "特效", "几何", "水印", "导出"];
// 8 个 HSL 色区名。
const HSL_NAMES = ["红", "橙", "黄", "绿", "青", "蓝", "紫", "洋红"];
// 水印九宫格名。
const WM_NAMES = ["左上", "上中", "右上", "左中", "正中", "右中", "左下", "下中", "右下"];
// 特效名：索引与 XuEffectType 一致。
const EFFECT_NAMES = ["无", "高斯模糊", "动感模糊", "径向模糊", "像素化", "色调分离", "伪彩色", "Sobel 边缘", "二值化", "浮雕", "柔光", "双色调", "素描", "反色"];
// 曲线预设：用几个常用形状代替触屏上难操作的曲线编辑器。
const CURVE_PRESETS = {
    "线性": [[0, 0], [1, 1]],
    "柔和 S": [[0, 0], [0.25, 0.22], [0.75, 0.78], [1, 1]],
    "强 S": [[0, 0], [0.22, 0.12], [0.78, 0.88], [1, 1]],
    "提亮": [[0, 0], [0.5, 0.6], [1, 1]],
    "褪色": [[0, 0.05], [0.5, 0.52], [1, 0.95]]
};

// 读取/写入嵌套路径的小工具：key 形如 "hsl.0.h"。
function getPath(obj, path) {
    return path.split(".").reduce((o, k) => (o ? o[k] : undefined), obj); // 逐层下钻
}

function setPath(obj, path, value) {
    const keys = path.split(".");                                      // 拆分
    let o = obj;                                                       // 当前对象
    for (let i = 0; i < keys.length - 1; i++) o = o[keys[i]];          // 走到父级
    o[keys[keys.length - 1]] = value;                                  // 赋值
}

// 数字显示：按小数位格式化。
function fmt(v, decimals) {
    return Number(v).toFixed(decimals);                                // toFixed 足够
}

Page({
    // ---------------------------- 页面数据 ----------------------------
    data: {
        tabs: TABS,                    // 页签
        active: 0,                     // 当前页
        hasImage: false,               // 是否有图
        compare: false,                // 是否显示原图
        pickMode: false,               // 吸管模式
        controls: [],                  // 动态滑块
        toggles: [],                   // 动态开关
        combos: [],                    // 动态下拉
        filmNames: [], filmIndex: 0,   // 胶片
        printNames: [], printIndex: 0, // 相纸
        effectNames: EFFECT_NAMES, effectIndex: 0, // 特效
        presetNames: [], presetIndex: 0, // 预设
        hslNames: HSL_NAMES, hslBand: 0, // HSL 色区
        wmNames: WM_NAMES, wmIndex: 8,   // 水印位置
        params: {},                    // 参数（供 WXML 绑定水印文字等）
        status: "选择一张照片开始",     // 状态栏
        canvasCssW: 300,               // 画布 CSS 宽
        canvasCssH: 200                // 画布 CSS 高
    },

    // ---------------------------- 生命周期 ----------------------------
    onLoad() {
        this.p = core.defaultParams();                                  // 参数表
        this.srcImage = null;                                           // 原图 Image
        this.geoW = 0;
        this.geoH = 0;                                   // 几何图尺寸
        this.originalData = null;                                       // 原图 ImageData
        this.processedData = null;                                      // 处理结果
        this.renderTimer = null;                                        // 防抖计时器
        this.canvasRect = null;                                         // 画布位置
        this.wrapRect = null;                                           // 容器位置
        // 恢复上次参数（可选）。
        try {
            const saved = wx.getStorageSync("xu_params");                 // 读缓存
            if (saved) this.p = Object.assign(this.p, saved);             // 合并
        } catch (e) { /* 忽略 */
        }
        this.setData({
            params: this.p,                                               // 绑定
            filmNames: core.FILMS.map((f) => f.name),                     // 胶片名
            printNames: core.PRINTS.map((p) => p.name),                   // 相纸名
            presetNames: core.PRESETS.map((p) => p.name),                 // 预设名
            filmIndex: Math.max(0, core.FILMS.findIndex((f) => f.id === this.p.filmStock)), // 当前胶片
            printIndex: Math.max(0, core.PRINTS.findIndex((f) => f.id === this.p.printStock)), // 当前相纸
            effectIndex: this.p.effectType,                               // 当前特效
            wmIndex: clamp(this.p.wmPosition, 0, 8)                       // 当前水印位置
        });
        this.buildUi();                                                 // 构建控件
    },

    onReady() {
        this.initCanvases();                                            // 初始化画布
    },

    onUnload() {
        // 离开页面时保存参数，下次进来接着调。
        try {
            wx.setStorageSync("xu_params", this.p);
        } catch (e) { /* 忽略 */
        }
    },

    // 初始化预览/直方图画布与容器尺寸。
    initCanvases() {
        // 预览画布：每个查询单独建 SelectorQuery，避免复用导致后两个查询拿不到结果。
        wx.createSelectorQuery().in(this).select("#preview")
            .fields({node: true, size: true, rect: true}).exec((res) => {
            if (!res[0]) return;                                        // 未找到
            this.canvas = res[0].node;                                  // 画布节点
            this.ctx = this.canvas.getContext("2d");                    // 2D 上下文
            this.canvasRect = res[0];                                   // 位置尺寸
        });
        // 直方图画布。
        wx.createSelectorQuery().in(this).select("#hist")
            .fields({node: true, size: true}).exec((res) => {
            if (!res[0]) return;                                        // 未找到
            this.histCanvas = res[0].node;                              // 直方图节点
            this.histCtx = this.histCanvas.getContext("2d");            // 上下文
            this.histCanvas.width = res[0].width * 2;                   // 高分屏
            this.histCanvas.height = res[0].height * 2;
        });
        // 画布容器尺寸：用于等比适配。
        wx.createSelectorQuery().in(this).select(".canvasWrap")
            .fields({size: true, rect: true}).exec((res) => {
            if (res[0]) this.wrapRect = res[0];                         // 容器尺寸
        });
    },

    // ---------------------------- 控件构建 ----------------------------
    // 根据当前页签生成滑块/开关/下拉。
    buildUi() {
        const p = this.p;
        const defs = [];
        const toggles = [];
        const combos = [];
        const active = this.data.active;

        // 一个小工具：添加滑块定义。
        const add = (label, key, min, max, step, decimals) => {
            defs.push({
                label,
                key,
                min,
                max,
                step,
                decimals,
                value: getPath(p, key),
                display: fmt(getPath(p, key), decimals)
            });
        };
        // 添加开关。
        const addToggle = (label, key) => {
            toggles.push({label, key, value: !!getPath(p, key)});
        };
        // 添加下拉。
        const addCombo = (label, key, options, index) => {
            combos.push({label, key, options, index});
        };

        if (active === 0) {
            // 快速
            add("曝光 EV", "exposure", -5, 5, 0.01, 2);
            add("对比度", "contrast", -100, 100, 1, 0);
            add("高光", "highlights", -100, 100, 1, 0);
            add("阴影", "shadows", -100, 100, 1, 0);
            add("白色色阶", "whites", -100, 100, 1, 0);
            add("黑色色阶", "blacks", -100, 100, 1, 0);
            add("亮度", "brightness", -100, 100, 1, 0);
            add("饱和度", "saturation", -100, 100, 1, 0);
            add("自然饱和度", "vibrance", -100, 100, 1, 0);
            add("清晰度", "clarity", -100, 100, 1, 0);
            add("锐化", "sharpen", 0, 200, 1, 0);
            add("亮度降噪", "denoiseLuma", 0, 100, 1, 0);
            add("暗角强度", "vignetteAmount", -100, 100, 1, 0);
            addToggle("启用暗角", "vignetteEnabled");
        } else if (active === 1) {
            // 胶片
            add("胶片强度", "filmStrength", 0, 1, 0.01, 2);
            add("胶片曝光", "filmExposure", -3, 3, 0.01, 2);
            add("放大曝光", "printExposure", -3, 3, 0.01, 2);
            add("黄滤镜", "printY", -100, 100, 1, 0);
            add("洋红滤镜", "printM", -100, 100, 1, 0);
            add("预闪", "preflash", 0, 100, 1, 0);
            add("颗粒强度", "grainAmount", 0, 100, 1, 0);
            add("颗粒大小", "grainSize", 0.5, 4, 0.1, 1);
            add("颗粒粗糙度", "grainRoughness", 0, 100, 1, 0);
            add("彩色颗粒", "grainColor", 0, 100, 1, 0);
            add("光晕强度", "halationAmount", 0, 100, 1, 0);
            add("光晕范围", "halationScale", 0.2, 3, 0.05, 2);
            add("高光保护", "halationProtect", 0, 10, 0.1, 1);
            add("眩光强度", "glareAmount", 0, 100, 1, 0);
            add("眩光阈值", "glareThreshold", 0, 100, 1, 0);
            add("柔光强度", "diffusionStrength", 0, 100, 1, 0);
            add("高光扩展", "contrastMaskHighlights", -100, 100, 1, 0);
            add("阴影压缩", "contrastMaskShadows", -100, 100, 1, 0);
            add("高光容纳", "sceneHighRoom", 0, 4, 0.1, 1);
            add("阴影容纳", "sceneShadowRoom", 0, 4, 0.1, 1);
            add("过渡柔和", "sceneRolloff", 1, 6, 0.1, 1);
            add("镜头柔化", "lensBlur", 0, 100, 1, 0);
            addToggle("启用颗粒", "grainEnabled");
            addToggle("光晕 Halation", "halationEnabled");
            addToggle("眩光 Glare", "glareEnabled");
            addToggle("柔光镜", "diffusionEnabled");
            addToggle("对比遮罩", "contrastMaskEnabled");
            addToggle("场景宽容度", "sceneLatitudeEnabled");
            addToggle("扩展动态范围 EDR", "edrEnabled");
            addToggle("自动测光", "autoExposure");
            addCombo("柔光类型", "diffusionType", ["黑柔", "白柔", "珠光"], p.diffusionType);
        } else if (active === 2) {
            // 明暗
            add("输入黑场", "blackPoint", 0, 0.5, 0.001, 3);
            add("输入白场", "whitePoint", 0.5, 1, 0.001, 3);
            add("伽马", "gamma", 0.1, 3, 0.01, 2);
            add("白色色阶", "whites", -100, 100, 1, 0);
            add("黑色色阶", "blacks", -100, 100, 1, 0);
            addToggle("启用曲线", "curveEnabled");
            addCombo("曲线形状", "curvePreset", Object.keys(CURVE_PRESETS), 0);
        } else if (active === 3) {
            // 颜色
            add("色温 K", "temperature", 2000, 12000, 10, 0);
            add("色调", "tint", -100, 100, 1, 0);
            add("红微调", "wbShiftR", -100, 100, 1, 0);
            add("绿微调", "wbShiftG", -100, 100, 1, 0);
            add("蓝微调", "wbShiftB", -100, 100, 1, 0);
            add("饱和度", "saturation", -100, 100, 1, 0);
            add("自然饱和度", "vibrance", -100, 100, 1, 0);
            add("色相偏移", "hueShift", -180, 180, 1, 0);
            const band = this.data.hslBand;                               // 当前色区
            add("当前色区 色相", "hsl." + band + ".h", -100, 100, 1, 0);
            add("当前色区 饱和", "hsl." + band + ".s", -100, 100, 1, 0);
            add("当前色区 明度", "hsl." + band + ".l", -100, 100, 1, 0);
            add("阴影红", "colorBalanceShadow.0", -100, 100, 1, 0);
            add("阴影绿", "colorBalanceShadow.1", -100, 100, 1, 0);
            add("阴影蓝", "colorBalanceShadow.2", -100, 100, 1, 0);
            add("中间调红", "colorBalanceMid.0", -100, 100, 1, 0);
            add("中间调绿", "colorBalanceMid.1", -100, 100, 1, 0);
            add("中间调蓝", "colorBalanceMid.2", -100, 100, 1, 0);
            add("高光红", "colorBalanceHigh.0", -100, 100, 1, 0);
            add("高光绿", "colorBalanceHigh.1", -100, 100, 1, 0);
            add("高光蓝", "colorBalanceHigh.2", -100, 100, 1, 0);
            add("阴影色相", "splitShadowHue", 0, 360, 1, 0);
            add("阴影饱和", "splitShadowSat", 0, 100, 1, 0);
            add("高光色相", "splitHighlightHue", 0, 360, 1, 0);
            add("高光饱和", "splitHighlightSat", 0, 100, 1, 0);
            add("分离平衡", "splitBalance", -100, 100, 1, 0);
            addToggle("启用白平衡", "wbEnabled");
            addToggle("启用分离色调", "splitToneEnabled");
        } else if (active === 4) {
            // 细节
            add("清晰度", "clarity", -100, 100, 1, 0);
            add("纹理", "texture", -100, 100, 1, 0);
            add("去雾", "dehaze", -100, 100, 1, 0);
            add("锐化强度", "sharpen", 0, 200, 1, 0);
            add("锐化半径", "sharpenRadius", 0.3, 10, 0.1, 1);
            add("锐化阈值", "sharpenThreshold", 0, 100, 1, 0);
            add("亮度降噪", "denoiseLuma", 0, 100, 1, 0);
            add("色彩降噪", "denoiseChroma", 0, 100, 1, 0);
        } else if (active === 5) {
            // 特效
            add("强度", "effectAmount", 0, 100, 1, 0);
            add("半径/长度", "effectRadius", 0, 64, 0.1, 1);
            add("角度", "effectAngle", -180, 180, 1, 0);
            add("色调分离级数", "posterizeLevels", 2, 32, 1, 0);
            add("二值化阈值", "thresholdValue", 0, 255, 1, 0);
            add("像素块大小", "pixelSize", 2, 128, 1, 0);
            add("柔光阈值", "softGlowThreshold", 0, 100, 1, 0);
            addToggle("自适应阈值", "thresholdAdaptive");
            addToggle("Sobel 叠加到彩图", "sobelOverlay");
        } else if (active === 6) {
            // 几何
            add("任意角度校正", "straighten", -45, 45, 0.1, 1);
            add("裁剪左", "cropX", 0, 0.99, 0.001, 3);
            add("裁剪上", "cropY", 0, 0.99, 0.001, 3);
            add("裁剪宽", "cropW", 0.01, 1, 0.001, 3);
            add("裁剪高", "cropH", 0.01, 1, 0.001, 3);
            addToggle("启用裁剪", "cropEnabled");
            addToggle("水平翻转", "flipH");
            addToggle("垂直翻转", "flipV");
        } else if (active === 7) {
            // 水印
            add("字号%短边", "wmSize", 1, 20, 0.1, 1);
            add("不透明度", "wmOpacity", 0, 100, 1, 0);
            add("旋转角度", "wmRotation", -90, 90, 1, 0);
            add("边距%", "wmMargin", 0, 20, 0.1, 1);
            addToggle("启用水印", "wmEnabled");
            addToggle("平铺", "wmTile");
        } else if (active === 8) {
            // 导出
            add("JPEG 质量", "exportQuality", 1, 100, 1, 0);
        }

        this.setData({controls: defs, toggles, combos, params: p});    // 更新界面
    },

    // ---------------------------- 交互事件 ----------------------------
    onTab(e) {
        const index = Number(e.currentTarget.dataset.index);             // 页签索引
        this.setData({active: index});                                // 切换
        this.buildUi();                                                  // 重建控件
    },

    // 滑块拖动：更新参数、当前项显示、安排渲染。
    onSlider(e) {
        const key = e.currentTarget.dataset.key;                        // 参数路径
        const value = Number(e.detail.value);                           // 新值
        setPath(this.p, key, value);                                    // 写入参数
        const controls = this.data.controls;                             // 当前控件
        const idx = controls.findIndex((c) => c.key === key);           // 找到项
        if (idx >= 0) {
            const patch = {};
            patch["controls[" + idx + "].value"] = value;                  // 更新滑块
            patch["controls[" + idx + "].display"] = fmt(value, controls[idx].decimals); // 更新文字
            this.setData(patch);                                           // 局部刷新
        }
        this.scheduleRender();                                           // 安排渲染
    },

    // 开关。
    onToggle(e) {
        const key = e.currentTarget.dataset.key;                        // 参数路径
        const value = !!e.detail.value;                                 // 新值
        setPath(this.p, key, value);                                    // 写入
        const toggles = this.data.toggles.map((t) => (t.key === key ? Object.assign({}, t, {value}) : t)); // 更新
        this.setData({toggles});                                      // 刷新
        this.scheduleRender();                                           // 渲染
    },

    // 下拉。
    onCombo(e) {
        const key = e.currentTarget.dataset.key;                        // 参数路径
        const index = Number(e.detail.value);                           // 索引
        if (key === "curvePreset") {                                    // 曲线预设
            const name = Object.keys(CURVE_PRESETS)[index];               // 名称
            this.p.curve = CURVE_PRESETS[name].map((p) => [p[0], p[1]]);  // 复制点
            this.p.curveEnabled = true;                                   // 启用
            this.setData({params: this.p});                             // 同步
            this.scheduleRender();                                        // 渲染
            return;
        }
        setPath(this.p, key, index);                                    // 普通下拉写入索引
        const combos = this.data.combos.map((c) => (c.key === key ? Object.assign({}, c, {index}) : c)); // 更新
        this.setData({combos});                                       // 刷新
        this.scheduleRender();                                          // 渲染
    },

    // 胶片选择。
    onFilm(e) {
        const idx = Number(e.detail.value);                             // 索引
        this.p.filmStock = core.FILMS[idx].id;                          // id
        this.setData({filmIndex: idx, params: this.p});               // 更新
        this.scheduleRender();                                          // 渲染
    },
    // 相纸选择。
    onPrint(e) {
        const idx = Number(e.detail.value);                             // 索引
        this.p.printStock = core.PRINTS[idx].id;                        // id
        this.setData({printIndex: idx, params: this.p});              // 更新
        this.scheduleRender();                                          // 渲染
    },
    // 特效选择。
    onEffect(e) {
        const idx = Number(e.detail.value);                             // 索引
        this.p.effectType = idx;                                        // 类型
        this.setData({effectIndex: idx, params: this.p});             // 更新
        this.scheduleRender();                                          // 渲染
    },
    // HSL 色区切换。
    onHslBand(e) {
        const idx = Number(e.detail.value);                             // 索引
        this.setData({hslBand: idx});                                 // 记录
        this.buildUi();                                                 // 重建滑块
    },
    // 水印位置。
    onWmPos(e) {
        const idx = Number(e.detail.value);                             // 索引
        this.p.wmPosition = idx;                                        // 位置
        this.setData({wmIndex: idx, params: this.p});                 // 更新
        this.scheduleRender();                                          // 渲染
    },
    // 水印文字。
    onWmText(e) {
        this.p.wmText = e.detail.value;                                 // 文字
        this.setData({params: this.p});                               // 同步
        this.scheduleRender();                                          // 渲染
    },
    // 预设选择（只记录，不立即套用）。
    onPreset(e) {
        this.setData({presetIndex: Number(e.detail.value)});          // 记录
    },
    // 套用所选预设。
    applyPreset() {
        const preset = core.PRESETS[this.data.presetIndex];             // 预设
        if (!preset) return;                                            // 防空
        const base = core.defaultParams();                              // 新默认
        this.p = Object.assign(base, JSON.parse(JSON.stringify(preset.p))); // 合并
        this.setData({params: this.p});                               // 同步
        this.buildUi();                                                 // 重建
        this.scheduleRender();                                          // 渲染
        this.setData({status: "已套用预设：" + preset.name});          // 状态
    },

    // 旋转。
    rotateLeft() {
        this.p.quarterTurns = (this.p.quarterTurns + 3) % 4;             // 左转
        this.scheduleRender();                                          // 渲染
    },
    rotateRight() {
        this.p.quarterTurns = (this.p.quarterTurns + 1) % 4;             // 右转
        this.scheduleRender();                                          // 渲染
    },

    // 重置全部。
    resetAll() {
        this.p = core.defaultParams();                                  // 默认
        this.setData({params: this.p});                               // 同步
        this.buildUi();                                                 // 重建
        this.scheduleRender();                                          // 渲染
        this.setData({status: "已恢复默认参数"});                      // 状态
    },

    // 对比：显示原图/效果。
    toggleCompare() {
        this.setData({compare: !this.data.compare});                  // 切换
        this.drawCurrent();                                             // 重绘
    },
    // 吸管模式。
    togglePick() {
        this.setData({pickMode: !this.data.pickMode});                // 切换
        this.setData({status: this.data.pickMode ? "吸管已开：点击画面中性灰区域" : "吸管已关"}); // 提示
    },
    // 画布点击：吸管取样。
    onCanvasTap(e) {
        if (!this.data.pickMode || !this.originalData || !this.canvasRect) return; // 条件
        const touch = (e.touches && e.touches[0]) || e.detail || {};    // 坐标
        const x = Number(touch.x !== undefined ? touch.x : touch.clientX); // x
        const y = Number(touch.y !== undefined ? touch.y : touch.clientY); // y
        const scaleX = this.geoW / this.canvasRect.width;                // CSS→像素
        const scaleY = this.geoH / this.canvasRect.height;
        const px = clamp(Math.floor(x * scaleX), 0, this.geoW - 1);     // 像素 x
        const py = clamp(Math.floor(y * scaleY), 0, this.geoH - 1);     // 像素 y
        const o = (py * this.geoW + px) * 4;                            // 下标
        const r = this.originalData.data[o], g = this.originalData.data[o + 1], b = this.originalData.data[o + 2]; // RGB
        const target = (r + g + b) / 3;                                 // 目标灰
        if (target < 10) {
            this.setData({status: "取样过暗，换一个中性区域"});
            return;
        } // 太暗
        this.p.wbEnabled = true;                                        // 打开 WB
        this.p.wbShiftR = clamp(Math.log(Math.max(1, target) / Math.max(1, r)) * 100, -100, 100); // 红
        this.p.wbShiftG = clamp(Math.log(Math.max(1, target) / Math.max(1, g)) * 100, -100, 100); // 绿
        this.p.wbShiftB = clamp(Math.log(Math.max(1, target) / Math.max(1, b)) * 100, -100, 100); // 蓝
        this.setData({params: this.p, status: "吸管白平衡：RGB(" + r + "," + g + "," + b + ")"}); // 状态
        this.scheduleRender();                                          // 渲染
    },

    // ---------------------------- 选图与保存 ----------------------------
    chooseImage() {
        wx.chooseMedia({
            count: 1,                                                     // 一张
            mediaType: ["image"],                                         // 图片
            sourceType: ["album", "camera"],                              // 相册/相机
            success: (res) => {
                const path = res.tempFiles[0].tempFilePath;                 // 临时路径
                this.loadImage(path);                                       // 加载
            },
            fail: () => {
                this.setData({status: "未选择图片"});
            }         // 取消
        });
    },

    // 加载图片到画布，计算预览尺寸。
    loadImage(path) {
        if (!this.canvas) {
            this.setData({status: "画布尚未准备好，请稍后重试"});
            return;
        } // 防空
        const img = this.canvas.createImage();                          // 创建 Image
        img.onload = () => {
            this.srcImage = img;                                          // 记录原图
            const maxEdge = 900;                                          // 预览长边
            const scale = Math.min(1, maxEdge / Math.max(img.width, img.height)); // 缩放
            this.previewW = Math.max(1, Math.round(img.width * scale));   // 预览宽
            this.previewH = Math.max(1, Math.round(img.height * scale));  // 预览高
            // 适配容器：保持比例。
            if (this.wrapRect) {
                const fit = Math.min(this.wrapRect.width / this.previewW, this.wrapRect.height / this.previewH); // 比例
                this.setData({
                    canvasCssW: Math.floor(this.previewW * fit),
                    canvasCssH: Math.floor(this.previewH * fit)
                }); // CSS 尺寸
            }
            this.setData({hasImage: true, status: "已打开：" + img.width + "×" + img.height}); // 状态
            this.scheduleRender(0);                                       // 立即渲染
        };
        img.onerror = () => {
            this.setData({status: "图片解码失败"});
        }; // 失败
        img.src = path;                                                 // 赋值触发加载
    },

    // 保存到相册：先把效果画出来，再导出临时文件。
    saveImage() {
        if (!this.srcImage) {
            wx.showToast({title: "请先选择图片", icon: "none"});
            return;
        } // 校验
        if (this.data.compare) this.setData({compare: false});        // 保存的必须是效果图
        this.drawCurrent();                                             // 重绘
        setTimeout(() => {
            wx.canvasToTempFilePath({
                canvas: this.canvas,                                        // 画布
                fileType: "jpg",                                            // JPEG
                quality: clamp(this.p.exportQuality / 100, 0.1, 1),         // 质量
                success: (res) => {
                    wx.saveImageToPhotosAlbum({
                        filePath: res.tempFilePath,                             // 文件
                        success: () => {
                            this.setData({status: "已保存到相册"});
                            wx.showToast({title: "已保存", icon: "success"});
                        }, // 成功
                        fail: (err) => {
                            // 权限被拒绝时引导用户打开设置。
                            if (String(err.errMsg || "").indexOf("auth deny") >= 0 || String(err.errMsg || "").indexOf("authorize") >= 0) {
                                wx.showModal({
                                    title: "需要相册权限",
                                    content: "请在设置中允许保存到相册",
                                    confirmText: "去设置",
                                    success: (r) => {
                                        if (r.confirm) wx.openSetting();
                                    }
                                });
                            } else {
                                this.setData({status: "保存失败：" + (err.errMsg || "")});
                            }
                        }
                    });
                },
                fail: (err) => {
                    this.setData({status: "导出失败：" + (err.errMsg || "")});
                } // 导出失败
            }, this);
        }, 60);
    },

    // ---------------------------- 渲染 ----------------------------
    // 防抖：多次滑块变化只渲染最后一次。
    scheduleRender(delay) {
        if (this.renderTimer) clearTimeout(this.renderTimer);           // 清除旧计时
        this.renderTimer = setTimeout(() => this.renderNow(), delay === undefined ? 90 : delay); // 安排
    },

    // 几何变换：裁剪 → 旋转/翻转/校正，得到 geo 画布。
    buildGeometry() {
        const img = this.srcImage;                                      // 原图
        const p = this.p;                                               // 参数
        if (!img) return null;                                          // 防空
        // 裁剪源矩形。
        const cx = p.cropEnabled ? clamp(p.cropX, 0, 0.999) : 0;        // 左
        const cy = p.cropEnabled ? clamp(p.cropY, 0, 0.999) : 0;        // 上
        const cw = p.cropEnabled ? clamp(p.cropW, 0.01, 1 - cx) : 1;    // 宽
        const ch = p.cropEnabled ? clamp(p.cropH, 0.01, 1 - cy) : 1;    // 高
        const sx = Math.floor(cx * img.width), sy = Math.floor(cy * img.height); // 源坐标
        const sw = Math.max(1, Math.floor(cw * img.width)), sh = Math.max(1, Math.floor(ch * img.height)); // 源尺寸
        // 裁剪到预览上限。
        const scale = Math.min(1, 900 / Math.max(sw, sh));              // 缩放
        const pw = Math.max(1, Math.round(sw * scale)), ph = Math.max(1, Math.round(sh * scale)); // 预览裁剪尺寸
        if (!this.cropCanvas) this.cropCanvas = wx.createOffscreenCanvas({type: "2d", width: pw, height: ph}); // 创建
        this.cropCanvas.width = pw;
        this.cropCanvas.height = ph;        // 设定尺寸
        const cctx = this.cropCanvas.getContext("2d");                  // 上下文
        cctx.clearRect(0, 0, pw, ph);                                   // 清空
        cctx.drawImage(img, sx, sy, sw, sh, 0, 0, pw, ph);              // 裁剪缩放
        // 旋转/翻转/校正。
        const odd = Math.abs(p.quarterTurns) % 2 === 1;                 // 是否奇数次 90°
        const gw = odd ? ph : pw, gh = odd ? pw : ph;                   // 目标尺寸
        if (!this.geoCanvas) this.geoCanvas = wx.createOffscreenCanvas({type: "2d", width: gw, height: gh}); // 创建
        this.geoCanvas.width = gw;
        this.geoCanvas.height = gh;          // 设定
        const gctx = this.geoCanvas.getContext("2d");                   // 上下文
        gctx.clearRect(0, 0, gw, gh);                                   // 清空
        gctx.save();                                                    // 保存状态
        gctx.translate(gw / 2, gh / 2);                                 // 移到中心
        gctx.rotate(((-p.straighten) + p.quarterTurns * 90) * Math.PI / 180); // 校正 + 90° 旋转
        gctx.scale(p.flipH ? -1 : 1, p.flipV ? -1 : 1);                 // 翻转
        gctx.drawImage(this.cropCanvas, -pw / 2, -ph / 2);              // 绘制
        gctx.restore();                                                 // 恢复
        this.geoW = gw;
        this.geoH = gh;                                 // 记录尺寸
        return this.geoCanvas;                                          // 返回
    },

    // 真正渲染：几何 → 像素管线 → 画布 → 水印 → 直方图。
    renderNow() {
        if (!this.srcImage || !this.canvas) return;                     // 防空
        const t0 = Date.now();                                          // 计时
        const geo = this.buildGeometry();                               // 几何
        if (!geo) return;
        const gctx = geo.getContext("2d");                              // 几何上下文
        const imageData = gctx.getImageData(0, 0, this.geoW, this.geoH); // 取像素
        this.originalData = imageData;                                  // 保存原图
        // 预览太大时，像素算法会慢；这里再限制一次长边 900。
        const out = core.processImageData(imageData.data, this.geoW, this.geoH, this.p); // 处理
        // 用画布自己的 createImageData 包装结果，保证不同基础库都能 putImageData。
        const processed = this.ctx.createImageData(this.geoW, this.geoH); // 新建 ImageData
        processed.data.set(out);                                          // 拷贝像素
        this.processedData = processed;                                   // 保存
        // 设置画布像素尺寸并画。
        this.canvas.width = this.geoW;                                   // 宽
        this.canvas.height = this.geoH;                                  // 高
        // 尺寸变化后重新按容器等比缩放，保证旋转/裁剪后不变形。
        if (this.wrapRect) {
            const fit = Math.min(this.wrapRect.width / this.geoW, this.wrapRect.height / this.geoH); // 比例
            this.setData({canvasCssW: Math.floor(this.geoW * fit), canvasCssH: Math.floor(this.geoH * fit)}); // CSS
        }
        this.ctx.clearRect(0, 0, this.geoW, this.geoH);                 // 清空
        this.ctx.putImageData(this.data.compare ? this.originalData : this.processedData, 0, 0); // 绘制
        if (!this.data.compare) this.drawWatermark(this.ctx, this.geoW, this.geoH); // 水印
        this.drawHistogram(out, this.geoW, this.geoH);                  // 直方图
        const ms = Date.now() - t0;                                      // 耗时
        this.setData({status: "渲染 " + ms + " ms · " + this.geoW + "×" + this.geoH + " · 胶片：" + core.FILMS[this.data.filmIndex].name}); // 状态
        try {
            wx.setStorageSync("xu_params", this.p);
        } catch (e) { /* 忽略 */
        } // 缓存参数
    },

    // 对比模式下直接重绘当前数据。
    drawCurrent() {
        if (!this.canvas || !this.processedData) return;                // 防空
        this.ctx.clearRect(0, 0, this.geoW, this.geoH);                 // 清空
        this.ctx.putImageData(this.data.compare ? this.originalData : this.processedData, 0, 0); // 绘制
        if (!this.data.compare) this.drawWatermark(this.ctx, this.geoW, this.geoH); // 水印
    },

    // 水印：文字、九宫格/平铺、旋转、边距。
    drawWatermark(ctx, w, h) {
        const p = this.p;                                               // 参数
        if (!p.wmEnabled || !p.wmText) return;                          // 无内容
        const shortEdge = Math.max(1, Math.min(w, h));                  // 短边
        const margin = (p.wmMargin / 100) * shortEdge;                  // 边距
        const fontPx = Math.max(8, (shortEdge * p.wmSize) / 100);       // 字号
        const alpha = clamp(p.wmOpacity / 100, 0, 1);                   // 透明度
        ctx.save();                                                     // 保存
        ctx.font = "bold " + fontPx + "px sans-serif";                  // 字体
        ctx.fillStyle = "rgba(255,255,255," + alpha + ")";              // 白字
        ctx.textBaseline = "top";                                       // 基线
        if (p.wmTile) {                                                 // 平铺
            const tw = ctx.measureText(p.wmText).width;                   // 文字宽
            const stepX = tw + shortEdge / 18;                            // 横步长
            const stepY = fontPx * 3;                                     // 纵步长
            const span = Math.hypot(w, h);                                // 对角线
            ctx.translate(w / 2, h / 2);                                  // 中心
            ctx.rotate((p.wmRotation * Math.PI) / 180);                   // 旋转
            for (let y = -span; y <= span; y += stepY) {                  // 逐行
                for (let x = -span; x <= span; x += stepX) {                // 逐列
                    ctx.fillText(p.wmText, x, y);                             // 绘制
                }
            }
        } else {                                                        // 单点
            const tw = ctx.measureText(p.wmText).width;                   // 文字宽
            const th = fontPx;                                            // 文字高
            let x = margin, y = margin;                                   // 初始左上
            const pos = clamp(p.wmPosition | 0, 0, 8);                    // 位置
            if (pos === 1 || pos === 4 || pos === 7) x = (w - tw) / 2;    // 居中
            else if (pos === 2 || pos === 5 || pos === 8) x = w - tw - margin; // 靠右
            if (pos === 3 || pos === 4 || pos === 5) y = (h - th) / 2;    // 垂直居中
            else if (pos === 6 || pos === 7 || pos === 8) y = h - th - margin; // 靠下
            ctx.translate(x + tw / 2, y + th / 2);                        // 移到文字中心
            ctx.rotate((p.wmRotation * Math.PI) / 180);                   // 旋转
            ctx.fillText(p.wmText, -tw / 2, -th / 2);                     // 绘制
        }
        ctx.restore();                                                  // 恢复
    },

    // 直方图：RGB 三条曲线。
    drawHistogram(data, w, h) {
        if (!this.histCanvas || !this.histCtx) return;                  // 防空
        const cw = this.histCanvas.width, ch = this.histCanvas.height;  // 尺寸
        const ctx = this.histCtx;                                       // 上下文
        ctx.clearRect(0, 0, cw, ch);                                    // 清空
        ctx.fillStyle = "#0d1118";                                      // 背景
        ctx.fillRect(0, 0, cw, ch);                                     // 填充
        const hist = core.histogram(data, w, h);                        // 统计
        let max = 1;                                                    // 最大值
        for (let i = 0; i < 256; i++) max = Math.max(max, hist.r[i], hist.g[i], hist.b[i]); // 归一
        const draw = (arr, color) => {                                  // 画一条
            ctx.beginPath();                                              // 新路径
            ctx.strokeStyle = color;                                      // 颜色
            ctx.lineWidth = 2;                                            // 线宽
            for (let x = 0; x < cw; x++) {                                // 逐列
                const idx = Math.floor((x / cw) * 255);                     // 桶
                const y = ch - (arr[idx] / max) * (ch - 4) - 2;             // 高度
                if (x === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);       // 连线
            }
            ctx.stroke();                                                 // 描边
        };
        draw(hist.r, "rgba(255,90,90,0.85)");                           // 红
        draw(hist.g, "rgba(90,240,120,0.85)");                          // 绿
        draw(hist.b, "rgba(100,160,255,0.85)");                         // 蓝
    }
});
