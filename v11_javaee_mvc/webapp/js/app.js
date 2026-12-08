'use strict'; // 徐某把整个前端锁进严格模式，少踩隐式全局变量的坑

// =============================================================================
// app.js —— 光影工坊 XuVision Studio JavaEE MVC 版前端（作者：徐某）
// 说明：这是 JSP + 纯 EL 视图层的脚本，唯一职责是把参数表变成控件、把请求发给
//       XuApiServlet，并把返回的 JPEG/直方图画到界面上。
//       所有像素算法都在 Java 模型层，这里一行像素数学都没有（曲线预览除外，
//       那只是为了拖动时即时看到形状）。徐某把每一行都写了注释。
// =============================================================================

const CTX = document.querySelector('meta[name="xu-context"]').content || ''; // 从 JSP 的 meta 取上下文路径
const API = CTX + '/api'; // 所有接口的统一前缀
const $ = (sel) => document.querySelector(sel); // 查询单个元素的简写
const $$ = (sel) => Array.from(document.querySelectorAll(sel)); // 查询多个元素并转数组

// 通用建元素工具：标签、类名、文本三件事。
function el(tag, cls, text) { // 徐某最常用的小工厂
    const node = document.createElement(tag); // 创建元素
    if (cls) node.className = cls; // 设置类名
    if (text !== undefined && text !== null) node.textContent = String(text); // 设置文本
    return node; // 返回元素
} // 结束

// 深拷贝：参数表只含普通对象/数组/数字/字符串，JSON 往返最稳。
function clone(obj) {
    return obj === undefined ? undefined : JSON.parse(JSON.stringify(obj));
} // 拷贝一份

// 深合并：以默认参数为底，把预设盖上去，避免旧字段残留。
function deepMerge(base, patch) { // 返回新对象
    if (Array.isArray(base) || Array.isArray(patch)) return clone(patch === undefined ? base : patch); // 数组整体替换
    if (typeof base !== 'object' || base === null) return clone(patch === undefined ? base : patch); // 非对象直接取 patch
    const out = clone(base); // 先复制底
    if (patch && typeof patch === 'object') { // 有补丁
        Object.keys(patch).forEach((k) => { // 遍历补丁键
            out[k] = deepMerge(base[k], patch[k]); // 递归合并
        }); // 结束遍历
    } // 结束
    return out; // 返回结果
} // 结束

// 按点路径读值，支持数组下标：hsl.0.1。
function getPath(obj, path) { // 读取
    const parts = String(path).split('.'); // 拆路径
    let cur = obj; // 游标
    for (const p of parts) { // 逐段
        if (cur === null || cur === undefined) return undefined; // 断链
        cur = cur[p]; // 下钻
    } // 结束
    return cur; // 返回值
} // 结束

// 按点路径写值，中间缺失的容器自动补。
function setPathValue(obj, path, value) { // 写入
    const parts = String(path).split('.'); // 拆路径
    let cur = obj; // 游标
    for (let i = 0; i < parts.length - 1; i++) { // 走到倒数第二段
        const p = parts[i]; // 当前键
        if (cur[p] === null || cur[p] === undefined) cur[p] = /^\d+$/.test(parts[i + 1]) ? [] : {}; // 补容器
        cur = cur[p]; // 下钻
    } // 结束
    cur[parts[parts.length - 1]] = value; // 写最后一段
} // 结束

// 数字显示：整数或固定小数。
function fmtNum(v, digits = 0) { // 显示友好
    const n = Number(v); // 转数字
    if (!isFinite(n)) return '—'; // 非数字
    return digits > 0 ? n.toFixed(digits) : String(Math.round(n)); // 格式化
} // 结束

// 轻提示：2 秒后自动消失。
let toastTimer = 0; // 计时器
function toast(msg) { // 徐某的轻提示
    const box = $('#toast'); // 节点
    if (!box) return; // 没有就放弃
    box.textContent = msg; // 文本
    box.classList.add('show'); // 显示
    clearTimeout(toastTimer); // 清旧计时
    toastTimer = setTimeout(() => box.classList.remove('show'), 2200); // 2.2 秒后隐藏
} // 结束

// 触发浏览器下载。
function downloadBlob(blob, filename) { // 通用下载
    const url = URL.createObjectURL(blob); // 临时 URL
    const a = document.createElement('a'); // 隐藏链接
    a.href = url; // 指向 Blob
    a.download = filename || 'download'; // 文件名
    document.body.appendChild(a); // 入文档
    a.click(); // 点击
    a.remove(); // 立即移除
    setTimeout(() => URL.revokeObjectURL(url), 4000); // 稍后释放
} // 结束

// 从响应头解析文件名，优先 RFC 5987 的 filename*。
function filenameFromHeaders(headers, fallback) { // 文件名
    const cd = headers.get('Content-Disposition') || ''; // 头
    const star = /filename\*=UTF-8''([^;]+)/i.exec(cd); // UTF-8 文件名
    if (star) {
        try {
            return decodeURIComponent(star[1]);
        } catch (_) {
            return star[1];
        }
    } // 解码
    const plain = /filename="?([^";]+)"?/i.exec(cd); // 普通文件名
    if (plain) return plain[1]; // 返回
    return fallback; // 兜底
} // 结束

// 把 #RRGGBB 转成 Java 的 0xAARRGGBB 整数。
function hexToArgb(hex, keepAlphaFrom) { // 颜色转换
    const m = /^#?([0-9a-f]{6})$/i.exec(String(hex || '')); // 解析
    const rgb = m ? parseInt(m[1], 16) : 0xFFFFFF; // 缺省白色
    const alpha = (Number(keepAlphaFrom) >>> 24) & 0xFF; // 保留原 alpha
    const a = keepAlphaFrom === undefined ? 255 : alpha; // 默认不透明
    return ((a << 24) | rgb) >>> 0; // 拼成无符号 32 位
} // 结束

// 把 0xAARRGGBB 整数转成颜色输入框要的 #RRGGBB。
function argbToHex(v) { // 反向转换
    const n = Number(v) >>> 0; // 无符号
    return '#' + ((n & 0xFFFFFF).toString(16).padStart(6, '0')).toUpperCase(); // 补零
} // 结束

// 全局状态：徐某把会变的东西都放这里，撤销与调试都方便。
const state = { // 状态对象
    meta: null, // 元信息（胶片、相纸、特效名）
    defaults: null, // 默认参数
    params: null, // 当前参数
    files: [], // 上传列表
    current: -1, // 当前下标
    original: new Image(), // 原图预览
    processed: new Image(), // 处理结果
    hist: null, // 直方图
    faceRect: null, // 人脸框
    busy: false, // 是否在请求
    pending: false, // 是否有待处理请求
    controls: [], // 已注册的同步函数
    undo: [], // 撤销栈
    redo: [], // 重做栈
    lastUndoAt: 0, // 上次入栈时间
    zoom: 1, // 缩放
    fitZoom: 1, // 适应窗口比例
    pan: {x: 0, y: 0}, // 平移
    compare: false, // 对比模式
    split: 0.5, // 对比分割线
    eyedropper: false, // 吸管模式
    curveChannel: 'rgb', // 当前曲线通道
    curveDrag: -1, // 正在拖的曲线点
    presets: [], // 服务端预设
    clipboard: null, // 复制的参数
    settings: {previewEdge: 1100, undoDepth: 100, glass: 70, theme: 'glass-dark', autowm: true}, // 设置
    recent: [], // 最近文件
    fitPending: false, // 首次渲染后适应
    renderTimer: 0, // 防抖计时
    batchIds: [], // 批处理选中的 id
}; // 结束

// 主题名称表：与 JSP 下拉顺序一致。
const THEME_LABELS = { // 8 套
    'glass-light': '透明浅玻璃', 'glass-dark': '午夜深玻璃', 'simple-light': '简约浅玻璃', // 前三
    'rose': '玫瑰晨光', 'forest': '森林翡翠', 'pure-white': '极简纯白', // 中三
    'deep-space': '极简深空', 'neon': '蓝紫霓虹', // 后二
}; // 结束

// 页签定义：id 与 JSP 中生成的按钮/面板一一对应。
const TABS = [ // 10 个
    {id: 'import', build: buildImportTab}, // 导入
    {id: 'quick', build: buildQuickTab}, // 快速
    {id: 'film', build: buildFilmTab}, // 胶片
    {id: 'tone', build: buildToneTab}, // 明暗
    {id: 'color', build: buildColorTab}, // 颜色
    {id: 'detail', build: buildDetailTab}, // 细节
    {id: 'effects', build: buildEffectsTab}, // 特效
    {id: 'geometry', build: buildGeometryTab}, // 几何
    {id: 'cv', build: buildCvTab}, // 视觉
    {id: 'presets', build: buildPresetsTab}, // 预设
]; // 结束

// ------------------------------ 控件工厂 ------------------------------------

// 注册同步函数：撤销、预设、粘贴后统一刷新界面。
function register(sync) { // 入表
    state.controls.push(sync); // 保存
} // 结束

// 新建一个分组。
function addSection(parent, title, sub) { // 返回容器
    const sec = el('div', 'section'); // 分组
    if (title) sec.appendChild(el('h4', '', title)); // 标题
    if (sub) sec.appendChild(el('p', 'sub', sub)); // 说明
    parent.appendChild(sec); // 挂上
    return sec; // 返回
} // 结束

// 滑块行：标签 + 数值 + range，路径直接绑定参数表。
function addSlider(parent, label, path, min, max, step, unit = '', digits = 0) { // 徐某最常用
    const row = el('div', 'row'); // 行
    const head = el('div', 'row-head'); // 头部
    head.appendChild(el('span', '', label)); // 标签
    const value = el('b', '', ''); // 数值
    head.appendChild(value); // 加入
    row.appendChild(head); // 加入行
    const input = document.createElement('input'); // 滑块
    input.type = 'range'; // 类型
    input.min = String(min); // 最小
    input.max = String(max); // 最大
    input.step = String(step); // 步长
    row.appendChild(input); // 加入行
    parent.appendChild(row); // 加入面板
    const format = (v) => fmtNum(v, digits) + (unit || ''); // 显示格式
    input.addEventListener('input', () => { // 拖动
        pushUndoOnce(); // 入撤销栈（500ms 合并）
        setPathValue(state.params, path, Number(input.value)); // 写入参数
        value.textContent = format(input.value); // 更新数值
        scheduleRender(); // 请求渲染
    }); // 结束
    register(() => { // 同步函数
        const v = getPath(state.params, path); // 当前值
        if (v === undefined || v === null) return; // 没值
        input.value = String(v); // 同步滑块
        value.textContent = format(v); // 同步数值
    }); // 结束
} // 结束

// 数字输入行：尺寸、整数参数。
function addNumber(parent, label, path, min, max, step, unit = '') { // 数字
    const row = el('div', 'row'); // 行
    const head = el('div', 'row-head'); // 头部
    head.appendChild(el('span', '', label)); // 标签
    row.appendChild(head); // 加入
    const input = document.createElement('input'); // 输入框
    input.type = 'number'; // 数字
    input.min = String(min); // 最小
    input.max = String(max); // 最大
    input.step = String(step); // 步长
    input.style.width = '100%'; // 满宽
    row.appendChild(input); // 加入
    parent.appendChild(row); // 加入面板
    input.addEventListener('change', () => { // 修改
        pushUndoOnce(); // 撤销
        setPathValue(state.params, path, Number(input.value)); // 写入
        scheduleRender(); // 渲染
    }); // 结束
    register(() => {
        const v = getPath(state.params, path);
        if (v !== undefined) input.value = String(v);
    }); // 同步
    if (unit) head.appendChild(el('span', '', '')); // 占位，保持结构
} // 结束

// 复选行：布尔参数。
function addCheck(parent, label, path) { // 开关
    const rowEl = el('label', 'check-line'); // 行
    const input = document.createElement('input'); // 复选框
    input.type = 'checkbox'; // 类型
    rowEl.appendChild(input); // 加入
    rowEl.appendChild(document.createTextNode(' ' + label)); // 文本
    parent.appendChild(rowEl); // 挂上
    input.addEventListener('change', () => { // 修改
        pushUndoOnce(); // 撤销
        setPathValue(state.params, path, input.checked); // 写入
        scheduleRender(); // 渲染
    }); // 结束
    register(() => {
        input.checked = !!getPath(state.params, path);
    }); // 同步
} // 结束

