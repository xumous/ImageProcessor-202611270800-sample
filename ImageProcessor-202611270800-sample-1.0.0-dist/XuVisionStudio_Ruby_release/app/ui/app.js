// 徐某写下这一行：光影工坊 Ruby 版前端逻辑；所有像素都交给 Ruby 后端
'use strict';

const S = {                                                                   // 徐某写下这一行：全局状态
    state: null,                                                                // 徐某写下这一行：后端状态快照
    image: null,                                                                // 徐某写下这一行：处理后的预览图
    original: null,                                                             // 徐某写下这一行：原图预览
    loadedRev: -1,                                                              // 徐某写下这一行：已加载版本
    fetching: false,                                                            // 徐某写下这一行：正在取预览
    pendingRev: -1,                                                             // 徐某写下这一行：待取版本
    zoom: 1,                                                                    // 徐某写下这一行：缩放
    panX: 0,                                                                    // 徐某写下这一行：平移
    panY: 0,                                                                    // 徐某写下这一行：平移
    fit: true,                                                                  // 徐某写下这一行：适应窗口
    compare: false,                                                             // 徐某写下这一行：对比模式
    pick: false,                                                                // 徐某写下这一行：吸管模式
    channel: 'rgb',                                                             // 徐某写下这一行：曲线通道
    dragging: false,                                                            // 徐某写下这一行：正在拖动
    dragPoint: -1,                                                              // 徐某写下这一行：拖动点
    curvePoints: null,                                                          // 徐某写下这一行：本地曲线点
    selectedPreset: '',                                                         // 徐某写下这一行：选中预设
    animation: 0,                                                               // 徐某写下这一行：动画帧
    currentTab: 'quick',                                                        // 徐某写下这一行：当前页签
    originalFor: '',                                                            // 徐某写下这一行：原图对应的文件
    paramTimers: {},                                                            // 徐某写下这一行：参数防抖
    lastGrayPoint: -1,                                                          // 徐某写下这一行：曲线拖动点
};

const $ = (id) => document.getElementById(id);                                 // 徐某写下这一行：按 id 取元素
const clamp = (v, a, b) => Math.max(a, Math.min(b, v));                        // 徐某写下这一行：钳制
const fmt = (v, dec) => Number(v).toFixed(dec);                                // 徐某写下这一行：格式化数值

function getPath(obj, path) {                                                  // 徐某写下这一行：按点路径取值
    return String(path).split('.').reduce((o, k) => (o == null ? undefined : o[k]), obj); // 徐某写下这一行：逐段
}

function setPath(obj, path, value) {                                           // 徐某写下这一行：按点路径写值
    const parts = String(path).split('.');                                       // 徐某写下这一行：拆路径
    const key = parts.pop();                                                     // 徐某写下这一行：最后一段
    const last = parts.reduce((o, k) => o[k], obj);                              // 徐某写下这一行：最后容器
    if (last) last[key] = value;                                                 // 徐某写下这一行：写入
}

function hexToRgb(hex) {                                                       // 徐某写下这一行：十六进制转 RGB
    const m = /^#?([0-9a-f]{6})$/i.exec(hex || '');                              // 徐某写下这一行：匹配
    if (!m) return [255, 255, 255];                                              // 徐某写下这一行：兜底
    const n = parseInt(m[1], 16);                                                 // 徐某写下这一行：解析
    return [(n >> 16) & 255, (n >> 8) & 255, n & 255];                           // 徐某写下这一行：三通道
}

function rgbToHex(r, g, b) {                                                   // 徐某写下这一行：RGB 转十六进制
    return '#' + [r, g, b].map((v) => clamp(Math.round(v), 0, 255).toString(16).padStart(2, '0')).join(''); // 徐某写下这一行：两位补齐
}

function argbToHex(argb) {                                                     // 徐某写下这一行：ARGB 转 #RRGGBB
    const v = Number(argb) >>> 0;                                                // 徐某写下这一行：无符号
    return '#' + [(v >> 16) & 255, (v >> 8) & 255, v & 255].map((x) => x.toString(16).padStart(2, '0')).join(''); // 徐某写下这一行：拼
}

function hexToArgb(hex, alpha) {                                               // 徐某写下这一行：#RRGGBB 转 ARGB
    const [r, g, b] = hexToRgb(hex);                                             // 徐某写下这一行：解析
    return (((alpha & 255) << 24) | (r << 16) | (g << 8) | b) >>> 0;             // 徐某写下这一行：合成
}

function blendHex(a, b, t) {                                                   // 徐某写下这一行：两色混合
    const A = hexToRgb(a);
    const B = hexToRgb(b);                                 // 徐某写下这一行：解析
    return rgbToHex(A[0] + (B[0] - A[0]) * t, A[1] + (B[1] - A[1]) * t, A[2] + (B[2] - A[2]) * t); // 徐某写下这一行：返回
}

async function api(path, body) {                                               // 徐某写下这一行：POST 接口
    const r = await fetch(path, {
        method: 'POST',
        headers: {'Content-Type': 'application/json'},
        body: JSON.stringify(body || {})
    }); // 徐某写下这一行：请求
    return r.json();                                                             // 徐某写下这一行：解析
}

async function getJSON(path) {                                                 // 徐某写下这一行：GET 接口
    const r = await fetch(path, {cache: 'no-store'});                           // 徐某写下这一行：请求
    return r.json();                                                             // 徐某写下这一行：解析
}

function applyTheme() {                                                        // 徐某写下这一行：应用主题
    if (!S.state) return;                                                        // 徐某写下这一行：未就绪
    const t = S.state.themes[S.state.theme] || S.state.themes[1];                 // 徐某写下这一行：当前主题
    const glass = Number(S.state.glass ?? 82);                                    // 徐某写下这一行：玻璃
    const k = S.state.theme === 5 || S.state.theme === 6 ? 0 : clamp((100 - glass) / 100 * 0.9, 0, 0.75); // 徐某写下这一行：混色比例
    const panel = blendHex(t.panel, t.bg, k);                                    // 徐某写下这一行：面板向背景靠拢
    const root = document.documentElement;                                       // 徐某写下这一行：根
    root.style.setProperty('--bg', t.bg);                                        // 徐某写下这一行：背景
    root.style.setProperty('--panel', panel);                                    // 徐某写下这一行：面板
    root.style.setProperty('--panel2', blendHex(panel, t.text, 0.04));           // 徐某写下这一行：次级
    root.style.setProperty('--text', t.text);                                    // 徐某写下这一行：文字
    root.style.setProperty('--sub', t.sub);                                      // 徐某写下这一行：次要
    root.style.setProperty('--accent', t.accent);                                // 徐某写下这一行：强调
    root.style.setProperty('--canvas', t.canvas);                                // 徐某写下这一行：画布
    root.style.setProperty('--glass', 'color-mix(in srgb, ' + panel + ' 78%, transparent)'); // 徐某写下这一行：玻璃
    root.style.setProperty('--line', t.dark ? 'rgba(255,255,255,.09)' : 'rgba(20,30,45,.10)'); // 徐某写下这一行：分隔
}

function setStatus(text) {                                                     // 徐某写下这一行：状态文字
    $('status-text').textContent = text || '';                                   // 徐某写下这一行：写入
}

function setSpinner(show) {                                                    // 徐某写下这一行：渲染提示
    $('spinner').classList.toggle('hidden', !show);                              // 徐某写下这一行：切换
}

async function boot() {                                                        // 徐某写下这一行：启动
    S.state = await getJSON('/api/state');                                       // 徐某写下这一行：取初始状态
    applyTheme();                                                                // 徐某写下这一行：主题
    buildTabs();                                                                 // 徐某写下这一行：页签
    buildThemeSelect();                                                          // 徐某写下这一行：主题下拉
    renderControls(S.currentTab);                                                // 徐某写下这一行：默认页
    updateDynamic();                                                             // 徐某写下这一行：动态区
    bindGlobal();                                                                // 徐某写下这一行：事件
    resizeCanvases();                                                            // 徐某写下这一行：画布
    await loadOriginal();                                                        // 徐某写下这一行：原图
    if (S.state.rev > 0) refreshPreview(S.state.rev);                            // 徐某写下这一行：预览
    drawViewer();
    drawHistogram();
    drawCurve();                                  // 徐某写下这一行：绘制
}

function buildThemeSelect() {                                                  // 徐某写下这一行：主题下拉
    const sel = $('theme-select');                                               // 徐某写下这一行：元素
    sel.innerHTML = '';                                                          // 徐某写下这一行：清空
    S.state.themes.forEach((t, i) => {                                            // 徐某写下这一行：逐项
        const o = document.createElement('option');                                 // 徐某写下这一行：选项
        o.value = String(i);
        o.textContent = t.name;                                // 徐某写下这一行：文本
        sel.appendChild(o);                                                        // 徐某写下这一行：加入
    });                                                                          // 徐某写下这一行：结束
    sel.value = String(S.state.theme);                                           // 徐某写下这一行：选中
    sel.onchange = async () => {                                                  // 徐某写下这一行：切换
        const res = await api('/api/theme', {index: Number(sel.value)});          // 徐某写下这一行：提交
        S.state.theme = res.theme;
        applyTheme();                                   // 徐某写下这一行：应用
    };
}

function buildTabs() {                                                          // 徐某写下这一行：构建页签
    const bar = $('tabbar');
    bar.innerHTML = '';                                 // 徐某写下这一行：清空
    S.state.schema.forEach((tab) => {                                             // 徐某写下这一行：逐页
        const b = document.createElement('button');                                 // 徐某写下这一行：按钮
        b.textContent = tab.name;
        b.dataset.tab = tab.id;                           // 徐某写下这一行：属性
        b.onclick = () => {
            S.currentTab = tab.id;
            renderControls(tab.id);
        };       // 徐某写下这一行：切换
        bar.appendChild(b);                                                         // 徐某写下这一行：加入
    });                                                                          // 徐某写下这一行：结束
    markTab();                                                                   // 徐某写下这一行：选中态
}

function markTab() {                                                            // 徐某写下这一行：标记页签
    document.querySelectorAll('#tabbar button').forEach((b) => b.classList.toggle('active', b.dataset.tab === S.currentTab)); // 徐某写下这一行：切换
}

function renderControls(tabId) {                                                // 徐某写下这一行：渲染控件
    S.currentTab = tabId;
    markTab();                                             // 徐某写下这一行：记录
    const tab = S.state.schema.find((t) => t.id === tabId) || S.state.schema[0];  // 徐某写下这一行：页
    const host = $('controls');
    host.innerHTML = '';                             // 徐某写下这一行：清空
    const frag = document.createDocumentFragment();                              // 徐某写下这一行：片段
    tab.controls.forEach((c) => frag.appendChild(renderControl(c)));              // 徐某写下这一行：逐个
    host.appendChild(frag);                                                      // 徐某写下这一行：加入
    host.scrollTop = 0;                                                          // 徐某写下这一行：滚到顶
}

