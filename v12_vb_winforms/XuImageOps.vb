' =============================================================================
' XuImageOps.vb —— 手写像素算子库（VB 版，作者：徐某）
' 说明：本文件的每个算法都是徐某照着原作逐行翻译的，没有调用 OpenCV；
'       大循环用 Parallel.For 按行并行，循环体保持简单，方便 CPU 预取。
'       所有函数输入输出都是 XuBitmap，内部按 0xAARRGGBB 处理。
'       徐某提醒：VB 的 \ 是整数除法，/ 是浮点除法，翻译时一处都不能看走眼。
' =============================================================================
Imports System                                    ' Math
Imports System.Collections.Generic               ' List(Of Integer)
Imports System.Threading.Tasks                   ' Parallel.For

''' <summary>直方图数据：RGB + 亮度四条 256 桶曲线。</summary>
Public Class XuHistogram
    ''' <summary>红通道计数。</summary>
    Public Red As Integer() = New Integer(255) {}
    ''' <summary>绿通道计数。</summary>
    Public Green As Integer() = New Integer(255) {}
    ''' <summary>蓝通道计数。</summary>
    Public Blue As Integer() = New Integer(255) {}
    ''' <summary>亮度计数。</summary>
    Public Luma As Integer() = New Integer(255) {}
    ''' <summary>最大计数，用于绘图归一化。</summary>
    Public MaxCount As Integer = 1
End Class

