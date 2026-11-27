package xuvision.model; // 徐某把参数表放在 xuvision 包里，像暗房账本一样随取随记

import java.util.ArrayList;      // 曲线控制点用 ArrayList 保存，顺序就是手感
import java.util.LinkedHashMap;  // JSON 输出时要保住字段顺序，所以用 LinkedHashMap
import java.util.List;           // 对外只认 List 接口
import java.util.Map;            // JSON 读写都走 Map

/**
 * XuParams —— 所有可调参数的统一模型（作者：徐某）。
 * 徐某的原则很朴素：界面只管改这张表，引擎只管读这张表；
 * 撤销、预设、批量、保存全都只操作这张表，原图一根头发都不动。
 * 字段顺序按界面页签排，方便一边对 UI 一边核对，少漏项。
 */
public class XuParams { // 徐某故意用 public 字段，省去一堆 getter/setter 的噪声

    /**
     * 特效类型编号，顺序必须与 UI 下拉和 JSON 一致。
     */
    public static final int EFFECT_NONE = 0;         // 无
    public static final int EFFECT_BLUR = 1;         // 高斯模糊
    public static final int EFFECT_MOTION = 2;       // 动感模糊
    public static final int EFFECT_RADIAL = 3;       // 径向模糊
    public static final int EFFECT_PIXELATE = 4;     // 像素化
    public static final int EFFECT_POSTERIZE = 5;    // 色调分离
    public static final int EFFECT_PSEUDO = 6;       // 伪彩色
    public static final int EFFECT_SOBEL = 7;        // Sobel 边缘
    public static final int EFFECT_THRESHOLD = 8;    // 二值化
    public static final int EFFECT_EMBOSS = 9;       // 浮雕
    public static final int EFFECT_SOFTGLOW = 10;    // 柔光
    public static final int EFFECT_DUOTONE = 11;     // 双色调
    public static final int EFFECT_SKETCH = 12;      // 素描
    public static final int EFFECT_INVERT = 13;      // 反色
    /**
     * 视觉工具的函数变换类型。
     */
    public static final int TONE_LOG = 0;              // 对数
    public static final int TONE_NEGATIVE = 1;         // 反色
    public static final int TONE_STRETCH = 2;          // 分段线性拉伸
    public static final int TONE_POSTERIZE = 3;        // 色调分离
    public static final int TONE_PSEUDO = 4;           // 伪彩色
    /**
     * 90 度旋转次数 0..3。
     */
    public int quarterTurns = 0; // 徐某记得每次只转四分之一圈
    /**
     * 任意角度校正 -45..45 度。
     */
    public double straighten = 0.0; // 歪脖子照片的救星
    /**
     * 水平翻转。
     */
    public boolean flipH = false; // 左右照镜子

    // ---------------- 几何 ----------------
    /**
     * 垂直翻转。
     */
    public boolean flipV = false; // 上下翻跟头
    /**
     * 裁剪开关。
     */
    public boolean cropEnabled = false; // 是否裁
    /**
     * 裁剪左边界（0..1）。
     */
    public double cropX = 0.0; // 归一化左
    /**
     * 裁剪上边界（0..1）。
     */
    public double cropY = 0.0; // 归一化上
    /**
     * 裁剪宽度（0..1）。
     */
    public double cropW = 1.0; // 归一化宽
    /**
     * 裁剪高度（0..1）。
     */
    public double cropH = 1.0; // 归一化高
    /**
     * 输出缩放开关。
     */
    public boolean resizeEnabled = false; // 是否缩放
    /**
     * 目标宽度，0 表示跟随比例。
     */
    public int resizeWidth = 0; // 目标宽
    /**
     * 目标高度，0 表示跟随比例。
     */
    public int resizeHeight = 0; // 目标高
    /**
     * 保持宽高比。
     */
    public boolean resizeKeepAspect = true; // 默认保比例
    /**
     * 输出色彩空间。
     */
    public String colorSpace = "sRGB"; // 默认 sRGB
    /**
     * 色温 2000..12000K。
     */
    public double temperature = 6500.0; // 默认日光
    /**
     * 色调 -100..100（正=洋红）。
     */
    public double tint = 0.0; // 默认不偏
    /**
     * 白平衡开关。
     */
    public boolean wbEnabled = true; // 默认打开

    // ---------------- 白平衡 ----------------
    /**
     * 红通道微调。
     */
    public double wbShiftR = 0.0; // 红微调
    /**
     * 绿通道微调。
     */
    public double wbShiftG = 0.0; // 绿微调
    /**
     * 蓝通道微调。
     */
    public double wbShiftB = 0.0; // 蓝微调
    /**
     * 曝光补偿 EV。
     */
    public double exposure = 0.0; // 曝光
    /**
     * 对比度 -100..100。
     */
    public double contrast = 0.0; // 对比
    /**
     * 高光 -100..100。
     */
    public double highlights = 0.0; // 高光

    // ---------------- 明暗 ----------------
    /**
     * 阴影 -100..100。
     */
    public double shadows = 0.0; // 阴影
    /**
     * 白色色阶。
     */
    public double whites = 0.0; // 白阶
    /**
     * 黑色色阶。
     */
    public double blacks = 0.0; // 黑阶
    /**
     * 亮度。
     */
    public double brightness = 0.0; // 亮度
    /**
     * 伽马 0.1..3.0。
     */
    public double gamma = 1.0; // 伽马
    /**
     * 输入黑场 0..0.5。
     */
    public double blackPoint = 0.0; // 输入黑场
    /**
     * 输入白场 0.5..1。
     */
    public double whitePoint = 1.0; // 输入白场
    /**
     * 曲线集合。
     */
    public CurveSet curve = new CurveSet(); // 曲线
    /**
     * 饱和度。
     */
    public double saturation = 0.0; // 饱和
    /**
     * 自然饱和度。
     */
    public double vibrance = 0.0; // 自然饱和
    /**
     * 全局色相偏移。
     */
    public double hueShift = 0.0; // 色相

    // ---------------- 颜色 ----------------
    /**
     * 阴影 RGB 平衡。
     */
    public double[] colorBalanceShadow = {0, 0, 0}; // 阴影三通道
    /**
     * 中间调 RGB 平衡。
     */
    public double[] colorBalanceMid = {0, 0, 0};    // 中间调三通道
    /**
     * 高光 RGB 平衡。
     */
    public double[] colorBalanceHigh = {0, 0, 0};   // 高光三通道
    /**
     * 分离色调开关。
     */
    public boolean splitToneEnabled = false; // 分离色调
    /**
     * 阴影色相。
     */
    public double splitShadowHue = 220.0; // 阴影色相
    /**
     * 阴影饱和。
     */
    public double splitShadowSat = 0.0; // 阴影饱和
    /**
     * 高光色相。
     */
    public double splitHighlightHue = 45.0; // 高光色相
    /**
     * 高光饱和。
     */
    public double splitHighlightSat = 0.0; // 高光饱和
    /**
     * 分离平衡。
     */
    public double splitBalance = 0.0; // 平衡
    /**
     * 八色区 HSL。
     */
    public HslBand[] hsl = newHsl(); // 构造时创建八个区
    /**
     * 清晰度。
     */
    public double clarity = 0.0; // 清晰度
    /**
     * 去雾。
     */
    public double dehaze = 0.0; // 去雾
    /**
     * 纹理。
     */
    public double texture = 0.0; // 纹理