function labelOf(c) {
    return c.label || c.name || '';
}                         // 徐某写下这一行：标签

function renderControl(c) {                                                    // 徐某写下这一行：单个控件
    let wrap = document.createElement('div');                                     // 徐某写下这一行：容器
    if (c.type === 'section') {
        wrap.className = 'section';
        wrap.textContent = labelOf(c);
        return wrap;
    } // 徐某写下这一行：分组
    if (c.type === 'hint') {
        wrap.className = 'hint';
        wrap.textContent = labelOf(c);
        return wrap;
    }      // 徐某写下这一行：提示
    if (c.type === 'button') {                                                   // 徐某写下这一行：按钮
        const b = document.createElement('button');                                 // 徐某写下这一行：按钮
        b.className = 'control-btn';                                                // 徐某写下这一行：样式
        b.textContent = labelOf(c);
        b.onclick = () => doAction(c.action);           // 徐某写下这一行：动作
        return b;                                                                   // 徐某写下这一行：返回
    }
    if (c.type === 'info') {                                                      // 徐某写下这一行：信息
        wrap.className = 'info-box';
        wrap.id = 'import-info';                       // 徐某写下这一行：样式
        wrap.textContent = metaText();                                              // 徐某写下这一行：内容
        return wrap;                                                                // 徐某写下这一行：返回
    }
    if (c.type === 'recent_list' || c.type === 'preset_list') {                   // 徐某写下这一行：列表
        wrap.className = 'list';                                                    // 徐某写下这一行：样式
        wrap.dataset.kind = c.type;                                                 // 徐某写下这一行：类型
        wrap.id = c.type === 'preset_list' ? 'preset-list' : 'recent-list';          // 徐某写下这一行：id
        fillList(wrap, c.type);                                                     // 徐某写下这一行：填充
        return wrap;                                                                // 徐某写下这一行：返回
    }
    if (c.type === 'slider') {                                                    // 徐某写下这一行：滑块
        wrap.className = 'row';
        wrap.dataset.key = c.key;
        wrap.dataset.dec = c.dec; // 徐某写下这一行：属性
        const value = Number(getPath(S.state.params, c.key) ?? 0);                  // 徐某写下这一行：当前值
        wrap.innerHTML = '<div class="top"><span class="name"></span><span class="val"></span></div>'; // 徐某写下这一行：标题行
        wrap.querySelector('.name').textContent = labelOf(c);                       // 徐某写下这一行：名称
        const val = wrap.querySelector('.val');
        val.textContent = fmt(value, c.dec); // 徐某写下这一行：数值
        const inp = document.createElement('input');                                // 徐某写下这一行：滑块
        inp.type = 'range';
        inp.min = c.min;
        inp.max = c.max;
        inp.step = c.step;
        inp.value = value; // 徐某写下这一行：范围
        inp.oninput = () => {                                                       // 徐某写下这一行：拖动
            const v = Number(inp.value);                                              // 徐某写下这一行：值
            val.textContent = fmt(v, c.dec);                                          // 徐某写下这一行：显示
            setPath(S.state.params, c.key, v);                                        // 徐某写下这一行：本地
            scheduleParam(c.key, v);                                                  // 徐某写下这一行：提交
        };
        inp.onpointerdown = () => {
            S.dragging = true;
        };                           // 徐某写下这一行：开始拖动
        inp.onpointerup = () => {
            S.dragging = false;
        };                            // 徐某写下这一行：结束
        wrap.appendChild(inp);                                                      // 徐某写下这一行：加入
        return wrap;                                                                // 徐某写下这一行：返回
    }
    if (c.type === 'check') {                                                     // 徐某写下这一行：开关
        wrap.className = 'check';
        wrap.dataset.key = c.key;                         // 徐某写下这一行：属性
        const inp = document.createElement('input');
        inp.type = 'checkbox';         // 徐某写下这一行：复选框
        inp.checked = !!getPath(S.state.params, c.key);                             // 徐某写下这一行：当前值
        inp.onchange = () => {
            setPath(S.state.params, c.key, inp.checked);
            scheduleParam(c.key, inp.checked);
        }; // 徐某写下这一行：变化
        const span = document.createElement('span');
        span.textContent = labelOf(c); // 徐某写下这一行：标签
        wrap.append(inp, span);                                                     // 徐某写下这一行：加入
        return wrap;                                                                // 徐某写下这一行：返回
    }
    if (c.type === 'combo') {                                                     // 徐某写下这一行：下拉
        wrap.className = 'check';
        wrap.dataset.key = c.key;                         // 徐某写下这一行：属性
        wrap.style.justifyContent = 'space-between';                                // 徐某写下这一行：两端
        const span = document.createElement('span');
        span.className = 'name';
        span.textContent = labelOf(c); // 徐某写下这一行：名称
        const sel = document.createElement('select');                               // 徐某写下这一行：下拉
        const items = comboItems(c);                                                // 徐某写下这一行：选项
        items.forEach(([label, value]) => {                                         // 徐某写下这一行：逐项
            const o = document.createElement('option');
            o.value = String(value);
            o.textContent = label; // 徐某写下这一行：选项
            sel.appendChild(o);                                                       // 徐某写下这一行：加入
        });                                                                         // 徐某写下这一行：结束
        sel.value = String(getPath(S.state.params, c.key) ?? (items[0] || ['', ''])[1]); // 徐某写下这一行：当前
        sel.onchange = () => {                                                      // 徐某写下这一行：变化
            const raw = sel.value;                                                    // 徐某写下这一行：原始
            const v = /^-?\d+$/.test(raw) ? Number(raw) : raw;                        // 徐某写下这一行：数字或字符串
            setPath(S.state.params, c.key, v);
            scheduleParam(c.key, v);               // 徐某写下这一行：提交
        };
        wrap.append(span, sel);                                                     // 徐某写下这一行：加入
        return wrap;                                                                // 徐某写下这一行：返回
    }
    if (c.type === 'entry') {                                                     // 徐某写下这一行：文本框
        wrap.className = 'row';
        wrap.dataset.key = c.key;                           // 徐某写下这一行：属性
        const label = document.createElement('div');
        label.className = 'entry-label';
        label.textContent = labelOf(c); // 徐某写下这一行：标签
        const inp = document.createElement('input');
        inp.type = 'text';             // 徐某写下这一行：输入
        inp.value = getPath(S.state.params, c.key) ?? '';                            // 徐某写下这一行：当前
        inp.onchange = () => {
            setPath(S.state.params, c.key, inp.value);
            scheduleParam(c.key, inp.value);
        }; // 徐某写下这一行：变化
        wrap.append(label, inp);                                                    // 徐某写下这一行：加入
        return wrap;                                                                // 徐某写下这一行：返回
    }
    if (c.type === 'color') {                                                     // 徐某写下这一行：颜色
        wrap.className = 'check';
        wrap.dataset.key = c.key;                         // 徐某写下这一行：属性
        wrap.style.justifyContent = 'space-between';                                // 徐某写下这一行：两端
        const span = document.createElement('span');
        span.className = 'name';
        span.textContent = labelOf(c); // 徐某写下这一行：名称
        const inp = document.createElement('input');
        inp.type = 'color';            // 徐某写下这一行：颜色框
        inp.value = argbToHex(getPath(S.state.params, c.key));                      // 徐某写下这一行：当前
        inp.style.width = '46px';
        inp.style.height = '26px';
        inp.style.padding = '0'; // 徐某写下这一行：尺寸
        inp.oninput = () => {                                                       // 徐某写下这一行：变化
            const alpha = c.key === 'wmColor' ? 0xD2 : 0xFF;                          // 徐某写下这一行：alpha
            const v = hexToArgb(inp.value, alpha);                                    // 徐某写下这一行：合成
            setPath(S.state.params, c.key, v);
            scheduleParam(c.key, v);               // 徐某写下这一行：提交
        };
        wrap.append(span, inp);                                                     // 徐某写下这一行：加入
        return wrap;                                                                // 徐某写下这一行：返回
    }
    return wrap;                                                                  // 徐某写下这一行：未知
}

function comboItems(c) {                                                        // 徐某写下这一行：下拉选项
    if (c.source === 'films') return (S.state.films || []).map((f) => [f.label, f.id]); // 徐某写下这一行：胶片
    if (c.source === 'prints') return (S.state.prints || []).map((p) => [p.label, p.id]); // 徐某写下这一行：相纸
    return (c.items || []).map(([a, b]) => [a, b]);                               // 徐某写下这一行：固定
}

function fillList(el, kind) {                                                   // 徐某写下这一行：填充列表
    el.innerHTML = '';                                                            // 徐某写下这一行：清空
    if (kind === 'recent_list') {                                                 // 徐某写下这一行：最近
        (S.state.recent || []).forEach((path) => {                                  // 徐某写下这一行：逐项
            const d = document.createElement('div');
            d.className = 'item';
            d.textContent = path; // 徐某写下这一行：项
            d.title = path;
            d.onclick = async () => {
                const res = await api('/api/open', {paths: [path]});
                applyState(res, true);
            }; // 徐某写下这一行：点击打开
            el.appendChild(d);                                                        // 徐某写下这一行：加入
        });                                                                         // 徐某写下这一行：结束
        if (!S.state.recent || !S.state.recent.length) el.innerHTML = '<div class="item">（暂无）</div>'; // 徐某写下这一行：空
        return;                                                                     // 徐某写下这一行：返回
    }
    (S.state.presets || []).forEach((name) => {                                   // 徐某写下这一行：预设
        const d = document.createElement('div');
        d.className = 'item';
        d.textContent = name; // 徐某写下这一行：项
        d.classList.toggle('active', name === S.selectedPreset);                    // 徐某写下这一行：选中
        d.onclick = () => {
            S.selectedPreset = name;
            fillList(el, kind);
        };          // 徐某写下这一行：选择
        el.appendChild(d);                                                          // 徐某写下这一行：加入
    });                                                                           // 徐某写下这一行：结束
}

function scheduleParam(key, value) {                                            // 徐某写下这一行：参数防抖
    setStatus('渲染中…');                                                         // 徐某写下这一行：状态
    clearTimeout(S.paramTimers[key]);                                             // 徐某写下这一行：取消旧
    S.paramTimers[key] = setTimeout(async () => {                                 // 徐某写下这一行：稍后提交
        const res = await api('/api/param', {key, value});                         // 徐某写下这一行：提交
        if (res && res.ok) {                                                        // 徐某写下这一行：成功
            S.state.params = res.params;
            S.state.rev = res.rev;                        // 徐某写下这一行：同步
            refreshPreview(res.rev);                                                  // 徐某写下这一行：取预览
        } else if (res && res.status) setStatus(res.status);                        // 徐某写下这一行：错误
    }, 260);
}