// 下拉行：枚举参数。
function addSelect(parent, label, path, options, valueKey, textKey) { // 下拉
    const row = el('div', 'row'); // 行
    const head = el('div', 'row-head'); // 头部
    head.appendChild(el('span', '', label)); // 标签
    row.appendChild(head); // 加入
    const select = document.createElement('select'); // 下拉
    select.style.width = '100%'; // 满宽
    (options || []).forEach((opt) => { // 遍历选项
        const value = (typeof opt === 'object' && opt !== null) ? opt[valueKey || 'id'] : opt; // 值
        const text = (typeof opt === 'object' && opt !== null) ? opt[textKey || 'nameZh'] : opt; // 文本
        const o = document.createElement('option'); // 选项
        o.value = String(value); // 值
        o.textContent = String(text); // 文本
        select.appendChild(o); // 加入
    }); // 结束
    row.appendChild(select); // 加入行
    parent.appendChild(row); // 加入面板
    select.addEventListener('change', () => { // 修改
        pushUndoOnce(); // 撤销
        const raw = select.value; // 原始值
        const numeric = /^-?\d+$/.test(raw); // 是否数字
        setPathValue(state.params, path, numeric ? Number(raw) : raw); // 写入
        scheduleRender(); // 渲染
    }); // 结束
    register(() => {
        const v = getPath(state.params, path);
        if (v !== undefined) select.value = String(v);
    }); // 同步
} // 结束

// 文本行：水印文字。
function addText(parent, label, path, placeholder) { // 文本
    const row = el('div', 'row'); // 行
    const head = el('div', 'row-head'); // 头部
    head.appendChild(el('span', '', label)); // 标签
    row.appendChild(head); // 加入
    const input = document.createElement('input'); // 输入框
    input.type = 'text'; // 文本
    input.placeholder = placeholder || ''; // 占位
    input.style.width = '100%'; // 满宽
    row.appendChild(input); // 加入
    parent.appendChild(row); // 挂上
    input.addEventListener('input', () => { // 输入
        pushUndoOnce(); // 撤销
        setPathValue(state.params, path, input.value); // 写入
        scheduleRender(); // 渲染
    }); // 结束
    register(() => {
        const v = getPath(state.params, path);
        if (v !== undefined) input.value = String(v);
    }); // 同步
} // 结束

// 颜色行：0xAARRGGBB 与 #RRGGBB 互转。
function addColor(parent, label, path) { // 颜色
    const row = el('div', 'row'); // 行
    const head = el('div', 'row-head'); // 头部
    head.appendChild(el('span', '', label)); // 标签
    row.appendChild(head); // 加入
    const input = document.createElement('input'); // 颜色框
    input.type = 'color'; // 类型
    input.style.width = '100%'; // 满宽
    input.style.height = '30px'; // 高一点
    row.appendChild(input); // 加入
    parent.appendChild(row); // 挂上
    input.addEventListener('input', () => { // 修改
        pushUndoOnce(); // 撤销
        const old = getPath(state.params, path); // 旧值
        setPathValue(state.params, path, hexToArgb(input.value, path === 'wmColor' ? old : undefined)); // 保留水印 alpha
        scheduleRender(); // 渲染
    }); // 结束
    register(() => {
        const v = getPath(state.params, path);
        if (v !== undefined) input.value = argbToHex(v);
    }); // 同步
} // 结束

// 按钮。
function addButton(parent, label, fn, cls) { // 按钮
    const b = el('button', 'tb ' + (cls || ''), label); // 创建
    b.addEventListener('click', fn); // 绑定
    parent.appendChild(b); // 挂上
    return b; // 返回
} // 结束

// 两列按钮行。
function addButtonRow(parent) {
    const row = el('div', 'dual');
    parent.appendChild(row);
    return row;
} // 返回行

// 同步所有控件。
function syncAll() { // 撤销/预设后
    state.controls.forEach((fn) => {
        try {
            fn();
        } catch (e) {
            console.warn(e);
        }
    }); // 逐个调用
    updateUndoButtons(); // 按钮状态
    updateStockSelection(); // 胶片卡片
    const ce = $('#curve-enabled'); // 曲线开关
    if (ce) ce.checked = !!(state.params && state.params.curve && state.params.curve.enabled); // 同步
    drawCurve(); // 曲线重画
} // 结束

// 撤销：500ms 内合并，滑块拖动不会堆几百层。
function pushUndoOnce() { // 入栈
    if (!state.params) return; // 未初始化
    const now = Date.now(); // 现在
    if (now - state.lastUndoAt < 500 && state.undo.length) return; // 合并窗口
    state.undo.push(clone(state.params)); // 快照
    if (state.undo.length > state.settings.undoDepth) state.undo.shift(); // 限深
    state.redo = []; // 新编辑清空重做
    state.lastUndoAt = now; // 记录时间
    updateUndoButtons(); // 刷新按钮
} // 结束

// 撤销按钮状态。
function updateUndoButtons() { // 灰显
    const u = $('#btn-undo');
    const r = $('#btn-redo'); // 节点
    if (u) u.disabled = state.undo.length === 0; // 撤销
    if (r) r.disabled = state.redo.length === 0; // 重做
} // 结束

// 执行撤销。
function doUndo() { // Ctrl+Z
    if (!state.undo.length) return; // 没有
    state.redo.push(clone(state.params)); // 当前进重做
    state.params = state.undo.pop(); // 弹出上一份
    state.lastUndoAt = 0; // 重置合并
    syncAll();
    scheduleRender();
    toast('已撤销'); // 刷新
} // 结束

// 执行重做。
function doRedo() { // Ctrl+Y
    if (!state.redo.length) return; // 没有
    state.undo.push(clone(state.params)); // 当前进撤销
    state.params = state.redo.pop(); // 弹出
    state.lastUndoAt = 0; // 重置
    syncAll();
    scheduleRender();
    toast('已重做'); // 刷新
} // 结束

// ------------------------------ 渲染调度 ------------------------------------

// 防抖 260ms，避免拖动滑块时压垮服务端。
function scheduleRender() { // 排队
    if (state.current < 0) return; // 没图
    state.pending = true; // 标记
    clearTimeout(state.renderTimer); // 清旧
    state.renderTimer = setTimeout(runRender, 260); // 稍后发
} // 结束

// 发请求：同一时刻只允许一个。
async function runRender() { // 串行
    if (state.busy || state.current < 0) return; // 忙或没图
    if (!state.pending) return; // 没待办
    state.pending = false; // 清标记
    state.busy = true; // 忙
    const file = state.files[state.current]; // 当前文件
    try { // 请求
        const res = await fetch(API + '/preview', { // 预览端点
            method: 'POST', // POST
            headers: {'Content-Type': 'application/json'}, // JSON
            body: JSON.stringify({
                id: file.id,
                params: state.params,
                previewMaxEdge: state.settings.previewEdge,
                format: 'json'
            }), // 请求体
        }); // 结束
        const data = await res.json(); // 解析
        if (!data.ok) throw new Error(data.error || '处理失败'); // 错误
        state.processed = new Image(); // 新图
        state.processed.src = data.image; // data URL
        state.hist = data.histogram; // 直方图
        state.faceRect = data.faceRect; // 人脸
        state.processed.onload = () => drawViewer(); // 加载后画
        if (state.processed.complete) drawViewer(); // 已缓存
        $('#st-time').textContent = '渲染 ' + data.elapsed + ' ms'; // 状态栏
        $('#st-dim').textContent = '尺寸 ' + data.sourceW + '×' + data.sourceH; // 原尺寸
        $('#hud-size').textContent = data.w + '×' + data.h; // HUD
        drawHistogram(); // 直方图
        updateInfo(); // 信息
        if (state.fitPending) {
            fitView();
            state.fitPending = false;
        } // 首次适应
    } catch (e) { // 失败
        console.error(e); // 控制台
        toast('处理失败：' + e.message); // 提示
    } finally { // 收尾
        state.busy = false; // 空闲
        if (state.pending) scheduleRender(); // 有新请求就再来
    } // 结束
} // 结束

// ------------------------------ 图片导入 ------------------------------------

// 上传一组文件（多选/拖放/粘贴都走这里）。
async function uploadFiles(fileList) { // 上传
    const files = Array.from(fileList || []).filter((f) => f && f.size > 0); // 过滤空文件
    if (!files.length) return; // 没有
    const fd = new FormData(); // 表单
    files.forEach((f) => fd.append('files[]', f, f.name)); // 逐个加入
    toast('正在上传 ' + files.length + ' 个文件…'); // 提示
    try { // 请求
        const res = await fetch(API + '/upload', {method: 'POST', body: fd}); // 上传
        const data = await res.json(); // 解析
        if (!data.ok) throw new Error(data.error || '上传失败'); // 错误
        handleUploaded(data.files); // 处理
    } catch (e) { // 失败
        toast('上传失败：' + e.message); // 提示
    } // 结束
} // 结束

// 处理上传结果，加入胶片条。
function handleUploaded(list) { // 入库
    if (!list || !list.length) {
        toast('没有可用的图片');
        return;
    } // 空
    let first = -1; // 第一张成功
    for (const f of list) { // 遍历
        if (!f.ok) {
            toast('跳过：' + f.name + '（' + (f.error || '无法读取') + '）');
            continue;
        } // 失败
        const file = {
            id: f.id,
            name: f.name,
            w: f.w,
            h: f.h,
            size: f.size,
            format: f.format,
            exif: f.exif || {},
            thumb: f.thumb,
            preview: f.preview,
            params: clone(state.defaults)
        }; // 文件对象
        state.files.push(file); // 加入
        if (first < 0) first = state.files.length - 1; // 记录第一张
        addRecent(file); // 最近
    } // 结束
    renderFilmstrip(); // 胶片条
    if (first >= 0) selectFile(first, true); // 选中第一张
} // 结束

// 载入演示图，供文档截图与验收。
async function loadDemo() { // ?demo=1
    try { // 请求
        const data = await fetch(API + '/demo').then((r) => r.json()); // 演示
        if (data.ok) handleUploaded(data.files); // 处理
    } catch (e) {
        toast('演示图加载失败：' + e.message);
    } // 失败
} // 结束

// 选择某张图。
function selectFile(index, resetParams) { // 切换
    if (index < 0 || index >= state.files.length) return; // 越界
    if (state.current >= 0 && state.files[state.current]) state.files[state.current].params = clone(state.params); // 保存当前参数
    state.current = index; // 下标
    const file = state.files[index]; // 文件
    state.params = clone(file.params || state.defaults); // 载入参数
    state.undo = [];
    state.redo = [];
    state.lastUndoAt = 0; // 清撤销
    state.original = new Image();
    state.original.src = file.preview || (CTX + '/api/image?id=' + file.id); // 原图预览
    state.processed = new Image(); // 结果清空
    state.hist = null;
    state.faceRect = null;
    state.fitPending = true; // 重置视图状态
    state.pan = {x: 0, y: 0}; // 居中
    $('#empty').style.display = 'none'; // 隐藏空状态
    syncAll();
    renderFilmstrip();
    updateInfo();
    updateUndoButtons(); // 同步界面
    scheduleRender(); // 渲染
} // 结束

// 胶片条。
function renderFilmstrip() { // 缩略图
    const box = $('#film-thumbs');
    if (!box) return; // 容器
    box.innerHTML = ''; // 清空
    state.files.forEach((f, i) => { // 遍历
        const t = el('div', 'thumb' + (i === state.current ? ' on' : '')); // 卡片
        const img = el('img');
        img.src = f.thumb;
        img.alt = f.name; // 图
        const cap = el('div', 'cap', f.name); // 文件名
        t.append(img, cap); // 排布
        t.addEventListener('click', () => selectFile(i)); // 点击切换
        box.appendChild(t); // 加入
    }); // 结束
    $('#film-count').textContent = state.files.length + ' 张'; // 数量
} // 结束

// 最近文件：服务端有列表，本地也留一份方便离线。
function addRecent(file) { // 最近
    state.recent = state.recent.filter((r) => r.id !== file.id); // 去重
    state.recent.unshift({id: file.id, name: file.name, w: file.w, h: file.h, format: file.format}); // 头插
    state.recent = state.recent.slice(0, 12); // 最多 12
    try {
        localStorage.setItem('xu_javaee_recent', JSON.stringify(state.recent));
    } catch (_) {
    } // 本地保存
    renderRecent(); // 刷新
} // 结束

// 画最近文件列表。
function renderRecent() { // 导入页
    const box = $('#recent-list');
    if (!box) return; // 节点
    box.innerHTML = ''; // 清空
    if (!state.recent.length) {
        box.appendChild(el('div', 'recent-item', '还没有最近文件。'));
        return;
    } // 空
    state.recent.forEach((r) => { // 遍历
        const item = el('div', 'recent-item'); // 行
        item.append(el('span', '', r.name), el('span', '', r.format + ' · ' + r.w + '×' + r.h)); // 文本
        item.addEventListener('click', () => {
            const i = state.files.findIndex((f) => f.id === r.id);
            if (i >= 0) selectFile(i);
        }); // 点击
        box.appendChild(item); // 加入
    }); // 结束
} // 结束

// ------------------------------ 查看器 --------------------------------------

// 主画布与上下文。
const viewCanvas = $('#view'); // 画布
const viewCtx = viewCanvas.getContext('2d'); // 2D 上下文

// 按 DPR 调整画布分辨率。
function resizeCanvas() { // 响应窗口
    const dpr = window.devicePixelRatio || 1; // 设备像素比
    const r = viewCanvas.getBoundingClientRect(); // CSS 尺寸
    viewCanvas.width = Math.max(1, Math.round(r.width * dpr)); // 物理宽
    viewCanvas.height = Math.max(1, Math.round(r.height * dpr)); // 物理高
    viewCtx.setTransform(dpr, 0, 0, dpr, 0, 0); // 坐标系缩放
    drawViewer(); // 重画
} // 结束

