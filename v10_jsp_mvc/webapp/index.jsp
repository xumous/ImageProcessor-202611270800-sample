<%@ page contentType="text/html;charset=UTF-8" pageEncoding="UTF-8" %> <%-- 徐某把页面固定为 UTF-8，中文注释与界面都不许乱码 --%>
<%@ taglib prefix="c" uri="http://java.sun.com/jsp/jstl/core" %> <%-- JSTL 核心标签，用循环渲染页签骨架，视图里不写 Java 代码 --%>
<%@ taglib prefix="fn" uri="http://java.sun.com/jsp/jstl/functions" %> <%-- 字符串函数，用来把逗号串切成数组 --%>
<c:set var="ctx" value="${pageContext.request.contextPath}"/> <%-- 应用上下文路径，静态资源与 API 都据此拼绝对路径 --%>
<c:set var="tabIds"
       value="${fn:split('import,quick,film,tone,color,detail,effects,geometry,cv,presets', ',')}"/> <%-- 10 个页签的内部 id，顺序就是暗房工作流 --%>
<c:set var="tabLabels"
       value="${fn:split('导入,快速,胶片,明暗,颜色,细节,特效,几何,视觉,预设', ',')}"/> <%-- 10 个页签的中文名，与规格书逐字一致 --%>
<c:set var="themeIds"
       value="${fn:split('glass-light,glass-dark,simple-light,rose,forest,pure-white,deep-space,neon', ',')}"/> <%-- 8 套主题 id，与 CSS 变量一一对应 --%>
<c:set var="themeNames"
       value="${fn:split('透明浅玻璃,午夜深玻璃,简约浅玻璃,玫瑰晨光,森林翡翠,极简纯白,极简深空,蓝紫霓虹', ',')}"/> <%-- 8 套主题中文名 --%>
<!DOCTYPE html> <!-- 标准 HTML5 文档，徐某从 2026 年的浏览器一路兼容到 2021 年的 Edge -->
<html lang="zh-CN"> <!-- 中文界面，屏幕阅读器也能读对 -->
<head> <!-- 头部：字符集、视口、标题、图标、样式 -->
    <meta charset="utf-8"/> <!-- UTF-8：中文注释、参数名、水印文字都靠它 -->
    <meta name="viewport" content="width=device-width, initial-scale=1"/> <!-- 窄屏也按真实宽度排版 -->
    <meta name="xu-context" content="${ctx}"/> <!-- 把上下文路径交给前端 JS，避免手写 /XuVisionStudio -->
    <meta name="xu-version" content="v10_jsp_mvc"/> <!-- 版本标记，关于对话框与日志用 -->
    <title>光影工坊 XuVision Studio · JSP MVC 版</title> <!-- 浏览器标签标题 -->
    <link rel="icon"
          href="data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 64 64'%3E%3Crect width='64' height='64' rx='14' fill='%231b2433'/%3E%3Ccircle cx='32' cy='32' r='15' fill='none' stroke='%2379b8ff' stroke-width='5'/%3E%3Ccircle cx='32' cy='32' r='6' fill='%23f4c678'/%3E%3C/svg%3E"/>
    <!-- 内联图标，避免 favicon 404 -->
    <link rel="stylesheet" href="${ctx}/css/styles.css"/> <!-- 8 套主题、三栏布局、曲线与直方图都在这份样式里 -->