function refreshPreview(rev) {                                                  // 徐某写下这一行：取预览
    if (!rev) return;                                                             // 徐某写下这一行：无版本
    if (S.fetching) {
        S.pendingRev = rev;
        return;
    }                                // 徐某写下这一行：已在取
    S.fetching = true;
    S.pendingRev = -1;
    setSpinner(true);                        // 徐某写下这一行：标记
    const img = new Image();                                                      // 徐某写下这一行：新图
    img.onload = async () => {                                                     // 徐某写下这一行：加载完成
        S.image = img;
        S.loadedRev = rev;
        S.fetching = false;
        setSpinner(false);     // 徐某写下这一行：保存
        drawViewer();                                                                // 徐某写下这一行：绘制
        const st = await getJSON('/api/state');                                      // 徐某写下这一行：取最新状态
        applyState(st, false);                                                      // 徐某写下这一行：更新
        if (S.pendingRev > S.loadedRev) refreshPreview(S.pendingRev);                 // 徐某写下这一行：补取
    };
    img.onerror = () => {
        S.fetching = false;
        setSpinner(false);
        if (S.pendingRev > S.loadedRev) refreshPreview(S.pendingRev);
    }; // 徐某写下这一行：失败
    img.src = '/api/preview?rev=' + rev + '&_=' + Date.now();                       // 徐某写下这一行：地址
}

async function loadOriginal() {                                                 // 徐某写下这一行：取原图
    if (!S.state.meta || !S.state.meta.name) {
        S.original = null;
        return;
    }        // 徐某写下这一行：无图
    const key = S.state.meta.name + '|' + S.state.meta.width + 'x' + S.state.meta.height; // 徐某写下这一行：标识
    if (S.originalFor === key) return;                                             // 徐某写下这一行：已加载
    const img = new Image();                                                       // 徐某写下这一行：新图
    const wait = new Promise((resolve) => {
        img.onload = () => {
            S.original = img;
            S.originalFor = key;
            resolve();
        };
        img.onerror = resolve;
    }); // 徐某写下这一行：等待
    img.src = '/api/original?_=' + Date.now();                                     // 徐某写下这一行：地址（必须先赋值）
    await wait;                                                                    // 徐某写下这一行：等待加载
}

function applyState(st, rebuild) {                                             // 徐某写下这一行：应用状态
    if (!st || !st.ok) return;                                                    // 徐某写下这一行：无效
    if (st.schema) S.state = st; else S.state = Object.assign({}, S.state, st);     // 徐某写下这一行：完整状态替换，局部响应合并
    if (!S.dragging && S.state.curves) S.curvePoints = JSON.parse(JSON.stringify(S.state.curves.points)); // 徐某写下这一行：曲线点
    applyTheme();                                                                 // 徐某写下这一行：主题
    if (S.state.theme !== undefined) $('theme-select').value = String(S.state.theme); // 徐某写下这一行：主题下拉
    setStatus(st.status || S.state.status || '就绪');                                // 徐某写下这一行：状态
    updateDynamic();                                                              // 徐某写下这一行：动态区
    drawHistogram();
    drawCurve();
    drawViewer();                                    // 徐某写下这一行：重绘
    loadOriginal().then(() => drawViewer());                                       // 徐某写下这一行：原图
    if (rebuild) renderControls(S.currentTab); else refreshInputs();               // 徐某写下这一行：控件
    if (S.state.rev > S.loadedRev && !S.fetching) refreshPreview(S.state.rev);      // 徐某写下这一行：预览
}

function refreshInputs() {                                                      // 徐某写下这一行：刷新控件值
    if (!S.state) return;                                                         // 徐某写下这一行：未就绪
    document.querySelectorAll('#controls [data-key]').forEach((row) => {           // 徐某写下这一行：逐行
        const key = row.dataset.key;                                                // 徐某写下这一行：键
        const value = getPath(S.state.params, key);                                  // 徐某写下这一行：值
        const input = row.querySelector('input, select');                            // 徐某写下这一行：控件
        if (!input || input === document.activeElement) return;                      // 徐某写下这一行：正在编辑
        if (input.type === 'range') {
            input.value = Number(value);
            const v = row.querySelector('.val');
            if (v) v.textContent = fmt(value, row.dataset.dec || 0);
        } // 徐某写下这一行：滑块
        else if (input.type === 'checkbox') input.checked = !!value;                 // 徐某写下这一行：开关
        else if (input.type === 'color') input.value = argbToHex(value);             // 徐某写下这一行：颜色
        else input.value = value ?? '';                                              // 徐某写下这一行：文本/下拉
    });                                                                           // 徐某写下这一行：结束
    updateDynamic();                                                              // 徐某写下这一行：动态区
}

function updateDynamic() {                                                      // 徐某写下这一行：动态区域
    if (!S.state) return;                                                         // 徐某写下这一行：未就绪
    if (!S.selectedPreset && (S.state.presets || []).length) S.selectedPreset = S.state.presets[0]; // 徐某写下这一行：默认选第一个
    const rl = $('recent-list');
    if (rl) fillList(rl, 'recent_list');              // 徐某写下这一行：最近
    const pl = $('preset-list');
    if (pl) fillList(pl, 'preset_list');              // 徐某写下这一行：预设
    const info = $('import-info');
    if (info) info.textContent = metaText();        // 徐某写下这一行：信息
    $('info').textContent = metaText();                                            // 徐某写下这一行：右侧信息
    updateFilmstrip();                                                            // 徐某写下这一行：胶片条
}

function metaText() {                                                          // 徐某写下这一行：图像信息
    const m = S.state.meta || {};                                                // 徐某写下这一行：元数据
    const p = S.state.params || {};                                              // 徐某写下这一行：参数
    const films = S.state.films || [];
    const prints = S.state.prints || [];       // 徐某写下这一行：资料
    const film = films.find((f) => f.id === p.filmStock);                         // 徐某写下这一行：胶片
    const paper = prints.find((x) => x.id === p.printStock);                      // 徐某写下这一行：相纸
    if (!m.name) return '尚未打开图片';                                            // 徐某写下这一行：无图
    return [                                                                     // 徐某写下这一行：拼信息
        '文件：' + m.name,                                                         // 徐某写下这一行：文件名
        '尺寸：' + m.width + ' × ' + m.height,                                      // 徐某写下这一行：尺寸
        '预览：' + m.previewW + ' × ' + m.previewH,                                  // 徐某写下这一行：预览
        '平均色：' + (m.avg || ''),                                                  // 徐某写下这一行：平均色
        '胶片：' + (film ? film.label : '无'),                                       // 徐某写下这一行：胶片
        '相纸：' + (paper ? paper.label : '无'),                                     // 徐某写下这一行：相纸
        '人脸：' + (S.state.face ? (S.state.face[0] + ',' + S.state.face[1] + ' ' + S.state.face[2] + '×' + S.state.face[3]) : '未检测'), // 徐某写下这一行：人脸
        m.exif ? 'EXIF：' + m.exif : '',                                            // 徐某写下这一行：EXIF
        '渲染：' + (S.state.renderMs || 0) + ' ms',                                  // 徐某写下这一行：耗时
    ].filter(Boolean).join('\n');                                                 // 徐某写下这一行：连接
}

function updateFilmstrip() {                                                    // 徐某写下这一行：胶片条
    const el = $('filmstrip');                                                    // 徐某写下这一行：容器
    const files = S.state.files || [];                                            // 徐某写下这一行：文件
    el.innerHTML = '';                                                            // 徐某写下这一行：清空
    files.slice(0, 200).forEach((name, i) => {                                     // 徐某写下这一行：逐项
        const d = document.createElement('div');
        d.className = 'thumb';             // 徐某写下这一行：缩略图
        d.classList.toggle('active', i === S.state.index);                          // 徐某写下这一行：选中
        const img = document.createElement('img');
        img.loading = 'lazy';
        img.src = '/api/thumb?i=' + i; // 徐某写下这一行：图
        const cap = document.createElement('div');
        cap.className = 'cap';
        cap.textContent = name; // 徐某写下这一行：名
        d.append(img, cap);                                                          // 徐某写下这一行：加入
        d.onclick = async () => {
            const res = await api('/api/select', {index: i});
            applyState(res, true);
        }; // 徐某写下这一行：选择
        el.appendChild(d);                                                           // 徐某写下这一行：加入
    });                                                                           // 徐某写下这一行：结束
    if (!files.length) el.innerHTML = '<div class="hint">胶片条：打开图片后显示缩略图</div>'; // 徐某写下这一行：空
}

/* ---------------- 查看器 ---------------- */
function resizeCanvases() {                                                     // 徐某写下这一行：调整画布
    const dpr = window.devicePixelRatio || 1;                                     // 徐某写下这一行：像素比
    ['viewer', 'histogram', 'curve'].forEach((id) => {                            // 徐某写下这一行：逐个
        const c = $(id);
        if (!c) return;                                            // 徐某写下这一行：元素
        const r = c.getBoundingClientRect();                                         // 徐某写下这一行：尺寸
        if (r.width < 2 || r.height < 2) return;                                    // 徐某写下这一行：隐藏
        c.width = Math.round(r.width * dpr);
        c.height = Math.round(r.height * dpr);  // 徐某写下这一行：设置
        c.dataset.dpr = dpr;                                                         // 徐某写下这一行：记录
    });                                                                           // 徐某写下这一行：结束
    drawViewer();
    drawHistogram();
    drawCurve();                                   // 徐某写下这一行：重绘
}

function viewerGeometry() {                                                     // 徐某写下这一行：查看器几何
    const c = $('viewer');                                                        // 徐某写下这一行：画布
    const cw = c.clientWidth, ch = c.clientHeight;                                // 徐某写下这一行：CSS 尺寸
    const iw = S.image ? S.image.naturalWidth : 1;                                // 徐某写下这一行：图宽
    const ih = S.image ? S.image.naturalHeight : 1;                               // 徐某写下这一行：图高
    let scale = S.fit ? Math.min(cw / iw, ch / ih) * 0.96 : S.zoom;               // 徐某写下这一行：缩放
    scale = Math.max(0.02, scale);                                               // 徐某写下这一行：下限
    if (S.fit) S.zoom = scale;                                                    // 徐某写下这一行：同步
    const ox = (cw - iw * scale) / 2 + (S.fit ? 0 : S.panX);                      // 徐某写下这一行：偏移
    const oy = (ch - ih * scale) / 2 + (S.fit ? 0 : S.panY);                      // 徐某写下这一行：偏移
    return {cw, ch, iw, ih, scale, ox, oy};                                     // 徐某写下这一行：返回
}

