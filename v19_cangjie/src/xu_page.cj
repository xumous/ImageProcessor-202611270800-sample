// =============================================================================
// PAGE_HTML —— 内嵌前端（作者：徐某）
// 单文件 HTML/CSS/JS：10 个参数页签、查看器、胶片条、直方图、曲线编辑器、
// 8 套主题、对话框、快捷键、拖放与上传。所有数值都通过 /api/render 回到仓颉。
// =============================================================================
package xuvision                                       // 与后端同包，直接访问状态

let PAGE_HTML: String = """
<!doctype html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>光影工坊 XuVision Studio · 仓颉版</title>
<style>
:root{--back:#eef4fa;--panel:#ffffff;--text:#202c3c;--accent:#3c8cf0;--border:rgba(60,80,110,.18);--glass:0.82;--input:#f4f7fb}
body[data-theme="0"]{--back:#eef4fa;--panel:#ffffff;--text:#202c3c;--accent:#3c8cf0;--border:rgba(60,80,110,.18);--input:#f4f7fb}
body[data-theme="1"]{--back:#141a24;--panel:#1c222e;--text:#e8f0fa;--accent:#5ab4ff;--border:rgba(140,180,255,.22);--input:#282e3a}
body[data-theme="2"]{--back:#f4f7fb;--panel:#ffffff;--text:#212d3a;--accent:#4696e6;--border:rgba(70,100,140,.16);--input:#f2f6fb}
body[data-theme="3"]{--back:#fcf4f7;--panel:#fffafc;--text:#342228;--accent:#e66ea0;--border:rgba(200,110,150,.2);--input:#fdf0f5}
body[data-theme="4"]{--back:#121e1a;--panel:#182822;--text:#e8f8f0;--accent:#3cc896;--border:rgba(120,220,180,.2);--input:#22342c}
body[data-theme="5"]{--back:#fafafc;--panel:#ffffff;--text:#20242a;--accent:#2878dc;--border:rgba(80,100,130,.14);--input:#f5f6f8}
body[data-theme="6"]{--back:#181a1e;--panel:#202228;--text:#e6eaf0;--accent:#78a0ff;--border:rgba(140,160,220,.2);--input:#2a2e36}
body[data-theme="7"]{--back:#161222;--panel:#1e1830;--text:#e1dcff;--accent:#aa78ff;--border:rgba(170,120,255,.24);--input:#282040}
*{box-sizing:border-box}
html,body{height:100%;margin:0}
body{font:13px/1.5 "Microsoft YaHei","Segoe UI",sans-serif;color:var(--text);background:var(--back);overflow:hidden}
.app{height:100%;display:flex;flex-direction:column}
.toolbar{display:flex;align-items:center;gap:8px;padding:8px 12px;background:color-mix(in srgb,var(--panel) 88%,transparent);border-bottom:1px solid var(--border);backdrop-filter:blur(14px);flex-wrap:wrap}
.brand{font-weight:700;letter-spacing:.5px;margin-right:6px}
.brand small{font-weight:400;opacity:.65;margin-left:6px}
button,select,input[type=text],input[type=number]{font:inherit;color:var(--text);background:var(--input);border:1px solid var(--border);border-radius:8px;padding:5px 9px;outline:none}
button{cursor:pointer;transition:background .15s,transform .1s}
button:hover{background:color-mix(in srgb,var(--accent) 18%,var(--input))}
button:active{transform:translateY(1px)}
button.primary{background:var(--accent);color:#fff;border-color:transparent}
button.ghost{background:transparent}
.sep{width:1px;height:22px;background:var(--border);margin:0 4px}
.spacer{flex:1}
.workspace{flex:1;display:grid;grid-template-columns:312px minmax(0,1fr) 292px;gap:10px;padding:10px;min-height:0}
.side{background:color-mix(in srgb,var(--panel) calc(var(--glass)*100%),transparent);border:1px solid var(--border);border-radius:14px;display:flex;flex-direction:column;min-height:0;overflow:hidden;backdrop-filter:blur(18px)}
.tabs{display:flex;flex-wrap:wrap;gap:4px;padding:8px;border-bottom:1px solid var(--border)}
.tab{padding:5px 9px;border-radius:8px;cursor:pointer;font-size:12px;opacity:.75;white-space:nowrap}
.tab.active{background:color-mix(in srgb,var(--accent) 22%,transparent);color:var(--accent);opacity:1;font-weight:600}
.panel{flex:1;overflow:auto;padding:10px 12px 60px}
.panel h3{margin:4px 0 8px;font-size:13px;color:var(--accent);letter-spacing:.4px}
.group{border:1px solid var(--border);border-radius:10px;padding:8px 10px;margin-bottom:10px;background:color-mix(in srgb,var(--input) 60%,transparent)}
.group .gt{font-size:12px;font-weight:600;opacity:.8;margin-bottom:6px}
.row{display:grid;grid-template-columns:88px 1fr 52px;align-items:center;gap:6px;margin:4px 0}
.row label{font-size:12px;opacity:.85;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.row input[type=range]{width:100%;accent-color:var(--accent);height:18px}
.row .val{font-size:11px;text-align:right;opacity:.75;font-variant-numeric:tabular-nums}
.row.wide{grid-template-columns:1fr}
.row.check{display:flex;align-items:center;gap:8px}
.row.check label{flex:1}
.row select{grid-column:2/4}
.row input[type=number]{width:100%}
.center{display:flex;flex-direction:column;min-height:0;gap:8px}
.viewer{flex:1;position:relative;overflow:hidden;border-radius:14px;border:1px solid var(--border);background:repeating-conic-gradient(color-mix(in srgb,var(--panel) 92%,#000) 0 25%,color-mix(in srgb,var(--panel) 86%,#000) 0 50%) 0 0/24px 24px;min-height:0}
.stage{position:absolute;left:0;top:0;width:100%;height:100%;display:flex;align-items:center;justify-content:center;transform-origin:center center}
.stage img{width:100%;height:100%;object-fit:contain;position:absolute;inset:0;margin:auto;image-rendering:auto;user-select:none;pointer-events:none}
#after{clip-path:none}
.split #after{clip-path:inset(0 0 0 50%)}
.filmstrip{height:92px;border:1px solid var(--border);border-radius:12px;background:color-mix(in srgb,var(--panel) 88%,transparent);display:flex;align-items:center;gap:6px;padding:6px 8px;overflow-x:auto}
.filmstrip img{height:74px;border-radius:6px;cursor:pointer;border:2px solid transparent;object-fit:cover;background:#222}
.filmstrip button{height:60px;width:26px;font-size:18px;padding:0;flex:0 0 auto}
.filmstrip img.on{border-color:var(--accent)}
.right{display:flex;flex-direction:column;min-height:0}
.right .panel{padding-bottom:20px}
canvas{width:100%;height:auto;border-radius:8px;background:color-mix(in srgb,var(--input) 70%,transparent)}
.hint{font-size:11px;opacity:.6;margin:4px 0 8px}
.statusbar{display:flex;gap:16px;align-items:center;padding:5px 14px;border-top:1px solid var(--border);background:color-mix(in srgb,var(--panel) 90%,transparent);font-size:12px;opacity:.85}
.statusbar .msg{flex:1;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.dialog{position:fixed;inset:0;background:rgba(0,0,0,.45);display:none;align-items:center;justify-content:center;z-index:50}
.dialog.on{display:flex}
.card{width:min(560px,92vw);max-height:86vh;overflow:auto;background:var(--panel);border:1px solid var(--border);border-radius:16px;padding:18px 20px;box-shadow:0 20px 60px rgba(0,0,0,.35)}
.card h2{margin:0 0 12px;font-size:17px}
.card .row{grid-template-columns:130px 1fr}
.card .actions{display:flex;justify-content:flex-end;gap:8px;margin-top:14px}
.preset{display:flex;align-items:center;gap:8px;padding:6px 8px;border-radius:8px;cursor:pointer}
.preset:hover{background:color-mix(in srgb,var(--accent) 14%,transparent)}
.preset .n{flex:1}
.preset .bi{font-size:10px;opacity:.6;border:1px solid var(--border);border-radius:5px;padding:0 4px}
.list{max-height:240px;overflow:auto;border:1px solid var(--border);border-radius:10px;padding:4px}
.exif{width:100%;border-collapse:collapse;font-size:12px}
.exif td{padding:2px 4px;border-bottom:1px dashed var(--border)}
.exif td:first-child{opacity:.65;width:88px}
.logbox{font:11px/1.5 Consolas,monospace;max-height:200px;overflow:auto;white-space:pre-wrap;background:var(--input);border-radius:8px;padding:8px}
.channels{display:flex;gap:4px;margin:6px 0}
.channels button{padding:2px 8px;border-radius:6px;font-size:11px}
.channels button.on{background:var(--accent);color:#fff}
.badge{font-size:10px;padding:1px 6px;border-radius:99px;background:color-mix(in srgb,var(--accent) 20%,transparent);color:var(--accent)}
.menubar{display:flex;gap:2px;padding:2px 10px;background:color-mix(in srgb,var(--panel) 94%,transparent);border-bottom:1px solid var(--border);font-size:12px;position:relative;z-index:10}
.menu{position:relative;padding:3px 10px;border-radius:6px;cursor:default}
.menu:hover{background:color-mix(in srgb,var(--accent) 16%,transparent)}
.dropdown{display:none;position:absolute;left:0;top:100%;min-width:170px;background:var(--panel);border:1px solid var(--border);border-radius:9px;padding:5px;z-index:30;box-shadow:0 12px 30px rgba(0,0,0,.28)}
.menu:hover .dropdown{display:block}
.mi{padding:5px 9px;border-radius:6px;cursor:pointer;white-space:nowrap}
.mi:hover{background:color-mix(in srgb,var(--accent) 18%,transparent)}
</style>
</head>
<body data-theme="1">
<div class="app">
 <div class="toolbar">
  <div class="brand">光影工坊<small>XuVision Studio · 仓颉版</small></div>
  <button id="btnOpen">打开</button>
  <button id="btnSave">保存</button>
  <button id="btnExport" class="primary">导出</button>
  <button id="btnBatch">批处理</button>
  <span class="sep"></span>
  <button id="btnUndo" title="Ctrl+Z">撤销</button>
  <button id="btnRedo" title="Ctrl+Y">重做</button>
  <span class="sep"></span>
  <button id="btnCompare" title="反斜杠">对比</button>
  <button id="btnFit" title="Ctrl+0">适应</button>
  <button id="btn100" title="Ctrl+1">100%</button>
  <span class="sep"></span>
  <label style="font-size:12px;opacity:.8">主题</label>
  <select id="themeSel"></select>
  <span class="spacer"></span>
  <button id="btnReset" class="ghost">重置全部</button>
  <button id="btnSettings" class="ghost">设置</button>
  <button id="btnAbout" class="ghost">关于</button>
 </div>
 <div class="menubar">
  <div class="menu">文件<div class="dropdown">
   <div class="mi" data-act="open">打开…</div>
   <div class="mi" data-act="save">保存 / 导出…</div>
   <div class="mi" data-act="export">导出…</div>
   <div class="mi" data-act="batch">批处理…</div>
   <div class="mi" data-act="log">查看日志</div>
  </div></div>
  <div class="menu">编辑<div class="dropdown">
   <div class="mi" data-act="undo">撤销</div>
   <div class="mi" data-act="redo">重做</div>
   <div class="mi" data-act="copy">复制设置</div>
   <div class="mi" data-act="paste">粘贴设置</div>
   <div class="mi" data-act="reset">重置全部</div>
  </div></div>
  <div class="menu">视图<div class="dropdown">
   <div class="mi" data-act="compare">前后对比</div>
   <div class="mi" data-act="fit">适应窗口</div>
   <div class="mi" data-act="100">100%</div>
   <div class="mi" data-act="theme0">透明浅玻璃</div>
   <div class="mi" data-act="theme6">极简深空</div>
  </div></div>
  <div class="menu">工具<div class="dropdown">
   <div class="mi" data-act="settings">首选项…</div>
   <div class="mi" data-act="face">人脸定位</div>
   <div class="mi" data-act="picker">白平衡吸管</div>
  </div></div>
  <div class="menu">帮助<div class="dropdown">
   <div class="mi" data-act="about">关于光影工坊</div>
  </div></div>
 </div>
 <div class="workspace">
  <div class="side">
   <div class="tabs" id="tabs"></div>
   <div class="panel" id="panel"></div>
  </div>
  <div class="center">
   <div class="viewer" id="viewer">
    <div class="stage" id="stage">
     <img id="before" alt="原图">
     <img id="after" alt="预览">
    </div>
   </div>
   <div class="filmstrip" id="filmstrip"></div>
  </div>
  <div class="side right">
   <div class="panel">
    <h3>直方图</h3>
    <canvas id="hist" width="260" height="120"></canvas>
    <div class="hint">RGB 与亮度实时分布，拖动滑块即时更新。</div>
    <h3>RGB 曲线</h3>
    <div class="channels" id="channels"></div>
    <canvas id="curve" width="260" height="210"></canvas>
    <div class="hint">左键拖动控制点，空白处左键新增，右键删除；端点不可删除。</div>
    <h3>信息</h3>
    <table class="exif" id="exif"></table>
    <div class="hint" id="faceInfo"></div>
   </div>
  </div>
 </div>
 <div class="statusbar">
  <span id="stSize">未打开图片</span>
  <span id="stZoom">100%</span>
  <span id="stTime">0 ms</span>
  <span id="stThreads">线程 自动</span>
  <span class="msg" id="stMsg">就绪</span>
 </div>
</div>
<div class="dialog" id="dlgExport"><div class="card">
 <h2>导出</h2>
 <div class="row"><label>格式</label><select id="exFormat"><option value="jpg">JPG</option><option value="png">PNG</option><option value="bmp">BMP</option><option value="tif">TIFF 8 位</option><option value="ico">ICO</option></select></div>
 <div class="row"><label>质量</label><input type="number" id="exQuality" min="1" max="100" value="95"></div>
 <div class="row check"><label>16 位 TIFF</label><input type="checkbox" id="ex16"></div>
 <div class="row check"><label>保留 EXIF 元数据</label><input type="checkbox" id="exKeep" checked></div>
 <div class="row"><label>输出路径</label><input type="text" id="exPath" placeholder="留空自动按模板命名"></div>
 <div class="row"><label>文件名模板</label><input type="text" id="exPattern" value="%name%_%film%"></div>
 <div class="row"><label>33³ LUT 路径</label><input type="text" id="exLut" placeholder="可选，.cube"></div>
 <div class="actions"><button class="ghost" data-close="dlgExport">取消</button><button class="primary" id="exGo">开始导出</button></div>
</div></div>
<div class="dialog" id="dlgBatch"><div class="card">
 <h2>批处理</h2>
 <div class="row"><label>范围</label><select id="baScope"><option value="all">当前目录全部图片</option><option value="current">仅当前图片</option></select></div>
 <div class="row"><label>文件夹路径</label><input type="text" id="baDir" placeholder="留空使用当前目录"></div>
 <div class="row"><label>套用预设</label><select id="baPreset"><option value="">使用当前参数</option></select></div>
 <div class="row"><label>输出目录</label><input type="text" id="baOut" placeholder="留空输出到源目录"></div>
 <div class="row"><label>格式</label><select id="baFormat"><option value="jpg">JPG</option><option value="png">PNG</option><option value="bmp">BMP</option><option value="tif">TIFF</option></select></div>
 <div class="row"><label>质量</label><input type="number" id="baQuality" min="1" max="100" value="95"></div>
 <div class="row check"><label>16 位 TIFF</label><input type="checkbox" id="ba16"></div>
 <div class="logbox" id="baLog">等待开始。</div>
 <div class="actions"><button class="ghost" data-close="dlgBatch">关闭</button><button class="primary" id="baGo">开始批处理</button></div>
</div></div>
<div class="dialog" id="dlgSettings"><div class="card">
 <h2>首选项</h2>
 <div class="row"><label>主题</label><select id="seTheme"></select></div>
 <div class="row"><label>玻璃透明度</label><input type="number" id="seGlass" min="0" max="100"></div>
 <div class="row"><label>预览长边</label><input type="number" id="sePreview" min="320" max="4096"></div>
 <div class="row"><label>线程数（0 自动）</label><input type="number" id="seThreads" min="0" max="64"></div>
 <div class="row"><label>撤销层数</label><input type="number" id="seUndo" min="5" max="200"></div>
 <div class="row"><label>默认导出目录</label><input type="text" id="seDir"></div>
 <div class="row"><label>默认格式</label><select id="seFormat"><option value="jpg">JPG</option><option value="png">PNG</option><option value="bmp">BMP</option><option value="tif">TIFF</option></select></div>
 <div class="row"><label>默认质量</label><input type="number" id="seQuality" min="1" max="100"></div>
 <div class="actions"><button class="ghost" data-close="dlgSettings">取消</button><button class="primary" id="seGo">保存</button></div>
</div></div>
<div class="dialog" id="dlgAbout"><div class="card">
 <h2>关于光影工坊</h2>
 <p>光影工坊 XuVision Studio 仓颉版：参数化、非破坏性图像处理器。原图永不修改，撤销、预设、批量、JSON 全部只操作参数表。</p>
 <p>技术栈：仓颉 1.2.1 + 标准库 std.net / std.fs / std.posix；Win32 GDI+ 通过 foreign func 负责编解码与文字水印；全部像素算法（胶片特性曲线、模糊、锐化、降噪、去雾、HSL、分离色调、色彩空间等）均为仓颉手写。</p>
 <p>作者：徐某。许可：GPL-3.0-or-later。</p>
 <p><span class="badge">--self-test</span> <span class="badge">--lut-test</span> <span class="badge">33³ .cube</span> <span class="badge">10 页签</span> <span class="badge">8 主题</span></p>
 <div class="actions"><button class="primary" data-close="dlgAbout">知道了</button></div>
</div></div>
<input type="file" id="filePicker" accept="image/*" multiple style="display:none">
<input type="file" id="folderPicker" webkitdirectory multiple style="display:none">
<script>
var S = {};            // 服务器状态
var P = {};            // 当前参数
var HIST = null;       // 直方图
var CTRL = {};         // 控件引用
var TAB = 'import';
var undoStack = [];
var redoStack = [];
var lastPush = 0;
var lastState = '{}';
var renderTimer = null;
var rendering = false;
var compare = false;
var zoom = 1;
var panX = 0, panY = 0;
var curveCh = 'rgb';
var curveDrag = -1;

function $(id){ return document.getElementById(id); }
function el(tag, cls){ var e = document.createElement(tag); if (cls) { e.className = cls; } return e; }
function fmt(v, dec){ var n = Number(v); if (!isFinite(n)) { n = 0; } return n.toFixed(dec); }
function clamp(v,a,b){ return v<a?a:(v>b?b:v); }
var NL = String.fromCharCode(10);

function api(path, body){
 return fetch(path, {method:'POST', headers:{'Content-Type':'application/json'}, body: JSON.stringify(body||{})}).then(function(r){ return r.json(); });
}
function apiGet(path){ return fetch(path).then(function(r){ return r.json(); }); }

function setMsg(t){ $('stMsg').textContent = t; }

function snapshot(){
 var now = Date.now();
 if (now - lastPush > 450) {
  undoStack.push(lastState);
  if (undoStack.length > (S.settings.undoLevels||60)) { undoStack.shift(); }
 }
 lastPush = now;
 lastState = JSON.stringify(P);
 redoStack = [];
}

function undo(){
 if (undoStack.length === 0) { setMsg('没有可撤销的步骤'); return; }
 redoStack.push(JSON.stringify(P));
 P = JSON.parse(undoStack.pop());
 refreshUI(); scheduleRender(); setMsg('已撤销');
}
function redo(){
 if (redoStack.length === 0) { setMsg('没有可重做的步骤'); return; }
 undoStack.push(JSON.stringify(P));
 P = JSON.parse(redoStack.pop());
 refreshUI(); scheduleRender(); setMsg('已重做');
}

function scheduleRender(){
 if (renderTimer) { clearTimeout(renderTimer); }
 renderTimer = setTimeout(doRender, 60);
}
function doRender(){
 if (rendering) { scheduleRender(); return; }
 rendering = true;
 $('stMsg').textContent = '渲染中…';
 api('/api/render', P).then(function(d){
  rendering = false;
  if (!d.ok) { setMsg('渲染失败'); return; }
  HIST = d.hist;
  drawHist();
  $('stTime').textContent = fmt(d.elapsed,0) + ' ms';
  $('after').src = '/preview.png?t=' + Date.now();
  $('stMsg').textContent = d.message || '就绪';
  $('faceInfo').textContent = d.face && !d.face.empty ? ('人脸：' + d.face.x + ',' + d.face.y + ' ' + d.face.w + '×' + d.face.h) : '';
 }).catch(function(e){ rendering = false; setMsg('渲染异常：' + e); });
}

function beginChange(){ snapshot(); }

function drawHist(){
 if (!HIST) { return; }
 var c = $('hist'); var g = c.getContext('2d'); var W = c.width, H = c.height;
 g.clearRect(0,0,W,H);
 var max = 1;
 for (var i=0;i<256;i++){ if (HIST.r[i]>max) max=HIST.r[i]; if (HIST.g[i]>max) max=HIST.g[i]; if (HIST.b[i]>max) max=HIST.b[i]; if (HIST.l && HIST.l[i]>max) max=HIST.l[i]; }
 g.globalCompositeOperation='lighter';
 var cols = [[255,80,80],[80,220,120],[90,140,255]];
 var keys = ['r','g','b'];
 for (var k=0;k<3;k++){
  g.fillStyle = 'rgba(' + cols[k][0] + ',' + cols[k][1] + ',' + cols[k][2] + ',0.55)';
  g.beginPath(); g.moveTo(0,H);
  for (var x=0;x<256;x++){
   var v = HIST[keys[k]][x] / max;
   g.lineTo(x/255*W, H - v*(H-6));
  }
  g.lineTo(W,H); g.closePath(); g.fill();
 }
 g.globalCompositeOperation='source-over';
 if (HIST.l){
  g.strokeStyle='rgba(240,240,255,.8)'; g.lineWidth=1; g.beginPath();
  for (var x2=0;x2<256;x2++){ var v2 = HIST.l[x2] / max; var yy = H - v2*(H-6); if (x2===0){ g.moveTo(0,yy); } else { g.lineTo(x2/255*W, yy); } }
  g.stroke();
 }
}

function drawCurve(){
 var c = $('curve'); var g = c.getContext('2d'); var W = c.width, H = c.height;
 g.clearRect(0,0,W,H);
 g.strokeStyle='rgba(128,148,180,.35)'; g.lineWidth=1;
 for (var i=1;i<4;i++){ g.beginPath(); g.moveTo(i*W/4,0); g.lineTo(i*W/4,H); g.stroke(); g.beginPath(); g.moveTo(0,i*H/4); g.lineTo(W,i*H/4); g.stroke(); }
 g.beginPath(); g.moveTo(0,H); g.lineTo(W,0); g.strokeStyle='rgba(128,148,180,.25)'; g.stroke();
 var arr = P.curve[curveCh];
 if (!arr || arr.length < 2) { return; }
 g.strokeStyle = curveCh==='red' ? '#ff6b6b' : curveCh==='green' ? '#5edc8c' : curveCh==='blue' ? '#6fa8ff' : getComputedStyle(document.body).getPropertyValue('--accent');
 g.lineWidth = 2; g.beginPath(); g.moveTo(arr[0].x*W, H-arr[0].y*H);
 for (var j=1;j<arr.length;j++){ g.lineTo(arr[j].x*W, H-arr[j].y*H); }
 g.stroke();
 g.fillStyle = g.strokeStyle;
 for (var j2=0;j2<arr.length;j2++){ g.beginPath(); g.arc(arr[j2].x*W, H-arr[j2].y*H, 4, 0, Math.PI*2); g.fill(); }
}

function curvePoint(e){
 var rect = $('curve').getBoundingClientRect();
 var x = (e.clientX - rect.left) / rect.width;
 var y = 1 - (e.clientY - rect.top) / rect.height;
 return {x: clamp(x,0,1), y: clamp(y,0,1)};
}
function initCurve(){
 var cv = $('curve');
 cv.addEventListener('mousedown', function(e){
  var p = curvePoint(e); var arr = P.curve[curveCh];
  if (e.button === 2) { // 右键删除
   for (var i=1;i<arr.length-1;i++){ if (Math.abs(arr[i].x-p.x)<0.035 && Math.abs(arr[i].y-p.y)<0.035){ arr.splice(i,1); beginChange(); drawCurve(); scheduleRender(); return; } }
   return;
  }
  for (var j=0;j<arr.length;j++){ if (Math.abs(arr[j].x-p.x)<0.035 && Math.abs(arr[j].y-p.y)<0.035){ curveDrag=j; return; } }
  arr.push({x:p.x,y:p.y}); arr.sort(function(a,b){return a.x-b.x;});
  curveDrag = arr.findIndex(function(o){return Math.abs(o.x-p.x)<1e-6;});
  beginChange(); drawCurve(); scheduleRender();
 });
 cv.addEventListener('mousemove', function(e){
  if (curveDrag < 0) { return; }
  var p = curvePoint(e); var arr = P.curve[curveCh];
  if (curveDrag === 0) { p.x = 0; }
  if (curveDrag === arr.length-1) { p.x = 1; }
  arr[curveDrag].x = p.x; arr[curveDrag].y = p.y;
  drawCurve(); scheduleRender();
 });
 window.addEventListener('mouseup', function(){ if (curveDrag >= 0){ curveDrag = -1; P.curve[curveCh].sort(function(a,b){return a.x-b.x;}); } });
 cv.addEventListener('contextmenu', function(e){ e.preventDefault(); });
 var chans = [['rgb','RGB'],['red','红'],['green','绿'],['blue','蓝']];
 for (var k=0;k<chans.length;k++){
  (function(key,name){
   var b = el('button'); b.textContent = name; if (key===curveCh){ b.className='on'; }
   b.onclick = function(){ curveCh = key; var all = $('channels').querySelectorAll('button'); for (var q=0;q<all.length;q++){ all[q].className=''; } b.className='on'; drawCurve(); };
   $('channels').appendChild(b);
  })(chans[k][0], chans[k][1]);
 }
}

function mkSlider(parent, key, label, min, max, step, dec){
 var row = el('div','row'); var lab = el('label'); lab.textContent = label;
 var val = el('span','val'); val.textContent = fmt(P[key], dec);
 var rng = document.createElement('input'); rng.type='range'; rng.min=min; rng.max=max; rng.step=step; rng.value=P[key];
 rng.dataset.key = key;
 rng.oninput = function(){ P[key] = parseFloat(rng.value); val.textContent = fmt(P[key], dec); beginChange(); scheduleRender(); };
 row.appendChild(lab); row.appendChild(rng); row.appendChild(val); parent.appendChild(row);
 CTRL[key] = {kind:'range', el:rng, val:val, dec:dec};
}
function mkCheck(parent, key, label){
 var row = el('div','row check'); var lab = el('label'); lab.textContent = label;
 var cb = document.createElement('input'); cb.type='checkbox'; cb.checked = !!P[key]; cb.dataset.key=key;
 cb.onchange = function(){ P[key] = cb.checked; beginChange(); scheduleRender(); };
 row.appendChild(lab); row.appendChild(cb); parent.appendChild(row);
 CTRL[key] = {kind:'check', el:cb};
}
function mkSelect(parent, key, label, options){
 var row = el('div','row'); var lab = el('label'); lab.textContent = label;
 var sel = document.createElement('select'); sel.dataset.key=key;
 for (var i=0;i<options.length;i++){ var o = document.createElement('option'); o.value = options[i][0]; o.textContent = options[i][1]; sel.appendChild(o); }
 sel.value = P[key];
 sel.onchange = function(){ P[key] = isNaN(parseFloat(sel.value)) ? sel.value : parseFloat(sel.value); beginChange(); scheduleRender(); };
 row.appendChild(lab); row.appendChild(sel); parent.appendChild(row);
 CTRL[key] = {kind:'select', el:sel};
}
function mkColor(parent, key, label){
 var row = el('div','row'); var lab = el('label'); lab.textContent = label;
 var inp = document.createElement('input'); inp.type='color'; inp.dataset.key=key;
 var v = P[key] >>> 0; inp.value = '#' + ('000000' + (v & 0xFFFFFF).toString(16)).slice(-6);
 inp.oninput = function(){ P[key] = 0xFF000000 | parseInt(inp.value.slice(1),16); beginChange(); scheduleRender(); };
 row.appendChild(lab); row.appendChild(inp); parent.appendChild(row);
 CTRL[key] = {kind:'color', el:inp};
}
function mkNumber(parent, key, label, min, max){
 var row = el('div','row'); var lab = el('label'); lab.textContent = label;
 var inp = document.createElement('input'); inp.type='number'; inp.min=min; inp.max=max; inp.value=P[key]; inp.dataset.key=key;
 inp.oninput = function(){ P[key] = parseInt(inp.value||'0'); beginChange(); scheduleRender(); };
 row.appendChild(lab); row.appendChild(inp); parent.appendChild(row);
 CTRL[key] = {kind:'number', el:inp};
}
function group(parent, title){
 var g = el('div','group'); if (title){ var t = el('div','gt'); t.textContent=title; g.appendChild(t); } parent.appendChild(g); return g;
}
function header(parent, text){ var h = el('h3'); h.textContent = text; parent.appendChild(h); return h; }

var TABS = [['import','导入'],['quick','快速'],['film','胶片'],['tone','明暗'],['color','颜色'],['detail','细节'],['effects','特效'],['geometry','几何'],['cv','视觉'],['presets','预设']];

function buildTabs(){
 var box = $('tabs'); box.innerHTML='';
 for (var i=0;i<TABS.length;i++){
  (function(key,name){
   var t = el('div','tab'); t.textContent = name; if (key===TAB){ t.className='tab active'; }
   t.onclick = function(){ TAB = key; buildTabs(); buildPanel(); };
   box.appendChild(t);
  })(TABS[i][0], TABS[i][1]);
 }
}

function buildPanel(){
 var p = $('panel'); p.innerHTML=''; CTRL = {};
 if (TAB === 'import') { buildImport(p); }
 else if (TAB === 'quick') { buildQuick(p); }
 else if (TAB === 'film') { buildFilm(p); }
 else if (TAB === 'tone') { buildTone(p); }
 else if (TAB === 'color') { buildColor(p); }
 else if (TAB === 'detail') { buildDetail(p); }
 else if (TAB === 'effects') { buildEffects(p); }
 else if (TAB === 'geometry') { buildGeometry(p); }
 else if (TAB === 'cv') { buildCV(p); }
 else if (TAB === 'presets') { buildPresets(p); }
}

function buildImport(p){
 header(p,'导入与文件');
 var g = group(p,'打开');
 var row = el('div','row wide'); var inp = document.createElement('input'); inp.type='text'; inp.id='pathInput'; inp.placeholder='输入图片或文件夹路径'; inp.value = S.info && S.info.path ? S.info.path : '';
 row.appendChild(inp); g.appendChild(row);
 var row2 = el('div','row wide');
 var b1 = el('button'); b1.textContent='打开该路径'; b1.className='primary';
 b1.onclick = function(){ var path = inp.value; if (!path) { return; } api('/api/open',{path:path}).then(afterOpen); };
 var b2 = el('button'); b2.textContent='选择文件…'; b2.onclick=function(){ $('filePicker').click(); };
 var b3 = el('button'); b3.textContent='选择文件夹…'; b3.onclick=function(){ $('folderPicker').click(); };
 var b4 = el('button'); b4.textContent='粘贴剪贴板'; b4.onclick=pasteClipboard;
 row2.appendChild(b1); row2.appendChild(b2); row2.appendChild(b3); row2.appendChild(b4); g.appendChild(row2);
 var g2 = group(p,'最近文件');
 var rec = (S.recent||[]);
 if (rec.length === 0) { var d = el('div','hint'); d.textContent='暂无记录'; g2.appendChild(d); }
 for (var i=0;i<rec.length;i++){
  (function(path){ var d = el('div','preset'); var n = el('span','n'); n.textContent = path; d.appendChild(n);
   d.onclick = function(){ api('/api/open',{path:path}).then(afterOpen); }; g2.appendChild(d); })(rec[i]);
 }
 var g3 = group(p,'EXIF');
 var ex = (S.info && S.info.exif) ? S.info.exif : {};
 var rows = [['厂商',ex.make],['机型',ex.model],['拍摄时间',ex.date],['快门',ex.exposure],['光圈',ex.fnumber],['ISO',ex.iso],['焦距',ex.focal]];
 for (var k=0;k<rows.length;k++){ var r = el('div','row wide'); var t = el('div'); t.textContent = rows[k][0] + '：' + (rows[k][1]||'—'); r.appendChild(t); g3.appendChild(r); }
 var g4 = group(p,'水印');
 mkCheck(g4,'wmEnabled','启用水印');
 var wr = el('div','row wide'); var wi = document.createElement('input'); wi.type='text'; wi.placeholder='水印文字'; wi.value = P.wmText||''; wi.oninput=function(){ P.wmText=wi.value; beginChange(); scheduleRender(); }; wr.appendChild(wi); g4.appendChild(wr);
 var wf = el('div','row wide'); var wfi = document.createElement('input'); wfi.type='text'; wfi.placeholder='字体族（如 Microsoft YaHei）'; wfi.value = P.wmFontFamily||'Microsoft YaHei'; wfi.oninput=function(){ P.wmFontFamily=wfi.value; beginChange(); scheduleRender(); }; wf.appendChild(wfi); g4.appendChild(wf);
 mkSlider(g4,'wmSize','字号（短边%）',0.5,40,0.5,1);
 mkSlider(g4,'wmOpacity','不透明度',0,100,1,0);
 mkSlider(g4,'wmPosition','九宫格位置',0,8,1,0);
 mkSlider(g4,'wmRotation','旋转',-180,180,1,0);
 mkSlider(g4,'wmMargin','边距%',0,20,0.5,1);
 mkCheck(g4,'wmTile','平铺');
 var wr2 = el('div','row wide'); var wp = document.createElement('input'); wp.type='text'; wp.placeholder='图片水印路径'; wp.value=P.wmImagePath||''; wp.oninput=function(){ P.wmImagePath=wp.value; beginChange(); scheduleRender(); }; wr2.appendChild(wp); g4.appendChild(wr2);
 mkSlider(g4,'wmImageScale','图片宽度%',1,100,1,0);
 mkColor(g4,'wmColor','颜色');
 var g5 = group(p,'导出默认');
 mkSelect(g5,'exportFormat','格式',[['jpg','JPG'],['png','PNG'],['bmp','BMP'],['tif','TIFF']]);
 mkNumber(g5,'exportQuality','质量',1,100);
 var g6 = group(p,'日志');
 var lb = el('button'); lb.textContent='查看日志'; lb.onclick=function(){ fetch('/api/log').then(function(r){return r.text();}).then(function(t){ alert(t.length>6000?t.slice(-6000):t); }); }; g6.appendChild(lb);
}

function buildQuick(p){
 header(p,'快速影调');
 var g = group(p,'影调');
 mkSlider(g,'exposure','曝光 EV',-5,5,0.01,2);
 mkSlider(g,'contrast','对比',-100,100,1,0);
 mkSlider(g,'highlights','高光',-100,100,1,0);
 mkSlider(g,'shadows','阴影',-100,100,1,0);
 mkSlider(g,'whites','白色色阶',-100,100,1,0);
 mkSlider(g,'blacks','黑色色阶',-100,100,1,0);
 mkSlider(g,'brightness','亮度',-100,100,1,0);
 mkSlider(g,'gamma','伽马',0.1,3,0.01,2);
 var g2 = group(p,'颜色与细节');
 mkSlider(g2,'saturation','饱和度',-100,100,1,0);
 mkSlider(g2,'vibrance','自然饱和度',-100,100,1,0);
 mkSlider(g2,'clarity','清晰度',-100,100,1,0);
 mkSlider(g2,'sharpenAmount','锐化',0,200,1,0);
 mkSlider(g2,'denoiseLuma','亮度降噪',0,100,1,0);
}

function buildFilm(p){
 header(p,'胶片与相纸');
 var g = group(p,'胶片');
 var filmOpts = [['none','无（数字直出）']];
 for (var i=0;i<(S.films||[]).length;i++){ if (S.films[i].id !== 'none'){ filmOpts.push([S.films[i].id, S.films[i].name]); } }
 mkSelect(g,'filmStock','胶片',filmOpts);
 mkSlider(g,'filmStrength','强度',0,1,0.01,2);
 mkSlider(g,'filmExposure','胶片曝光',-3,3,0.01,2);
 mkCheck(g,'autoExposure','自动测光');
 var g2 = group(p,'相纸');
 var paperOpts = [['none','无（直接扫描）']];
 for (var j=0;j<(S.papers||[]).length;j++){ if (S.papers[j].id !== 'none'){ paperOpts.push([S.papers[j].id, S.papers[j].name]); } }
 mkSelect(g2,'printStock','相纸',paperOpts);
 mkSlider(g2,'printExposure','放大曝光',-3,3,0.01,2);
 mkSlider(g2,'printY','黄滤镜',-100,100,1,0);
 mkSlider(g2,'printM','洋红滤镜',-100,100,1,0);
 mkSlider(g2,'preflash','预闪',0,100,1,0);
 mkCheck(g2,'edrEnabled','扩展动态范围 EDR');
 var g3 = group(p,'颗粒');
 mkCheck(g3,'grainEnabled','启用颗粒');
 mkSlider(g3,'grainAmount','强度',0,100,1,0);
 mkSlider(g3,'grainSize','大小',0.5,8,0.1,1);
 mkSlider(g3,'grainRoughness','粗糙度',0,100,1,0);
 mkSlider(g3,'grainColor','彩色比例',0,100,1,0);
 var g4 = group(p,'光晕与眩光');
 mkCheck(g4,'halationEnabled','光晕 Halation');
 mkSlider(g4,'halationAmount','光晕强度',0,100,1,0);
 mkSlider(g4,'halationScale','光晕尺度',0.2,4,0.1,1);
 mkSlider(g4,'halationProtect','高光保护',0,10,0.5,1);
 mkCheck(g4,'glareEnabled','眩光 Glare');
 mkSlider(g4,'glareAmount','眩光强度',0,100,1,0);
 mkSlider(g4,'glareThreshold','眩光阈值',0,100,1,0);
 var g5 = group(p,'柔光镜与空间');
 mkCheck(g5,'diffusionEnabled','柔光镜');
 mkSelect(g5,'diffusionType','类型',[[0,'黑柔'],[1,'白柔'],[2,'珠光']]);
 mkSlider(g5,'diffusionStrength','强度',0,100,1,0);
 mkCheck(g5,'contrastMaskEnabled','对比遮罩');
 mkSlider(g5,'contrastMaskHighlights','遮罩高光',-100,100,1,0);
 mkSlider(g5,'contrastMaskShadows','遮罩阴影',-100,100,1,0);
 mkCheck(g5,'sceneLatitudeEnabled','场景宽容度');
 mkSlider(g5,'sceneHighRoom','高光余量',0,100,1,0);
 mkSlider(g5,'sceneShadowRoom','阴影余量',0,100,1,0);
 mkSlider(g5,'sceneRolloff','滚降',0,10,0.1,1);
 mkSlider(g5,'lensBlur','镜头柔化',0,100,1,0);
 var g6 = group(p,'暗角');
 mkCheck(g6,'vignetteEnabled','启用暗角');
 mkSlider(g6,'vignetteAmount','强度',-100,100,1,0);
 mkSlider(g6,'vignetteMidpoint','中点',0,100,1,0);
 mkSlider(g6,'vignetteFeather','羽化',0,100,1,0);
}

function buildTone(p){
 header(p,'明暗与曲线');
 var g = group(p,'影调');
 mkSlider(g,'exposure','曝光 EV',-5,5,0.01,2);
 mkSlider(g,'contrast','对比',-100,100,1,0);
 mkSlider(g,'highlights','高光',-100,100,1,0);
 mkSlider(g,'shadows','阴影',-100,100,1,0);
 mkSlider(g,'whites','白色色阶',-100,100,1,0);
 mkSlider(g,'blacks','黑色色阶',-100,100,1,0);
 mkSlider(g,'brightness','亮度',-100,100,1,0);
 mkSlider(g,'gamma','伽马',0.1,3,0.01,2);
 mkSlider(g,'blackPoint','输入黑场',0,0.5,0.005,3);
 mkSlider(g,'whitePoint','输入白场',0.5,1,0.005,3);
 var g2 = group(p,'曲线');
 var crow = el('div','row check'); var clab = el('label'); clab.textContent='启用曲线';
 var ccb = document.createElement('input'); ccb.type='checkbox'; ccb.checked = !!(P.curve&&P.curve.enabled);
 ccb.onchange = function(){ if (!P.curve){ P.curve={enabled:true,rgb:[],red:[],green:[],blue:[]}; } P.curve.enabled = ccb.checked; beginChange(); scheduleRender(); };
 crow.appendChild(clab); crow.appendChild(ccb); g2.appendChild(crow);
 var note = el('div','hint'); note.textContent='曲线编辑器在右侧，可切换 RGB/红/绿/蓝。'; g2.appendChild(note);
 var rb = el('button'); rb.textContent='曲线复位'; rb.onclick=function(){ P.curve.rgb=[{x:0,y:0},{x:1,y:1}]; P.curve.red=[{x:0,y:0},{x:1,y:1}]; P.curve.green=[{x:0,y:0},{x:1,y:1}]; P.curve.blue=[{x:0,y:0},{x:1,y:1}]; beginChange(); drawCurve(); scheduleRender(); }; g2.appendChild(rb);
}

function buildColor(p){
 header(p,'颜色');
 var g = group(p,'白平衡');
 mkCheck(g,'wbEnabled','启用白平衡');
 mkSlider(g,'temperature','色温 K',2000,12000,10,0);
 mkSlider(g,'tint','色调',-100,100,1,0);
 mkSlider(g,'wbShiftR','红微调',-100,100,1,0);
 mkSlider(g,'wbShiftG','绿微调',-100,100,1,0);
 mkSlider(g,'wbShiftB','蓝微调',-100,100,1,0);
 var gw = el('button'); gw.textContent='灰世界自动白平衡'; gw.onclick=function(){ api('/api/grayworld',{}).then(function(d){ if (d.ok){ P=d.params; HIST=d.hist; buildPanel(); refreshUI(); drawHist(); $('after').src='/preview.png?t='+Date.now(); setMsg('灰世界白平衡已应用'); } }); }; g.appendChild(gw);
 var g2 = group(p,'饱和度与色相');
 mkSlider(g2,'saturation','饱和度',-100,100,1,0);
 mkSlider(g2,'vibrance','自然饱和度',-100,100,1,0);
 mkSlider(g2,'hueShift','色相偏移',-180,180,1,0);
 var g3 = group(p,'HSL 八色区');
 var bands = ['红','橙','黄','绿','青','蓝','紫','洋红'];
 for (var i=0;i<8;i++){
  var t = el('div','gt'); t.textContent = bands[i]; g3.appendChild(t);
  mkSlider(g3,'hsl'+i+'h','　色相',-100,100,1,0);
  mkSlider(g3,'hsl'+i+'s','　饱和',-100,100,1,0);
  mkSlider(g3,'hsl'+i+'l','　明度',-100,100,1,0);
 }
 var g4 = group(p,'色彩平衡');
 mkSlider(g4,'cbS0','阴影 R',-100,100,1,0); mkSlider(g4,'cbS1','阴影 G',-100,100,1,0); mkSlider(g4,'cbS2','阴影 B',-100,100,1,0);
 mkSlider(g4,'cbM0','中间 R',-100,100,1,0); mkSlider(g4,'cbM1','中间 G',-100,100,1,0); mkSlider(g4,'cbM2','中间 B',-100,100,1,0);
 mkSlider(g4,'cbH0','高光 R',-100,100,1,0); mkSlider(g4,'cbH1','高光 G',-100,100,1,0); mkSlider(g4,'cbH2','高光 B',-100,100,1,0);
 var g5 = group(p,'分离色调');
 mkCheck(g5,'splitToneEnabled','启用分离色调');
 mkSlider(g5,'splitShadowHue','阴影色相',0,360,1,0);
 mkSlider(g5,'splitShadowSat','阴影饱和',0,100,1,0);
 mkSlider(g5,'splitHighlightHue','高光色相',0,360,1,0);
 mkSlider(g5,'splitHighlightSat','高光饱和',0,100,1,0);
 mkSlider(g5,'splitBalance','平衡',-100,100,1,0);
 bindHslControls();
}

function bindHslControls(){
 for (var i=0;i<8;i++){
  bindHslOne('hsl'+i+'h', i, 0); bindHslOne('hsl'+i+'s', i, 1); bindHslOne('hsl'+i+'l', i, 2);
 }
 for (var k=0;k<3;k++){
  bindTriple('cbS'+k, 'colorBalanceShadow', k); bindTriple('cbM'+k, 'colorBalanceMid', k); bindTriple('cbH'+k, 'colorBalanceHigh', k);
 }
}
function bindHslOne(ctrlKey, band, comp){
 var c = CTRL[ctrlKey]; if (!c) { return; }
 var val = (P.hsl && P.hsl[band]) ? P.hsl[band][comp] : 0;
 c.el.value = val; if (c.val) { c.val.textContent = fmt(val,0); }
 c.el.oninput = function(){
  if (!P.hsl) { P.hsl = []; }
  if (!P.hsl[band]) { P.hsl[band] = [0,0,0]; }
  P.hsl[band][comp] = parseFloat(c.el.value);
  if (c.val) { c.val.textContent = fmt(P.hsl[band][comp],0); }
  beginChange(); scheduleRender();
 };
}
function bindTriple(ctrlKey, field, comp){
 var c = CTRL[ctrlKey]; if (!c) { return; }
 var val = (P[field] && P[field][comp] !== undefined) ? P[field][comp] : 0;
 c.el.value = val; if (c.val) { c.val.textContent = fmt(val,0); }
 c.el.oninput = function(){
  if (!P[field]) { P[field] = [0,0,0]; }
  P[field][comp] = parseFloat(c.el.value);
  if (c.val) { c.val.textContent = fmt(P[field][comp],0); }
  beginChange(); scheduleRender();
 };
}

function buildDetail(p){
 header(p,'细节');
 var g = group(p,'清晰度与去雾');
 mkSlider(g,'clarity','清晰度',-100,100,1,0);
 mkSlider(g,'dehaze','去雾',-100,100,1,0);
 mkSlider(g,'texture','纹理',-100,100,1,0);
 var g2 = group(p,'锐化');
 mkSlider(g2,'sharpenAmount','强度',0,200,1,0);
 mkSlider(g2,'sharpenRadius','半径',0.3,10,0.1,1);
 mkSlider(g2,'sharpenThreshold','阈值',0,100,1,0);
 var g3 = group(p,'降噪');
 mkSlider(g3,'denoiseLuma','亮度降噪',0,100,1,0);
 mkSlider(g3,'denoiseChroma','色彩降噪',0,100,1,0);
}

function buildEffects(p){
 header(p,'特效');
 var g = group(p,'效果');
 mkSelect(g,'effectType','类型',[[0,'无'],[1,'高斯模糊'],[2,'动感模糊'],[3,'径向模糊'],[4,'像素化'],[5,'色调分离'],[6,'伪彩色'],[7,'Sobel 边缘'],[8,'二值化'],[9,'浮雕'],[10,'柔光'],[11,'双色调'],[12,'素描'],[13,'反色']]);
 mkSlider(g,'effectAmount','强度',0,100,1,0);
 mkSlider(g,'effectRadius','半径/长度',0,100,1,0);
 mkSlider(g,'effectAngle','角度',-180,180,1,0);
 mkNumber(g,'posterizeLevels','色调分离级数',2,32);
 mkNumber(g,'thresholdValue','二值化阈值',0,255);
 mkCheck(g,'thresholdAdaptive','自适应阈值');
 mkCheck(g,'sobelOverlay','Sobel 叠加彩图');
 mkSlider(g,'pixelSize','像素块',2,256,1,0);
 mkColor(g,'duotoneShadow','双色调暗部');
 mkColor(g,'duotoneHighlight','双色调亮部');
 mkSlider(g,'softGlowThreshold','柔光阈值',0,255,1,0);
}

function buildGeometry(p){
 header(p,'几何');
 var g = group(p,'旋转与翻转');
 var row = el('div','row wide');
 var bl = el('button'); bl.textContent='左转 90°'; bl.onclick=function(){ P.quarterTurns=((P.quarterTurns||0)+3)%4; beginChange(); refreshUI(); scheduleRender(); };
 var br = el('button'); br.textContent='右转 90°'; br.onclick=function(){ P.quarterTurns=((P.quarterTurns||0)+1)%4; beginChange(); refreshUI(); scheduleRender(); };
 row.appendChild(bl); row.appendChild(br); g.appendChild(row);
 mkSlider(g,'quarterTurns','旋转次数',0,3,1,0);
 mkSlider(g,'straighten','校正角度',-45,45,0.1,1);
 mkCheck(g,'flipH','水平翻转');
 mkCheck(g,'flipV','垂直翻转');
 var g2 = group(p,'裁剪');
 mkCheck(g2,'cropEnabled','启用裁剪');
 mkSlider(g2,'cropX','左',0,0.999,0.001,3);
 mkSlider(g2,'cropY','上',0,0.999,0.001,3);
 mkSlider(g2,'cropW','宽',0.001,1,0.001,3);
 mkSlider(g2,'cropH','高',0.001,1,0.001,3);
 var g3 = group(p,'输出缩放');
 mkCheck(g3,'resizeEnabled','启用缩放');
 mkNumber(g3,'resizeWidth','宽（0 跟随）',0,20000);
 mkNumber(g3,'resizeHeight','高（0 跟随）',0,20000);
 mkCheck(g3,'resizeKeepAspect','保持比例');
 mkSelect(g3,'colorSpace','色彩空间',[['sRGB','sRGB'],['AdobeRGB','Adobe RGB'],['ProPhoto','ProPhoto'],['DisplayP3','Display P3'],['Rec2020','Rec.2020']]);
}

function buildCV(p){
 header(p,'视觉工具');
 var g = group(p,'开关');
 mkCheck(g,'cvEnabled','启用视觉工具');
 mkCheck(g,'cvUseGray','灰度化');
 mkSlider(g,'grayWeightR','红权重',-10,10,0.1,1);
 mkSlider(g,'grayWeightG','绿权重',-10,10,0.1,1);
 mkSlider(g,'grayWeightB','蓝权重',-10,10,0.1,1);
 mkSlider(g,'meanRadius','均值滤波半径',0,20,1,0);
 mkSlider(g,'cvGamma','伽马',0.1,3,0.01,2);
 var g2 = group(p,'函数变换');
 mkSelect(g2,'cvToneFunction','函数',[[0,'对数'],[1,'反色'],[2,'分段线性'],[3,'色调分离'],[4,'伪彩色']]);
 mkNumber(g2,'cvToneParam','参数',0,255);
 var g3 = group(p,'人脸');
 mkCheck(g3,'faceDetectEnabled','人脸检测');
 mkCheck(g3,'faceEnhance','人脸增强');
 var fb = el('button'); fb.textContent='定位人脸'; fb.onclick=function(){ api('/api/face',{}).then(function(d){ if (d.ok){ var f=d.face; setMsg(f.empty?'未检测到人脸':('人脸：'+f.x+','+f.y+' '+f.w+'×'+f.h)); } }); }; g3.appendChild(fb);
}

function buildPresets(p){
 header(p,'预设');
 var g = group(p,'预设列表');
 var list = el('div','list'); g.appendChild(list);
 var box = list;
 function renderList(){
  box.innerHTML='';
  var ps = S.presets||[];
  for (var i=0;i<ps.length;i++){
   (function(item){
    var d = el('div','preset');
    var n = el('span','n'); n.textContent = item.name; d.appendChild(n);
    if (item.builtin){ var b = el('span','bi'); b.textContent='内置'; d.appendChild(b); }
    d.onclick = function(){ api('/api/preset',{op:'apply',name:item.name}).then(function(res){ if (res.ok){ P = res.params; refreshUI(); drawCurve(); scheduleRender(); setMsg('已套用预设：'+item.name); } else { setMsg(res.message||'套用失败'); } }); };
    box.appendChild(d);
   })(ps[i]);
  }
 }
 renderList();
 window.__renderPresets = renderList;
 var g2 = group(p,'保存与删除');
 var nameRow = el('div','row wide'); var ni = document.createElement('input'); ni.type='text'; ni.placeholder='预设名称'; ni.id='presetName'; nameRow.appendChild(ni); g2.appendChild(nameRow);
 var btnRow = el('div','row wide');
 var save = el('button'); save.textContent='保存预设'; save.className='primary';
 save.onclick=function(){ var name = ni.value.trim(); if (!name){ setMsg('请输入预设名称'); return; } api('/api/preset',{op:'save',name:name,params:P}).then(function(d){ if (d.ok){ setMsg('已保存预设：'+name); S.presets = d.presets; renderList(); } else { setMsg('保存失败（内置名不可覆盖）'); } }); };
 var del = el('button'); del.textContent='删除预设';
 del.onclick=function(){ var name = ni.value.trim(); api('/api/preset',{op:'delete',name:name}).then(function(d){ if (d.ok){ setMsg('已删除'); S.presets=d.presets; renderList(); } else { setMsg('删除失败'); } }); };
 btnRow.appendChild(save); btnRow.appendChild(del); g2.appendChild(btnRow);
 var g3 = group(p,'导入与导出');
 var er = el('div','row wide'); var ep = document.createElement('input'); ep.type='text'; ep.placeholder='预设 JSON 路径'; er.appendChild(ep); g3.appendChild(er);
 var br2 = el('div','row wide');
 var imp = el('button'); imp.textContent='从路径导入'; imp.onclick=function(){ api('/api/preset',{op:'import',path:ep.value}).then(function(d){ if (d.ok){ P=d.params; refreshUI(); drawCurve(); scheduleRender(); setMsg('已导入：'+d.name); } else { setMsg('导入失败'); } }); };
 var exp = el('button'); exp.textContent='导出到路径'; exp.onclick=function(){ api('/api/preset',{op:'export',name:ni.value.trim(),params:P,path:ep.value}).then(function(d){ setMsg(d.ok?'已导出':'导出失败'); }); };
 br2.appendChild(imp); br2.appendChild(exp); g3.appendChild(br2);
 var note = el('div','hint'); note.textContent='内置 8 个预设不可删除；用户预设保存在 %APPDATA%/XuMou Studio/XuVisionStudio/presets。'; g3.appendChild(note);
}

function refreshUI(){
 for (var key in CTRL){
  var c = CTRL[key];
  if (c.kind === 'range'){
   var v = key.indexOf('hsl')===0 || key.indexOf('cb')===0 ? c.el.value : P[key];
   if (key.indexOf('hsl')!==0 && key.indexOf('cb')!==0){ c.el.value = (P[key]===undefined?0:P[key]); c.val.textContent = fmt(P[key], c.dec); }
  } else if (c.kind === 'check'){ c.el.checked = !!P[key]; }
  else if (c.kind === 'select'){ c.el.value = P[key]; }
  else if (c.kind === 'number'){ c.el.value = P[key]; }
  else if (c.kind === 'color'){ var v2 = P[key]>>>0; c.el.value = '#' + ('000000' + (v2 & 0xFFFFFF).toString(16)).slice(-6); }
 }
 if (TAB === 'color') { bindHslControls(); }
 drawCurve();
 updateExif();
 lastState = JSON.stringify(P);
}

function updateExif(){
 var t = $('exif'); t.innerHTML='';
 if (!S.info || !S.info.hasImage){ return; }
 var ex = S.info.exif || {};
 var rows = [['尺寸', S.info.w + ' × ' + S.info.h],['厂商', ex.make||'—'],['机型', ex.model||'—'],['时间', ex.date||'—'],['快门', ex.exposure||'—'],['光圈', ex.fnumber||'—'],['ISO', ex.iso||'—'],['焦距', ex.focal||'—']];
 for (var i=0;i<rows.length;i++){ var tr = el('tr'); var a = el('td'); a.textContent=rows[i][0]; var b = el('td'); b.textContent=rows[i][1]; tr.appendChild(a); tr.appendChild(b); t.appendChild(tr); }
 $('stSize').textContent = S.info.hasImage ? (S.info.w + ' × ' + S.info.h) : '未打开图片';
}

function refreshFilmstrip(){
 var strip = $('filmstrip'); strip.innerHTML='';
 var files = (S.info && S.info.files) ? S.info.files : [];
 var prev = el('button'); prev.textContent='‹'; prev.title='上一张'; prev.onclick=function(){ if (S.info && S.info.current>0){ api('/api/open',{path:files[S.info.current-1].path}).then(afterOpen); } };
 strip.appendChild(prev);
 for (var i=0;i<files.length;i++){
  (function(idx, name){
   var img = document.createElement('img'); img.src = '/thumb.png?i=' + idx + '&t=' + Date.now(); img.title = name;
   if (idx === S.info.current) { img.className = 'on'; }
   img.onclick = function(){ api('/api/open',{path:files[idx].path}).then(afterOpen); };
   strip.appendChild(img);
  })(i, files[i].name);
 }
 var next = el('button'); next.textContent='›'; next.title='下一张'; next.onclick=function(){ if (S.info && S.info.current+1<files.length){ api('/api/open',{path:files[S.info.current+1].path}).then(afterOpen); } };
 strip.appendChild(next);
}

function afterOpen(d){
 if (!d || !d.ok) { setMsg((d && d.message) ? d.message : '打开失败'); return; }
 S.info = d.info;
 HIST = d.hist;
 $('before').src = '/original.png?t=' + Date.now();
 $('after').src = '/preview.png?t=' + Date.now();
 $('stTime').textContent = fmt(d.elapsed,0) + ' ms';
 drawHist(); updateExif(); refreshFilmstrip();
 P = {}; // 服务器已复位参数，重新拉状态
 apiGet('/api/state').then(function(st){ S = st; P = st.params; buildTabs(); buildPanel(); applySettings(); refreshUI(); drawCurve(); setMsg('已打开：' + (S.info.path||'')); });
}

function applySettings(){
 var th = S.settings.theme || 0;
 document.body.dataset.theme = th;
 document.documentElement.style.setProperty('--glass', (S.settings.glassOpacity||82)/100);
 $('themeSel').value = th;
 $('stThreads').textContent = '线程 ' + ((S.settings.threads||0) === 0 ? '自动' : S.settings.threads);
}

function pasteClipboard(){
 if (!navigator.clipboard || !navigator.clipboard.read) { setMsg('当前浏览器不支持剪贴板读取'); return; }
 navigator.clipboard.read().then(function(items){
  for (var i=0;i<items.length;i++){
   var types = items[i].types;
   for (var j=0;j<types.length;j++){
    if (types[j].indexOf('image/') === 0){
     items[i].getType(types[j]).then(function(blob){
      var name = 'clipboard_' + Date.now() + '.png';
      fetch('/api/upload?name=' + encodeURIComponent(name), {method:'POST', body:blob}).then(function(r){return r.json();}).then(afterOpen);
     });
     return;
    }
   }
  }
  setMsg('剪贴板里没有图片');
 }).catch(function(){ setMsg('读取剪贴板失败'); });
}

function uploadFiles(list){
 if (!list || list.length === 0) { return; }
 var arr = [];
 for (var i=0;i<list.length;i++){ arr.push(list[i]); }
 var idx = 0;
 function next(){
  if (idx >= arr.length) { return; }
  var f = arr[idx++];
  fetch('/api/upload?name=' + encodeURIComponent(f.name), {method:'POST', body:f}).then(function(r){return r.json();}).then(function(d){ if (idx >= arr.length){ afterOpen(d); } else { next(); } });
 }
 next();
}

function initDialogs(){
 var closers = document.querySelectorAll('[data-close]');
 for (var i=0;i<closers.length;i++){ closers[i].onclick = function(){ $(this.getAttribute('data-close')).classList.remove('on'); }; }
 $('btnExport').onclick = function(){
  $('exFormat').value = P.exportFormat || 'jpg';
  $('exQuality').value = P.exportQuality || 95;
  $('exPattern').value = P.exportFileNamePattern || '%name%_%film%';
  $('exPath').value = '';
  $('exKeep').checked = P.exportKeepMetadata !== false;
  $('dlgExport').classList.add('on');
 };
 $('exGo').onclick = function(){
  var body = {params:P, format:$('exFormat').value, quality:parseInt($('exQuality').value), sixteen:$('ex16').checked, keepMetadata:$('exKeep').checked, path:$('exPath').value, lutPath:$('exLut').value};
  P.exportFormat = body.format; P.exportQuality = body.quality; P.exportFileNamePattern = $('exPattern').value; P.exportKeepMetadata = body.keepMetadata;
  setMsg('导出中…');
  api('/api/export', body).then(function(d){
   $('dlgExport').classList.remove('on');
   setMsg(d.ok ? ('已导出：' + d.path + '（' + fmt(d.elapsed,0) + ' ms）') : ('导出失败：' + (d.message||'')));
   alert(d.ok ? ('导出成功' + NL + d.path) : ('导出失败' + NL + (d.message||'')));
  });
 };
 $('btnBatch').onclick = function(){
  var sel = $('baPreset'); sel.innerHTML='<option value="">使用当前参数</option>';
  for (var i=0;i<(S.presets||[]).length;i++){ var o = document.createElement('option'); o.value=S.presets[i].name; o.textContent=S.presets[i].name; sel.appendChild(o); }
  $('dlgBatch').classList.add('on');
 };
 $('baGo').onclick = function(){
  var body = {params:P, preset:$('baPreset').value, outDir:$('baOut').value, format:$('baFormat').value, quality:parseInt($('baQuality').value), sixteen:$('ba16').checked, files:$('baScope').value};
  if ($('baScope').value === 'all' && $('baDir').value){ body.files = $('baDir').value; }
  $('baLog').textContent = '批处理中…';
  api('/api/batch', body).then(function(d){
   $('baLog').textContent = (d.logs||[]).join(NL) || '没有结果';
   setMsg('批处理完成');
  });
 };
 $('btnSave').onclick = function(){ $('btnExport').click(); };
 $('btnSettings').onclick = function(){
  $('seTheme').value = S.settings.theme; $('seGlass').value = S.settings.glassOpacity;
  $('sePreview').value = S.settings.previewEdge; $('seThreads').value = S.settings.threads;
  $('seUndo').value = S.settings.undoLevels; $('seDir').value = S.settings.exportDir||'';
  $('seFormat').value = S.settings.exportFormat; $('seQuality').value = S.settings.exportQuality;
  $('dlgSettings').classList.add('on');
 };
 $('seGo').onclick = function(){
  var body = {theme:parseInt($('seTheme').value), glassOpacity:parseInt($('seGlass').value), previewEdge:parseInt($('sePreview').value), threads:parseInt($('seThreads').value), undoLevels:parseInt($('seUndo').value), exportDir:$('seDir').value, exportFormat:$('seFormat').value, exportQuality:parseInt($('seQuality').value)};
  api('/api/settings', body).then(function(){ S.settings = Object.assign(S.settings, body); applySettings(); $('dlgSettings').classList.remove('on'); setMsg('设置已保存'); if (S.info && S.info.hasImage){ $('after').src='/preview.png?t='+Date.now(); } });
 };
 $('btnAbout').onclick = function(){ $('dlgAbout').classList.add('on'); };
}

function copySettings(){ localStorage.setItem('xv_params', JSON.stringify(P)); setMsg('已复制设置'); }
function pasteSettings(){ var s = localStorage.getItem('xv_params'); if (s){ P = JSON.parse(s); refreshUI(); drawCurve(); scheduleRender(); setMsg('已粘贴设置'); } }

function doAct(a){
 if (a === 'open'){ $('filePicker').click(); }
 else if (a === 'save' || a === 'export'){ $('btnExport').click(); }
 else if (a === 'batch'){ $('btnBatch').click(); }
 else if (a === 'log'){ fetch('/api/log').then(function(r){return r.text();}).then(function(t){ alert(t.length>6000?t.slice(-6000):t); }); }
 else if (a === 'undo'){ undo(); }
 else if (a === 'redo'){ redo(); }
 else if (a === 'copy'){ copySettings(); }
 else if (a === 'paste'){ pasteSettings(); }
 else if (a === 'reset'){ $('btnReset').click(); }
 else if (a === 'compare'){ $('btnCompare').click(); }
 else if (a === 'fit'){ $('btnFit').click(); }
 else if (a === '100'){ $('btn100').click(); }
 else if (a === 'theme0'){ $('themeSel').value='0'; $('themeSel').onchange(); }
 else if (a === 'theme6'){ $('themeSel').value='6'; $('themeSel').onchange(); }
 else if (a === 'settings'){ $('btnSettings').click(); }
 else if (a === 'face'){ api('/api/face',{}).then(function(d){ if (d.ok){ var f=d.face; setMsg(f.empty?'未检测到人脸':('人脸：'+f.x+','+f.y+' '+f.w+'×'+f.h)); } }); }
 else if (a === 'picker'){ pickerMode = true; setMsg('吸管：点击画面中性灰区域'); }
 else if (a === 'about'){ $('dlgAbout').classList.add('on'); }
}

function initToolbar(){
 $('btnOpen').onclick = function(){ $('filePicker').click(); };
 $('btnUndo').onclick = undo;
 $('btnRedo').onclick = redo;
 $('btnCompare').onclick = function(){ compare = !compare; $('viewer').className = 'viewer' + (compare?' split':''); };
 $('btnFit').onclick = function(){ zoom = 1; panX = 0; panY = 0; applyZoom(); };
 $('btn100').onclick = function(){
  var img = $('after'); var vw = $('viewer').clientWidth; var vh = $('viewer').clientHeight;
  var nw = img.naturalWidth || 800; var nh = img.naturalHeight || 600;
  var scale = Math.min(vw / nw, vh / nh); if (scale <= 0) { scale = 1; }
  zoom = 1 / scale; panX = 0; panY = 0; applyZoom();
 };
 $('btnReset').onclick = function(){ api('/api/reset',{}).then(function(d){ if (d.ok){ P = d.params; refreshUI(); drawCurve(); scheduleRender(); setMsg('参数已重置'); } }); };
 $('themeSel').onchange = function(){
  var t = parseInt($('themeSel').value);
  document.body.dataset.theme = t;
  api('/api/settings',{theme:t}).then(function(){ S.settings.theme = t; });
 };
 $('filePicker').onchange = function(){ uploadFiles(this.files); this.value=''; };
 $('folderPicker').onchange = function(){ uploadFiles(this.files); this.value=''; };
 $('viewer').addEventListener('wheel', function(e){ e.preventDefault(); zoom = clamp(zoom * (e.deltaY < 0 ? 1.12 : 0.9), 0.2, 8); applyZoom(); });
 var acts = document.querySelectorAll('.mi');
 for (var m=0;m<acts.length;m++){ acts[m].onclick = function(){ doAct(this.getAttribute('data-act')); }; }
 var drag = null;
 $('viewer').addEventListener('mousedown', function(e){ if (e.button === 0 && !pickerMode){ drag = {x:e.clientX, y:e.clientY, px:panX, py:panY}; } });
 window.addEventListener('mousemove', function(e){ if (drag){ panX = drag.px + (e.clientX - drag.x); panY = drag.py + (e.clientY - drag.y); applyZoom(); } });
 window.addEventListener('mouseup', function(){ drag = null; });
}

function applyZoom(){
 $('stage').style.transform = 'translate(' + panX + 'px,' + panY + 'px) scale(' + zoom + ')';
 $('stZoom').textContent = Math.round(zoom*100) + '%';
}

var pickerMode = false;
function initKeys(){
 window.addEventListener('keydown', function(e){
  var ctrl = e.ctrlKey || e.metaKey;
  if (ctrl && e.key.toLowerCase() === 'o'){ e.preventDefault(); $('filePicker').click(); }
  else if (ctrl && e.key.toLowerCase() === 's'){ e.preventDefault(); if (S.info&&S.info.hasImage){ $('btnExport').click(); } }
  else if (ctrl && e.key.toLowerCase() === 'e'){ e.preventDefault(); $('btnExport').click(); }
  else if (ctrl && e.key.toLowerCase() === 'b'){ e.preventDefault(); $('btnBatch').click(); }
  else if (ctrl && e.key.toLowerCase() === 'z'){ e.preventDefault(); undo(); }
  else if (ctrl && e.key.toLowerCase() === 'y'){ e.preventDefault(); redo(); }
  else if (ctrl && e.key === '0'){ e.preventDefault(); $('btnFit').click(); }
  else if (ctrl && e.key === '1'){ e.preventDefault(); $('btn100').click(); }
  else if (ctrl && (e.key === '+' || e.key === '=')){ e.preventDefault(); zoom = clamp(zoom*1.2,0.2,8); applyZoom(); }
  else if (ctrl && e.key === '-'){ e.preventDefault(); zoom = clamp(zoom/1.2,0.2,8); applyZoom(); }
  else if (ctrl && e.key === ','){ e.preventDefault(); $('btnSettings').click(); }
  else if (ctrl && e.altKey && e.key.toLowerCase() === 'c'){ e.preventDefault(); localStorage.setItem('xv_params', JSON.stringify(P)); setMsg('已复制设置'); }
  else if (ctrl && e.altKey && e.key.toLowerCase() === 'v'){ e.preventDefault(); var s = localStorage.getItem('xv_params'); if (s){ P = JSON.parse(s); refreshUI(); drawCurve(); scheduleRender(); setMsg('已粘贴设置'); } }
  else if (e.key === String.fromCharCode(92)){ e.preventDefault(); $('btnCompare').click(); }
  else if (e.key.toLowerCase() === 'w'){ pickerMode = !pickerMode; setMsg(pickerMode ? '吸管：点击画面中性灰区域' : '吸管已关闭'); }
  else if (e.key.toLowerCase() === 'f'){ api('/api/face',{}).then(function(d){ if (d.ok){ var f=d.face; setMsg(f.empty?'未检测到人脸':('人脸：'+f.x+','+f.y+' '+f.w+'×'+f.h)); } }); }
  else if (e.key === 'ArrowLeft'){ if (S.info) { var idx = S.info.current-1; if (idx >= 0 && S.info.files[idx]) { api('/api/open',{path:S.info.files[idx].path}).then(afterOpen); } } }
  else if (e.key === 'ArrowRight'){ if (S.info) { var idx2 = S.info.current+1; if (S.info.files[idx2]) { api('/api/open',{path:S.info.files[idx2].path}).then(afterOpen); } } }
  else if (e.key === 'F11'){ /* 浏览器自行处理 */ }
 });
 $('viewer').addEventListener('click', function(e){
  if (!pickerMode || !S.info || !S.info.hasImage){ return; }
  var rect = $('after').getBoundingClientRect();
  var nx = (e.clientX - rect.left) / rect.width;
  var ny = (e.clientY - rect.top) / rect.height;
  api('/api/wb',{x:nx,y:ny}).then(function(d){ if (d.ok){ P = d.params; HIST = d.hist; if (TAB==='color'){ buildPanel(); } refreshUI(); drawHist(); $('after').src='/preview.png?t='+Date.now(); setMsg('白平衡已按取样点校正'); } });
  pickerMode = false;
 });
 window.addEventListener('dragover', function(e){ e.preventDefault(); });
 window.addEventListener('drop', function(e){ e.preventDefault(); if (e.dataTransfer && e.dataTransfer.files.length){ uploadFiles(e.dataTransfer.files); } });
}

function boot(){
 initDialogs(); initToolbar(); initCurve(); initKeys();
 var themes = ['透明浅玻璃','午夜深玻璃','简约浅玻璃','玫瑰晨光','森林翡翠','极简纯白','极简深空','蓝紫霓虹'];
 for (var i=0;i<themes.length;i++){ var o = document.createElement('option'); o.value=i; o.textContent=themes[i]; $('themeSel').appendChild(o); var o2 = document.createElement('option'); o2.value=i; o2.textContent=themes[i]; $('seTheme').appendChild(o2); }
 apiGet('/api/state').then(function(st){
  S = st; P = st.params;
  buildTabs(); buildPanel(); applySettings(); refreshUI();
  $('stThreads').textContent = '线程 ' + ((st.settings.threads||0)===0?'自动':st.settings.threads);
  if (st.info && st.info.hasImage){ $('before').src='/original.png?t='+Date.now(); $('after').src='/preview.png?t='+Date.now(); drawHist(); refreshFilmstrip(); }
  updateExif(); drawCurve(); drawHist();
  setMsg('就绪：' + (st.info && st.info.hasImage ? st.info.path : '请打开图片'));
 });
}
boot();
</script>
</body>
</html>
"""