    // ---------------- 细节 ----------------
    /**
     * 锐化强度。
     */
    public double sharpenAmount = 0.0; // 锐化强度
    /**
     * 锐化半径。
     */
    public double sharpenRadius = 1.0; // 锐化半径
    /**
     * 锐化阈值。
     */
    public double sharpenThreshold = 0.0; // 锐化阈值
    /**
     * 亮度降噪。
     */
    public double denoiseLuma = 0.0; // 亮度降噪
    /**
     * 色彩降噪。
     */
    public double denoiseChroma = 0.0; // 色彩降噪
    /**
     * 胶片 id。
     */
    public String filmStock = "none"; // 默认无
    /**
     * 胶片强度 0..1。
     */
    public double filmStrength = 1.0; // 强度
    /**
     * 胶片曝光。
     */
    public double filmExposure = 0.0; // 胶片曝光

    // ---------------- 胶片 ----------------
    /**
     * 自动测光。
     */
    public boolean autoExposure = false; // 自动测光
    /**
     * 相纸 id。
     */
    public String printStock = "none"; // 默认无
    /**
     * 放大机曝光。
     */
    public double printExposure = 0.0; // 放大曝光
    /**
     * 黄滤镜偏移。
     */
    public double printY = 0.0; // 黄滤镜
    /**
     * 洋红滤镜偏移。
     */
    public double printM = 0.0; // 洋红滤镜
    /**
     * 预闪。
     */
    public double preflash = 0.0; // 预闪
    /**
     * 颗粒开关。
     */
    public boolean grainEnabled = false; // 颗粒
    /**
     * 颗粒强度。
     */
    public double grainAmount = 25.0; // 颗粒强度
    /**
     * 颗粒大小。
     */
    public double grainSize = 1.0; // 颗粒大小
    /**
     * 颗粒粗糙度。
     */
    public double grainRoughness = 50.0; // 颗粒粗糙
    /**
     * 彩色颗粒比例。
     */
    public double grainColor = 0.0; // 彩色颗粒
    /**
     * 光晕开关。
     */
    public boolean halationEnabled = false; // 光晕
    /**
     * 光晕强度。
     */
    public double halationAmount = 40.0; // 光晕强度
    /**
     * 光晕范围。
     */
    public double halationScale = 1.0; // 光晕范围
    /**
     * 高光保护。
     */
    public double halationProtect = 4.0; // 高光保护
    /**
     * 眩光开关。
     */
    public boolean glareEnabled = false; // 眩光
    /**
     * 眩光强度。
     */
    public double glareAmount = 20.0; // 眩光强度
    /**
     * 眩光阈值。
     */
    public double glareThreshold = 70.0; // 眩光阈值
    /**
     * 柔光镜开关。
     */
    public boolean diffusionEnabled = false; // 柔光镜
    /**
     * 柔光镜类型 0 黑柔 1 白柔 2 珠光。
     */
    public int diffusionType = 0; // 类型
    /**
     * 柔光强度。
     */
    public double diffusionStrength = 35.0; // 强度
    /**
     * 对比遮罩开关。
     */
    public boolean contrastMaskEnabled = false; // 对比遮罩
    /**
     * 高光扩展。
     */
    public double contrastMaskHighlights = 0.0; // 高光扩展
    /**
     * 阴影压缩。
     */
    public double contrastMaskShadows = 0.0; // 阴影压缩
    /**
     * 场景宽容度开关。
     */
    public boolean sceneLatitudeEnabled = false; // 宽容度
    /**
     * 高光容纳。
     */
    public double sceneHighRoom = 0.0; // 高光容纳
    /**
     * 阴影容纳。
     */
    public double sceneShadowRoom = 0.0; // 阴影容纳
    /**
     * 过渡柔和度。
     */
    public double sceneRolloff = 2.0; // 过渡柔和
    /**
     * 镜头柔化。
     */
    public double lensBlur = 0.0; // 镜头柔化
    /**
     * 扩展动态范围。
     */
    public boolean edrEnabled = false; // EDR
    /**
     * 暗角开关。
     */
    public boolean vignetteEnabled = false; // 暗角
    /**
     * 暗角强度。
     */
    public double vignetteAmount = 0.0; // 强度
    /**
     * 暗角中心。
     */
    public double vignetteMidpoint = 50.0; // 中心
    /**
     * 暗角羽化。
     */
    public double vignetteFeather = 60.0; // 羽化
    /**
     * 特效类型。
     */
    public int effectType = EFFECT_NONE; // 特效
    /**
     * 特效强度。
     */
    public double effectAmount = 50.0; // 强度
    /**
     * 模糊半径等。
     */
    public double effectRadius = 8.0; // 半径

    // ---------------- 特效 ----------------
    /**
     * 动感模糊角度。
     */
    public double effectAngle = 0.0; // 角度
    /**
     * 色调分离级数。
     */
    public int posterizeLevels = 8; // 级数
    /**
     * 二值化阈值。
     */
    public int thresholdValue = 128; // 阈值
    /**
     * 自适应阈值。
     */
    public boolean thresholdAdaptive = false; // 自适应
    /**
     * Sobel 叠加。
     */
    public boolean sobelOverlay = false; // 叠加
    /**
     * 像素块大小。
     */
    public double pixelSize = 12.0; // 像素块
    /**
     * 双色调暗部颜色（0xAARRGGBB）。
     */
    public int duotoneShadow = 0xFF182654; // 暗部色
    /**
     * 双色调亮部颜色。
     */
    public int duotoneHighlight = 0xFFF4C678; // 亮部色
    /**
     * 柔光阈值。
     */
    public double softGlowThreshold = 60.0; // 柔光阈值
    /**
     * CV 总开关。
     */
    public boolean cvEnabled = false; // CV
    /**
     * 是否灰度化。
     */
    public boolean cvUseGray = true; // 先灰度
    /**
     * 灰度权重 R。
     */
    public int grayWeightR = 1; // 红权重

    // ---------------- 视觉工具 ----------------
    /**
     * 灰度权重 G。
     */
    public int grayWeightG = 1; // 绿权重
    /**
     * 灰度权重 B。
     */
    public int grayWeightB = 1; // 蓝权重
    /**
     * 均值滤波半径。
     */
    public int meanRadius = 0; // 均值半径
    /**
     * CV 伽马。
     */
    public double cvGamma = 1.0; // CV 伽马
    /**
     * CV 函数变换。
     */
    public int cvToneFunction = TONE_LOG; // 函数变换
    /**
     * CV 函数参数。
     */
    public int cvToneParam = 50; // 函数参数
    /**
     * 人脸检测开关。
     */
    public boolean faceDetectEnabled = false; // 人脸检测
    /**
     * 人脸增强开关。
     */
    public boolean faceEnhance = false; // 人脸增强
    /**
     * 水印开关。
     */
    public boolean wmEnabled = false; // 水印
    /**
     * 文字水印内容。
     */
    public String wmText = ""; // 文字
    /**
     * 水印字体。
     */
    public String wmFontFamily = "Microsoft YaHei"; // 字体