function drawViewer() {                                                        // 徐某写下这一行：绘制查看器
    const c = $('viewer');
    if (!c) return;                                        // 徐某写下这一行：元素
    const ctx = c.getContext('2d');                                               // 徐某写下这一行：上下文
    const dpr = Number(c.dataset.dpr || 1);                                       // 徐某写下这一行：像素比
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);                                        // 徐某写下这一行：缩放
    const {cw, ch, iw, ih, scale, ox, oy} = viewerGeometry();                   // 徐某写下这一行：几何
    ctx.clearRect(0, 0, cw, ch);                                                  // 徐某写下这一行：清空
    $('viewer-hint').classList.toggle('hidden', !!S.image);                        // 徐某写下这一行：提示
    if (!S.image) return;                                                          // 徐某写下这一行：无图
    ctx.imageSmoothingEnabled = true;
    ctx.imageSmoothingQuality = 'high';          // 徐某写下这一行：平滑
    if (S.compare && S.original) {                                                // 徐某写下这一行：对比
        const half = cw / 2;                                                        // 徐某写下这一行：中线
        ctx.save();
        ctx.beginPath();
        ctx.rect(0, 0, half, ch);
        ctx.clip();           // 徐某写下这一行：左半
        ctx.drawImage(S.original, ox, oy, iw * scale, ih * scale);                  // 徐某写下这一行：原图
        ctx.restore();                                                              // 徐某写下这一行：恢复
        ctx.save();
        ctx.beginPath();
        ctx.rect(half, 0, half, ch);
        ctx.clip();        // 徐某写下这一行：右半
        ctx.drawImage(S.image, ox, oy, iw * scale, ih * scale);                     // 徐某写下这一行：效果
        ctx.restore();                                                              // 徐某写下这一行：恢复
        ctx.strokeStyle = 'rgba(255,255,255,.65)';
        ctx.lineWidth = 1;               // 徐某写下这一行：中线
        ctx.beginPath();
        ctx.moveTo(half, 0);
        ctx.lineTo(half, ch);
        ctx.stroke();    // 徐某写下这一行：画线
        ctx.fillStyle = 'rgba(0,0,0,.45)';
        ctx.fillRect(half - 52, 8, 36, 20);
        ctx.fillRect(half + 16, 8, 36, 20); // 徐某写下这一行：标签底
        ctx.fillStyle = '#fff';
        ctx.font = '11px Microsoft YaHei';
        ctx.textAlign = 'center'; // 徐某写下这一行：文字
        ctx.fillText('原图', half - 34, 22);
        ctx.fillText('效果', half + 34, 22);     // 徐某写下这一行：文字
    } else {                                                                      // 徐某写下这一行：普通
        ctx.drawImage(S.image, ox, oy, iw * scale, ih * scale);                     // 徐某写下这一行：绘制
    }
    const f = S.state && S.state.face;                                             // 徐某写下这一行：人脸
    if (f) {                                                                      // 徐某写下这一行：画框
        ctx.strokeStyle = '#6FB4FF';
        ctx.lineWidth = 2;                             // 徐某写下这一行：颜色
        ctx.strokeRect(ox + f[0] * scale, oy + f[1] * scale, f[2] * scale, f[3] * scale); // 徐某写下这一行：矩形
    }
    $('zoom-label').textContent = Math.round(scale * 100) + '%';                   // 徐某写下这一行：缩放显示
}

function viewerToImage(mx, my) {                                               // 徐某写下这一行：屏幕转图像坐标
    const {scale, ox, oy} = viewerGeometry();                                   // 徐某写下这一行：几何
    return {x: Math.round((mx - ox) / scale), y: Math.round((my - oy) / scale)}; // 徐某写下这一行：返回
}

function bindViewer() {                                                        // 徐某写下这一行：查看器事件
    const c = $('viewer');                                                       // 徐某写下这一行：元素
    let drag = null;                                                             // 徐某写下这一行：拖动状态
    c.addEventListener('wheel', (e) => {                                          // 徐某写下这一行：滚轮
        e.preventDefault();                                                        // 徐某写下这一行：阻止滚动
        const rect = c.getBoundingClientRect();                                    // 徐某写下这一行：矩形
        const mx = e.clientX - rect.left, my = e.clientY - rect.top;               // 徐某写下这一行：鼠标
        const before = viewerToImage(mx, my);                                      // 徐某写下这一行：缩放前
        const factor = e.deltaY < 0 ? 1.12 : 1 / 1.12;                            // 徐某写下这一行：比例
        S.zoom = clamp((S.fit ? viewerGeometry().scale : S.zoom) * factor, 0.02, 16); // 徐某写下这一行：新缩放
        S.fit = false;                                                             // 徐某写下这一行：退出适应
        const after = viewerGeometry();                                            // 徐某写下这一行：新几何
        S.panX = mx - (before.x * after.scale + (after.cw - after.iw * after.scale) / 2); // 徐某写下这一行：保持鼠标点
        S.panY = my - (before.y * after.scale + (after.ch - after.ih * after.scale) / 2); // 徐某写下这一行：保持鼠标点
        drawViewer();                                                              // 徐某写下这一行：重绘
    }, {passive: false});                                                      // 徐某写下这一行：非被动
    c.addEventListener('pointerdown', (e) => {                                    // 徐某写下这一行：按下
        const rect = c.getBoundingClientRect();                                    // 徐某写下这一行：矩形
        const mx = e.clientX - rect.left, my = e.clientY - rect.top;               // 徐某写下这一行：坐标
        if (S.pick) {                                                              // 徐某写下这一行：吸管
            const ip = viewerToImage(mx, my);                                        // 徐某写下这一行：图像坐标
            api('/api/pick', ip).then((res) => {                                      // 徐某写下这一行：提交
                if (res.ok) {
                    S.state.params = res.params;
                    S.state.rev = res.rev;
                    refreshPreview(res.rev);
                    setStatus(res.status);
                } // 徐某写下这一行：同步
                else setStatus(res.status || '吸管失败');                                // 徐某写下这一行：失败
            });
            S.pick = false;
            updatePickButton();                                      // 徐某写下这一行：退出吸管
            return;                                                                  // 徐某写下这一行：结束
        }
        drag = {x: e.clientX, y: e.clientY, px: S.panX, py: S.panY};              // 徐某写下这一行：记录起点
        c.setPointerCapture(e.pointerId);                                          // 徐某写下这一行：捕获
    });
    c.addEventListener('pointermove', (e) => {                                    // 徐某写下这一行：移动
        if (!drag) return;                                                         // 徐某写下这一行：未拖
        S.fit = false;                                                             // 徐某写下这一行：退出适应
        S.panX = drag.px + (e.clientX - drag.x);                                   // 徐某写下这一行：平移
        S.panY = drag.py + (e.clientY - drag.y);                                   // 徐某写下这一行：平移
        drawViewer();                                                              // 徐某写下这一行：重绘
    });
    c.addEventListener('pointerup', () => {
        drag = null;
    });                      // 徐某写下这一行：抬起
}

function updatePickButton() {                                                  // 徐某写下这一行：吸管按钮态
    document.querySelectorAll('[data-act="pick"]').forEach((b) => b.classList.toggle('active', S.pick)); // 徐某写下这一行：切换
}

/* ---------------- 直方图 ---------------- */
function drawHistogram() {                                                     // 徐某写下这一行：画直方图
    const c = $('histogram');
    if (!c || !S.state || !S.state.hist) return;        // 徐某写下这一行：元素
    const dpr = Number(c.dataset.dpr || 1);                                       // 徐某写下这一行：像素比
    const w = c.width / dpr, h = c.height / dpr;                                  // 徐某写下这一行：逻辑尺寸
    const ctx = c.getContext('2d');
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);        // 徐某写下这一行：上下文
    ctx.clearRect(0, 0, w, h);                                                    // 徐某写下这一行：清空
    ctx.fillStyle = 'rgba(255,255,255,.03)';
    ctx.fillRect(0, 0, w, h);            // 徐某写下这一行：底
    const hist = S.state.hist;                                                    // 徐某写下这一行：数据
    const sorted = hist.luma.slice().sort((a, b) => a - b);                        // 徐某写下这一行：排序
    const p = sorted[Math.floor(sorted.length * 0.995)] || 1;                      // 徐某写下这一行：99.5 分位
    const max = Math.max(1, p);                                                   // 徐某写下这一行：归一
    const draw = (arr, color, fill) => {                                          // 徐某写下这一行：画一条
        ctx.beginPath();                                                            // 徐某写下这一行：开始
        for (let x = 0; x < 256; x++) {                                             // 徐某写下这一行：逐桶
            const y = h - 2 - Math.min(1, arr[x] / max) * (h - 8);                     // 徐某写下这一行：高度
            const px = 2 + (x / 255) * (w - 4);                                        // 徐某写下这一行：横坐标
            if (x === 0) ctx.moveTo(px, y); else ctx.lineTo(px, y);                    // 徐某写下这一行：连线
        }
        if (fill) {
            ctx.lineTo(w - 2, h - 2);
            ctx.lineTo(2, h - 2);
            ctx.closePath();
            ctx.fillStyle = color;
            ctx.fill();
        } // 徐某写下这一行：填充
        else {
            ctx.strokeStyle = color;
            ctx.lineWidth = 1.2;
            ctx.stroke();
        }         // 徐某写下这一行：描边
    };
    draw(hist.luma, 'rgba(255,255,255,.10)', true);                                // 徐某写下这一行：亮度
    ctx.globalCompositeOperation = 'screen';                                       // 徐某写下这一行：叠加
    draw(hist.red, 'rgba(255,80,80,.85)', false);                                  // 徐某写下这一行：红
    draw(hist.green, 'rgba(80,230,140,.85)', false);                               // 徐某写下这一行：绿
    draw(hist.blue, 'rgba(90,150,255,.85)', false);                                // 徐某写下这一行：蓝
    ctx.globalCompositeOperation = 'source-over';                                  // 徐某写下这一行：恢复
}

/* ---------------- 曲线 ---------------- */
function curveCanvasPos(e) {                                                   // 徐某写下这一行：曲线坐标
    const c = $('curve');
    const r = c.getBoundingClientRect();                    // 徐某写下这一行：矩形
    return {
        x: clamp((e.clientX - r.left - 8) / (r.width - 16), 0, 1),
        y: clamp(1 - (e.clientY - r.top - 8) / (r.height - 16), 0, 1)
    }; // 徐某写下这一行：归一
}