// 适应窗口。
function fitView() { // Ctrl+0
    const r = viewCanvas.getBoundingClientRect(); // 容器
    const iw = state.processed.naturalWidth || state.processed.width; // 图宽
    const ih = state.processed.naturalHeight || state.processed.height; // 图高
    if (!iw || !ih) return; // 没图
    state.fitZoom = Math.min((r.width - 24) / iw, (r.height - 24) / ih); // 适应比例
    state.zoom = Math.max(0.02, state.fitZoom); // 应用
    state.pan = {x: 0, y: 0}; // 居中
    updateHud();
    drawViewer(); // 更新
} // 结束

// 100%。
function zoom100() {
    state.zoom = 1;
    state.pan = {x: 0, y: 0};
    updateHud();
    drawViewer();
} // Ctrl+1

// 更新缩放显示。
function updateHud() { // HUD
    $('#hud-zoom').textContent = Math.round(state.zoom * 100) + '%'; // HUD
    $('#st-zoom').textContent = '缩放 ' + Math.round(state.zoom * 100) + '%'; // 状态栏
} // 结束

// 主绘制函数。
function drawViewer() { // 徐某的主舞台
    const r = viewCanvas.getBoundingClientRect(); // CSS 尺寸
    const cw = r.width, ch = r.height; // 宽高
    viewCtx.clearRect(0, 0, cw, ch); // 清空
    const img = state.processed; // 结果图
    const iw = img.naturalWidth || img.width;
    const ih = img.naturalHeight || img.height; // 尺寸
    if (!iw || !ih) return; // 没图
    const scale = state.zoom; // 缩放
    const dw = iw * scale, dh = ih * scale; // 显示尺寸
    const dx = (cw - dw) / 2 + state.pan.x; // 左上 x
    const dy = (ch - dh) / 2 + state.pan.y; // 左上 y
    viewCtx.imageSmoothingEnabled = true; // 平滑
    viewCtx.imageSmoothingQuality = 'high'; // 高质量
    if (state.compare && state.original && (state.original.naturalWidth || state.original.width)) { // 对比
        const splitX = cw * state.split; // 分割线
        viewCtx.save(); // 保存
        viewCtx.beginPath();
        viewCtx.rect(0, 0, splitX, ch);
        viewCtx.clip(); // 左半裁切
        const oiw = state.original.naturalWidth || state.original.width;
        const oih = state.original.naturalHeight || state.original.height; // 原图尺寸
        const odw = oiw * scale, odh = oih * scale; // 原图显示尺寸
        viewCtx.drawImage(state.original, (cw - odw) / 2 + state.pan.x, (ch - odh) / 2 + state.pan.y, odw, odh); // 原图
        viewCtx.restore(); // 恢复
        viewCtx.save(); // 保存
        viewCtx.beginPath();
        viewCtx.rect(splitX, 0, cw - splitX, ch);
        viewCtx.clip(); // 右半裁切
        viewCtx.drawImage(img, dx, dy, dw, dh); // 结果
        viewCtx.restore(); // 恢复
        viewCtx.strokeStyle = 'rgba(244,198,120,.95)';
        viewCtx.lineWidth = 2; // 金线
        viewCtx.beginPath();
        viewCtx.moveTo(splitX, 0);
        viewCtx.lineTo(splitX, ch);
        viewCtx.stroke(); // 画线
        viewCtx.fillStyle = 'rgba(244,198,120,.95)'; // 手柄色
        viewCtx.beginPath();
        viewCtx.arc(splitX, ch / 2, 9, 0, Math.PI * 2);
        viewCtx.fill(); // 手柄
        viewCtx.fillStyle = '#101820';
        viewCtx.font = '11px sans-serif';
        viewCtx.textAlign = 'center';
        viewCtx.fillText('↔', splitX, ch / 2 + 4); // 图标
    } else { // 普通
        viewCtx.drawImage(img, dx, dy, dw, dh); // 画图
    } // 结束
    if (state.faceRect) { // 人脸框
        const f = state.faceRect; // 区域
        const fx = dx + f.x * scale, fy = dy + f.y * scale, fw = f.w * scale, fh = f.h * scale; // 映射
        viewCtx.strokeStyle = 'rgba(120,220,160,.95)';
        viewCtx.lineWidth = 2;
        viewCtx.setLineDash([7, 5]); // 虚线
        viewCtx.strokeRect(fx, fy, fw, fh);
        viewCtx.setLineDash([]); // 画框
        viewCtx.fillStyle = 'rgba(120,220,160,.95)';
        viewCtx.font = '11px sans-serif';
        viewCtx.textAlign = 'left';
        viewCtx.fillText('face', fx + 4, fy + 14); // 标签
    } // 结束
    updateHud(); // 更新缩放
} // 结束

// 把鼠标位置换成图像坐标。
function imagePointFromEvent(e) { // 返回 {x,y} 或 null
    const r = viewCanvas.getBoundingClientRect(); // 容器
    const img = state.processed; // 结果
    const iw = img.naturalWidth || img.width;
    const ih = img.naturalHeight || img.height; // 尺寸
    if (!iw || !ih) return null; // 没图
    const cw = r.width, ch = r.height; // 宽高
    const dx = (cw - iw * state.zoom) / 2 + state.pan.x; // 左上
    const dy = (ch - ih * state.zoom) / 2 + state.pan.y; // 左上
    const x = Math.floor((e.clientX - r.left - dx) / state.zoom); // 图 x
    const y = Math.floor((e.clientY - r.top - dy) / state.zoom); // 图 y
    if (x < 0 || y < 0 || x >= iw || y >= ih) return null; // 界外
    return {x, y, iw, ih}; // 返回
} // 结束

// 吸管取样，显示并复制十六进制色值。
function pickColor(e) { // 点击画面
    const pt = imagePointFromEvent(e);
    if (!pt) return; // 坐标
    const off = document.createElement('canvas');
    off.width = pt.iw;
    off.height = pt.ih; // 离屏
    const octx = off.getContext('2d', {willReadFrequently: true}); // 上下文
    octx.drawImage(state.processed, 0, 0); // 画图
    const d = octx.getImageData(pt.x, pt.y, 1, 1).data; // 像素
    const hex = '#' + [d[0], d[1], d[2]].map((v) => v.toString(16).padStart(2, '0')).join('').toUpperCase(); // 十六进制
    toast('吸管：R' + d[0] + ' G' + d[1] + ' B' + d[2] + ' · ' + hex); // 提示
    if (navigator.clipboard) navigator.clipboard.writeText(hex).catch(() => {
    }); // 复制
} // 结束

// 拖拽状态。
let drag = null; // {mode,...}

// 绑定查看器事件。
function initViewer() { // 鼠标/滚轮
    viewCanvas.addEventListener('wheel', (e) => { // 滚轮
        e.preventDefault(); // 阻止页面滚动
        const r = viewCanvas.getBoundingClientRect(); // 容器
        const mx = e.clientX - r.left, my = e.clientY - r.top; // 鼠标
        const cw = r.width, ch = r.height; // 宽高
        const old = state.zoom; // 旧缩放
        const nz = Math.min(8, Math.max(0.03, old * Math.exp(-e.deltaY * 0.0012))); // 新缩放
        const cx = cw / 2 + state.pan.x, cy = ch / 2 + state.pan.y; // 图心
        state.pan.x += (mx - cx) * (1 - nz / old); // 光标锚定
        state.pan.y += (my - cy) * (1 - nz / old); // 光标锚定
        state.zoom = nz; // 应用
        drawViewer(); // 画
    }, {passive: false}); // 非被动监听
    viewCanvas.addEventListener('pointerdown', (e) => { // 按下
        if (state.eyedropper) {
            pickColor(e);
            return;
        } // 吸管
        const r = viewCanvas.getBoundingClientRect(); // 容器
        if (state.compare && Math.abs((e.clientX - r.left) - r.width * state.split) < 12) {
            drag = {mode: 'split'};
            return;
        } // 拖分割线
        drag = {mode: 'pan', startX: e.clientX, startY: e.clientY, panX: state.pan.x, panY: state.pan.y}; // 平移
        viewCanvas.classList.add('dragging'); // 光标
        viewCanvas.setPointerCapture(e.pointerId); // 捕获
    }); // 结束
    viewCanvas.addEventListener('pointermove', (e) => { // 移动
        if (!drag) return; // 没拖
        const r = viewCanvas.getBoundingClientRect(); // 容器
        if (drag.mode === 'split') {
            state.split = Math.min(0.98, Math.max(0.02, (e.clientX - r.left) / r.width));
            drawViewer();
            return;
        } // 分割
        state.pan.x = drag.panX + (e.clientX - drag.startX); // 平移 x
        state.pan.y = drag.panY + (e.clientY - drag.startY); // 平移 y
        drawViewer(); // 画
    }); // 结束
    viewCanvas.addEventListener('pointerup', (e) => { // 松开
        drag = null;
        viewCanvas.classList.remove('dragging');
        try {
            viewCanvas.releasePointerCapture(e.pointerId);
        } catch (_) {
        } // 清理
    }); // 结束
    viewCanvas.addEventListener('dblclick', () => fitView()); // 双击适应
    new ResizeObserver(resizeCanvas).observe($('#viewer')); // 尺寸变化
} // 结束

// ------------------------------ 直方图 --------------------------------------

// 画四通道直方图。
function drawHistogram() { // 右侧
    const c = $('#hist'); // 画布
    const ctx = c.getContext('2d'); // 上下文
    const dpr = window.devicePixelRatio || 1; // DPR
    const rect = c.getBoundingClientRect(); // 尺寸
    c.width = Math.max(1, Math.round(rect.width * dpr));
    c.height = Math.max(1, Math.round((rect.height || 130) * dpr)); // 物理尺寸
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0); // 坐标
    const w = rect.width, h = rect.height || 130; // CSS
    ctx.clearRect(0, 0, w, h); // 清空
    if (!state.hist) { // 无数据
        ctx.fillStyle = 'rgba(160,180,210,.35)';
        ctx.font = '12px sans-serif';
        ctx.textAlign = 'center';
        ctx.fillText('等待图片…', w / 2, h / 2);
        return; // 提示
    } // 结束
    const maxV = Math.max(...state.hist.r.slice(1, 255), ...state.hist.g.slice(1, 255), ...state.hist.b.slice(1, 255), ...state.hist.l.slice(1, 255), 1); // 最大值
    const draw = (arr, color, fill) => { // 画一条
        ctx.beginPath();
        ctx.moveTo(0, h); // 起点
        for (let i = 0; i < 256; i++) { // 逐桶
            const x = (i / 255) * w; // x
            const y = h - Math.min(1, arr[i] / maxV) * (h - 6); // y
            ctx.lineTo(x, y); // 连线
        } // 结束
        ctx.lineTo(w, h);
        ctx.closePath(); // 收尾
        ctx.fillStyle = fill;
        ctx.fill(); // 填充
        ctx.strokeStyle = color;
        ctx.lineWidth = 1;
        ctx.stroke(); // 描边
    }; // 结束
    draw(state.hist.l, 'rgba(230,238,250,.75)', 'rgba(230,238,250,.10)'); // 亮度
    draw(state.hist.r, 'rgba(255,110,110,.85)', 'rgba(255,80,80,.13)'); // 红
    draw(state.hist.g, 'rgba(110,240,160,.85)', 'rgba(80,255,150,.12)'); // 绿
    draw(state.hist.b, 'rgba(110,170,255,.85)', 'rgba(80,150,255,.13)'); // 蓝
} // 结束

// ------------------------------ 曲线编辑器 --------------------------------

// 规范化曲线点：接受 {x,y} 或 [x,y]，返回 {x,y} 数组。
function normalizeCurveJs(points) { // 徐某照抄引擎算法
    const pts = (points || []).map((p) => { // 逐点
        const x = Array.isArray(p) ? Number(p[0]) : Number(p.x); // 横
        const y = Array.isArray(p) ? Number(p[1]) : Number(p.y); // 纵
        return {x: Math.min(1, Math.max(0, x)), y: Math.min(1, Math.max(0, y))}; // 钳制
    }); // 结束
    pts.sort((a, b) => a.x - b.x); // 排序
    const out = []; // 去重
    for (const p of pts) if (!out.length || Math.abs(p.x - out[out.length - 1].x) > 1e-4) out.push(p); // 去重
    return out.length >= 2 ? out : [{x: 0, y: 0}, {x: 1, y: 1}]; // 兜底
} // 结束