</head> <!-- 头部结束 -->
<body data-theme="glass-dark"> <!-- 默认午夜深玻璃，JS 会按设置覆盖 -->
<div id="app"> <!-- 整个工作台，CSS 用 grid 排三行 -->
    <header class="titlebar"> <!-- 自绘标题栏：品牌 + 菜单 + 安全说明 -->
        <div class="brand"> <!-- 左侧品牌区 -->
            <span class="logo">◉</span> <!-- 徐某的小标志，像一枚快门 -->
            <span class="brand-main">光影工坊</span> <!-- 中文产品名 -->
            <span class="brand-sub">XuVision Studio · JSP MVC</span> <!-- 英文名与技术栈 -->
        </div> <!-- 品牌区结束 -->
        <nav class="topmenu"> <!-- 顶部菜单，用按钮模拟原生菜单 -->
            <button class="menu-btn" id="menu-file">文件</button> <!-- 文件：打开图片 -->
            <button class="menu-btn" id="menu-edit">编辑</button> <!-- 编辑：撤销 -->
            <button class="menu-btn" id="menu-view">视图</button> <!-- 视图：前后对比 -->
            <button class="menu-btn" id="menu-tools">工具</button> <!-- 工具：吸管 -->
            <button class="menu-btn" id="menu-help">帮助</button> <!-- 帮助：关于 -->
        </nav> <!-- 菜单结束 -->
        <div class="win-note" title="参数与图片只存在本机会话目录">徐某 · MVC 安全版</div> <!-- 安全说明 -->
    </header> <!-- 标题栏结束 -->

    <div class="toolbar"> <!-- 主工具栏，按钮与桌面版一一对应 -->
        <button id="btn-open" class="tb primary" title="Ctrl+O">打开图片</button> <!-- 打开单张/多张 -->
        <button id="btn-save" class="tb" title="Ctrl+S">保存参数</button> <!-- 参数 JSON 下载 -->
        <button id="btn-export" class="tb" title="Ctrl+E">导出</button> <!-- 导出图片/LUT -->
        <button id="btn-batch" class="tb" title="Ctrl+B">批处理</button> <!-- 批量导出 -->
        <span class="sep"></span> <!-- 视觉分隔 -->
        <button id="btn-undo" class="tb" title="Ctrl+Z">撤销</button> <!-- 前端撤销栈 -->
        <button id="btn-redo" class="tb" title="Ctrl+Y">重做</button> <!-- 前端重做栈 -->
        <span class="sep"></span> <!-- 视觉分隔 -->
        <button id="btn-compare" class="tb toggle" title="\">对比</button> <!-- 前后对比分屏 -->
        <button id="btn-eyedrop" class="tb toggle" title="W">吸管</button> <!-- 白平衡吸管 -->
        <button id="btn-fit" class="tb" title="Ctrl+0">适应</button> <!-- 适应窗口 -->
        <button id="btn-100" class="tb" title="Ctrl+1">100%</button> <!-- 原始比例 -->
        <button id="btn-zoomin" class="tb" title="Ctrl++">＋</button> <!-- 放大 -->
        <button id="btn-zoomout" class="tb" title="Ctrl+-">－</button> <!-- 缩小 -->
        <span class="grow"></span> <!-- 弹簧，把主题与设置推到右边 -->
        <label class="theme-pick">主题 <!-- 主题选择标题 -->
            <select id="theme-select"> <!-- 8 套主题，JSTL 渲染选项 -->
                <c:forEach var="tid" items="${themeIds}" varStatus="ts"> <!-- 遍历 8 个主题 id -->
                    <option value="${tid}">${themeNames[ts.index]}</option>
                    <!-- 值=id，文本=中文名 -->
                </c:forEach> <!-- 主题循环结束 -->
            </select> <!-- 主题下拉结束 -->
        </label> <!-- 主题选择结束 -->
        <button id="btn-settings" class="tb" title="Ctrl+,">设置</button> <!-- 预览长边/撤销层数 -->
        <button id="btn-about" class="tb">关于</button> <!-- 关于与运行环境 -->
    </div> <!-- 工具栏结束 -->

    <main class="workspace"> <!-- 工作区：左参数、中查看器、右直方图曲线 -->
        <aside class="left glass"> <!-- 左侧暗房工作台 -->
            <div class="tabs" id="tabs"> <!-- 10 个页签按钮，JSTL 渲染骨架 -->
                <c:forEach var="tid" items="${tabIds}" varStatus="st"> <!-- 遍历 10 个页签 id -->
                    <button class="tab${st.first ? ' on' : ''}" data-tab="${tid}">${tabLabels[st.index]}</button>
                    <!-- 页签按钮，第一个默认选中 -->
                </c:forEach> <!-- 页签循环结束 -->
            </div> <!-- 页签条结束 -->
            <div class="panels" id="panels"> <!-- 10 个参数面板容器 -->
                <c:forEach var="tid" items="${tabIds}" varStatus="st"> <!-- 遍历同一组 id，保证按钮与面板同序 -->
                    <div class="panel${st.first ? ' on' : ''}" id="panel-${tid}"></div>
                    <!-- 空面板，具体控件由 JS 按参数表生成 -->
                </c:forEach> <!-- 面板循环结束 -->
            </div> <!-- 面板容器结束 -->
        </aside> <!-- 左侧结束 -->

        <section class="center"> <!-- 中央查看器与胶片条 -->
            <div class="viewer" id="viewer"> <!-- 画布容器，滚轮缩放、拖拽平移都在这里监听 -->
                <canvas id="view"></canvas> <!-- 处理结果画布，徐某的主舞台 -->
                <div class="empty" id="empty"> <!-- 未打开图片时的引导 -->
                    <div class="empty-ring">◎</div> <!-- 装饰圆环 -->
                    <h2>把照片拖进来</h2> <!-- 主提示 -->
                    <p>支持 JPG / PNG / BMP / GIF / TIF；RAW 自动提取内嵌 JPEG 预览（WEBP/ICO 需额外 ImageIO 插件）。</p>
                    <!-- 格式说明，诚实标注平台限制 -->
                    <button class="tb primary" id="btn-open2">选择图片</button> <!-- 空状态里的打开按钮 -->
                </div> <!-- 空状态结束 -->
                <div class="viewer-hud" id="viewer-hud"> <!-- 查看器角落信息 -->
                    <span id="hud-zoom">100%</span> <!-- 当前缩放 -->
                    <span id="hud-size">—</span> <!-- 当前预览尺寸 -->
                    <span id="hud-hint">滚轮缩放 · 拖拽平移 · \ 对比 · W 吸管</span> <!-- 操作提示 -->
                </div> <!-- HUD 结束 -->
                <canvas id="face-overlay" class="face-overlay"></canvas> <!-- 人脸框叠加层（预留，当前直接画在主画布） -->
            </div> <!-- 查看器结束 -->
            <div class="filmstrip" id="filmstrip"> <!-- 底部胶片条 -->
                <div class="film-nav"> <!-- 上一张/数量/下一张 -->
                    <button id="btn-prev" title="←">‹</button> <!-- 上一张 -->
                    <span id="film-count">0 张</span> <!-- 数量 -->
                    <button id="btn-next" title="→">›</button> <!-- 下一张 -->
                </div> <!-- 导航结束 -->
                <div class="film-thumbs" id="film-thumbs"></div> <!-- 缩略图列表，JS 生成 -->
            </div> <!-- 胶片条结束 -->
        </section> <!-- 中央结束 -->

        <aside class="right"> <!-- 右侧直方图、曲线、信息 -->
            <div class="card glass"> <!-- 直方图卡片 -->
                <h3>直方图 <small>RGB + 亮度</small></h3> <!-- 标题 -->
                <canvas id="hist" width="380" height="150"></canvas> <!-- 四通道直方图画布 -->
            </div> <!-- 直方图卡片结束 -->
            <div class="card glass"> <!-- 曲线卡片 -->
                <h3>曲线 <!-- 曲线标题 -->
                    <span class="curve-channels" id="curve-channels"> <!-- 四通道切换 -->
              <button data-ch="rgb" class="on">RGB</button> <!-- 主曲线 -->
              <button data-ch="red">R</button> <!-- 红通道 -->
              <button data-ch="green">G</button> <!-- 绿通道 -->
              <button data-ch="blue">B</button> <!-- 蓝通道 -->
            </span> <!-- 通道按钮结束 -->
                </h3> <!-- 标题结束 -->
                <canvas id="curve" width="380" height="300"></canvas> <!-- 曲线编辑画布 -->
                <label class="check-line"><input type="checkbox" id="curve-enabled"/> 启用曲线（左键拖动 / 空白处新增 /
                    右键删除）</label> <!-- 曲线总开关 -->
            </div> <!-- 曲线卡片结束 -->
            <div class="card glass info" id="info"> <!-- 信息卡片 -->
                <h3>信息</h3> <!-- 标题 -->
                <div id="info-body">尚未打开图片。</div> <!-- 文件、尺寸、预览、人脸 -->
            </div> <!-- 信息卡片结束 -->
        </aside> <!-- 右侧结束 -->
    </main> <!-- 工作区结束 -->

    <footer class="statusbar"> <!-- 底部状态栏 -->
        <span id="st-dim">尺寸 —</span> <!-- 原图尺寸 -->
        <span id="st-zoom">缩放 —</span> <!-- 当前缩放 -->
        <span id="st-time">渲染 —</span> <!-- 服务端渲染耗时 -->
        <span id="st-thread">线程：Tomcat NIO</span> <!-- 运行容器说明 -->
        <span class="grow"></span> <!-- 弹簧 -->
        <span id="st-hint">就绪。徐某提醒：原图永远不会被修改。</span> <!-- 提示 -->
    </footer> <!-- 状态栏结束 -->