function drawCurve() {                                                         // 徐某写下这一行：画曲线
    const c = $('curve');
    if (!c || !S.state || !S.state.curves) return;           // 徐某写下这一行：元素
    const dpr = Number(c.dataset.dpr || 1);                                       // 徐某写下这一行：像素比
    const w = c.width / dpr, h = c.height / dpr;                                  // 徐某写下这一行：逻辑
    const ctx = c.getContext('2d');
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);        // 徐某写下这一行：上下文
    ctx.clearRect(0, 0, w, h);                                                    // 徐某写下这一行：清空
    const pad = 8, iw = w - pad * 2, ih = h - pad * 2;                             // 徐某写下这一行：边距
    ctx.fillStyle = 'rgba(255,255,255,.03)';
    ctx.fillRect(pad, pad, iw, ih);       // 徐某写下这一行：底
    ctx.strokeStyle = 'rgba(255,255,255,.08)';
    ctx.lineWidth = 1;                  // 徐某写下这一行：网格
    for (let i = 1; i < 4; i++) {                                                  // 徐某写下这一行：四等分
        const x = pad + iw * i / 4, y = pad + ih * i / 4;                             // 徐某写下这一行：坐标
        ctx.beginPath();
        ctx.moveTo(x, pad);
        ctx.lineTo(x, pad + ih);
        ctx.stroke();   // 徐某写下这一行：竖线
        ctx.beginPath();
        ctx.moveTo(pad, y);
        ctx.lineTo(pad + iw, y);
        ctx.stroke();   // 徐某写下这一行：横线
    }
    ctx.strokeStyle = 'rgba(255,255,255,.18)';                                     // 徐某写下这一行：对角线
    ctx.beginPath();
    ctx.moveTo(pad, pad + ih);
    ctx.lineTo(pad + iw, pad);
    ctx.stroke(); // 徐某写下这一行：恒等线
    const curves = S.state.curves;                                                 // 徐某写下这一行：曲线
    const colors = {rgb: '#E8F0FA', red: '#FF6B6B', green: '#53E08D', blue: '#5C9BFF'}; // 徐某写下这一行：颜色
    ['red', 'green', 'blue', 'rgb'].forEach((ch) => {                              // 徐某写下这一行：逐通道
        if (ch !== 'rgb' && ch !== S.channel) return;                                // 徐某写下这一行：只画当前彩色通道
        const lut = curves.lut[ch];                                                  // 徐某写下这一行：表
        ctx.beginPath();                                                             // 徐某写下这一行：开始
        for (let i = 0; i < 256; i++) {                                              // 徐某写下这一行：逐级
            const x = pad + (i / 255) * iw, y = pad + ih - (lut[i] / 255) * ih;         // 徐某写下这一行：坐标
            if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);                       // 徐某写下这一行：连线
        }
        ctx.strokeStyle = colors[ch];
        ctx.lineWidth = ch === S.channel ? 2 : 1.2;     // 徐某写下这一行：线宽
        ctx.globalAlpha = ch === S.channel ? 1 : 0.45;                                // 徐某写下这一行：透明度
        ctx.stroke();
        ctx.globalAlpha = 1;                                            // 徐某写下这一行：描边
    });
    const pts = (S.curvePoints && S.curvePoints[S.channel]) || curves.points[S.channel] || []; // 徐某写下这一行：控制点
    pts.forEach((p) => {                                                          // 徐某写下这一行：逐点
        const x = pad + p.x * iw, y = pad + ih - p.y * ih;                           // 徐某写下这一行：坐标
        ctx.beginPath();
        ctx.arc(x, y, 4, 0, Math.PI * 2);                           // 徐某写下这一行：圆点
        ctx.fillStyle = colors[S.channel];
        ctx.fill();                               // 徐某写下这一行：填充
        ctx.strokeStyle = '#0b0e14';
        ctx.lineWidth = 1.5;
        ctx.stroke();               // 徐某写下这一行：描边
    });
}

function bindCurve() {                                                         // 徐某写下这一行：曲线事件
    const c = $('curve');                                                        // 徐某写下这一行：元素
    const points = () => {                                                       // 徐某写下这一行：当前点
        if (!S.curvePoints) S.curvePoints = JSON.parse(JSON.stringify(S.state.curves.points)); // 徐某写下这一行：复制
        if (!S.curvePoints[S.channel]) S.curvePoints[S.channel] = [{x: 0, y: 0}, {x: 1, y: 1}]; // 徐某写下这一行：兜底
        return S.curvePoints[S.channel];                                           // 徐某写下这一行：返回
    };
    c.addEventListener('contextmenu', (e) => {                                    // 徐某写下这一行：右键删除
        e.preventDefault();                                                        // 徐某写下这一行：阻止
        const p = curveCanvasPos(e);
        const pts = points();                          // 徐某写下这一行：位置
        let idx = -1;
        let best = 0.03;                                              // 徐某写下这一行：最近
        pts.forEach((q, i) => {
            const d = Math.hypot(q.x - p.x, q.y - p.y);
            if (d < best) {
                best = d;
                idx = i;
            }
        }); // 徐某写下这一行：查找
        if (idx > 0 && idx < pts.length - 1) {
            pts.splice(idx, 1);
            pushCurve();
        }    // 徐某写下这一行：删除
    });
    c.addEventListener('pointerdown', (e) => {                                    // 徐某写下这一行：按下
        if (e.button !== 0) return;                                                 // 徐某写下这一行：左键
        const p = curveCanvasPos(e);
        const pts = points();                          // 徐某写下这一行：位置
        let idx = -1;
        let best = 0.035;                                              // 徐某写下这一行：最近
        pts.forEach((q, i) => {
            const d = Math.hypot(q.x - p.x, q.y - p.y);
            if (d < best) {
                best = d;
                idx = i;
            }
        }); // 徐某写下这一行：查找
        if (idx < 0) {                                                               // 徐某写下这一行：新增
            idx = pts.findIndex((q) => q.x > p.x);                                     // 徐某写下这一行：插入位置
            if (idx < 0) idx = pts.length;                                             // 徐某写下这一行：末尾
            pts.splice(idx, 0, {x: p.x, y: p.y});                                    // 徐某写下这一行：插入
        }
        S.dragPoint = idx;
        c.setPointerCapture(e.pointerId);                         // 徐某写下这一行：记录
        drawCurve();                                                                // 徐某写下这一行：重绘
    });
    c.addEventListener('pointermove', (e) => {                                    // 徐某写下这一行：拖动
        if (S.dragPoint < 0) return;                                                // 徐某写下这一行：未拖
        const p = curveCanvasPos(e);
        const pts = points();                          // 徐某写下这一行：位置
        const i = S.dragPoint;                                                      // 徐某写下这一行：索引
        pts[i].y = p.y;                                                             // 徐某写下这一行：改 y
        if (i > 0 && i < pts.length - 1) pts[i].x = clamp(p.x, pts[i - 1].x + 0.002, pts[i + 1].x - 0.002); // 徐某写下这一行：x 受限
        drawCurve();                                                                // 徐某写下这一行：重绘
        clearTimeout(S.curveTimer);
        S.curveTimer = setTimeout(pushCurve, 120);        // 徐某写下这一行：节流提交
    });
    c.addEventListener('pointerup', () => {
        if (S.dragPoint >= 0) {
            S.dragPoint = -1;
            pushCurve();
        }
    }); // 徐某写下这一行：抬起
    c.addEventListener('pointercancel', () => {
        S.dragPoint = -1;
    });              // 徐某写下这一行：取消
}

async function pushCurve() {                                                    // 徐某写下这一行：提交曲线
    const pts = (S.curvePoints || {})[S.channel] || [{x: 0, y: 0}, {x: 1, y: 1}]; // 徐某写下这一行：点
    const res = await api('/api/curve', {channel: S.channel, points: pts});       // 徐某写下这一行：提交
    if (res.ok) {                                                                  // 徐某写下这一行：成功
        S.state.curves = res.curves;
        S.state.rev = res.rev;                          // 徐某写下这一行：同步
        S.curvePoints = JSON.parse(JSON.stringify(res.curves.points));               // 徐某写下这一行：本地
        drawCurve();
        refreshPreview(res.rev);                                        // 徐某写下这一行：刷新
    }
}