    // ---------------- 水印 ----------------
    /**
     * 字号（短边百分比）。
     */
    public double wmSize = 4.0; // 字号
    /**
     * 水印颜色（0xAARRGGBB）。
     */
    public int wmColor = 0xD2FFFFFF; // 颜色
    /**
     * 不透明度 0..100。
     */
    public double wmOpacity = 70.0; // 透明度
    /**
     * 水印位置 0..8 九宫格，9=平铺。
     */
    public int wmPosition = 8; // 默认右下
    /**
     * 旋转角度。
     */
    public double wmRotation = 0.0; // 旋转
    /**
     * 边距百分比。
     */
    public double wmMargin = 3.0; // 边距
    /**
     * 是否平铺。
     */
    public boolean wmTile = false; // 平铺
    /**
     * 图片水印路径。
     */
    public String wmImagePath = ""; // 图片水印
    /**
     * 图片水印宽度百分比。
     */
    public double wmImageScale = 15.0; // 图片宽度
    /**
     * JPEG 质量。
     */
    public int exportQuality = 95; // 质量
    /**
     * 默认导出格式。
     */
    public String exportFormat = "jpg"; // 格式
    /**
     * 保留元数据。
     */
    public boolean exportKeepMetadata = true; // 元数据

    // ---------------- 导出 ----------------
    /**
     * 文件名模板。
     */
    public String exportFileNamePattern = "%name%_%film%"; // 文件名模板

    /**
     * 构造：兜底创建八个色相区，防止字段初始化顺序的坑。
     */
    public XuParams() { // 构造
        hsl = newHsl(); // 再建一次也无妨，徐某求稳
    }

    /**
     * 内部：创建八个空色区。
     */
    private static HslBand[] newHsl() { // 八色区
        HslBand[] bands = new HslBand[8]; // 八格
        for (int i = 0; i < 8; i++) {     // 逐个
            bands[i] = new HslBand();     // 新建
        }
        return bands;                     // 返回
    }

    /**
     * 内部：曲线转 JSON 数组。
     */
    private static List<Object> curveToJson(List<CurvePoint> pts) { // 点列表序列化
        List<Object> a = new ArrayList<>(); // 数组
        for (CurvePoint p : pts) {          // 遍历
            Map<String, Object> item = new LinkedHashMap<>(); // 单点
            item.put("x", p.x);
            item.put("y", p.y);          // 坐标
            a.add(item);                                     // 加入
        }
        return a; // 返回
    }

    /**
     * 内部：三元数组转 JSON。
     */
    private static List<Object> tripleToJson(double[] v) { // 三通道
        List<Object> a = new ArrayList<>(); // 数组
        a.add(v[0]);
        a.add(v[1]);
        a.add(v[2]); // 三个值
        return a; // 返回
    }

    /**
     * 内部：读数字成 double。
     */
    private static double toDouble(Object v, double def) { // 容错转换
        if (v instanceof Number) {  // 是数字
            return ((Number) v).doubleValue(); // 取值
        }
        return def; // 否则默认
    }

    /**
     * 内部：读整数。
     */
    private static int getInt(Map<String, Object> o, String key, int def) { // 容错读 int
        Object v = o.get(key);              // 取值
        if (v instanceof Number) {          // 数字
            return ((Number) v).intValue(); // 转 int
        }
        return def;                         // 默认
    }

    /**
     * 内部：读浮点。
     */
    private static double getDouble(Map<String, Object> o, String key, double def) { // 容错读 double
        Object v = o.get(key);              // 取值
        if (v instanceof Number) {          // 数字
            return ((Number) v).doubleValue(); // 转 double
        }
        return def;                         // 默认
    }

    /**
     * 内部：读布尔。
     */
    private static boolean getBool(Map<String, Object> o, String key, boolean def) { // 容错读 boolean
        Object v = o.get(key);           // 取值
        if (v instanceof Boolean) {      // 是布尔
            return (Boolean) v;          // 转
        }
        return def;                      // 默认
    }

    /**
     * 内部：读字符串。
     */
    private static String getString(Map<String, Object> o, String key, String def) { // 容错读字符串
        Object v = o.get(key);           // 取值
        if (v instanceof String) {       // 是字符串
            return (String) v;           // 转
        }
        return def;                      // 默认
    }

    /**
     * 内部：读三元素数组。
     */
    private static double[] getTriple(Map<String, Object> o, String key, double[] def) { // 容错读三元组
        Object v = o.get(key);                        // 取值
        if (!(v instanceof List)) {                   // 不是数组
            return def;                               // 返回默认
        }
        List<?> a = (List<?>) v;                      // 转型
        if (a.size() < 3) {                           // 不够三值
            return def;                               // 返回默认
        }
        return new double[]{toDouble(a.get(0), def[0]), toDouble(a.get(1), def[1]), toDouble(a.get(2), def[2])}; // 三个值
    }

    /**
     * 内部：读取曲线数组。
     */
    private static List<CurvePoint> readCurve(Object n, List<CurvePoint> fallback) { // 曲线反序列化
        if (!(n instanceof List)) {        // 不是数组
            return fallback;               // 返回默认
        }
        List<?> a = (List<?>) n;           // 转型
        if (a.size() < 2) {                // 少于两点
            return fallback;               // 返回默认
        }
        List<CurvePoint> pts = new ArrayList<>(); // 结果
        for (Object item : a) {            // 遍历
            if (item instanceof Map) {     // 是对象
                Map<?, ?> p = (Map<?, ?>) item; // 转型
                Object x = p.get("x");     // 横
                Object y = p.get("y");     // 纵
                if (x instanceof Number && y instanceof Number) { // 两值都在
                    pts.add(new CurvePoint(((Number) x).doubleValue(), ((Number) y).doubleValue())); // 加入
                }
            }
        }
        return pts.size() >= 2 ? pts : fallback; // 至少两点才算数
    }