</div> <!-- 工作台结束 -->

<input type="file" id="file-input" accept="image/*,.tif,.tiff,.arw,.nef,.dng,.cr2,.cr3,.raf,.orf,.rw2,.pef" multiple
       hidden/> <!-- 打开文件 -->
<input type="file" id="folder-input" webkitdirectory directory multiple hidden/> <!-- 打开文件夹 -->
<input type="file" id="wm-image-input" accept="image/*" hidden/> <!-- 图片水印上传 -->
<input type="file" id="preset-import-input" accept="application/json,.json" hidden/> <!-- 预设导入 -->

<div class="modal" id="modal-export"> <!-- 导出对话框 -->
    <div class="modal-box glass"> <!-- 内容面板 -->
        <h2>导出</h2> <!-- 标题 -->
        <div class="form-grid"> <!-- 表单网格 -->
            <label>格式 <!-- 格式字段 -->
                <select id="exp-format"> <!-- 导出格式 -->
                    <option value="jpg">JPG</option> <!-- JPEG，质量可调 -->
                    <option value="png">PNG</option> <!-- 无损 -->
                    <option value="bmp">BMP</option> <!-- 手写兼容 -->
                    <option value="tif">TIFF（8 位）</option> <!-- JDK TIFF 编码 -->
                    <option value="ico">ICO</option> <!-- 单帧图标，手写写出 -->
                    <option value="cube">33³ .cube LUT</option> <!-- 只导出 LUT -->
                </select> <!-- 格式结束 -->
            </label> <!-- 格式字段结束 -->
            <label>质量 <input type="number" id="exp-quality" min="1" max="100" step="1" value="95"/></label>
            <!-- JPEG 质量 -->
            <label class="check-line"><input type="checkbox" id="exp-16bit"/> 16 位 TIFF</label> <!-- 手写 16 位 TIFF -->
            <label class="check-line"><input type="checkbox" id="exp-lut"/> 同时打包 33³ .cube LUT</label>
            <!-- 图片 + LUT ZIP -->
            <label class="wide">文件名模板 <input type="text" id="exp-pattern" value="%name%_%film%"/></label>
            <!-- 文件名模板 -->
            <label>序号 <input type="number" id="exp-index" min="1" step="1" value="1"/></label> <!-- %index% 用 -->
        </div> <!-- 表单结束 -->
        <p class="hint">模板支持 %name% %film% %paper% %date% %time%
            %index%。导出使用原图与当前参数，和预览同一条流水线。</p> <!-- 说明 -->
        <div class="modal-actions"> <!-- 按钮行 -->
            <button class="tb" data-close="modal-export">取消</button> <!-- 关闭 -->
            <button class="tb primary" id="exp-go">开始导出</button> <!-- 执行 -->
        </div> <!-- 按钮行结束 -->
    </div> <!-- 内容面板结束 -->
