// =============================================================================
// math.rs —— 公共数学工具箱
// 作者：徐某
// 徐某说：先把“到处都要用”的小函数打磨好，后面的胶片、曲线、模糊才站得稳。
// 这里全是纯函数，不持有状态，所以可以放心地被多线程同时调用。
// =============================================================================

/// 圆周率的高精度常量：角度换算全指望它，徐某坚持写够 20 位，避免累积误差。
pub const PI: f64 = 3.14159265358979323846;
/// 度→弧度系数：角度乘它就得弧度，三角函数只认弧度。
pub const DEG2RAD: f64 = PI / 180.0;
/// 弧度→度系数：反过来乘它，调试打印时看着舒服。
pub const RAD2DEG: f64 = 180.0 / PI;

/// 浮点钳制：把 v 塞进 [lo, hi] 区间。
/// 徐某的经验：像素算法里 90% 的崩溃都来自“越界”，所以这个函数调用次数最多。
#[inline]
pub fn clamp(v: f64, lo: f64, hi: f64) -> f64 {
    if v < lo {
        lo                                          // 低于下界就抬到 lo
    } else if v > hi {
        hi                                          // 高于上界就压到 hi
    } else {
        v                                           // 区间内原样返回
    }
}

/// 整数钳制：滑块索引、像素下标都靠它，逻辑与浮点版一模一样。
#[inline]
pub fn clamp_i32(v: i32, lo: i32, hi: i32) -> i32 {
    if v < lo {
        lo                                          // 下界保护
    } else if v > hi {
        hi                                          // 上界保护
    } else {
        v                                           // 合法值直接给回
    }
}

/// 32 位无符号钳制：画布尺寸、LUT 下标常用它，避免频繁转型。
#[inline]
pub fn clamp_u32(v: u32, lo: u32, hi: u32) -> u32 {
    if v < lo {
        lo                                          // 保底
    } else if v > hi {
        hi                                          // 封顶
    } else {
        v                                           // 原值
    }
}

/// 线性插值：t=0 取 a，t=1 取 b，中间按比例；徐某连 UI 过渡都用它。
#[inline]
pub fn lerp(a: f64, b: f64, t: f64) -> f64 {
    a + (b - a) * t                                 // 标准 lerp，简单而不会错
}

/// 平滑阶梯：在 [e0,e1] 区间内把 0 平滑推到 1，两端导数为 0。
/// 徐某特别喜欢它：暗角、光晕、肤色掩膜都靠这条“温柔的 S 弯”。
#[inline]
pub fn smoothstep(e0: f64, e1: f64, x: f64) -> f64 {
    // 先归一化并钳制；调用者保证 e1≠e0，否则除法会炸。
    let t = clamp((x - e0) / (e1 - e0), 0.0, 1.0);
    t * t * (3.0 - 2.0 * t)                         // 经典三次多项式 3t²-2t³
}

/// 0..255 的整数转 0..1 的浮点：像素读入时第一件事。
#[inline]
pub fn byte_to_unit(v: u8) -> f64 {
    v as f64 / 255.0                                // 除以 255 即可，不需要查表
}

/// 0..1 的浮点转 0..255 的整数：四舍五入再钳制，所有写回像素都过这一关。
#[inline]
pub fn unit_to_byte(v: f64) -> u8 {
    // 先钳到 0..1，再乘 255，再加 0.5 取整（等价四舍五入），最后二次钳制。
    clamp_i32((clamp(v, 0.0, 1.0) * 255.0 + 0.5) as i32, 0, 255) as u8
}

/// sRGB 编码值（0..1）→ 线性光值。
/// 知识点：曝光、模糊必须在“线性光”里做才物理正确，直接改 sRGB 数值会发灰。
#[inline]
pub fn srgb_to_linear(v: f64) -> f64 {
    if v <= 0.04045 {
        v / 12.92                                   // 暗部走线性段，避免 0 附近斜率无穷
    } else {
        ((v + 0.055) / 1.055).powf(2.4)             // 亮部走标准 2.4 次幂
    }
}

/// 线性光值 → sRGB 编码值：与上一个函数互逆，导出前必须转回来。
#[inline]
pub fn linear_to_srgb(v: f64) -> f64 {
    if v <= 0.0031308 {
        v * 12.92                                   // 暗部线性段
    } else {
        1.055 * v.powf(1.0 / 2.4) - 0.055           // 亮部幂函数段
    }
}

/// Rec.709 亮度（输入 0..255）：人眼对绿最敏感，所以绿权重 0.7152 最大。
#[inline]
pub fn luma709(r: i32, g: i32, b: i32) -> f64 {
    0.2126 * r as f64 + 0.7152 * g as f64 + 0.0722 * b as f64
}

/// Rec.709 亮度（输入 0..1）：公式与整数版相同，只是值域不同。
#[inline]
pub fn luma709f(r: f64, g: f64, b: f64) -> f64 {
    0.2126 * r + 0.7152 * g + 0.0722 * b
}