    /**
     * 规范化曲线：钳制、按 X 排序、去掉重复点，不足两点退回线性。
     */
    public static void normalizeCurve(List<CurvePoint> pts) { // 曲线整理
        if (pts == null || pts.size() < 2) {                  // 点太少
            pts.clear();                                      // 清空
            pts.add(new CurvePoint(0, 0));                    // 起点
            pts.add(new CurvePoint(1, 1));                    // 终点
            return;                                           // 结束
        }
        for (CurvePoint p : pts) {                            // 钳制每点
            p.x = XuMath.clamp(p.x, 0, 1);                    // 横坐标
            p.y = XuMath.clamp(p.y, 0, 1);                    // 纵坐标
        }
        pts.sort((a, b) -> Double.compare(a.x, b.x));         // 按横坐标升序
        List<CurvePoint> filtered = new ArrayList<>();        // 去重结果
        for (CurvePoint p : pts) {                            // 遍历
            if (filtered.isEmpty() || Math.abs(p.x - filtered.get(filtered.size() - 1).x) > 1e-4) { // 不重复
                filtered.add(p);                              // 保留
            }
        }
        if (filtered.size() < 2) {                            // 过滤后不足
            filtered.clear();                                 // 清空
            filtered.add(new CurvePoint(0, 0));               // 线性端点
            filtered.add(new CurvePoint(1, 1));               // 线性端点
        }
        pts.clear();                                          // 写回
        pts.addAll(filtered);                                 // 写回
    }

    /**
     * Fritsch-Carlson 单调三次 Hermite 求值，保证不过冲。
     */
    public static double sampleCurve(List<CurvePoint> points, double x) { // 采样曲线
        List<CurvePoint> pts = new ArrayList<>();          // 复制
        for (CurvePoint p : points) {                      // 深拷贝
            pts.add(p.copy());                             // 添加
        }
        normalizeCurve(pts);                               // 规范化
        return monotoneCurve(pts, XuMath.clamp(x, 0, 1));  // 求值
    }

    /**
     * 内部：真正的 Hermite 插值。
     */
    private static double monotoneCurve(List<CurvePoint> pts, double x) { // 核心算法
        int n = pts.size();                                  // 点数
        if (n == 0) {                                        // 空
            return x;                                        // 恒等
        }
        if (n == 1) {                                        // 单点
            return pts.get(0).y;                             // 常数
        }
        if (x <= pts.get(0).x) {                             // 左外
            return pts.get(0).y;                             // 端点值
        }
        if (x >= pts.get(n - 1).x) {                         // 右外
            return pts.get(n - 1).y;                         // 端点值
        }
        int i = 0;                                           // 区间索引
        while (i < n - 2 && x > pts.get(i + 1).x) {          // 找区间
            i++;                                             // 前进
        }
        double x0 = pts.get(i).x;
        double x1 = pts.get(i + 1).x; // 区间端点
        double y0 = pts.get(i).y;
        double y1 = pts.get(i + 1).y; // 区间端点
        double h = Math.max(1e-6, x1 - x0);                  // 宽度防零除
        double t = (x - x0) / h;                             // 归一位置
        double d0 = i > 0 ? (y0 - pts.get(i - 1).y) / Math.max(1e-6, x0 - pts.get(i - 1).x) : (y1 - y0) / h; // 左切线
        double d1 = i + 2 < n ? (pts.get(i + 2).y - y1) / Math.max(1e-6, pts.get(i + 2).x - x1) : (y1 - y0) / h; // 右切线
        double slope = (y1 - y0) / h;                        // 平均斜率
        double m0 = d0 * slope <= 0 ? 0 : d0;                // 限制切线防过冲
        double m1 = d1 * slope <= 0 ? 0 : d1;                // 限制切线防过冲
        double t2 = t * t;                                   // t 平方
        double t3 = t2 * t;                                  // t 立方
        double h00 = 2 * t3 - 3 * t2 + 1;                    // Hermite 基
        double h10 = t3 - 2 * t2 + t;                        // Hermite 基
        double h01 = -2 * t3 + 3 * t2;                       // Hermite 基
        double h11 = t3 - t2;                                // Hermite 基
        double value = h00 * y0 + h10 * h * m0 + h01 * y1 + h11 * h * m1; // 求值
        return XuMath.clamp(value, 0, 1);                    // 钳制输出
    }

    /**
     * 把曲线展开成 256 项 LUT。
     */
    public static int[] buildCurveLut(List<CurvePoint> points) { // 查找表
        int[] lut = new int[256];                                // 结果
        for (int i = 0; i < 256; i++) {                          // 逐级
            lut[i] = (int) Math.round(XuMath.clamp(sampleCurve(points, i / 255.0), 0, 1) * 255.0); // 采样
        }
        return lut;                                              // 返回
    }

    /**
     * 恢复出厂默认：新建一份再逐字段拷贝，避免漏字段。
     */
    public void reset() { // 重置
        copyFrom(new XuParams()); // 拿默认实例反向抄回来
    }