// 单调三次 Hermite 采样，与 Java 版完全一致。
function sampleCurveJs(points, x) { // Fritsch-Carlson
    const pts = normalizeCurveJs(points); // 规范化
    const n = pts.length; // 点数
    if (x <= pts[0].x) return pts[0].y; // 左外
    if (x >= pts[n - 1].x) return pts[n - 1].y; // 右外
    let i = 0;
    while (i < n - 2 && x > pts[i + 1].x) i++; // 找区间
    const x0 = pts[i].x, y0 = pts[i].y, x1 = pts[i + 1].x, y1 = pts[i + 1].y; // 端点
    const h = Math.max(1e-6, x1 - x0);
    const t = (x - x0) / h; // 宽/位置
    const d0 = i > 0 ? (y0 - pts[i - 1].y) / Math.max(1e-6, x0 - pts[i - 1].x) : (y1 - y0) / h; // 左切线
    const d1 = i + 2 < n ? (pts[i + 2].y - y1) / Math.max(1e-6, pts[i + 2].x - x1) : (y1 - y0) / h; // 右切线
    const slope = (y1 - y0) / h; // 斜率
    const m0 = d0 * slope <= 0 ? 0 : d0;
    const m1 = d1 * slope <= 0 ? 0 : d1; // 限制
    const t2 = t * t, t3 = t2 * t; // 幂
    const v = (2 * t3 - 3 * t2 + 1) * y0 + (t3 - 2 * t2 + t) * h * m0 + (-2 * t3 + 3 * t2) * y1 + (t3 - t2) * h * m1; // Hermite
    return Math.min(1, Math.max(0, v)); // 钳制
} // 结束

// 通道颜色。
function curveColor(ch) {
    return ch === 'red' ? '#ff7b7b' : ch === 'green' ? '#7bffa0' : ch === 'blue' ? '#7bb8ff' : '#e8f0fb';
} // 颜色

// 画曲线编辑区。
function drawCurve() { // 右侧
    if (!state.params || !state.params.curve) return; // 未初始化
    const c = $('#curve');
    if (!c) return; // 画布
    const ctx = c.getContext('2d'); // 上下文
    const dpr = window.devicePixelRatio || 1; // DPR
    const rect = c.getBoundingClientRect(); // 尺寸
    c.width = Math.max(1, Math.round(rect.width * dpr));
    c.height = Math.max(1, Math.round((rect.height || 260) * dpr)); // 物理
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0); // 坐标
    const w = rect.width, h = rect.height || 260; // CSS
    ctx.clearRect(0, 0, w, h); // 清空
    ctx.fillStyle = 'rgba(0,0,0,0.08)';
    ctx.fillRect(0, 0, w, h); // 底
    ctx.strokeStyle = 'rgba(160,180,210,.18)';
    ctx.lineWidth = 1; // 网格
    for (let i = 1; i < 4; i++) { // 四等分
        ctx.beginPath();
        ctx.moveTo((w * i) / 4, 0);
        ctx.lineTo((w * i) / 4, h);
        ctx.stroke(); // 竖
        ctx.beginPath();
        ctx.moveTo(0, (h * i) / 4);
        ctx.lineTo(w, (h * i) / 4);
        ctx.stroke(); // 横
    } // 结束
    ctx.setLineDash([4, 4]);
    ctx.strokeStyle = 'rgba(200,215,235,.35)'; // 对角线
    ctx.beginPath();
    ctx.moveTo(0, h);
    ctx.lineTo(w, 0);
    ctx.stroke();
    ctx.setLineDash([]); // 画
    const ch = state.curveChannel; // 通道
    const pts = state.params.curve[ch] || [{x: 0, y: 0}, {x: 1, y: 1}]; // 点
    ctx.beginPath();
    ctx.strokeStyle = curveColor(ch);
    ctx.lineWidth = 2.2; // 曲线
    for (let i = 0; i <= 256; i++) { // 采样
        const x = i / 256;
        const y = sampleCurveJs(pts, x); // 值
        const px = x * w;
        const py = (1 - y) * h; // 坐标
        if (i === 0) ctx.moveTo(px, py); else ctx.lineTo(px, py); // 连线
    } // 结束
    ctx.stroke(); // 画曲线
    normalizeCurveJs(pts).forEach((p, idx) => { // 控制点
        const px = p.x * w, py = (1 - p.y) * h; // 坐标
        ctx.beginPath();
        ctx.arc(px, py, idx === state.curveDrag ? 6 : 4.5, 0, Math.PI * 2); // 圆
        ctx.fillStyle = idx === state.curveDrag ? '#f4c678' : '#0f1724'; // 填充
        ctx.fill();
        ctx.strokeStyle = curveColor(ch);
        ctx.lineWidth = 2;
        ctx.stroke(); // 描边
    }); // 结束
} // 结束

// 曲线坐标归一。
function curvePoint(e) { // 返回 0..1
    const c = $('#curve');
    const r = c.getBoundingClientRect(); // 容器
    return {
        x: Math.min(1, Math.max(0, (e.clientX - r.left) / r.width)),
        y: Math.min(1, Math.max(0, 1 - (e.clientY - r.top) / r.height)),
        w: r.width,
        h: r.height
    }; // 归一
} // 结束

// 找最近控制点。
function nearestCurvePoint(pts, x, y, r) { // 屏幕距离
    let best = -1, bestD = Infinity; // 最佳
    pts.forEach((p, i) => {
        const d = Math.hypot((p.x - x) * r.w, (p.y - y) * r.h);
        if (d < bestD) {
            bestD = d;
            best = i;
        }
    }); // 遍历
    return bestD <= 12 ? best : -1; // 阈值
} // 结束

// 初始化曲线交互。
function initCurve() { // 编辑器
    const c = $('#curve'); // 画布
    let dragging = false; // 拖动中
    c.addEventListener('contextmenu', (e) => e.preventDefault()); // 禁止右键菜单
    c.addEventListener('pointerdown', (e) => { // 按下
        if (!state.params || !state.params.curve) return; // 未初始化
        const p = curvePoint(e); // 坐标
        const ch = state.curveChannel; // 通道
        if (!Array.isArray(state.params.curve[ch])) state.params.curve[ch] = [{x: 0, y: 0}, {x: 1, y: 1}]; // 兜底
        const pts = state.params.curve[ch]; // 点
        const idx = nearestCurvePoint(normalizeCurveJs(pts), p.x, p.y, p); // 最近点
        if (e.button === 2) { // 右键删除
            const norm = normalizeCurveJs(pts); // 规范副本
            if (idx > 0 && idx < norm.length - 1) {
                pushUndoOnce();
                state.params.curve[ch] = norm;
                state.params.curve[ch].splice(idx, 1);
                drawCurve();
                scheduleRender();
            } // 删除
            return; // 结束
        } // 结束
        pushUndoOnce(); // 记撤销
        state.params.curve[ch] = normalizeCurveJs(pts); // 统一成对象
        const norm = state.params.curve[ch]; // 规范点
        if (idx >= 0) {
            state.curveDrag = idx;
        } // 拖已有点
        else {
            norm.push({x: p.x, y: p.y});
            norm.sort((a, b) => a.x - b.x);
            state.curveDrag = norm.findIndex((q) => Math.abs(q.x - p.x) < 1e-6);
        } // 新增
        dragging = true;
        c.setPointerCapture(e.pointerId);
        drawCurve(); // 开始
    }); // 结束
    c.addEventListener('pointermove', (e) => { // 移动
        if (!dragging || state.curveDrag < 0) return; // 没拖
        const p = curvePoint(e); // 坐标
        const pts = state.params.curve[state.curveChannel]; // 点
        const i = state.curveDrag; // 下标
        if (!pts || !pts[i]) return; // 防越界
        const minX = i > 0 ? pts[i - 1].x + 0.004 : 0; // 左界
        const maxX = i < pts.length - 1 ? pts[i + 1].x - 0.004 : 1; // 右界
        pts[i].x = Math.min(maxX, Math.max(minX, p.x)); // x
        pts[i].y = p.y; // y
        drawCurve(); // 重画
    }); // 结束
    c.addEventListener('pointerup', (e) => { // 松开
        if (dragging) {
            dragging = false;
            state.curveDrag = -1;
            drawCurve();
            scheduleRender();
        } // 结束
        try {
            c.releasePointerCapture(e.pointerId);
        } catch (_) {
        } // 释放
    }); // 结束
    $$('#curve-channels button').forEach((b) => { // 通道按钮
        b.addEventListener('click', () => { // 点击
            state.curveChannel = b.dataset.ch; // 切换
            $$('#curve-channels button').forEach((x) => x.classList.toggle('on', x === b)); // 高亮
            drawCurve(); // 重画
        }); // 结束
    }); // 结束
    const ce = $('#curve-enabled'); // 开关
    if (ce) ce.addEventListener('change', (e) => {
        pushUndoOnce();
        state.params.curve.enabled = e.target.checked;
        scheduleRender();
    }); // 绑定
} // 结束

// ------------------------------ 各页签 --------------------------------------

// 导入页。
function buildImportTab(panel) { // 第一个页签
    const drop = el('div', 'dropzone'); // 拖放区
    drop.innerHTML = '<b>拖放图片到这里</b><span>也可以粘贴剪贴板图片，或点下面的按钮</span>'; // 文本
    drop.addEventListener('dragover', (e) => {
        e.preventDefault();
        drop.classList.add('drag');
    }); // 拖入
    drop.addEventListener('dragleave', () => drop.classList.remove('drag')); // 拖出
    drop.addEventListener('drop', (e) => {
        e.preventDefault();
        drop.classList.remove('drag');
        uploadFiles(e.dataTransfer.files);
    }); // 放下
    panel.appendChild(drop); // 挂上
    const row = addButtonRow(panel); // 按钮行
    addButton(row, '打开图片', () => $('#file-input').click(), 'primary'); // 单张/多张
    addButton(row, '打开文件夹', () => $('#folder-input').click()); // 文件夹
    const row2 = addButtonRow(panel); // 第二行
    addButton(row2, '载入演示图', loadDemo); // 演示
    addButton(row2, '清空列表', () => {
        state.files = [];
        state.current = -1;
        state.processed = new Image();
        state.original = new Image();
        state.hist = null;
        renderFilmstrip();
        $('#empty').style.display = 'flex';
        drawViewer();
        drawHistogram();
        updateInfo();
    }); // 清空
    const sec = addSection(panel, '最近文件', '只保存文件名与尺寸，图片仍在服务端会话目录。'); // 最近
    const list = el('div', 'recent-list');
    list.id = 'recent-list';
    sec.appendChild(list); // 列表
    renderRecent(); // 渲染
    const sec2 = addSection(panel, 'EXIF', 'JavaEE 版由 ImageIO 解码，标准 EXIF 字段暂不解析。'); // EXIF
    const ex = el('div', 'info');
    ex.id = 'exif-box';
    ex.textContent = '打开图片后显示。';
    sec2.appendChild(ex); // 内容
} // 结束

// 快速页。
function buildQuickTab(panel) { // 常用影调
    const s1 = addSection(panel, '基础影调'); // 分组
    addSlider(s1, '曝光', 'exposure', -5, 5, 0.01, ' EV', 2); // 曝光
    addSlider(s1, '对比度', 'contrast', -100, 100, 1); // 对比
    addSlider(s1, '高光', 'highlights', -100, 100, 1); // 高光
    addSlider(s1, '阴影', 'shadows', -100, 100, 1); // 阴影
    addSlider(s1, '白色色阶', 'whites', -100, 100, 1); // 白
    addSlider(s1, '黑色色阶', 'blacks', -100, 100, 1); // 黑
    addSlider(s1, '亮度', 'brightness', -100, 100, 1); // 亮度
    const s2 = addSection(panel, '颜色与细节'); // 分组
    addSlider(s2, '饱和度', 'saturation', -100, 100, 1); // 饱和
    addSlider(s2, '自然饱和度', 'vibrance', -100, 100, 1); // 自然饱和
    addSlider(s2, '清晰度', 'clarity', -100, 100, 1); // 清晰
    addSlider(s2, '锐化', 'sharpenAmount', 0, 200, 1); // 锐化
    addSlider(s2, '降噪', 'denoiseLuma', 0, 100, 1); // 降噪
    addCheck(s2, '暗角', 'vignetteEnabled'); // 暗角
    addSlider(s2, '暗角强度', 'vignetteAmount', -100, 100, 1); // 强度
    const row = addButtonRow(panel); // 重置
    addButton(row, '重置快速参数', () => resetKeys(['exposure', 'contrast', 'highlights', 'shadows', 'whites', 'blacks', 'brightness', 'saturation', 'vibrance', 'clarity', 'sharpenAmount', 'denoiseLuma', 'vignetteEnabled', 'vignetteAmount'])); // 重置
} // 结束

