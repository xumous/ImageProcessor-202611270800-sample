package xuvision.model; // 徐某的数学工具箱也住在 xuvision 这个大家庭里

/**
 * XuMath —— 公共数学工具箱（作者：徐某）。
 * 这里只收“到处都要用”的小函数：钳制、插值、平滑阶梯、sRGB 与线性光互转、
 * 色温转 RGB、HSV 互转、ARGB 位拼装、确定性噪声。徐某把它们写成纯静态方法，
 * 谁都能直接调用，也好逐个拿小本本验算。
 */
public final class XuMath { // 纯工具类，徐某不许实例化

    /**
     * 圆周率，写全精度，免得角度来回换算时误差滚雪球。
     */
    public static final double PI = 3.14159265358979323846; // 徐某抄到小数点后二十位才安心

    /**
     * 度转弧度系数。
     */
    public static final double DEG2RAD = PI / 180.0; // 乘以它就把角度变成弧度

    /**
     * 弧度转度系数。
     */
    public static final double RAD2DEG = 180.0 / PI; // 乘以它就把弧度变回角度

    /**
     * 私有构造：纯静态类，不欢迎 new。
     */
    private XuMath() {
    }

    /**
     * 把浮点数钳制到 [lo, hi]，徐某最常用的一句，专治越界崩溃。
     */
    public static double clamp(double v, double lo, double hi) { // 两个三目判断上下界
        return v < lo ? lo : (v > hi ? hi : v); // 小于下界给下界，大于上界给上界
    }

    /**
     * 整数版钳制。
     */
    public static int clampInt(int v, int lo, int hi) { // 逻辑同上，只是换成 int
        return v < lo ? lo : (v > hi ? hi : v); // 三目连判
    }

    /**
     * 线性插值：t=0 得 a，t=1 得 b。
     */
    public static double lerp(double a, double b, double t) { // 标准 lerp
        return a + (b - a) * t; // 徐某说这条公式能用到天荒地老
    }

    /**
     * 平滑阶梯：在 [e0,e1] 内把 0 平滑推到 1，两端导数为 0。
     */
    public static double smoothStep(double e0, double e1, double x) { // 经典 smoothstep
        double t = clamp((x - e0) / (e1 - e0), 0.0, 1.0); // 先归一化再钳制，防越界
        return t * t * (3.0 - 2.0 * t);                    // 三次多项式
    }

    /**
     * 0..255 转 0..1。
     */
    public static double byteToUnit(int v) { // 字节归一
        return v / 255.0;                    // 直接除
    }

    /**
     * 0..1 转 0..255，四舍五入并钳制；所有像素写回都过这一关。
     */
    public static int unitToByte(double v) { // 归一值写回字节
        return clampInt((int) Math.round(clamp(v, 0.0, 1.0) * 255.0), 0, 255); // 先钳再乘再取整
    }