    /**
     * 从另一份参数深拷贝。
     */
    public void copyFrom(XuParams o) { // 徐某把每个字段都点了名
        quarterTurns = o.quarterTurns;
        straighten = o.straighten;
        flipH = o.flipH;
        flipV = o.flipV; // 几何
        cropEnabled = o.cropEnabled;
        cropX = o.cropX;
        cropY = o.cropY;
        cropW = o.cropW;
        cropH = o.cropH; // 裁剪
        resizeEnabled = o.resizeEnabled;
        resizeWidth = o.resizeWidth;
        resizeHeight = o.resizeHeight; // 缩放
        resizeKeepAspect = o.resizeKeepAspect;
        colorSpace = o.colorSpace; // 比例与色彩空间
        temperature = o.temperature;
        tint = o.tint;
        wbEnabled = o.wbEnabled; // 白平衡
        wbShiftR = o.wbShiftR;
        wbShiftG = o.wbShiftG;
        wbShiftB = o.wbShiftB; // 微调
        exposure = o.exposure;
        contrast = o.contrast;
        highlights = o.highlights;
        shadows = o.shadows; // 明暗
        whites = o.whites;
        blacks = o.blacks;
        brightness = o.brightness;
        gamma = o.gamma; // 明暗续
        blackPoint = o.blackPoint;
        whitePoint = o.whitePoint;
        curve = o.curve.copy(); // 黑白场与曲线
        saturation = o.saturation;
        vibrance = o.vibrance;
        hueShift = o.hueShift; // 颜色
        colorBalanceShadow = o.colorBalanceShadow.clone();
        colorBalanceMid = o.colorBalanceMid.clone(); // 平衡
        colorBalanceHigh = o.colorBalanceHigh.clone(); // 高光平衡
        splitToneEnabled = o.splitToneEnabled;
        splitShadowHue = o.splitShadowHue;
        splitShadowSat = o.splitShadowSat; // 分离
        splitHighlightHue = o.splitHighlightHue;
        splitHighlightSat = o.splitHighlightSat;
        splitBalance = o.splitBalance; // 分离续
        for (int i = 0; i < 8; i++) {
            hsl[i] = o.hsl[i].copy();
        } // 八色区逐个复制
        clarity = o.clarity;
        dehaze = o.dehaze;
        texture = o.texture; // 细节
        sharpenAmount = o.sharpenAmount;
        sharpenRadius = o.sharpenRadius;
        sharpenThreshold = o.sharpenThreshold; // 锐化
        denoiseLuma = o.denoiseLuma;
        denoiseChroma = o.denoiseChroma; // 降噪
        filmStock = o.filmStock;
        filmStrength = o.filmStrength;
        filmExposure = o.filmExposure;
        autoExposure = o.autoExposure; // 胶片
        printStock = o.printStock;
        printExposure = o.printExposure;
        printY = o.printY;
        printM = o.printM;
        preflash = o.preflash; // 相纸
        grainEnabled = o.grainEnabled;
        grainAmount = o.grainAmount;
        grainSize = o.grainSize; // 颗粒
        grainRoughness = o.grainRoughness;
        grainColor = o.grainColor; // 颗粒续
        halationEnabled = o.halationEnabled;
        halationAmount = o.halationAmount;
        halationScale = o.halationScale;
        halationProtect = o.halationProtect; // 光晕
        glareEnabled = o.glareEnabled;
        glareAmount = o.glareAmount;
        glareThreshold = o.glareThreshold; // 眩光
        diffusionEnabled = o.diffusionEnabled;
        diffusionType = o.diffusionType;
        diffusionStrength = o.diffusionStrength; // 柔光镜
        contrastMaskEnabled = o.contrastMaskEnabled;
        contrastMaskHighlights = o.contrastMaskHighlights;
        contrastMaskShadows = o.contrastMaskShadows; // 遮罩
        sceneLatitudeEnabled = o.sceneLatitudeEnabled;
        sceneHighRoom = o.sceneHighRoom;
        sceneShadowRoom = o.sceneShadowRoom;
        sceneRolloff = o.sceneRolloff; // 宽容度
        lensBlur = o.lensBlur;
        edrEnabled = o.edrEnabled; // 镜头与 EDR
        vignetteEnabled = o.vignetteEnabled;
        vignetteAmount = o.vignetteAmount;
        vignetteMidpoint = o.vignetteMidpoint;
        vignetteFeather = o.vignetteFeather; // 暗角
        effectType = o.effectType;
        effectAmount = o.effectAmount;
        effectRadius = o.effectRadius;
        effectAngle = o.effectAngle; // 特效
        posterizeLevels = o.posterizeLevels;
        thresholdValue = o.thresholdValue;
        thresholdAdaptive = o.thresholdAdaptive; // 特效续
        sobelOverlay = o.sobelOverlay;
        pixelSize = o.pixelSize;
        duotoneShadow = o.duotoneShadow;
        duotoneHighlight = o.duotoneHighlight;
        softGlowThreshold = o.softGlowThreshold; // 特效续
        cvEnabled = o.cvEnabled;
        cvUseGray = o.cvUseGray;
        grayWeightR = o.grayWeightR;
        grayWeightG = o.grayWeightG;
        grayWeightB = o.grayWeightB; // CV
        meanRadius = o.meanRadius;
        cvGamma = o.cvGamma;
        cvToneFunction = o.cvToneFunction;
        cvToneParam = o.cvToneParam; // CV 续
        faceDetectEnabled = o.faceDetectEnabled;
        faceEnhance = o.faceEnhance; // 人脸
        wmEnabled = o.wmEnabled;
        wmText = o.wmText;
        wmFontFamily = o.wmFontFamily;
        wmSize = o.wmSize;
        wmColor = o.wmColor; // 水印
        wmOpacity = o.wmOpacity;
        wmPosition = o.wmPosition;
        wmRotation = o.wmRotation;
        wmMargin = o.wmMargin;
        wmTile = o.wmTile; // 水印续
        wmImagePath = o.wmImagePath;
        wmImageScale = o.wmImageScale; // 图片水印
        exportQuality = o.exportQuality;
        exportFormat = o.exportFormat;
        exportKeepMetadata = o.exportKeepMetadata;
        exportFileNamePattern = o.exportFileNamePattern; // 导出
    }

    /**
     * 深拷贝一份参数。
     */
    public XuParams clone() { // 徐某把 clone 写成正经方法
        XuParams p = new XuParams(); // 新实例
        p.copyFrom(this);            // 抄过来
        return p;                    // 交回
    }

    /**
     * 参数完全相等（比较序列化文本，简单可靠）。
     */
    public boolean sameAs(XuParams o) { // 相等判断
        if (o == null) {                // 空不等
            return false;               // 直接否
        }
        return XuJson.write(toJson(), false).equals(XuJson.write(o.toJson(), false)); // 比文本
    }