// 胶片页：15 款胶片 + 7 款相纸。
function buildFilmTab(panel) { // 徐某最看重
    const s1 = addSection(panel, '胶片', '15 款 + 无；点击卡片切换。'); // 胶片
    const grid = el('div', 'card-grid');
    grid.id = 'film-grid';
    s1.appendChild(grid); // 网格
    buildStockCards(grid, () => state.meta.films, 'filmStock'); // 生成
    addSlider(s1, '强度', 'filmStrength', 0, 1, 0.01, '', 2); // 强度
    addSlider(s1, '胶片曝光', 'filmExposure', -3, 3, 0.05, ' EV', 2); // 曝光
    addCheck(s1, '自动测光（中位亮度）', 'autoExposure'); // 自动
    const s2 = addSection(panel, '相纸', '7 款 + 无。'); // 相纸
    const grid2 = el('div', 'card-grid');
    grid2.id = 'print-grid';
    s2.appendChild(grid2); // 网格
    buildStockCards(grid2, () => state.meta.prints, 'printStock'); // 生成
    addSlider(s2, '放大曝光', 'printExposure', -3, 3, 0.05, ' EV', 2); // 放大
    addSlider(s2, '黄滤镜', 'printY', -100, 100, 1); // 黄
    addSlider(s2, '洋红滤镜', 'printM', -100, 100, 1); // 洋红
    addSlider(s2, '预闪', 'preflash', 0, 100, 1); // 预闪
    addCheck(s2, 'EDR 扩展动态范围', 'edrEnabled'); // EDR
    const s3 = addSection(panel, '空间质感'); // 空间
    addCheck(s3, '颗粒', 'grainEnabled'); // 颗粒
    addSlider(s3, '颗粒强度', 'grainAmount', 0, 100, 1); // 强度
    addSlider(s3, '颗粒大小', 'grainSize', 0.5, 4, 0.1, '', 1); // 大小
    addSlider(s3, '粗糙度', 'grainRoughness', 0, 100, 1); // 粗糙
    addSlider(s3, '彩色颗粒', 'grainColor', 0, 100, 1); // 彩色
    addCheck(s3, '光晕 Halation', 'halationEnabled'); // 光晕
    addSlider(s3, '光晕强度', 'halationAmount', 0, 100, 1); // 强度
    addSlider(s3, '光晕范围', 'halationScale', 0.2, 4, 0.05, '', 2); // 范围
    addSlider(s3, '高光保护', 'halationProtect', 0, 10, 1); // 保护
    addCheck(s3, '眩光 Glare', 'glareEnabled'); // 眩光
    addSlider(s3, '眩光强度', 'glareAmount', 0, 100, 1); // 强度
    addSlider(s3, '眩光阈值', 'glareThreshold', 0, 100, 1); // 阈值
    addCheck(s3, '柔光镜', 'diffusionEnabled'); // 柔光镜
    addSelect(s3, '柔光类型', 'diffusionType', [{id: 0, nameZh: '黑柔'}, {id: 1, nameZh: '白柔'}, {
        id: 2,
        nameZh: '珠光'
    }], 'id', 'nameZh'); // 类型
    addSlider(s3, '柔光强度', 'diffusionStrength', 0, 100, 1); // 强度
    addCheck(s3, '对比遮罩', 'contrastMaskEnabled'); // 遮罩
    addSlider(s3, '高光扩展', 'contrastMaskHighlights', -100, 100, 1); // 高光
    addSlider(s3, '阴影压缩', 'contrastMaskShadows', -100, 100, 1); // 阴影
    addCheck(s3, '场景宽容度', 'sceneLatitudeEnabled'); // 宽容度
    addSlider(s3, '高光容纳', 'sceneHighRoom', 0, 10, 0.1, '', 1); // 高光
    addSlider(s3, '阴影容纳', 'sceneShadowRoom', 0, 10, 0.1, '', 1); // 阴影
    addSlider(s3, '过渡柔和', 'sceneRolloff', 1, 8, 0.1, '', 1); // 过渡
    addSlider(s3, '镜头柔化', 'lensBlur', 0, 100, 1); // 柔化
    addCheck(s3, '暗角', 'vignetteEnabled'); // 暗角
    addSlider(s3, '暗角强度', 'vignetteAmount', -100, 100, 1); // 强度
    addSlider(s3, '暗角中心', 'vignetteMidpoint', 0, 100, 1); // 中心
    addSlider(s3, '暗角羽化', 'vignetteFeather', 0, 100, 1); // 羽化
} // 结束

// 胶片/相纸卡片。
function buildStockCards(container, provider, key) { // 生成卡片
    container.innerHTML = ''; // 清空
    const items = provider() || []; // 数据
    items.forEach((item) => { // 遍历
        const b = el('button', 'stock-card'); // 卡片
        b.dataset.id = item.id; // id
        b.dataset.key = key; // 参数键
        b.appendChild(el('b', '', item.nameZh)); // 中文名
        b.appendChild(el('small', '', item.group + (item.mono ? ' · 黑白' : ''))); // 分组
        b.addEventListener('click', () => {
            pushUndoOnce();
            state.params[key] = item.id;
            scheduleRender();
            updateStockSelection();
        }); // 点击
        container.appendChild(b); // 加入
    }); // 结束
} // 结束

// 更新卡片选中态。
function updateStockSelection() { // 同步
    $$('.stock-card').forEach((b) => {
        const key = b.dataset.key;
        b.classList.toggle('on', !!(state.params && state.params[key] === b.dataset.id));
    }); // 比较
} // 结束

// 明暗页。
function buildToneTab(panel) { // 曲线在右侧
    const s = addSection(panel, '影调', '曝光走线性光，其余为 LUT。'); // 分组
    addSlider(s, '曝光', 'exposure', -5, 5, 0.01, ' EV', 2); // 曝光
    addSlider(s, '亮度', 'brightness', -100, 100, 1); // 亮度
    addSlider(s, '对比度', 'contrast', -100, 100, 1); // 对比
    addSlider(s, '高光', 'highlights', -100, 100, 1); // 高光
    addSlider(s, '阴影', 'shadows', -100, 100, 1); // 阴影
    addSlider(s, '白色色阶', 'whites', -100, 100, 1); // 白
    addSlider(s, '黑色色阶', 'blacks', -100, 100, 1); // 黑
    const s2 = addSection(panel, '黑白场与伽马'); // 第二组
    addSlider(s2, '黑场', 'blackPoint', 0, 0.5, 0.005, '', 3); // 黑场
    addSlider(s2, '白场', 'whitePoint', 0.5, 1, 0.005, '', 3); // 白场
    addSlider(s2, '伽马', 'gamma', 0.1, 3, 0.01, '', 2); // 伽马
    addCheck(s2, '启用曲线', 'curve.enabled'); // 曲线开关
    const row = addButtonRow(panel); // 重置
    addButton(row, '重置曲线', () => {
        pushUndoOnce();
        state.params.curve = clone(state.defaults.curve);
        syncAll();
        scheduleRender();
    }); // 重置曲线
    addButton(row, '重置明暗', () => resetKeys(['exposure', 'brightness', 'contrast', 'highlights', 'shadows', 'whites', 'blacks', 'blackPoint', 'whitePoint', 'gamma'])); // 重置
} // 结束

// 颜色页。
function buildColorTab(panel) { // 最长一页
    const s0 = addSection(panel, '白平衡', '色温 2000–12000K；色调正=洋红。'); // 白平衡
    addCheck(s0, '启用白平衡', 'wbEnabled'); // 开关
    addSlider(s0, '色温', 'temperature', 2000, 12000, 50, ' K'); // 色温
    addSlider(s0, '色调', 'tint', -100, 100, 1); // 色调
    addSlider(s0, '红微调', 'wbShiftR', -100, 100, 1); // 红
    addSlider(s0, '绿微调', 'wbShiftG', -100, 100, 1); // 绿
    addSlider(s0, '蓝微调', 'wbShiftB', -100, 100, 1); // 蓝
    const row = addButtonRow(s0); // 自动
    addButton(row, '灰世界自动白平衡', autoWhiteBalance); // 自动
    addButton(row, '重置白平衡', () => resetKeys(['temperature', 'tint', 'wbShiftR', 'wbShiftG', 'wbShiftB'])); // 重置
    const s1 = addSection(panel, '色彩'); // 色彩
    addSlider(s1, '饱和度', 'saturation', -100, 100, 1); // 饱和
    addSlider(s1, '自然饱和度', 'vibrance', -100, 100, 1); // 自然
    addSlider(s1, '色相偏移', 'hueShift', -180, 180, 1, '°'); // 色相
    const s2 = addSection(panel, '三色调平衡', '阴影/中间调/高光，每项 R/G/B。'); // 三色调
    ['colorBalanceShadow', 'colorBalanceMid', 'colorBalanceHigh'].forEach((key, gi) => { // 三组
        const name = ['阴影', '中间调', '高光'][gi]; // 名称
        ['R', 'G', 'B'].forEach((ch, ci) => addSlider(s2, name + ' ' + ch, key + '.' + ci, -100, 100, 1)); // 三项
    }); // 结束
    const s3 = addSection(panel, '分离色调'); // 分离
    addCheck(s3, '启用分离色调', 'splitToneEnabled'); // 开关
    addSlider(s3, '阴影色相', 'splitShadowHue', 0, 360, 1, '°'); // 色相
    addSlider(s3, '阴影饱和', 'splitShadowSat', 0, 100, 1); // 饱和
    addSlider(s3, '高光色相', 'splitHighlightHue', 0, 360, 1, '°'); // 色相
    addSlider(s3, '高光饱和', 'splitHighlightSat', 0, 100, 1); // 饱和
    addSlider(s3, '平衡', 'splitBalance', -100, 100, 1); // 平衡
    const s4 = addSection(panel, 'HSL 八色区', '红橙黄绿青蓝紫洋红；每区色相/饱和/明度。'); // HSL
    const bandNames = ['红', '橙', '黄', '绿', '青', '蓝', '紫', '洋红']; // 名称
    bandNames.forEach((name, i) => { // 八区
        const sub = el('div', 'section'); // 子分组
        sub.appendChild(el('h4', '', name + ' ' + (i * 45 + 22.5) + '°')); // 标题
        addSlider(sub, '色相', 'hsl.' + i + '.0', -100, 100, 1); // 色相
        addSlider(sub, '饱和', 'hsl.' + i + '.1', -100, 100, 1); // 饱和
        addSlider(sub, '明度', 'hsl.' + i + '.2', -100, 100, 1); // 明度
        s4.appendChild(sub); // 加入
    }); // 结束
    const row2 = addButtonRow(panel); // 重置
    addButton(row2, '重置颜色', () => resetKeys(['saturation', 'vibrance', 'hueShift', 'splitToneEnabled', 'splitShadowHue', 'splitShadowSat', 'splitHighlightHue', 'splitHighlightSat', 'splitBalance', 'colorBalanceShadow', 'colorBalanceMid', 'colorBalanceHigh', 'hsl'])); // 重置
} // 结束

// 细节页。
function buildDetailTab(panel) { // 卷积族
    const s = addSection(panel, '局部细节'); // 分组
    addSlider(s, '清晰度', 'clarity', -100, 100, 1); // 清晰
    addSlider(s, '去雾', 'dehaze', -100, 100, 1); // 去雾
    addSlider(s, '纹理', 'texture', -100, 100, 1); // 纹理
    const s2 = addSection(panel, '锐化'); // 锐化
    addSlider(s2, '强度', 'sharpenAmount', 0, 200, 1); // 强度
    addSlider(s2, '半径', 'sharpenRadius', 0.3, 10, 0.1, ' px', 1); // 半径
    addSlider(s2, '阈值', 'sharpenThreshold', 0, 100, 1); // 阈值
    const s3 = addSection(panel, '降噪', '亮度双边 + 色度差混合。'); // 降噪
    addSlider(s3, '亮度降噪', 'denoiseLuma', 0, 100, 1); // 亮度
    addSlider(s3, '色彩降噪', 'denoiseChroma', 0, 100, 1); // 色彩
    const row = addButtonRow(panel); // 重置
    addButton(row, '重置细节', () => resetKeys(['clarity', 'dehaze', 'texture', 'sharpenAmount', 'sharpenRadius', 'sharpenThreshold', 'denoiseLuma', 'denoiseChroma'])); // 重置
} // 结束

// 特效页。
function buildEffectsTab(panel) { // 13 种
    const s = addSection(panel, '特效'); // 分组
    const names = (state.meta && state.meta.effects) ? state.meta.effects : ['无']; // 名称表
    addSelect(s, '类型', 'effectType', names.map((name, i) => ({id: i, nameZh: i + ' · ' + name})), 'id', 'nameZh'); // 类型
    addSlider(s, '强度', 'effectAmount', 0, 100, 1); // 强度
    addSlider(s, '半径', 'effectRadius', 0, 100, 1); // 半径
    addSlider(s, '角度', 'effectAngle', -180, 180, 1, '°'); // 角度
    addSlider(s, '色调分离级数', 'posterizeLevels', 2, 32, 1); // 级数
    addSlider(s, '二值化阈值', 'thresholdValue', 0, 255, 1); // 阈值
    addCheck(s, '自适应阈值', 'thresholdAdaptive'); // 自适应
    addCheck(s, 'Sobel 叠加到彩图', 'sobelOverlay'); // 叠加
    addSlider(s, '像素块大小', 'pixelSize', 2, 256, 1, ' px'); // 像素
    addColor(s, '双色调暗部', 'duotoneShadow'); // 暗部
    addColor(s, '双色调高光', 'duotoneHighlight'); // 高光
    addSlider(s, '柔光阈值', 'softGlowThreshold', 0, 100, 1); // 柔光
    const row = addButtonRow(panel); // 重置
    addButton(row, '关闭特效', () => {
        pushUndoOnce();
        state.params.effectType = 0;
        syncAll();
        scheduleRender();
    }); // 关闭
    addButton(row, '重置特效参数', () => resetKeys(['effectAmount', 'effectRadius', 'effectAngle', 'posterizeLevels', 'thresholdValue', 'thresholdAdaptive', 'sobelOverlay', 'pixelSize', 'duotoneShadow', 'duotoneHighlight', 'softGlowThreshold'])); // 重置
} // 结束

