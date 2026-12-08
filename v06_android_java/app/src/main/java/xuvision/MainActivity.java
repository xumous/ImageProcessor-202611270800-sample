package xuvision; // 徐某把整座暗房开在 xuvision 这个包里

import android.Manifest; // 徐某在旧系统上要申请存储权限
import android.app.Activity; // 徐某用最朴素的 Activity，不引入 AppCompat
import android.app.AlertDialog; // 对话框
import android.content.ContentResolver; // 读写内容 URI
import android.content.ContentValues; // MediaStore 插入
import android.content.Intent; // 选择图片与保存预设
import android.content.pm.PackageManager; // 权限检查
import android.graphics.Bitmap; // 预览位图
import android.graphics.BitmapFactory; // 解码
import android.graphics.Color; // 颜色
import android.graphics.Rect; // 人脸框
import android.graphics.Typeface; // 字体
import android.graphics.drawable.GradientDrawable; // 圆角
import android.media.ExifInterface; // 读取方向
import android.media.MediaScannerConnection; // 旧系统通知相册
import android.net.Uri; // 内容地址
import android.os.Build; // 系统版本
import android.os.Bundle; // 生命周期
import android.os.Environment; // 公共图片目录
import android.os.Handler; // 主线程回调
import android.os.Looper; // 主线程
import android.provider.MediaStore; // 相册数据库
import android.view.Gravity; // 对齐
import android.view.View; // 视图
import android.view.ViewGroup; // 布局参数
import android.view.Window; // 窗口
import android.widget.ArrayAdapter; // 适配器
import android.widget.CheckBox; // 开关
import android.widget.EditText; // 输入
import android.widget.FrameLayout; // 叠层
import android.widget.HorizontalScrollView; // 横滚
import android.widget.LinearLayout; // 线性布局
import android.widget.ProgressBar; // 进度
import android.widget.ScrollView; // 纵向滚动
import android.widget.SeekBar; // 拖动条
import android.widget.Spinner; // 下拉
import android.widget.TextView; // 文字
import android.widget.Toast; // 吐司

import java.io.ByteArrayInputStream; // EXIF 从内存读
import java.io.File; // 文件
import java.io.FileOutputStream; // 缓存文件
import java.io.InputStream; // 输入流
import java.io.OutputStream; // 输出流
import java.nio.charset.StandardCharsets; // UTF-8
import java.util.ArrayDeque; // 撤销栈
import java.util.ArrayList; // 列表
import java.util.Deque; // 双端队列
import java.util.List; // 列表接口
import java.util.Locale; // 格式化
import java.util.concurrent.ExecutorService; // 线程池
import java.util.concurrent.Executors; // 工厂

/**
 * MainActivity —— 光影工坊 Android 工作台（作者：徐某）。
 * 界面全部由 Java 代码搭建：顶部标题与动作、横向十个页签、中央查看器、
 * 直方图与曲线自绘、下方参数面板、底部状态栏；所有操作只改 XuParams，
 * 原图始终不动，导出时才跑完整管线。
 */
public class MainActivity extends Activity { // 徐某的暗房

    /**
     * 打开图片请求码。
     */
    private static final int REQ_OPEN = 1001; // 单张
    /**
     * 批量选择请求码。
     */
    private static final int REQ_BATCH = 1002; // 多张
    /**
     * 图片水印选择请求码。
     */
    private static final int REQ_WM = 1003; // 水印
    /**
     * 预设导入请求码。
     */
    private static final int REQ_PRESET_IMPORT = 1004; // 导入
    /**
     * 预设导出请求码。
     */
    private static final int REQ_PRESET_EXPORT = 1005; // 导出
    /**
     * .cube LUT 导出请求码。
     */
    private static final int REQ_LUT_EXPORT = 1006; // LUT
    /**
     * 批量添加文件夹请求码。
     */
    private static final int REQ_BATCH_FOLDER = 1007; // 文件夹
    /**
     * 存储权限请求码。
     */
    private static final int REQ_PERMISSION = 2001; // 旧系统

    /**
     * 十个页签名，顺序与规格一致。
     */
    private static final String[] TAB_NAMES = {"导入", "快速", "胶片", "明暗", "颜色", "细节", "特效", "几何", "视觉", "预设"}; // 徐某的十格抽屉
    /**
     * 主线程 Handler。
     */
    private final Handler handler = new Handler(Looper.getMainLooper()); // 回调
    /**
     * 撤销栈。
     */
    private final Deque<XuParams> undoStack = new ArrayDeque<>(); // 撤销
    /**
     * 重做栈。
     */
    private final Deque<XuParams> redoStack = new ArrayDeque<>(); // 重做
    /**
     * 批量任务 URI 列表。
     */
    private final List<Uri> batchUris = new ArrayList<>(); // 批量
    /**
     * 页签文字数组。
     */
    private final TextView[] tabViews = new TextView[TAB_NAMES.length]; // 页签
    /**
     * 参数表，整座暗房只认这一本账。
     */
    private XuParams params = new XuParams(); // 当前参数
    /**
     * 设置。
     */
    private XuSettingsData settings; // 持久化
    /**
     * 当前主题。
     */
    private XuTheme theme; // 配色
    /**
     * 当前文件 URI。
     */
    private Uri currentUri; // 当前图
    /**
     * 当前文件名。
     */
    private String currentName = ""; // 显示名
    /**
     * 当前图片的 EXIF 摘要。
     */
    private String currentExif = ""; // 徐某把拍摄信息摊在导入页
    /**
     * 原图全尺寸像素。
     */
    private XuBitmap sourceFull; // 原图
    /**
     * 原图预览像素。
     */
    private XuBitmap sourcePreview; // 预览源
    /**
     * 原图预览位图，对比用。
     */
    private Bitmap originalPreviewBitmap; // 对比
    /**
     * 上次渲染结果位图。
     */
    private Bitmap lastPreviewBitmap; // 当前显示
    /**
     * 上次直方图。
     */
    private XuImageOps.Histogram lastHistogram; // 直方图
    /**
     * 上次人脸框。
     */
    private Rect lastFace; // 人脸
    /**
     * 预览线程池（单线程，避免连点堆任务）。
     */
    private ExecutorService renderExecutor; // 预览
    /**
     * 导入导出/批量线程池。
     */
    private ExecutorService ioExecutor; // 重活
    /**
     * 渲染代次，用于丢弃过期结果。
     */
    private int renderGeneration = 0; // 代次
    /**
     * 上次渲染耗时毫秒。
     */
    private long lastRenderMs = 0; // 耗时
    /**
     * 待提交的编辑前快照。
     */
    private XuParams pendingSnapshot; // 编辑前
    /**
     * 曲线编辑的基准快照。
     */
    private XuParams curveSnapshot; // 曲线
    /**
     * 设置剪贴板。
     */
    private XuParams clipboardParams; // 复制设置
    /**
     * 批量对话框引用。
     */
    private AlertDialog batchDialog; // 批量
    /**
     * 批量计数文字。
     */
    private TextView batchCountText; // 计数
    /**
     * 根布局。
     */
    private LinearLayout root; // 根
    /**
     * 顶部栏。
     */
    private LinearLayout topBar; // 顶
    /**
     * 页签容器。
     */
    private LinearLayout tabContainer; // 页签
    /**
     * 参数容器。
     */
    private LinearLayout paramContainer; // 参数
    /**
     * 预览视图。
     */
    private XuPreviewView previewView; // 查看器
    /**
     * 直方图视图。
     */
    private XuHistogramView histogramView; // 直方图
    /**
     * 直方图行。
     */
    private LinearLayout histogramRow; // 直方图行
    /**
     * 当前曲线视图（明暗页用）。
     */
    private XuCurveView curveView; // 曲线
    /**
     * 状态文字。
     */
    private TextView statusText; // 状态
    /**
     * 顶部进度条。
     */
    private ProgressBar busyBar; // 忙碌
    /**
     * 当前页签索引。
     */
    private int activeTab = 0; // 当前
    /**
     * 是否正在构建界面（防止回调误触）。
     */
    private boolean building = false; // 构建中
    /**
     * 对比标记。
     */
    private boolean compareFlag = false; // 徐某的对比开关

    /**
     * 判断是否是 RAW 扩展名（避免为 EXIF 再读一遍几十 MB）。
     */
    private static boolean isRawName(String name) { // RAW 判断
        if (name == null) return false; // 空
        String lower = name.toLowerCase(Locale.ROOT); // 小写
        String[] exts = {".arw", ".nef", ".dng", ".cr2", ".cr3", ".raf", ".orf", ".rw2", ".pef"}; // 九种 RAW
        for (String ext : exts) { // 遍历
            if (lower.endsWith(ext)) return true; // 命中
        } // 循环结束
        return false; // 不是
    } // RAW 判断结束

    /**
     * 文件名净化。
     */
    private static String sanitizeFileName(String name) { // 净化
        String result = name == null ? "image" : name; // 兜底
        for (char ch : "\\/:*?\"<>|".toCharArray()) { // 非法字符
            result = result.replace(ch, '_'); // 替换
        } // 循环结束
        return result.isEmpty() ? "image" : result; // 防空
    } // 净化结束

    /**
     * 生命周期：创建。
     */
    @Override
    protected void onCreate(Bundle savedInstanceState) { // 徐某开门
        super.onCreate(savedInstanceState); // 基类
        XuEnv.init(this); // 先注入环境
        settings = XuSettingsData.load(this); // 读设置
        theme = XuTheme.byIndex(settings.theme).withGlass(settings.glassOpacity); // 取主题并应用玻璃透明度
        params.exportFormat = settings.exportFormat; // 继承导出格式
        params.exportQuality = settings.exportQuality; // 继承导出质量
        int threads = settings.threads > 0 ? settings.threads : Math.max(2, Runtime.getRuntime().availableProcessors()); // 线程数
        if (settings.threads > 0) { // 用户指定线程
            System.setProperty("java.util.concurrent.ForkJoinPool.common.parallelism", String.valueOf(Math.max(1, settings.threads))); // 让引擎的并行流也用这个数
        } // 判断结束
        renderExecutor = Executors.newSingleThreadExecutor(); // 预览单线程
        ioExecutor = Executors.newFixedThreadPool(Math.max(1, threads)); // 重活线程池
        Window window = getWindow(); // 窗口
        window.setStatusBarColor(0xFF0B0E14); // 状态栏
        window.setNavigationBarColor(0xFF0B0E14); // 导航栏
        buildUi(); // 搭界面
        showTab(0); // 默认导入页
        XuLog.info("启动 XuVision Studio Android，线程 " + threads); // 记日志
    } // 创建结束

    /**
     * 生命周期：暂停时保存设置。
     */
    @Override
    protected void onPause() { // 徐某关门
        super.onPause(); // 基类
        if (settings != null) { // 有设置
            settings.theme = themeIndex(); // 主题
            settings.exportFormat = params.exportFormat; // 格式
            settings.exportQuality = params.exportQuality; // 质量
            settings.save(this); // 保存
        } // 判断结束
    } // 暂停结束

    /**
     * 生命周期：销毁时停线程。
     */
    @Override
    protected void onDestroy() { // 徐某熄灯
        super.onDestroy(); // 基类
        if (renderExecutor != null) renderExecutor.shutdownNow(); // 停预览
        if (ioExecutor != null) ioExecutor.shutdownNow(); // 停重活
    } // 销毁结束

    /**
     * 生命周期：返回键。
     */
    @Override
    public void onBackPressed() { // 返回
        if (previewView != null && previewView.isPickMode()) { // 吸管中
            previewView.setPickMode(false); // 先取消吸管
            return; // 不退出
        } // 判断结束
        super.onBackPressed(); // 正常返回
    } // 返回结束

    /**
     * 当前主题索引：按对象比对颜色近似，简化实现。
     */
    private int themeIndex() { // 主题索引
        for (int i = 0; i < 8; i++) { // 遍历
            if (XuTheme.byIndex(i).background == theme.background) { // 比背景色
                return i; // 命中
            } // 判断结束
        } // 循环结束
        return 1; // 兜底
    } // 索引结束

    /**
     * 搭建整座界面。
     */
    private void buildUi() { // 徐某的搭台
        building = true; // 开始搭建
        root = new LinearLayout(this); // 根
        root.setOrientation(LinearLayout.VERTICAL); // 纵向
        root.setBackgroundColor(theme.background); // 背景
        setContentView(root); // 挂上

        topBar = new LinearLayout(this); // 顶部
        topBar.setOrientation(LinearLayout.VERTICAL); // 纵向
        topBar.setPadding(XuTheme.dp(this, 12), XuTheme.dp(this, 8), XuTheme.dp(this, 12), XuTheme.dp(this, 6)); // 内边距
        topBar.setBackground(XuTheme.roundRect(theme.panel, XuTheme.dp(this, 0), theme.divider, 0)); // 顶栏底
        root.addView(topBar, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT)); // 加入