    /**
     * 转成有序 JSON 对象，供预设、设置、撤销使用。
     */
    public Map<String, Object> toJson() { // 手写序列化，字段一个不少
        Map<String, Object> o = new LinkedHashMap<>(); // 结果对象
        o.put("quarterTurns", quarterTurns);
        o.put("straighten", straighten);
        o.put("flipH", flipH);
        o.put("flipV", flipV); // 几何
        o.put("cropEnabled", cropEnabled);
        o.put("cropX", cropX);
        o.put("cropY", cropY);
        o.put("cropW", cropW);
        o.put("cropH", cropH); // 裁剪
        o.put("resizeEnabled", resizeEnabled);
        o.put("resizeWidth", resizeWidth);
        o.put("resizeHeight", resizeHeight); // 缩放
        o.put("resizeKeepAspect", resizeKeepAspect);
        o.put("colorSpace", colorSpace); // 比例与空间
        o.put("temperature", temperature);
        o.put("tint", tint);
        o.put("wbEnabled", wbEnabled); // 白平衡
        o.put("wbShiftR", wbShiftR);
        o.put("wbShiftG", wbShiftG);
        o.put("wbShiftB", wbShiftB); // 微调
        o.put("exposure", exposure);
        o.put("contrast", contrast);
        o.put("highlights", highlights);
        o.put("shadows", shadows); // 明暗
        o.put("whites", whites);
        o.put("blacks", blacks);
        o.put("brightness", brightness);
        o.put("gamma", gamma); // 明暗续
        o.put("blackPoint", blackPoint);
        o.put("whitePoint", whitePoint); // 黑白场
        Map<String, Object> c = new LinkedHashMap<>(); // 曲线对象
        c.put("enabled", curve.enabled);               // 开关
        c.put("rgb", curveToJson(curve.rgb));
        c.put("red", curveToJson(curve.red)); // 主与红
        c.put("green", curveToJson(curve.green));
        c.put("blue", curveToJson(curve.blue)); // 绿与蓝
        o.put("curve", c); // 挂上曲线
        o.put("saturation", saturation);
        o.put("vibrance", vibrance);
        o.put("hueShift", hueShift); // 颜色
        o.put("colorBalanceShadow", tripleToJson(colorBalanceShadow));
        o.put("colorBalanceMid", tripleToJson(colorBalanceMid)); // 平衡
        o.put("colorBalanceHigh", tripleToJson(colorBalanceHigh)); // 高光平衡
        o.put("splitToneEnabled", splitToneEnabled);
        o.put("splitShadowHue", splitShadowHue);
        o.put("splitShadowSat", splitShadowSat); // 分离
        o.put("splitHighlightHue", splitHighlightHue);
        o.put("splitHighlightSat", splitHighlightSat);
        o.put("splitBalance", splitBalance); // 分离续
        List<Object> hslList = new ArrayList<>(); // 八色区数组
        for (int i = 0; i < 8; i++) {             // 逐个
            List<Object> band = new ArrayList<>(); // 单区
            band.add(hsl[i].hue);
            band.add(hsl[i].saturation);
            band.add(hsl[i].luminance); // 三值
            hslList.add(band);                     // 加入
        }
        o.put("hsl", hslList); // 挂上
        o.put("clarity", clarity);
        o.put("dehaze", dehaze);
        o.put("texture", texture); // 细节
        o.put("sharpenAmount", sharpenAmount);
        o.put("sharpenRadius", sharpenRadius);
        o.put("sharpenThreshold", sharpenThreshold); // 锐化
        o.put("denoiseLuma", denoiseLuma);
        o.put("denoiseChroma", denoiseChroma); // 降噪
        o.put("filmStock", filmStock);
        o.put("filmStrength", filmStrength);
        o.put("filmExposure", filmExposure);
        o.put("autoExposure", autoExposure); // 胶片
        o.put("printStock", printStock);
        o.put("printExposure", printExposure);
        o.put("printY", printY);
        o.put("printM", printM);
        o.put("preflash", preflash); // 相纸
        o.put("grainEnabled", grainEnabled);
        o.put("grainAmount", grainAmount);
        o.put("grainSize", grainSize); // 颗粒
        o.put("grainRoughness", grainRoughness);
        o.put("grainColor", grainColor); // 颗粒续
        o.put("halationEnabled", halationEnabled);
        o.put("halationAmount", halationAmount);
        o.put("halationScale", halationScale);
        o.put("halationProtect", halationProtect); // 光晕
        o.put("glareEnabled", glareEnabled);
        o.put("glareAmount", glareAmount);
        o.put("glareThreshold", glareThreshold); // 眩光
        o.put("diffusionEnabled", diffusionEnabled);
        o.put("diffusionType", diffusionType);
        o.put("diffusionStrength", diffusionStrength); // 柔光镜
        o.put("contrastMaskEnabled", contrastMaskEnabled);
        o.put("contrastMaskHighlights", contrastMaskHighlights);
        o.put("contrastMaskShadows", contrastMaskShadows); // 遮罩
        o.put("sceneLatitudeEnabled", sceneLatitudeEnabled);
        o.put("sceneHighRoom", sceneHighRoom);
        o.put("sceneShadowRoom", sceneShadowRoom);
        o.put("sceneRolloff", sceneRolloff); // 宽容度
        o.put("lensBlur", lensBlur);
        o.put("edrEnabled", edrEnabled); // 镜头与 EDR
        o.put("vignetteEnabled", vignetteEnabled);
        o.put("vignetteAmount", vignetteAmount);
        o.put("vignetteMidpoint", vignetteMidpoint);
        o.put("vignetteFeather", vignetteFeather); // 暗角
        o.put("effectType", effectType);
        o.put("effectAmount", effectAmount);
        o.put("effectRadius", effectRadius);
        o.put("effectAngle", effectAngle); // 特效
        o.put("posterizeLevels", posterizeLevels);
        o.put("thresholdValue", thresholdValue);
        o.put("thresholdAdaptive", thresholdAdaptive); // 特效续
        o.put("sobelOverlay", sobelOverlay);
        o.put("pixelSize", pixelSize); // 特效续
        o.put("duotoneShadow", duotoneShadow);
        o.put("duotoneHighlight", duotoneHighlight);
        o.put("softGlowThreshold", softGlowThreshold); // 特效续
        o.put("cvEnabled", cvEnabled);
        o.put("cvUseGray", cvUseGray);
        o.put("grayWeightR", grayWeightR);
        o.put("grayWeightG", grayWeightG);
        o.put("grayWeightB", grayWeightB); // CV
        o.put("meanRadius", meanRadius);
        o.put("cvGamma", cvGamma);
        o.put("cvToneFunction", cvToneFunction);
        o.put("cvToneParam", cvToneParam); // CV 续
        o.put("faceDetectEnabled", faceDetectEnabled);
        o.put("faceEnhance", faceEnhance); // 人脸
        o.put("wmEnabled", wmEnabled);
        o.put("wmText", wmText);
        o.put("wmFontFamily", wmFontFamily);
        o.put("wmSize", wmSize); // 水印
        o.put("wmColor", wmColor);
        o.put("wmOpacity", wmOpacity);
        o.put("wmPosition", wmPosition);
        o.put("wmRotation", wmRotation); // 水印续
        o.put("wmMargin", wmMargin);
        o.put("wmTile", wmTile);
        o.put("wmImagePath", wmImagePath);
        o.put("wmImageScale", wmImageScale); // 水印续
        o.put("exportQuality", exportQuality);
        o.put("exportFormat", exportFormat); // 导出
        o.put("exportKeepMetadata", exportKeepMetadata);
        o.put("exportFileNamePattern", exportFileNamePattern); // 导出续
        return o; // 交回
    }

    // ---------------- 曲线数学（徐某从原作逐行搬来） ----------------