// 几何页。
function buildGeometryTab(panel) { // 几何
    const s = addSection(panel, '方向'); // 分组
    addSelect(s, '90° 旋转', 'quarterTurns', [{id: 0, nameZh: '0°'}, {id: 1, nameZh: '90°'}, {
        id: 2,
        nameZh: '180°'
    }, {id: 3, nameZh: '270°'}], 'id', 'nameZh'); // 旋转
    addSlider(s, '任意角校正', 'straighten', -45, 45, 0.1, '°', 1); // 校正
    addCheck(s, '水平翻转', 'flipH'); // 水平
    addCheck(s, '垂直翻转', 'flipV'); // 垂直
    const s2 = addSection(panel, '裁剪', '归一化矩形 0..1。'); // 裁剪
    addCheck(s2, '启用裁剪', 'cropEnabled'); // 开关
    addSlider(s2, '左', 'cropX', 0, 0.99, 0.005, '', 3); // 左
    addSlider(s2, '上', 'cropY', 0, 0.99, 0.005, '', 3); // 上
    addSlider(s2, '宽', 'cropW', 0.001, 1, 0.005, '', 3); // 宽
    addSlider(s2, '高', 'cropH', 0.001, 1, 0.005, '', 3); // 高
    const s3 = addSection(panel, '输出'); // 输出
    addCheck(s3, '启用缩放', 'resizeEnabled'); // 开关
    addNumber(s3, '目标宽', 'resizeWidth', 0, 60000, 1, ' px'); // 宽
    addNumber(s3, '目标高', 'resizeHeight', 0, 60000, 1, ' px'); // 高
    addCheck(s3, '保持宽高比', 'resizeKeepAspect'); // 比例
    addSelect(s3, '色彩空间', 'colorSpace', (state.meta && state.meta.colorSpaces) ? state.meta.colorSpaces : ['sRGB']); // 空间
    const row = addButtonRow(panel); // 重置
    addButton(row, '重置几何', () => resetKeys(['quarterTurns', 'straighten', 'flipH', 'flipV', 'cropEnabled', 'cropX', 'cropY', 'cropW', 'cropH', 'resizeEnabled', 'resizeWidth', 'resizeHeight', 'resizeKeepAspect', 'colorSpace'])); // 重置
} // 结束

// 视觉页。
function buildCvTab(panel) { // CV 工具
    const s = addSection(panel, '灰度与滤波'); // 分组
    addCheck(s, '启用视觉工具', 'cvEnabled'); // 总开关
    addCheck(s, '灰度化', 'cvUseGray'); // 灰度
    addNumber(s, '红权重', 'grayWeightR', -10, 10, 1); // 红
    addNumber(s, '绿权重', 'grayWeightG', -10, 10, 1); // 绿
    addNumber(s, '蓝权重', 'grayWeightB', -10, 10, 1); // 蓝
    addSlider(s, '均值半径', 'meanRadius', 0, 50, 1, ' px'); // 均值
    addSlider(s, '伽马', 'cvGamma', 0.1, 3, 0.01, '', 2); // 伽马
    const s2 = addSection(panel, '函数变换'); // 函数
    addSelect(s2, '类型', 'cvToneFunction', [{id: 0, nameZh: '对数'}, {id: 1, nameZh: '反色'}, {
        id: 2,
        nameZh: '分段线性'
    }, {id: 3, nameZh: '色调分离'}, {id: 4, nameZh: '伪彩色'}], 'id', 'nameZh'); // 类型
    addSlider(s2, '参数', 'cvToneParam', 0, 100, 1); // 参数
    const s3 = addSection(panel, '人脸'); // 人脸
    addCheck(s3, '肤色定位', 'faceDetectEnabled'); // 定位
    addCheck(s3, '人脸柔化提亮', 'faceEnhance'); // 增强
    const row = addButtonRow(s3); // 按钮
    addButton(row, '立即检测', () => {
        pushUndoOnce();
        state.params.faceDetectEnabled = true;
        syncAll();
        scheduleRender();
    }); // 检测
    addButton(row, '关闭视觉工具', () => {
        pushUndoOnce();
        state.params.cvEnabled = false;
        state.params.faceDetectEnabled = false;
        state.params.faceEnhance = false;
        syncAll();
        scheduleRender();
    }); // 关闭
    const row2 = addButtonRow(panel); // 重置
    addButton(row2, '重置视觉', () => resetKeys(['cvEnabled', 'cvUseGray', 'grayWeightR', 'grayWeightG', 'grayWeightB', 'meanRadius', 'cvGamma', 'cvToneFunction', 'cvToneParam', 'faceDetectEnabled', 'faceEnhance'])); // 重置
} // 结束

// 水印区：放在预设页上方。
function buildWatermarkSection(panel) { // 水印
    const s = addSection(panel, '水印', '文字或图片；九宫格/平铺。'); // 分组
    addCheck(s, '启用水印', 'wmEnabled'); // 开关
    addText(s, '文字', 'wmText', 'XuVision Studio · 徐某'); // 文字
    addSelect(s, '字体', 'wmFontFamily', ['Microsoft YaHei', 'SimHei', 'SimSun', 'KaiTi', 'Arial', 'Segoe UI', 'Times New Roman']); // 字体
    addSlider(s, '字号（短边%）', 'wmSize', 0.5, 30, 0.1, '%', 1); // 字号
    addColor(s, '颜色', 'wmColor'); // 颜色
    addSlider(s, '不透明度', 'wmOpacity', 0, 100, 1, '%'); // 透明度
    const positions = (state.meta && state.meta.positions) ? state.meta.positions : ['右下']; // 位置表
    addSelect(s, '位置', 'wmPosition', positions.map((name, i) => ({id: i, nameZh: name})), 'id', 'nameZh'); // 位置
    addSlider(s, '旋转', 'wmRotation', -180, 180, 1, '°'); // 旋转
    addSlider(s, '边距（短边%）', 'wmMargin', 0, 40, 0.5, '%', 1); // 边距
    addCheck(s, '平铺', 'wmTile'); // 平铺
    const row = addButtonRow(s); // 图片水印
    addButton(row, '选择图片水印', () => $('#wm-image-input').click()); // 选择
    const name = el('div', 'sub');
    name.id = 'wm-image-name';
    name.textContent = '未选择图片水印';
    s.appendChild(name); // 名称
    addSlider(s, '图片宽度（画面%）', 'wmImageScale', 1, 100, 1, '%'); // 比例
    register(() => {
        const n = $('#wm-image-name');
        if (n) n.textContent = state.params.wmImagePath ? ('图片水印：' + String(state.params.wmImagePath)) : '未选择图片水印';
    }); // 同步
} // 结束

// 预设页：预设 + 水印 + 编辑辅助。
function buildPresetsTab(panel) { // 预设
    const s = addSection(panel, '预设', '内置 8 个不可删除；用户预设存服务端 JSON。'); // 分组
    const list = el('div', 'preset-list');
    list.id = 'preset-list';
    s.appendChild(list); // 列表
    const row = addButtonRow(s); // 保存
    const input = el('input');
    input.type = 'text';
    input.placeholder = '新预设名';
    input.id = 'preset-name';
    input.style.flex = '1'; // 名称
    row.appendChild(input); // 加入
    addButton(row, '保存当前参数', savePreset, 'primary'); // 保存
    const row2 = addButtonRow(s); // 导入导出
    addButton(row2, '导入预设', () => $('#preset-import-input').click()); // 导入
    addButton(row2, '导出预设', exportPresets); // 导出
    renderPresets(); // 渲染
    buildWatermarkSection(panel); // 水印
    const s2 = addSection(panel, '编辑辅助'); // 辅助
    const row3 = addButtonRow(s2); // 按钮
    addButton(row3, '复制设置', () => {
        state.clipboard = clone(state.params);
        toast('已复制当前设置');
    }); // 复制
    addButton(row3, '粘贴设置', () => {
        if (!state.clipboard) {
            toast('剪贴板为空');
            return;
        }
        pushUndoOnce();
        state.params = clone(state.clipboard);
        syncAll();
        scheduleRender();
        toast('已粘贴设置');
    }); // 粘贴
    const row4 = addButtonRow(s2); // 重置
    addButton(row4, '重置全部参数', resetAll, 'primary'); // 重置
    addButton(row4, '导出当前 JSON', saveParamsJson); // 保存参数
} // 结束

// 批量重置指定键。
function resetKeys(keys) { // 重置
    pushUndoOnce(); // 撤销
    keys.forEach((k) => setPathValue(state.params, k, clone(getPath(state.defaults, k)))); // 逐个恢复
    syncAll();
    scheduleRender();
    toast('已重置所选参数'); // 刷新
} // 结束

// 重置全部。
function resetAll() { // 出厂
    pushUndoOnce(); // 撤销
    state.params = clone(state.defaults); // 默认
    syncAll();
    scheduleRender();
    toast('已重置全部参数'); // 刷新
} // 结束

// 保存参数 JSON 到本地。
function saveParamsJson() { // Ctrl+S
    const blob = new Blob([JSON.stringify({
        author: '徐某',
        app: 'XuVision Studio JavaEE',
        params: state.params
    }, null, 2)], {type: 'application/json'}); // JSON
    const name = state.current >= 0 ? state.files[state.current].name.replace(/\.[^.]+$/, '') : 'XuVisionStudio'; // 文件名
    downloadBlob(blob, name + '_params.json'); // 下载
    toast('参数 JSON 已保存'); // 提示
} // 结束

// ------------------------------ 预设管理 ------------------------------------

// 渲染预设列表。
function renderPresets() { // 服务端列表
    const box = $('#preset-list');
    if (!box) return; // 节点
    box.innerHTML = ''; // 清空
    state.presets.forEach((p) => { // 遍历
        const item = el('div', 'preset-item'); // 行
        const name = el('span', 'name', p.name); // 名称
        name.addEventListener('click', () => applyPreset(p)); // 套用
        const tag = el('span', 'tag', p.builtin ? '内置' : '用户'); // 标签
        item.append(name, tag); // 加入
        if (!p.builtin) { // 用户可删
            const del = el('button', '', '删除'); // 删除
            del.addEventListener('click', () => deletePreset(p.name)); // 绑定
            item.appendChild(del); // 加入
        } // 结束
        box.appendChild(item); // 加入列表
    }); // 结束
    const sel = $('#batch-preset'); // 批处理下拉
    if (sel) {
        sel.innerHTML = '<option value="">不套用（用当前参数）</option>';
        state.presets.forEach((p) => {
            const o = el('option', '', p.name);
            o.value = p.name;
            sel.appendChild(o);
        });
    } // 更新
} // 结束

// 套用预设：以默认值为底。
function applyPreset(p) { // 点击名字
    pushUndoOnce(); // 撤销
    state.params = deepMerge(state.defaults, p.params || {}); // 合并
    syncAll();
    scheduleRender();
    toast('已套用预设：' + p.name); // 刷新
} // 结束

// 保存预设。
async function savePreset() { // 服务端
    const input = $('#preset-name');
    const name = input ? input.value.trim() : ''; // 名称
    if (!name) {
        toast('请先输入预设名');
        return;
    } // 检查
    try { // 请求
        const data = await fetch(API + '/preset', {
            method: 'POST',
            headers: {'Content-Type': 'application/json'},
            body: JSON.stringify({op: 'save', name, params: state.params})
        }).then((r) => r.json()); // 保存
        if (!data.ok) throw new Error(data.message || data.error); // 错误
        state.presets = data.presets || state.presets; // 更新
        renderPresets(); // 刷新
        toast('已保存预设：' + name); // 提示
    } catch (e) {
        toast('保存预设失败：' + e.message);
    } // 失败
} // 结束

// 删除预设。
async function deletePreset(name) { // 用户预设
    try { // 请求
        const data = await fetch(API + '/preset', {
            method: 'POST',
            headers: {'Content-Type': 'application/json'},
            body: JSON.stringify({op: 'delete', name})
        }).then((r) => r.json()); // 删除
        if (data.ok) state.presets = data.presets || state.presets; // 更新
        renderPresets(); // 刷新
        toast(data.message || '已删除预设'); // 提示
    } catch (e) {
        toast('删除失败：' + e.message);
    } // 失败
} // 结束