/* ---------------- 动作 ---------------- */
const ACTIONS = {                                                               // 徐某写下这一行：动作表
    async open_files() {                                                          // 徐某写下这一行：打开文件
        const d = await api('/api/dialog', {type: 'open', title: '打开图片'});      // 徐某写下这一行：系统框
        if (d.paths && d.paths.length) applyState(await api('/api/open', {paths: d.paths}), true); // 徐某写下这一行：打开
    },
    async open_folder() {                                                         // 徐某写下这一行：打开文件夹
        const d = await api('/api/dialog', {type: 'folder', title: '打开文件夹'});  // 徐某写下这一行：系统框
        if (d.path) applyState(await api('/api/open_folder', {folder: d.path}), true); // 徐某写下这一行：打开
    },
    async clipboard() {
        const res = await api('/api/clipboard');
        if (res.ok) applyState(res, true); else setStatus(res.error || '剪贴板里没有图片');
    }, // 徐某写下这一行：剪贴板
    async auto_wb() {
        applyState(await api('/api/auto_wb'), false);
    },             // 徐某写下这一行：自动白平衡
    async auto_exposure() {
        applyState(await api('/api/auto_exposure'), false);
    }, // 徐某写下这一行：自动曝光
    async face() {
        const res = await api('/api/face');
        if (S.state) {
            S.state.face = res.face;
        }
        setStatus(res.status);
        drawViewer();
    }, // 徐某写下这一行：人脸
    async reset_all() {
        applyState(await api('/api/reset'), true);
    },              // 徐某写下这一行：重置
    async reset_curve() {
        const res = await api('/api/reset_curve');
        if (res.ok) {
            S.state.curves = res.curves;
            S.curvePoints = null;
            drawCurve();
            refreshPreview(res.rev);
        }
    }, // 徐某写下这一行：曲线复位
    async rotate_left() {
        applyState(await api('/api/rotate', {delta: -1}), false);
    }, // 徐某写下这一行：左转
    async rotate_right() {
        applyState(await api('/api/rotate', {delta: 1}), false);
    }, // 徐某写下这一行：右转
    async copy_settings() {
        const res = await api('/api/copy');
        setStatus(res.status || '已复制');
    }, // 徐某写下这一行：复制
    async paste_settings() {
        applyState(await api('/api/paste'), true);
    },          // 徐某写下这一行：粘贴
    async undo() {
        applyState(await api('/api/undo'), true);
    },                    // 徐某写下这一行：撤销
    async redo() {
        applyState(await api('/api/redo'), true);
    },                    // 徐某写下这一行：重做
    async save() {
        const res = await api('/api/save', {});
        setStatus(res.status || res.message || '已保存');
    }, // 徐某写下这一行：保存
    async export() {
        openExport();
    },                                             // 徐某写下这一行：导出
    async batch() {
        openBatch();
    },                                               // 徐某写下这一行：批处理
    async compare() {
        S.compare = !S.compare;
        drawViewer();
        setStatus(S.compare ? '对比模式：左原图 / 右效果' : '普通模式');
    }, // 徐某写下这一行：对比
    async fit() {
        S.fit = true;
        S.panX = S.panY = 0;
        drawViewer();
    },              // 徐某写下这一行：适应
    async actual() {
        S.fit = false;
        S.zoom = 1;
        S.panX = S.panY = 0;
        drawViewer();
    }, // 徐某写下这一行：100%
    async pick() {
        S.pick = !S.pick;
        updatePickButton();
        setStatus(S.pick ? '吸管模式：点击画面中性灰区域' : '普通模式');
    }, // 徐某写下这一行：吸管
    async 'zoom-in'() {
        S.fit = false;
        S.zoom *= 1.2;
        drawViewer();
    },             // 徐某写下这一行：放大
    async 'zoom-out'() {
        S.fit = false;
        S.zoom /= 1.2;
        drawViewer();
    },            // 徐某写下这一行：缩小
    async about() {
        openAbout();
    },                                                // 徐某写下这一行：关于
    async settings() {
        openSettings();
    },                                          // 徐某写下这一行：首选项
    async shortcuts() {
        openShortcuts();
    },                                        // 徐某写下这一行：快捷键
    async fullscreen() {
        if (!document.fullscreenElement) document.documentElement.requestFullscreen(); else document.exitFullscreen();
    }, // 徐某写下这一行：全屏
    async preset_apply() {                                                         // 徐某写下这一行：套预设
        if (!S.selectedPreset) {
            setStatus('请先选择一个预设');
            return;
        }               // 徐某写下这一行：未选
        applyState(await api('/api/preset', {action: 'apply', name: S.selectedPreset}), true); // 徐某写下这一行：应用
    },
    async preset_save() {                                                          // 徐某写下这一行：保存预设
        const name = prompt('请输入预设名称：', '我的预设');                            // 徐某写下这一行：输入
        if (!name) return;                                                           // 徐某写下这一行：取消
        const res = await api('/api/preset', {action: 'save', name});               // 徐某写下这一行：保存
        if (res.ok) {
            S.state.presets = res.presets;
            S.selectedPreset = name;
            updateDynamic();
        } // 徐某写下这一行：刷新
        setStatus(res.status || res.error);                                          // 徐某写下这一行：状态
    },
    async preset_delete() {                                                        // 徐某写下这一行：删除预设
        if (!S.selectedPreset) {
            setStatus('请先选择一个预设');
            return;
        }               // 徐某写下这一行：未选
        if (!confirm('确定删除预设“' + S.selectedPreset + '”？')) return;               // 徐某写下这一行：确认
        const res = await api('/api/preset', {action: 'delete', name: S.selectedPreset}); // 徐某写下这一行：删除
        if (res.ok) {
            S.state.presets = res.presets;
            S.selectedPreset = '';
            updateDynamic();
        } // 徐某写下这一行：刷新
        setStatus(res.status || res.error);                                          // 徐某写下这一行：状态
    },
    async preset_import() {                                                        // 徐某写下这一行：导入预设
        const d = await api('/api/dialog', {type: 'open', title: '导入预设'});       // 徐某写下这一行：系统框
        if (!d.paths || !d.paths.length) return;                                      // 徐某写下这一行：取消
        const res = await api('/api/preset', {action: 'import', path: d.paths[0]}); // 徐某写下这一行：导入
        if (res.ok) {
            S.state.presets = res.presets;
            updateDynamic();
        }                // 徐某写下这一行：刷新
        setStatus(res.status || res.error);                                          // 徐某写下这一行：状态
    },
    async preset_export() {                                                        // 徐某写下这一行：导出预设
        if (!S.selectedPreset) {
            setStatus('请先选择一个预设');
            return;
        }               // 徐某写下这一行：未选
        const d = await api('/api/dialog', {
            type: 'save',
            title: '导出预设',
            filter: '预设 JSON|*.json',
            initial: S.selectedPreset + '.json'
        }); // 徐某写下这一行：系统框
        if (!d.path) return;                                                         // 徐某写下这一行：取消
        const res = await api('/api/preset', {action: 'export', name: S.selectedPreset, path: d.path}); // 徐某写下这一行：导出
        setStatus(res.status || res.error);                                          // 徐某写下这一行：状态
    },
    async choose_wm_image() {                                                      // 徐某写下这一行：选择图片水印
        const d = await api('/api/dialog', {type: 'open', title: '选择图片水印'});    // 徐某写下这一行：系统框
        if (d.paths && d.paths.length) {                                              // 徐某写下这一行：选中
            const res = await api('/api/param', {key: 'wmImagePath', value: d.paths[0]}); // 徐某写下这一行：写参数
            if (res.ok) {
                S.state.params = res.params;
                refreshPreview(res.rev);
            }         // 徐某写下这一行：刷新
        }
    },
    async choose_color() {
    },                                                       // 徐某写下这一行：颜色用原生控件
};

function doAction(name) {                                                       // 徐某写下这一行：执行动作
    if (!name) return;                                                            // 徐某写下这一行：空
    if (ACTIONS[name]) ACTIONS[name]();                                           // 徐某写下这一行：调用
}

/* ---------------- 菜单 ---------------- */
function openMenu(name, anchor) {                                               // 徐某写下这一行：菜单
    closeMenu();                                                                  // 徐某写下这一行：关旧的
    const items = {                                                               // 徐某写下这一行：菜单项
        file: [['打开…', 'open_files'], ['打开文件夹…', 'open_folder'], ['从剪贴板粘贴', 'clipboard'], ['-'], ['保存', 'save'], ['导出…', 'export'], ['批处理…', 'batch'], ['-'], ['退出', 'quit']], // 徐某写下这一行：文件
        edit: [['撤销', 'undo'], ['重做', 'redo'], ['-'], ['复制设置', 'copy_settings'], ['粘贴设置', 'paste_settings'], ['重置全部', 'reset_all']], // 徐某写下这一行：编辑
        view: [['适应窗口', 'fit'], ['100%', 'actual'], ['前后对比', 'compare'], ['全屏', 'fullscreen']], // 徐某写下这一行：视图
        tools: [['自动白平衡', 'auto_wb'], ['自动曝光', 'auto_exposure'], ['人脸定位', 'face'], ['首选项…', 'settings']], // 徐某写下这一行：工具
        help: [['快捷键', 'shortcuts'], ['关于', 'about']],                            // 徐某写下这一行：帮助
    }[name] || [];                                                                // 徐某写下这一行：取
    const div = document.createElement('div');                                     // 徐某写下这一行：容器
    div.className = 'menu-pop';                                                    // 徐某写下这一行：样式
    const r = anchor.getBoundingClientRect();                                       // 徐某写下这一行：位置
    div.style.cssText = 'position:fixed;z-index:80;left:' + r.left + 'px;top:' + r.bottom + 'px;background:var(--panel);border:1px solid var(--line);border-radius:9px;padding:5px;min-width:170px;box-shadow:0 18px 40px rgba(0,0,0,.4)'; // 徐某写下这一行：定位
    items.forEach(([label, act]) => {                                              // 徐某写下这一行：逐项
        if (label === '-') {
            const hr = document.createElement('div');
            hr.style.cssText = 'height:1px;background:var(--line);margin:4px 2px';
            div.appendChild(hr);
            return;
        } // 徐某写下这一行：分隔
        const b = document.createElement('div');
        b.textContent = label;              // 徐某写下这一行：项
        b.style.cssText = 'padding:6px 10px;border-radius:6px;cursor:pointer;color:var(--text)'; // 徐某写下这一行：样式
        b.onmouseenter = () => {
            b.style.background = 'color-mix(in srgb, var(--accent) 20%, transparent)';
        }; // 徐某写下这一行：悬停
        b.onmouseleave = () => {
            b.style.background = 'transparent';
        };               // 徐某写下这一行：离开
        b.onclick = () => {
            closeMenu();
            if (act === 'quit') api('/api/close'); else doAction(act);
        }; // 徐某写下这一行：点击
        div.appendChild(b);                                                          // 徐某写下这一行：加入
    });                                                                           // 徐某写下这一行：结束
    document.body.appendChild(div);                                                // 徐某写下这一行：加入
    setTimeout(() => document.addEventListener('click', closeMenu, {once: true}), 0); // 徐某写下这一行：点外关闭
}

function closeMenu() {
    document.querySelectorAll('.menu-pop').forEach((x) => x.remove());
} // 徐某写下这一行：关闭菜单

/* ---------------- 模态 ---------------- */
function modal(html, onOpen) {                                                  // 徐某写下这一行：打开模态
    const root = $('modal-root');                                                 // 徐某写下这一行：容器
    root.classList.remove('hidden');                                              // 徐某写下这一行：显示
    root.innerHTML = '<div class="modal">' + html + '</div>';                     // 徐某写下这一行：内容
    root.firstChild.querySelectorAll('[data-close]').forEach((b) => {
        b.onclick = closeModal;
    }); // 徐某写下这一行：关闭
    root.onclick = (e) => {
        if (e.target === root) closeModal();
    };                // 徐某写下这一行：点遮罩关闭
    if (onOpen) onOpen(root.firstChild);                                          // 徐某写下这一行：回调
}

function closeModal() {
    const root = $('modal-root');
    root.classList.add('hidden');
    root.innerHTML = '';
} // 徐某写下这一行：关闭

function openAbout() {                                                          // 徐某写下这一行：关于
    modal('<h2>光影工坊 XuVision Studio</h2><p class="muted">作者：徐某 · Ruby 3.3 / 本地 Web UI 版 1.0.0</p>' +
        '<p>一款参数化、非破坏性专业图像处理器：RAW 预览兜底 · 15 款胶片/7 款相纸 · 曲线 · HSL 八色区 · 光晕/眩光/柔光镜/颗粒/暗角 · 13 种特效 · 人脸定位 · 水印 · 批处理 · 预设 · 8 套主题 · 33³ .cube LUT。</p>' +
        '<p class="muted">零第三方图像库：全部像素算法为手写 Ruby 实现；图像编解码经系统 GDI+。设置与预设目录：%APPDATA%\\XuMou Studio\\XuVisionStudio。免责声明：胶片/相纸名称仅用于描述外观风格，商标归各自权利人。</p>' +
        '<div class="bar"><button data-close>知道了</button></div>');
}