</div> <!-- 导出对话框结束 -->

<div class="modal" id="modal-batch"> <!-- 批处理对话框 -->
    <div class="modal-box glass wide-box"> <!-- 宽面板 -->
        <h2>批处理</h2> <!-- 标题 -->
        <div class="form-grid"> <!-- 表单 -->
            <label>套用预设 <!-- 预设字段 -->
                <select id="batch-preset">
                    <option value="">不套用（用当前参数）</option>
                </select> <!-- 预设下拉 -->
            </label> <!-- 预设字段结束 -->
            <label>格式 <!-- 格式字段 -->
                <select id="batch-format"> <!-- 批量格式 -->
                    <option value="jpg">JPG</option>
                    <option value="png">PNG</option>
                    <option value="bmp">BMP</option>
                    <option value="tif">TIFF</option>
                    <option value="ico">ICO</option> <!-- 五种 -->
                </select> <!-- 结束 -->
            </label> <!-- 格式结束 -->
            <label>质量 <input type="number" id="batch-quality" min="1" max="100" value="95"/></label> <!-- 质量 -->
            <label class="check-line"><input type="checkbox" id="batch-16bit"/> 16 位 TIFF</label> <!-- 16 位 -->
            <label class="wide">模板 <input type="text" id="batch-pattern" value="%name%_%film%"/></label> <!-- 模板 -->
        </div> <!-- 表单结束 -->
        <div class="batch-list" id="batch-list"></div> <!-- 文件勾选列表 -->
        <div class="progress">
            <div id="batch-bar"></div>
        </div> <!-- 进度条 -->
        <pre class="batch-log" id="batch-log">等待开始…</pre> <!-- 日志 -->
        <div class="modal-actions"> <!-- 按钮 -->
            <button class="tb" data-close="modal-batch">关闭</button> <!-- 关闭 -->
            <button class="tb primary" id="batch-go">开始批处理</button> <!-- 开始 -->
            <button class="tb" id="batch-zip" disabled>下载 ZIP</button> <!-- 打包下载 -->
        </div> <!-- 按钮结束 -->
    </div> <!-- 面板结束 -->
