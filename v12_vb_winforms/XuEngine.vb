' =============================================================================
' XuEngine.vb —— 渲染引擎：参数表 → 最终图像（作者：徐某）
' 说明：预览与导出共用同一条流水线，保证“所见即所得”。顺序绝对不能乱：
'       几何 → 白平衡 → 曝光 → 胶片/空间 → 明暗/曲线 → 颜色 → 细节 → 特效
'       → 视觉工具 → 颗粒 → 水印 → 色彩空间 → 缩放。
'       徐某把这条顺序写进注释里，就是为了让后来者改动前先停三秒。
' =============================================================================
Imports System                                    ' Math、Array、StringComparison
Imports System.Collections.Generic               ' Queue(Of T)
Imports System.Drawing                           ' Graphics / Font / Rectangle / ColorMatrix
Imports System.Drawing.Drawing2D                 ' SmoothingMode
Imports System.Drawing.Imaging                   ' ImageAttributes / GraphicsUnit
Imports System.Drawing.Text                      ' TextRenderingHint
Imports System.IO                                 ' File / FileStream
Imports System.Text                               ' StringBuilder
Imports System.Threading.Tasks                    ' Parallel.For

''' <summary>渲染结果：图像 + 耗时 + 源尺寸 + 错误说明。</summary>
Public Class XuRenderResult
    ''' <summary>渲染后的图像。</summary>
    Public Image As XuBitmap
    ''' <summary>耗时毫秒。</summary>
    Public ElapsedMs As Double
    ''' <summary>源图尺寸。</summary>
    Public SourceSize As Size
    ''' <summary>是否预览。</summary>
    Public Preview As Boolean
    ''' <summary>附加说明（错误信息）。</summary>
    Public Note As String = ""
End Class