    /**
     * sRGB 编码值（0..1）转线性光值。
     */
    public static double srgbToLinear(double v) { // 曝光与模糊要在光空间做才物理正确
        return v <= 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4); // 分段公式
    }

    /**
     * 线性光值转 sRGB 编码值。
     */
    public static double linearToSrgb(double v) { // 与上一函数互逆
        return v <= 0.0031308 ? v * 12.92 : 1.055 * Math.pow(v, 1.0 / 2.4) - 0.055; // 分段公式
    }

    /**
     * Rec.709 亮度（输入 0..255）。
     */
    public static double luma709(int r, int g, int b) { // 人眼对绿最敏感
        return 0.2126 * r + 0.7152 * g + 0.0722 * b;    // 三通道加权
    }

    /**
     * Rec.709 亮度（输入 0..1）。
     */
    public static double luma709f(double r, double g, double b) { // 同式不同值域
        return 0.2126 * r + 0.7152 * g + 0.0722 * b;              // 徐某懒得再推导，直接复用系数
    }

    /**
     * 色温（开尔文）转近似 RGB 乘数，返回 {r,g,b}，每项 0..1。
     * 用的是 Tanner Helland 的黑体近似，2000K~12000K 段足够平滑，做白平衡很稳。
     */
    public static double[] kelvinToRgb(double kelvin) { // 返回三元数组省得写 out 参数
        double k = clamp(kelvin, 1000.0, 40000.0) / 100.0; // 公式要求先把色温缩到百位
        double r;  // 红
        double g;  // 绿
        double b;  // 蓝
        if (k <= 66.0) {                                              // 低温段
            r = 255.0;                                                // 红通道满值
            g = 99.4708025861 * Math.log(k) - 161.1195681661;         // 绿色对数近似
            b = (k <= 19.0) ? 0.0 : 138.5177312231 * Math.log(k - 10.0) - 305.0447927307; // 蓝色，极低温为 0
        } else {                                                      // 高温段
            r = 329.698727446 * Math.pow(k - 60.0, -0.1332047592);    // 红色幂函数近似
            g = 288.1221695283 * Math.pow(k - 60.0, -0.0755148492);   // 绿色幂函数近似
            b = 255.0;                                                // 蓝通道满值
        }
        return new double[]{clamp(r, 0, 255) / 255.0, clamp(g, 0, 255) / 255.0, clamp(b, 0, 255) / 255.0}; // 归一化后返回
    }

    /**
     * RGB(0..1) 转 HSV：返回 {h(0..360), s(0..1), v(0..1)}。
     */
    public static double[] rgbToHsv(double r, double g, double b) { // 标准公式
        double maxV = Math.max(r, Math.max(g, b)); // 最大通道决定明度
        double minV = Math.min(r, Math.min(g, b)); // 最小通道参与饱和
        double delta = maxV - minV;                // 色差
        double h;                                  // 色相
        double s = maxV <= 1e-9 ? 0.0 : delta / maxV; // 饱和，防除零
        double v = maxV;                           // 明度
        if (delta <= 1e-9) {                       // 灰色没有色相
            h = 0.0;                               // 色相置零
            return new double[]{h, s, v};       // 提前返回
        }
        if (maxV == r) {                           // 最大是红
            h = 60.0 * (((g - b) / delta) % 6.0);  // 红区公式
        } else if (maxV == g) {                    // 最大是绿
            h = 60.0 * ((b - r) / delta + 2.0);    // 绿区公式
        } else {                                   // 最大是蓝
            h = 60.0 * ((r - g) / delta + 4.0);    // 蓝区公式
        }
        if (h < 0.0) {                             // Java 的 % 可能给负数
            h += 360.0;                            // 拉回 0..360
        }
        return new double[]{h, s, v};           // 返回
    }

    /**
     * HSV 转 RGB：h∈0..360，s/v∈0..1，返回 {r,g,b}。
     */
    public static double[] hsvToRgb(double h, double s, double v) { // 标准公式
        h %= 360.0;                                  // 色相归一
        if (h < 0.0) {                               // 负角度
            h += 360.0;                              // 拉回正
        }
        double c = v * s;                            // 色度
        double x = c * (1.0 - Math.abs((h / 60.0) % 2.0 - 1.0)); // 中间分量
        double m = v - c;                            // 提亮偏移
        double rr;                                   // 临时红
        double gg;                                   // 临时绿
        double bb;                                   // 临时蓝
        if (h < 60.0) {                              // 红→黄
            rr = c;
            gg = x;
            bb = 0;                  // 赋值
        } else if (h < 120.0) {                      // 黄→绿
            rr = x;
            gg = c;
            bb = 0;                  // 赋值
        } else if (h < 180.0) {                      // 绿→青
            rr = 0;
            gg = c;
            bb = x;                  // 赋值
        } else if (h < 240.0) {                      // 青→蓝
            rr = 0;
            gg = x;
            bb = c;                  // 赋值
        } else if (h < 300.0) {                      // 蓝→洋红
            rr = x;
            gg = 0;
            bb = c;                  // 赋值
        } else {                                     // 洋红→红
            rr = c;
            gg = 0;
            bb = x;                  // 赋值
        }
        return new double[]{rr + m, gg + m, bb + m}; // 加偏移后返回
    }

    /**
     * 从 0xAARRGGBB 取透明通道。
     */
    public static int a(int argb) { // 位运算比属性快
        return (argb >> 24) & 0xFF; // 高八位
    }

    /**
     * 从 0xAARRGGBB 取红通道。
     */
    public static int r(int argb) { // 红
        return (argb >> 16) & 0xFF; // 次高八位
    }

    /**
     * 从 0xAARRGGBB 取绿通道。
     */
    public static int g(int argb) { // 绿
        return (argb >> 8) & 0xFF;  // 再次八位
    }

    /**
     * 从 0xAARRGGBB 取蓝通道。
     */
    public static int b(int argb) { // 蓝
        return argb & 0xFF;         // 最低八位
    }

    /**
     * 把四个通道拼成 0xAARRGGBB。
     */
    public static int argb(int a, int r, int g, int b) { // 位拼接
        return (a << 24) | ((r & 0xFF) << 16) | ((g & 0xFF) << 8) | (b & 0xFF); // 徐某喜欢这一行像拧螺丝
    }

    /**
     * 确定性哈希噪声：同一坐标永远得到同一值，用于胶片颗粒。
     */
    public static double noiseHash(int x, int y, int seed) { // 返回 -1..1
        int v = x * 0x165667B1 + y * 0x27D4EB2F + seed * 0x85EBCA77; // 混合坐标与种子（十六进制字面量，int 自动回绕）
        v = (v ^ (v >>> 13)) * 0x4BF5C0E1;                          // 混淆一次
        v ^= v >>> 16;                                              // 再混淆
        return (v & 0xFFFF) / 32767.5 - 1.0;                        // 映射到 -1..1
    }
}