</div> <!-- 批处理结束 -->

<div class="modal" id="modal-settings"> <!-- 设置对话框 -->
    <div class="modal-box glass"> <!-- 面板 -->
        <h2>设置</h2> <!-- 标题 -->
        <div class="form-grid"> <!-- 表单 -->
            <label>预览长边 <input type="number" id="set-preview" min="320" max="3200" step="50" value="1100"/></label>
            <!-- 预览长边 -->
            <label>撤销层数 <input type="number" id="set-undo" min="10" max="500" step="10" value="100"/></label>
            <!-- 撤销层数 -->
            <label>玻璃透明度 <input type="range" id="set-glass" min="0" max="100" step="1" value="70"/></label>
            <!-- 模糊强度 -->
            <label class="check-line"><input type="checkbox" id="set-autowm"/> 导出时保留当前水印</label> <!-- 水印保留 -->
        </div> <!-- 表单结束 -->
        <p class="hint">设置保存在服务端会话与浏览器 localStorage 两份，不会写到系统目录。</p> <!-- 说明 -->
        <div class="modal-actions"> <!-- 按钮 -->
            <button class="tb" data-close="modal-settings">取消</button> <!-- 取消 -->
            <button class="tb primary" id="set-save">保存设置</button> <!-- 保存 -->
        </div> <!-- 按钮结束 -->
    </div> <!-- 面板结束 -->
</div> <!-- 设置结束 -->

<div class="modal" id="modal-about"> <!-- 关于对话框 -->
    <div class="modal-box glass"> <!-- 面板 -->
        <h2>光影工坊 XuVision Studio</h2> <!-- 标题 -->
        <p>版本：v10_jsp_mvc（JSP + Servlet + JSTL，手写逐像素算法）</p> <!-- 版本 -->
        <p>作者：徐某。参数化、非破坏性图像处理器；原图永不修改。</p> <!-- 作者 -->
        <p>功能：15 款胶片 + 7 款相纸、明暗/颜色/细节/特效/几何/视觉/水印、曲线、直方图、预设、批量、JPG/PNG/BMP/TIFF（8/16
            位）/ICO 与 33³ .cube LUT。</p> <!-- 功能 -->
        <p>部署：标准 WAR，运行在 Tomcat 9；运行数据只在 Tomcat 实例目录下。</p> <!-- 部署 -->
        <pre id="about-env">环境加载中…</pre> <!-- 环境 -->
        <div class="modal-actions">
            <button class="tb primary" data-close="modal-about">好的</button>
        </div> <!-- 关闭 -->
    </div> <!-- 面板结束 -->
</div> <!-- 关于结束 -->

<div class="toast" id="toast"></div> <!-- 轻提示 -->
<script src="${ctx}/js/app.js"></script> <!-- 唯一的前端脚本，逐行中文注释 -->
</body> <!-- 页面结束 -->
</html>
<!-- 文档结束 -->