''' <summary>徐某的渲染引擎。</summary>
Public Module XuEngine
    ''' <summary>几何变换：90° 旋转、翻转、任意角校正（自动裁透明角）、裁剪。</summary>
    Public Function ApplyGeometry(source As XuBitmap, p As XuParams) As XuBitmap
        Dim image As XuBitmap = source                                  ' 当前图像
        If p.QuarterTurns Mod 4 <> 0 Then image = image.RotateQuarter(p.QuarterTurns)   ' 90 度
        If p.FlipH OrElse p.FlipV Then image = image.Flip(p.FlipH, p.FlipV)             ' 翻转
        If Math.Abs(p.Straighten) > 1.0E-06 Then image = image.RotateFree(p.Straighten) ' 自由旋转并裁边
        If p.CropEnabled Then                                                           ' 裁剪
            Dim x As Double = XuMath.Clamp(p.CropX, 0, 0.999)          ' 左边
            Dim y As Double = XuMath.Clamp(p.CropY, 0, 0.999)          ' 上边
            Dim w As Double = XuMath.Clamp(p.CropW, 0.001, 1 - x)      ' 宽
            Dim h As Double = XuMath.Clamp(p.CropH, 0.001, 1 - y)      ' 高
            Dim sx As Integer = XuMath.ClampInt(CInt(Math.Round(x * image.Width)), 0, image.Width - 1)
            Dim sy As Integer = XuMath.ClampInt(CInt(Math.Round(y * image.Height)), 0, image.Height - 1)
            Dim sw As Integer = XuMath.ClampInt(CInt(Math.Round(w * image.Width)), 1, image.Width - sx)
            Dim sh As Integer = XuMath.ClampInt(CInt(Math.Round(h * image.Height)), 1, image.Height - sy)
            image = image.Crop(sx, sy, sw, sh)                         ' 裁剪
        End If
        Return image                                                    ' 返回
    End Function

    ''' <summary>明暗/胶片/颜色/细节（Layer 2）。</summary>
    Public Function ApplyAdjustments(source As XuBitmap, p As XuParams) As XuBitmap
        Dim image As XuBitmap = source                                  ' 当前图
        If p.WbEnabled Then                                            ' 白平衡
            image = XuImageOps.ApplyWhiteBalance(image, p.Temperature, p.Tint, p.WbShiftR, p.WbShiftG, p.WbShiftB)
        End If
        If Math.Abs(p.Exposure) > 1.0E-06 Then                         ' 曝光
            image = XuImageOps.ApplyExposure(image, p.Exposure)
        End If
        image = XuFilm.Apply(image, p)                                  ' 胶片
        If p.SceneLatitudeEnabled Then                                  ' 宽容度
            image = XuImageOps.SceneLatitude(image, p.SceneHighRoom, p.SceneShadowRoom, p.SceneRolloff)
        End If
        If p.LensBlur > 0 Then                                          ' 镜头柔化
            image = XuImageOps.GaussianBlur(image, Math.Max(0.4, p.LensBlur * 0.15))
        End If
        If p.ContrastMaskEnabled Then                                   ' 对比遮罩
            image = XuImageOps.ContrastMask(image, p.ContrastMaskHighlights, p.ContrastMaskShadows)
        End If
        If p.HalationEnabled Then                                       ' 光晕
            image = XuImageOps.Halation(image, p.HalationAmount, p.HalationScale, p.HalationProtect)
        End If
        If p.GlareEnabled Then                                          ' 眩光
            image = XuImageOps.Glare(image, p.GlareAmount, p.GlareThreshold)
        End If
        If p.DiffusionEnabled Then                                      ' 柔光镜
            image = XuImageOps.Diffusion(image, p.DiffusionType, p.DiffusionStrength)
        End If
        image = XuImageOps.ApplyBrightnessContrast(image, p.Brightness, p.Contrast)   ' 亮度对比
        image = XuImageOps.ApplyHighlightsShadows(image, p.Highlights, p.ShadowAdj)     ' 高光阴影
        ' 黑场/白场/伽马/曲线：合成三条 LUT，一次遍历完成。
        If Math.Abs(p.BlackPoint) > 1.0E-06 OrElse Math.Abs(p.WhitePoint - 1) > 1.0E-06 OrElse
           Math.Abs(p.Gamma - 1) > 1.0E-06 OrElse Math.Abs(p.Whites) > 1.0E-06 OrElse Math.Abs(p.Blacks) > 1.0E-06 OrElse
           p.Curve.Enabled Then
            Dim baseLut(255) As Integer                                ' 基础映射
            For i = 0 To 255
                Dim v As Double = i / 255.0                            ' 归一
                v = (v - p.BlackPoint) / Math.Max(0.0001, p.WhitePoint - p.BlackPoint)   ' 黑白场
                v = XuMath.Clamp(v, 0, 1)                              ' 钳制
                v += (p.Whites / 100.0) * 0.35 * v * v * v             ' 白色色阶
                v += (p.Blacks / 100.0) * 0.35 * (1 - v) * (1 - v) * (1 - v)   ' 黑色色阶
                v = XuMath.Clamp(v, 0, 1)                              ' 再钳制
                If Math.Abs(p.Gamma - 1) > 1.0E-06 Then v = Math.Pow(v, 1.0 / Math.Max(0.05, p.Gamma))   ' 伽马
                baseLut(i) = CInt(XuMath.UnitToByte(v))                ' 写表
            Next
            Dim redLut As Integer(), greenLut As Integer(), blueLut As Integer()   ' 三条通道表
            If p.Curve.Enabled Then                                    ' 曲线启用
                Dim master As Integer() = XuParams.BuildCurveLut(p.Curve.Rgb)   ' 主曲线
                Dim red As Integer() = XuParams.BuildCurveLut(p.Curve.Red)      ' 红曲线
                Dim green As Integer() = XuParams.BuildCurveLut(p.Curve.Green)  ' 绿曲线
                Dim blue As Integer() = XuParams.BuildCurveLut(p.Curve.Blue)    ' 蓝曲线
                ReDim redLut(255) : ReDim greenLut(255) : ReDim blueLut(255)    ' 组合结果
                For i = 0 To 255
                    ' 必须先写临时数组，原地上覆盖会导致曲线被反复套用（原作踩过的坑）。
                    redLut(i) = red(master(baseLut(i)))
                    greenLut(i) = green(master(baseLut(i)))
                    blueLut(i) = blue(master(baseLut(i)))
                Next
            Else                                                       ' 不启用曲线
                redLut = CType(baseLut.Clone(), Integer()) : greenLut = CType(baseLut.Clone(), Integer()) : blueLut = CType(baseLut.Clone(), Integer())
            End If
            image = XuImageOps.ApplyChannelLuts(image, redLut, greenLut, blueLut)   ' 应用
        End If
        image = XuImageOps.ApplyColorAdjust(image, p.Saturation, p.Vibrance, p.HueShift)   ' 饱和/色相
        ' 八色区 HSL：只有真正调整过才跑，省时间。
        Dim anyHsl As Boolean = False
        For i = 0 To 7
            If Math.Abs(p.Hsl(i).Hue) > 1.0E-06 OrElse Math.Abs(p.Hsl(i).Saturation) > 1.0E-06 OrElse Math.Abs(p.Hsl(i).Luminance) > 1.0E-06 Then anyHsl = True
        Next
        If anyHsl Then
            Dim hue(7) As Double, sat(7) As Double, lum(7) As Double   ' 三个向量
            For i = 0 To 7
                hue(i) = p.Hsl(i).Hue : sat(i) = p.Hsl(i).Saturation : lum(i) = p.Hsl(i).Luminance
            Next
            image = XuImageOps.ApplyHslBands(image, hue, sat, lum)
        End If
        Dim balanceSum As Double = 0                                   ' 颜色平衡是否非零
        For Each v As Double In p.ColorBalanceShadow
            balanceSum += Math.Abs(v)
        Next
        For Each v As Double In p.ColorBalanceMid
            balanceSum += Math.Abs(v)
        Next
        For Each v As Double In p.ColorBalanceHigh
            balanceSum += Math.Abs(v)
        Next
        If balanceSum > 1.0E-06 Then
            image = XuImageOps.ApplyColorBalance(image, p.ColorBalanceShadow, p.ColorBalanceMid, p.ColorBalanceHigh)
        End If
        If p.SplitToneEnabled Then                                     ' 分离色调
            image = XuImageOps.ApplySplitTone(image, p.SplitShadowHue, p.SplitShadowSat, p.SplitHighlightHue, p.SplitHighlightSat, p.SplitBalance)
        End If
        ' 细节层。
        If Math.Abs(p.Dehaze) > 1.0E-06 Then image = XuImageOps.Dehaze(image, p.Dehaze)   ' 去雾
        If Math.Abs(p.Clarity) > 1.0E-06 Then image = XuImageOps.Clarity(image, p.Clarity, Math.Max(3, Math.Min(image.Width, image.Height) \ 60))   ' 清晰度
        If Math.Abs(p.Texture) > 1.0E-06 Then image = XuImageOps.UnsharpMask(image, 1.2, p.Texture / 100.0, 0)   ' 纹理
        If p.SharpenAmount > 0 Then image = XuImageOps.UnsharpMask(image, p.SharpenRadius, p.SharpenAmount / 100.0 * 1.5, p.SharpenThreshold)   ' 锐化
        If p.DenoiseLuma > 0 OrElse p.DenoiseChroma > 0 Then image = XuImageOps.Denoise(image, p.DenoiseLuma, p.DenoiseChroma)   ' 降噪
        If p.VignetteEnabled Then image = XuImageOps.Vignette(image, p.VignetteAmount, p.VignetteMidpoint, p.VignetteFeather)   ' 暗角
        Return image                                                   ' 返回
    End Function

    ''' <summary>内置特效分发；每一种都对应 XuImageOps 里的一把“手术刀”。</summary>
    Public Function ApplyEffects(source As XuBitmap, p As XuParams) As XuBitmap
        If p.EffectType = XuEffectType.None Then Return source         ' 无特效
        Dim amount As Double = XuMath.Clamp(p.EffectAmount, 0, 100) / 100.0   ' 强度
        Select Case p.EffectType
            Case XuEffectType.Blur
                Return XuImageOps.GaussianBlur(source, Math.Max(0.5, p.EffectRadius * amount * 3.0))   ' 高斯
            Case XuEffectType.MotionBlur
                Return XuImageOps.MotionBlur(source, p.EffectAngle, CInt(Math.Max(2.0, p.EffectRadius * amount * 4.0)))   ' 动感
            Case XuEffectType.RadialBlur
                Return XuImageOps.RadialBlur(source, CInt(p.EffectAmount))   ' 径向
            Case XuEffectType.Pixelate
                Return XuImageOps.Pixelate(source, CInt(Math.Max(2.0, p.PixelSize)))   ' 像素
            Case XuEffectType.Posterize
                Return XuImageOps.Posterize(source, p.PosterizeLevels)   ' 色调分离
            Case XuEffectType.PseudoColor
                Return XuImageOps.PseudoColor(source)                   ' 伪彩
            Case XuEffectType.Sobel
                If p.SobelOverlay Then Return XuImageOps.SobelOverlay(source, p.ThresholdValue, 0.85)   ' 边缘叠加
                Return XuImageOps.Sobel(source)                          ' 边缘
            Case XuEffectType.Threshold
                Dim dummy As Integer = 128                              ' 自适应阈值输出占位
                If p.ThresholdAdaptive Then Return XuImageOps.ThresholdAdaptive(source, dummy)   ' 自适应
                Return XuImageOps.ThresholdFixed(source, p.ThresholdValue)   ' 固定
            Case XuEffectType.Emboss
                Return XuImageOps.Emboss(source)                        ' 浮雕
            Case XuEffectType.SoftGlow
                Return XuImageOps.SoftGlow(source, p.SoftGlowThreshold, p.EffectAmount, Math.Max(2.0, p.EffectRadius))   ' 柔光
            Case XuEffectType.Duotone
                Return XuImageOps.Duotone(source, p.DuotoneShadow, p.DuotoneHighlight)   ' 双色调
            Case XuEffectType.Sketch
                Return XuImageOps.Sketch(source)                        ' 素描
            Case XuEffectType.Invert
                Return XuImageOps.Invert(source)                        ' 反色
            Case Else
                Return source                                           ' 其它
        End Select
    End Function

    ''' <summary>视觉工具：灰度、均值、伽马、函数变换、人脸增强。</summary>
    Public Function ApplyCvTools(source As XuBitmap, p As XuParams, ByRef faceRect As Rectangle) As XuBitmap
        faceRect = Rectangle.Empty                                      ' 人脸区域
        Dim image As XuBitmap = source
        If Not p.CvEnabled Then Return image                            ' 未启用
        If p.CvUseGray Then image = XuImageOps.ToGrayscale(image, p.GrayWeightR, p.GrayWeightG, p.GrayWeightB)   ' 灰度
        If p.MeanRadius > 0 Then image = XuImageOps.MeanFilter(image, p.MeanRadius)   ' 均值
        If Math.Abs(p.CvGamma - 1) > 1.0E-06 Then image = XuImageOps.ApplyGamma(image, p.CvGamma)   ' 伽马
        Select Case p.CvToneFunction                                   ' 函数变换
            Case XuToneFunction.Log
                image = XuImageOps.ToneLog(image, Math.Max(0.01, p.CvToneParam / 100.0))
            Case XuToneFunction.Negative
                image = XuImageOps.Invert(image)
            Case XuToneFunction.ContrastStretch
                image = XuImageOps.ContrastStretch(image, p.CvToneParam)
            Case XuToneFunction.Posterize
                image = XuImageOps.Posterize(image, Math.Max(2, p.CvToneParam \ 10))
            Case XuToneFunction.PseudoColor
                image = XuImageOps.PseudoColor(image)
        End Select
        If p.FaceDetectEnabled OrElse p.FaceEnhance Then               ' 人脸
            Dim face As Rectangle = DetectLargestFace(image)           ' 检测
            faceRect = face
            If p.FaceEnhance AndAlso face.Width > 4 AndAlso face.Height > 4 Then   ' 增强
                Dim region As XuBitmap = image.Crop(face.X, face.Y, face.Width, face.Height)   ' 抠脸
                region = XuImageOps.Denoise(region, 28, 18)            ' 轻柔降噪
                region = XuImageOps.SoftGlow(region, 45, 18, Math.Max(2.0, face.Width / 30.0))   ' 柔光
                DoubleBlend(image, region, face.X, face.Y, 0.85)       ' 85% 混合
            End If
        End If
        Return image                                                   ' 返回
    End Function

    ''' <summary>内部：把处理过的人脸区域按比例混回原图。</summary>
    Private Sub DoubleBlend(dst As XuBitmap, patch As XuBitmap, ox As Integer, oy As Integer, opacity As Double)
        Dim w As Integer = dst.Width
        Parallel.For(0, patch.Height,
            Sub(y)
                Dim ty As Integer = oy + y
                If ty < 0 OrElse ty >= dst.Height Then Return     ' 越界退出本行
                For x = 0 To patch.Width - 1
                    Dim tx As Integer = ox + x
                    If tx < 0 OrElse tx >= dst.Width Then Continue For   ' 越界跳过
                    Dim pp As Integer = patch.Pixels(y * patch.Width + x), dp As Integer = dst.Pixels(ty * w + tx)
                    Dim r As Integer = CInt(((pp >> 16) And &HFF) * opacity + ((dp >> 16) And &HFF) * (1 - opacity))
                    Dim g As Integer = CInt(((pp >> 8) And &HFF) * opacity + ((dp >> 8) And &HFF) * (1 - opacity))
                    Dim b As Integer = CInt((pp And &HFF) * opacity + (dp And &HFF) * (1 - opacity))
                    dst.Pixels(ty * w + tx) = XuMath.Argb((dp >> 24) And &HFF, r, g, b)
                Next
            End Sub)
    End Sub

    ''' <summary>
    ''' 纯手写人脸定位：缩小图 → 肤色掩膜 → 连通域 → 按面积与长宽比打分。
    ''' 不追求识别率，只求在常见人像上稳定给出一个可信区域；徐某认为“稳定”比“炫技”重要。
    ''' </summary>
    Public Function DetectLargestFace(image As XuBitmap) As Rectangle
        Dim sw As Integer = Math.Min(160, image.Width), sh As Integer = Math.Min(160, image.Height)   ' 缩略尺寸
        Dim small As XuBitmap = image.Resample(sw, sh)                  ' 缩小
        Dim mask(sw * sh - 1) As Boolean                                ' 肤色掩膜
        For y = 0 To sh - 1
            For x = 0 To sw - 1
                Dim p As Integer = small.Pixels(y * sw + x)
                Dim r As Double = (p >> 16) And &HFF, g As Double = (p >> 8) And &HFF, b As Double = p And &HFF
                ' 经典 YCbCr 肤色范围，光照鲁棒性尚可。
                Dim cb As Double = 128 - 0.168736 * r - 0.331264 * g + 0.5 * b
                Dim cr As Double = 128 + 0.5 * r - 0.418688 * g - 0.081312 * b
                mask(y * sw + x) = cb >= 77 AndAlso cb <= 127 AndAlso cr >= 133 AndAlso cr <= 173 AndAlso r > 60 AndAlso g > 30   ' 肤色
            Next
        Next
        Dim visited(sw * sh - 1) As Boolean                            ' 访问标记
        Dim bestArea As Integer = 0                                     ' 最佳面积
        Dim bx As Integer = 0, by As Integer = 0, bw As Integer = 0, bh As Integer = 0   ' 最佳框
        Dim queue As New Queue(Of Integer)()                            ' BFS 队列
        For i = 0 To mask.Length - 1
            If Not mask(i) OrElse visited(i) Then Continue For          ' 跳过
            queue.Clear() : queue.Enqueue(i) : visited(i) = True        ' 起点
            Dim minX As Integer = sw, minY As Integer = sh, maxX As Integer = 0, maxY As Integer = 0, area As Integer = 0   ' 统计
            While queue.Count > 0
                Dim cur As Integer = queue.Dequeue()          ' 出队
                Dim cx As Integer = cur Mod sw                 ' 横坐标
                Dim cy As Integer = cur \ sw                   ' 纵坐标
                area += 1
                minX = Math.Min(minX, cx) : maxX = Math.Max(maxX, cx)   ' 更新横向
                minY = Math.Min(minY, cy) : maxY = Math.Max(maxY, cy)   ' 更新纵向
                For dy = -1 To 1                                       ' 8 邻域
                    For dx = -1 To 1
                        Dim nx As Integer = cx + dx, ny As Integer = cy + dy   ' 邻域坐标
                        If nx < 0 OrElse ny < 0 OrElse nx >= sw OrElse ny >= sh Then Continue For
                        Dim ni As Integer = ny * sw + nx
                        If mask(ni) AndAlso Not visited(ni) Then       ' 加入队列
                            visited(ni) = True
                            queue.Enqueue(ni)
                        End If
                    Next
                Next
            End While
            Dim ww As Integer = maxX - minX + 1, hh As Integer = maxY - minY + 1   ' 长宽
            Dim aspect As Double = ww / Math.Max(1, hh)                 ' 长宽比（浮点除）
            ' 人脸大致是 0.45~1.3 的长宽比，面积越大越可信。
            If area > bestArea AndAlso area > 40 AndAlso aspect > 0.45 AndAlso aspect < 1.3 AndAlso hh >= ww * 0.7 Then
                bestArea = area : bx = minX : by = minY : bw = ww : bh = hh
            End If
        Next
        If bestArea = 0 Then Return Rectangle.Empty                     ' 没找到
        ' 放大回原图坐标，并适度扩边。
        Dim scaleX As Integer = image.Width \ sw, scaleY As Integer = image.Height \ sh
        Dim fx As Integer = bx * scaleX, fy As Integer = by * scaleY, fw As Integer = bw * scaleX, fh As Integer = bh * scaleY
        fx = XuMath.ClampInt(fx - fw \ 10, 0, image.Width - 1)
        fy = XuMath.ClampInt(fy - fh \ 10, 0, image.Height - 1)
        fw = XuMath.ClampInt(fw + fw \ 5, 1, image.Width - fx)
        fh = XuMath.ClampInt(fh + fh \ 5, 1, image.Height - fy)
        Return New Rectangle(fx, fy, fw, fh)                            ' 返回
    End Function

    ''' <summary>水印：文字或图片，九宫格/平铺，旋转、边距、透明度。</summary>
    Public Function ApplyWatermark(source As XuBitmap, p As XuParams) As XuBitmap
        If Not p.WmEnabled Then Return source                           ' 未启用
        Dim hasText As Boolean = Not String.IsNullOrWhiteSpace(p.WmText)   ' 有文字
        Dim wmImage As XuBitmap = Nothing                               ' 图片水印
        If Not String.IsNullOrEmpty(p.WmImagePath) AndAlso File.Exists(p.WmImagePath) Then
            Try
                wmImage = XuBitmap.FromFile(p.WmImagePath)              ' 读取
            Catch
                wmImage = Nothing                                       ' 读取失败当没有
            End Try
        End If
        If Not hasText AndAlso wmImage Is Nothing Then Return source    ' 没内容
        Dim w As Integer = source.Width, h As Integer = source.Height   ' 尺寸
        Dim shortEdge As Integer = Math.Max(1, Math.Min(w, h))          ' 短边
        Dim margin As Integer = CInt(Fix(p.WmMargin / 100.0 * shortEdge))   ' 边距
        Dim opacity As Double = XuMath.Clamp(p.WmOpacity / 100.0, 0, 1)     ' 不透明度
        Dim bmp As Bitmap = source.ToBitmap()                           ' 转 GDI+
        Using g As Graphics = Graphics.FromImage(bmp)                   ' 画笔
            g.SmoothingMode = SmoothingMode.AntiAlias                   ' 抗锯齿
            g.TextRenderingHint = TextRenderingHint.AntiAliasGridFit    ' 文字抗锯齿
            If hasText Then                                             ' 文字水印
                Dim pixel As Single = CSng(Math.Max(6, shortEdge * p.WmSize / 100.0))   ' 字号
                Using font As New Font(p.WmFontFamily, pixel, FontStyle.Bold, GraphicsUnit.Pixel)   ' 字体
                    Dim alpha As Integer = XuMath.ClampInt(CInt(255 * opacity * (((p.WmColor >> 24) And &HFF) / 255.0)), 0, 255)   ' alpha
                    Dim color As Color = Color.FromArgb(alpha, (p.WmColor >> 16) And &HFF, (p.WmColor >> 8) And &HFF, p.WmColor And &HFF)   ' 颜色
                    Using brush As New SolidBrush(color)                ' 刷子
                        Dim ts As SizeF = g.MeasureString(p.WmText, font)   ' 文字尺寸
                        If p.WmTile Then                                ' 平铺
                            Dim stepX As Integer = CInt(Fix(ts.Width)) + shortEdge \ 18   ' 水平间距
                            Dim stepY As Integer = CInt(Fix(ts.Height * 3))               ' 垂直间距
                            Dim span As Integer = CInt(Math.Sqrt(CDbl(w) * w + CDbl(h) * h))   ' 对角线
                            Dim state As GraphicsState = g.Save()       ' 保存状态
                            g.TranslateTransform(w / 2.0F, h / 2.0F)    ' 移中心
                            g.RotateTransform(CSng(p.WmRotation))       ' 旋转
                            For ty = -span To span Step stepY           ' 逐行
                                For tx = -span To span Step stepX       ' 逐列
                                    g.DrawString(p.WmText, font, brush, CSng(tx), CSng(ty))   ' 绘制
                                Next
                            Next
                            g.Restore(state)                            ' 恢复
                        Else                                            ' 单点
                            Dim x As Integer = margin, y As Integer = margin   ' 初始左上
                            Dim pos As Integer = CInt(p.WmPosition)     ' 位置
                            If pos = 1 OrElse pos = 4 OrElse pos = 7 Then x = CInt(Fix((w - ts.Width) / 2))          ' 居中
                            If pos = 2 OrElse pos = 5 OrElse pos = 8 Then x = CInt(Fix(w - ts.Width - margin))       ' 靠右
                            If pos = 3 OrElse pos = 4 OrElse pos = 5 Then y = CInt(Fix((h - ts.Height) / 2))         ' 垂直居中
                            If pos = 6 OrElse pos = 7 OrElse pos = 8 Then y = CInt(Fix(h - ts.Height - margin))      ' 靠下
                            Dim state As GraphicsState = g.Save()       ' 保存
                            g.TranslateTransform(x + ts.Width / 2.0F, y + ts.Height / 2.0F)   ' 移到文字中心
                            g.RotateTransform(CSng(p.WmRotation))       ' 旋转
                            g.DrawString(p.WmText, font, brush, -ts.Width / 2.0F, -ts.Height / 2.0F)   ' 绘制
                            g.Restore(state)                            ' 恢复
                        End If
                    End Using
                End Using
            End If
            If wmImage IsNot Nothing Then                               ' 图片水印
                Dim targetW As Integer = Math.Max(8, CInt(Fix(w * p.WmImageScale / 100.0)))   ' 目标宽
                Dim targetH As Integer = Math.Max(1, CInt(Fix(CDbl(wmImage.Height) * targetW / wmImage.Width)))   ' 目标高
                Dim scaled As XuBitmap = wmImage.Resample(targetW, targetH)   ' 缩放
                Using wmBmp As Bitmap = scaled.ToBitmap()              ' 转 GDI+
                    Dim x As Integer = margin, y As Integer = margin   ' 位置
                    Dim pos As Integer = CInt(p.WmPosition)            ' 枚举
                    If pos = 1 OrElse pos = 4 OrElse pos = 7 Then x = (w - targetW) \ 2          ' 居中
                    If pos = 2 OrElse pos = 5 OrElse pos = 8 Then x = w - targetW - margin       ' 靠右
                    If pos = 3 OrElse pos = 4 OrElse pos = 5 Then y = (h - targetH) \ 2          ' 垂直居中
                    If pos = 6 OrElse pos = 7 OrElse pos = 8 Then y = h - targetH - margin       ' 靠下
                    ' 用颜色矩阵做透明度。
                    Dim cm As New ColorMatrix()                    ' 颜色矩阵
                    cm.Matrix33 = CSng(opacity)
                    Using attr As New ImageAttributes()            ' 属性
                        attr.SetColorMatrix(cm)
                        g.DrawImage(wmBmp, New Rectangle(x, y, targetW, targetH), 0, 0, targetW, targetH, GraphicsUnit.Pixel, attr)   ' 绘制
                    End Using
                End Using
            End If
        End Using
        Dim result As XuBitmap = XuBitmap.FromBitmap(bmp)               ' 转回数组
        bmp.Dispose()                                                   ' 释放 GDI+
        Return result                                                   ' 返回
    End Function

    ''' <summary>完整流水线（预览与导出共用）。</summary>
    Public Function RenderPipeline(source As XuBitmap, p As XuParams, preview As Boolean, ByRef faceRect As Rectangle) As XuBitmap
        faceRect = Rectangle.Empty                                      ' 初始化
        Dim image As XuBitmap = ApplyGeometry(source, p)                ' 1 几何
        image = ApplyAdjustments(image, p)                              ' 2 明暗/胶片/颜色/细节
        image = ApplyEffects(image, p)                                  ' 3 特效
        image = ApplyCvTools(image, p, faceRect)                        ' 4 视觉工具
        If p.GrainEnabled Then                                          ' 5 颗粒
            image = XuImageOps.FilmGrain(image, p.GrainAmount, p.GrainSize, p.GrainRoughness, p.GrainColor)
        End If
        image = ApplyWatermark(image, p)                                ' 6 水印
        If Not String.IsNullOrEmpty(p.ColorSpace) AndAlso Not p.ColorSpace.Equals("sRGB", StringComparison.OrdinalIgnoreCase) Then
            image = XuImageOps.ConvertColorSpace(image, p.ColorSpace)   ' 7 色彩空间
        End If
        If p.ResizeEnabled Then                                         ' 8 缩放
            Dim tw As Integer = p.ResizeWidth, th As Integer = p.ResizeHeight   ' 目标
            If p.ResizeKeepAspect Then
                If tw > 0 AndAlso th <= 0 Then
                    th = CInt(Fix(CDbl(image.Height) * tw / image.Width))          ' 按宽算高
                ElseIf th > 0 AndAlso tw <= 0 Then
                    tw = CInt(Fix(CDbl(image.Width) * th / image.Height))           ' 按高算宽
                ElseIf tw > 0 AndAlso th > 0 Then
                    th = CInt(Fix(CDbl(image.Height) * tw / image.Width))           ' 以宽为准
                End If
            End If
            If tw > 0 OrElse th > 0 Then
                If tw <= 0 Then tw = image.Width
                If th <= 0 Then th = image.Height
                image = image.Resample(tw, th)                          ' 缩放
            End If
        End If
        Return image                                                    ' 返回
    End Function

    ''' <summary>导出 33³ .cube LUT：只烘焙逐像素色彩变换，不烘焙空间效果。</summary>
    Public Function ExportCubeLut(p As XuParams, path As String, size As Integer, ByRef errMsg As String) As Boolean
        errMsg = Nothing
        Dim n As Integer = XuMath.ClampInt(size, 2, 64)                ' LUT 边长
        Dim grid As New XuBitmap(n * n, n)                             ' 网格图
        For ib = 0 To n - 1
            For gg = 0 To n - 1
                For ir = 0 To n - 1
                    Dim vr As Integer = CInt(Math.Round(255.0 * ir / (n - 1)))   ' 红
                    Dim vg As Integer = CInt(Math.Round(255.0 * gg / (n - 1)))   ' 绿
                    Dim vb As Integer = CInt(Math.Round(255.0 * ib / (n - 1)))   ' 蓝
                    grid.Pixels(gg * (n * n) + ib * n + ir) = XuMath.Argb(255, vr, vg, vb)   ' 写入
                Next
            Next
        Next
        Dim q As XuParams = p.Clone()                                  ' 只保留逐像素参数
        q.QuarterTurns = 0 : q.Straighten = 0 : q.FlipH = False : q.FlipV = False : q.CropEnabled = False
        q.ResizeEnabled = False : q.GrainEnabled = False : q.HalationEnabled = False : q.GlareEnabled = False
        q.DiffusionEnabled = False : q.ContrastMaskEnabled = False : q.SceneLatitudeEnabled = False
        q.VignetteEnabled = False : q.LensBlur = 0 : q.SharpenAmount = 0 : q.DenoiseLuma = 0 : q.DenoiseChroma = 0
        q.Clarity = 0 : q.Texture = 0 : q.Dehaze = 0 : q.WmEnabled = False : q.EffectType = XuEffectType.None
        q.CvEnabled = False : q.ColorSpace = "sRGB"
        Dim dummy As Rectangle = Rectangle.Empty                       ' 占位输出
        Dim rendered As XuBitmap = RenderPipeline(grid, q, False, dummy)   ' 跑管线
        Try
            Dim sb As New StringBuilder()                              ' 文本
            sb.AppendLine("TITLE ""XuVision Studio LUT""")            ' 标题
            sb.AppendLine("LUT_3D_SIZE " & n)                          ' 尺寸
            sb.AppendLine("DOMAIN_MIN 0.0 0.0 0.0")                    ' 输入范围
            sb.AppendLine("DOMAIN_MAX 1.0 1.0 1.0")                    ' 输入范围
            For ib = 0 To n - 1
                For gg = 0 To n - 1
                    For ir = 0 To n - 1
                        Dim pix As Integer = rendered.Pixels(gg * (n * n) + ib * n + ir)   ' 结果
                        ' 红变化最快，徐某按 .cube 规范逐行输出。
                        sb.AppendLine((((pix >> 16) And &HFF) / 255.0).ToString("F6") & " " &
                                      (((pix >> 8) And &HFF) / 255.0).ToString("F6") & " " &
                                      ((pix And &HFF) / 255.0).ToString("F6"))
                    Next
                Next
            Next
            File.WriteAllText(path, sb.ToString())                     ' 写文件
            Return True
        Catch ex As Exception
            errMsg = ex.Message                                        ' 记录错误
            Return False
        End Try
    End Function

    ''' <summary>内部：写一个 IFD 条目（tag, type, count, value）。</summary>
    Private Sub WriteIfdEntry(bw As BinaryWriter, tag As UShort, type As UShort, count As UInteger, value As UInteger)
        bw.Write(tag) : bw.Write(type) : bw.Write(count) : bw.Write(value)   ' 四个字段顺序固定
    End Sub

    ''' <summary>手写 16 位未压缩 RGB TIFF（小端），保证导出不依赖第三方库。</summary>
    Public Sub SaveTiff16(image As XuBitmap, path As String)
        Dim w As Integer = image.Width, h As Integer = image.Height     ' 尺寸
        Dim dataSize As Integer = w * h * 3 * 2                        ' 数据字节数
        Dim entries As Integer = 11                                    ' IFD 条目数
        Dim ifdOffset As Integer = 8                                   ' IFD 偏移
        Dim extraOffset As Integer = ifdOffset + 2 + entries * 12 + 4   ' 附加数据起点
        Dim bitsOffset As Integer = extraOffset                        ' BitsPerSample 数组位置（6 字节）
        Dim stripOffset As Integer = bitsOffset + 6                    ' 像素数据起点
        Using fs As New FileStream(path, FileMode.Create, FileAccess.Write)
            Using bw As New BinaryWriter(fs)
                bw.Write(CByte(73)) : bw.Write(CByte(73))              ' 小端标记 "II"
                bw.Write(CUShort(42))                                  ' TIFF 魔数
                bw.Write(CUInt(ifdOffset))                             ' IFD 偏移
                bw.Write(CUShort(entries))                             ' 条目数
                WriteIfdEntry(bw, 256, 4, 1, CUInt(w))                 ' 宽
                WriteIfdEntry(bw, 257, 4, 1, CUInt(h))                 ' 高
                WriteIfdEntry(bw, 258, 3, 3, CUInt(bitsOffset))        ' 每样本位数（3 个 SHORT）
                WriteIfdEntry(bw, 259, 3, 1, 1)                        ' 不压缩
                WriteIfdEntry(bw, 262, 3, 1, 2)                        ' RGB
                WriteIfdEntry(bw, 273, 4, 1, CUInt(stripOffset))       ' 数据偏移
                WriteIfdEntry(bw, 277, 3, 1, 3)                        ' 三样本
                WriteIfdEntry(bw, 278, 4, 1, CUInt(h))                 ' 每带行数
                WriteIfdEntry(bw, 279, 4, 1, CUInt(dataSize))          ' 数据字节数
                WriteIfdEntry(bw, 284, 3, 1, 1)                        ' 平面配置
                WriteIfdEntry(bw, 274, 3, 1, 1)                        ' 方向：正常
                bw.Write(CUInt(0))                                     ' 下一个 IFD
                bw.Write(CUShort(16)) : bw.Write(CUShort(16)) : bw.Write(CUShort(16))   ' BitsPerSample
                For y = 0 To h - 1                                     ' 逐行写像素
                    For x = 0 To w - 1
                        Dim p As Integer = image.Pixels(y * w + x)     ' 像素
                        ' 8 位扩展成 16 位：v*257 恰好把 0..255 映射到 0..65535。
                        bw.Write(CUShort(((p >> 16) And &HFF) * 257))   ' 红
                        bw.Write(CUShort(((p >> 8) And &HFF) * 257))    ' 绿
                        bw.Write(CUShort((p And &HFF) * 257))           ' 蓝
                    Next
                Next
            End Using
        End Using
    End Sub

    ''' <summary>按模板生成导出文件名。</summary>
    Public Function BuildExportFileName(pattern As String, sourcePath As String, p As XuParams, index As Integer) As String
        Dim name As String = Path.GetFileNameWithoutExtension(sourcePath)   ' 原文件名
        Dim film As XuFilmProfile = XuFilm.FindFilm(p.FilmStock)            ' 胶片
        Dim paper As XuPrintProfile = XuFilm.FindPrint(p.PrintStock)        ' 相纸
        Dim result As String = If(pattern, "%name%")                        ' 模板
        result = result.Replace("%name%", name)                             ' 原名
        result = result.Replace("%film%", If(film IsNot Nothing, film.Id, "none"))     ' 胶片
        result = result.Replace("%paper%", If(paper IsNot Nothing, paper.Id, "none"))  ' 相纸
        result = result.Replace("%date%", DateTime.Now.ToString("yyyyMMdd"))           ' 日期
        result = result.Replace("%time%", DateTime.Now.ToString("HHmmss"))             ' 时间
        result = result.Replace("%index%", index.ToString("D4"))                       ' 序号
        Return result                                                                  ' 返回
    End Function
End Module