    /**
     * 从 JSON 读取；缺失字段保持当前默认值，保证老预设还能用。
     */
    public void fromJson(Map<String, Object> o) { // 手写反序列化
        if (o == null) { // 空对象
            return;      // 什么也不改
        }
        quarterTurns = getInt(o, "quarterTurns", quarterTurns);
        straighten = getDouble(o, "straighten", straighten); // 几何
        flipH = getBool(o, "flipH", flipH);
        flipV = getBool(o, "flipV", flipV); // 翻转
        cropEnabled = getBool(o, "cropEnabled", cropEnabled);
        cropX = getDouble(o, "cropX", cropX); // 裁剪
        cropY = getDouble(o, "cropY", cropY);
        cropW = getDouble(o, "cropW", cropW);
        cropH = getDouble(o, "cropH", cropH); // 裁剪续
        resizeEnabled = getBool(o, "resizeEnabled", resizeEnabled);
        resizeWidth = getInt(o, "resizeWidth", resizeWidth); // 缩放
        resizeHeight = getInt(o, "resizeHeight", resizeHeight);
        resizeKeepAspect = getBool(o, "resizeKeepAspect", resizeKeepAspect); // 缩放续
        colorSpace = getString(o, "colorSpace", colorSpace); // 色彩空间
        temperature = getDouble(o, "temperature", temperature);
        tint = getDouble(o, "tint", tint); // 白平衡
        wbEnabled = getBool(o, "wbEnabled", wbEnabled); // 开关
        wbShiftR = getDouble(o, "wbShiftR", wbShiftR);
        wbShiftG = getDouble(o, "wbShiftG", wbShiftG);
        wbShiftB = getDouble(o, "wbShiftB", wbShiftB); // 微调
        exposure = getDouble(o, "exposure", exposure);
        contrast = getDouble(o, "contrast", contrast); // 明暗
        highlights = getDouble(o, "highlights", highlights);
        shadows = getDouble(o, "shadows", shadows); // 明暗续
        whites = getDouble(o, "whites", whites);
        blacks = getDouble(o, "blacks", blacks); // 黑白阶
        brightness = getDouble(o, "brightness", brightness);
        gamma = getDouble(o, "gamma", gamma); // 亮度伽马
        blackPoint = getDouble(o, "blackPoint", blackPoint);
        whitePoint = getDouble(o, "whitePoint", whitePoint); // 黑白场
        Object curveObj = o.get("curve"); // 曲线对象
        if (curveObj instanceof Map) {    // 是对象才读
            @SuppressWarnings("unchecked") // 徐某确认过形状
            Map<String, Object> co = (Map<String, Object>) curveObj; // 转型
            curve.enabled = getBool(co, "enabled", curve.enabled);   // 开关
            curve.rgb = readCurve(co.get("rgb"), curve.rgb);         // 主曲线
            curve.red = readCurve(co.get("red"), curve.red);         // 红
            curve.green = readCurve(co.get("green"), curve.green);   // 绿
            curve.blue = readCurve(co.get("blue"), curve.blue);      // 蓝
        }
        saturation = getDouble(o, "saturation", saturation);
        vibrance = getDouble(o, "vibrance", vibrance); // 颜色
        hueShift = getDouble(o, "hueShift", hueShift); // 色相
        colorBalanceShadow = getTriple(o, "colorBalanceShadow", colorBalanceShadow); // 阴影平衡
        colorBalanceMid = getTriple(o, "colorBalanceMid", colorBalanceMid);          // 中间调
        colorBalanceHigh = getTriple(o, "colorBalanceHigh", colorBalanceHigh);       // 高光
        splitToneEnabled = getBool(o, "splitToneEnabled", splitToneEnabled); // 分离开关
        splitShadowHue = getDouble(o, "splitShadowHue", splitShadowHue); // 阴影色相
        splitShadowSat = getDouble(o, "splitShadowSat", splitShadowSat); // 阴影饱和
        splitHighlightHue = getDouble(o, "splitHighlightHue", splitHighlightHue); // 高光色相
        splitHighlightSat = getDouble(o, "splitHighlightSat", splitHighlightSat); // 高光饱和
        splitBalance = getDouble(o, "splitBalance", splitBalance); // 平衡
        Object hslObj = o.get("hsl"); // 八色区
        if (hslObj instanceof List) {  // 是数组才读
            List<?> ha = (List<?>) hslObj; // 转型
            for (int i = 0; i < 8 && i < ha.size(); i++) { // 逐个
                Object bandObj = ha.get(i);                // 单区
                if (bandObj instanceof List) {             // 是数组
                    List<?> band = (List<?>) bandObj;      // 转型
                    if (band.size() >= 3) {                // 至少三值
                        hsl[i].hue = toDouble(band.get(0), hsl[i].hue); // 色相
                        hsl[i].saturation = toDouble(band.get(1), hsl[i].saturation); // 饱和
                        hsl[i].luminance = toDouble(band.get(2), hsl[i].luminance); // 明度
                    }
                }
            }
        }
        clarity = getDouble(o, "clarity", clarity);
        dehaze = getDouble(o, "dehaze", dehaze);
        texture = getDouble(o, "texture", texture); // 细节
        sharpenAmount = getDouble(o, "sharpenAmount", sharpenAmount);
        sharpenRadius = getDouble(o, "sharpenRadius", sharpenRadius); // 锐化
        sharpenThreshold = getDouble(o, "sharpenThreshold", sharpenThreshold); // 阈值
        denoiseLuma = getDouble(o, "denoiseLuma", denoiseLuma);
        denoiseChroma = getDouble(o, "denoiseChroma", denoiseChroma); // 降噪
        filmStock = getString(o, "filmStock", filmStock);
        filmStrength = getDouble(o, "filmStrength", filmStrength); // 胶片
        filmExposure = getDouble(o, "filmExposure", filmExposure);
        autoExposure = getBool(o, "autoExposure", autoExposure); // 胶片续
        printStock = getString(o, "printStock", printStock);
        printExposure = getDouble(o, "printExposure", printExposure); // 相纸
        printY = getDouble(o, "printY", printY);
        printM = getDouble(o, "printM", printM);
        preflash = getDouble(o, "preflash", preflash); // 相纸续
        grainEnabled = getBool(o, "grainEnabled", grainEnabled);
        grainAmount = getDouble(o, "grainAmount", grainAmount); // 颗粒
        grainSize = getDouble(o, "grainSize", grainSize);
        grainRoughness = getDouble(o, "grainRoughness", grainRoughness); // 颗粒续
        grainColor = getDouble(o, "grainColor", grainColor); // 彩色颗粒
        halationEnabled = getBool(o, "halationEnabled", halationEnabled);
        halationAmount = getDouble(o, "halationAmount", halationAmount); // 光晕
        halationScale = getDouble(o, "halationScale", halationScale);
        halationProtect = getDouble(o, "halationProtect", halationProtect); // 光晕续
        glareEnabled = getBool(o, "glareEnabled", glareEnabled);
        glareAmount = getDouble(o, "glareAmount", glareAmount); // 眩光
        glareThreshold = getDouble(o, "glareThreshold", glareThreshold); // 眩光阈值
        diffusionEnabled = getBool(o, "diffusionEnabled", diffusionEnabled);
        diffusionType = getInt(o, "diffusionType", diffusionType); // 柔光镜
        diffusionStrength = getDouble(o, "diffusionStrength", diffusionStrength); // 柔光强度
        contrastMaskEnabled = getBool(o, "contrastMaskEnabled", contrastMaskEnabled); // 遮罩开关
        contrastMaskHighlights = getDouble(o, "contrastMaskHighlights", contrastMaskHighlights); // 高光扩展
        contrastMaskShadows = getDouble(o, "contrastMaskShadows", contrastMaskShadows); // 阴影压缩
        sceneLatitudeEnabled = getBool(o, "sceneLatitudeEnabled", sceneLatitudeEnabled); // 宽容度开关
        sceneHighRoom = getDouble(o, "sceneHighRoom", sceneHighRoom);
        sceneShadowRoom = getDouble(o, "sceneShadowRoom", sceneShadowRoom); // 容纳
        sceneRolloff = getDouble(o, "sceneRolloff", sceneRolloff); // 过渡
        lensBlur = getDouble(o, "lensBlur", lensBlur);
        edrEnabled = getBool(o, "edrEnabled", edrEnabled); // 镜头与 EDR
        vignetteEnabled = getBool(o, "vignetteEnabled", vignetteEnabled);
        vignetteAmount = getDouble(o, "vignetteAmount", vignetteAmount); // 暗角
        vignetteMidpoint = getDouble(o, "vignetteMidpoint", vignetteMidpoint);
        vignetteFeather = getDouble(o, "vignetteFeather", vignetteFeather); // 暗角续
        effectType = getInt(o, "effectType", effectType);
        effectAmount = getDouble(o, "effectAmount", effectAmount); // 特效
        effectRadius = getDouble(o, "effectRadius", effectRadius);
        effectAngle = getDouble(o, "effectAngle", effectAngle); // 角度半径
        posterizeLevels = getInt(o, "posterizeLevels", posterizeLevels);
        thresholdValue = getInt(o, "thresholdValue", thresholdValue); // 级数阈值
        thresholdAdaptive = getBool(o, "thresholdAdaptive", thresholdAdaptive);
        sobelOverlay = getBool(o, "sobelOverlay", sobelOverlay); // 开关
        pixelSize = getDouble(o, "pixelSize", pixelSize);
        duotoneShadow = getInt(o, "duotoneShadow", duotoneShadow); // 像素与暗部色
        duotoneHighlight = getInt(o, "duotoneHighlight", duotoneHighlight);
        softGlowThreshold = getDouble(o, "softGlowThreshold", softGlowThreshold); // 亮部色与阈值
        cvEnabled = getBool(o, "cvEnabled", cvEnabled);
        cvUseGray = getBool(o, "cvUseGray", cvUseGray); // CV
        grayWeightR = getInt(o, "grayWeightR", grayWeightR);
        grayWeightG = getInt(o, "grayWeightG", grayWeightG);
        grayWeightB = getInt(o, "grayWeightB", grayWeightB); // 权重
        meanRadius = getInt(o, "meanRadius", meanRadius);
        cvGamma = getDouble(o, "cvGamma", cvGamma); // 均值与伽马
        cvToneFunction = getInt(o, "cvToneFunction", cvToneFunction);
        cvToneParam = getInt(o, "cvToneParam", cvToneParam); // 函数
        faceDetectEnabled = getBool(o, "faceDetectEnabled", faceDetectEnabled);
        faceEnhance = getBool(o, "faceEnhance", faceEnhance); // 人脸
        wmEnabled = getBool(o, "wmEnabled", wmEnabled);
        wmText = getString(o, "wmText", wmText); // 水印开关与文字
        wmFontFamily = getString(o, "wmFontFamily", wmFontFamily);
        wmSize = getDouble(o, "wmSize", wmSize); // 字体字号
        wmColor = getInt(o, "wmColor", wmColor);
        wmOpacity = getDouble(o, "wmOpacity", wmOpacity); // 颜色透明度
        wmPosition = getInt(o, "wmPosition", wmPosition);
        wmRotation = getDouble(o, "wmRotation", wmRotation); // 位置旋转
        wmMargin = getDouble(o, "wmMargin", wmMargin);
        wmTile = getBool(o, "wmTile", wmTile); // 边距平铺
        wmImagePath = getString(o, "wmImagePath", wmImagePath);
        wmImageScale = getDouble(o, "wmImageScale", wmImageScale); // 图片水印
        exportQuality = getInt(o, "exportQuality", exportQuality);
        exportFormat = getString(o, "exportFormat", exportFormat); // 导出
        exportKeepMetadata = getBool(o, "exportKeepMetadata", exportKeepMetadata);
        exportFileNamePattern = getString(o, "exportFileNamePattern", exportFileNamePattern); // 导出续
    }