// 导入预设文件。
async function importPresetsFile(file) { // 文件输入
    const text = await file.text(); // 读取
    try { // 请求
        const data = await fetch(API + '/preset', {
            method: 'POST',
            headers: {'Content-Type': 'application/json'},
            body: JSON.stringify({op: 'import', json: text})
        }).then((r) => r.json()); // 导入
        if (data.presets) state.presets = data.presets; // 更新
        renderPresets(); // 刷新
        toast(data.message || (data.ok ? '导入完成' : '导入失败')); // 提示
    } catch (e) {
        toast('导入失败：' + e.message);
    } // 失败
} // 结束

// 导出全部预设。
async function exportPresets() { // 下载
    try { // 请求
        const res = await fetch(API + '/preset', {
            method: 'POST',
            headers: {'Content-Type': 'application/json'},
            body: JSON.stringify({op: 'export'})
        }); // 导出
        const blob = await res.blob(); // Blob
        downloadBlob(blob, filenameFromHeaders(res.headers, 'XuVisionStudio_presets.json')); // 下载
    } catch (e) {
        toast('导出失败：' + e.message);
    } // 失败
} // 结束

// 灰世界自动白平衡。
async function autoWhiteBalance() { // 颜色页
    if (state.current < 0) {
        toast('请先打开图片');
        return;
    } // 检查
    try { // 请求
        const data = await fetch(API + '/autowb', {
            method: 'POST',
            headers: {'Content-Type': 'application/json'},
            body: JSON.stringify({id: state.files[state.current].id})
        }).then((r) => r.json()); // 估计
        if (!data.ok) throw new Error(data.error); // 错误
        pushUndoOnce(); // 撤销
        state.params.wbEnabled = true; // 开白平衡
        state.params.wbShiftR = data.wbShiftR;
        state.params.wbShiftG = data.wbShiftG;
        state.params.wbShiftB = data.wbShiftB; // 写入
        syncAll();
        scheduleRender(); // 刷新
        toast('灰世界自动白平衡：R' + fmtNum(data.wbShiftR, 1) + ' G' + fmtNum(data.wbShiftG, 1) + ' B' + fmtNum(data.wbShiftB, 1)); // 提示
    } catch (e) {
        toast('自动白平衡失败：' + e.message);
    } // 失败
} // 结束

// ------------------------------ 信息面板 ------------------------------------

// 更新信息与 EXIF 区。
function updateInfo() { // 右侧
    const body = $('#info-body'); // 信息
    const ex = $('#exif-box'); // EXIF
    if (state.current < 0 || !state.files[state.current]) { // 没图
        if (body) body.textContent = '尚未打开图片。'; // 默认
        if (ex) ex.textContent = '打开图片后显示。'; // 默认
        return; // 结束
    } // 结束
    const f = state.files[state.current]; // 文件
    const rows = []; // 行
    rows.push(['文件', f.name]); // 文件名
    rows.push(['格式', f.format || '—']); // 格式
    rows.push(['尺寸', f.w + ' × ' + f.h]); // 原尺寸
    rows.push(['大小', (f.size / 1024 / 1024).toFixed(2) + ' MB']); // 大小
    const pw = state.processed.naturalWidth || state.processed.width; // 预览宽
    const ph = state.processed.naturalHeight || state.processed.height; // 预览高
    if (pw) rows.push(['预览', pw + ' × ' + ph]); // 预览
    if (state.faceRect) rows.push(['人脸', state.faceRect.x + ',' + state.faceRect.y + ' · ' + state.faceRect.w + '×' + state.faceRect.h]); // 人脸
    if (body) {
        body.innerHTML = '';
        rows.forEach(([k, v]) => {
            const div = el('div', 'kv');
            div.append(el('span', '', k), el('b', '', String(v)));
            body.appendChild(div);
        });
    } // 渲染
    if (ex) {
        ex.innerHTML = '';
        ex.textContent = 'JavaEE 版由 ImageIO 解码，标准 EXIF 字段暂不解析。';
    } // 诚实说明
} // 结束

// ------------------------------ 导出 ----------------------------------------

// 打开导出弹窗。
function openExport() { // Ctrl+E
    if (state.current < 0) {
        toast('请先打开图片');
        return;
    } // 检查
    $('#exp-format').value = state.params.exportFormat || 'jpg'; // 格式
    $('#exp-quality').value = state.params.exportQuality || 95; // 质量
    $('#exp-16bit').checked = !!state.params.export16bit; // 16 位
    $('#exp-pattern').value = state.params.exportFileNamePattern || '%name%_%film%'; // 模板
    $('#modal-export').classList.add('on'); // 显示
} // 结束

// 执行导出。
async function doExport() { // 下载
    if (state.current < 0) return; // 检查
    const format = $('#exp-format').value; // 格式
    const quality = parseInt($('#exp-quality').value, 10) || 95; // 质量
    const bit16 = $('#exp-16bit').checked; // 16 位
    const lut = $('#exp-lut').checked; // LUT
    const index = parseInt($('#exp-index').value, 10) || 1; // 序号
    state.params.exportFormat = format;
    state.params.exportQuality = quality; // 记住
    state.params.export16bit = bit16;
    state.params.exportFileNamePattern = $('#exp-pattern').value || '%name%'; // 记住
    const btn = $('#exp-go');
    btn.disabled = true;
    btn.textContent = '导出中…'; // 忙
    try { // 请求
        const res = await fetch(API + '/export', {
            method: 'POST',
            headers: {'Content-Type': 'application/json'},
            body: JSON.stringify({
                id: state.files[state.current].id,
                params: state.params,
                format,
                quality,
                bit16,
                lut,
                index
            })
        }); // 导出
        if (!res.ok) {
            const err = await res.json().catch(() => ({}));
            throw new Error(err.error || '导出失败');
        } // 错误
        const blob = await res.blob(); // 二进制
        const fallback = 'XuVisionStudio.' + (lut ? 'zip' : (format === 'tif' ? 'tif' : format)); // 兜底名
        const name = filenameFromHeaders(res.headers, fallback); // 文件名
        downloadBlob(blob, name); // 下载
        $('#modal-export').classList.remove('on'); // 关闭
        toast('已导出：' + name + ' · ' + blob.size + ' B'); // 提示
    } catch (e) {
        toast('导出失败：' + e.message);
    } // 失败
    finally {
        btn.disabled = false;
        btn.textContent = '开始导出';
    } // 恢复
} // 结束

// ------------------------------ 批处理 --------------------------------------

// 打开批处理。
function openBatch() { // Ctrl+B
    const list = $('#batch-list');
    list.innerHTML = ''; // 清空
    if (!state.files.length) {
        list.textContent = '还没有导入图片。';
    } // 空
    state.files.forEach((f, i) => { // 遍历
        const label = el('label'); // 行
        const cb = el('input');
        cb.type = 'checkbox';
        cb.checked = true;
        cb.dataset.index = i; // 复选
        label.append(cb, document.createTextNode(f.name + ' · ' + f.w + '×' + f.h)); // 文本
        list.appendChild(label); // 加入
    }); // 结束
    renderPresets(); // 刷新预设下拉
    $('#batch-bar').style.width = '0%'; // 进度归零
    $('#batch-log').textContent = '等待开始…'; // 日志
    $('#batch-zip').disabled = true; // 禁用下载
    state.batchIds = []; // 清空
    $('#modal-batch').classList.add('on'); // 显示
} // 结束

// 收集批处理请求体。
function batchRequestBody(withZip) { // 公共体
    const boxes = $$('#batch-list input[type="checkbox"]'); // 复选
    const chosen = boxes.filter((b) => b.checked).map((b) => Number(b.dataset.index)); // 选中下标
    if (!chosen.length) return null; // 没选
    state.batchIds = chosen.map((i) => state.files[i].id); // 记 id
    return { // 请求体
        ids: state.batchIds, // id 列表
        params: state.params, // 当前参数
        preset: $('#batch-preset').value || '', // 预设
        format: $('#batch-format').value, // 格式
        quality: parseInt($('#batch-quality').value, 10) || 95, // 质量
        bit16: $('#batch-16bit').checked, // 16 位
        pattern: $('#batch-pattern').value || '%name%_%film%', // 模板
        zip: !!withZip, // 是否打包
    }; // 结束
} // 结束

// 执行批处理。
async function runBatch() { // 一次请求全部完成
    const body = batchRequestBody(false); // 请求体
    if (!body) {
        toast('请选择要处理的图片');
        return;
    } // 检查
    const log = $('#batch-log');
    log.textContent = ''; // 清空
    const btn = $('#batch-go');
    btn.disabled = true; // 忙
    try { // 请求
        const data = await fetch(API + '/batch', {
            method: 'POST',
            headers: {'Content-Type': 'application/json'},
            body: JSON.stringify(body)
        }).then((r) => r.json()); // 批处理
        if (!data.ok) throw new Error(data.error || '批处理失败'); // 错误
        const results = data.results || []; // 结果
        let done = 0; // 完成
        results.forEach((r) => { // 写日志
            if (r.ok) {
                done++;
                log.textContent += '✓ ' + r.name + ' · ' + (r.size / 1024).toFixed(0) + ' KB · ' + r.ms + ' ms\n';
            } // 成功
            else log.textContent += '✗ ' + (r.name || '') + ' · ' + (r.error || '失败') + '\n'; // 失败
            log.scrollTop = log.scrollHeight; // 滚动
        }); // 结束
        log.textContent += '完成：' + done + ' / ' + results.length + '\n导出目录：' + data.exportDir + '\n'; // 汇总
        $('#batch-bar').style.width = '100%'; // 进度
        $('#batch-zip').disabled = done === 0; // 可下载
        toast('批处理完成：' + done + ' 张'); // 提示
    } catch (e) {
        log.textContent += '批处理失败：' + e.message + '\n';
        toast('批处理失败：' + e.message);
    } // 失败
    finally {
        btn.disabled = false;
    } // 恢复
} // 结束

// 下载批处理 ZIP。
async function downloadBatchZip() { // 打包
    const body = batchRequestBody(true); // 请求体
    if (!body) {
        toast('请选择要处理的图片');
        return;
    } // 检查
    const btn = $('#batch-zip');
    btn.disabled = true; // 忙
    try { // 请求
        const res = await fetch(API + '/batch', {
            method: 'POST',
            headers: {'Content-Type': 'application/json'},
            body: JSON.stringify(body)
        }); // 打包
        if (!res.ok) throw new Error('打包失败'); // 错误
        const blob = await res.blob(); // Blob
        downloadBlob(blob, filenameFromHeaders(res.headers, 'XuVisionStudio_batch.zip')); // 下载
        toast('已下载批处理 ZIP'); // 提示
    } catch (e) {
        toast(e.message);
    } // 失败
    finally {
        btn.disabled = false;
    } // 恢复
} // 结束

// ------------------------------ 设置与主题 ----------------------------------

// 载入本地设置与最近文件。
function loadSettings() { // localStorage
    try {
        const s = JSON.parse(localStorage.getItem('xu_javaee_settings') || 'null');
        if (s) Object.assign(state.settings, s);
    } catch (_) {
    } // 合并
    try {
        const r = JSON.parse(localStorage.getItem('xu_javaee_recent') || 'null');
        if (Array.isArray(r)) state.recent = r;
    } catch (_) {
    } // 最近
} // 结束

// 保存设置：服务端会话 + 本地。
async function saveSettings() { // 设置弹窗
    state.settings.previewEdge = Math.max(320, Math.min(3200, parseInt($('#set-preview').value, 10) || 1100)); // 预览
    state.settings.undoDepth = Math.max(10, Math.min(500, parseInt($('#set-undo').value, 10) || 100)); // 撤销
    state.settings.glass = Math.max(0, Math.min(100, parseInt($('#set-glass').value, 10) || 70)); // 透明
    state.settings.autowm = $('#set-autowm').checked; // 水印
    try {
        localStorage.setItem('xu_javaee_settings', JSON.stringify(state.settings));
    } catch (_) {
    } // 本地
    try {
        await fetch(API + '/state', {
            method: 'POST',
            headers: {'Content-Type': 'application/json'},
            body: JSON.stringify({settings: state.settings})
        });
    } catch (_) {
    } // 服务端
    applyTheme(state.settings.theme); // 主题
    $('#modal-settings').classList.remove('on'); // 关闭
    toast('设置已保存'); // 提示
    if (state.current >= 0) scheduleRender(); // 用新预览尺寸重画
} // 结束

// 应用主题。
function applyTheme(theme) { // 8 套
    state.settings.theme = theme; // 记住
    document.body.dataset.theme = theme; // 切换
    try {
        localStorage.setItem('xu_javaee_settings', JSON.stringify(state.settings));
    } catch (_) {
    } // 本地
    const blur = Math.round((state.settings.glass / 100) * 24); // 模糊
    document.body.style.setProperty('--blur', blur + 'px'); // 覆盖变量
    drawCurve();
    drawHistogram(); // 重画
} // 结束