/// 色温（开尔文）→ 近似 RGB 乘数。
/// 徐某用的是 Tanner Helland 黑体近似：2000K~12000K 区间足够平滑，做白平衡很稳。
pub fn kelvin_to_rgb(kelvin: f64) -> (f64, f64, f64) {
    let k = clamp(kelvin, 1000.0, 40000.0) / 100.0; // 公式要求先把色温缩到“百位”
    let (r, g, b);                                  // 三个通道先声明，下面分支赋值
    if k <= 66.0 {
        // 低温段：红满值，绿按对数增长，蓝在极低温直接为 0。
        let rr = 255.0;
        let gg = 99.4708025861 * k.ln() - 161.1195681661;
        let bb = if k <= 19.0 {
            0.0                                     // 1900K 以下没有蓝光
        } else {
            138.5177312231 * (k - 10.0).ln() - 305.0447927307
        };
        r = rr;
        g = gg;
        b = bb;
    } else {
        // 高温段：蓝满值，红绿按负幂函数衰减。
        r = 329.698727446 * (k - 60.0).powf(-0.1332047592);
        g = 288.1221695283 * (k - 60.0).powf(-0.0755148492);
        b = 255.0;
    }
    // 统一钳制到 0..255 再归一化，避免负数或超白。
    (clamp(r, 0.0, 255.0) / 255.0, clamp(g, 0.0, 255.0) / 255.0, clamp(b, 0.0, 255.0) / 255.0)
}

/// RGB(0..1) → HSV：h∈0..360，s/v∈0..1。
/// 徐某把输出写成元组，调用处一行就能解构，阅读负担小。
pub fn rgb_to_hsv(r: f64, g: f64, b: f64) -> (f64, f64, f64) {
    let max_v = r.max(g).max(b);                    // 最大通道决定明度
    let min_v = r.min(g).min(b);                    // 最小通道参与饱和度
    let delta = max_v - min_v;                      // 色差
    let v = max_v;                                  // 明度
    let s = if max_v <= 1e-9 { 0.0 } else { delta / max_v }; // 防除零
    if delta <= 1e-9 {
        return (0.0, s, v);                         // 灰色没有色相，直接返回
    }
    // 最大通道是谁，就走谁的色相公式；Rust 的 % 对负数也给负，所以最后统一加 360。
    let mut h = if (max_v - r).abs() < 1e-12 {
        60.0 * (((g - b) / delta) % 6.0)
    } else if (max_v - g).abs() < 1e-12 {
        60.0 * ((b - r) / delta + 2.0)
    } else {
        60.0 * ((r - g) / delta + 4.0)
    };
    if h < 0.0 {
        h += 360.0;                                 // 负角度拉回 0..360
    }
    (h, s, v)
}

/// HSV → RGB：h∈0..360，s/v∈0..1；公式与教科书一致。
pub fn hsv_to_rgb(h: f64, s: f64, v: f64) -> (f64, f64, f64) {
    let mut hh = h % 360.0;                         // 色相先归一
    if hh < 0.0 {
        hh += 360.0;                                // 负角度修正
    }
    let c = v * s;                                  // 色度
    let x = c * (1.0 - ((hh / 60.0) % 2.0 - 1.0).abs()); // 中间分量
    let m = v - c;                                  // 提亮偏移
    let (rr, gg, bb) = if hh < 60.0 {
        (c, x, 0.0)                                 // 红→黄
    } else if hh < 120.0 {
        (x, c, 0.0)                                 // 黄→绿
    } else if hh < 180.0 {
        (0.0, c, x)                                 // 绿→青
    } else if hh < 240.0 {
        (0.0, x, c)                                 // 青→蓝
    } else if hh < 300.0 {
        (x, 0.0, c)                                 // 蓝→洋红
    } else {
        (c, 0.0, x)                                 // 洋红→红
    };
    (rr + m, gg + m, bb + m)                        // 加偏移得到最终值
}

/// 从 0xAARRGGBB 里取 alpha：位运算比结构体拆包快。
#[inline]
pub fn a(argb: u32) -> u8 {
    ((argb >> 24) & 0xFF) as u8
}

/// 从 0xAARRGGBB 里取红通道。
#[inline]
pub fn r(argb: u32) -> u8 {
    ((argb >> 16) & 0xFF) as u8
}

/// 从 0xAARRGGBB 里取绿通道。
#[inline]
pub fn g(argb: u32) -> u8 {
    ((argb >> 8) & 0xFF) as u8
}

/// 从 0xAARRGGBB 里取蓝通道。
#[inline]
pub fn b(argb: u32) -> u8 {
    (argb & 0xFF) as u8
}

/// 把四个 0..255 的值拼成 0xAARRGGBB：所有写像素的最后一步。
#[inline]
pub fn argb(alpha: u8, red: u8, green: u8, blue: u8) -> u32 {
    ((alpha as u32) << 24) | ((red as u32) << 16) | ((green as u32) << 8) | blue as u32
}

/// 确定性哈希噪声：同一坐标永远得到同一值，胶片颗粒就靠它。
/// 知识点：整数溢出在 Rust 调试模式会 panic，所以这里用 wrapping_mul/wrapping_add。
pub fn noise_hash(x: i32, y: i32, seed: i32) -> f64 {
    let mut v = (x as u32).wrapping_mul(374761393)
        .wrapping_add((y as u32).wrapping_mul(668265263))
        .wrapping_add((seed as u32).wrapping_mul(2246822519)); // 混合坐标与种子
    v = (v ^ (v >> 13)).wrapping_mul(1274126177);  // 混淆一次
    v ^= v >> 16;                                  // 再混淆
    ((v & 0xFFFF) as f64) / 32767.5 - 1.0          // 映射到 -1..1
}