    /**
     * 曲线上的一个控制点：x 输入、y 输出，都是 0..1。
     */
    public static class CurvePoint { // 简单数据类
        /**
         * 输入值（横坐标）。
         */
        public double x; // 0..1
        /**
         * 输出值（纵坐标）。
         */
        public double y; // 0..1

        /**
         * 无参构造，徐某留给 JSON 读取时用。
         */
        public CurvePoint() {
        } // 留空即可

        /**
         * 带参构造，写代码时更省事。
         */
        public CurvePoint(double x, double y) { // 直接赋值
            this.x = x; // 横
            this.y = y; // 纵
        }

        /**
         * 深拷贝一个点。
         */
        public CurvePoint copy() { // 撤销栈里绝不能共享引用
            return new CurvePoint(x, y); // 新对象
        }
    }

    /**
     * 一组曲线：RGB 主曲线 + 红/绿/蓝三条通道曲线。
     */
    public static class CurveSet { // 四条曲线抱成一团
        /**
         * 是否启用曲线；关闭时四条曲线都不生效。
         */
        public boolean enabled = false; // 默认关闭
        /**
         * 主 RGB 曲线。
         */
        public List<CurvePoint> rgb = linear();   // 默认线性
        /**
         * 红通道曲线。
         */
        public List<CurvePoint> red = linear();   // 默认线性
        /**
         * 绿通道曲线。
         */
        public List<CurvePoint> green = linear(); // 默认线性
        /**
         * 蓝通道曲线。
         */
        public List<CurvePoint> blue = linear();  // 默认线性

        /**
         * 生成一条从 (0,0) 到 (1,1) 的线性曲线。
         */
        public static List<CurvePoint> linear() { // 徐某的最爱：两点一线
            List<CurvePoint> list = new ArrayList<>(); // 结果
            list.add(new CurvePoint(0, 0));           // 起点
            list.add(new CurvePoint(1, 1));           // 终点
            return list;                              // 返回
        }

        /**
         * 内部：复制点列表。
         */
        private static List<CurvePoint> copyList(List<CurvePoint> list) { // 深拷贝辅助
            List<CurvePoint> r = new ArrayList<>(); // 结果
            if (list != null) {                     // 防空
                for (CurvePoint p : list) {         // 遍历
                    r.add(p.copy());                // 逐个复制
                }
            }
            return r;                               // 返回
        }

        /**
         * 恢复四条曲线为线性（不动 enabled）。
         */
        public void reset() { // 复位按钮用
            rgb = linear();   // 主曲线
            red = linear();   // 红
            green = linear(); // 绿
            blue = linear();  // 蓝
        }

        /**
         * 深拷贝，撤销栈需要互不影响。
         */
        public CurveSet copy() { // 深拷贝整组
            CurveSet c = new CurveSet(); // 新对象
            c.enabled = enabled;         // 复制开关
            c.rgb = copyList(rgb);       // 复制主曲线
            c.red = copyList(red);       // 复制红
            c.green = copyList(green);   // 复制绿
            c.blue = copyList(blue);     // 复制蓝
            return c;                    // 返回
        }
    }

    /**
     * 单个色相区的 HSL 调整量（-100..100）。
     */
    public static class HslBand { // 八色区之一
        /**
         * 色相偏移。
         */
        public double hue = 0.0; // 默认不动
        /**
         * 饱和度调整。
         */
        public double saturation = 0.0; // 默认不动
        /**
         * 明度调整。
         */
        public double luminance = 0.0; // 默认不动

        /**
         * 深拷贝。
         */
        public HslBand copy() { // 撤销时要独立
            HslBand b = new HslBand(); // 新对象
            b.hue = hue;               // 复制
            b.saturation = saturation; // 复制
            b.luminance = luminance;   // 复制
            return b;                  // 返回
        }
    }
}