// 初始化主题下拉。
function initThemes() { // 8 个选项
    const sel = $('#theme-select'); // 下拉
    if (!sel.options.length) { // JSP 未渲染时兜底
        Object.entries(THEME_LABELS).forEach(([id, name]) => {
            const o = el('option', '', name);
            o.value = id;
            sel.appendChild(o);
        }); // 选项
    } // 结束
    sel.value = state.settings.theme || 'glass-dark'; // 当前
    sel.addEventListener('change', () => applyTheme(sel.value)); // 切换
    applyTheme(sel.value); // 应用
} // 结束

// ------------------------------ 静态事件 ------------------------------------

// 绑定工具栏、弹窗、拖放、快捷键。
function bindStatic() { // 徐某集中在这里
    $('#btn-open').addEventListener('click', () => $('#file-input').click()); // 打开
    $('#btn-open2').addEventListener('click', () => $('#file-input').click()); // 空状态打开
    $('#btn-save').addEventListener('click', saveParamsJson); // 保存
    $('#btn-export').addEventListener('click', openExport); // 导出
    $('#btn-batch').addEventListener('click', openBatch); // 批处理
    $('#btn-undo').addEventListener('click', doUndo); // 撤销
    $('#btn-redo').addEventListener('click', doRedo); // 重做
    $('#btn-compare').addEventListener('click', () => {
        state.compare = !state.compare;
        $('#btn-compare').classList.toggle('on', state.compare);
        drawViewer();
    }); // 对比
    $('#btn-eyedrop').addEventListener('click', () => {
        state.eyedropper = !state.eyedropper;
        $('#btn-eyedrop').classList.toggle('on', state.eyedropper);
        viewCanvas.classList.toggle('picking', state.eyedropper);
    }); // 吸管
    $('#btn-fit').addEventListener('click', fitView); // 适应
    $('#btn-100').addEventListener('click', zoom100); // 100%
    $('#btn-zoomin').addEventListener('click', () => {
        state.zoom = Math.min(8, state.zoom * 1.25);
        drawViewer();
    }); // 放大
    $('#btn-zoomout').addEventListener('click', () => {
        state.zoom = Math.max(0.03, state.zoom / 1.25);
        drawViewer();
    }); // 缩小
    $('#btn-settings').addEventListener('click', () => {
        $('#set-preview').value = state.settings.previewEdge;
        $('#set-undo').value = state.settings.undoDepth;
        $('#set-glass').value = state.settings.glass;
        $('#set-autowm').checked = !!state.settings.autowm;
        $('#modal-settings').classList.add('on');
    }); // 设置
    $('#btn-about').addEventListener('click', () => {
        fetch(API + '/health').then((r) => r.json()).then((h) => {
            $('#about-env').textContent = 'Java ' + h.java + '\n' + h.server + '\n' + h.os + '\nheadless=' + h.headless;
        }).catch(() => {
        });
        $('#modal-about').classList.add('on');
    }); // 关于
    $('#set-save').addEventListener('click', saveSettings); // 保存设置
    $$('[data-close]').forEach((b) => b.addEventListener('click', () => $('#' + b.dataset.close).classList.remove('on'))); // 关闭按钮
    $$('.modal').forEach((m) => m.addEventListener('click', (e) => {
        if (e.target === m) m.classList.remove('on');
    })); // 点遮罩关闭
    $('#exp-go').addEventListener('click', doExport); // 导出
    $('#batch-go').addEventListener('click', runBatch); // 批处理
    $('#batch-zip').addEventListener('click', downloadBatchZip); // 下载 ZIP
    $('#btn-prev').addEventListener('click', () => selectFile(state.current - 1)); // 上一张
    $('#btn-next').addEventListener('click', () => selectFile(state.current + 1)); // 下一张
    $('#file-input').addEventListener('change', (e) => {
        uploadFiles(e.target.files);
        e.target.value = '';
    }); // 选择文件
    $('#folder-input').addEventListener('change', (e) => {
        uploadFiles(e.target.files);
        e.target.value = '';
    }); // 文件夹
    $('#wm-image-input').addEventListener('change', async (e) => { // 水印图片
        const f = e.target.files && e.target.files[0];
        if (!f) return; // 检查
        const fd = new FormData();
        fd.append('files[]', f, f.name); // 表单
        try {
            const data = await fetch(API + '/upload', {method: 'POST', body: fd}).then((r) => r.json());
            if (data.ok && data.files[0] && data.files[0].ok) {
                pushUndoOnce();
                state.params.wmImagePath = data.files[0].id;
                state.params.wmEnabled = true;
                syncAll();
                scheduleRender();
                toast('已选择图片水印');
            } else toast('图片水印上传失败');
        } catch (err) {
            toast(err.message);
        } // 处理
        e.target.value = ''; // 清空
    }); // 结束
    $('#preset-import-input').addEventListener('change', (e) => {
        const f = e.target.files && e.target.files[0];
        if (f) importPresetsFile(f);
        e.target.value = '';
    }); // 导入预设
    $('#menu-file').addEventListener('click', () => $('#file-input').click()); // 文件
    $('#menu-edit').addEventListener('click', doUndo); // 编辑
    $('#menu-view').addEventListener('click', () => {
        state.compare = !state.compare;
        $('#btn-compare').classList.toggle('on', state.compare);
        drawViewer();
    }); // 视图
    $('#menu-tools').addEventListener('click', () => {
        state.eyedropper = !state.eyedropper;
        $('#btn-eyedrop').classList.toggle('on', state.eyedropper);
        viewCanvas.classList.toggle('picking', state.eyedropper);
    }); // 工具
    $('#menu-help').addEventListener('click', () => $('#modal-about').classList.add('on')); // 帮助
    window.addEventListener('dragover', (e) => e.preventDefault()); // 阻止默认
    window.addEventListener('drop', (e) => {
        e.preventDefault();
        if (e.dataTransfer.files.length) uploadFiles(e.dataTransfer.files);
    }); // 放下
    window.addEventListener('paste', (e) => {
        const items = Array.from((e.clipboardData && e.clipboardData.items) || []);
        const files = items.filter((i) => i.kind === 'file').map((i) => i.getAsFile()).filter(Boolean);
        if (files.length) uploadFiles(files);
    }); // 粘贴
    window.addEventListener('keydown', onKey); // 快捷键
} // 结束

// 快捷键。
function onKey(e) { // 按规格书
    const tag = (e.target.tagName || '').toLowerCase(); // 目标标签
    if (tag === 'input' || tag === 'textarea' || tag === 'select') return; // 输入时不拦截
    const ctrl = e.ctrlKey || e.metaKey; // Ctrl
    if (ctrl && e.key.toLowerCase() === 'o') {
        e.preventDefault();
        $('#file-input').click();
        return;
    } // 打开
    if (ctrl && e.key.toLowerCase() === 's') {
        e.preventDefault();
        saveParamsJson();
        return;
    } // 保存
    if (ctrl && e.key.toLowerCase() === 'e') {
        e.preventDefault();
        openExport();
        return;
    } // 导出
    if (ctrl && e.key.toLowerCase() === 'b') {
        e.preventDefault();
        openBatch();
        return;
    } // 批处理
    if (ctrl && e.key.toLowerCase() === 'z') {
        e.preventDefault();
        doUndo();
        return;
    } // 撤销
    if (ctrl && e.key.toLowerCase() === 'y') {
        e.preventDefault();
        doRedo();
        return;
    } // 重做
    if (ctrl && e.key === '0') {
        e.preventDefault();
        fitView();
        return;
    } // 适应
    if (ctrl && e.key === '1') {
        e.preventDefault();
        zoom100();
        return;
    } // 100%
    if (ctrl && (e.key === '+' || e.key === '=')) {
        e.preventDefault();
        state.zoom = Math.min(8, state.zoom * 1.25);
        drawViewer();
        return;
    } // 放大
    if (ctrl && e.key === '-') {
        e.preventDefault();
        state.zoom = Math.max(0.03, state.zoom / 1.25);
        drawViewer();
        return;
    } // 缩小
    if (ctrl && e.key === ',') {
        e.preventDefault();
        $('#btn-settings').click();
        return;
    } // 设置
    if (ctrl && e.altKey && e.key.toLowerCase() === 'c') {
        e.preventDefault();
        state.clipboard = clone(state.params);
        toast('已复制设置');
        return;
    } // 复制设置
    if (ctrl && e.altKey && e.key.toLowerCase() === 'v') {
        e.preventDefault();
        if (state.clipboard) {
            pushUndoOnce();
            state.params = clone(state.clipboard);
            syncAll();
            scheduleRender();
            toast('已粘贴设置');
        }
        return;
    } // 粘贴设置
    if (e.key === '\\') {
        e.preventDefault();
        state.compare = !state.compare;
        $('#btn-compare').classList.toggle('on', state.compare);
        drawViewer();
        return;
    } // 对比
    if (e.key.toLowerCase() === 'w') {
        e.preventDefault();
        state.eyedropper = !state.eyedropper;
        $('#btn-eyedrop').classList.toggle('on', state.eyedropper);
        viewCanvas.classList.toggle('picking', state.eyedropper);
        return;
    } // 吸管
    if (e.key.toLowerCase() === 'f') {
        e.preventDefault();
        if (state.current >= 0) {
            pushUndoOnce();
            state.params.faceDetectEnabled = true;
            syncAll();
            scheduleRender();
            toast('正在检测人脸…');
        }
        return;
    } // 人脸
    if (e.key === 'ArrowLeft') {
        e.preventDefault();
        selectFile(state.current - 1);
        return;
    } // 上一张
    if (e.key === 'ArrowRight') {
        e.preventDefault();
        selectFile(state.current + 1);
        return;
    } // 下一张
    if (e.key === 'F11') {
        e.preventDefault();
        if (!document.fullscreenElement) document.documentElement.requestFullscreen && document.documentElement.requestFullscreen(); else document.exitFullscreen && document.exitFullscreen();
        return;
    } // 全屏
} // 结束

// ------------------------------ 初始化 --------------------------------------

// 绑定 JSP 已生成的 10 个页签，并填充面板。
function buildTabs() { // 视图骨架已存在
    $$('.tab').forEach((btn) => { // 遍历按钮
        btn.addEventListener('click', () => { // 点击
            $$('.tab').forEach((b) => b.classList.remove('on')); // 取消
            $$('.panel').forEach((p) => p.classList.remove('on')); // 取消
            btn.classList.add('on'); // 选中
            const panel = $('#panel-' + btn.dataset.tab); // 对应面板
            if (panel) {
                panel.classList.add('on');
                panel.scrollTop = 0;
            } // 显示
        }); // 结束
    }); // 结束
    TABS.forEach((tab) => {
        const panel = $('#panel-' + tab.id);
        if (panel && !panel.dataset.built) {
            tab.build(panel);
            panel.dataset.built = '1';
        }
    }); // 构建内容
} // 结束

// 启动。
async function init() { // 徐某的入口
    loadSettings(); // 设置
    initThemes(); // 主题
    try { // 并行取元信息与会话状态
        const [meta, st] = await Promise.all([ // 两个请求
            fetch(API + '/meta').then((r) => r.json()), // 元信息
            fetch(API + '/state').then((r) => r.json()), // 会话状态
        ]); // 结束
        if (!meta.ok) throw new Error(meta.error || 'meta 失败'); // 检查
        state.meta = meta; // 保存
        state.defaults = meta.defaults; // 默认参数
        state.params = st.ok ? st.params : clone(meta.defaults); // 当前参数
        state.presets = st.ok ? (st.presets || []) : (meta.presets || []); // 预设
        if (st.ok && st.settings) Object.assign(state.settings, st.settings); // 服务端设置
        if (st.ok && Array.isArray(st.files) && st.files.length) { // 服务端已有上传
            state.files = st.files.map((f) => ({
                id: f.id,
                name: f.name,
                w: f.w,
                h: f.h,
                size: f.size,
                format: f.format,
                exif: f.exif || {},
                thumb: f.thumb,
                preview: f.preview,
                params: clone(state.defaults)
            })); // 还原
            state.current = 0; // 选第一张
            selectFile(0, true); // 载入
        } // 结束
        if (st.ok && Array.isArray(st.recent)) state.recent = st.recent; // 最近
    } catch (e) { // 失败
        console.error(e); // 控制台
        toast('无法连接 JavaEE 接口：' + e.message); // 提示
        state.defaults = state.defaults || {}; // 兜底
        state.params = clone(state.defaults); // 兜底
    } // 结束
    buildTabs(); // 页签
    bindStatic(); // 事件
    initViewer(); // 查看器
    initCurve(); // 曲线
    resizeCanvas(); // 画布
    renderPresets(); // 预设
    renderFilmstrip(); // 胶片条
    syncAll(); // 同步
    updateUndoButtons(); // 按钮
    drawHistogram(); // 直方图
    updateInfo(); // 信息
    if (new URLSearchParams(location.search).has('demo') && state.meta && state.meta.demo) loadDemo(); // 演示模式
} // 结束

// DOM 就绪后启动。
document.addEventListener('DOMContentLoaded', init); // 入口绑定
