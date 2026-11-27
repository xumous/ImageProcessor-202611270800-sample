' =============================================================================
' XuMath.vb —— 公共数学工具箱（作者：徐某）
' 这份文件只放“到处都要用”的小函数：钳制、插值、平滑阶梯、色彩空间换算、
' 色温转 RGB、HSV 互转、确定性哈希噪声。徐某把它们写成 Module 里的共享函数，
' 任何模块都能直接调，也方便逐个函数单独验证——当年就是靠先验证这些
' 基础函数，才没在后面的像素大循环里翻车。
' =============================================================================
Imports System                                    ' Math、Math.Round 等

''' <summary>徐某的数学工具箱：全是纯函数，不持有任何状态。</summary>
Public Module XuMath                             ' 模块，成员天然共享
    ''' <summary>圆周率。写全精度，避免角度换算累积误差。</summary>
    Public Const Pi As Double = 3.14159265358979323846
    ''' <summary>度转弧度系数：角度 × 它 = 弧度。</summary>
    Public Const Deg2Rad As Double = Pi / 180.0
    ''' <summary>弧度转度系数：弧度 × 它 = 角度。</summary>
    Public Const Rad2Deg As Double = 180.0 / Pi

    ''' <summary>把浮点数 v 钳制到 [lo, hi]；徐某最常用的一句，防越界崩溃。</summary>
    Public Function Clamp(v As Double, lo As Double, hi As Double) As Double
        ' 两个三目式合并成一个 If 表达式：低于下界取下界，高于上界取上界，否则原值。
        Return If(v < lo, lo, If(v > hi, hi, v))
    End Function

    ''' <summary>整数版钳制，逻辑同上，只是类型换成 Integer。</summary>
    Public Function ClampInt(v As Integer, lo As Integer, hi As Integer) As Integer
        Return If(v < lo, lo, If(v > hi, hi, v))     ' 一次判断上下界
    End Function

    ''' <summary>线性插值：t=0 得 a，t=1 得 b；UI 数值与算法混合都靠它。</summary>
    Public Function Lerp(a As Double, b As Double, t As Double) As Double
        Return a + (b - a) * t                        ' 标准 lerp 公式
    End Function

    ''' <summary>平滑阶梯：在 [e0,e1] 内把 0 平滑过渡到 1，两端导数为 0。</summary>
    Public Function SmoothStep(e0 As Double, e1 As Double, x As Double) As Double
        ' 先归一化并钳制；除零由调用者保证 e1 不等于 e0。
        Dim t As Double = Clamp((x - e0) / (e1 - e0), 0.0, 1.0)
        Return t * t * (3.0 - 2.0 * t)                ' 经典 smoothstep 三次多项式
    End Function

    ''' <summary>0..255 转 0..1。</summary>
    Public Function ByteToUnit(v As Integer) As Double
        Return v / 255.0                              ' 除法即可，v 已在 0..255
    End Function

    ''' <summary>0..1 转 0..255，四舍五入并钳制；所有像素写回都过这一关。</summary>
    Public Function UnitToByte(v As Double) As Double
        ' 先钳制到 0..1，再乘 255，再四舍五入；返回 Double 以兼容 C# 的 int 语义调用。
        Return ClampInt(CInt(Math.Round(Clamp(v, 0.0, 1.0) * 255.0)), 0, 255)
    End Function

    ''' <summary>sRGB 编码值（0..1）转线性光值；曝光、模糊必须在光空间做才物理正确。</summary>
    Public Function SrgbToLinear(v As Double) As Double
        ' 分段公式：暗部线性段，亮部幂函数段。
        Return If(v <= 0.04045, v / 12.92, Math.Pow((v + 0.055) / 1.055, 2.4))
    End Function

    ''' <summary>线性光值转 sRGB 编码值。</summary>
    Public Function LinearToSrgb(v As Double) As Double
        ' 同样分段：极暗处避免幂函数数值噪声。
        Return If(v <= 0.0031308, v * 12.92, 1.055 * Math.Pow(v, 1.0 / 2.4) - 0.055)
    End Function

    ''' <summary>Rec.709 亮度，输入 0..255。</summary>
    Public Function Luma709(r As Integer, g As Integer, b As Integer) As Double
        Return 0.2126 * r + 0.7152 * g + 0.0722 * b   ' 人眼对绿最敏感，权重最大
    End Function

    ''' <summary>Rec.709 亮度，输入 0..1；与上一版同式，只是值域不同。</summary>
    Public Function Luma709f(r As Double, g As Double, b As Double) As Double
        Return 0.2126 * r + 0.7152 * g + 0.0722 * b   ' 同一套权重
    End Function

    ''' <summary>
    ''' 色温（开尔文）转近似 RGB 乘数。用 Tanner Helland 经典黑体近似；
    ''' 徐某实测 2000K~12000K 区间足够平滑，适合做白平衡。
    ''' </summary>
    Public Sub KelvinToRgb(kelvin As Double, ByRef outR As Double, ByRef outG As Double, ByRef outB As Double)
        Dim k As Double = Clamp(kelvin, 1000.0, 40000.0) / 100.0   ' 缩到百位，公式要求
        Dim r As Double = 255.0                                     ' 红初值
        Dim g As Double = 255.0                                     ' 绿初值
        Dim b As Double = 255.0                                     ' 蓝初值
        If k <= 66.0 Then                                            ' 低温段（偏红黄）
            r = 255.0                                               ' 红满值
            g = 99.4708025861 * Math.Log(k) - 161.1195681661        ' 绿色对数近似
            ' 极低温时蓝色为 0，避免对 k-10 取对数出负数。
            b = If(k <= 19.0, 0.0, 138.5177312231 * Math.Log(k - 10.0) - 305.0447927307)
        Else                                                         ' 高温段（偏蓝）
            r = 329.698727446 * Math.Pow(k - 60.0, -0.1332047592)   ' 红色幂函数近似
            g = 288.1221695283 * Math.Pow(k - 60.0, -0.0755148492)  ' 绿色幂函数近似
            b = 255.0                                               ' 蓝满值
        End If
        outR = Clamp(r, 0.0, 255.0) / 255.0                         ' 归一化输出红
        outG = Clamp(g, 0.0, 255.0) / 255.0                         ' 归一化输出绿
        outB = Clamp(b, 0.0, 255.0) / 255.0                         ' 归一化输出蓝
    End Sub

    ''' <summary>RGB(0..1) 转 HSV：h∈0..360，s/v∈0..1。</summary>
    Public Sub RgbToHsv(r As Double, g As Double, b As Double, ByRef h As Double, ByRef s As Double, ByRef v As Double)
        Dim maxV As Double = Math.Max(r, Math.Max(g, b))            ' 最大通道决定明度
        Dim minV As Double = Math.Min(r, Math.Min(g, b))            ' 最小通道参与饱和度
        Dim delta As Double = maxV - minV                            ' 色差
        v = maxV                                                    ' 明度
        s = If(maxV <= 1.0E-09, 0.0, delta / maxV)                  ' 饱和，防除零
        If delta <= 1.0E-09 Then                                    ' 灰色没有色相
            h = 0.0                                                 ' 色相置零
            Return                                                  ' 直接返回
        End If
        If maxV = r Then                                            ' 最大是红
            h = 60.0 * ((g - b) / delta)                            ' 红区公式；VB 的 Mod 对负数会保留符号，下面统一修正
        ElseIf maxV = g Then                                        ' 最大是绿
            h = 60.0 * ((b - r) / delta + 2.0)                      ' 绿区公式
        Else                                                        ' 最大是蓝
            h = 60.0 * ((r - g) / delta + 4.0)                      ' 蓝区公式
        End If
        If h < 0.0 Then h += 360.0                                  ' 负角度拉回 0..360
    End Sub

    ''' <summary>HSV 转 RGB：h∈0..360，s/v∈0..1。</summary>
    Public Sub HsvToRgb(h As Double, s As Double, v As Double, ByRef r As Double, ByRef g As Double, ByRef b As Double)
        h = h Mod 360.0                                               ' 色相归一
        If h < 0.0 Then h += 360.0                                   ' 负角度修正
        Dim c As Double = v * s                                       ' 色度
        Dim x As Double = c * (1.0 - Math.Abs((h / 60.0) Mod 2.0 - 1.0))   ' 中间分量
        Dim m As Double = v - c                                       ' 提亮偏移
        Dim rr As Double = 0, gg As Double = 0, bb As Double = 0      ' 临时通道
        If h < 60.0 Then                                              ' 红→黄
            rr = c : gg = x : bb = 0
        ElseIf h < 120.0 Then                                         ' 黄→绿
            rr = x : gg = c : bb = 0
        ElseIf h < 180.0 Then                                         ' 绿→青
            rr = 0 : gg = c : bb = x
        ElseIf h < 240.0 Then                                         ' 青→蓝
            rr = 0 : gg = x : bb = c
        ElseIf h < 300.0 Then                                         ' 蓝→洋红
            rr = x : gg = 0 : bb = c
        Else                                                          ' 洋红→红
            rr = c : gg = 0 : bb = x
        End If
        r = rr + m                                                    ' 加偏移得红
        g = gg + m                                                    ' 加偏移得绿
        b = bb + m                                                    ' 加偏移得蓝
    End Sub

    ''' <summary>从 0xAARRGGBB 整数里取透明通道；VB 的 And 就是按位与。</summary>
    Public Function A(argb As Integer) As Integer
        Return (argb >> 24) And &HFF                                  ' 高位右移
    End Function

    ''' <summary>取红通道。</summary>
    Public Function R(argb As Integer) As Integer
        Return (argb >> 16) And &HFF                                  ' 红在第 16..23 位
    End Function

    ''' <summary>取绿通道。</summary>
    Public Function G(argb As Integer) As Integer
        Return (argb >> 8) And &HFF                                   ' 绿在第 8..15 位
    End Function

    ''' <summary>取蓝通道。</summary>
    Public Function B(argb As Integer) As Integer
        Return argb And &HFF                                          ' 蓝在低 8 位
    End Function

    ''' <summary>把四个通道合成 0xAARRGGBB 整数。</summary>
    Public Function Argb(a As Integer, r As Integer, g As Integer, b As Integer) As Integer
        ' VB 的 Or 是按位或；先移位再拼接，注意每通道只留低 8 位。
        Return (a << 24) Or ((r And &HFF) << 16) Or ((g And &HFF) << 8) Or (b And &HFF)
    End Function

    ''' <summary>32 位无符号乘法：先用 ULong 乘再截断低 32 位，等价于 C# 的 unchecked uint 乘法。</summary>
    Private Function Mul32(a As ULong, b As ULong) As ULong
        Return (a * b) And &HFFFFFFFFUL   ' 两个不超过 2^32 的数相乘不会越过 ULong，安全
    End Function

    ''' <summary>把有符号 Integer 转成 0..2^32-1 的无符号值，模拟 C# 的 unchecked 转换。</summary>
    Private Function AsU32(v As Integer) As ULong
        Return CULng(CLng(v) And &HFFFFFFFFL)   ' 先转 Long 再按位与，负数也能安全回绕
    End Function

    ''' <summary>确定性哈希噪声：同一坐标永远得到同一值，用于胶片颗粒。</summary>
    Public Function NoiseHash(x As Integer, y As Integer, seed As Integer) As Double
        ' 三组大素数混合坐标与种子；徐某用 ULong 手工回绕，避免 VB 的溢出检查。
        Dim vx As ULong = AsU32(x)                       ' x 的无符号表示
        Dim vy As ULong = AsU32(y)                       ' y 的无符号表示
        Dim vs As ULong = AsU32(seed)                    ' 种子的无符号表示
        Dim v As ULong = (Mul32(vx, 374761393UL) + Mul32(vy, 668265263UL) + Mul32(vs, 2246822519UL)) And &HFFFFFFFFUL
        Dim t As ULong = (v Xor (v >> 13)) And &HFFFFFFFFUL   ' 混淆一次
        v = Mul32(t, 1274126177UL)                             ' 再乘一次
        v = (v Xor (v >> 16)) And &HFFFFFFFFUL                 ' 再混淆一次
        ' 取低 16 位，映射到 -1..1，颗粒需要正负对称。
        Return CDbl(v And &HFFFFUL) / 32767.5 - 1.0
    End Function
End Module