function openShortcuts() {                                                      // 徐某写下这一行：快捷键
    const rows = [['Ctrl+O / Ctrl+S / Ctrl+E', '打开 / 保存 / 导出'], ['Ctrl+B', '批处理'], ['Ctrl+Z / Ctrl+Y', '撤销 / 重做'], ['Ctrl+0 / Ctrl+1', '适应窗口 / 100%'], ['Ctrl++ / Ctrl+-', '放大 / 缩小'], ['\\', '前后对比'], ['W / F', '白平衡吸管 / 人脸定位'], ['← / →', '上一张 / 下一张'], ['F11 / Ctrl+,', '全屏 / 首选项'], ['Ctrl+Alt+C / Ctrl+Alt+V', '复制设置 / 粘贴设置']]; // 徐某写下这一行：表
    modal('<h2>快捷键</h2><table>' + rows.map(([k, v]) => '<tr><td>' + k + '</td><td>' + v + '</td></tr>').join('') + '</table><div class="bar"><button data-close>关闭</button></div>');
}

function openSettings() {                                                       // 徐某写下这一行：首选项
    const st = S.state.settings;                                                  // 徐某写下这一行：设置
    const themes = S.state.themes.map((t, i) => '<option value="' + i + '"' + (i === S.state.theme ? ' selected' : '') + '>' + t.name + '</option>').join(''); // 徐某写下这一行：主题
    modal('<h2>首选项</h2><div class="grid">' +
        '<label>主题</label><select id="set-theme">' + themes + '</select>' +
        '<label>预览长边</label><input id="set-preview" type="number" min="240" max="6000" value="' + st.previewEdge + '">' +
        '<label>线程数（0=自动）</label><input id="set-threads" type="number" min="0" max="128" value="' + st.threads + '">' +
        '<label>撤销层数</label><input id="set-undo" type="number" min="10" max="300" value="' + st.undoLevels + '">' +
        '<label>玻璃不透明度</label><input id="set-glass" type="range" min="30" max="100" value="' + st.glassOpacity + '"><span id="glass-val">' + st.glassOpacity + '</span>' +
        '</div><p class="muted">预览长边越小，Ruby 纯 CPU 渲染越快；导出始终使用原图。</p>' +
        '<div class="bar"><button data-close>取消</button><button class="primary" id="set-ok">确定</button></div>',
        (m) => {
            m.querySelector('#set-glass').oninput = (e) => {
                m.querySelector('#glass-val').textContent = e.target.value;
            };
            m.querySelector('#set-ok').onclick = async () => {
                const res = await api('/api/settings', {
                    theme: Number(m.querySelector('#set-theme').value),
                    previewEdge: Number(m.querySelector('#set-preview').value),
                    threads: Number(m.querySelector('#set-threads').value),
                    undoLevels: Number(m.querySelector('#set-undo').value),
                    glassOpacity: Number(m.querySelector('#set-glass').value)
                });
                if (res.ok) {
                    closeModal();
                    const st2 = await getJSON('/api/state');
                    applyState(st2, true);
                    setStatus('首选项已保存');
                }
            };
        });
}

function defaultExportName() {                                                  // 徐某写下这一行：默认文件名
    const p = S.state.params;                                                      // 徐某写下这一行：参数
    const m = S.state.meta;                                                        // 徐某写下这一行：信息
    const name = (m.name || 'image').replace(/\.[^.]+$/, '');                       // 徐某写下这一行：原名
    const film = (S.state.films.find((f) => f.id === p.filmStock) || {id: 'none'}).id; // 徐某写下这一行：胶片
    const paper = (S.state.prints.find((x) => x.id === p.printStock) || {id: 'none'}).id; // 徐某写下这一行：相纸
    const d = new Date();
    const pad = (n) => String(n).padStart(2, '0');             // 徐某写下这一行：日期
    return (p.exportFileNamePattern || '%name%')                                     // 徐某写下这一行：模板
        .replace(/%name%/g, name).replace(/%film%/g, film).replace(/%paper%/g, paper) // 徐某写下这一行：替换
        .replace(/%date%/g, d.getFullYear() + pad(d.getMonth() + 1) + pad(d.getDate())) // 徐某写下这一行：日期
        .replace(/%time%/g, pad(d.getHours()) + pad(d.getMinutes()) + pad(d.getSeconds())) // 徐某写下这一行：时间
        .replace(/%index%/g, '0001');                                                  // 徐某写下这一行：序号
}