''' <summary>徐某的像素算子集合。</summary>
Public Module XuImageOps
    ' ---------------------------------------------------------------------
    ' 基础工具
    ' ---------------------------------------------------------------------

    ''' <summary>取三个通道的 Rec.709 亮度（0..255）。</summary>
    Private Function LumaPx(p As Integer) As Double
        Return XuMath.Luma709((p >> 16) And &HFF, (p >> 8) And &HFF, p And &HFF)
    End Function

    ''' <summary>应用三条 256 项通道 LUT（一次遍历完成三通道映射）。</summary>
    Public Function ApplyChannelLuts(src As XuBitmap, lr As Integer(), lg As Integer(), lb As Integer()) As XuBitmap
        Dim dst As XuBitmap = src.Clone()                 ' 复制，保留 alpha
        Dim w As Integer = src.Width                      ' 宽
        Parallel.For(0, src.Height,
            Sub(y)
                Dim row As Integer = y * w                ' 行起点
                For x = 0 To w - 1
                    Dim p As Integer = dst.Pixels(row + x)                    ' 原像素
                    Dim a As Integer = (p >> 24) And &HFF                     ' 透明
                    dst.Pixels(row + x) = XuMath.Argb(a, lr((p >> 16) And &HFF), lg((p >> 8) And &HFF), lb(p And &HFF))   ' 查表
                Next
            End Sub)
        Return dst                                        ' 返回
    End Function

    ''' <summary>曝光补偿：在线性光空间乘 2^EV，再编码回 sRGB。</summary>
    Public Function ApplyExposure(src As XuBitmap, ev As Double) As XuBitmap
        If Math.Abs(ev) < 1.0E-06 Then Return src.Clone()   ' 无需处理
        Dim gain As Double = Math.Pow(2.0, ev)              ' 线性增益
        Dim lut(255) As Integer                             ' 单通道表
        For i = 0 To 255
            lut(i) = CInt(XuMath.UnitToByte(XuMath.LinearToSrgb(XuMath.SrgbToLinear(i / 255.0) * gain)))   ' 物理正确
        Next
        Return ApplyChannelLuts(src, lut, lut, lut)         ' 应用
    End Function

    ''' <summary>亮度/对比度：围绕 0.5 中灰线性拉伸，再叠加亮度偏移。</summary>
    Public Function ApplyBrightnessContrast(src As XuBitmap, brightness As Double, contrast As Double) As XuBitmap
        Dim b As Double = brightness / 100.0                ' 亮度归一
        Dim c As Double = 1.0 + contrast / 100.0            ' 对比系数
        Dim lut(255) As Integer                             ' 表
        For i = 0 To 255
            Dim v As Double = i / 255.0                     ' 归一
            v = (v - 0.5) * c + 0.5 + b * 0.5               ' 公式
            lut(i) = CInt(XuMath.UnitToByte(v))             ' 转字节
        Next
        Return ApplyChannelLuts(src, lut, lut, lut)         ' 应用
    End Function

    ''' <summary>高光/阴影恢复：按亮度掩膜分别加/减。</summary>
    Public Function ApplyHighlightsShadows(src As XuBitmap, highlights As Double, shadowAdj As Double) As XuBitmap
        If Math.Abs(highlights) < 1.0E-06 AndAlso Math.Abs(shadowAdj) < 1.0E-06 Then Return src.Clone()   ' 无需
        Dim dst As XuBitmap = src.Clone()                   ' 结果
        Dim hi As Double = highlights / 100.0               ' 高光系数
        Dim sh As Double = shadowAdj / 100.0                ' 阴影系数
        Dim w As Integer = src.Width                        ' 宽
        Parallel.For(0, src.Height,
            Sub(y)
                Dim row As Integer = y * w                  ' 行
                For x = 0 To w - 1
                    Dim p As Integer = dst.Pixels(row + x)  ' 像素
                    Dim r As Double = ((p >> 16) And &HFF) / 255.0   ' 红
                    Dim g As Double = ((p >> 8) And &HFF) / 255.0    ' 绿
                    Dim bl As Double = (p And &HFF) / 255.0          ' 蓝
                    Dim luma As Double = XuMath.Luma709f(r, g, bl)   ' 亮度
                    Dim delta As Double = hi * luma * luma * 0.45 + sh * (1 - luma) * (1 - luma) * 0.45   ' 增量
                    dst.Pixels(row + x) = XuMath.Argb((p >> 24) And &HFF,
                        CInt(XuMath.UnitToByte(r + delta)), CInt(XuMath.UnitToByte(g + delta)), CInt(XuMath.UnitToByte(bl + delta)))   ' 写入
                Next
            End Sub)
        Return dst                                          ' 返回
    End Function

    ''' <summary>白平衡：以 6500K 为基准算三通道增益，叠加色调与微调。</summary>
    Public Function ApplyWhiteBalance(src As XuBitmap, temperature As Double, tint As Double, sR As Double, sG As Double, sB As Double) As XuBitmap
        Dim baseR As Double, baseG As Double, baseB As Double          ' 基准白点
        XuMath.KelvinToRgb(6500.0, baseR, baseG, baseB)
        Dim tR As Double, tG As Double, tB As Double                   ' 目标白点
        XuMath.KelvinToRgb(temperature, tR, tG, tB)
        Dim gainR As Double = If(tR > 1.0E-04, baseR / tR, 4.0)        ' 红增益
        Dim gainG As Double = If(tG > 1.0E-04, baseG / tG, 4.0)        ' 绿增益
        Dim gainB As Double = If(tB > 1.0E-04, baseB / tB, 4.0)        ' 蓝增益
        gainG *= 1.0 / (1.0 + tint / 200.0)                            ' 色调：正=洋红
        gainR *= Math.Exp(sR / 100.0)                                  ' 红微调
        gainG *= Math.Exp(sG / 100.0)                                  ' 绿微调
        gainB *= Math.Exp(sB / 100.0)                                  ' 蓝微调
        gainR = XuMath.Clamp(gainR, 0.2, 5.0)                          ' 限制
        gainG = XuMath.Clamp(gainG, 0.2, 5.0)                          ' 限制
        gainB = XuMath.Clamp(gainB, 0.2, 5.0)                          ' 限制
        Dim dst As XuBitmap = src.Clone()                              ' 结果
        Dim w As Integer = src.Width                                   ' 宽
        Parallel.For(0, src.Height,
            Sub(y)
                Dim row As Integer = y * w                             ' 行
                For x = 0 To w - 1
                    Dim p As Integer = dst.Pixels(row + x)             ' 像素
                    dst.Pixels(row + x) = XuMath.Argb((p >> 24) And &HFF,
                        CInt(XuMath.UnitToByte(((p >> 16) And &HFF) / 255.0 * gainR)),
                        CInt(XuMath.UnitToByte(((p >> 8) And &HFF) / 255.0 * gainG)),
                        CInt(XuMath.UnitToByte((p And &HFF) / 255.0 * gainB)))   ' 三通道乘增益
                Next
            End Sub)
        Return dst                                                     ' 返回
    End Function

    ''' <summary>饱和度/自然饱和度/色相偏移：低饱和区域自然饱和度增强更多。</summary>
    Public Function ApplyColorAdjust(src As XuBitmap, saturation As Double, vibrance As Double, hueShift As Double) As XuBitmap
        If Math.Abs(saturation) < 1.0E-06 AndAlso Math.Abs(vibrance) < 1.0E-06 AndAlso Math.Abs(hueShift) < 1.0E-06 Then Return src.Clone()   ' 无需
        Dim dst As XuBitmap = src.Clone()                  ' 结果
        Dim satFactor As Double = 1.0 + saturation / 100.0 ' 饱和系数
        Dim vibFactor As Double = vibrance / 100.0         ' 自然饱和系数
        Dim doHue As Boolean = Math.Abs(hueShift) > 1.0E-06 ' 是否转 HSV
        Dim w As Integer = src.Width                       ' 宽
        Parallel.For(0, src.Height,
            Sub(y)
                Dim row As Integer = y * w                 ' 行
                For x = 0 To w - 1
                    Dim p As Integer = dst.Pixels(row + x)          ' 像素
                    Dim r As Double = ((p >> 16) And &HFF) / 255.0  ' 红
                    Dim g As Double = ((p >> 8) And &HFF) / 255.0   ' 绿
                    Dim b As Double = (p And &HFF) / 255.0          ' 蓝
                    If doHue Then                                    ' 色相旋转
                        Dim h As Double, s As Double, v As Double    ' HSV 输出
                        XuMath.RgbToHsv(r, g, b, h, s, v)            ' 转 HSV
                        h = (h + hueShift + 360.0) Mod 360.0         ' 旋转
                        XuMath.HsvToRgb(h, s, v, r, g, b)            ' 转回
                    End If
                    Dim luma As Double = XuMath.Luma709f(r, g, b)    ' 亮度
                    r = XuMath.Lerp(luma, r, satFactor)              ' 饱和
                    g = XuMath.Lerp(luma, g, satFactor)              ' 饱和
                    b = XuMath.Lerp(luma, b, satFactor)              ' 饱和
                    Dim maxC As Double = Math.Max(r, Math.Max(g, b)) ' 最大通道
                    Dim minC As Double = Math.Min(r, Math.Min(g, b)) ' 最小通道
                    Dim curSat As Double = If(maxC <= 1.0E-06, 0.0, (maxC - minC) / maxC)   ' 当前饱和
                    Dim vib As Double = vibFactor * (1.0 - curSat) * 0.8   ' 低饱和增强更多
                    r = XuMath.Lerp(luma, r, 1.0 + vib)              ' 自然饱和
                    g = XuMath.Lerp(luma, g, 1.0 + vib)              ' 自然饱和
                    b = XuMath.Lerp(luma, b, 1.0 + vib)              ' 自然饱和
                    dst.Pixels(row + x) = XuMath.Argb((p >> 24) And &HFF, CInt(XuMath.UnitToByte(r)), CInt(XuMath.UnitToByte(g)), CInt(XuMath.UnitToByte(b)))
                Next
            End Sub)
        Return dst                                    ' 返回
    End Function

    ''' <summary>伽马：f(x)=(x/255)^(1/gamma)。</summary>
    Public Function ApplyGamma(src As XuBitmap, gamma As Double) As XuBitmap
        If Math.Abs(gamma - 1.0) < 1.0E-06 Then Return src.Clone()   ' 无需
        Dim lut(255) As Integer                        ' 表
        Dim inv As Double = 1.0 / Math.Max(0.01, gamma)   ' 指数
        For i = 0 To 255
            lut(i) = CInt(XuMath.UnitToByte(Math.Pow(i / 255.0, inv)))   ' 构建
        Next
        Return ApplyChannelLuts(src, lut, lut, lut)    ' 应用
    End Function

    ''' <summary>灰度化：按三个整数权重加权平均（可为负权重）。</summary>
    Public Function ToGrayscale(src As XuBitmap, wr As Integer, wg As Integer, wb As Integer) As XuBitmap
        Dim dst As XuBitmap = src.Clone()                          ' 结果
        Dim sum As Integer = Math.Max(1, Math.Abs(wr) + Math.Abs(wg) + Math.Abs(wb))   ' 权重和
        Dim w As Integer = src.Width                               ' 宽
        Parallel.For(0, src.Height,
            Sub(y)
                Dim row As Integer = y * w                         ' 行
                For x = 0 To w - 1
                    Dim p As Integer = dst.Pixels(row + x)         ' 像素
                    ' 整数除法用 \，与 C# 的 int / int 完全一致。
                    Dim gray As Integer = XuMath.ClampInt(((((p >> 16) And &HFF) * wr) + (((p >> 8) And &HFF) * wg) + ((p And &HFF) * wb)) \ sum, 0, 255)
                    dst.Pixels(row + x) = XuMath.Argb((p >> 24) And &HFF, gray, gray, gray)   ' 写灰度
                Next
            End Sub)
        Return dst                                                 ' 返回
    End Function

    ' ---------------------------------------------------------------------
    ' 模糊族
    ' ---------------------------------------------------------------------

    ''' <summary>单通道盒式模糊：行/列前缀和做到 O(1)/像素，徐某最得意的优化之一。</summary>
    Private Function BlurPlane(plane As Integer(), w As Integer, h As Integer, r As Integer) As Integer()
        Dim tmp(plane.Length - 1) As Integer           ' 横向结果
        Parallel.For(0, h,
            Sub(y)
                Dim prefix(w) As Integer                ' 行前缀和
                Dim row As Integer = y * w              ' 行起点
                For x = 0 To w - 1
                    prefix(x + 1) = prefix(x) + plane(row + x)   ' 构建
                Next
                For x = 0 To w - 1
                    Dim l As Integer = Math.Max(0, x - r)        ' 左边界
                    Dim rr As Integer = Math.Min(w - 1, x + r)   ' 右边界
                    tmp(row + x) = (prefix(rr + 1) - prefix(l)) \ (rr - l + 1)   ' 均值
                Next
            End Sub)
        Dim outp(plane.Length - 1) As Integer          ' 纵向结果
        Parallel.For(0, w,
            Sub(x)
                Dim prefix(h) As Integer                ' 列前缀和
                For y = 0 To h - 1
                    prefix(y + 1) = prefix(y) + tmp(y * w + x)   ' 构建
                Next
                For y = 0 To h - 1
                    Dim t As Integer = Math.Max(0, y - r)        ' 上边界
                    Dim b As Integer = Math.Min(h - 1, y + r)    ' 下边界
                    outp(y * w + x) = (prefix(b + 1) - prefix(t)) \ (b - t + 1)   ' 均值
                Next
            End Sub)
        Return outp                                     ' 返回
    End Function

    ''' <summary>盒式模糊（均值滤波），三个通道分别处理，保留 alpha。</summary>
    Public Function BoxBlur(src As XuBitmap, radius As Integer) As XuBitmap
        If radius <= 0 Then Return src.Clone()          ' 半径非法
        Dim w As Integer = src.Width, h As Integer = src.Height   ' 尺寸
        Dim r As Integer = Math.Min(radius, Math.Max(1, Math.Max(w, h) \ 2))   ' 限幅
        Dim dst As XuBitmap = src.Clone()               ' 结果
        Dim n As Integer = w * h                        ' 像素数
        For ch = 0 To 2                                 ' 三个通道
            Dim chIdx As Integer = ch                   ' 闭包用局部副本，避免共享循环变量
            Dim shift As Integer = If(ch = 0, 16, If(ch = 1, 8, 0))   ' 通道位偏移
            Dim plane(n - 1) As Integer                 ' 单通道平面
            Parallel.For(0, h,
                Sub(y)
                    Dim row As Integer = y * w
                    For x = 0 To w - 1
                        plane(row + x) = (dst.Pixels(row + x) >> shift) And &HFF   ' 提取通道
                    Next
                End Sub)
            Dim blurred As Integer() = BlurPlane(plane, w, h, r)   ' 模糊
            Parallel.For(0, h,
                Sub(y)
                    Dim row As Integer = y * w
                    For x = 0 To w - 1
                        Dim p As Integer = dst.Pixels(row + x)                                  ' 原像素
                        Dim rr As Integer = If(chIdx = 0, blurred(row + x), (p >> 16) And &HFF) ' 红
                        Dim gg As Integer = If(chIdx = 1, blurred(row + x), (p >> 8) And &HFF)  ' 绿
                        Dim bb As Integer = If(chIdx = 2, blurred(row + x), p And &HFF)         ' 蓝
                        dst.Pixels(row + x) = XuMath.Argb((p >> 24) And &HFF, rr, gg, bb)       ' 合成
                    Next
                End Sub)
        Next
        Return dst                                      ' 返回
    End Function

    ''' <summary>均值滤波：半径 0 不处理，否则就是盒式模糊。</summary>
    Public Function MeanFilter(src As XuBitmap, radius As Integer) As XuBitmap
        Return If(radius <= 0, src.Clone(), BoxBlur(src, radius))   ' 复用
    End Function

    ''' <summary>高斯模糊：三次盒式近似（σ 越大越平滑）。</summary>
    Public Function GaussianBlur(src As XuBitmap, sigma As Double) As XuBitmap
        If sigma <= 0.1 Then Return src.Clone()          ' 太小
        Dim r1 As Integer = Math.Max(1, CInt(Math.Round(sigma * 0.75)))   ' 第一次半径
        Dim r2 As Integer = Math.Max(1, CInt(Math.Round(sigma * 0.6)))    ' 第二次
        Dim result As XuBitmap = BoxBlur(src, r1)        ' 第一次
        result = BoxBlur(result, r2)                     ' 第二次
        result = BoxBlur(result, r1)                     ' 第三次
        Return result                                    ' 返回
    End Function

    ''' <summary>动感模糊：沿角度方向做线性卷积。</summary>
    Public Function MotionBlur(src As XuBitmap, angleDegrees As Double, length As Integer) As XuBitmap
        If length <= 1 Then Return src.Clone()           ' 无需
        Dim w As Integer = src.Width, h As Integer = src.Height   ' 尺寸
        Dim rad As Double = angleDegrees * XuMath.Deg2Rad         ' 转弧度
        Dim dx As Double = Math.Cos(rad), dy As Double = Math.Sin(rad)   ' 方向
        Dim half As Integer = Math.Max(1, length \ 2)             ' 半长
        Dim dst As New XuBitmap(w, h)                             ' 输出
        Parallel.For(0, h,
            Sub(y)
                For x = 0 To w - 1
                    Dim r As Double = 0, g As Double = 0, b As Double = 0, a As Double = 0   ' 累加器
                    For k = -half To half                              ' 沿方向采样
                        Dim p As Integer = src.SampleBilinear(x + dx * k, y + dy * k)   ' 双线性
                        a += (p >> 24) And &HFF : r += (p >> 16) And &HFF : g += (p >> 8) And &HFF : b += p And &HFF
                    Next
                    Dim n As Double = half * 2 + 1                     ' 样本数
                    dst.Pixels(y * w + x) = XuMath.Argb(CInt(a / n + 0.5), CInt(r / n + 0.5), CInt(g / n + 0.5), CInt(b / n + 0.5))   ' 平均
                Next
            End Sub)
        Return dst                                                 ' 返回
    End Function

    ''' <summary>径向模糊：从中心向外缩放采样，产生速度感。</summary>
    Public Function RadialBlur(src As XuBitmap, strength As Integer) As XuBitmap
        If strength <= 0 Then Return src.Clone()         ' 无需
        Dim w As Integer = src.Width, h As Integer = src.Height    ' 尺寸
        Dim cx As Double = (w - 1) / 2.0, cy As Double = (h - 1) / 2.0   ' 中心
        Dim samples As Integer = Math.Min(24, Math.Max(4, strength))     ' 采样数
        Dim dst As New XuBitmap(w, h)                                   ' 输出
        Parallel.For(0, h,
            Sub(y)
                For x = 0 To w - 1
                    Dim r As Double = 0, g As Double = 0, b As Double = 0, a As Double = 0   ' 累加
                    For k = 0 To samples - 1                                ' 径向采样
                        Dim t As Double = 1.0 - CDbl(k) / samples * (strength / 100.0)   ' 缩放比例
                        Dim p As Integer = src.SampleBilinear(cx + (x - cx) * t, cy + (y - cy) * t)   ' 采样
                        a += (p >> 24) And &HFF : r += (p >> 16) And &HFF : g += (p >> 8) And &HFF : b += p And &HFF
                    Next
                    dst.Pixels(y * w + x) = XuMath.Argb(CInt(a / samples + 0.5), CInt(r / samples + 0.5), CInt(g / samples + 0.5), CInt(b / samples + 0.5))   ' 平均
                Next
            End Sub)
        Return dst                                                     ' 返回
    End Function

    ''' <summary>反锐化掩模：p + (p-blur)*amount，带最小差异阈值。</summary>
    Public Function UnsharpMask(src As XuBitmap, radius As Double, amount As Double, threshold As Double) As XuBitmap
        If Math.Abs(amount) <= 1.0E-06 Then Return src.Clone()      ' 无需
        Dim blurred As XuBitmap = GaussianBlur(src, Math.Max(0.3, radius))   ' 模糊版
        Dim dst As XuBitmap = src.Clone()                            ' 结果
        Dim thr As Double = threshold * 2.55                         ' 阈值换算
        Dim w As Integer = src.Width                                 ' 宽
        Parallel.For(0, src.Height,
            Sub(y)
                Dim row As Integer = y * w                           ' 行
                For x = 0 To w - 1
                    Dim p As Integer = dst.Pixels(row + x)           ' 原
                    Dim bp As Integer = blurred.Pixels(row + x)      ' 模糊
                    Dim dr As Integer = ((p >> 16) And &HFF) - ((bp >> 16) And &HFF)   ' 红差
                    Dim dg As Integer = ((p >> 8) And &HFF) - ((bp >> 8) And &HFF)     ' 绿差
                    Dim db As Integer = (p And &HFF) - (bp And &HFF)                   ' 蓝差
                    Dim maxDiff As Integer = Math.Max(Math.Abs(dr), Math.Max(Math.Abs(dg), Math.Abs(db)))   ' 最大差
                    If maxDiff < thr Then Continue For                ' 低于阈值不锐化
                    dst.Pixels(row + x) = XuMath.Argb((p >> 24) And &HFF,
                        XuMath.ClampInt(CInt(((p >> 16) And &HFF) + dr * amount), 0, 255),
                        XuMath.ClampInt(CInt(((p >> 8) And &HFF) + dg * amount), 0, 255),
                        XuMath.ClampInt(CInt((p And &HFF) + db * amount), 0, 255))
                Next
            End Sub)
        Return dst                                    ' 返回
    End Function

    ''' <summary>边缘保留降噪：3×3 双边权重，随后可做色度降噪。</summary>
    Public Function Denoise(src As XuBitmap, luma As Double, chroma As Double) As XuBitmap
        If luma <= 0 AndAlso chroma <= 0 Then Return src.Clone()   ' 无需
        Dim w As Integer = src.Width, h As Integer = src.Height    ' 尺寸
        Dim sigma As Double = Math.Max(1.0, luma / 100.0 * 55.0)   ' 相似度阈值
        Dim tmp As New XuBitmap(w, h)                              ' 中间结果
        Parallel.For(0, h,
            Sub(y)
                For x = 0 To w - 1
                    Dim center As Integer = src.Pixels(y * w + x)          ' 中心像素
                    Dim sumR As Double = 0, sumG As Double = 0, sumB As Double = 0, sumW As Double = 0   ' 加权
                    For dy = -1 To 1                                       ' 3×3
                        For dx = -1 To 1
                            Dim p As Integer = src.Get(x + dx, y + dy)      ' 邻域
                            Dim diff As Double = Math.Abs(((p >> 16) And &HFF) - ((center >> 16) And &HFF)) +
                                                 Math.Abs(((p >> 8) And &HFF) - ((center >> 8) And &HFF)) +
                                                 Math.Abs((p And &HFF) - (center And &HFF))   ' 颜色差
                            Dim weight As Double = Math.Exp(-(diff * diff) / (2 * sigma * sigma + 1.0E-06))   ' 高斯权重
                            sumR += ((p >> 16) And &HFF) * weight : sumG += ((p >> 8) And &HFF) * weight : sumB += (p And &HFF) * weight : sumW += weight
                        Next
                    Next
                    Dim keep As Double = 1.0 - luma / 200.0                ' 保留中心比例
                    tmp.Pixels(y * w + x) = XuMath.Argb((center >> 24) And &HFF,
                        XuMath.ClampInt(CInt(((center >> 16) And &HFF) * keep + sumR / sumW * (1 - keep)), 0, 255),
                        XuMath.ClampInt(CInt(((center >> 8) And &HFF) * keep + sumG / sumW * (1 - keep)), 0, 255),
                        XuMath.ClampInt(CInt((center And &HFF) * keep + sumB / sumW * (1 - keep)), 0, 255))
                Next
            End Sub)
        If chroma > 0 Then                                          ' 色度降噪
            Dim blurred As XuBitmap = BoxBlur(tmp, 1)                ' 轻微模糊
            Dim mix As Double = chroma / 100.0 * 0.7                 ' 混合比例
            Dim outBmp As XuBitmap = tmp.Clone()                     ' 结果
            Parallel.For(0, h,
                Sub(y)
                    Dim row As Integer = y * w
                    For x = 0 To w - 1
                        Dim p As Integer = tmp.Pixels(row + x)           ' 原
                        Dim bp As Integer = blurred.Pixels(row + x)      ' 模糊
                        Dim y0 As Double = LumaPx(p), y1 As Double = LumaPx(bp)   ' 两个亮度
                        Dim dr As Double = (((bp >> 16) And &HFF) - y1) - (((p >> 16) And &HFF) - y0)   ' 红色度差
                        Dim dg As Double = (((bp >> 8) And &HFF) - y1) - (((p >> 8) And &HFF) - y0)     ' 绿色度差
                        Dim db As Double = ((bp And &HFF) - y1) - ((p And &HFF) - y0)                   ' 蓝色度差
                        outBmp.Pixels(row + x) = XuMath.Argb((p >> 24) And &HFF,
                            XuMath.ClampInt(CInt(((p >> 16) And &HFF) + dr * mix), 0, 255),
                            XuMath.ClampInt(CInt(((p >> 8) And &HFF) + dg * mix), 0, 255),
                            XuMath.ClampInt(CInt((p And &HFF) + db * mix), 0, 255))
                    Next
                End Sub)
            Return outBmp                                            ' 返回
        End If
        Return tmp                                                   ' 返回
    End Function

    ''' <summary>清晰度/局部对比：大半径反锐化掩模。</summary>
    Public Function Clarity(src As XuBitmap, amount As Double, radius As Integer) As XuBitmap
        Return If(Math.Abs(amount) < 1.0E-06, src.Clone(), UnsharpMask(src, Math.Max(2, radius), amount / 100.0 * 0.9, 0))   ' 复用
    End Function

    ''' <summary>去雾：暗通道先验简化版；负值则加雾。</summary>
    Public Function Dehaze(src As XuBitmap, amount As Double) As XuBitmap
        If Math.Abs(amount) < 1.0E-06 Then Return src.Clone()   ' 无需
        Dim w As Integer = src.Width, h As Integer = src.Height ' 尺寸
        Dim radius As Integer = Math.Max(2, Math.Min(w, h) \ 40)   ' 雾估计半径
        Dim veil As XuBitmap = BoxBlur(src, radius)              ' 雾层
        Dim k As Double = amount / 100.0                         ' 强度
        Dim dst As XuBitmap = src.Clone()                        ' 结果
        If k < 0 Then                                            ' 加雾
            Dim mix As Double = Math.Min(1.0, -k) * 0.85          ' 混合比例
            Parallel.For(0, h,
                Sub(y)
                    Dim row As Integer = y * w
                    For x = 0 To w - 1
                        Dim p As Integer = dst.Pixels(row + x)        ' 原
                        Dim v As Integer = veil.Pixels(row + x)       ' 雾
                        Dim tr As Double = ((v >> 16) And &HFF) * 0.55 + 245 * 0.45   ' 目标雾色
                        Dim tg As Double = ((v >> 8) And &HFF) * 0.55 + 245 * 0.45
                        Dim tb As Double = (v And &HFF) * 0.55 + 245 * 0.45
                        dst.Pixels(row + x) = XuMath.Argb((p >> 24) And &HFF,
                            XuMath.ClampInt(CInt(((p >> 16) And &HFF) * (1 - mix) + tr * mix), 0, 255),
                            XuMath.ClampInt(CInt(((p >> 8) And &HFF) * (1 - mix) + tg * mix), 0, 255),
                            XuMath.ClampInt(CInt((p And &HFF) * (1 - mix) + tb * mix), 0, 255))
                    Next
                End Sub)
            Return dst                                           ' 返回
        End If
        Parallel.For(0, h,
            Sub(y)
                Dim row As Integer = y * w                                ' 行
                For x = 0 To w - 1
                    Dim p As Integer = dst.Pixels(row + x)                ' 原
                    Dim v As Integer = veil.Pixels(row + x)               ' 雾
                    Dim dark As Integer = Math.Min((v >> 16) And &HFF, Math.Min((v >> 8) And &HFF, v And &HFF))   ' 暗通道
                    Dim t As Double = XuMath.Clamp(1.0 - k * (dark / 255.0) * 0.85, 0.25, 1.0)   ' 透射率
                    dst.Pixels(row + x) = XuMath.Argb((p >> 24) And &HFF,
                        CInt(XuMath.UnitToByte(((((p >> 16) And &HFF) / 255.0) - 0.9 * (1 - t)) / t + (1 - t) * 0.15)),
                        CInt(XuMath.UnitToByte(((((p >> 8) And &HFF) / 255.0) - 0.9 * (1 - t)) / t + (1 - t) * 0.15)),
                        CInt(XuMath.UnitToByte((((p And &HFF) / 255.0) - 0.9 * (1 - t)) / t + (1 - t) * 0.15)))
                Next
            End Sub)
        Return dst                                                    ' 返回
    End Function

    ' ---------------------------------------------------------------------
    ' 卷积/边缘/阈值
    ' ---------------------------------------------------------------------

    ''' <summary>3×3 卷积；grayResult 表示输出灰度。</summary>
    Public Function Convolve3x3(src As XuBitmap, kernel As Double(), bias As Double, grayResult As Boolean) As XuBitmap
        Dim w As Integer = src.Width, h As Integer = src.Height   ' 尺寸
        Dim dst As New XuBitmap(w, h)                             ' 输出
        Parallel.For(0, h,
            Sub(y)
                For x = 0 To w - 1
                    Dim sumR As Double = 0, sumG As Double = 0, sumB As Double = 0   ' 累加
                    For ky = -1 To 1
                        For kx = -1 To 1
                            Dim p As Integer = src.Get(x + kx, y + ky)                  ' 邻域
                            Dim kv As Double = kernel((ky + 1) * 3 + (kx + 1))          ' 系数
                            sumR += ((p >> 16) And &HFF) * kv : sumG += ((p >> 8) And &HFF) * kv : sumB += (p And &HFF) * kv
                        Next
                    Next
                    Dim alpha As Integer = (src.Pixels(y * w + x) >> 24) And &HFF        ' alpha
                    If grayResult Then                                                    ' 灰度输出
                        Dim g As Integer = XuMath.ClampInt(CInt((sumR + sumG + sumB) / 3.0 + bias + 0.5), 0, 255)
                        dst.Pixels(y * w + x) = XuMath.Argb(alpha, g, g, g)
                    Else                                                                  ' 彩色输出
                        dst.Pixels(y * w + x) = XuMath.Argb(alpha,
                            XuMath.ClampInt(CInt(sumR + bias + 0.5), 0, 255),
                            XuMath.ClampInt(CInt(sumG + bias + 0.5), 0, 255),
                            XuMath.ClampInt(CInt(sumB + bias + 0.5), 0, 255))
                    End If
                Next
            End Sub)
        Return dst                                              ' 返回
    End Function

    ''' <summary>Sobel 边缘强度图（灰度）。</summary>
    Public Function Sobel(src As XuBitmap) As XuBitmap
        Dim gray As XuBitmap = ToGrayscale(src, 1, 1, 1)        ' 先灰度
        Dim w As Integer = src.Width, h As Integer = src.Height ' 尺寸
        Dim dst As New XuBitmap(w, h)                           ' 输出
        Dim kx As Integer() = {-1, 0, 1, -2, 0, 2, -1, 0, 1}    ' 横向核
        Dim ky As Integer() = {-1, -2, -1, 0, 0, 0, 1, 2, 1}    ' 纵向核
        Parallel.For(0, h,
            Sub(y)
                For x = 0 To w - 1
                    Dim gx As Integer = 0, gy As Integer = 0        ' 梯度
                    For j = -1 To 1
                        For i = -1 To 1
                            Dim v As Integer = (gray.Get(x + i, y + j) >> 16) And &HFF   ' 灰度值
                            Dim idx As Integer = (j + 1) * 3 + (i + 1)                   ' 核下标
                            gx += v * kx(idx) : gy += v * ky(idx)
                        Next
                    Next
                    Dim mag As Integer = XuMath.ClampInt(CInt(Math.Sqrt(gx * gx + gy * gy)), 0, 255)   ' 幅值
                    dst.Pixels(y * w + x) = XuMath.Argb(255, mag, mag, mag)
                Next
            End Sub)
        Return dst                                              ' 返回
    End Function

    ''' <summary>把红色边缘叠加到彩图。</summary>
    Public Function SobelOverlay(src As XuBitmap, threshold As Integer, opacity As Double) As XuBitmap
        Dim edges As XuBitmap = Sobel(src)                      ' 边缘图
        Dim dst As XuBitmap = src.Clone()                       ' 结果
        Dim a As Double = XuMath.Clamp(opacity, 0, 1)           ' 不透明度
        Dim w As Integer = src.Width
        Parallel.For(0, src.Height,
            Sub(y)
                Dim row As Integer = y * w
                For x = 0 To w - 1
                    Dim e As Integer = (edges.Pixels(row + x) >> 16) And &HFF   ' 边缘强度
                    If e < threshold Then Continue For                         ' 低于阈值跳过
                    Dim p As Integer = dst.Pixels(row + x)                     ' 原像素
                    Dim r As Integer = XuMath.ClampInt(CInt(((p >> 16) And &HFF) * (1 - a) + 255 * a), 0, 255)   ' 红
                    Dim g As Integer = XuMath.ClampInt(CInt(((p >> 8) And &HFF) * (1 - a) * 0.6 + ((p >> 8) And &HFF) * 0.4), 0, 255)   ' 压绿
                    Dim b As Integer = XuMath.ClampInt(CInt((p And &HFF) * (1 - a) * 0.6 + (p And &HFF) * 0.4), 0, 255)   ' 压蓝
                    dst.Pixels(row + x) = XuMath.Argb((p >> 24) And &HFF, r, g, b)
                Next
            End Sub)
        Return dst                                              ' 返回
    End Function

    ''' <summary>固定阈值二值化（先灰度）。</summary>
    Public Function ThresholdFixed(src As XuBitmap, threshold As Integer) As XuBitmap
        Dim gray As XuBitmap = ToGrayscale(src, 1, 1, 1)        ' 灰度
        Dim w As Integer = src.Width
        Parallel.For(0, src.Height,
            Sub(y)
                Dim row As Integer = y * w
                For x = 0 To w - 1
                    Dim p As Integer = gray.Pixels(row + x)          ' 像素
                    Dim v As Integer = If(((p >> 16) And &HFF) > threshold, 255, 0)   ' 二值
                    gray.Pixels(row + x) = XuMath.Argb((p >> 24) And &HFF, v, v, v)
                Next
            End Sub)
        Return gray                                             ' 返回
    End Function

    ''' <summary>自适应阈值：隔点采样求平均亮度作为阈值。</summary>
    Public Function ThresholdAdaptive(src As XuBitmap, ByRef usedThreshold As Integer) As XuBitmap
        Dim gray As XuBitmap = ToGrayscale(src, 1, 1, 1)        ' 灰度
        Dim sum As Long = 0 : Dim count As Integer = 0          ' 累加（用 Long 防溢出）
        For y = 0 To gray.Height - 1 Step 2                     ' 隔行
            For x = 0 To gray.Width - 1 Step 2                  ' 隔列
                sum += (gray.Pixels(y * gray.Width + x) >> 16) And &HFF   ' 累加
                count += 1
            Next
        Next
        usedThreshold = If(count > 0, CInt(sum \ count), 128)   ' 平均
        Return ThresholdFixed(gray, usedThreshold)              ' 复用
    End Function

    ''' <summary>色调分离：把 256 级压成 levels 级。</summary>
    Public Function Posterize(src As XuBitmap, levels As Integer) As XuBitmap
        Dim n As Integer = XuMath.ClampInt(levels, 2, 32)       ' 级数
        Dim lut(255) As Integer                                 ' 表
        For i = 0 To 255
            Dim level As Integer = CInt(Math.Round(i / 255.0 * (n - 1)))          ' 量化
            lut(i) = CInt(Math.Round(CDbl(level) / (n - 1) * 255.0))              ' 反量化
        Next
        Return ApplyChannelLuts(src, lut, lut, lut)             ' 应用
    End Function

    ''' <summary>伪彩色：亮度映射到紫→红→黄→绿→青。</summary>
    Public Function PseudoColor(src As XuBitmap) As XuBitmap
        Dim dst As XuBitmap = src.Clone()                       ' 结果
        Dim w As Integer = src.Width
        Parallel.For(0, src.Height,
            Sub(y)
                Dim row As Integer = y * w
                For x = 0 To w - 1
                    Dim p As Integer = dst.Pixels(row + x)              ' 像素
                    Dim luma As Double = LumaPx(p) / 255.0                ' 亮度
                    Dim hue As Double = 270.0 - 270.0 * luma            ' 色相
                    Dim r As Double, g As Double, b As Double           ' RGB 输出
                    XuMath.HsvToRgb(hue, 0.85, XuMath.Clamp(0.25 + luma * 0.9, 0, 1), r, g, b)   ' HSV
                    dst.Pixels(row + x) = XuMath.Argb((p >> 24) And &HFF, CInt(XuMath.UnitToByte(r)), CInt(XuMath.UnitToByte(g)), CInt(XuMath.UnitToByte(b)))
                Next
            End Sub)
        Return dst                                                   ' 返回
    End Function

    ''' <summary>对数变换：提亮暗部，参数控制与线性混合比例。</summary>
    Public Function ToneLog(src As XuBitmap, strength As Double) As XuBitmap
        Dim k As Double = XuMath.Clamp(strength, 0, 1)           ' 强度
        Dim denom As Double = Math.Log(1.0 + 255.0)              ' 归一化分母
        Dim lut(255) As Integer                                  ' 表
        For i = 0 To 255
            Dim logV As Double = Math.Log(1.0 + i) / denom * 255.0   ' 对数曲线
            lut(i) = CInt(XuMath.UnitToByte(XuMath.Lerp(i / 255.0, logV / 255.0, k)))   ' 混合
        Next
        Return ApplyChannelLuts(src, lut, lut, lut)              ' 应用
    End Function

    ''' <summary>反色。</summary>
    Public Function Invert(src As XuBitmap) As XuBitmap
        Dim lut(255) As Integer                                  ' 表
        For i = 0 To 255
            lut(i) = 255 - i                                     ' 反相
        Next
        Return ApplyChannelLuts(src, lut, lut, lut)              ' 应用
    End Function

    ''' <summary>分段线性对比拉伸。</summary>
    Public Function ContrastStretch(src As XuBitmap, param As Integer) As XuBitmap
        Dim knee As Double = XuMath.Clamp(param / 100.0, 0.05, 0.45)   ' 拐点
        Dim lut(255) As Integer                                        ' 表
        For i = 0 To 255
            Dim x As Double = i / 255.0                                 ' 输入
            Dim y As Double
            If x < knee Then
                y = x * 0.5                                             ' 暗部压暗
            ElseIf x > 1.0 - knee Then
                y = 1.0 - (1.0 - x) * 0.5                               ' 亮部提亮
            Else
                y = 0.5 + (x - 0.5) * 1.6                               ' 中间拉开
            End If
            lut(i) = CInt(XuMath.UnitToByte(y))                         ' 写入
        Next
        Return ApplyChannelLuts(src, lut, lut, lut)                    ' 应用
    End Function

    ''' <summary>像素化：块内取平均色。</summary>
    Public Function Pixelate(src As XuBitmap, block As Integer) As XuBitmap
        Dim b As Integer = XuMath.ClampInt(block, 2, 256)             ' 块大小
        Dim w As Integer = src.Width, h As Integer = src.Height
        Dim dst As New XuBitmap(w, h)                                  ' 输出
        For by = 0 To h - 1 Step b                                     ' 逐块行
            For bx = 0 To w - 1 Step b                                 ' 逐块列
                Dim x1 As Integer = Math.Min(w, bx + b), y1 As Integer = Math.Min(h, by + b)   ' 块边界
                Dim r As Long = 0, g As Long = 0, bl As Long = 0, a As Long = 0, n As Long = 0  ' 累加
                For y = by To y1 - 1
                    For x = bx To x1 - 1
                        Dim p As Integer = src.Pixels(y * w + x)       ' 像素
                        r += (p >> 16) And &HFF : g += (p >> 8) And &HFF : bl += p And &HFF : a += (p >> 24) And &HFF : n += 1
                    Next
                Next
                Dim avg As Integer = XuMath.Argb(CInt(a \ n), CInt(r \ n), CInt(g \ n), CInt(bl \ n))   ' 平均色
                For y = by To y1 - 1
                    For x = bx To x1 - 1
                        dst.Pixels(y * w + x) = avg                  ' 填充
                    Next
                Next
            Next
        Next
        Return dst                                                     ' 返回
    End Function

    ''' <summary>浮雕。</summary>
    Public Function Emboss(src As XuBitmap) As XuBitmap
        Return Convolve3x3(src, New Double() {-2, -1, 0, -1, 1, 1, 0, 1, 2}, 128.0, True)   ' 经典核
    End Function

    ''' <summary>素描：灰度反相模糊后做颜色减淡。</summary>
    Public Function Sketch(src As XuBitmap) As XuBitmap
        Dim gray As XuBitmap = ToGrayscale(src, 1, 1, 1)        ' 灰度
        Dim inv As XuBitmap = Invert(gray)                      ' 反相
        Dim blurred As XuBitmap = GaussianBlur(inv, 6.0)        ' 大模糊
        Dim w As Integer = src.Width
        Parallel.For(0, src.Height,
            Sub(y)
                Dim row As Integer = y * w
                For x = 0 To w - 1
                    Dim g As Integer = (gray.Pixels(row + x) >> 16) And &HFF       ' 灰度
                    Dim b As Integer = (blurred.Pixels(row + x) >> 16) And &HFF    ' 模糊
                    Dim dodge As Integer = If(b >= 255, 255, Math.Min(255, CInt(g * 255.0 / (255 - b + 1))))   ' 颜色减淡
                    gray.Pixels(row + x) = XuMath.Argb((gray.Pixels(row + x) >> 24) And &HFF, dodge, dodge, dodge)
                Next
            End Sub)
        Return gray                                             ' 返回
    End Function

    ''' <summary>双色调：按亮度在两种颜色间插值。</summary>
    Public Function Duotone(src As XuBitmap, shadow As Integer, highlight As Integer) As XuBitmap
        Dim dst As XuBitmap = src.Clone()                       ' 结果
        Dim sr As Integer = (shadow >> 16) And &HFF, sg As Integer = (shadow >> 8) And &HFF, sb As Integer = shadow And &HFF     ' 暗部色
        Dim hr As Integer = (highlight >> 16) And &HFF, hg As Integer = (highlight >> 8) And &HFF, hb As Integer = highlight And &HFF   ' 亮部色
        Dim w As Integer = src.Width
        Parallel.For(0, src.Height,
            Sub(y)
                Dim row As Integer = y * w
                For x = 0 To w - 1
                    Dim p As Integer = dst.Pixels(row + x)              ' 像素
                    Dim t As Double = LumaPx(p) / 255.0                   ' 亮度
                    dst.Pixels(row + x) = XuMath.Argb((p >> 24) And &HFF,
                        CInt(sr + (hr - sr) * t), CInt(sg + (hg - sg) * t), CInt(sb + (hb - sb) * t))   ' 插值
                Next
            End Sub)
        Return dst                                                  ' 返回
    End Function

    ''' <summary>暗角：smoothstep 径向遮罩，正数压暗负数提亮。</summary>
    Public Function Vignette(src As XuBitmap, amount As Double, midpoint As Double, feather As Double) As XuBitmap
        If Math.Abs(amount) < 1.0E-06 Then Return src.Clone()    ' 无需
        Dim w As Integer = src.Width, h As Integer = src.Height   ' 尺寸
        Dim cx As Double = (w - 1) / 2.0, cy As Double = (h - 1) / 2.0   ' 中心
        Dim maxDist As Double = Math.Sqrt(cx * cx + cy * cy)     ' 最大距离
        Dim mid As Double = XuMath.Clamp(midpoint / 100.0, 0.05, 0.95)   ' 起始
        Dim featherK As Double = XuMath.Clamp(feather / 100.0, 0.01, 1.0)   ' 羽化
        Dim strength As Double = amount / 100.0                  ' 强度
        Dim dst As XuBitmap = src.Clone()                        ' 结果
        Parallel.For(0, h,
            Sub(y)
                Dim row As Integer = y * w
                For x = 0 To w - 1
                    Dim dx As Double = (x - cx) / maxDist, dy As Double = (y - cy) / maxDist   ' 归一化距离
                    Dim dist As Double = Math.Sqrt(dx * dx + dy * dy)   ' 距离
                    Dim t As Double = XuMath.SmoothStep(mid, mid + featherK, dist)   ' 遮罩
                    Dim factor As Double = 1.0 + strength * t            ' 增益
                    Dim p As Integer = dst.Pixels(row + x)               ' 像素
                    dst.Pixels(row + x) = XuMath.Argb((p >> 24) And &HFF,
                        CInt(XuMath.UnitToByte(((p >> 16) And &HFF) / 255.0 * factor)),
                        CInt(XuMath.UnitToByte(((p >> 8) And &HFF) / 255.0 * factor)),
                        CInt(XuMath.UnitToByte((p And &HFF) / 255.0 * factor)))
                Next
            End Sub)
        Return dst                                                   ' 返回
    End Function

    ''' <summary>柔光：高光模糊后屏幕叠加。</summary>
    Public Function SoftGlow(src As XuBitmap, threshold As Double, amount As Double, radius As Double) As XuBitmap
        If amount <= 0 Then Return src.Clone()                   ' 无强度
        Dim blurred As XuBitmap = GaussianBlur(src, Math.Max(2.0, radius))   ' 模糊
        Dim thr As Double = XuMath.Clamp(threshold / 100.0, 0, 1)   ' 阈值
        Dim k As Double = XuMath.Clamp(amount / 100.0, 0, 1)        ' 强度
        Dim dst As XuBitmap = src.Clone()                           ' 结果
        Dim w As Integer = src.Width
        Parallel.For(0, src.Height,
            Sub(y)
                Dim row As Integer = y * w
                For x = 0 To w - 1
                    Dim p As Integer = dst.Pixels(row + x)           ' 原
                    Dim b As Integer = blurred.Pixels(row + x)       ' 模糊
                    Dim mask As Double = XuMath.SmoothStep(thr, 1.0, LumaPx(b) / 255.0)   ' 高光掩膜
                    dst.Pixels(row + x) = XuMath.Argb((p >> 24) And &HFF,
                        CInt(XuMath.UnitToByte((((p >> 16) And &HFF) + ((b >> 16) And &HFF) * mask * k * 0.6) / 255.0)),
                        CInt(XuMath.UnitToByte((((p >> 8) And &HFF) + ((b >> 8) And &HFF) * mask * k * 0.6) / 255.0)),
                        CInt(XuMath.UnitToByte(((p And &HFF) + (b And &HFF) * mask * k * 0.6) / 255.0)))
                Next
            End Sub)
        Return dst                                                   ' 返回
    End Function

    ''' <summary>光晕：高光溢出偏红。</summary>
    Public Function Halation(src As XuBitmap, amount As Double, scale As Double, protectEv As Double) As XuBitmap
        If amount <= 0 Then Return src.Clone()                       ' 无强度
        Dim k As Double = XuMath.Clamp(amount / 100.0, 0, 1)         ' 强度
        Dim sigma As Double = Math.Max(2.0, Math.Min(src.Width, src.Height) / 90.0 * scale)   ' 扩散
        Dim blurred As XuBitmap = GaussianBlur(src, sigma)           ' 模糊高光
        Dim protect As Double = XuMath.Clamp(1.0 - protectEv / 10.0, 0.15, 1.0)   ' 保护
        Dim dst As XuBitmap = src.Clone()                            ' 结果
        Dim w As Integer = src.Width
        Parallel.For(0, src.Height,
            Sub(y)
                Dim row As Integer = y * w
                For x = 0 To w - 1
                    Dim p As Integer = dst.Pixels(row + x)            ' 原
                    Dim b As Integer = blurred.Pixels(row + x)        ' 模糊
                    Dim mask As Double = XuMath.SmoothStep(0.55, 1.0, LumaPx(b) / 255.0) * protect   ' 掩膜
                    dst.Pixels(row + x) = XuMath.Argb((p >> 24) And &HFF,
                        XuMath.ClampInt(CInt(((p >> 16) And &HFF) + 200 * mask * k), 0, 255),
                        XuMath.ClampInt(CInt(((p >> 8) And &HFF) + 70 * mask * k), 0, 255),
                        XuMath.ClampInt(CInt((p And &HFF) + 25 * mask * k), 0, 255))
                Next
            End Sub)
        Return dst                                                    ' 返回
    End Function

    ''' <summary>眩光：大面积高光泛白。</summary>
    Public Function Glare(src As XuBitmap, amount As Double, threshold As Double) As XuBitmap
        If amount <= 0 Then Return src.Clone()                       ' 无强度
        Dim k As Double = XuMath.Clamp(amount / 100.0, 0, 1)         ' 强度
        Dim blurred As XuBitmap = GaussianBlur(src, Math.Max(6.0, Math.Min(src.Width, src.Height) / 25.0))   ' 大模糊
        Dim thr As Double = XuMath.Clamp(threshold / 100.0, 0, 1)    ' 阈值
        Dim dst As XuBitmap = src.Clone()                            ' 结果
        Dim w As Integer = src.Width
        Parallel.For(0, src.Height,
            Sub(y)
                Dim row As Integer = y * w
                For x = 0 To w - 1
                    Dim p As Integer = dst.Pixels(row + x)            ' 原
                    Dim b As Integer = blurred.Pixels(row + x)        ' 模糊
                    Dim mask As Double = XuMath.SmoothStep(thr, 1.0, LumaPx(b) / 255.0)   ' 掩膜
                    Dim add As Integer = CInt(255 * mask * k * 0.5)   ' 泛白量
                    dst.Pixels(row + x) = XuMath.Argb((p >> 24) And &HFF,
                        XuMath.ClampInt(((p >> 16) And &HFF) + add, 0, 255),
                        XuMath.ClampInt(((p >> 8) And &HFF) + add, 0, 255),
                        XuMath.ClampInt((p And &HFF) + add, 0, 255))
                Next
            End Sub)
        Return dst                                                    ' 返回
    End Function

    ''' <summary>柔光镜：模糊混合 + 类型色偏。</summary>
    Public Function Diffusion(src As XuBitmap, diffType As Integer, strength As Double) As XuBitmap
        If strength <= 0 Then Return src.Clone()                      ' 无强度
        Dim k As Double = XuMath.Clamp(strength / 100.0, 0, 1)        ' 强度
        Dim blurred As XuBitmap = GaussianBlur(src, Math.Max(2.0, Math.Min(src.Width, src.Height) / 120.0))   ' 模糊
        Dim tr As Double = 1.0, tg As Double = 1.0, tb As Double = 1.0   ' 色偏
        If diffType = 0 Then
            tr = 1.05 : tg = 1.0 : tb = 0.94                          ' 黑柔偏暖
        ElseIf diffType = 1 Then
            tr = 1.02 : tg = 1.02 : tb = 1.02                         ' 白柔
        Else
            tr = 1.04 : tg = 0.98 : tb = 1.06                         ' 珠光
        End If
        Dim dst As XuBitmap = src.Clone()
        Dim w As Integer = src.Width
        Parallel.For(0, src.Height,
            Sub(y)
                Dim row As Integer = y * w
                For x = 0 To w - 1
                    Dim p As Integer = dst.Pixels(row + x), b As Integer = blurred.Pixels(row + x)
                    dst.Pixels(row + x) = XuMath.Argb((p >> 24) And &HFF,
                        CInt(XuMath.UnitToByte((((p >> 16) And &HFF) * (1 - k * 0.6) + ((b >> 16) And &HFF) * k * 0.6 * tr) / 255.0)),
                        CInt(XuMath.UnitToByte((((p >> 8) And &HFF) * (1 - k * 0.6) + ((b >> 8) And &HFF) * k * 0.6 * tg) / 255.0)),
                        CInt(XuMath.UnitToByte(((p And &HFF) * (1 - k * 0.6) + (b And &HFF) * k * 0.6 * tb) / 255.0)))
                Next
            End Sub)
        Return dst                                                    ' 返回
    End Function

    ''' <summary>场景宽容度映射：压缩高光/阴影两端。</summary>
    Public Function SceneLatitude(src As XuBitmap, highlightRoom As Double, shadowRoom As Double, rolloff As Double) As XuBitmap
        If Math.Abs(highlightRoom) < 1.0E-06 AndAlso Math.Abs(shadowRoom) < 1.0E-06 Then Return src.Clone()   ' 无需
        Dim m As Double = Math.Max(1.0, rolloff)                  ' 过渡指数
        Dim dst As XuBitmap = src.Clone()
        Dim w As Integer = src.Width
        Parallel.For(0, src.Height,
            Sub(y)
                Dim row As Integer = y * w
                For x = 0 To w - 1
                    Dim p As Integer = dst.Pixels(row + x)
                    Dim r As Double = ((p >> 16) And &HFF) / 255.0, g As Double = ((p >> 8) And &HFF) / 255.0, b As Double = (p And &HFF) / 255.0
                    Dim luma As Double = XuMath.Luma709f(r, g, b)      ' 亮度
                    Dim mapped As Double = luma                        ' 映射值
                    If highlightRoom > 0 AndAlso luma > 0.5 Then       ' 高光压缩
                        mapped = 0.5 + 0.5 * Math.Pow((luma - 0.5) / 0.5, 1.0 / (1.0 + highlightRoom * 0.25))
                    End If
                    If shadowRoom > 0 AndAlso luma < 0.5 Then          ' 阴影提亮
                        mapped = 0.5 - 0.5 * Math.Pow((0.5 - luma) / 0.5, 1.0 + shadowRoom * 0.25)
                    End If
                    Dim ratio As Double = If(luma > 1.0E-05, mapped / luma, 1.0)   ' 比例
                    Dim scaled As Double = 1.0 + (ratio - 1.0) / m     ' rolloff 调整
                    dst.Pixels(row + x) = XuMath.Argb((p >> 24) And &HFF,
                        CInt(XuMath.UnitToByte(r * scaled)), CInt(XuMath.UnitToByte(g * scaled)), CInt(XuMath.UnitToByte(b * scaled)))
                Next
            End Sub)
        Return dst                                                 ' 返回
    End Function

    ''' <summary>对比遮罩：低频亮度掩膜拉开层次。</summary>
    Public Function ContrastMask(src As XuBitmap, highlights As Double, shadowAdj As Double) As XuBitmap
        If Math.Abs(highlights) < 1.0E-06 AndAlso Math.Abs(shadowAdj) < 1.0E-06 Then Return src.Clone()   ' 无需
        Dim baseBlur As XuBitmap = GaussianBlur(src, Math.Max(8.0, Math.Min(src.Width, src.Height) / 18.0))   ' 低频
        Dim hi As Double = highlights / 100.0, sh As Double = shadowAdj / 100.0   ' 系数
        Dim dst As XuBitmap = src.Clone()
        Dim w As Integer = src.Width
        Parallel.For(0, src.Height,
            Sub(y)
                Dim row As Integer = y * w
                For x = 0 To w - 1
                    Dim p As Integer = dst.Pixels(row + x), bp As Integer = baseBlur.Pixels(row + x)
                    Dim local As Double = LumaPx(bp) / 255.0                  ' 局部亮度
                    Dim highMask As Double = XuMath.SmoothStep(0.5, 1.0, local)   ' 高光权重
                    Dim delta As Double = hi * highMask * 55.0 + sh * (1 - highMask) * 55.0   ' 增益
                    dst.Pixels(row + x) = XuMath.Argb((p >> 24) And &HFF,
                        XuMath.ClampInt(CInt(((p >> 16) And &HFF) + delta), 0, 255),
                        XuMath.ClampInt(CInt(((p >> 8) And &HFF) + delta), 0, 255),
                        XuMath.ClampInt(CInt((p And &HFF) + delta), 0, 255))
                Next
            End Sub)
        Return dst                                                        ' 返回
    End Function

    ''' <summary>胶片颗粒：哈希噪声，中间调最明显。</summary>
    Public Function FilmGrain(src As XuBitmap, amount As Double, size As Double, roughness As Double, colorRatio As Double) As XuBitmap
        If amount <= 0 Then Return src.Clone()                     ' 无强度
        Dim w As Integer = src.Width, h As Integer = src.Height    ' 尺寸
        Dim k As Double = XuMath.Clamp(amount / 100.0, 0, 1) * 42.0   ' 基础幅度
        Dim block As Double = XuMath.Clamp(size, 0.5, 4.0)         ' 颗粒尺寸
        Dim rough As Double = XuMath.Clamp(roughness / 100.0, 0, 1)   ' 粗糙度
        Dim color As Double = XuMath.Clamp(colorRatio / 100.0, 0, 1)  ' 彩色比例
        Dim grainStep As Integer = Math.Max(1, CInt(Math.Round(block * 1.5)))   ' 采样步长
        Dim dst As XuBitmap = src.Clone()
        Parallel.For(0, h,
            Sub(y)
                Dim row As Integer = y * w
                For x = 0 To w - 1
                    Dim p As Integer = dst.Pixels(row + x)                    ' 像素
                    Dim luma As Double = LumaPx(p) / 255.0                      ' 亮度
                    Dim weight As Double = 0.35 + 0.65 * (1.0 - Math.Abs(luma - 0.5) * 2.0)   ' 中间调最明显
                    Dim n0 As Double = XuMath.NoiseHash(x \ grainStep, y \ grainStep, 1337)   ' 单色噪声
                    Dim n1 As Double = XuMath.NoiseHash(x \ grainStep, y \ grainStep, 7331)   ' 彩色噪声
                    Dim n2 As Double = XuMath.NoiseHash(x \ grainStep, y \ grainStep, 4242)   ' 彩色噪声
                    Dim mono As Double = n0 * k * weight * (1.0 - rough * 0.3)      ' 单色颗粒
                    Dim cr As Double = XuMath.Lerp(mono, n1 * k * weight, color)    ' 红
                    Dim cg As Double = XuMath.Lerp(mono, n2 * k * weight, color)    ' 绿
                    Dim cb As Double = XuMath.Lerp(mono, n0 * k * weight, color)    ' 蓝
                    dst.Pixels(row + x) = XuMath.Argb((p >> 24) And &HFF,
                        XuMath.ClampInt(CInt(((p >> 16) And &HFF) + cr), 0, 255),
                        XuMath.ClampInt(CInt(((p >> 8) And &HFF) + cg), 0, 255),
                        XuMath.ClampInt(CInt((p And &HFF) + cb), 0, 255))
                Next
            End Sub)
        Return dst                                                         ' 返回
    End Function

    ''' <summary>八色区 HSL：45 度一区，环形距离权重。</summary>
    Public Function ApplyHslBands(src As XuBitmap, hue As Double(), sat As Double(), lum As Double()) As XuBitmap
        Dim dst As XuBitmap = src.Clone()
        Dim w As Integer = src.Width
        Parallel.For(0, src.Height,
            Sub(y)
                Dim row As Integer = y * w
                For x = 0 To w - 1
                    Dim p As Integer = dst.Pixels(row + x)
                    Dim r As Double = ((p >> 16) And &HFF) / 255.0, g As Double = ((p >> 8) And &HFF) / 255.0, b As Double = (p And &HFF) / 255.0
                    Dim h As Double, s As Double, v As Double            ' HSV
                    XuMath.RgbToHsv(r, g, b, h, s, v)
                    Dim band As Integer = XuMath.ClampInt(CInt(h / 45.0), 0, 7)   ' 色区
                    Dim center As Double = band * 45.0 + 22.5                     ' 中心
                    Dim distance As Double = Math.Abs(h - center)                 ' 距离
                    If distance > 180 Then distance = 360 - distance              ' 环形
                    Dim weight As Double = Math.Max(0, 1.0 - distance / 30.0)     ' 权重
                    If weight > 0 Then
                        h = (h + hue(band) * 0.3 * weight + 360) Mod 360          ' 色相
                        s = XuMath.Clamp(s * (1 + sat(band) / 100.0 * weight), 0, 1)   ' 饱和
                        v = XuMath.Clamp(v * (1 + lum(band) / 100.0 * weight), 0, 1)   ' 明度
                        XuMath.HsvToRgb(h, s, v, r, g, b)                         ' 转回
                    End If
                    dst.Pixels(row + x) = XuMath.Argb((p >> 24) And &HFF, CInt(XuMath.UnitToByte(r)), CInt(XuMath.UnitToByte(g)), CInt(XuMath.UnitToByte(b)))
                Next
            End Sub)
        Return dst                                                         ' 返回
    End Function

    ''' <summary>分离色调：阴影/高光各染一种色相。</summary>
    Public Function ApplySplitTone(src As XuBitmap, shadowHue As Double, shadowSat As Double, highlightHue As Double, highlightSat As Double, balance As Double) As XuBitmap
        If shadowSat <= 0 AndAlso highlightSat <= 0 Then Return src.Clone()   ' 无需
        Dim sr As Double, sg As Double, sb As Double        ' 阴影色
        XuMath.HsvToRgb(shadowHue, 1, 1, sr, sg, sb)
        Dim hr As Double, hg As Double, hb As Double        ' 高光色
        XuMath.HsvToRgb(highlightHue, 1, 1, hr, hg, hb)
        Dim split As Double = XuMath.Clamp(0.5 + balance / 200.0, 0, 1)   ' 分界
        Dim sAmount As Double = XuMath.Clamp(shadowSat / 100.0, 0, 1) * 0.35   ' 阴影强度
        Dim hAmount As Double = XuMath.Clamp(highlightSat / 100.0, 0, 1) * 0.35   ' 高光强度
        Dim dst As XuBitmap = src.Clone()
        Dim w As Integer = src.Width
        Parallel.For(0, src.Height,
            Sub(y)
                Dim row As Integer = y * w
                For x = 0 To w - 1
                    Dim p As Integer = dst.Pixels(row + x)
                    Dim luma As Double = LumaPx(p) / 255.0                       ' 亮度
                    Dim shadowMask As Double = (1 - XuMath.SmoothStep(0, split, luma)) * sAmount   ' 阴影权重
                    Dim highMask As Double = XuMath.SmoothStep(split, 1, luma) * hAmount          ' 高光权重
                    Dim r As Double = ((p >> 16) And &HFF) * (1 - shadowMask - highMask) + sr * 255 * shadowMask + hr * 255 * highMask
                    Dim g As Double = ((p >> 8) And &HFF) * (1 - shadowMask - highMask) + sg * 255 * shadowMask + hg * 255 * highMask
                    Dim b As Double = (p And &HFF) * (1 - shadowMask - highMask) + sb * 255 * shadowMask + hb * 255 * highMask
                    dst.Pixels(row + x) = XuMath.Argb((p >> 24) And &HFF,
                        XuMath.ClampInt(CInt(r), 0, 255), XuMath.ClampInt(CInt(g), 0, 255), XuMath.ClampInt(CInt(b), 0, 255))
                Next
            End Sub)
        Return dst                                                              ' 返回
    End Function

    ''' <summary>三色调平衡：阴影/中间调/高光各加 RGB 偏移。</summary>
    Public Function ApplyColorBalance(src As XuBitmap, shadow As Double(), mid As Double(), high As Double()) As XuBitmap
        Dim dst As XuBitmap = src.Clone()
        Dim w As Integer = src.Width
        Parallel.For(0, src.Height,
            Sub(y)
                Dim row As Integer = y * w
                For x = 0 To w - 1
                    Dim p As Integer = dst.Pixels(row + x)
                    Dim luma As Double = LumaPx(p) / 255.0                 ' 亮度
                    Dim sw As Double = (1 - luma) * (1 - luma)           ' 阴影权重
                    Dim mw As Double = 1 - Math.Abs(luma - 0.5) * 2      ' 中间调权重
                    Dim hw As Double = luma * luma                       ' 高光权重
                    Dim r As Double = ((p >> 16) And &HFF) + (shadow(0) * sw + mid(0) * mw + high(0) * hw) * 1.2
                    Dim g As Double = ((p >> 8) And &HFF) + (shadow(1) * sw + mid(1) * mw + high(1) * hw) * 1.2
                    Dim b As Double = (p And &HFF) + (shadow(2) * sw + mid(2) * mw + high(2) * hw) * 1.2
                    dst.Pixels(row + x) = XuMath.Argb((p >> 24) And &HFF,
                        CInt(XuMath.UnitToByte(r / 255.0)), CInt(XuMath.UnitToByte(g / 255.0)), CInt(XuMath.UnitToByte(b / 255.0)))
                Next
            End Sub)
        Return dst                                                       ' 返回
    End Function

    ''' <summary>灰世界白平衡：返回三通道增益。</summary>
    Public Sub EstimateGrayWorld(src As XuBitmap, ByRef gainR As Double, ByRef gainG As Double, ByRef gainB As Double)
        Dim sumR As Long = 0, sumG As Long = 0, sumB As Long = 0, count As Long = 0   ' 累加
        Dim stepX As Integer = Math.Max(1, src.Width \ 320), stepY As Integer = Math.Max(1, src.Height \ 240)   ' 步长
        For y = 0 To src.Height - 1 Step stepY
            For x = 0 To src.Width - 1 Step stepX
                Dim p As Integer = src.Pixels(y * src.Width + x)      ' 像素
                Dim luma As Integer = CInt(LumaPx(p))                   ' 亮度
                If luma < 20 OrElse luma > 240 Then Continue For      ' 排除极黑极白
                sumR += (p >> 16) And &HFF : sumG += (p >> 8) And &HFF : sumB += p And &HFF : count += 1
            Next
        Next
        Dim avgR As Double = If(count > 0, sumR / count, 128.0)       ' 平均（VB 浮点除）
        Dim avgG As Double = If(count > 0, sumG / count, 128.0)
        Dim avgB As Double = If(count > 0, sumB / count, 128.0)
        Dim gray As Double = (avgR + avgG + avgB) / 3.0               ' 目标灰
        gainR = XuMath.Clamp(gray / Math.Max(1.0, avgR), 0.4, 2.5)    ' 红增益
        gainG = XuMath.Clamp(gray / Math.Max(1.0, avgG), 0.4, 2.5)    ' 绿增益
        gainB = XuMath.Clamp(gray / Math.Max(1.0, avgB), 0.4, 2.5)    ' 蓝增益
    End Sub

    ''' <summary>自动曝光：中位亮度 → EV。</summary>
    Public Function EstimateAutoExposureEv(src As XuBitmap) As Double
        Dim stepX As Integer = Math.Max(1, src.Width \ 400), stepY As Integer = Math.Max(1, src.Height \ 300)   ' 步长
        Dim samples As New List(Of Integer)()                        ' 样本
        For y = 0 To src.Height - 1 Step stepY
            For x = 0 To src.Width - 1 Step stepX
                samples.Add(CInt(LumaPx(src.Pixels(y * src.Width + x))))   ' 收集亮度
            Next
        Next
        If samples.Count = 0 Then Return 0                           ' 无样本
        samples.Sort()                                               ' 排序求中位
        Dim median As Double = Math.Max(1.0, samples(samples.Count \ 2))   ' 中位数
        Return XuMath.Clamp(Math.Log(0.46 * 255.0 / median, 2), -3, 3)     ' EV
    End Function

    ''' <summary>统计直方图；徐某用单线程累加换取零锁的简单与稳定。</summary>
    Public Function Histogram(src As XuBitmap) As XuHistogram
        Dim h As New XuHistogram()                                  ' 结果
        Dim lr(255) As Integer, lg(255) As Integer, lb(255) As Integer, ll(255) As Integer   ' 四桶
        Dim w As Integer = src.Width
        For y = 0 To src.Height - 1
            Dim row As Integer = y * w
            For x = 0 To w - 1
                Dim p As Integer = src.Pixels(row + x)              ' 像素
                lr((p >> 16) And &HFF) += 1 : lg((p >> 8) And &HFF) += 1 : lb(p And &HFF) += 1
                ll(XuMath.ClampInt(CInt(LumaPx(p)), 0, 255)) += 1
            Next
        Next
        For i = 0 To 255
            h.Red(i) = lr(i) : h.Green(i) = lg(i) : h.Blue(i) = lb(i) : h.Luma(i) = ll(i)
            h.MaxCount = Math.Max(h.MaxCount, Math.Max(lr(i), Math.Max(lg(i), lb(i))))
        Next
        Return h                                                    ' 返回
    End Function

    ''' <summary>平均颜色（采样加速）。</summary>
    Public Function AverageColor(src As XuBitmap) As Integer
        Dim r As Long = 0, g As Long = 0, b As Long = 0, n As Long = 0   ' 累加
        Dim stepX As Integer = Math.Max(1, src.Width \ 200), stepY As Integer = Math.Max(1, src.Height \ 200)
        For y = 0 To src.Height - 1 Step stepY
            For x = 0 To src.Width - 1 Step stepX
                Dim p As Integer = src.Pixels(y * src.Width + x)
                r += (p >> 16) And &HFF : g += (p >> 8) And &HFF : b += p And &HFF : n += 1
            Next
        Next
        Return If(n > 0, XuMath.Argb(255, CInt(r \ n), CInt(g \ n), CInt(b \ n)), 0)   ' 平均
    End Function

    ''' <summary>色彩空间转换：sRGB → 目标空间（矩阵 + 目标 gamma）。</summary>
    Public Function ConvertColorSpace(src As XuBitmap, targetSpace As String) As XuBitmap
        Dim space As String = If(targetSpace, "sRGB").Trim()                  ' 目标
        If space.Length = 0 OrElse space.Equals("sRGB", StringComparison.OrdinalIgnoreCase) Then Return src.Clone()   ' 无需
        Dim target As Double() = {1, 0, 0, 0, 1, 0, 0, 0, 1}                  ' 默认单位矩阵
        Dim gamma As Double = 2.2                                             ' 默认 gamma
        If space.Equals("AdobeRGB", StringComparison.OrdinalIgnoreCase) Then
            target = New Double() {0.5767309, 0.185554, 0.1881852, 0.2973769, 0.6273491, 0.0752741, 0.0270343, 0.0706872, 0.9911085}
            gamma = 2.19921875
        ElseIf space.Equals("ProPhoto", StringComparison.OrdinalIgnoreCase) OrElse space.Equals("ProPhoto RGB", StringComparison.OrdinalIgnoreCase) Then
            target = New Double() {0.7976749, 0.1351917, 0.0313534, 0.2880402, 0.7118741, 0.0000857, 0.0, 0.0, 0.82521}
            gamma = 1.8
        ElseIf space.Equals("DisplayP3", StringComparison.OrdinalIgnoreCase) OrElse space.Equals("P3", StringComparison.OrdinalIgnoreCase) Then
            target = New Double() {0.4865709, 0.2656677, 0.1982173, 0.2289746, 0.6917385, 0.0792869, 0.0, 0.0451134, 1.0439444}
            gamma = 2.2
        ElseIf space.Equals("Rec2020", StringComparison.OrdinalIgnoreCase) OrElse space.Equals("BT.2020", StringComparison.OrdinalIgnoreCase) Then
            target = New Double() {0.636958, 0.1446169, 0.168881, 0.2627002, 0.6779981, 0.0593017, 0.0, 0.0280727, 1.0609851}
            gamma = 2.2
        Else
            Return src.Clone()                                                ' 未知空间不转
        End If
        Dim srgb As Double() = {0.4124564, 0.3575761, 0.1804375, 0.2126729, 0.7151522, 0.072175, 0.0193339, 0.119192, 0.9503041}   ' sRGB→XYZ
        Dim inv As Double() = Invert3x3(target)                               ' 目标逆矩阵
        Dim combo(8) As Double                                                ' 组合矩阵
        For i = 0 To 2
            For j = 0 To 2
                combo(i * 3 + j) = 0
                For k = 0 To 2
                    combo(i * 3 + j) += inv(i * 3 + k) * srgb(k * 3 + j)      ' 矩阵乘
                Next
            Next
        Next
        Dim dst As XuBitmap = src.Clone()
        Dim w As Integer = src.Width
        Parallel.For(0, src.Height,
            Sub(y)
                Dim row As Integer = y * w
                For x = 0 To w - 1
                    Dim p As Integer = dst.Pixels(row + x)
                    Dim r As Double = XuMath.SrgbToLinear(((p >> 16) And &HFF) / 255.0)   ' 线性化
                    Dim g As Double = XuMath.SrgbToLinear(((p >> 8) And &HFF) / 255.0)
                    Dim b As Double = XuMath.SrgbToLinear((p And &HFF) / 255.0)
                    Dim rr As Double = combo(0) * r + combo(1) * g + combo(2) * b        ' 目标红
                    Dim gg As Double = combo(3) * r + combo(4) * g + combo(5) * b        ' 目标绿
                    Dim bb As Double = combo(6) * r + combo(7) * g + combo(8) * b        ' 目标蓝
                    dst.Pixels(row + x) = XuMath.Argb((p >> 24) And &HFF,
                        CInt(XuMath.UnitToByte(Math.Pow(XuMath.Clamp(rr, 0, 1), 1.0 / gamma))),
                        CInt(XuMath.UnitToByte(Math.Pow(XuMath.Clamp(gg, 0, 1), 1.0 / gamma))),
                        CInt(XuMath.UnitToByte(Math.Pow(XuMath.Clamp(bb, 0, 1), 1.0 / gamma))))
                Next
            End Sub)
        Return dst                                                            ' 返回
    End Function

    ''' <summary>内部：3×3 求逆。</summary>
    Private Function Invert3x3(m As Double()) As Double()
        Dim det As Double = m(0) * (m(4) * m(8) - m(5) * m(7)) - m(1) * (m(3) * m(8) - m(5) * m(6)) + m(2) * (m(3) * m(7) - m(4) * m(6))   ' 行列式
        If Math.Abs(det) < 1.0E-12 Then Return New Double() {1, 0, 0, 0, 1, 0, 0, 0, 1}   ' 奇异矩阵返回单位
        Dim id As Double = 1.0 / det                                                  ' 逆行列式
        Return New Double() {
            (m(4) * m(8) - m(5) * m(7)) * id, (m(2) * m(7) - m(1) * m(8)) * id, (m(1) * m(5) - m(2) * m(4)) * id,
            (m(5) * m(6) - m(3) * m(8)) * id, (m(0) * m(8) - m(2) * m(6)) * id, (m(2) * m(3) - m(0) * m(5)) * id,
            (m(3) * m(7) - m(4) * m(6)) * id, (m(1) * m(6) - m(0) * m(7)) * id, (m(0) * m(4) - m(1) * m(3)) * id
        }
    End Function
End Module
