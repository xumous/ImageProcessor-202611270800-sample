' =============================================================================
' XuFilm.vb —— 胶片与相纸资料库 + 外观渲染（作者：徐某）
' 说明：每款胶片都有一组“可测量参数”：对比、饱和、暖调、肩部/趾部、颗粒倾向、
' 光晕倾向、暗部/高光染色、3×3 色彩矩阵。渲染时按这些参数做逐像素变换。
' 资料值与原作 xu_film.cpp 完全一致，徐某逐行核对过三遍，连小数位都没放过。
' =============================================================================
Imports System                                    ' Math
Imports System.Collections.Generic               ' List(Of T)
Imports System.Threading.Tasks                   ' Parallel.For

''' <summary>一款胶片的资料。</summary>
Public Class XuFilmProfile
    ''' <summary>内部 id。</summary>
    Public Id As String
    ''' <summary>中文名。</summary>
    Public NameZh As String
    ''' <summary>英文名。</summary>
    Public NameEn As String
    ''' <summary>分组 negative/positive/bw/none。</summary>
    Public Group As String
    ''' <summary>对比 0..1。</summary>
    Public Contrast As Double
    ''' <summary>饱和倍率（黑白为 0）。</summary>
    Public Saturation As Double
    ''' <summary>暖调 -1..1。</summary>
    Public Warmth As Double
    ''' <summary>暗部抬升。</summary>
    Public Lift As Double
    ''' <summary>高光肩部。</summary>
    Public Shoulder As Double
    ''' <summary>暗部趾部。</summary>
    Public Toe As Double
    ''' <summary>颗粒建议。</summary>
    Public GrainHint As Double
    ''' <summary>光晕建议。</summary>
    Public HalationHint As Double
    ''' <summary>是否黑白。</summary>
    Public Monochrome As Boolean
    ''' <summary>暗部染色 RGB。</summary>
    Public ShadowTint As Double() = New Double(2) {}
    ''' <summary>高光染色 RGB。</summary>
    Public HighlightTint As Double() = New Double(2) {}
    ''' <summary>色彩矩阵。</summary>
    Public Matrix As Double() = New Double() {1, 0, 0, 0, 1, 0, 0, 0, 1}
End Class

''' <summary>一款相纸的资料。</summary>
Public Class XuPrintProfile
    ''' <summary>内部 id。</summary>
    Public Id As String
    ''' <summary>中文名。</summary>
    Public NameZh As String
    ''' <summary>英文名。</summary>
    Public NameEn As String
    ''' <summary>分组 still/cine/bw/none。</summary>
    Public Group As String
    ''' <summary>对比。</summary>
    Public Contrast As Double
    ''' <summary>纸白亮度。</summary>
    Public PaperWhite As Double
    ''' <summary>最大黑密度。</summary>
    Public BlackDensity As Double
    ''' <summary>暖调。</summary>
    Public Warmth As Double
    ''' <summary>饱和倍率。</summary>
    Public Saturation As Double
    ''' <summary>相纸伽马。</summary>
    Public Gamma As Double
    ''' <summary>是否黑白。</summary>
    Public Monochrome As Boolean
End Class

''' <summary>胶片库与渲染器。</summary>
Public Module XuFilm
    ''' <summary>特性曲线 LUT 的分段数；1024 段足够平滑又不太慢。</summary>
    Private Const LUTN As Integer = 1024
    ''' <summary>线性光到 sRGB 编码表的分段数。</summary>
    Private Const ENCN As Integer = 4096

    ''' <summary>内部：造一款胶片，减少重复代码。徐某把长参数表当作档案卡片来填。</summary>
    Private Function Make(id As String, zh As String, en As String, group As String,
                          contrast As Double, saturation As Double, warmth As Double, liftAsDouble As Double,
                          shoulder As Double, toe As Double, grain As Double, halation As Double, mono As Boolean,
                          shadowTint As Double(), highlightTint As Double(), matrix As Double()) As XuFilmProfile
        Dim p As New XuFilmProfile()               ' 结果
        p.Id = id : p.NameZh = zh : p.NameEn = en : p.Group = group    ' 标识与名称
        p.Contrast = contrast : p.Saturation = saturation : p.Warmth = warmth : p.Lift = liftAsDouble   ' 基础外观
        p.Shoulder = shoulder : p.Toe = toe : p.GrainHint = grain : p.HalationHint = halation : p.Monochrome = mono
        p.ShadowTint = shadowTint : p.HighlightTint = highlightTint : p.Matrix = matrix
        Return p                                    ' 返回
    End Function

    ''' <summary>单位矩阵常量，供多款胶片复用。</summary>
    Private Function Identity() As Double()
        Return New Double() {1, 0, 0, 0, 1, 0, 0, 0, 1}
    End Function

    ''' <summary>全部胶片（含 none），顺序与 JSON/UI 一致。</summary>
    Public Function Films() As List(Of XuFilmProfile)
        Dim list As New List(Of XuFilmProfile)()    ' 结果
        ' 徐某按原作顺序逐条抄录，参数一个都没改。
        list.Add(Make("none", "无（数字直出）", "None (Digital)", "none", 0.35, 1.0, 0.0, 0.0, 0.1, 0.0, 0.0, 0.0, False, New Double() {0, 0, 0}, New Double() {0, 0, 0}, Identity()))
        list.Add(Make("kodak_portra_400", "柯达 Portra 400", "Kodak Portra 400", "negative", 0.42, 0.98, 0.22, 0.02, 0.45, 0.18, 18.0, 28.0, False, New Double() {0.012, 0.006, 0.02}, New Double() {0.02, 0.014, -0.004}, New Double() {1.04, 0.02, -0.01, -0.01, 1.01, 0.02, 0.0, 0.01, 0.97}))
        list.Add(Make("kodak_ektar_100", "柯达 Ektar 100", "Kodak Ektar 100", "negative", 0.58, 1.16, -0.04, 0.004, 0.3, 0.3, 10.0, 16.0, False, New Double() {-0.004, 0.0, 0.01}, New Double() {0.006, 0.01, -0.004}, New Double() {1.08, -0.02, 0.0, -0.02, 1.04, 0.0, 0.0, -0.02, 1.05}))
        list.Add(Make("kodak_gold_200", "柯达 Gold 200", "Kodak Gold 200", "negative", 0.5, 1.06, 0.3, 0.026, 0.42, 0.22, 26.0, 22.0, False, New Double() {0.018, 0.01, -0.006}, New Double() {0.03, 0.018, -0.012}, Identity()))
        list.Add(Make("kodak_ultramax_400", "柯达 UltraMax 400", "Kodak UltraMax 400", "negative", 0.47, 1.04, 0.18, 0.03, 0.4, 0.24, 30.0, 26.0, False, New Double() {0.012, 0.008, 0.0}, New Double() {0.022, 0.014, -0.008}, Identity()))
        list.Add(Make("fujifilm_superia_400", "富士 Superia 400", "Fujifilm Superia 400", "negative", 0.5, 1.08, -0.1, 0.018, 0.38, 0.26, 28.0, 20.0, False, New Double() {-0.01, 0.012, 0.016}, New Double() {0.004, 0.01, -0.01}, New Double() {0.99, 0.0, 0.0, 0.015, 1.03, -0.01, 0.0, 0.02, 1.0}))
        list.Add(Make("fujifilm_velvia_50", "富士 Velvia 50", "Fujifilm Velvia 50", "positive", 0.72, 1.3, -0.06, 0.0, 0.22, 0.42, 8.0, 10.0, False, New Double() {-0.006, 0.0, 0.012}, New Double() {0.01, 0.006, -0.006}, New Double() {1.1, -0.03, 0.0, -0.02, 1.1, -0.02, -0.02, -0.03, 1.1}))
        list.Add(Make("fujifilm_provia_100f", "富士 Provia 100F", "Fujifilm Provia 100F", "positive", 0.56, 1.1, -0.02, 0.006, 0.32, 0.28, 12.0, 12.0, False, New Double() {0, 0, 0}, New Double() {0, 0, 0}, Identity()))
        list.Add(Make("kodak_portra_800", "柯达 Portra 800", "Kodak Portra 800", "negative", 0.44, 0.98, 0.26, 0.035, 0.52, 0.18, 34.0, 34.0, False, New Double() {0.014, 0.008, 0.02}, New Double() {0.024, 0.016, -0.008}, Identity()))
        list.Add(Make("cinestill_800t", "Cinestill 800T", "Cinestill 800T", "negative", 0.48, 1.02, -0.24, 0.03, 0.46, 0.2, 32.0, 82.0, False, New Double() {-0.012, 0.0, 0.03}, New Double() {0.03, 0.01, -0.01}, New Double() {1.02, 0.0, 0.02, 0.0, 1.0, 0.04, 0.02, 0.0, 1.08}))
        list.Add(Make("kodak_trix_400", "柯达 Tri-X 400", "Kodak Tri-X 400", "bw", 0.68, 0.0, 0.0, 0.02, 0.35, 0.4, 38.0, 0.0, True, New Double() {0, 0, 0}, New Double() {0, 0, 0}, Identity()))
        list.Add(Make("ilford_hp5_400", "伊尔福 HP5 Plus 400", "Ilford HP5 Plus 400", "bw", 0.6, 0.0, 0.0, 0.03, 0.42, 0.34, 44.0, 0.0, True, New Double() {0, 0, 0}, New Double() {0, 0, 0}, Identity()))
        list.Add(Make("fujifilm_acros_100", "富士 Acros 100 II", "Fujifilm Acros 100 II", "bw", 0.55, 0.0, 0.0, 0.01, 0.3, 0.36, 12.0, 0.0, True, New Double() {0, 0, 0}, New Double() {0, 0, 0}, Identity()))
        list.Add(Make("kodak_kodachrome_64", "柯达 Kodachrome 64", "Kodak Kodachrome 64", "positive", 0.66, 1.14, 0.12, 0.008, 0.3, 0.38, 14.0, 14.0, False, New Double() {0.01, 0.0, -0.008}, New Double() {0.02, 0.012, -0.014}, Identity()))
        list.Add(Make("agfa_vista_200", "爱克发 Vista 200", "Agfa Vista 200", "negative", 0.52, 1.1, 0.16, 0.024, 0.4, 0.28, 30.0, 24.0, False, New Double() {0.016, 0.004, -0.004}, New Double() {0.024, 0.01, -0.012}, Identity()))
        list.Add(Make("lomography_color_800", "乐魔 Color 800", "Lomography Color 800", "negative", 0.58, 1.22, 0.1, 0.04, 0.48, 0.3, 40.0, 30.0, False, New Double() {0.02, -0.004, 0.018}, New Double() {0.02, 0.016, -0.006}, New Double() {1.1, 0.0, -0.02, 0.0, 1.06, -0.04, -0.02, 0.0, 1.12}))
        Return list                                 ' 返回
    End Function

    ''' <summary>内部：造一款相纸。</summary>
    Private Function MakePrint(id As String, zh As String, en As String, group As String,
                               c As Double, white As Double, black As Double, warm As Double,
                               sat As Double, gamma As Double, mono As Boolean) As XuPrintProfile
        Dim p As New XuPrintProfile()               ' 结果
        p.Id = id : p.NameZh = zh : p.NameEn = en : p.Group = group
        p.Contrast = c : p.PaperWhite = white : p.BlackDensity = black
        p.Warmth = warm : p.Saturation = sat : p.Gamma = gamma : p.Monochrome = mono
        Return p                                    ' 返回
    End Function

    ''' <summary>全部相纸（含 none）。</summary>
    Public Function Prints() As List(Of XuPrintProfile)
        Dim list As New List(Of XuPrintProfile)()    ' 结果
        list.Add(MakePrint("none", "无（直接扫描）", "None (Direct Scan)", "none", 0.4, 1.0, 0.0, 0.0, 1.0, 1.0, False))
        list.Add(MakePrint("kodak_portra_endura", "柯达 Portra Endura", "Kodak Portra Endura", "still", 0.45, 0.975, 0.035, 0.1, 1.02, 1.0, False))
        list.Add(MakePrint("kodak_supra_endura", "柯达 Supra Endura", "Kodak Supra Endura", "still", 0.5, 0.965, 0.045, 0.04, 1.06, 1.02, False))
        list.Add(MakePrint("fujifilm_crystal_archive", "富士 Crystal Archive", "Fujifilm Crystal Archive", "still", 0.48, 0.985, 0.03, -0.06, 1.04, 1.0, False))
        list.Add(MakePrint("kodak_ektacolor_edge", "柯达 Ektacolor Edge", "Kodak Ektacolor Edge", "cine", 0.55, 0.955, 0.055, 0.02, 1.08, 1.05, False))
        list.Add(MakePrint("cinestill_c41", "Cinestill C-41", "Cinestill C-41", "cine", 0.52, 0.95, 0.06, -0.02, 1.05, 1.03, False))
        list.Add(MakePrint("ilford_multigrade_rc", "伊尔福 Multigrade RC", "Ilford Multigrade RC", "bw", 0.62, 0.97, 0.04, 0.0, 0.0, 1.0, True))
        list.Add(MakePrint("kodak_polycontrast", "柯达 Polycontrast", "Kodak Polycontrast", "bw", 0.58, 0.965, 0.045, 0.0, 0.0, 1.0, True))
        Return list                                  ' 返回
    End Function

    ''' <summary>按 id 找胶片，找不到返回 Nothing。</summary>
    Public Function FindFilm(id As String) As XuFilmProfile
        For Each p As XuFilmProfile In Films()       ' 遍历
            If p.Id = id Then Return p               ' 命中
        Next
        Return Nothing                               ' 未找到
    End Function

    ''' <summary>按 id 找相纸。</summary>
    Public Function FindPrint(id As String) As XuPrintProfile
        For Each p As XuPrintProfile In Prints()     ' 遍历
            If p.Id = id Then Return p               ' 命中
        Next
        Return Nothing                               ' 未找到
    End Function

    ''' <summary>自动测光：数字测光按胶片宽容度打折。</summary>
    Public Function AutoExposureEv(source As XuBitmap, film As XuFilmProfile) As Double
        Dim ev As Double = XuImageOps.EstimateAutoExposureEv(source)   ' 数字测光
        If film Is Nothing Then Return ev * 0.8      ' 没胶片时保守
        If film.Group = "positive" Then Return ev * 0.7   ' 反转片更保守
        If film.Group = "bw" Then Return ev * 0.9    ' 黑白适中
        Return ev                                    ' 负片正常
    End Function

    ''' <summary>性能曲线取样：把 0..1 的线性光映射到胶片特性曲线。</summary>
    Private Function ToneSample(toneLut As Double(), v As Double) As Double
        Dim idx As Double = XuMath.Clamp(v, 0, 1) * LUTN   ' 换算到 LUT 下标
        Dim i0 As Integer = CInt(idx)                      ' 左邻
        Dim i1 As Integer = Math.Min(LUTN, i0 + 1)         ' 右邻
        Return XuMath.Lerp(toneLut(i0), toneLut(i1), idx - i0)   ' 线性插值
    End Function

    ''' <summary>扩展动态范围的 Reinhard 压缩。</summary>
    Private Function EdrCurve(v As Double) As Double
        Const k As Double = 0.12                          ' 压缩强度
        Return v * (1 + k) / (1 + k * v)                  ' Reinhard 公式
    End Function

    ''' <summary>
    ''' 胶片渲染主函数：线性光曝光 → 矩阵 → 1025 点特性曲线 → 黑白/饱和 → 染色/暖调 → EDR → sRGB。
    ''' 徐某把这条链称作“数字暗房的冲洗槽”，顺序一步都不能乱。
    ''' </summary>
    Public Function Apply(source As XuBitmap, p As XuParams) As XuBitmap
        Dim film As XuFilmProfile = FindFilm(p.FilmStock)       ' 胶片
        Dim paper As XuPrintProfile = FindPrint(p.PrintStock)   ' 相纸
        If (film Is Nothing AndAlso paper Is Nothing) OrElse p.FilmStrength <= 0 Then Return source.Clone()   ' 无胶片
        ' 全部中性且无曝光时直接返回，省一次全图遍历。
        If film IsNot Nothing AndAlso film.Id = "none" AndAlso paper IsNot Nothing AndAlso paper.Id = "none" AndAlso
           Math.Abs(p.FilmExposure) < 1.0E-06 AndAlso Math.Abs(p.PrintExposure) < 1.0E-06 Then
            Return source.Clone()
        End If
        Dim autoEv As Double = If(p.AutoExposure, AutoExposureEv(source, film), 0.0)   ' 自动测光
        Dim exposureGain As Double = Math.Pow(2.0, p.FilmExposure + p.PrintExposure + autoEv)   ' 总曝光
        Dim strength As Double = XuMath.Clamp(p.FilmStrength, 0, 1)   ' 混合强度
        Dim preflashLift As Double = XuMath.Clamp(p.Preflash / 100.0, 0, 1) * 0.1   ' 预闪底灰
        Dim yShift As Double = XuMath.Clamp(p.PrintY / 100.0, -1, 1)   ' 黄滤镜
        Dim mShift As Double = XuMath.Clamp(p.PrintM / 100.0, -1, 1)   ' 洋红滤镜
        Dim filterGainB As Double = XuMath.Clamp(1.0 - yShift * 0.18, 0.45, 1.8)   ' 蓝增益
        Dim filterGainG As Double = XuMath.Clamp(1.0 - mShift * 0.18, 0.45, 1.8)   ' 绿增益
        Dim edr As Boolean = p.EdrEnabled               ' 扩展动态范围
        ' 预计算 sRGB 解码表，省得每个像素都做一次幂函数。
        Dim decode(255) As Double
        For i = 0 To 255
            decode(i) = XuMath.SrgbToLinear(i / 255.0)
        Next
        ' 组合胶片 + 相纸的特性曲线，1025 个采样点。
        Dim toneLut(LUTN) As Double
        Dim contrast As Double = If(film IsNot Nothing, film.Contrast, 0.4)          ' 胶片对比
        Dim toe As Double = If(film IsNot Nothing, film.Toe, 0.15)                  ' 趾部
        Dim shoulder As Double = If(film IsNot Nothing, film.Shoulder, 0.3)         ' 肩部
        Dim lift As Double = If(film IsNot Nothing, film.Lift, 0.0)                 ' 抬升
        Dim paperContrast As Double = If(paper IsNot Nothing, paper.Contrast, 0.4)  ' 相纸对比
        Dim paperWhite As Double = If(paper IsNot Nothing, paper.PaperWhite, 1.0)   ' 纸白
        Dim blackDensity As Double = If(paper IsNot Nothing, paper.BlackDensity, 0.0)   ' 黑密度
        Dim paperGamma As Double = If(paper IsNot Nothing, paper.Gamma, 1.0)        ' 相纸伽马
        For i = 0 To LUTN
            Dim x As Double = i / LUTN                       ' 输入
            Dim s As Double = XuMath.SmoothStep(0, 1, x)     ' 基础 S 曲线
            Dim y As Double = XuMath.Lerp(x, s, contrast * 0.75)   ' 按对比混合
            y = y * (1.0 - toe * 0.25 * (1.0 - y) * (1.0 - y))     ' 压深阴影
            y = 1.0 - (1.0 - y) * (1.0 - shoulder * 0.25 * y * y)  ' 压高光
            y = y * (1.0 - lift) + lift * (1.0 - Math.Exp(-x * 6.0))   ' 抬暗部
            Dim printV As Double = blackDensity + y * (paperWhite - blackDensity)   ' 相纸映射
            printV = XuMath.Clamp(printV, 0, 1)              ' 钳制
            printV = Math.Pow(printV, 1.0 / Math.Max(0.2, paperGamma))   ' 相纸伽马
            printV = XuMath.Lerp(printV, XuMath.SmoothStep(0, 1, printV), paperContrast * 0.5)   ' 相纸对比
            toneLut(i) = XuMath.Clamp(printV, 0, 1)          ' 写入
        Next
        ' 预计算线性 → sRGB 编码表。
        Dim encode(ENCN) As Integer
        For i = 0 To ENCN
            encode(i) = CInt(XuMath.UnitToByte(XuMath.LinearToSrgb(i / ENCN)))
        Next
        Dim m As Double() = If(film IsNot Nothing, film.Matrix, Identity())         ' 矩阵
        Dim saturation As Double = If(film IsNot Nothing, film.Saturation, 1.0)    ' 胶片饱和
        Dim warmth As Double = If(film IsNot Nothing, film.Warmth, 0.0) + If(paper IsNot Nothing, paper.Warmth, 0.0)   ' 暖调
        Dim paperSat As Double = If(paper IsNot Nothing, paper.Saturation, 1.0)    ' 相纸饱和
        Dim totalSat As Double = saturation * paperSat                              ' 总饱和
        Dim mono As Boolean = (film IsNot Nothing AndAlso film.Monochrome) OrElse (paper IsNot Nothing AndAlso paper.Monochrome)   ' 黑白
        Dim dst As XuBitmap = source.Clone()                                        ' 结果
        Dim w As Integer = source.Width                                             ' 宽
        Parallel.For(0, source.Height,
            Sub(yy)
                Dim row As Integer = yy * w                     ' 行起点
                For x = 0 To w - 1
                    Dim pix As Integer = dst.Pixels(row + x)    ' 原像素
                    Dim origR As Double = ((pix >> 16) And &HFF) / 255.0   ' 原红
                    Dim origG As Double = ((pix >> 8) And &HFF) / 255.0    ' 原绿
                    Dim origB As Double = (pix And &HFF) / 255.0           ' 原蓝
                    ' 线性化 + 曝光 + 预闪。
                    Dim r As Double = decode((pix >> 16) And &HFF) * exposureGain + preflashLift
                    Dim g As Double = decode((pix >> 8) And &HFF) * exposureGain + preflashLift
                    Dim b As Double = decode(pix And &HFF) * exposureGain + preflashLift
                    b *= filterGainB                             ' 黄滤镜
                    g *= filterGainG                             ' 洋红滤镜
                    ' 色彩矩阵。
                    Dim mr As Double = m(0) * r + m(1) * g + m(2) * b
                    Dim mg As Double = m(3) * r + m(4) * g + m(5) * b
                    Dim mb As Double = m(6) * r + m(7) * g + m(8) * b
                    r = mr : g = mg : b = mb
                    ' 逐通道套特性曲线。
                    r = ToneSample(toneLut, r) : g = ToneSample(toneLut, g) : b = ToneSample(toneLut, b)
                    If mono Then                                  ' 黑白
                        Dim lumaM As Double = 0.28 * r + 0.62 * g + 0.1 * b   ' 黑白权重
                        r = lumaM : g = lumaM : b = lumaM
                    Else                                          ' 彩色饱和
                        Dim luma As Double = XuMath.Luma709f(r, g, b)   ' 亮度
                        r = XuMath.Lerp(luma, r, totalSat)              ' 饱和
                        g = XuMath.Lerp(luma, g, totalSat)
                        b = XuMath.Lerp(luma, b, totalSat)
                    End If
                    ' 暗部/高光染色 + 暖调。
                    Dim luma2 As Double = XuMath.Luma709f(r, g, b)      ' 染色前亮度
                    Dim shadowWeight As Double = (1 - luma2) * (1 - luma2)   ' 暗部权重
                    Dim highWeight As Double = luma2 * luma2                ' 高光权重
                    Dim tR As Double = 0, tG As Double = 0, tB As Double = 0   ' 染色量
                    If film IsNot Nothing Then
                        tR += film.ShadowTint(0) * shadowWeight + film.HighlightTint(0) * highWeight
                        tG += film.ShadowTint(1) * shadowWeight + film.HighlightTint(1) * highWeight
                        tB += film.ShadowTint(2) * shadowWeight + film.HighlightTint(2) * highWeight
                    End If
                    tR += warmth * 0.02 * (0.4 + highWeight)     ' 暖红
                    tB -= warmth * 0.02 * (0.4 + highWeight)     ' 暖减蓝
                    r = XuMath.Clamp(r + tR, 0, 1)               ' 钳制红
                    g = XuMath.Clamp(g + tG, 0, 1)               ' 钳制绿
                    b = XuMath.Clamp(b + tB, 0, 1)               ' 钳制蓝
                    If edr Then                                  ' 扩展动态范围
                        r = EdrCurve(r) : g = EdrCurve(g) : b = EdrCurve(b)
                    End If
                    ' 编码回 sRGB。
                    Dim er As Integer = encode(XuMath.ClampInt(CInt(r * ENCN + 0.5), 0, ENCN))
                    Dim eg As Integer = encode(XuMath.ClampInt(CInt(g * ENCN + 0.5), 0, ENCN))
                    Dim eb As Integer = encode(XuMath.ClampInt(CInt(b * ENCN + 0.5), 0, ENCN))
                    ' 按强度与原图混合，保留原 alpha。
                    Dim fr As Integer = XuMath.ClampInt(CInt(origR * 255 * (1 - strength) + er * strength + 0.5), 0, 255)
                    Dim fg As Integer = XuMath.ClampInt(CInt(origG * 255 * (1 - strength) + eg * strength + 0.5), 0, 255)
                    Dim fb As Integer = XuMath.ClampInt(CInt(origB * 255 * (1 - strength) + eb * strength + 0.5), 0, 255)
                    dst.Pixels(row + x) = XuMath.Argb((pix >> 24) And &HFF, fr, fg, fb)
                Next
            End Sub)
        Return dst                                          ' 返回
    End Function
End Module