function openExport() {                                                         // 徐某写下这一行：导出对话框
    const p = S.state.params;                                                      // 徐某写下这一行：参数
    const dir = S.state.exportDir || '';                                            // 徐某写下这一行：目录
    const name = defaultExportName();                                              // 徐某写下这一行：名称
    const suggested = (dir ? dir.replace(/[\\\/]$/, '') + '\\' : '') + name + '.' + (p.exportFormat || 'jpg'); // 徐某写下这一行：路径
    modal('<h2>导出</h2><div class="grid">' +
        '<label>输出文件</label><div style="display:flex;gap:6px"><input id="exp-path" type="text" value="' + suggested.replace(/"/g, '&quot;') + '"><button id="exp-browse">浏览…</button></div>' +
        '<label>格式</label><div style="display:flex;gap:8px"><select id="exp-format"><option>jpg</option><option>png</option><option>bmp</option><option>tif</option><option>ico</option></select>' +
        '<label style="align-self:center">质量</label><input id="exp-quality" type="number" min="1" max="100" style="width:70px" value="' + p.exportQuality + '">' +
        '<label style="align-self:center"><input id="exp-16" type="checkbox"> 16 位 TIFF</label></div>' +
        '<label>输出尺寸</label><div style="display:flex;gap:6px;align-items:center"><input id="exp-resize" type="checkbox"><span>宽</span><input id="exp-w" type="number" value="0" style="width:78px"><span>高</span><input id="exp-h" type="number" value="0" style="width:78px"><label><input id="exp-keep" type="checkbox" checked> 保持比例</label></div>' +
        '<label>33³ LUT</label><div style="display:flex;gap:6px;align-items:center"><input id="exp-lut" type="checkbox"><input id="exp-lut-path" type="text" value="' + ((dir ? dir.replace(/[\\\/]$/, '') + '\\' : '') + name + '.cube').replace(/"/g, '&quot;') + '"></div>' +
        '<label>文件名模板</label><div style="display:flex;gap:6px"><input id="exp-pattern" type="text" value="' + (p.exportFileNamePattern || '').replace(/"/g, '&quot;') + '"><button id="exp-apply">应用模板</button></div>' +
        '</div><p class="muted">水印设置请到左侧“特效”页签底部；导出会沿用当前参数。模板变量：%name% %film% %paper% %date% %time% %index%。</p>' +
        '<div class="bar"><button data-close>取消</button><button class="primary" id="exp-ok">导出</button></div>',
        (m) => {
            m.querySelector('#exp-format').value = (p.exportFormat || 'jpg');           // 徐某写下这一行：格式
            m.querySelector('#exp-browse').onclick = async () => {                       // 徐某写下这一行：浏览
                const fmt = m.querySelector('#exp-format').value;                          // 徐某写下这一行：格式
                const d = await api('/api/dialog', {
                    type: 'save',
                    title: '导出图片',
                    filter: fmt.toUpperCase() + '|*.' + fmt,
                    initial: m.querySelector('#exp-path').value.split(/[\\\/]/).pop()
                }); // 徐某写下这一行：系统框
                if (d.path) m.querySelector('#exp-path').value = d.path;                   // 徐某写下这一行：写
            };
            m.querySelector('#exp-apply').onclick = () => {                              // 徐某写下这一行：应用模板
                const pat = m.querySelector('#exp-pattern').value;                          // 徐某写下这一行：模板
                const old = p.exportFileNamePattern;
                p.exportFileNamePattern = pat;          // 徐某写下这一行：临时
                const nm = defaultExportName();
                p.exportFileNamePattern = old;               // 徐某写下这一行：还原
                const fmt = m.querySelector('#exp-format').value;                           // 徐某写下这一行：格式
                const cur = m.querySelector('#exp-path').value;                             // 徐某写下这一行：当前
                const folder = cur.replace(/[^\\\/]*$/, '');                               // 徐某写下这一行：目录
                m.querySelector('#exp-path').value = folder + nm + '.' + fmt;                // 徐某写下这一行：更新
                m.querySelector('#exp-lut-path').value = folder + nm + '.cube';              // 徐某写下这一行：更新
            };
            m.querySelector('#exp-ok').onclick = async () => {                            // 徐某写下这一行：导出
                const path = m.querySelector('#exp-path').value.trim();                     // 徐某写下这一行：路径
                if (!path) {
                    alert('请填写输出文件路径');
                    return;
                }                          // 徐某写下这一行：校验
                const body = {                                                             // 徐某写下这一行：请求
                    path,
                    format: m.querySelector('#exp-format').value,
                    quality: Number(m.querySelector('#exp-quality').value), // 徐某写下这一行：基本
                    sixteen: m.querySelector('#exp-16').checked,
                    resize: m.querySelector('#exp-resize').checked,               // 徐某写下这一行：16 位/缩放
                    width: Number(m.querySelector('#exp-w').value),
                    height: Number(m.querySelector('#exp-h').value),          // 徐某写下这一行：尺寸
                    keepAspect: m.querySelector('#exp-keep').checked,
                    exportLut: m.querySelector('#exp-lut').checked,          // 徐某写下这一行：比例/LUT
                    lutPath: m.querySelector('#exp-lut-path').value,                                            // 徐某写下这一行：LUT 路径
                };
                setStatus('正在全尺寸渲染…');                                               // 徐某写下这一行：状态
                const res = await api('/api/export', body);                                  // 徐某写下这一行：导出
                setStatus(res.status || '导出完成');                                         // 徐某写下这一行：状态
                if (res.ok) {
                    closeModal();
                    alert(res.message || '导出完成');
                } else alert(res.status || '导出失败'); // 徐某写下这一行：提示
            };
        });
}

function openBatch() {                                                          // 徐某写下这一行：批处理
    const b = S.state.batch || {files: [], log: ''};                             // 徐某写下这一行：批状态
    const presets = ['（使用当前调整）', ...(S.state.presets || [])].map((n) => '<option>' + n + '</option>').join(''); // 徐某写下这一行：预设
    modal('<h2>批量处理</h2><div style="display:grid;grid-template-columns:1fr 260px;gap:14px">' +
        '<div><div id="batch-list" class="list" style="height:320px;overflow:auto"></div><div id="batch-log" class="muted">' + (b.log || '共 0 张') + '</div><div style="height:8px;background:var(--line);border-radius:5px;margin-top:8px"><div id="batch-progress" style="height:100%;width:0;background:var(--accent);border-radius:5px"></div></div></div>' +
        '<div style="display:flex;flex-direction:column;gap:6px">' +
        '<button id="batch-add">加入文件…</button><button id="batch-folder">加入文件夹…</button><button id="batch-clear">清空</button>' +
        '<label class="muted">套用预设</label><select id="batch-preset">' + presets + '</select>' +
        '<label class="muted">输出目录</label><div style="display:flex;gap:4px"><input id="batch-dir" type="text" value="' + (S.state.exportDir || '').replace(/"/g, '&quot;') + '"><button id="batch-dir-b">…</button></div>' +
        '<label class="muted">格式 / 质量</label><div style="display:flex;gap:6px"><select id="batch-format"><option>jpg</option><option>png</option><option>bmp</option><option>tif</option></select><input id="batch-quality" type="number" min="1" max="100" value="95" style="width:75px"></div>' +
        '<button id="batch-start" class="primary">开始处理</button>' +
        '</div></div><div class="bar"><button data-close>关闭</button></div>',
        (m) => {
            const refresh = (bb) => {                                                  // 徐某写下这一行：刷新
                const list = m.querySelector('#batch-list');
                if (!list) return;           // 徐某写下这一行：列表
                list.innerHTML = (bb.files || []).map((f) => '<div class="item">' + f.split(/[\\\/]/).pop() + '</div>').join('') || '<div class="item">（空）</div>'; // 徐某写下这一行：项
                m.querySelector('#batch-log').textContent = bb.log || '';                 // 徐某写下这一行：日志
                const pct = bb.total ? (bb.done / bb.total * 100) : 0;                     // 徐某写下这一行：进度
                m.querySelector('#batch-progress').style.width = pct + '%';                // 徐某写下这一行：条
            };
            refresh(b);                                                                // 徐某写下这一行：初始
            const doBatch = async (body) => {
                const res = await api('/api/batch', body);
                if (res.batch) {
                    S.state.batch = res.batch;
                    refresh(res.batch);
                }
            }; // 徐某写下这一行：提交
            m.querySelector('#batch-add').onclick = async () => {
                const d = await api('/api/dialog', {type: 'open', title: '加入图片'});
                if (d.paths) doBatch({action: 'add', paths: d.paths});
            }; // 徐某写下这一行：加文件
            m.querySelector('#batch-folder').onclick = async () => {
                const d = await api('/api/dialog', {type: 'folder', title: '加入文件夹'});
                if (d.path) doBatch({action: 'folder', folder: d.path});
            }; // 徐某写下这一行：加目录
            m.querySelector('#batch-clear').onclick = () => doBatch({action: 'clear'}); // 徐某写下这一行：清空
            m.querySelector('#batch-dir-b').onclick = async () => {
                const d = await api('/api/dialog', {type: 'folder', title: '输出目录'});
                if (d.path) m.querySelector('#batch-dir').value = d.path;
            }; // 徐某写下这一行：选目录
            m.querySelector('#batch-start').onclick = () => doBatch({
                action: 'start',
                outDir: m.querySelector('#batch-dir').value,
                preset: m.querySelector('#batch-preset').value,
                format: m.querySelector('#batch-format').value,
                quality: Number(m.querySelector('#batch-quality').value)
            }); // 徐某写下这一行：开始
            const timer = setInterval(async () => {                                    // 徐某写下这一行：轮询
                if (!document.body.contains(m)) {
                    clearInterval(timer);
                    return;
                }          // 徐某写下这一行：窗口关了
                const st = await getJSON('/api/state');
                S.state.batch = st.batch;
                refresh(st.batch); // 徐某写下这一行：刷新
            }, 900);                                                                   // 徐某写下这一行：间隔
        });
}

/* ---------------- 全局事件 ---------------- */
function bindGlobal() {                                                         // 徐某写下这一行：绑定全局
    document.querySelectorAll('#toolbar [data-act]').forEach((b) => {
        b.onclick = () => doAction(b.dataset.act);
    }); // 徐某写下这一行：工具栏
    document.querySelectorAll('.menu').forEach((m) => {
        m.onclick = (e) => {
            e.stopPropagation();
            openMenu(m.dataset.menu, m);
        };
    }); // 徐某写下这一行：菜单
    document.querySelectorAll('#channel-bar button').forEach((b) => {
        b.onclick = () => {
            S.channel = b.dataset.channel;
            S.curvePoints = null;
            document.querySelectorAll('#channel-bar button').forEach((x) => x.classList.toggle('active', x === b));
            drawCurve();
        };
    }); // 徐某写下这一行：通道
    window.addEventListener('resize', () => {
        resizeCanvases();
    });                 // 徐某写下这一行：窗口
    window.addEventListener('keydown', onKey);                                     // 徐某写下这一行：快捷键
    bindViewer();
    bindCurve();                                                     // 徐某写下这一行：画布事件
    bindDrop();                                                                    // 徐某写下这一行：拖放
    setInterval(pollState, 2400);                                                  // 徐某写下这一行：轮询
}

function isTyping(e) {                                                          // 徐某写下这一行：是否在输入
    const t = e.target;                                                           // 徐某写下这一行：目标
    return t && (t.tagName === 'INPUT' || t.tagName === 'TEXTAREA' || t.tagName === 'SELECT' || t.isContentEditable); // 徐某写下这一行：判断
}

function onKey(e) {                                                             // 徐某写下这一行：快捷键
    const ctrl = e.ctrlKey || e.metaKey;                                           // 徐某写下这一行：Ctrl
    if (isTyping(e) && !(ctrl && ['o', 's', 'e', 'b', 'z', 'y'].includes(e.key.toLowerCase()))) return; // 徐某写下这一行：输入中只放行文件类
    if (ctrl && e.altKey && e.key.toLowerCase() === 'c') {
        e.preventDefault();
        doAction('copy_settings');
        return;
    } // 徐某写下这一行：复制
    if (ctrl && e.altKey && e.key.toLowerCase() === 'v') {
        e.preventDefault();
        doAction('paste_settings');
        return;
    } // 徐某写下这一行：粘贴
    if (ctrl) {                                                                    // 徐某写下这一行：Ctrl 组合
        const k = e.key.toLowerCase();                                              // 徐某写下这一行：小写
        if (k === 'o') {
            e.preventDefault();
            doAction('open_files');
        }              // 徐某写下这一行：打开
        else if (k === 's') {
            e.preventDefault();
            doAction('save');
        }               // 徐某写下这一行：保存
        else if (k === 'e') {
            e.preventDefault();
            doAction('export');
        }             // 徐某写下这一行：导出
        else if (k === 'b') {
            e.preventDefault();
            doAction('batch');
        }              // 徐某写下这一行：批量
        else if (k === 'z') {
            e.preventDefault();
            doAction('undo');
        }               // 徐某写下这一行：撤销
        else if (k === 'y') {
            e.preventDefault();
            doAction('redo');
        }               // 徐某写下这一行：重做
        else if (k === '0') {
            e.preventDefault();
            doAction('fit');
        }                // 徐某写下这一行：适应
        else if (k === '1') {
            e.preventDefault();
            doAction('actual');
        }             // 徐某写下这一行：100%
        else if (k === '+' || k === '=') {
            e.preventDefault();
            doAction('zoom-in');
        } // 徐某写下这一行：放大
        else if (k === '-') {
            e.preventDefault();
            doAction('zoom-out');
        }           // 徐某写下这一行：缩小
        else if (k === ',') {
            e.preventDefault();
            doAction('settings');
        }           // 徐某写下这一行：设置
        return;                                                                      // 徐某写下这一行：结束
    }
    if (e.key === '\\') {
        e.preventDefault();
        doAction('compare');
    }               // 徐某写下这一行：对比
    else if (e.key.toLowerCase() === 'w') doAction('pick');                        // 徐某写下这一行：吸管
    else if (e.key.toLowerCase() === 'f') doAction('face');                        // 徐某写下这一行：人脸
    else if (e.key === 'ArrowLeft') {
        e.preventDefault();
        doAction('prev');
    }      // 徐某写下这一行：上一张
    else if (e.key === 'ArrowRight') {
        e.preventDefault();
        doAction('next');
    }     // 徐某写下这一行：下一张
    else if (e.key === 'F11') {
        e.preventDefault();
        doAction('fullscreen');
    }      // 徐某写下这一行：全屏
}

ACTIONS.prev = async () => {
    applyState(await api('/api/next', {delta: -1}), true);
}; // 徐某写下这一行：上一张
ACTIONS.next = async () => {
    applyState(await api('/api/next', {delta: 1}), true);
};  // 徐某写下这一行：下一张

function bindDrop() {                                                           // 徐某写下这一行：拖放
    document.addEventListener('dragover', (e) => {
        e.preventDefault();
    });         // 徐某写下这一行：悬停
    document.addEventListener('drop', async (e) => {                                // 徐某写下这一行：放下
        e.preventDefault();                                                          // 徐某写下这一行：阻止
        const files = Array.from(e.dataTransfer.files || []);                         // 徐某写下这一行：文件
        for (const f of files) {                                                      // 徐某写下这一行：逐个
            const res = await fetch('/api/upload', {
                method: 'POST',
                headers: {'X-Filename': encodeURIComponent(f.name)},
                body: f
            }); // 徐某写下这一行：上传
            const st = await res.json();                                                // 徐某写下这一行：状态
            if (st && st.ok) applyState(st, true);                                       // 徐某写下这一行：应用
        }
    });
}

async function pollState() {                                                    // 徐某写下这一行：轮询状态
    try {                                                                         // 徐某写下这一行：容错
        const st = await getJSON('/api/state');                                      // 徐某写下这一行：取
        if (!st || !st.ok) return;                                                   // 徐某写下这一行：无效
        const changed = st.rev !== S.state.rev;                                      // 徐某写下这一行：版本变化
        S.state.status = st.status;
        S.state.renderMs = st.renderMs;
        S.state.hist = st.hist;
        S.state.face = st.face;
        S.state.batch = st.batch; // 徐某写下这一行：轻量更新
        setStatus(st.status);                                                        // 徐某写下这一行：状态
        if (changed && st.rev > S.loadedRev && !S.fetching) {
            S.state.rev = st.rev;
            refreshPreview(st.rev);
        } // 徐某写下这一行：取预览
        if (st.batch && st.batch.running !== (S.state.batch && S.state.batch.running)) S.state.batch = st.batch; // 徐某写下这一行：批处理
        drawHistogram();
        drawViewer();                                               // 徐某写下这一行：重绘
    } catch (e) { /* 徐某写下这一行：轮询失败忽略 */
    }
}

window.addEventListener('DOMContentLoaded', boot);                               // 徐某写下这一行：启动
window.addEventListener('resize', () => setTimeout(resizeCanvases, 60));         // 徐某写下这一行：尺寸