        LinearLayout titleRow = XuUi.row(this); // 标题行
        TextView title = new TextView(this); // 标题
        title.setText("光影工坊 XuVision Studio"); // 徐某的招牌
        title.setTextColor(theme.text); // 颜色
        title.setTextSize(18f); // 字号
        title.setTypeface(Typeface.DEFAULT_BOLD); // 粗体
        titleRow.addView(title, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f)); // 加入
        busyBar = new ProgressBar(this, null, android.R.attr.progressBarStyleSmall); // 小进度
        busyBar.setVisibility(View.INVISIBLE); // 默认藏
        titleRow.addView(busyBar, new LinearLayout.LayoutParams(XuTheme.dp(this, 22), XuTheme.dp(this, 22))); // 加入
        topBar.addView(titleRow); // 加入顶栏
        TextView subtitle = new TextView(this); // 副标题
        subtitle.setText("Android · 徐某 · 参数化非破坏暗房"); // 徐某的签名
        theme.styleHint(subtitle); // 样式
        topBar.addView(subtitle); // 加入

        HorizontalScrollView actions = new HorizontalScrollView(this); // 动作横滚
        actions.setHorizontalScrollBarEnabled(false); // 无滚动条
        LinearLayout actionRow = XuUi.row(this); // 动作行
        actionRow.setPadding(0, XuTheme.dp(this, 6), 0, 0); // 上间距
        actions.addView(actionRow); // 加入
        addAction(actionRow, "打开", v -> pickImage()); // 打开
        addAction(actionRow, "导出", v -> showExportDialog()); // 导出
        addAction(actionRow, "批处理", v -> showBatchDialog()); // 批量
        addAction(actionRow, "撤销", v -> undo()); // 撤销
        addAction(actionRow, "重做", v -> redo()); // 重做
        addAction(actionRow, "对比", v -> toggleCompare()); // 对比
        addAction(actionRow, "重置", v -> resetAll()); // 重置
        addAction(actionRow, "设置", v -> showSettings()); // 设置
        addAction(actionRow, "关于", v -> showAbout()); // 关于
        topBar.addView(actions, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT)); // 加入

        HorizontalScrollView tabScroll = new HorizontalScrollView(this); // 页签横滚
        tabScroll.setHorizontalScrollBarEnabled(false); // 无滚动条
        tabContainer = XuUi.row(this); // 页签行
        tabContainer.setPadding(XuTheme.dp(this, 8), XuTheme.dp(this, 4), XuTheme.dp(this, 8), XuTheme.dp(this, 4)); // 内边距
        tabScroll.addView(tabContainer); // 加入
        tabScroll.setBackgroundColor(theme.panelAlt); // 页签底
        root.addView(tabScroll, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT)); // 加入
        for (int i = 0; i < TAB_NAMES.length; i++) { // 建十个页签
            final int index = i; // 捕获
            TextView tab = new TextView(this); // 页签
            tab.setText(TAB_NAMES[i]); // 名字
            tab.setTextSize(13f); // 字号
            tab.setGravity(Gravity.CENTER); // 居中
            tab.setPadding(XuTheme.dp(this, 13), XuTheme.dp(this, 7), XuTheme.dp(this, 13), XuTheme.dp(this, 7)); // 内边距
            tab.setOnClickListener(v -> showTab(index)); // 点击
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT); // 布局
            lp.rightMargin = XuTheme.dp(this, 4); // 右间距
            tabContainer.addView(tab, lp); // 加入
            tabViews[i] = tab; // 记录
        } // 循环结束

        FrameLayout previewWrap = new FrameLayout(this); // 预览外框
        previewWrap.setPadding(XuTheme.dp(this, 8), XuTheme.dp(this, 4), XuTheme.dp(this, 8), 0); // 内边距
        previewView = new XuPreviewView(this); // 查看器
        previewView.setOnPickListener((nx, ny) -> pickWhiteBalance(nx, ny)); // 吸管回调
        previewView.setBackground(XuTheme.roundRect(0xFF06080B, XuTheme.dp(this, 10), theme.divider, 1)); // 圆角
        previewWrap.addView(previewView, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT)); // 填满
        LinearLayout.LayoutParams previewLp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 0.9f); // 权重
        previewLp.topMargin = XuTheme.dp(this, 4); // 上间距
        root.addView(previewWrap, previewLp); // 加入

        histogramRow = XuUi.row(this); // 直方图行
        histogramRow.setPadding(XuTheme.dp(this, 8), XuTheme.dp(this, 4), XuTheme.dp(this, 8), XuTheme.dp(this, 4)); // 内边距
        histogramView = new XuHistogramView(this); // 直方图
        histogramView.setTheme(theme); // 主题
        histogramRow.addView(histogramView, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.MATCH_PARENT, 1.35f)); // 加入
        histogramRow.addView(new View(this), new LinearLayout.LayoutParams(XuTheme.dp(this, 6), 1)); // 间隔
        TextView histLabel = new TextView(this); // 直方图说明
        histLabel.setText("RGB / 亮度\n直方图"); // 文字
        histLabel.setTextColor(theme.subtext); // 颜色
        histLabel.setTextSize(10f); // 字号
        histLabel.setGravity(Gravity.CENTER); // 居中
        histogramRow.addView(histLabel, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.MATCH_PARENT, 0.45f)); // 加入
        root.addView(histogramRow, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, XuTheme.dp(this, 74))); // 加入

        ScrollView paramsScroll = new ScrollView(this); // 参数滚动
        paramsScroll.setFillViewport(true); // 填满
        paramContainer = XuUi.column(this, theme); // 参数容器
        paramContainer.setPadding(XuTheme.dp(this, 12), XuTheme.dp(this, 2), XuTheme.dp(this, 12), XuTheme.dp(this, 18)); // 内边距
        paramsScroll.addView(paramContainer, new ScrollView.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT)); // 加入
        root.addView(paramsScroll, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1.25f)); // 加入

        LinearLayout statusBar = XuUi.row(this); // 状态栏
        statusBar.setPadding(XuTheme.dp(this, 12), XuTheme.dp(this, 4), XuTheme.dp(this, 12), XuTheme.dp(this, 6)); // 内边距
        statusBar.setBackgroundColor(theme.panel); // 底
        statusText = new TextView(this); // 状态文字
        theme.styleHint(statusText); // 样式
        statusText.setText("未载入图片 · 点“打开”开始"); // 初始
        statusBar.addView(statusText, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f)); // 加入
        root.addView(statusBar); // 加入
        building = false; // 搭建结束
        applyTabStyle(); // 刷新页签样式
    } // 搭台结束

    /**
     * 加一个顶部动作按钮。
     */
    private void addAction(LinearLayout parent, String text, View.OnClickListener click) { // 动作
        TextView view = new TextView(this); // 文字按钮
        view.setText(text); // 内容
        view.setTextColor(theme.text); // 颜色
        view.setTextSize(12f); // 字号
        view.setGravity(Gravity.CENTER); // 居中
        view.setPadding(XuTheme.dp(this, 10), XuTheme.dp(this, 6), XuTheme.dp(this, 10), XuTheme.dp(this, 6)); // 内边距
        view.setBackground(XuTheme.roundRect(theme.panelAlt, XuTheme.dp(this, 9), theme.divider, 1)); // 圆角
        view.setOnClickListener(click); // 点击
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT); // 布局
        lp.rightMargin = XuTheme.dp(this, 6); // 右间距
        parent.addView(view, lp); // 加入
    } // 动作结束

    /**
     * 页签样式刷新。
     */
    private void applyTabStyle() { // 样式
        for (int i = 0; i < tabViews.length; i++) { // 遍历
            TextView tab = tabViews[i]; // 取
            if (i == activeTab) { // 选中
                tab.setTextColor(0xFF10141B); // 深字
                tab.setTypeface(Typeface.DEFAULT_BOLD); // 粗体
                tab.setBackground(XuTheme.roundRect(theme.accent, XuTheme.dp(this, 9), theme.accent, 0)); // 实心
            } else { // 未选
                tab.setTextColor(theme.subtext); // 次色
                tab.setTypeface(Typeface.DEFAULT); // 常规
                tab.setBackground(XuTheme.roundRect(0x00000000, XuTheme.dp(this, 9), 0x00000000, 0)); // 透明
            } // 判断结束
        } // 循环结束
    } // 样式结束

    /**
     * 切换页签并重建参数面板。
     */
    private void showTab(int index) { // 换页
        activeTab = Math.max(0, Math.min(TAB_NAMES.length - 1, index)); // 钳制
        applyTabStyle(); // 刷新样式
        building = true; // 构建中
        paramContainer.removeAllViews(); // 清空
        curveView = null; // 旧曲线引用清掉
        switch (activeTab) { // 分派
            case 0:
                buildImportTab();
                break; // 导入
            case 1:
                buildQuickTab();
                break; // 快速
            case 2:
                buildFilmTab();
                break; // 胶片
            case 3:
                buildToneTab();
                break; // 明暗
            case 4:
                buildColorTab();
                break; // 颜色
            case 5:
                buildDetailTab();
                break; // 细节
            case 6:
                buildEffectTab();
                break; // 特效
            case 7:
                buildGeometryTab();
                break; // 几何
            case 8:
                buildVisionTab();
                break; // 视觉
            default:
                buildPresetTab();
                break; // 预设
        } // 分派结束
        building = false; // 构建结束
    } // 换页结束

    /**
     * 参数变更监听：拖动开始记快照，结束提交撤销。
     */
    private XuUi.ChangeListener change(final XuUi.Setter setter) { // 监听
        return new XuUi.ChangeListener() { // 匿名
            @Override
            public void onStart() {
                beginEdit();
            } // 开始

            @Override
            public void onValue(double value) { // 变化
                setter.set(value); // 写参数
                schedulePreview(); // 排队渲染
            } // 变化结束

            @Override
            public void onEnd() {
                endEdit();
            } // 结束
        }; // 返回
    } // 监听结束

    /**
     * 一次性编辑（开关/下拉/文字/颜色）。
     */
    private void applyEdit(Runnable action) { // 一次编辑
        if (building) { // 构建时回调
            return; // 忽略
        } // 判断结束
        beginEdit(); // 记快照
        action.run(); // 改参数
        endEdit(); // 提交
    } // 结束

    /**
     * 记录编辑前快照。
     */
    private void beginEdit() { // 开始
        if (pendingSnapshot == null) { // 还没有
            pendingSnapshot = params.clone(); // 深拷贝
        } // 判断结束
    } // 开始结束

    /**
     * 提交一次编辑。
     */
    private void endEdit() { // 结束
        if (pendingSnapshot != null) { // 有快照
            pushUndo(pendingSnapshot); // 入撤销栈
            pendingSnapshot = null; // 清空
        } // 判断结束
        schedulePreview(); // 重渲染
        updateStatus(); // 状态
    } // 结束

    /**
     * 入撤销栈。
     */
    private void pushUndo(XuParams snapshot) { // 入栈
        if (snapshot == null) { // 空
            return; // 忽略
        } // 判断结束
        undoStack.push(snapshot); // 压入
        while (undoStack.size() > Math.max(5, settings.undoLevels)) { // 限深
            undoStack.removeLast(); // 丢最老
        } // 循环结束
        redoStack.clear(); // 新编辑清空重做
    } // 入栈结束

    /**
     * 撤销。
     */
    private void undo() { // 撤销
        if (undoStack.isEmpty()) { // 空
            toast("没有可撤销的操作"); // 提示
            return; // 结束
        } // 判断结束
        redoStack.push(params.clone()); // 当前进重做
        params.copyFrom(undoStack.pop()); // 回退
        afterHistoryChange(); // 刷新
    } // 撤销结束

    /**
     * 重做。
     */
    private void redo() { // 重做
        if (redoStack.isEmpty()) { // 空
            toast("没有可重做的操作"); // 提示
            return; // 结束
        } // 判断结束
        undoStack.push(params.clone()); // 当前进撤销
        params.copyFrom(redoStack.pop()); // 前进
        afterHistoryChange(); // 刷新
    } // 重做结束

    /**
     * 历史变化后刷新界面与预览。
     */
    private void afterHistoryChange() { // 刷新
        XuParams keep = params.clone(); // 暂存
        showTab(activeTab); // 重建页签
        params.copyFrom(keep); // 还原（重建时可能读旧值）
        schedulePreview(); // 重渲染
        updateStatus(); // 状态
    } // 刷新结束

    /**
     * 全部重置。
     */
    private void resetAll() { // 重置
        beginEdit(); // 快照
        params.reset(); // 默认
        endEdit(); // 提交
        showTab(activeTab); // 重建
        toast("参数已重置"); // 提示
    } // 重置结束

    /**
     * 切换前后对比。
     */
    private void toggleCompare() { // 对比
        if (previewView == null) { // 没视图
            return; // 结束
        } // 判断结束
        compareFlag = !compareFlag; // 翻转标记
        previewView.setCompare(compareFlag); // 应用
        toast(compareFlag ? "对比：左原图 / 右效果" : "对比关闭"); // 提示
    } // 对比结束

    /**
     * 选择单张图片。
     */
    private void pickImage() { // 打开
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT); // 系统文件选择
        intent.addCategory(Intent.CATEGORY_OPENABLE); // 可选文件
        intent.setType("image/*"); // 图片
        intent.putExtra(Intent.EXTRA_MIME_TYPES, new String[]{"image/*", "application/octet-stream"}); // 兼容 RAW
        startActivityForResult(intent, REQ_OPEN); // 打开
    } // 打开结束

    /**
     * 选择图片水印。
     */
    private void pickWatermarkImage() { // 水印图
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT); // 选择
        intent.addCategory(Intent.CATEGORY_OPENABLE); // 可选
        intent.setType("image/*"); // 图片
        startActivityForResult(intent, REQ_WM); // 请求
    } // 水印结束

    /**
     * 处理选择结果。
     */
    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) { // 结果
        super.onActivityResult(requestCode, resultCode, data); // 基类
        if (resultCode != RESULT_OK || data == null) { // 取消
            return; // 结束
        } // 判断结束
        Uri uri = data.getData(); // 单张
        if (requestCode == REQ_OPEN && uri != null) { // 打开
            try {
                getContentResolver().takePersistableUriPermission(uri, Intent.FLAG_GRANT_READ_URI_PERMISSION);
            } catch (Exception ignored) {
            } // 持久读
            openImage(uri); // 载入
            return; // 结束
        } // 打开结束
        if (requestCode == REQ_WM && uri != null) { // 水印
            copyWatermarkToCache(uri); // 复制
            return; // 结束
        } // 水印结束
        if (requestCode == REQ_BATCH) { // 批量
            addBatchUris(data); // 收集
            return; // 结束
        } // 批量结束
        if (requestCode == REQ_PRESET_IMPORT && uri != null) { // 导入预设
            importPreset(uri); // 读入
            return; // 结束
        } // 导入结束
        if (requestCode == REQ_PRESET_EXPORT && uri != null) { // 导出预设
            exportPresetTo(uri); // 写出
            return; // 结束
        } // 导出结束
        if (requestCode == REQ_LUT_EXPORT && uri != null) { // 导出 LUT
            exportLutTo(uri); // 烘焙并写出
            return; // 结束
        } // LUT 结束
        if (requestCode == REQ_BATCH_FOLDER && uri != null) { // 批量文件夹
            addBatchFolder(uri); // 枚举图片
            return; // 结束
        } // 文件夹结束
    } // 结果结束

    /**
     * 载入一张图片。
     */
    private void openImage(final Uri uri) { // 载入
        setBusy(true, "解码图片…"); // 忙碌
        ioExecutor.execute(() -> { // 后台
            try { // 徐某用 try 兜住
                final XuBitmap image = decodeUri(uri); // 解码
                final String name = queryDisplayName(uri); // 文件名
                final String exif = isRawName(name) ? "EXIF：RAW（内嵌 JPEG 预览）" : readExifFromUri(uri); // 拍摄信息（RAW 不重复读大文件）
                handler.post(() -> { // 回主线程
                    sourceFull = image; // 原图
                    currentUri = uri; // 记录
                    currentName = name; // 记录
                    currentExif = exif; // 记录 EXIF
                    sourcePreview = null; // 先清
                    originalPreviewBitmap = null; // 先清
                    setBusy(true, "生成预览…"); // 继续忙
                    ioExecutor.execute(() -> { // 再后台缩
                        try { // 徐某用 try 护住缩放
                            final XuBitmap preview = image.fitPreview(Math.max(640, settings.previewEdge)); // 缩放
                            final Bitmap original = preview.toBitmap(); // 原图预览
                            handler.post(() -> { // 回主
                                sourcePreview = preview; // 记录
                                originalPreviewBitmap = original; // 记录
                                settings.pushRecent(uri.toString()); // 最近
                                settings.save(this); // 存
                                setBusy(false, null); // 停忙
                                showTab(activeTab); // 刷新导入信息
                                schedulePreview(); // 渲染
                                toast("已载入 " + name + "（" + image.width + "×" + image.height + "）"); // 提示
                                XuLog.info("打开图片 " + uri + " 尺寸 " + image.width + "x" + image.height); // 日志
                            }); // 回主结束
                        } catch (Throwable ex) { // 缩放失败
                            XuLog.error("生成预览失败", ex); // 日志
                            handler.post(() -> {
                                setBusy(false, null);
                                toast("生成预览失败：" + ex.getMessage());
                            }); // 提示
                        } // 异常结束
                    }); // 缩放结束
                }); // 回主结束
            } catch (Throwable ex) { // 失败
                XuLog.error("打开图片失败", ex); // 日志
                handler.post(() -> {
                    setBusy(false, null);
                    toast("打开失败：" + ex.getMessage());
                }); // 提示
            } // 异常结束
        }); // 后台结束
    } // 载入结束

    /**
     * 解码 URI：常规位图 → RAW 内嵌 JPEG → EXIF 方向。
     */
    private XuBitmap decodeUri(Uri uri) throws Exception { // 解码
        byte[] bytes; // 全部字节
        try (InputStream in = getContentResolver().openInputStream(uri)) { // 打开流
            if (in == null) throw new Exception("无法读取文件"); // 防空
            bytes = XuRaw.readAll(in); // 读完
        } // 流关闭
        BitmapFactory.Options bounds = new BitmapFactory.Options(); // 尺寸探测
        bounds.inJustDecodeBounds = true; // 只读尺寸
        BitmapFactory.decodeByteArray(bytes, 0, bytes.length, bounds); // 探测
        int sample = 1; // 采样
        while (bounds.outWidth > 0 && bounds.outHeight > 0 && (long) (bounds.outWidth / sample) * (bounds.outHeight / sample) > 16000000L) { // 限 16MP，手机内存更稳
            sample *= 2; // 加倍
        } // 循环结束
        BitmapFactory.Options options = new BitmapFactory.Options(); // 解码参数
        options.inSampleSize = sample; // 采样
        options.inPreferredConfig = Bitmap.Config.ARGB_8888; // 32 位
        Bitmap bitmap = BitmapFactory.decodeByteArray(bytes, 0, bytes.length, options); // 常规解码
        if (bitmap == null) { // RAW 兜底
            byte[] jpeg = XuRaw.largestJpeg(bytes); // 找内嵌
            if (jpeg != null) { // 找到
                bitmap = BitmapFactory.decodeByteArray(jpeg, 0, jpeg.length); // 解码
            } // 判断结束
        } // 判断结束
        if (bitmap == null) { // 还失败
            throw new Exception("无法解码（RAW 也未能提取内嵌 JPEG）"); // 报错
        } // 判断结束
        XuBitmap result = XuBitmap.fromBitmap(bitmap); // 转容器
        int orientation = readExifOrientation(bytes); // 读方向
        if (orientation != ExifInterface.ORIENTATION_NORMAL && orientation != ExifInterface.ORIENTATION_UNDEFINED) { // 需要转
            result = applyOrientation(result, orientation); // 应用
        } // 判断结束
        return result; // 返回
    } // 解码结束

    /**
     * 从 URI 单独读一份 EXIF 摘要，供单张打开时展示。
     */
    private String readExifFromUri(Uri uri) { // 从 URI 读 EXIF
        try (InputStream in = getContentResolver().openInputStream(uri)) { // 打开
            if (in == null) return "EXIF：无"; // 防空
            return readExifSummary(XuRaw.readAll(in)); // 读字节再解析
        } catch (Exception ex) { // 失败
            return "EXIF：无"; // 兜底
        } // 异常结束
    } // 结束

    /**
     * 读一份简明的 EXIF 摘要，失败返回“无”。
     */
    private String readExifSummary(byte[] bytes) { // EXIF 摘要
        try { // 徐某用 try 兜住
            ExifInterface exif = new ExifInterface(new ByteArrayInputStream(bytes)); // 从内存读
            String make = exif.getAttribute(ExifInterface.TAG_MAKE); // 厂商
            String model = exif.getAttribute(ExifInterface.TAG_MODEL); // 机型
            String iso = exif.getAttribute(ExifInterface.TAG_ISO_SPEED_RATINGS); // ISO
            String fnum = exif.getAttribute(ExifInterface.TAG_F_NUMBER); // 光圈
            String exposure = exif.getAttribute(ExifInterface.TAG_EXPOSURE_TIME); // 快门
            String focal = exif.getAttribute(ExifInterface.TAG_FOCAL_LENGTH); // 焦距
            String date = exif.getAttribute(ExifInterface.TAG_DATETIME_ORIGINAL); // 时间
            StringBuilder sb = new StringBuilder(); // 拼接
            if (make != null || model != null)
                sb.append("相机:").append(make == null ? "" : make).append(' ').append(model == null ? "" : model); // 机身
            if (iso != null) sb.append(" · ISO").append(iso); // ISO
            if (fnum != null) sb.append(" · f/").append(fnum); // 光圈
            if (exposure != null) sb.append(" · ").append(exposure).append("s"); // 快门
            if (focal != null) sb.append(" · ").append(focal).append("mm"); // 焦距
            if (date != null) sb.append(" · ").append(date); // 时间
            return sb.length() == 0 ? "EXIF：无" : "EXIF：" + sb; // 返回
        } catch (Exception ex) { // 没有 EXIF
            return "EXIF：无"; // 兜底
        } // 异常结束
    } // 摘要结束

    /**
     * 读 EXIF 方向，失败返回 normal。
     */
    private int readExifOrientation(byte[] bytes) { // 方向
        try { // 徐某用 try 兜住
            ExifInterface exif = new ExifInterface(new ByteArrayInputStream(bytes)); // 从内存读
            return exif.getAttributeInt(ExifInterface.TAG_ORIENTATION, ExifInterface.ORIENTATION_NORMAL); // 取
        } catch (Exception ex) { // 没有 EXIF
            return ExifInterface.ORIENTATION_NORMAL; // 正常
        } // 异常结束
    } // 方向结束

    /**
     * 应用 EXIF 方向。
     */
    private XuBitmap applyOrientation(XuBitmap image, int orientation) { // 应用方向
        switch (orientation) { // 分派
            case ExifInterface.ORIENTATION_FLIP_HORIZONTAL:
                return image.flip(true, false); // 水平翻
            case ExifInterface.ORIENTATION_ROTATE_180:
                return image.rotateQuarter(2); // 180
            case ExifInterface.ORIENTATION_FLIP_VERTICAL:
                return image.flip(false, true); // 垂直翻
            case ExifInterface.ORIENTATION_TRANSPOSE:
                return image.rotateQuarter(1).flip(true, false); // 转置
            case ExifInterface.ORIENTATION_ROTATE_90:
                return image.rotateQuarter(1); // 90
            case ExifInterface.ORIENTATION_TRANSVERSE:
                return image.rotateQuarter(3).flip(true, false); // 反转置
            case ExifInterface.ORIENTATION_ROTATE_270:
                return image.rotateQuarter(3); // 270
            default:
                return image; // 正常
        } // 分派结束
    } // 方向应用结束

    /**
     * 取显示名。
     */
    private String queryDisplayName(Uri uri) { // 文件名
        try (android.database.Cursor c = getContentResolver().query(uri, null, null, null, null)) { // 查询
            if (c != null && c.moveToFirst()) { // 有结果
                int idx = c.getColumnIndex(android.provider.OpenableColumns.DISPLAY_NAME); // 列
                if (idx >= 0) { // 有该列
                    String name = c.getString(idx); // 取值
                    if (name != null && !name.isEmpty()) return name; // 返回
                } // 判断结束
            } // 判断结束
        } catch (Exception ignored) {
        } // 忽略
        return XuEnv.displayName(uri.toString()); // 兜底
    } // 文件名结束

    /**
     * 渲染当前预览。
     */
    private void schedulePreview() { // 排队
        if (sourcePreview == null) { // 没图
            updateStatus(); // 只刷状态
            return; // 结束
        } // 判断结束
        final int generation = ++renderGeneration; // 新一代
        handler.postDelayed(() -> { // 防抖
            if (generation != renderGeneration) { // 已被更新
                return; // 丢弃
            } // 判断结束
            renderPreviewNow(generation); // 渲染
        }, 160); // 160ms
    } // 排队结束

    /**
     * 立刻渲染预览。
     */
    private void renderPreviewNow(final int generation) { // 渲染
        final XuBitmap base = sourcePreview; // 固定源
        if (base == null) { // 没源
            return; // 结束
        } // 判断结束
        final XuParams snapshot = params.clone(); // 固定参数
        setBusy(true, "渲染预览…"); // 忙
        renderExecutor.execute(() -> { // 后台
            long start = System.currentTimeMillis(); // 计时
            try { // 徐某用 try
                XuEngine.RenderResult result = XuEngine.renderPipeline(base.copy(), snapshot); // 跑管线
                Bitmap bitmap = result.image.toBitmap(); // 转位图
                XuImageOps.Histogram hg = XuImageOps.histogram(result.image); // 直方图
                long elapsed = System.currentTimeMillis() - start; // 耗时
                handler.post(() -> { // 回主线程
                    if (generation != renderGeneration) { // 过期
                        return; // 丢弃
                    } // 判断结束
                    lastPreviewBitmap = bitmap; // 记录
                    lastHistogram = hg; // 记录
                    lastFace = result.face; // 记录
                    lastRenderMs = elapsed; // 记录
                    previewView.setImage(bitmap, originalPreviewBitmap); // 显示
                    previewView.setFaceRect(result.face); // 人脸框
                    histogramView.setHistogram(hg); // 直方图
                    setBusy(false, null); // 停忙
                    updateStatus(); // 状态
                }); // 回主结束
            } catch (Throwable ex) { // 失败
                XuLog.error("预览渲染失败", ex); // 日志
                handler.post(() -> {
                    setBusy(false, null);
                    updateStatus();
                    toast("渲染失败：" + ex.getMessage());
                }); // 提示
            } // 异常结束
        }); // 后台结束
    } // 渲染结束

    /**
     * 取白平衡吸管。
     */
    private void pickWhiteBalance(float nx, float ny) { // 吸管
        if (sourcePreview == null) { // 没图
            return; // 结束
        } // 判断结束
        int cx = XuMath.clampInt((int) (nx * sourcePreview.width), 0, sourcePreview.width - 1); // 中心 x
        int cy = XuMath.clampInt((int) (ny * sourcePreview.height), 0, sourcePreview.height - 1); // 中心 y
        int radius = Math.max(4, Math.min(sourcePreview.width, sourcePreview.height) / 100); // 采样半径
        XuBitmap patch = sourcePreview.crop(cx - radius, cy - radius, radius * 2, radius * 2); // 取小块
        double[] gains = XuImageOps.estimateGrayWorld(patch); // 灰世界增益
        beginEdit(); // 快照
        params.wbEnabled = true; // 开启白平衡
        params.wbShiftR = XuMath.clamp((gains[0] - 1) * 100, -100, 100); // 红偏移
        params.wbShiftG = XuMath.clamp((gains[1] - 1) * 100, -100, 100); // 绿偏移
        params.wbShiftB = XuMath.clamp((gains[2] - 1) * 100, -100, 100); // 蓝偏移
        endEdit(); // 提交
        previewView.setPickMode(false); // 退出吸管
        showTab(activeTab); // 刷新数值
        toast("已按取样点校正白平衡"); // 提示
    } // 吸管结束

    /**
     * 刷新状态栏。
     */
    private void updateStatus() { // 状态
        if (statusText == null) { // 还没建
            return; // 结束
        } // 判断结束
        if (sourceFull == null) { // 没图
            statusText.setText("未载入图片 · 点“打开”开始 · 线程 " + Runtime.getRuntime().availableProcessors()); // 提示
            return; // 结束
        } // 判断结束
        int previewW = sourcePreview == null ? 0 : sourcePreview.width; // 预览宽
        int previewH = sourcePreview == null ? 0 : sourcePreview.height; // 预览高
        String face = lastFace == null ? "无" : "有"; // 人脸
        statusText.setText(String.format(Locale.ROOT, "%d×%d · 预览 %d×%d · %d ms · 线程 %d · 人脸:%s · %s",
                sourceFull.width, sourceFull.height, previewW, previewH, lastRenderMs,
                Runtime.getRuntime().availableProcessors(), face, TAB_NAMES[activeTab])); // 一行
    } // 状态结束

    /**
     * 忙状态。
     */
    private void setBusy(final boolean busy, final String message) { // 忙碌
        handler.post(() -> { // 主线程
            if (busyBar != null) busyBar.setVisibility(busy ? View.VISIBLE : View.INVISIBLE); // 进度
            if (busy && message != null && statusText != null) statusText.setText(message); // 文字
            if (!busy) updateStatus(); // 恢复
        }); // 主线程结束
    } // 忙碌结束

    // ==================== 页签：导入 ====================

    /**
     * 吐司。
     */
    private void toast(String text) { // 提示
        Toast.makeText(this, text, Toast.LENGTH_SHORT).show(); // 弹出
    } // 提示结束

    /**
     * 导入页：文件、水印、导出、最近。
     */
    private void buildImportTab() { // 导入
        XuUi.section(this, theme, paramContainer, "图像"); // 分组
        final TextView info = XuUi.hint(this, theme, paramContainer, sourceFull == null
                ? "尚未载入图片。支持 JPG/PNG/BMP/GIF/TIF/WEBP；RAW 会自动提取内嵌最大 JPEG。"
                : ("当前：" + currentName + "\n尺寸：" + sourceFull.width + " × " + sourceFull.height + "\n" + currentExif)); // 信息
        info.setTextColor(theme.text); // 主色
        XuUi.primaryButton(this, theme, paramContainer, "打开图片", v -> pickImage()); // 打开
        XuUi.button(this, theme, paramContainer, "载入最近", v -> showRecentDialog()); // 最近

        XuUi.section(this, theme, paramContainer, "水印"); // 水印
        XuUi.check(this, theme, paramContainer, "启用水印", params.wmEnabled, v -> applyEdit(() -> params.wmEnabled = v > 0.5)); // 开关
        XuUi.textInput(this, theme, paramContainer, "文字", params.wmText, v -> applyEdit(() -> params.wmText = v)); // 文字
        List<String> fonts = new ArrayList<>(); // 字体表
        fonts.add("Microsoft YaHei");
        fonts.add("sans-serif");
        fonts.add("serif");
        fonts.add("monospace"); // 四种
        XuUi.spinner(this, theme, paramContainer, "字体", fonts, Math.max(0, fonts.indexOf(params.wmFontFamily)),
                v -> applyEdit(() -> params.wmFontFamily = fonts.get((int) v))); // 字体
        XuUi.slider(this, theme, paramContainer, "字号（短边%）", 1, 30, 0.5, params.wmSize, "%", false, change(v -> params.wmSize = v)); // 字号
        XuUi.slider(this, theme, paramContainer, "不透明度", 0, 100, 1, params.wmOpacity, "%", true, change(v -> params.wmOpacity = v)); // 透明
        List<String> positions = new ArrayList<>(); // 位置表
        positions.add("左上");
        positions.add("上中");
        positions.add("右上");
        positions.add("左中");
        positions.add("正中"); // 前五
        positions.add("右中");
        positions.add("左下");
        positions.add("下中");
        positions.add("右下"); // 后四
        XuUi.spinner(this, theme, paramContainer, "位置", positions, Math.max(0, Math.min(8, params.wmPosition)),
                v -> applyEdit(() -> params.wmPosition = (int) v)); // 位置
        XuUi.slider(this, theme, paramContainer, "旋转", -90, 90, 1, params.wmRotation, "°", true, change(v -> params.wmRotation = v)); // 旋转
        XuUi.slider(this, theme, paramContainer, "边距", 0, 20, 0.5, params.wmMargin, "%", false, change(v -> params.wmMargin = v)); // 边距
        XuUi.check(this, theme, paramContainer, "平铺（文字）", params.wmTile, v -> applyEdit(() -> params.wmTile = v > 0.5)); // 平铺
        XuUi.colorInput(this, theme, paramContainer, "水印颜色", params.wmColor, v -> applyEdit(() -> params.wmColor = v)); // 颜色
        XuUi.button(this, theme, paramContainer, "选择图片水印", v -> pickWatermarkImage()); // 图片水印
        XuUi.hint(this, theme, paramContainer, params.wmImagePath == null || params.wmImagePath.isEmpty()
                ? "图片水印：未选择" : ("图片水印：" + XuEnv.displayName(params.wmImagePath))); // 路径
        XuUi.slider(this, theme, paramContainer, "图片水印宽度", 2, 60, 1, params.wmImageScale, "%", true, change(v -> params.wmImageScale = v)); // 图片比例

        XuUi.section(this, theme, paramContainer, "导出"); // 导出
        List<String> formats = new ArrayList<>(); // 格式表
        formats.add("jpg");
        formats.add("png");
        formats.add("bmp");
        formats.add("tif");
        formats.add("ico"); // 五种
        XuUi.spinner(this, theme, paramContainer, "格式", formats, Math.max(0, formats.indexOf(params.exportFormat)),
                v -> applyEdit(() -> params.exportFormat = formats.get((int) v))); // 格式
        XuUi.slider(this, theme, paramContainer, "JPEG 质量", 1, 100, 1, params.exportQuality, "", true, change(v -> params.exportQuality = (int) Math.round(v))); // 质量
        XuUi.textInput(this, theme, paramContainer, "文件名模板", params.exportFileNamePattern, v -> applyEdit(() -> params.exportFileNamePattern = v)); // 模板
        XuUi.check(this, theme, paramContainer, "保留元数据（JPEG EXIF）", params.exportKeepMetadata, v -> applyEdit(() -> params.exportKeepMetadata = v > 0.5)); // 元数据
        XuUi.hint(this, theme, paramContainer, "模板支持 %name% %film% %paper% %date% %time% %index%"); // 提示
        XuUi.primaryButton(this, theme, paramContainer, "导出到相册", v -> exportCurrent(false)); // 导出
        XuUi.button(this, theme, paramContainer, "导出 16 位 TIFF", v -> exportCurrent(true)); // 16 位

        if (!settings.recent.isEmpty()) { // 有最近
            XuUi.section(this, theme, paramContainer, "最近文件"); // 分组
            int count = 0; // 计数
            for (final String recent : settings.recent) { // 遍历
                if (count++ >= 5) break; // 最多五条
                XuUi.button(this, theme, paramContainer, XuEnv.displayName(recent), v -> { // 按钮
                    try {
                        openImage(Uri.parse(recent));
                    } catch (Exception ex) {
                        toast("无法打开最近文件");
                    } // 打开
                }); // 按钮结束
            } // 循环结束
        } // 判断结束
    } // 导入结束

    // ==================== 页签：快速 ====================

    /**
     * 最近文件对话框（比按钮列表更省空间）。
     */
    private void showRecentDialog() { // 最近
        if (settings.recent.isEmpty()) { // 空
            toast("还没有最近文件"); // 提示
            return; // 结束
        } // 判断结束
        final String[] items = settings.recent.toArray(new String[0]); // 数组
        new AlertDialog.Builder(this).setTitle("最近文件").setItems(items, (dialog, which) -> openImage(Uri.parse(items[which]))) // 列表
                .setNegativeButton("关闭", null).show(); // 关闭
    } // 最近结束

    // ==================== 页签：胶片 ====================

    /**
     * 快速页：最常用的影调与颜色。
     */
    private void buildQuickTab() { // 快速
        XuUi.section(this, theme, paramContainer, "影调"); // 分组
        XuUi.slider(this, theme, paramContainer, "曝光 EV", -5, 5, 0.05, params.exposure, "", false, change(v -> params.exposure = v)); // 曝光
        XuUi.slider(this, theme, paramContainer, "对比度", -100, 100, 1, params.contrast, "", true, change(v -> params.contrast = v)); // 对比
        XuUi.slider(this, theme, paramContainer, "高光", -100, 100, 1, params.highlights, "", true, change(v -> params.highlights = v)); // 高光
        XuUi.slider(this, theme, paramContainer, "阴影", -100, 100, 1, params.shadows, "", true, change(v -> params.shadows = v)); // 阴影
        XuUi.slider(this, theme, paramContainer, "白色色阶", -100, 100, 1, params.whites, "", true, change(v -> params.whites = v)); // 白阶
        XuUi.slider(this, theme, paramContainer, "黑色色阶", -100, 100, 1, params.blacks, "", true, change(v -> params.blacks = v)); // 黑阶
        XuUi.slider(this, theme, paramContainer, "亮度", -100, 100, 1, params.brightness, "", true, change(v -> params.brightness = v)); // 亮度
        XuUi.section(this, theme, paramContainer, "颜色与细节"); // 分组
        XuUi.slider(this, theme, paramContainer, "饱和度", -100, 100, 1, params.saturation, "", true, change(v -> params.saturation = v)); // 饱和
        XuUi.slider(this, theme, paramContainer, "自然饱和度", -100, 100, 1, params.vibrance, "", true, change(v -> params.vibrance = v)); // 自然饱和
        XuUi.slider(this, theme, paramContainer, "清晰度", -100, 100, 1, params.clarity, "", true, change(v -> params.clarity = v)); // 清晰度
        XuUi.slider(this, theme, paramContainer, "去雾", -100, 100, 1, params.dehaze, "", true, change(v -> params.dehaze = v)); // 去雾
        XuUi.section(this, theme, paramContainer, "自动"); // 分组
        XuUi.button(this, theme, paramContainer, "自动白平衡（灰世界）", v -> { // 自动白平衡
            if (sourcePreview == null) {
                toast("先打开图片");
                return;
            } // 防空
            double[] gains = XuImageOps.estimateGrayWorld(sourcePreview); // 估计
            applyEdit(() -> {
                params.wbEnabled = true;
                params.wbShiftR = XuMath.clamp((gains[0] - 1) * 100, -100, 100); // 红
                params.wbShiftG = XuMath.clamp((gains[1] - 1) * 100, -100, 100); // 绿
                params.wbShiftB = XuMath.clamp((gains[2] - 1) * 100, -100, 100);
            }); // 蓝
            showTab(activeTab); // 刷新
        }); // 白平衡结束
        XuUi.button(this, theme, paramContainer, "自动曝光", v -> { // 自动曝光
            if (sourcePreview == null) {
                toast("先打开图片");
                return;
            } // 防空
            double ev = XuImageOps.estimateAutoExposureEv(sourcePreview); // 估计
            applyEdit(() -> params.exposure = XuMath.clamp(ev, -3, 3)); // 写入
            showTab(activeTab); // 刷新
        }); // 曝光结束
    } // 快速结束

    // ==================== 页签：明暗 ====================

    /**
     * 胶片页：15 胶片 + 7 相纸 + 空间效果。
     */
    private void buildFilmTab() { // 胶片
        final List<XuFilm.FilmProfile> films = XuFilm.films(); // 胶片表
        List<String> filmNames = new ArrayList<>(); // 名称
        int filmIndex = 0; // 选中
        for (int i = 0; i < films.size(); i++) { // 遍历
            filmNames.add(films.get(i).nameZh); // 中文名
            if (films.get(i).id.equals(params.filmStock)) filmIndex = i; // 定位
        } // 循环结束
        XuUi.section(this, theme, paramContainer, "胶片模拟"); // 分组
        XuUi.spinner(this, theme, paramContainer, "胶片", filmNames, filmIndex, v -> applyEdit(() -> params.filmStock = films.get((int) v).id)); // 胶片
        XuUi.slider(this, theme, paramContainer, "强度", 0, 1, 0.01, params.filmStrength, "", false, change(v -> params.filmStrength = v)); // 强度
        XuUi.slider(this, theme, paramContainer, "胶片曝光", -3, 3, 0.05, params.filmExposure, "EV", false, change(v -> params.filmExposure = v)); // 曝光
        XuUi.check(this, theme, paramContainer, "自动测光", params.autoExposure, v -> applyEdit(() -> params.autoExposure = v > 0.5)); // 自动
        final List<XuFilm.PrintProfile> prints = XuFilm.prints(); // 相纸表
        List<String> printNames = new ArrayList<>(); // 名称
        int printIndex = 0; // 选中
        for (int i = 0; i < prints.size(); i++) { // 遍历
            printNames.add(prints.get(i).nameZh); // 中文名
            if (prints.get(i).id.equals(params.printStock)) printIndex = i; // 定位
        } // 循环结束
        XuUi.spinner(this, theme, paramContainer, "相纸", printNames, printIndex, v -> applyEdit(() -> params.printStock = prints.get((int) v).id)); // 相纸
        XuUi.slider(this, theme, paramContainer, "放大曝光", -3, 3, 0.05, params.printExposure, "EV", false, change(v -> params.printExposure = v)); // 放大
        XuUi.slider(this, theme, paramContainer, "黄滤镜 Y", -100, 100, 1, params.printY, "", true, change(v -> params.printY = v)); // 黄
        XuUi.slider(this, theme, paramContainer, "洋红滤镜 M", -100, 100, 1, params.printM, "", true, change(v -> params.printM = v)); // 洋红
        XuUi.slider(this, theme, paramContainer, "预闪", 0, 100, 1, params.preflash, "", true, change(v -> params.preflash = v)); // 预闪
        XuUi.check(this, theme, paramContainer, "EDR 扩展动态范围", params.edrEnabled, v -> applyEdit(() -> params.edrEnabled = v > 0.5)); // EDR

        XuUi.section(this, theme, paramContainer, "颗粒"); // 颗粒
        XuUi.check(this, theme, paramContainer, "启用颗粒", params.grainEnabled, v -> applyEdit(() -> params.grainEnabled = v > 0.5)); // 开关
        XuUi.slider(this, theme, paramContainer, "颗粒强度", 0, 100, 1, params.grainAmount, "", true, change(v -> params.grainAmount = v)); // 强度
        XuUi.slider(this, theme, paramContainer, "颗粒大小", 0.5, 3, 0.05, params.grainSize, "", false, change(v -> params.grainSize = v)); // 大小
        XuUi.slider(this, theme, paramContainer, "颗粒粗糙度", 0, 100, 1, params.grainRoughness, "", true, change(v -> params.grainRoughness = v)); // 粗糙
        XuUi.slider(this, theme, paramContainer, "彩色颗粒比例", 0, 100, 1, params.grainColor, "", true, change(v -> params.grainColor = v)); // 彩色
        XuUi.section(this, theme, paramContainer, "光晕 / 眩光 / 柔光镜"); // 空间
        XuUi.check(this, theme, paramContainer, "光晕 Halation", params.halationEnabled, v -> applyEdit(() -> params.halationEnabled = v > 0.5)); // 光晕
        XuUi.slider(this, theme, paramContainer, "光晕强度", 0, 100, 1, params.halationAmount, "", true, change(v -> params.halationAmount = v)); // 强度
        XuUi.slider(this, theme, paramContainer, "光晕范围", 0.2, 3, 0.05, params.halationScale, "", false, change(v -> params.halationScale = v)); // 范围
        XuUi.slider(this, theme, paramContainer, "高光保护", 0, 10, 0.1, params.halationProtect, "EV", false, change(v -> params.halationProtect = v)); // 保护
        XuUi.check(this, theme, paramContainer, "眩光 Glare", params.glareEnabled, v -> applyEdit(() -> params.glareEnabled = v > 0.5)); // 眩光
        XuUi.slider(this, theme, paramContainer, "眩光强度", 0, 100, 1, params.glareAmount, "", true, change(v -> params.glareAmount = v)); // 强度
        XuUi.slider(this, theme, paramContainer, "眩光阈值", 0, 100, 1, params.glareThreshold, "", true, change(v -> params.glareThreshold = v)); // 阈值
        XuUi.check(this, theme, paramContainer, "柔光镜", params.diffusionEnabled, v -> applyEdit(() -> params.diffusionEnabled = v > 0.5)); // 柔光
        List<String> diffusions = new ArrayList<>(); // 类型
        diffusions.add("黑柔");
        diffusions.add("白柔");
        diffusions.add("珠光"); // 三种
        XuUi.spinner(this, theme, paramContainer, "柔光类型", diffusions, Math.max(0, Math.min(2, params.diffusionType)),
                v -> applyEdit(() -> params.diffusionType = (int) v)); // 类型
        XuUi.slider(this, theme, paramContainer, "柔光强度", 0, 100, 1, params.diffusionStrength, "", true, change(v -> params.diffusionStrength = v)); // 强度
        XuUi.section(this, theme, paramContainer, "宽容度 / 对比遮罩 / 镜头"); // 其它
        XuUi.check(this, theme, paramContainer, "场景宽容度", params.sceneLatitudeEnabled, v -> applyEdit(() -> params.sceneLatitudeEnabled = v > 0.5)); // 宽容度
        XuUi.slider(this, theme, paramContainer, "高光容纳", 0, 100, 1, params.sceneHighRoom, "", true, change(v -> params.sceneHighRoom = v)); // 高
        XuUi.slider(this, theme, paramContainer, "阴影容纳", 0, 100, 1, params.sceneShadowRoom, "", true, change(v -> params.sceneShadowRoom = v)); // 低
        XuUi.slider(this, theme, paramContainer, "过渡柔和", 0, 5, 0.1, params.sceneRolloff, "", false, change(v -> params.sceneRolloff = v)); // 过渡
        XuUi.check(this, theme, paramContainer, "对比遮罩", params.contrastMaskEnabled, v -> applyEdit(() -> params.contrastMaskEnabled = v > 0.5)); // 遮罩
        XuUi.slider(this, theme, paramContainer, "遮罩高光", -100, 100, 1, params.contrastMaskHighlights, "", true, change(v -> params.contrastMaskHighlights = v)); // 高
        XuUi.slider(this, theme, paramContainer, "遮罩阴影", -100, 100, 1, params.contrastMaskShadows, "", true, change(v -> params.contrastMaskShadows = v)); // 低
        XuUi.slider(this, theme, paramContainer, "镜头柔化", 0, 100, 1, params.lensBlur, "", true, change(v -> params.lensBlur = v)); // 镜头
        XuUi.check(this, theme, paramContainer, "暗角", params.vignetteEnabled, v -> applyEdit(() -> params.vignetteEnabled = v > 0.5)); // 暗角
        XuUi.slider(this, theme, paramContainer, "暗角强度", -100, 100, 1, params.vignetteAmount, "", true, change(v -> params.vignetteAmount = v)); // 强度
        XuUi.slider(this, theme, paramContainer, "暗角中心", 0, 100, 1, params.vignetteMidpoint, "", true, change(v -> params.vignetteMidpoint = v)); // 中心
        XuUi.slider(this, theme, paramContainer, "暗角羽化", 0, 100, 1, params.vignetteFeather, "", true, change(v -> params.vignetteFeather = v)); // 羽化
    } // 胶片结束

    // ==================== 页签：颜色 ====================

    /**
     * 明暗页：曝光/对比/曲线。
     */
    private void buildToneTab() { // 明暗
        XuUi.section(this, theme, paramContainer, "曝光与对比"); // 分组
        XuUi.slider(this, theme, paramContainer, "曝光 EV", -5, 5, 0.05, params.exposure, "", false, change(v -> params.exposure = v)); // 曝光
        XuUi.slider(this, theme, paramContainer, "对比度", -100, 100, 1, params.contrast, "", true, change(v -> params.contrast = v)); // 对比
        XuUi.slider(this, theme, paramContainer, "亮度", -100, 100, 1, params.brightness, "", true, change(v -> params.brightness = v)); // 亮度
        XuUi.slider(this, theme, paramContainer, "高光", -100, 100, 1, params.highlights, "", true, change(v -> params.highlights = v)); // 高光
        XuUi.slider(this, theme, paramContainer, "阴影", -100, 100, 1, params.shadows, "", true, change(v -> params.shadows = v)); // 阴影
        XuUi.slider(this, theme, paramContainer, "白色色阶", -100, 100, 1, params.whites, "", true, change(v -> params.whites = v)); // 白阶
        XuUi.slider(this, theme, paramContainer, "黑色色阶", -100, 100, 1, params.blacks, "", true, change(v -> params.blacks = v)); // 黑阶
        XuUi.section(this, theme, paramContainer, "黑白场与伽马"); // 分组
        XuUi.slider(this, theme, paramContainer, "输入黑场", 0, 0.5, 0.005, params.blackPoint, "", false, change(v -> params.blackPoint = v)); // 黑场
        XuUi.slider(this, theme, paramContainer, "输入白场", 0.5, 1, 0.005, params.whitePoint, "", false, change(v -> params.whitePoint = v)); // 白场
        XuUi.slider(this, theme, paramContainer, "伽马", 0.1, 3, 0.01, params.gamma, "", false, change(v -> params.gamma = v)); // 伽马
        XuUi.section(this, theme, paramContainer, "曲线（RGB / 红 / 绿 / 蓝）"); // 曲线
        XuUi.check(this, theme, paramContainer, "启用曲线", params.curve.enabled, v -> applyEdit(() -> params.curve.enabled = v > 0.5)); // 开关
        List<String> channels = new ArrayList<>(); // 通道
        channels.add("RGB 主");
        channels.add("红");
        channels.add("绿");
        channels.add("蓝"); // 四种
        XuUi.spinner(this, theme, paramContainer, "编辑通道", channels, 0, v -> { // 通道
            if (curveView != null) curveView.setChannel((int) v); // 切通道
        }); // 通道结束
        curveView = new XuCurveView(this); // 新曲线板
        curveView.setTheme(theme); // 主题
        curveView.setParams(params); // 参数
        curveView.setChannel(0); // 主曲线
        curveSnapshot = params.clone(); // 基准
        curveView.setOnCurveChanged(() -> { // 变化
            if (curveSnapshot != null) pushUndo(curveSnapshot); // 记上一版
            curveSnapshot = params.clone(); // 更新基准
            schedulePreview(); // 渲染
        }); // 回调结束
        LinearLayout.LayoutParams curveLp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, XuTheme.dp(this, 190)); // 高度
        curveLp.topMargin = XuTheme.dp(this, 4); // 上间距
        paramContainer.addView(curveView, curveLp); // 加入
        XuUi.hint(this, theme, paramContainer, "左键拖动控制点，空白处点击新增，长按删除；单调三次插值保证不过冲。"); // 提示
        XuUi.button(this, theme, paramContainer, "曲线复位", v -> { // 复位
            applyEdit(() -> params.curve.reset()); // 重置
            if (curveView != null) curveView.invalidate(); // 刷新
        }); // 复位结束
    } // 明暗结束

    // ==================== 页签：细节 ====================

    /**
     * 颜色页：白平衡、HSL、颜色平衡、分离色调。
     */
    private void buildColorTab() { // 颜色
        XuUi.section(this, theme, paramContainer, "白平衡"); // 分组
        XuUi.check(this, theme, paramContainer, "启用白平衡", params.wbEnabled, v -> applyEdit(() -> params.wbEnabled = v > 0.5)); // 开关
        XuUi.slider(this, theme, paramContainer, "色温", 2000, 12000, 50, params.temperature, "K", true, change(v -> params.temperature = v)); // 色温
        XuUi.slider(this, theme, paramContainer, "色调", -100, 100, 1, params.tint, "", true, change(v -> params.tint = v)); // 色调
        XuUi.slider(this, theme, paramContainer, "红微调", -100, 100, 1, params.wbShiftR, "", true, change(v -> params.wbShiftR = v)); // 红
        XuUi.slider(this, theme, paramContainer, "绿微调", -100, 100, 1, params.wbShiftG, "", true, change(v -> params.wbShiftG = v)); // 绿
        XuUi.slider(this, theme, paramContainer, "蓝微调", -100, 100, 1, params.wbShiftB, "", true, change(v -> params.wbShiftB = v)); // 蓝
        XuUi.check(this, theme, paramContainer, "吸管取白平衡（点击预览）", previewView.isPickMode(), v -> applyEdit(() -> previewView.setPickMode(v > 0.5))); // 吸管
        XuUi.section(this, theme, paramContainer, "整体颜色"); // 分组
        XuUi.slider(this, theme, paramContainer, "饱和度", -100, 100, 1, params.saturation, "", true, change(v -> params.saturation = v)); // 饱和
        XuUi.slider(this, theme, paramContainer, "自然饱和度", -100, 100, 1, params.vibrance, "", true, change(v -> params.vibrance = v)); // 自然
        XuUi.slider(this, theme, paramContainer, "色相偏移", -180, 180, 1, params.hueShift, "°", true, change(v -> params.hueShift = v)); // 色相
        XuUi.section(this, theme, paramContainer, "HSL 八色区"); // HSL
        final String[] bandNames = {"红", "橙", "黄", "绿", "青", "蓝", "紫", "洋红"}; // 八区
        for (int b = 0; b < 8; b++) { // 逐区
            final int band = b; // 捕获
            XuUi.hint(this, theme, paramContainer, bandNames[b] + " 区"); // 区名
            XuUi.slider(this, theme, paramContainer, "色相", -100, 100, 1, params.hsl[band].hue, "", true, change(v -> params.hsl[band].hue = v)); // 色相
            XuUi.slider(this, theme, paramContainer, "饱和度", -100, 100, 1, params.hsl[band].saturation, "", true, change(v -> params.hsl[band].saturation = v)); // 饱和
            XuUi.slider(this, theme, paramContainer, "明度", -100, 100, 1, params.hsl[band].luminance, "", true, change(v -> params.hsl[band].luminance = v)); // 明度
        } // 循环结束
        XuUi.section(this, theme, paramContainer, "颜色平衡（阴影 / 中间调 / 高光）"); // 平衡
        String[] names = {"阴影", "中间调", "高光"}; // 三段
        double[][] arrays = {params.colorBalanceShadow, params.colorBalanceMid, params.colorBalanceHigh}; // 三数组
        for (int g = 0; g < 3; g++) { // 逐段
            final double[] arr = arrays[g]; // 引用
            XuUi.hint(this, theme, paramContainer, names[g]); // 段名
            for (int c = 0; c < 3; c++) { // 三通道
                final int channel = c; // 捕获
                String[] cn = {"红", "绿", "蓝"}; // 通道名
                XuUi.slider(this, theme, paramContainer, cn[c], -100, 100, 1, arr[c], "", true, change(v -> arr[channel] = v)); // 滑块
            } // 通道结束
        } // 段结束
        XuUi.section(this, theme, paramContainer, "分离色调"); // 分离
        XuUi.check(this, theme, paramContainer, "启用分离色调", params.splitToneEnabled, v -> applyEdit(() -> params.splitToneEnabled = v > 0.5)); // 开关
        XuUi.slider(this, theme, paramContainer, "阴影色相", 0, 360, 1, params.splitShadowHue, "°", true, change(v -> params.splitShadowHue = v)); // 阴影色相
        XuUi.slider(this, theme, paramContainer, "阴影饱和", 0, 100, 1, params.splitShadowSat, "", true, change(v -> params.splitShadowSat = v)); // 阴影饱和
        XuUi.slider(this, theme, paramContainer, "高光色相", 0, 360, 1, params.splitHighlightHue, "°", true, change(v -> params.splitHighlightHue = v)); // 高光色相
        XuUi.slider(this, theme, paramContainer, "高光饱和", 0, 100, 1, params.splitHighlightSat, "", true, change(v -> params.splitHighlightSat = v)); // 高光饱和
        XuUi.slider(this, theme, paramContainer, "平衡", -100, 100, 1, params.splitBalance, "", true, change(v -> params.splitBalance = v)); // 平衡
    } // 颜色结束

    // ==================== 页签：特效 ====================

    /**
     * 细节页。
     */
    private void buildDetailTab() { // 细节
        XuUi.section(this, theme, paramContainer, "清晰度与纹理"); // 分组
        XuUi.slider(this, theme, paramContainer, "清晰度", -100, 100, 1, params.clarity, "", true, change(v -> params.clarity = v)); // 清晰
        XuUi.slider(this, theme, paramContainer, "纹理", -100, 100, 1, params.texture, "", true, change(v -> params.texture = v)); // 纹理
        XuUi.slider(this, theme, paramContainer, "去雾", -100, 100, 1, params.dehaze, "", true, change(v -> params.dehaze = v)); // 去雾
        XuUi.section(this, theme, paramContainer, "锐化"); // 锐化
        XuUi.slider(this, theme, paramContainer, "强度", 0, 200, 1, params.sharpenAmount, "", true, change(v -> params.sharpenAmount = v)); // 强度
        XuUi.slider(this, theme, paramContainer, "半径", 0.3, 10, 0.1, params.sharpenRadius, "", false, change(v -> params.sharpenRadius = v)); // 半径
        XuUi.slider(this, theme, paramContainer, "阈值", 0, 100, 1, params.sharpenThreshold, "", true, change(v -> params.sharpenThreshold = v)); // 阈值
        XuUi.section(this, theme, paramContainer, "降噪"); // 降噪
        XuUi.slider(this, theme, paramContainer, "亮度降噪", 0, 100, 1, params.denoiseLuma, "", true, change(v -> params.denoiseLuma = v)); // 亮度
        XuUi.slider(this, theme, paramContainer, "色彩降噪", 0, 100, 1, params.denoiseChroma, "", true, change(v -> params.denoiseChroma = v)); // 色彩
        XuUi.hint(this, theme, paramContainer, "全部为手写卷积/双边近似/暗通道算法，预览按长边缩小以保流畅。"); // 提示
    } // 细节结束

    // ==================== 页签：几何 ====================

    /**
     * 特效页。
     */
    private void buildEffectTab() { // 特效
        List<String> effects = new ArrayList<>(); // 类型
        effects.add("无");
        effects.add("高斯模糊");
        effects.add("动感模糊");
        effects.add("径向模糊");
        effects.add("像素化"); // 前五
        effects.add("色调分离");
        effects.add("伪彩色");
        effects.add("Sobel 边缘");
        effects.add("二值化");
        effects.add("浮雕"); // 中五
        effects.add("柔光");
        effects.add("双色调");
        effects.add("素描");
        effects.add("反色"); // 后四
        XuUi.section(this, theme, paramContainer, "内置特效"); // 分组
        XuUi.spinner(this, theme, paramContainer, "类型", effects, Math.max(0, Math.min(13, params.effectType)),
                v -> applyEdit(() -> params.effectType = (int) v)); // 类型
        XuUi.slider(this, theme, paramContainer, "强度", 0, 100, 1, params.effectAmount, "", true, change(v -> params.effectAmount = v)); // 强度
        XuUi.slider(this, theme, paramContainer, "半径", 1, 40, 0.5, params.effectRadius, "", false, change(v -> params.effectRadius = v)); // 半径
        XuUi.slider(this, theme, paramContainer, "角度（动感模糊）", -180, 180, 1, params.effectAngle, "°", true, change(v -> params.effectAngle = v)); // 角度
        XuUi.section(this, theme, paramContainer, "像素化 / 色调分离 / 二值化"); // 分组
        XuUi.slider(this, theme, paramContainer, "像素块大小", 2, 256, 1, params.pixelSize, "px", true, change(v -> params.pixelSize = v)); // 像素
        XuUi.slider(this, theme, paramContainer, "色调分离级数", 2, 32, 1, params.posterizeLevels, "", true, change(v -> params.posterizeLevels = (int) Math.round(v))); // 级数
        XuUi.slider(this, theme, paramContainer, "二值化阈值", 0, 255, 1, params.thresholdValue, "", true, change(v -> params.thresholdValue = (int) Math.round(v))); // 阈值
        XuUi.check(this, theme, paramContainer, "自适应阈值", params.thresholdAdaptive, v -> applyEdit(() -> params.thresholdAdaptive = v > 0.5)); // 自适应
        XuUi.check(this, theme, paramContainer, "Sobel 红色叠加", params.sobelOverlay, v -> applyEdit(() -> params.sobelOverlay = v > 0.5)); // 叠加
        XuUi.section(this, theme, paramContainer, "双色调 / 柔光"); // 分组
        XuUi.colorInput(this, theme, paramContainer, "暗部颜色", params.duotoneShadow, v -> applyEdit(() -> params.duotoneShadow = v)); // 暗色
        XuUi.colorInput(this, theme, paramContainer, "亮部颜色", params.duotoneHighlight, v -> applyEdit(() -> params.duotoneHighlight = v)); // 亮色
        XuUi.slider(this, theme, paramContainer, "柔光阈值", 0, 100, 1, params.softGlowThreshold, "", true, change(v -> params.softGlowThreshold = v)); // 阈值
    } // 特效结束

    // ==================== 页签：视觉 ====================

    /**
     * 几何页。
     */
    private void buildGeometryTab() { // 几何
        XuUi.section(this, theme, paramContainer, "旋转与翻转"); // 分组
        XuUi.slider(this, theme, paramContainer, "90° 旋转次数", 0, 3, 1, params.quarterTurns, "×90°", true, change(v -> params.quarterTurns = (int) Math.round(v))); // 旋转
        XuUi.slider(this, theme, paramContainer, "校正角度", -45, 45, 0.5, params.straighten, "°", false, change(v -> params.straighten = v)); // 校正
        XuUi.check(this, theme, paramContainer, "水平翻转", params.flipH, v -> applyEdit(() -> params.flipH = v > 0.5)); // 水平
        XuUi.check(this, theme, paramContainer, "垂直翻转", params.flipV, v -> applyEdit(() -> params.flipV = v > 0.5)); // 垂直
        XuUi.section(this, theme, paramContainer, "裁剪（归一化）"); // 裁剪
        XuUi.check(this, theme, paramContainer, "启用裁剪", params.cropEnabled, v -> applyEdit(() -> params.cropEnabled = v > 0.5)); // 开关
        XuUi.slider(this, theme, paramContainer, "左", 0, 0.95, 0.005, params.cropX, "", false, change(v -> params.cropX = v)); // 左
        XuUi.slider(this, theme, paramContainer, "上", 0, 0.95, 0.005, params.cropY, "", false, change(v -> params.cropY = v)); // 上
        XuUi.slider(this, theme, paramContainer, "宽", 0.05, 1, 0.005, params.cropW, "", false, change(v -> params.cropW = v)); // 宽
        XuUi.slider(this, theme, paramContainer, "高", 0.05, 1, 0.005, params.cropH, "", false, change(v -> params.cropH = v)); // 高
        XuUi.section(this, theme, paramContainer, "输出尺寸与色彩空间"); // 输出
        XuUi.check(this, theme, paramContainer, "启用输出缩放", params.resizeEnabled, v -> applyEdit(() -> params.resizeEnabled = v > 0.5)); // 缩放
        XuUi.slider(this, theme, paramContainer, "目标宽（0=跟随）", 0, 8000, 10, params.resizeWidth, "px", true, change(v -> params.resizeWidth = (int) Math.round(v))); // 宽
        XuUi.slider(this, theme, paramContainer, "目标高（0=跟随）", 0, 8000, 10, params.resizeHeight, "px", true, change(v -> params.resizeHeight = (int) Math.round(v))); // 高
        XuUi.check(this, theme, paramContainer, "保持宽高比", params.resizeKeepAspect, v -> applyEdit(() -> params.resizeKeepAspect = v > 0.5)); // 比例
        List<String> spaces = new ArrayList<>(); // 色彩空间
        spaces.add("sRGB");
        spaces.add("AdobeRGB");
        spaces.add("ProPhoto");
        spaces.add("DisplayP3");
        spaces.add("Rec2020"); // 五种
        XuUi.spinner(this, theme, paramContainer, "色彩空间", spaces, Math.max(0, spaces.indexOf(params.colorSpace)),
                v -> applyEdit(() -> params.colorSpace = spaces.get((int) v))); // 空间
    } // 几何结束

    // ==================== 页签：预设 ====================

    /**
     * 视觉页。
     */
    private void buildVisionTab() { // 视觉
        XuUi.section(this, theme, paramContainer, "CV 工具"); // 分组
        XuUi.check(this, theme, paramContainer, "启用视觉工具", params.cvEnabled, v -> applyEdit(() -> params.cvEnabled = v > 0.5)); // 开关
        XuUi.check(this, theme, paramContainer, "先灰度化", params.cvUseGray, v -> applyEdit(() -> params.cvUseGray = v > 0.5)); // 灰度
        XuUi.slider(this, theme, paramContainer, "灰度权重 R", -5, 5, 1, params.grayWeightR, "", true, change(v -> params.grayWeightR = (int) Math.round(v))); // 红
        XuUi.slider(this, theme, paramContainer, "灰度权重 G", -5, 5, 1, params.grayWeightG, "", true, change(v -> params.grayWeightG = (int) Math.round(v))); // 绿
        XuUi.slider(this, theme, paramContainer, "灰度权重 B", -5, 5, 1, params.grayWeightB, "", true, change(v -> params.grayWeightB = (int) Math.round(v))); // 蓝
        XuUi.slider(this, theme, paramContainer, "均值滤波半径", 0, 10, 1, params.meanRadius, "px", true, change(v -> params.meanRadius = (int) Math.round(v))); // 均值
        XuUi.slider(this, theme, paramContainer, "CV 伽马", 0.1, 3, 0.01, params.cvGamma, "", false, change(v -> params.cvGamma = v)); // 伽马
        List<String> tones = new ArrayList<>(); // 函数
        tones.add("对数");
        tones.add("反色");
        tones.add("分段线性");
        tones.add("色调分离");
        tones.add("伪彩色"); // 五种
        XuUi.spinner(this, theme, paramContainer, "函数变换", tones, Math.max(0, Math.min(4, params.cvToneFunction)),
                v -> applyEdit(() -> params.cvToneFunction = (int) v)); // 函数
        XuUi.slider(this, theme, paramContainer, "函数参数", 0, 100, 1, params.cvToneParam, "", true, change(v -> params.cvToneParam = (int) Math.round(v))); // 参数
        XuUi.section(this, theme, paramContainer, "人脸"); // 人脸
        XuUi.check(this, theme, paramContainer, "人脸定位（肤色连通域）", params.faceDetectEnabled, v -> applyEdit(() -> params.faceDetectEnabled = v > 0.5)); // 检测
        XuUi.check(this, theme, paramContainer, "人脸区域柔化提亮", params.faceEnhance, v -> applyEdit(() -> params.faceEnhance = v > 0.5)); // 增强
        XuUi.hint(this, theme, paramContainer, "视觉工具会改变画面语义，建议先复制设置再尝试。"); // 提示
    } // 视觉结束

    /**
     * 预设页。
     */
    private void buildPresetTab() { // 预设
        XuUi.section(this, theme, paramContainer, "预设"); // 分组
        final List<XuPresets.Preset> presets = XuPresets.allPresets(); // 全部预设
        List<String> names = new ArrayList<>(); // 名称
        for (XuPresets.Preset preset : presets) { // 遍历
            names.add(preset.name + (preset.builtin ? "（内置）" : "")); // 标记内置
        } // 循环结束
        final Spinner[] presetSpinner = new Spinner[1]; // 占位
        presetSpinner[0] = XuUi.spinner(this, theme, paramContainer, "选择预设", names, 0, v -> {
        }); // 下拉
        XuUi.primaryButton(this, theme, paramContainer, "应用预设", v -> { // 应用
            int index = presetSpinner[0].getSelectedItemPosition(); // 当前
            if (index < 0 || index >= presets.size()) return; // 越界
            beginEdit(); // 快照
            params.copyFrom(presets.get(index).params); // 套用
            endEdit(); // 提交
            showTab(activeTab); // 刷新
            toast("已应用：" + presets.get(index).name); // 提示
        }); // 应用结束
        XuUi.button(this, theme, paramContainer, "保存当前为预设", v -> savePresetDialog()); // 保存
        XuUi.button(this, theme, paramContainer, "删除选中预设", v -> { // 删除
            int index = presetSpinner[0].getSelectedItemPosition(); // 当前
            if (index < 0 || index >= presets.size()) return; // 越界
            String[] error = new String[1]; // 错误
            if (XuPresets.delete(presets.get(index).name, error)) {
                toast("已删除");
                showTab(activeTab);
            } // 成功
            else toast("删除失败：" + error[0]); // 失败
        }); // 删除结束
        XuUi.button(this, theme, paramContainer, "导入预设 JSON", v -> importPresetPick()); // 导入
        XuUi.button(this, theme, paramContainer, "导出当前预设 JSON", v -> exportPresetPick()); // 导出
        XuUi.button(this, theme, paramContainer, "导出 33³ .cube LUT", v -> exportLutPick()); // LUT
        XuUi.section(this, theme, paramContainer, "设置剪贴板"); // 分组
        XuUi.button(this, theme, paramContainer, "复制当前设置", v -> {
            clipboardParams = params.clone();
            toast("设置已复制");
        }); // 复制
        XuUi.button(this, theme, paramContainer, "粘贴设置", v -> { // 粘贴
            if (clipboardParams == null) {
                toast("剪贴板为空");
                return;
            } // 防空
            beginEdit(); // 快照
            params.copyFrom(clipboardParams); // 套用
            endEdit(); // 提交
            showTab(activeTab); // 刷新
            toast("设置已粘贴"); // 提示
        }); // 粘贴结束
        XuUi.button(this, theme, paramContainer, "恢复默认参数", v -> resetAll()); // 重置
        XuUi.hint(this, theme, paramContainer, "预设保存为 JSON，含 author=徐某；内置 8 个预设不可删除。"); // 提示
        XuUi.hint(this, theme, paramContainer, "预设目录：" + XuEnv.presetsDir().getAbsolutePath()); // 路径
    } // 预设结束

    /**
     * 保存预设对话框。
     */
    private void savePresetDialog() { // 保存
        final EditText edit = new EditText(this); // 输入
        edit.setHint("预设名称"); // 提示
        new AlertDialog.Builder(this).setTitle("保存预设").setView(edit) // 对话框
                .setPositiveButton("保存", (dialog, which) -> { // 确定
                    String[] error = new String[1]; // 错误
                    if (XuPresets.save(edit.getText().toString(), params, error)) {
                        toast("已保存");
                        showTab(activeTab);
                    } // 成功
                    else toast("保存失败：" + error[0]); // 失败
                }).setNegativeButton("取消", null).show(); // 取消
    } // 保存结束

    /**
     * 选择导入预设。
     */
    private void importPresetPick() { // 导入
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT); // 选择
        intent.addCategory(Intent.CATEGORY_OPENABLE); // 可选
        intent.setType("application/json"); // JSON
        intent.putExtra(Intent.EXTRA_MIME_TYPES, new String[]{"application/json", "text/plain", "*/*"}); // 宽泛
        startActivityForResult(intent, REQ_PRESET_IMPORT); // 请求
    } // 导入结束

    /**
     * 导入预设文件。
     */
    private void importPreset(Uri uri) { // 导入
        ioExecutor.execute(() -> { // 后台
            try (InputStream in = getContentResolver().openInputStream(uri)) { // 打开
                String text = in == null ? "" : new String(XuRaw.readAll(in), StandardCharsets.UTF_8); // 读文本
                String[] name = new String[1]; // 名称
                XuParams[] parsed = new XuParams[1]; // 参数
                String[] error = new String[1]; // 错误
                if (!XuPresets.importJson(text, XuEnv.displayName(uri.toString()), name, parsed, error)) { // 解析失败
                    handler.post(() -> toast("导入失败：" + error[0])); // 提示
                    return; // 结束
                } // 判断结束
                String[] saveError = new String[1]; // 保存错误
                XuPresets.save(name[0], parsed[0], saveError); // 存入用户预设
                handler.post(() -> { // 回到主线程
                    beginEdit(); // 快照
                    params.copyFrom(parsed[0]); // 应用
                    endEdit(); // 提交
                    showTab(activeTab); // 刷新
                    toast("已导入并应用：" + name[0]); // 提示
                }); // 回主结束
            } catch (Exception ex) { // 失败
                handler.post(() -> toast("导入失败：" + ex.getMessage())); // 提示
            } // 异常结束
        }); // 后台结束
    } // 导入结束

    /**
     * 选择导出预设。
     */
    private void exportPresetPick() { // 导出
        Intent intent = new Intent(Intent.ACTION_CREATE_DOCUMENT); // 新建
        intent.addCategory(Intent.CATEGORY_OPENABLE); // 可选
        intent.setType("application/json"); // JSON
        intent.putExtra(Intent.EXTRA_TITLE, "XuVisionPreset.json"); // 默认名
        startActivityForResult(intent, REQ_PRESET_EXPORT); // 请求
    } // 导出结束

    /**
     * 把当前参数写成预设 JSON 到用户选择的位置。
     */
    private void exportPresetTo(Uri uri) { // 导出预设
        ioExecutor.execute(() -> { // 后台
            try (OutputStream out = getContentResolver().openOutputStream(uri)) { // 打开
                if (out == null) throw new Exception("无法写入"); // 防空
                String json = XuPresets.exportJson("当前参数", params); // 序列化
                out.write(json.getBytes(StandardCharsets.UTF_8)); // 写出
                out.flush(); // 冲刷
                handler.post(() -> toast("预设已导出")); // 提示
            } catch (Exception ex) { // 失败
                handler.post(() -> toast("导出预设失败：" + ex.getMessage())); // 提示
            } // 异常结束
        }); // 后台结束
    } // 导出预设结束

    /**
     * 选择 .cube LUT 输出位置。
     */
    private void exportLutPick() { // LUT 导出
        Intent intent = new Intent(Intent.ACTION_CREATE_DOCUMENT); // 新建
        intent.addCategory(Intent.CATEGORY_OPENABLE); // 可选
        intent.setType("application/octet-stream"); // 二进制
        intent.putExtra(Intent.EXTRA_TITLE, "XuVision_33.cube"); // 默认名
        startActivityForResult(intent, REQ_LUT_EXPORT); // 请求
    } // LUT 结束

    // ==================== 导出 ====================

    /**
     * 烘焙 33³ .cube 并写到用户位置。
     */
    private void exportLutTo(final Uri uri) { // 写 LUT
        setBusy(true, "烘焙 33³ LUT…"); // 忙
        final XuParams snapshot = params.clone(); // 快照
        ioExecutor.execute(() -> { // 后台
            File temp = new File(XuEnv.cacheDir(), "xu_export.cube"); // 临时文件
            String[] error = new String[1]; // 错误
            boolean ok = XuEngine.exportCubeLut(snapshot, temp.getAbsolutePath(), 33, error); // 烘焙
            try { // 徐某用 try
                if (!ok) throw new Exception(error[0]); // 烘焙失败
                try (InputStream in = new java.io.FileInputStream(temp); OutputStream out = getContentResolver().openOutputStream(uri)) { // 打开
                    if (out == null) throw new Exception("无法写入"); // 防空
                    byte[] buffer = new byte[64 * 1024]; // 缓冲
                    int n; // 长度
                    while ((n = in.read(buffer)) > 0) out.write(buffer, 0, n); // 复制
                } // 关闭
                handler.post(() -> {
                    setBusy(false, null);
                    toast("LUT 已导出");
                }); // 提示
            } catch (Exception ex) { // 失败
                handler.post(() -> {
                    setBusy(false, null);
                    toast("LUT 导出失败：" + ex.getMessage());
                }); // 提示
            } finally { // 收尾
                temp.delete(); // 删临时
            } // 收尾结束
        }); // 后台结束
    } // 写 LUT 结束

    /**
     * 导出设置对话框：格式、质量、文件名模板、16 位 TIFF。
     */
    private void showExportDialog() { // 导出对话框
        if (sourceFull == null) { // 没图
            toast("请先打开图片"); // 提示
            return; // 结束
        } // 判断结束
        LinearLayout layout = XuUi.column(this, theme); // 容器
        layout.setBackgroundColor(theme.background); // 对话框底色
        layout.setPadding(XuTheme.dp(this, 16), XuTheme.dp(this, 8), XuTheme.dp(this, 16), XuTheme.dp(this, 8)); // 内边距
        List<String> formats = new ArrayList<>(); // 格式
        formats.add("jpg");
        formats.add("png");
        formats.add("bmp");
        formats.add("tif");
        formats.add("ico"); // 五种
        final int[] formatIndex = {Math.max(0, formats.indexOf(params.exportFormat))}; // 选中
        XuUi.spinner(this, theme, layout, "格式", formats, formatIndex[0], v -> formatIndex[0] = (int) v); // 格式
        final int[] quality = {params.exportQuality}; // 质量
        XuUi.slider(this, theme, layout, "JPEG 质量", 1, 100, 1, quality[0], "", true, new XuUi.ChangeListener() { // 质量
            @Override
            public void onValue(double v) {
                quality[0] = (int) Math.round(v);
            } // 记录
        }); // 质量结束
        final EditText pattern = new EditText(this); // 模板输入
        pattern.setText(params.exportFileNamePattern); // 初值
        pattern.setHint("%name%_%film%"); // 提示
        layout.addView(pattern); // 加入
        final CheckBox tiff16 = new CheckBox(this); // 16 位
        tiff16.setText("TIFF 16 位（手写小端）"); // 文字
        tiff16.setTextColor(theme.text); // 颜色
        layout.addView(tiff16); // 加入
        XuUi.hint(this, theme, layout, "输出到 Pictures/XuVisionStudio，相册可见。"); // 提示
        new AlertDialog.Builder(this).setTitle("导出").setView(layout) // 对话框
                .setPositiveButton("导出", (dialog, which) -> { // 确定
                    params.exportFormat = formats.get(formatIndex[0]); // 存格式
                    params.exportQuality = quality[0]; // 存质量
                    params.exportFileNamePattern = pattern.getText().toString(); // 存模板
                    settings.exportFormat = params.exportFormat; // 同步设置
                    settings.exportQuality = params.exportQuality; // 同步设置
                    exportCurrent(tiff16.isChecked()); // 执行
                }).setNegativeButton("取消", null).show(); // 取消
    } // 导出对话框结束

    /**
     * 导出当前图片。
     */
    private void exportCurrent(final boolean tiff16) { // 导出
        if (sourceFull == null) { // 没图
            toast("请先打开图片"); // 提示
            return; // 结束
        } // 判断结束
        if (!ensureStoragePermission()) { // 权限
            return; // 等待授权
        } // 判断结束
        final String format = tiff16 ? "tif16" : params.exportFormat; // 格式
        final String fileName = sanitizeFileName(XuEngine.buildExportFileName(params.exportFileNamePattern, currentName, params, 1)) + "." + (tiff16 ? "tif" : format); // 文件名
        new AlertDialog.Builder(this).setTitle("导出到相册") // 确认
                .setMessage("文件：" + fileName + "\n格式：" + (tiff16 ? "TIFF 16 位" : format.toUpperCase(Locale.ROOT)) + "\n质量：" + params.exportQuality) // 内容
                .setPositiveButton("导出", (dialog, which) -> { // 确定
                    setBusy(true, "全尺寸渲染中…"); // 忙
                    final XuParams snapshot = params.clone(); // 快照
                    ioExecutor.execute(() -> { // 后台
                        try { // 徐某用 try
                            XuBitmap rendered = XuEngine.renderPipeline(sourceFull.copy(), snapshot).image; // 全尺寸
                            Uri saved = saveToGallery(rendered, fileName, format, snapshot.exportQuality, tiff16, currentUri, snapshot.exportKeepMetadata); // 保存（带元数据）
                            handler.post(() -> {
                                setBusy(false, null);
                                toast("已导出：" + saved);
                            }); // 提示
                            XuLog.info("导出 " + fileName + " -> " + saved); // 日志
                        } catch (Throwable ex) { // 失败
                            XuLog.error("导出失败", ex); // 日志
                            handler.post(() -> {
                                setBusy(false, null);
                                toast("导出失败：" + ex.getMessage());
                            }); // 提示
                        } // 异常结束
                    }); // 后台结束
                }).setNegativeButton("取消", null).show(); // 取消
    } // 导出结束

    /**
     * 保存 XuBitmap 到相册，兼容 Android 9 与 10+。
     */
    private Uri saveToGallery(XuBitmap image, String fileName, String format, int quality, boolean tiff16, Uri metadataSource, boolean keepMetadata) throws Exception { // 保存
        boolean isTiff = format.startsWith("tif") || tiff16; // 是否 TIFF
        String ext = tiff16 ? "tif" : format; // 扩展名
        String mime = isTiff ? "image/tiff" : (ext.equals("jpg") || ext.equals("jpeg") ? "image/jpeg"
                : ext.equals("png") ? "image/png" : ext.equals("bmp") ? "image/bmp" : "application/octet-stream"); // MIME
        if (Build.VERSION.SDK_INT >= 29) { // 新系统
            ContentValues values = new ContentValues(); // 值
            values.put(MediaStore.Images.Media.DISPLAY_NAME, fileName); // 文件名
            values.put(MediaStore.Images.Media.MIME_TYPE, mime); // 类型
            values.put(MediaStore.Images.Media.RELATIVE_PATH, Environment.DIRECTORY_PICTURES + "/XuVisionStudio"); // 目录
            values.put(MediaStore.Images.Media.IS_PENDING, 1); // 占位
            Uri uri = getContentResolver().insert(MediaStore.Images.Media.EXTERNAL_CONTENT_URI, values); // 插入
            if (uri == null) throw new Exception("无法创建相册条目"); // 防空
            try (OutputStream out = getContentResolver().openOutputStream(uri)) { // 打开
                if (out == null) throw new Exception("无法打开输出流"); // 防空
                writeImage(image, out, ext, quality, tiff16, metadataSource, keepMetadata); // 写
            } // 流关闭
            ContentValues done = new ContentValues(); // 完成标记
            done.put(MediaStore.Images.Media.IS_PENDING, 0); // 解除
            getContentResolver().update(uri, done, null, null); // 更新
            return uri; // 返回
        } // 新系统结束
        File dir = new File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_PICTURES), "XuVisionStudio"); // 目录
        if (!dir.exists() && !dir.mkdirs()) throw new Exception("无法创建目录"); // 建目录
        File file = new File(dir, fileName); // 文件
        try (FileOutputStream out = new FileOutputStream(file)) { // 打开
            writeImage(image, out, ext, quality, tiff16, metadataSource, keepMetadata); // 写
        } // 关闭
        MediaScannerConnection.scanFile(this, new String[]{file.getAbsolutePath()}, new String[]{mime}, null); // 通知相册
        return Uri.fromFile(file); // 返回
    } // 保存结束

    /**
     * 按格式写图。
     */
    private void writeImage(XuBitmap image, OutputStream out, String format, int quality, boolean tiff16, Uri metadataSource, boolean keepMetadata) throws Exception { // 写图
        if (tiff16) { // 16 位 TIFF
            File temp = new File(XuEnv.cacheDir(), "xu_export16.tif"); // 临时文件
            XuEngine.saveTiff16(image, temp.getAbsolutePath()); // 写临时
            try (InputStream in = new java.io.FileInputStream(temp)) { // 打开
                byte[] buffer = new byte[64 * 1024]; // 缓冲
                int n; // 长度
                while ((n = in.read(buffer)) > 0) out.write(buffer, 0, n); // 复制
            } // 关闭
            temp.delete(); // 删临时
            return; // 结束
        } // 判断结束
        if (keepMetadata && metadataSource != null && (format.equals("jpg") || format.equals("jpeg"))) { // JPEG 元数据
            File temp = new File(XuEnv.cacheDir(), "xu_export_meta.jpg"); // 临时 JPEG
            image.save(temp.getAbsolutePath(), "jpg", quality); // 先写图
            copyExif(metadataSource, temp); // 再把原图 EXIF 抄过去
            try (InputStream in = new java.io.FileInputStream(temp)) { // 打开
                byte[] buffer = new byte[64 * 1024]; // 缓冲
                int n; // 长度
                while ((n = in.read(buffer)) > 0) out.write(buffer, 0, n); // 复制
            } finally { // 收尾
                temp.delete(); // 删临时
            } // 收尾结束
            return; // 结束
        } // 判断结束
        image.writeTo(out, format, quality); // 普通格式
    } // 写图结束

    /**
     * 把原图的关键 EXIF 抄到导出 JPEG，方向重置为正常（像素已转正）。
     */
    private void copyExif(Uri source, File dest) { // 复制 EXIF
        try (InputStream in = getContentResolver().openInputStream(source)) { // 打开原图
            if (in == null) return; // 防空
            ExifInterface src = new ExifInterface(in); // 源
            ExifInterface dst = new ExifInterface(dest.getAbsolutePath()); // 目标
            String[] tags = {ExifInterface.TAG_MAKE, ExifInterface.TAG_MODEL, // 机身
                    ExifInterface.TAG_DATETIME_ORIGINAL, ExifInterface.TAG_DATETIME, ExifInterface.TAG_OFFSET_TIME, // 时间
                    ExifInterface.TAG_F_NUMBER, ExifInterface.TAG_EXPOSURE_TIME, ExifInterface.TAG_ISO_SPEED_RATINGS, // 曝光
                    ExifInterface.TAG_FOCAL_LENGTH, ExifInterface.TAG_FLASH, ExifInterface.TAG_WHITE_BALANCE, // 其它
                    ExifInterface.TAG_GPS_LATITUDE, ExifInterface.TAG_GPS_LATITUDE_REF, // 纬度
                    ExifInterface.TAG_GPS_LONGITUDE, ExifInterface.TAG_GPS_LONGITUDE_REF, // 经度
                    ExifInterface.TAG_GPS_ALTITUDE, ExifInterface.TAG_GPS_ALTITUDE_REF}; // 海拔
            for (String tag : tags) { // 逐个
                String value = src.getAttribute(tag); // 读源
                if (value != null) dst.setAttribute(tag, value); // 写目标
            } // 循环结束
            dst.setAttribute(ExifInterface.TAG_ORIENTATION, "1"); // 像素已转正
            dst.saveAttributes(); // 保存
        } catch (Exception ex) { // 没 EXIF 或权限不足
            XuLog.warn("复制 EXIF 失败：" + ex.getMessage()); // 不影响出图
        } // 异常结束
    } // 复制结束

    /**
     * 旧系统存储权限。
     */
    private boolean ensureStoragePermission() { // 权限
        if (Build.VERSION.SDK_INT <= 28 && checkSelfPermission(Manifest.permission.WRITE_EXTERNAL_STORAGE) != PackageManager.PERMISSION_GRANTED) { // 旧系统未授权
            requestPermissions(new String[]{Manifest.permission.WRITE_EXTERNAL_STORAGE, Manifest.permission.READ_EXTERNAL_STORAGE}, REQ_PERMISSION); // 申请
            toast("请允许存储权限后再导出"); // 提示
            return false; // 未就绪
        } // 判断结束
        return true; // 就绪
    } // 权限结束

    // ==================== 批量 ====================

    /**
     * 批量对话框。
     */
    private void showBatchDialog() { // 批量
        LinearLayout layout = XuUi.column(this, theme); // 容器
        layout.setBackgroundColor(theme.background); // 对话框底色
        layout.setPadding(XuTheme.dp(this, 16), XuTheme.dp(this, 8), XuTheme.dp(this, 16), XuTheme.dp(this, 8)); // 内边距
        batchCountText = new TextView(this); // 计数
        batchCountText.setText("队列：" + batchUris.size() + " 张"); // 初值
        batchCountText.setTextColor(theme.text); // 颜色
        layout.addView(batchCountText); // 加入
        XuUi.button(this, theme, layout, "添加照片", v -> startBatchPicker()); // 添加
        XuUi.button(this, theme, layout, "添加文件夹", v -> startBatchFolderPicker()); // 文件夹
        final List<XuPresets.Preset> presets = XuPresets.allPresets(); // 预设
        List<String> presetNames = new ArrayList<>(); // 名称
        presetNames.add("使用当前参数"); // 第一项
        for (XuPresets.Preset preset : presets) presetNames.add(preset.name); // 其余
        final Spinner[] presetSpinner = new Spinner[1]; // 占位
        presetSpinner[0] = XuUi.spinner(this, theme, layout, "参数来源", presetNames, 0, v -> {
        }); // 下拉
        List<String> formats = new ArrayList<>(); // 格式
        formats.add("jpg");
        formats.add("png");
        formats.add("bmp");
        formats.add("tif"); // 四种
        final Spinner[] formatSpinner = new Spinner[1]; // 占位
        formatSpinner[0] = XuUi.spinner(this, theme, layout, "输出格式", formats, Math.max(0, formats.indexOf(params.exportFormat)), v -> {
        }); // 格式
        final int[] quality = {params.exportQuality}; // 质量
        final TextView qualityText = new TextView(this); // 质量文字
        qualityText.setText("JPEG 质量：" + quality[0]); // 初值
        qualityText.setTextColor(theme.text); // 颜色
        layout.addView(qualityText); // 加入
        SeekBar qualityBar = new SeekBar(this); // 滑块
        qualityBar.setMax(100); // 最大
        qualityBar.setProgress(quality[0]); // 初值
        qualityBar.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() { // 监听
            @Override
            public void onProgressChanged(SeekBar seekBar, int progress, boolean fromUser) {
                quality[0] = Math.max(1, progress);
                qualityText.setText("JPEG 质量：" + quality[0]);
            } // 变化

            @Override
            public void onStartTrackingTouch(SeekBar seekBar) {
            } // 空

            @Override
            public void onStopTrackingTouch(SeekBar seekBar) {
            } // 空
        }); // 监听结束
        layout.addView(qualityBar); // 加入
        XuUi.hint(this, theme, layout, "输出目录：Pictures/XuVisionStudio（相册可见）"); // 提示
        batchDialog = new AlertDialog.Builder(this).setTitle("批量队列").setView(layout) // 对话框
                .setPositiveButton("开始处理", (dialog, which) -> startBatch(presetSpinner[0].getSelectedItemPosition(), presets, formats.get(formatSpinner[0].getSelectedItemPosition()), quality[0])) // 开始
                .setNegativeButton("关闭", (dialog, which) -> batchDialog = null).show(); // 关闭
    } // 批量结束

    /**
     * 批量选择图片。
     */
    private void startBatchPicker() { // 批量选择
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT); // 选择
        intent.addCategory(Intent.CATEGORY_OPENABLE); // 可选
        intent.setType("image/*"); // 图片
        intent.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true); // 多选
        startActivityForResult(intent, REQ_BATCH); // 请求
    } // 选择结束

    /**
     * 选择批量文件夹。
     */
    private void startBatchFolderPicker() { // 文件夹
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE); // 目录选择
        intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION); // 读权限
        startActivityForResult(intent, REQ_BATCH_FOLDER); // 请求
    } // 文件夹结束

    /**
     * 把文件夹里的图片加入批量队列（只枚举一层，避免大目录卡死）。
     */
    private void addBatchFolder(Uri treeUri) { // 枚举
        try { // 徐某用 try 兜住权限与查询
            getContentResolver().takePersistableUriPermission(treeUri, Intent.FLAG_GRANT_READ_URI_PERMISSION); // 持久读
        } catch (Exception ignored) {
        } // 忽略
        int added = 0; // 计数
        try { // 查询子项
            String treeId = android.provider.DocumentsContract.getTreeDocumentId(treeUri); // 目录 id
            Uri children = android.provider.DocumentsContract.buildChildDocumentsUriUsingTree(treeUri, treeId); // 子项 URI
            try (android.database.Cursor cursor = getContentResolver().query(children,
                    new String[]{android.provider.DocumentsContract.Document.COLUMN_DOCUMENT_ID,
                            android.provider.DocumentsContract.Document.COLUMN_DISPLAY_NAME,
                            android.provider.DocumentsContract.Document.COLUMN_MIME_TYPE}, null, null, null)) { // 查询
                while (cursor != null && cursor.moveToNext()) { // 逐项
                    String id = cursor.getString(0); // 文档 id
                    String mime = cursor.getString(2); // 类型
                    if (mime != null && mime.startsWith("image/")) { // 只要图片
                        batchUris.add(android.provider.DocumentsContract.buildDocumentUriUsingTree(treeUri, id)); // 加入
                        added++; // 计数
                    } // 判断结束
                } // 循环结束
            } // 游标关闭
        } catch (Exception ex) { // 失败
            toast("枚举文件夹失败：" + ex.getMessage()); // 提示
        } // 异常结束
        if (batchCountText != null) batchCountText.setText("队列：" + batchUris.size() + " 张"); // 刷新
        toast("从文件夹加入 " + added + " 张"); // 提示
    } // 枚举结束

    /**
     * 收集批量 URI。
     */
    private void addBatchUris(Intent data) { // 收集
        if (data.getClipData() != null) { // 多选
            for (int i = 0; i < data.getClipData().getItemCount(); i++) { // 遍历
                batchUris.add(data.getClipData().getItemAt(i).getUri()); // 加入
            } // 循环结束
        } else if (data.getData() != null) { // 单选
            batchUris.add(data.getData()); // 加入
        } // 判断结束
        if (batchCountText != null) batchCountText.setText("队列：" + batchUris.size() + " 张"); // 刷新
        toast("队列现有 " + batchUris.size() + " 张"); // 提示
    } // 收集结束

    /**
     * 开始批量处理。
     */
    private void startBatch(int presetIndex, List<XuPresets.Preset> presets, String format, int quality) { // 开始
        if (batchUris.isEmpty()) { // 空队列
            toast("请先添加照片"); // 提示
            return; // 结束
        } // 判断结束
        if (!ensureStoragePermission()) { // 旧系统权限
            return; // 等授权
        } // 判断结束
        final XuParams baseParams = presetIndex <= 0 ? params.clone() : presets.get(presetIndex - 1).params.clone(); // 参数来源
        final List<Uri> work = new ArrayList<>(batchUris); // 拷贝
        final ProgressBar[] progressBar = new ProgressBar[1]; // 进度
        final TextView[] progressText = new TextView[1]; // 文字
        LinearLayout layout = XuUi.column(this, theme); // 容器
        layout.setBackgroundColor(theme.background); // 对话框底色
        layout.setPadding(XuTheme.dp(this, 18), XuTheme.dp(this, 12), XuTheme.dp(this, 18), XuTheme.dp(this, 8)); // 内边距
        progressText[0] = new TextView(this); // 文字
        progressText[0].setText("准备中…"); // 初值
        progressText[0].setTextColor(theme.text); // 颜色
        layout.addView(progressText[0]); // 加入
        progressBar[0] = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal); // 横向
        progressBar[0].setMax(work.size()); // 最大
        layout.addView(progressBar[0]); // 加入
        final AlertDialog progressDialog = new AlertDialog.Builder(this).setTitle("批量处理").setView(layout).setCancelable(false).show(); // 进度框
        ioExecutor.execute(() -> { // 后台
            int done = 0; // 完成数
            int failed = 0; // 失败数
            for (Uri uri : work) { // 逐张
                final String name = queryDisplayName(uri); // 文件名
                try { // 徐某用 try
                    XuBitmap image = decodeUri(uri); // 解码
                    XuParams local = baseParams.clone(); // 独立参数
                    XuBitmap rendered = XuEngine.renderPipeline(image, local).image; // 渲染
                    String outName = sanitizeFileName(XuEngine.buildExportFileName(local.exportFileNamePattern, name, local, done + 1)) + "." + format; // 名
                    saveToGallery(rendered, outName, format, quality, false, uri, local.exportKeepMetadata); // 保存（逐张带元数据）
                } catch (Throwable ex) { // 失败
                    failed++; // 计数
                    XuLog.error("批量失败：" + name, ex); // 日志
                } // 异常结束
                done++; // 完成
                final int d = done; // 捕获
                handler.post(() -> {
                    progressBar[0].setProgress(d);
                    progressText[0].setText("已完成 " + d + " / " + work.size());
                }); // 更新
            } // 循环结束
            final int f = failed; // 捕获
            handler.post(() -> {
                progressDialog.dismiss();
                toast("批量完成：成功 " + (work.size() - f) + "，失败 " + f);
                batchUris.clear();
            }); // 结束
        }); // 后台结束
    } // 开始结束

    // ==================== 水印图片 ====================

    /**
     * 复制水印图到缓存，避免 URI 权限过期。
     */
    private void copyWatermarkToCache(final Uri uri) { // 复制
        ioExecutor.execute(() -> { // 后台
            try (InputStream in = getContentResolver().openInputStream(uri)) { // 打开
                if (in == null) throw new Exception("无法读取"); // 防空
                File file = new File(XuEnv.cacheDir(), "xu_watermark.png"); // 缓存文件
                try (FileOutputStream out = new FileOutputStream(file)) { // 输出
                    byte[] buffer = new byte[32 * 1024]; // 缓冲
                    int n; // 长度
                    while ((n = in.read(buffer)) > 0) out.write(buffer, 0, n); // 复制
                } // 关闭
                handler.post(() -> { // 主线程
                    applyEdit(() -> params.wmImagePath = file.getAbsolutePath()); // 写路径
                    params.wmEnabled = true; // 顺带开启
                    showTab(activeTab); // 刷新
                    toast("图片水印已载入"); // 提示
                }); // 主线程结束
            } catch (Exception ex) { // 失败
                handler.post(() -> toast("水印载入失败：" + ex.getMessage())); // 提示
            } // 异常结束
        }); // 后台结束
    } // 复制结束

    // ==================== 设置/关于 ====================

    /**
     * 设置对话框。
     */
    private void showSettings() { // 设置
        LinearLayout layout = XuUi.column(this, theme); // 容器
        layout.setBackgroundColor(theme.background); // 对话框底色
        layout.setPadding(XuTheme.dp(this, 16), XuTheme.dp(this, 8), XuTheme.dp(this, 16), XuTheme.dp(this, 8)); // 内边距
        List<String> themes = new ArrayList<>(); // 主题名
        for (String name : XuTheme.NAMES) themes.add(name); // 加入
        final int[] themeChoice = {themeIndex()}; // 主题选择
        XuUi.spinner(this, theme, layout, "主题", themes, themeChoice[0], v -> themeChoice[0] = (int) v); // 主题
        final int[] previewEdge = {settings.previewEdge}; // 预览
        final int[] threads = {settings.threads}; // 线程
        final int[] undo = {settings.undoLevels}; // 撤销
        final int[] glass = {settings.glassOpacity}; // 玻璃
        XuUi.slider(this, theme, layout, "预览长边", 600, 3200, 100, previewEdge[0], "px", true, new XuUi.ChangeListener() { // 预览
            @Override
            public void onValue(double v) {
                previewEdge[0] = (int) Math.round(v);
            } // 记录
        }); // 预览结束
        XuUi.slider(this, theme, layout, "玻璃不透明度", 30, 100, 1, glass[0], "%", true, new XuUi.ChangeListener() { // 玻璃
            @Override
            public void onValue(double v) {
                glass[0] = (int) Math.round(v);
            } // 记录
        }); // 玻璃结束
        XuUi.slider(this, theme, layout, "线程数（0=自动）", 0, 16, 1, threads[0], "", true, new XuUi.ChangeListener() { // 线程
            @Override
            public void onValue(double v) {
                threads[0] = (int) Math.round(v);
            } // 记录
        }); // 线程结束
        XuUi.slider(this, theme, layout, "撤销层数", 10, 200, 10, undo[0], "", true, new XuUi.ChangeListener() { // 撤销
            @Override
            public void onValue(double v) {
                undo[0] = (int) Math.round(v);
            } // 记录
        }); // 撤销结束
        XuUi.hint(this, theme, layout, "日志：" + XuLog.logFile().getAbsolutePath()); // 日志路径
        XuUi.button(this, theme, layout, "查看日志尾部", v -> showLogTail()); // 日志
        new AlertDialog.Builder(this).setTitle("设置").setView(layout) // 对话框
                .setPositiveButton("保存", (dialog, which) -> { // 保存
                    settings.previewEdge = previewEdge[0]; // 存预览
                    settings.threads = threads[0]; // 存线程
                    settings.undoLevels = undo[0]; // 存撤销
                    settings.glassOpacity = glass[0]; // 存玻璃
                    settings.theme = themeChoice[0]; // 存主题
                    settings.save(this); // 落盘
                    theme = XuTheme.byIndex(themeChoice[0]).withGlass(glass[0]); // 换主题
                    rebuildAll(); // 重建
                }).setNegativeButton("取消", null).show(); // 取消
    } // 设置结束

    /**
     * 重建整座界面（主题/预览长边变化后）。
     */
    private void rebuildAll() { // 重建
        int keepTab = activeTab; // 记住页签
        buildUi(); // 重搭
        showTab(keepTab); // 回到原页
        if (sourceFull != null) { // 有图
            ioExecutor.execute(() -> { // 后台
                try { // 徐某用 try 护住缩放
                    XuBitmap preview = sourceFull.fitPreview(Math.max(640, settings.previewEdge)); // 新预览
                    Bitmap original = preview.toBitmap(); // 原图
                    handler.post(() -> {
                        sourcePreview = preview;
                        originalPreviewBitmap = original;
                        schedulePreview();
                    }); // 回主
                } catch (Throwable ex) { // 失败
                    XuLog.error("重建预览失败", ex); // 日志
                    handler.post(() -> toast("重建预览失败：" + ex.getMessage())); // 提示
                } // 异常结束
            }); // 后台结束
        } // 判断结束
    } // 重建结束

    /**
     * 显示日志尾部。
     */
    private void showLogTail() { // 日志
        try { // 徐某用 try
            String text = new String(java.nio.file.Files.readAllBytes(XuLog.logFile().toPath()), StandardCharsets.UTF_8); // 全读
            if (text.length() > 4000) text = text.substring(text.length() - 4000); // 只留尾部
            new AlertDialog.Builder(this).setTitle("日志尾部").setMessage(text.isEmpty() ? "暂无日志" : text) // 展示
                    .setPositiveButton("关闭", null).show(); // 关闭
        } catch (Exception ex) { // 失败
            toast("读取日志失败：" + ex.getMessage()); // 提示
        } // 异常结束
    } // 日志结束

    /**
     * 关于。
     */
    private void showAbout() { // 关于
        String message = "光影工坊 XuVision Studio · Android（Java）\n"
                + "版本 1.0.0 · 作者：徐某\n\n"
                + "参数化非破坏图像处理器：15 胶片 + 7 相纸、明暗/颜色/细节/特效/几何/视觉、"
                + "RGB 四通道曲线、水印、预设、批量队列、RAW 内嵌 JPEG 兜底。\n\n"
                + "所有像素算法为手写实现（int[] 缓冲 + 多线程），不依赖 OpenCV/ImageMagick。\n"
                + "包名：com.xumou.xuvisionstudio"; // 徐某的自述
        new AlertDialog.Builder(this).setTitle("关于").setMessage(message) // 显示
                .setPositiveButton("知道了", null) // 关闭
                .setNeutralButton("运行自检", (dialog, which) -> runSelfTest()) // 自检
                .show(); // 弹出
    } // 关于结束

    /**
     * 内置自检：合成一张渐变图，跑完整管线（胶片/曲线/颗粒/水印）并报告耗时。
     */
    private void runSelfTest() { // 自检
        setBusy(true, "自检运行中…"); // 忙
        ioExecutor.execute(() -> { // 后台
            long start = System.currentTimeMillis(); // 计时
            try { // 徐某用 try
                XuBitmap image = new XuBitmap(320, 240); // 合成图
                for (int y = 0; y < 240; y++) { // 逐行
                    for (int x = 0; x < 320; x++) { // 逐列
                        int r = x * 255 / 319; // 红渐变
                        int g = y * 255 / 239; // 绿渐变
                        int b = (x + y) * 255 / 558; // 蓝渐变
                        image.pixels[y * 320 + x] = XuMath.argb(255, r, g, b); // 写入
                    } // 逐列结束
                } // 逐行结束
                XuParams p = new XuParams(); // 独立参数
                p.filmStock = "kodak_portra_400"; // 胶片
                p.filmStrength = 0.8; // 强度
                p.curve.enabled = true; // 开曲线
                p.curve.rgb = new ArrayList<>(); // 新点表
                p.curve.rgb.add(new XuParams.CurvePoint(0, 0)); // 起点
                p.curve.rgb.add(new XuParams.CurvePoint(0.5, 0.56)); // 中点
                p.curve.rgb.add(new XuParams.CurvePoint(1, 1)); // 终点
                XuParams.normalizeCurve(p.curve.rgb); // 整理
                p.grainEnabled = true; // 颗粒
                p.grainAmount = 18; // 强度
                p.vignetteEnabled = true; // 暗角
                p.vignetteAmount = 15; // 强度
                p.wmEnabled = true; // 水印
                p.wmText = "徐某"; // 文字
                p.wmFontFamily = "sans-serif"; // 字体
                p.wmSize = 8; // 字号
                p.wmOpacity = 85; // 透明
                XuEngine.RenderResult result = XuEngine.renderPipeline(image, p); // 跑管线
                XuImageOps.Histogram hg = XuImageOps.histogram(result.image); // 直方图
                long ms = System.currentTimeMillis() - start; // 耗时
                handler.post(() -> {
                    setBusy(false, null); // 停忙
                    new AlertDialog.Builder(this).setTitle("自检通过") // 结果
                            .setMessage("SELFTEST_OK 320×240\n渲染耗时：" + ms + " ms\n直方图峰值：" + hg.maxCount
                                    + "\n胶片/曲线/颗粒/暗角/水印均已执行") // 内容
                            .setPositiveButton("好", null).show(); // 关闭
                }); // 回主结束
                XuLog.info("SELFTEST_OK 320x240 ms=" + ms); // 日志
            } catch (Throwable ex) { // 失败
                XuLog.error("自检失败", ex); // 日志
                handler.post(() -> {
                    setBusy(false, null);
                    toast("自检失败：" + ex.getMessage());
                }); // 提示
            } // 异常结束
        }); // 后台结束
    } // 自检结束
} // 徐某合上工作台，窗外的天已经泛白
