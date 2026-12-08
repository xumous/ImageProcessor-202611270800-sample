' =============================================================================
' XuParams.vb —— 全部可调参数的统一数据模型（作者：徐某）
' 设计要点：界面只改参数，引擎只读参数；撤销、预设、批量、保存全都只需这一份表。
' 徐某把字段按界面页签顺序排列，方便一边看 UI 一边核对，少漏项。
' 曲线数学与 JSON 序列化也放在这里，因为它们都服务于“参数表”这一件事。
' =============================================================================
Imports System                                    ' Math、Array
Imports System.Collections.Generic               ' List(Of T)、List
Imports System.Text.Json                        ' JsonSerializerOptions
Imports System.Text.Json.Nodes                  ' JsonObject / JsonArray / JsonNode

''' <summary>曲线上的一个控制点：X 输入、Y 输出，都是 0..1。</summary>
Public Class XuCurvePoint
    ''' <summary>输入值（横坐标）。</summary>
    Public X As Double
    ''' <summary>输出值（纵坐标）。</summary>
    Public Y As Double
    ''' <summary>无参构造，JSON 反序列化需要。</summary>
    Public Sub New()
    End Sub
    ''' <summary>带参构造，代码里建点更方便。</summary>
    Public Sub New(x As Double, y As Double)
        Me.X = x : Me.Y = y                        ' 直接赋值（VB 的冒号是语句分隔符）
    End Sub
End Class

''' <summary>一组曲线：RGB 主曲线 + 红/绿/蓝三条通道曲线。</summary>
Public Class XuCurveSet
    ''' <summary>是否启用曲线。关闭时三条通道曲线也不生效。</summary>
    Public Enabled As Boolean = False
    ''' <summary>主 RGB 曲线。</summary>
    Public Rgb As List(Of XuCurvePoint) = XuCurveSet.Linear()
    ''' <summary>红通道曲线。</summary>
    Public Red As List(Of XuCurvePoint) = XuCurveSet.Linear()
    ''' <summary>绿通道曲线。</summary>
    Public Green As List(Of XuCurvePoint) = XuCurveSet.Linear()
    ''' <summary>蓝通道曲线。</summary>
    Public Blue As List(Of XuCurvePoint) = XuCurveSet.Linear()

    ''' <summary>生成一条从 (0,0) 到 (1,1) 的线性曲线。</summary>
    Public Shared Function Linear() As List(Of XuCurvePoint)
        ' 只需要两个端点，徐某不让默认曲线多一个点。
        Return New List(Of XuCurvePoint) From {New XuCurvePoint(0, 0), New XuCurvePoint(1, 1)}
    End Function

    ''' <summary>恢复四条曲线为线性（不动 Enabled）。</summary>
    Public Sub Reset()
        Rgb = Linear()                            ' 主曲线
        Red = Linear()                            ' 红
        Green = Linear()                          ' 绿
        Blue = Linear()                           ' 蓝
    End Sub

    ''' <summary>深拷贝，撤销栈需要互不影响。</summary>
    Public Function Clone() As XuCurveSet
        Dim c As New XuCurveSet()                 ' 新对象
        c.Enabled = Enabled                       ' 复制开关
        c.Rgb = CloneList(Rgb)                    ' 复制点
        c.Red = CloneList(Red)                    ' 复制点
        c.Green = CloneList(Green)                ' 复制点
        c.Blue = CloneList(Blue)                  ' 复制点
        Return c                                  ' 返回
    End Function

    ''' <summary>内部小工具：复制点列表，避免浅拷贝后互相篡改。</summary>
    Private Shared Function CloneList(list As List(Of XuCurvePoint)) As List(Of XuCurvePoint)
        Dim r As New List(Of XuCurvePoint)()      ' 结果
        If list IsNot Nothing Then                ' 防空
            For Each p As XuCurvePoint In list
                r.Add(New XuCurvePoint(p.X, p.Y)) ' 深拷贝每个点
            Next
        End If
        Return r                                  ' 返回
    End Function
End Class

''' <summary>单个色相区的 HSL 调整量（-100..100）。</summary>
Public Class XuHslBand
    ''' <summary>色相偏移。</summary>
    Public Hue As Double = 0.0
    ''' <summary>饱和度调整。</summary>
    Public Saturation As Double = 0.0
    ''' <summary>明度调整。</summary>
    Public Luminance As Double = 0.0
End Class

''' <summary>特效枚举，顺序必须与 UI 下拉框、JSON 一致；徐某一个都不敢挪。</summary>
Public Enum XuEffectType
    None = 0                ' 无
    Blur                    ' 高斯模糊
    MotionBlur              ' 动感模糊
    RadialBlur              ' 径向模糊
    Pixelate                ' 像素化
    Posterize               ' 色调分离
    PseudoColor             ' 伪彩色
    Sobel                   ' 边缘
    Threshold               ' 二值化
    Emboss                  ' 浮雕
    SoftGlow                ' 柔光
    Duotone                 ' 双色调
    Sketch                  ' 素描
    Invert                  ' 反色
End Enum

''' <summary>视觉工具的函数变换类型。</summary>
Public Enum XuToneFunction
    Log = 0                 ' 对数
    Negative                ' 反色
    ContrastStretch         ' 分段线性拉伸
    Posterize               ' 色调分离
    PseudoColor             ' 伪彩色
End Enum

''' <summary>水印九宫格位置 + 平铺。</summary>
Public Enum XuWatermarkPosition
    TopLeft = 0             ' 左上
    TopCenter               ' 上中
    TopRight                ' 右上
    MiddleLeft              ' 左中
    Center                  ' 正中
    MiddleRight             ' 右中
    BottomLeft              ' 左下
    BottomCenter            ' 下中
    BottomRight             ' 右下
    Tiled                   ' 平铺
End Enum

''' <summary>
''' 主参数表。徐某把原作一百多个字段一个不落地搬过来；
''' 任何界面控件都应该对应这里的某个字段，反之亦然。
''' </summary>
Public Class XuParams
    ' ---------------- 几何 ----------------
    ''' <summary>90 度旋转次数 0..3。</summary>
    Public QuarterTurns As Integer = 0
    ''' <summary>任意角度校正 -45..45 度。</summary>
    Public Straighten As Double = 0.0
    ''' <summary>水平翻转。</summary>
    Public FlipH As Boolean = False
    ''' <summary>垂直翻转。</summary>
    Public FlipV As Boolean = False
    ''' <summary>裁剪开关。</summary>
    Public CropEnabled As Boolean = False
    ''' <summary>裁剪左边界（0..1）。</summary>
    Public CropX As Double = 0.0
    ''' <summary>裁剪上边界（0..1）。</summary>
    Public CropY As Double = 0.0
    ''' <summary>裁剪宽度（0..1）。</summary>
    Public CropW As Double = 1.0
    ''' <summary>裁剪高度（0..1）。</summary>
    Public CropH As Double = 1.0
    ''' <summary>输出缩放开关。</summary>
    Public ResizeEnabled As Boolean = False
    ''' <summary>目标宽度，0 表示跟随比例。</summary>
    Public ResizeWidth As Integer = 0
    ''' <summary>目标高度，0 表示跟随比例。</summary>
    Public ResizeHeight As Integer = 0
    ''' <summary>保持宽高比。</summary>
    Public ResizeKeepAspect As Boolean = True
    ''' <summary>输出色彩空间。</summary>
    Public ColorSpace As String = "sRGB"

    ' ---------------- 白平衡 ----------------
    ''' <summary>色温 2000..12000K。</summary>
    Public Temperature As Double = 6500.0
    ''' <summary>色调 -100..100（正=洋红）。</summary>
    Public Tint As Double = 0.0
    ''' <summary>白平衡开关。</summary>
    Public WbEnabled As Boolean = True
    ''' <summary>红通道微调。</summary>
    Public WbShiftR As Double = 0.0
    ''' <summary>绿通道微调。</summary>
    Public WbShiftG As Double = 0.0
    ''' <summary>蓝通道微调。</summary>
    Public WbShiftB As Double = 0.0

    ' ---------------- 明暗 ----------------
    ''' <summary>曝光补偿 EV。</summary>
    Public Exposure As Double = 0.0
    ''' <summary>对比度 -100..100。</summary>
    Public Contrast As Double = 0.0
    ''' <summary>高光 -100..100。</summary>
    Public Highlights As Double = 0.0
    ''' <summary>阴影 -100..100。</summary>
    Public ShadowAdj As Double = 0.0
    ''' <summary>白色色阶。</summary>
    Public Whites As Double = 0.0
    ''' <summary>黑色色阶。</summary>
    Public Blacks As Double = 0.0
    ''' <summary>亮度。</summary>
    Public Brightness As Double = 0.0
    ''' <summary>伽马 0.1..3.0。</summary>
    Public Gamma As Double = 1.0
    ''' <summary>输入黑场 0..0.5。</summary>
    Public BlackPoint As Double = 0.0
    ''' <summary>输入白场 0.5..1。</summary>
    Public WhitePoint As Double = 1.0
    ''' <summary>曲线集合。</summary>
    Public Curve As New XuCurveSet()

    ' ---------------- 颜色 ----------------
    ''' <summary>饱和度。</summary>
    Public Saturation As Double = 0.0
    ''' <summary>自然饱和度。</summary>
    Public Vibrance As Double = 0.0
    ''' <summary>全局色相偏移。</summary>
    Public HueShift As Double = 0.0
    ''' <summary>阴影 RGB 平衡。</summary>
    Public ColorBalanceShadow As Double() = New Double() {0, 0, 0}
    ''' <summary>中间调 RGB 平衡。</summary>
    Public ColorBalanceMid As Double() = New Double() {0, 0, 0}
    ''' <summary>高光 RGB 平衡。</summary>
    Public ColorBalanceHigh As Double() = New Double() {0, 0, 0}
    ''' <summary>分离色调开关。</summary>
    Public SplitToneEnabled As Boolean = False
    ''' <summary>阴影色相。</summary>
    Public SplitShadowHue As Double = 220.0
    ''' <summary>阴影饱和。</summary>
    Public SplitShadowSat As Double = 0.0
    ''' <summary>高光色相。</summary>
    Public SplitHighlightHue As Double = 45.0
    ''' <summary>高光饱和。</summary>
    Public SplitHighlightSat As Double = 0.0
    ''' <summary>分离平衡。</summary>
    Public SplitBalance As Double = 0.0
    ''' <summary>八色区 HSL。</summary>
    Public Hsl As XuHslBand()

    ' ---------------- 细节 ----------------
    ''' <summary>清晰度。</summary>
    Public Clarity As Double = 0.0
    ''' <summary>去雾。</summary>
    Public Dehaze As Double = 0.0
    ''' <summary>纹理。</summary>
    Public Texture As Double = 0.0
    ''' <summary>锐化强度。</summary>
    Public SharpenAmount As Double = 0.0
    ''' <summary>锐化半径。</summary>
    Public SharpenRadius As Double = 1.0
    ''' <summary>锐化阈值。</summary>
    Public SharpenThreshold As Double = 0.0
    ''' <summary>亮度降噪。</summary>
    Public DenoiseLuma As Double = 0.0
    ''' <summary>色彩降噪。</summary>
    Public DenoiseChroma As Double = 0.0

    ' ---------------- 胶片 ----------------
    ''' <summary>胶片 id。</summary>
    Public FilmStock As String = "none"
    ''' <summary>胶片强度 0..1。</summary>
    Public FilmStrength As Double = 1.0
    ''' <summary>胶片曝光。</summary>
    Public FilmExposure As Double = 0.0
    ''' <summary>自动测光。</summary>
    Public AutoExposure As Boolean = False
    ''' <summary>相纸 id。</summary>
    Public PrintStock As String = "none"
    ''' <summary>放大机曝光。</summary>
    Public PrintExposure As Double = 0.0
    ''' <summary>黄滤镜偏移。</summary>
    Public PrintY As Double = 0.0
    ''' <summary>洋红滤镜偏移。</summary>
    Public PrintM As Double = 0.0
    ''' <summary>预闪。</summary>
    Public Preflash As Double = 0.0
    ''' <summary>颗粒开关。</summary>
    Public GrainEnabled As Boolean = False
    ''' <summary>颗粒强度。</summary>
    Public GrainAmount As Double = 25.0
    ''' <summary>颗粒大小。</summary>
    Public GrainSize As Double = 1.0
    ''' <summary>颗粒粗糙度。</summary>
    Public GrainRoughness As Double = 50.0
    ''' <summary>彩色颗粒比例。</summary>
    Public GrainColor As Double = 0.0
    ''' <summary>光晕开关。</summary>
    Public HalationEnabled As Boolean = False
    ''' <summary>光晕强度。</summary>
    Public HalationAmount As Double = 40.0
    ''' <summary>光晕范围。</summary>
    Public HalationScale As Double = 1.0
    ''' <summary>高光保护。</summary>
    Public HalationProtect As Double = 4.0
    ''' <summary>眩光开关。</summary>
    Public GlareEnabled As Boolean = False
    ''' <summary>眩光强度。</summary>
    Public GlareAmount As Double = 20.0
    ''' <summary>眩光阈值。</summary>
    Public GlareThreshold As Double = 70.0
    ''' <summary>柔光镜开关。</summary>
    Public DiffusionEnabled As Boolean = False
    ''' <summary>柔光镜类型 0 黑柔 1 白柔 2 珠光。</summary>
    Public DiffusionType As Integer = 0
    ''' <summary>柔光强度。</summary>
    Public DiffusionStrength As Double = 35.0
    ''' <summary>对比遮罩开关。</summary>
    Public ContrastMaskEnabled As Boolean = False
    ''' <summary>高光扩展。</summary>
    Public ContrastMaskHighlights As Double = 0.0
    ''' <summary>阴影压缩。</summary>
    Public ContrastMaskShadows As Double = 0.0
    ''' <summary>场景宽容度开关。</summary>
    Public SceneLatitudeEnabled As Boolean = False
    ''' <summary>高光容纳。</summary>
    Public SceneHighRoom As Double = 0.0
    ''' <summary>阴影容纳。</summary>
    Public SceneShadowRoom As Double = 0.0
    ''' <summary>过渡柔和度。</summary>
    Public SceneRolloff As Double = 2.0
    ''' <summary>镜头柔化。</summary>
    Public LensBlur As Double = 0.0
    ''' <summary>扩展动态范围。</summary>
    Public EdrEnabled As Boolean = False
    ''' <summary>暗角开关。</summary>
    Public VignetteEnabled As Boolean = False
    ''' <summary>暗角强度。</summary>
    Public VignetteAmount As Double = 0.0
    ''' <summary>暗角中心。</summary>
    Public VignetteMidpoint As Double = 50.0
    ''' <summary>暗角羽化。</summary>
    Public VignetteFeather As Double = 60.0

    ' ---------------- 特效 ----------------
    ''' <summary>特效类型。</summary>
    Public EffectType As XuEffectType = XuEffectType.None
    ''' <summary>特效强度。</summary>
    Public EffectAmount As Double = 50.0
    ''' <summary>模糊半径等。</summary>
    Public EffectRadius As Double = 8.0
    ''' <summary>动感模糊角度。</summary>
    Public EffectAngle As Double = 0.0
    ''' <summary>色调分离级数。</summary>
    Public PosterizeLevels As Integer = 8
    ''' <summary>二值化阈值。</summary>
    Public ThresholdValue As Integer = 128
    ''' <summary>自适应阈值。</summary>
    Public ThresholdAdaptive As Boolean = False
    ''' <summary>Sobel 叠加。</summary>
    Public SobelOverlay As Boolean = False
    ''' <summary>像素块大小。</summary>
    Public PixelSize As Double = 12.0
    ''' <summary>双色调暗部颜色（0xAARRGGBB）。</summary>
    Public DuotoneShadow As Integer = -15194540          ' &HFF182654 的有符号表示
    ''' <summary>双色调亮部颜色。</summary>
    Public DuotoneHighlight As Integer = -735624          ' &HFFF4C678 的有符号表示
    ''' <summary>柔光阈值。</summary>
    Public SoftGlowThreshold As Double = 60.0

    ' ---------------- 视觉工具 ----------------
    ''' <summary>CV 总开关。</summary>
    Public CvEnabled As Boolean = False
    ''' <summary>是否灰度化。</summary>
    Public CvUseGray As Boolean = True
    ''' <summary>灰度权重 R。</summary>
    Public GrayWeightR As Integer = 1
    ''' <summary>灰度权重 G。</summary>
    Public GrayWeightG As Integer = 1
    ''' <summary>灰度权重 B。</summary>
    Public GrayWeightB As Integer = 1
    ''' <summary>均值滤波半径。</summary>
    Public MeanRadius As Integer = 0
    ''' <summary>CV 伽马。</summary>
    Public CvGamma As Double = 1.0
    ''' <summary>CV 函数变换。</summary>
    Public CvToneFunction As XuToneFunction = XuToneFunction.Log
    ''' <summary>CV 函数参数。</summary>
    Public CvToneParam As Integer = 50
    ''' <summary>人脸检测开关。</summary>
    Public FaceDetectEnabled As Boolean = False
    ''' <summary>人脸增强开关。</summary>
    Public FaceEnhance As Boolean = False

    ' ---------------- 水印 ----------------
    ''' <summary>水印开关。</summary>
    Public WmEnabled As Boolean = False
    ''' <summary>文字水印内容。</summary>
    Public WmText As String = ""
    ''' <summary>水印字体。</summary>
    Public WmFontFamily As String = "Microsoft YaHei"
    ''' <summary>字号（短边百分比）。</summary>
    Public WmSize As Double = 4.0
    ''' <summary>水印颜色（0xAARRGGBB）。</summary>
    Public WmColor As Integer = -754974721             ' &HD2FFFFFF 的有符号表示
    ''' <summary>不透明度 0..100。</summary>
    Public WmOpacity As Double = 70.0
    ''' <summary>水印位置。</summary>
    Public WmPosition As XuWatermarkPosition = XuWatermarkPosition.BottomRight
    ''' <summary>旋转角度。</summary>
    Public WmRotation As Double = 0.0
    ''' <summary>边距百分比。</summary>
    Public WmMargin As Double = 3.0
    ''' <summary>是否平铺。</summary>
    Public WmTile As Boolean = False
    ''' <summary>图片水印路径。</summary>
    Public WmImagePath As String = ""
    ''' <summary>图片水印宽度百分比。</summary>
    Public WmImageScale As Double = 15.0

    ' ---------------- 导出 ----------------
    ''' <summary>JPEG 质量。</summary>
    Public ExportQuality As Integer = 95
    ''' <summary>默认导出格式。</summary>
    Public ExportFormat As String = "jpg"
    ''' <summary>保留元数据。</summary>
    Public ExportKeepMetadata As Boolean = True
    ''' <summary>文件名模板。</summary>
    Public ExportFileNamePattern As String = "%name%_%film%"

    ''' <summary>构造：创建八个色相区实例，避免空引用。</summary>
    Public Sub New()
        Hsl = NewHsl()                              ' 八个色区
    End Sub

    ''' <summary>内部工具：创建八个空色区。</summary>
    Private Shared Function NewHsl() As XuHslBand()
        Dim bands(7) As XuHslBand                  ' 八个槽位
        For i = 0 To 7
            bands(i) = New XuHslBand()             ' 逐个新建
        Next
        Return bands
    End Function

    ''' <summary>恢复出厂默认（直接新建一份再逐字段拷贝，避免漏字段）。</summary>
    Public Sub Reset()
        Dim d As New XuParams()                    ' 默认实例
        CopyFrom(d)                                ' 拷贝
    End Sub

    ''' <summary>从另一份参数深拷贝；徐某按字段顺序一条条抄，防止漏项。</summary>
    Public Sub CopyFrom(o As XuParams)
        QuarterTurns = o.QuarterTurns : Straighten = o.Straighten : FlipH = o.FlipH : FlipV = o.FlipV
        CropEnabled = o.CropEnabled : CropX = o.CropX : CropY = o.CropY : CropW = o.CropW : CropH = o.CropH
        ResizeEnabled = o.ResizeEnabled : ResizeWidth = o.ResizeWidth : ResizeHeight = o.ResizeHeight
        ResizeKeepAspect = o.ResizeKeepAspect : ColorSpace = o.ColorSpace
        Temperature = o.Temperature : Tint = o.Tint : WbEnabled = o.WbEnabled
        WbShiftR = o.WbShiftR : WbShiftG = o.WbShiftG : WbShiftB = o.WbShiftB
        Exposure = o.Exposure : Contrast = o.Contrast : Highlights = o.Highlights : ShadowAdj = o.ShadowAdj
        Whites = o.Whites : Blacks = o.Blacks : Brightness = o.Brightness : Gamma = o.Gamma
        BlackPoint = o.BlackPoint : WhitePoint = o.WhitePoint : Curve = o.Curve.Clone()
        Saturation = o.Saturation : Vibrance = o.Vibrance : HueShift = o.HueShift
        ' 三个三元组必须深拷贝，否则撤销后两边共享同一个数组会互相污染。
        ColorBalanceShadow = CType(o.ColorBalanceShadow.Clone(), Double())
        ColorBalanceMid = CType(o.ColorBalanceMid.Clone(), Double())
        ColorBalanceHigh = CType(o.ColorBalanceHigh.Clone(), Double())
        SplitToneEnabled = o.SplitToneEnabled : SplitShadowHue = o.SplitShadowHue : SplitShadowSat = o.SplitShadowSat
        SplitHighlightHue = o.SplitHighlightHue : SplitHighlightSat = o.SplitHighlightSat : SplitBalance = o.SplitBalance
        For i = 0 To 7
            Hsl(i).Hue = o.Hsl(i).Hue : Hsl(i).Saturation = o.Hsl(i).Saturation : Hsl(i).Luminance = o.Hsl(i).Luminance
        Next
        Clarity = o.Clarity : Dehaze = o.Dehaze : Texture = o.Texture
        SharpenAmount = o.SharpenAmount : SharpenRadius = o.SharpenRadius : SharpenThreshold = o.SharpenThreshold
        DenoiseLuma = o.DenoiseLuma : DenoiseChroma = o.DenoiseChroma
        FilmStock = o.FilmStock : FilmStrength = o.FilmStrength : FilmExposure = o.FilmExposure : AutoExposure = o.AutoExposure
        PrintStock = o.PrintStock : PrintExposure = o.PrintExposure : PrintY = o.PrintY : PrintM = o.PrintM : Preflash = o.Preflash
        GrainEnabled = o.GrainEnabled : GrainAmount = o.GrainAmount : GrainSize = o.GrainSize
        GrainRoughness = o.GrainRoughness : GrainColor = o.GrainColor
        HalationEnabled = o.HalationEnabled : HalationAmount = o.HalationAmount : HalationScale = o.HalationScale : HalationProtect = o.HalationProtect
        GlareEnabled = o.GlareEnabled : GlareAmount = o.GlareAmount : GlareThreshold = o.GlareThreshold
        DiffusionEnabled = o.DiffusionEnabled : DiffusionType = o.DiffusionType : DiffusionStrength = o.DiffusionStrength
        ContrastMaskEnabled = o.ContrastMaskEnabled : ContrastMaskHighlights = o.ContrastMaskHighlights : ContrastMaskShadows = o.ContrastMaskShadows
        SceneLatitudeEnabled = o.SceneLatitudeEnabled : SceneHighRoom = o.SceneHighRoom : SceneShadowRoom = o.SceneShadowRoom : SceneRolloff = o.SceneRolloff
        LensBlur = o.LensBlur : EdrEnabled = o.EdrEnabled
        VignetteEnabled = o.VignetteEnabled : VignetteAmount = o.VignetteAmount : VignetteMidpoint = o.VignetteMidpoint : VignetteFeather = o.VignetteFeather
        EffectType = o.EffectType : EffectAmount = o.EffectAmount : EffectRadius = o.EffectRadius : EffectAngle = o.EffectAngle
        PosterizeLevels = o.PosterizeLevels : ThresholdValue = o.ThresholdValue : ThresholdAdaptive = o.ThresholdAdaptive
        SobelOverlay = o.SobelOverlay : PixelSize = o.PixelSize : DuotoneShadow = o.DuotoneShadow
        DuotoneHighlight = o.DuotoneHighlight : SoftGlowThreshold = o.SoftGlowThreshold
        CvEnabled = o.CvEnabled : CvUseGray = o.CvUseGray : GrayWeightR = o.GrayWeightR : GrayWeightG = o.GrayWeightG : GrayWeightB = o.GrayWeightB
        MeanRadius = o.MeanRadius : CvGamma = o.CvGamma : CvToneFunction = o.CvToneFunction : CvToneParam = o.CvToneParam
        FaceDetectEnabled = o.FaceDetectEnabled : FaceEnhance = o.FaceEnhance
        WmEnabled = o.WmEnabled : WmText = o.WmText : WmFontFamily = o.WmFontFamily : WmSize = o.WmSize : WmColor = o.WmColor
        WmOpacity = o.WmOpacity : WmPosition = o.WmPosition : WmRotation = o.WmRotation : WmMargin = o.WmMargin : WmTile = o.WmTile
        WmImagePath = o.WmImagePath : WmImageScale = o.WmImageScale
        ExportQuality = o.ExportQuality : ExportFormat = o.ExportFormat : ExportKeepMetadata = o.ExportKeepMetadata
        ExportFileNamePattern = o.ExportFileNamePattern
    End Sub

    ''' <summary>深拷贝一份参数。</summary>
    Public Function Clone() As XuParams
        Dim p As New XuParams()                    ' 新实例
        p.CopyFrom(Me)                             ' 拷贝
        Return p                                   ' 返回
    End Function

    ''' <summary>参数完全相等（用于跳过无意义渲染）。</summary>
    Public Overloads Function Equals(o As XuParams) As Boolean
        If o Is Nothing Then Return False          ' 空不等
        Return ToJson().ToJsonString() = o.ToJson().ToJsonString()   ' 序列化后比较，简单可靠
    End Function

    ''' <summary>转成 JSON 对象，供预设、设置、撤销使用。</summary>
    Public Function ToJson() As JsonObject
        Dim o As New JsonObject()                  ' 结果对象
        ' 徐某按分组一条条写，字段名与共享 JSON 完全一致，方便跨版本比对。
        o("quarterTurns") = QuarterTurns : o("straighten") = Straighten : o("flipH") = FlipH : o("flipV") = FlipV
        o("cropEnabled") = CropEnabled : o("cropX") = CropX : o("cropY") = CropY : o("cropW") = CropW : o("cropH") = CropH
        o("resizeEnabled") = ResizeEnabled : o("resizeWidth") = ResizeWidth : o("resizeHeight") = ResizeHeight
        o("resizeKeepAspect") = ResizeKeepAspect : o("colorSpace") = ColorSpace
        o("temperature") = Temperature : o("tint") = Tint : o("wbEnabled") = WbEnabled
        o("wbShiftR") = WbShiftR : o("wbShiftG") = WbShiftG : o("wbShiftB") = WbShiftB
        o("exposure") = Exposure : o("contrast") = Contrast : o("highlights") = Highlights : o("shadows") = ShadowAdj
        o("whites") = Whites : o("blacks") = Blacks : o("brightness") = Brightness : o("gamma") = Gamma
        o("blackPoint") = BlackPoint : o("whitePoint") = WhitePoint
        Dim c As New JsonObject()                  ' 曲线对象
        c("enabled") = Curve.Enabled               ' 开关
        c("rgb") = CurveToJson(Curve.Rgb) : c("red") = CurveToJson(Curve.Red)
        c("green") = CurveToJson(Curve.Green) : c("blue") = CurveToJson(Curve.Blue)
        o("curve") = c                             ' 挂上曲线
        o("saturation") = Saturation : o("vibrance") = Vibrance : o("hueShift") = HueShift
        o("colorBalanceShadow") = TripleToJson(ColorBalanceShadow)
        o("colorBalanceMid") = TripleToJson(ColorBalanceMid)
        o("colorBalanceHigh") = TripleToJson(ColorBalanceHigh)
        o("splitToneEnabled") = SplitToneEnabled : o("splitShadowHue") = SplitShadowHue : o("splitShadowSat") = SplitShadowSat
        o("splitHighlightHue") = SplitHighlightHue : o("splitHighlightSat") = SplitHighlightSat : o("splitBalance") = SplitBalance
        Dim hslArray As New JsonArray()             ' 八色区数组
        For i = 0 To 7
            Dim band As New JsonArray()            ' 单个区
            band.Add(Hsl(i).Hue) : band.Add(Hsl(i).Saturation) : band.Add(Hsl(i).Luminance)   ' 三个值
            hslArray.Add(band)                     ' 加入
        Next
        o("hsl") = hslArray                        ' 挂上
        o("clarity") = Clarity : o("dehaze") = Dehaze : o("texture") = Texture
        o("sharpenAmount") = SharpenAmount : o("sharpenRadius") = SharpenRadius : o("sharpenThreshold") = SharpenThreshold
        o("denoiseLuma") = DenoiseLuma : o("denoiseChroma") = DenoiseChroma
        o("filmStock") = FilmStock : o("filmStrength") = FilmStrength : o("filmExposure") = FilmExposure : o("autoExposure") = AutoExposure
        o("printStock") = PrintStock : o("printExposure") = PrintExposure : o("printY") = PrintY : o("printM") = PrintM : o("preflash") = Preflash
        o("grainEnabled") = GrainEnabled : o("grainAmount") = GrainAmount : o("grainSize") = GrainSize
        o("grainRoughness") = GrainRoughness : o("grainColor") = GrainColor
        o("halationEnabled") = HalationEnabled : o("halationAmount") = HalationAmount : o("halationScale") = HalationScale : o("halationProtect") = HalationProtect
        o("glareEnabled") = GlareEnabled : o("glareAmount") = GlareAmount : o("glareThreshold") = GlareThreshold
        o("diffusionEnabled") = DiffusionEnabled : o("diffusionType") = DiffusionType : o("diffusionStrength") = DiffusionStrength
        o("contrastMaskEnabled") = ContrastMaskEnabled : o("contrastMaskHighlights") = ContrastMaskHighlights : o("contrastMaskShadows") = ContrastMaskShadows
        o("sceneLatitudeEnabled") = SceneLatitudeEnabled : o("sceneHighRoom") = SceneHighRoom : o("sceneShadowRoom") = SceneShadowRoom : o("sceneRolloff") = SceneRolloff
        o("lensBlur") = LensBlur : o("edrEnabled") = EdrEnabled
        o("vignetteEnabled") = VignetteEnabled : o("vignetteAmount") = VignetteAmount : o("vignetteMidpoint") = VignetteMidpoint : o("vignetteFeather") = VignetteFeather
        o("effectType") = CInt(EffectType) : o("effectAmount") = EffectAmount : o("effectRadius") = EffectRadius : o("effectAngle") = EffectAngle
        o("posterizeLevels") = PosterizeLevels : o("thresholdValue") = ThresholdValue : o("thresholdAdaptive") = ThresholdAdaptive
        o("sobelOverlay") = SobelOverlay : o("pixelSize") = PixelSize
        o("duotoneShadow") = DuotoneShadow : o("duotoneHighlight") = DuotoneHighlight : o("softGlowThreshold") = SoftGlowThreshold
        o("cvEnabled") = CvEnabled : o("cvUseGray") = CvUseGray : o("grayWeightR") = GrayWeightR : o("grayWeightG") = GrayWeightG : o("grayWeightB") = GrayWeightB
        o("meanRadius") = MeanRadius : o("cvGamma") = CvGamma : o("cvToneFunction") = CInt(CvToneFunction) : o("cvToneParam") = CvToneParam
        o("faceDetectEnabled") = FaceDetectEnabled : o("faceEnhance") = FaceEnhance
        o("wmEnabled") = WmEnabled : o("wmText") = WmText : o("wmFontFamily") = WmFontFamily : o("wmSize") = WmSize
        o("wmColor") = WmColor : o("wmOpacity") = WmOpacity : o("wmPosition") = CInt(WmPosition) : o("wmRotation") = WmRotation
        o("wmMargin") = WmMargin : o("wmTile") = WmTile : o("wmImagePath") = WmImagePath : o("wmImageScale") = WmImageScale
        o("exportQuality") = ExportQuality : o("exportFormat") = ExportFormat
        o("exportKeepMetadata") = ExportKeepMetadata : o("exportFileNamePattern") = ExportFileNamePattern
        Return o                                   ' 返回
    End Function

    ''' <summary>内部工具：曲线转 JSON 数组。</summary>
    Private Shared Function CurveToJson(pts As List(Of XuCurvePoint)) As JsonArray
        Dim a As New JsonArray()                   ' 数组
        For Each p As XuCurvePoint In pts
            Dim item As New JsonObject()           ' 单点对象
            item("x") = p.X : item("y") = p.Y      ' 写坐标
            a.Add(item)                            ' 加入
        Next
        Return a                                   ' 返回
    End Function

    ''' <summary>内部工具：三元数组转 JSON。</summary>
    Private Shared Function TripleToJson(v As Double()) As JsonArray
        Dim a As New JsonArray()                   ' 数组
        a.Add(v(0)) : a.Add(v(1)) : a.Add(v(2))    ' 逐个加入，避免集合初始化器的语法歧义
        Return a                                   ' 返回
    End Function

    ' 下面四个小工具处理“读不到就保持默认”的 JSON 兼容逻辑，徐某称之为保险丝。
    Private Shared Function JD(o As JsonObject, k As String, def As Double) As Double
        If o.ContainsKey(k) AndAlso o(k) IsNot Nothing Then Return o(k).GetValue(Of Double)()
        Return def
    End Function
    Private Shared Function JI(o As JsonObject, k As String, def As Integer) As Integer
        If o.ContainsKey(k) AndAlso o(k) IsNot Nothing Then Return o(k).GetValue(Of Integer)()
        Return def
    End Function
    Private Shared Function JB(o As JsonObject, k As String, def As Boolean) As Boolean
        If o.ContainsKey(k) AndAlso o(k) IsNot Nothing Then Return o(k).GetValue(Of Boolean)()
        Return def
    End Function
    Private Shared Function JS(o As JsonObject, k As String, def As String) As String
        If o.ContainsKey(k) AndAlso o(k) IsNot Nothing Then Return o(k).GetValue(Of String)()
        Return def
    End Function
    Private Shared Function JT(o As JsonObject, k As String, def As Double()) As Double()
        If Not o.ContainsKey(k) Then Return def                     ' 没有该键
        Dim a As JsonArray = TryCast(o(k), JsonArray)               ' 尝试转数组
        If a Is Nothing OrElse a.Count < 3 Then Return def          ' 非数组或元素不足
        Dim r As Double() = New Double() {a(0).GetValue(Of Double)(), a(1).GetValue(Of Double)(), a(2).GetValue(Of Double)()}
        Return r                                                     ' 三个值
    End Function

    ''' <summary>从 JSON 读取；缺失字段保持默认值，保证向后兼容。</summary>
    Public Sub FromJson(o As JsonObject)
        If o Is Nothing Then Return                ' 空对象直接返回
        QuarterTurns = JI(o, "quarterTurns", QuarterTurns) : Straighten = JD(o, "straighten", Straighten)
        FlipH = JB(o, "flipH", FlipH) : FlipV = JB(o, "flipV", FlipV)
        CropEnabled = JB(o, "cropEnabled", CropEnabled) : CropX = JD(o, "cropX", CropX) : CropY = JD(o, "cropY", CropY)
        CropW = JD(o, "cropW", CropW) : CropH = JD(o, "cropH", CropH)
        ResizeEnabled = JB(o, "resizeEnabled", ResizeEnabled) : ResizeWidth = JI(o, "resizeWidth", ResizeWidth)
        ResizeHeight = JI(o, "resizeHeight", ResizeHeight) : ResizeKeepAspect = JB(o, "resizeKeepAspect", ResizeKeepAspect)
        ColorSpace = JS(o, "colorSpace", ColorSpace)
        Temperature = JD(o, "temperature", Temperature) : Tint = JD(o, "tint", Tint) : WbEnabled = JB(o, "wbEnabled", WbEnabled)
        WbShiftR = JD(o, "wbShiftR", WbShiftR) : WbShiftG = JD(o, "wbShiftG", WbShiftG) : WbShiftB = JD(o, "wbShiftB", WbShiftB)
        Exposure = JD(o, "exposure", Exposure) : Contrast = JD(o, "contrast", Contrast)
        Highlights = JD(o, "highlights", Highlights) : ShadowAdj = JD(o, "shadows", ShadowAdj)
        Whites = JD(o, "whites", Whites) : Blacks = JD(o, "blacks", Blacks)
        Brightness = JD(o, "brightness", Brightness) : Gamma = JD(o, "gamma", Gamma)
        BlackPoint = JD(o, "blackPoint", BlackPoint) : WhitePoint = JD(o, "whitePoint", WhitePoint)
        If o.ContainsKey("curve") Then
            Dim co As JsonObject = TryCast(o("curve"), JsonObject)   ' 曲线对象
            If co IsNot Nothing Then
                Curve.Enabled = JB(co, "enabled", Curve.Enabled)
                Curve.Rgb = ReadCurve(co("rgb"), Curve.Rgb) : Curve.Red = ReadCurve(co("red"), Curve.Red)
                Curve.Green = ReadCurve(co("green"), Curve.Green) : Curve.Blue = ReadCurve(co("blue"), Curve.Blue)
            End If
        End If
        Saturation = JD(o, "saturation", Saturation) : Vibrance = JD(o, "vibrance", Vibrance) : HueShift = JD(o, "hueShift", HueShift)
        ColorBalanceShadow = JT(o, "colorBalanceShadow", ColorBalanceShadow) : ColorBalanceMid = JT(o, "colorBalanceMid", ColorBalanceMid)
        ColorBalanceHigh = JT(o, "colorBalanceHigh", ColorBalanceHigh)
        SplitToneEnabled = JB(o, "splitToneEnabled", SplitToneEnabled) : SplitShadowHue = JD(o, "splitShadowHue", SplitShadowHue)
        SplitShadowSat = JD(o, "splitShadowSat", SplitShadowSat) : SplitHighlightHue = JD(o, "splitHighlightHue", SplitHighlightHue)
        SplitHighlightSat = JD(o, "splitHighlightSat", SplitHighlightSat) : SplitBalance = JD(o, "splitBalance", SplitBalance)
        If o.ContainsKey("hsl") Then
            Dim ha As JsonArray = TryCast(o("hsl"), JsonArray)       ' 八色区数组
            If ha IsNot Nothing Then
                For i = 0 To Math.Min(7, ha.Count - 1)               ' 最多八个
                    Dim band As JsonArray = TryCast(ha(i), JsonArray)   ' 单个区
                    If band IsNot Nothing AndAlso band.Count >= 3 Then
                        Hsl(i).Hue = band(0).GetValue(Of Double)() : Hsl(i).Saturation = band(1).GetValue(Of Double)() : Hsl(i).Luminance = band(2).GetValue(Of Double)()
                    End If
                Next
            End If
        End If
        Clarity = JD(o, "clarity", Clarity) : Dehaze = JD(o, "dehaze", Dehaze) : Texture = JD(o, "texture", Texture)
        SharpenAmount = JD(o, "sharpenAmount", SharpenAmount) : SharpenRadius = JD(o, "sharpenRadius", SharpenRadius)
        SharpenThreshold = JD(o, "sharpenThreshold", SharpenThreshold)
        DenoiseLuma = JD(o, "denoiseLuma", DenoiseLuma) : DenoiseChroma = JD(o, "denoiseChroma", DenoiseChroma)
        FilmStock = JS(o, "filmStock", FilmStock) : FilmStrength = JD(o, "filmStrength", FilmStrength)
        FilmExposure = JD(o, "filmExposure", FilmExposure) : AutoExposure = JB(o, "autoExposure", AutoExposure)
        PrintStock = JS(o, "printStock", PrintStock) : PrintExposure = JD(o, "printExposure", PrintExposure)
        PrintY = JD(o, "printY", PrintY) : PrintM = JD(o, "printM", PrintM) : Preflash = JD(o, "preflash", Preflash)
        GrainEnabled = JB(o, "grainEnabled", GrainEnabled) : GrainAmount = JD(o, "grainAmount", GrainAmount)
        GrainSize = JD(o, "grainSize", GrainSize) : GrainRoughness = JD(o, "grainRoughness", GrainRoughness) : GrainColor = JD(o, "grainColor", GrainColor)
        HalationEnabled = JB(o, "halationEnabled", HalationEnabled) : HalationAmount = JD(o, "halationAmount", HalationAmount)
        HalationScale = JD(o, "halationScale", HalationScale) : HalationProtect = JD(o, "halationProtect", HalationProtect)
        GlareEnabled = JB(o, "glareEnabled", GlareEnabled) : GlareAmount = JD(o, "glareAmount", GlareAmount) : GlareThreshold = JD(o, "glareThreshold", GlareThreshold)
        DiffusionEnabled = JB(o, "diffusionEnabled", DiffusionEnabled) : DiffusionType = JI(o, "diffusionType", DiffusionType) : DiffusionStrength = JD(o, "diffusionStrength", DiffusionStrength)
        ContrastMaskEnabled = JB(o, "contrastMaskEnabled", ContrastMaskEnabled) : ContrastMaskHighlights = JD(o, "contrastMaskHighlights", ContrastMaskHighlights)
        ContrastMaskShadows = JD(o, "contrastMaskShadows", ContrastMaskShadows)
        SceneLatitudeEnabled = JB(o, "sceneLatitudeEnabled", SceneLatitudeEnabled) : SceneHighRoom = JD(o, "sceneHighRoom", SceneHighRoom)
        SceneShadowRoom = JD(o, "sceneShadowRoom", SceneShadowRoom) : SceneRolloff = JD(o, "sceneRolloff", SceneRolloff)
        LensBlur = JD(o, "lensBlur", LensBlur) : EdrEnabled = JB(o, "edrEnabled", EdrEnabled)
        VignetteEnabled = JB(o, "vignetteEnabled", VignetteEnabled) : VignetteAmount = JD(o, "vignetteAmount", VignetteAmount)
        VignetteMidpoint = JD(o, "vignetteMidpoint", VignetteMidpoint) : VignetteFeather = JD(o, "vignetteFeather", VignetteFeather)
        EffectType = CType(JI(o, "effectType", CInt(EffectType)), XuEffectType) : EffectAmount = JD(o, "effectAmount", EffectAmount)
        EffectRadius = JD(o, "effectRadius", EffectRadius) : EffectAngle = JD(o, "effectAngle", EffectAngle)
        PosterizeLevels = JI(o, "posterizeLevels", PosterizeLevels) : ThresholdValue = JI(o, "thresholdValue", ThresholdValue)
        ThresholdAdaptive = JB(o, "thresholdAdaptive", ThresholdAdaptive) : SobelOverlay = JB(o, "sobelOverlay", SobelOverlay)
        PixelSize = JD(o, "pixelSize", PixelSize) : DuotoneShadow = JI(o, "duotoneShadow", DuotoneShadow)
        DuotoneHighlight = JI(o, "duotoneHighlight", DuotoneHighlight) : SoftGlowThreshold = JD(o, "softGlowThreshold", SoftGlowThreshold)
        CvEnabled = JB(o, "cvEnabled", CvEnabled) : CvUseGray = JB(o, "cvUseGray", CvUseGray)
        GrayWeightR = JI(o, "grayWeightR", GrayWeightR) : GrayWeightG = JI(o, "grayWeightG", GrayWeightG) : GrayWeightB = JI(o, "grayWeightB", GrayWeightB)
        MeanRadius = JI(o, "meanRadius", MeanRadius) : CvGamma = JD(o, "cvGamma", CvGamma)
        CvToneFunction = CType(JI(o, "cvToneFunction", CInt(CvToneFunction)), XuToneFunction) : CvToneParam = JI(o, "cvToneParam", CvToneParam)
        FaceDetectEnabled = JB(o, "faceDetectEnabled", FaceDetectEnabled) : FaceEnhance = JB(o, "faceEnhance", FaceEnhance)
        WmEnabled = JB(o, "wmEnabled", WmEnabled) : WmText = JS(o, "wmText", WmText) : WmFontFamily = JS(o, "wmFontFamily", WmFontFamily)
        WmSize = JD(o, "wmSize", WmSize) : WmColor = JI(o, "wmColor", WmColor) : WmOpacity = JD(o, "wmOpacity", WmOpacity)
        WmPosition = CType(JI(o, "wmPosition", CInt(WmPosition)), XuWatermarkPosition) : WmRotation = JD(o, "wmRotation", WmRotation)
        WmMargin = JD(o, "wmMargin", WmMargin) : WmTile = JB(o, "wmTile", WmTile) : WmImagePath = JS(o, "wmImagePath", WmImagePath)
        WmImageScale = JD(o, "wmImageScale", WmImageScale)
        ExportQuality = JI(o, "exportQuality", ExportQuality) : ExportFormat = JS(o, "exportFormat", ExportFormat)
        ExportKeepMetadata = JB(o, "exportKeepMetadata", ExportKeepMetadata) : ExportFileNamePattern = JS(o, "exportFileNamePattern", ExportFileNamePattern)
    End Sub

    ''' <summary>内部工具：读取曲线数组，非法时返回原值。</summary>
    Private Shared Function ReadCurve(n As JsonNode, fallback As List(Of XuCurvePoint)) As List(Of XuCurvePoint)
        Dim a As JsonArray = TryCast(n, JsonArray)              ' 必须是数组
        If a Is Nothing OrElse a.Count < 2 Then Return fallback ' 非法返回默认
        Dim pts As New List(Of XuCurvePoint)()                  ' 结果
        For Each item As JsonNode In a
            Dim p As JsonObject = TryCast(item, JsonObject)     ' 每个点必须是对象
            If p IsNot Nothing AndAlso p.ContainsKey("x") AndAlso p.ContainsKey("y") Then
                pts.Add(New XuCurvePoint(p("x").GetValue(Of Double)(), p("y").GetValue(Of Double)()))   ' 加入
            End If
        Next
        Return If(pts.Count >= 2, pts, fallback)                ' 至少两点，否则退回默认
    End Function

    ' ---------------- 曲线数学（徐某从原作逐个搬来） ----------------

    ''' <summary>规范化曲线：钳制、按 X 排序、去掉重复点、不足两点则退回线性。</summary>
    Public Shared Sub NormalizeCurve(pts As List(Of XuCurvePoint))
        If pts Is Nothing OrElse pts.Count < 2 Then             ' 点太少
            pts.Clear()                                         ' 清空
            pts.Add(New XuCurvePoint(0, 0))                     ' 起点
            pts.Add(New XuCurvePoint(1, 1))                     ' 终点
            Return
        End If
        For Each p As XuCurvePoint In pts
            p.X = XuMath.Clamp(p.X, 0, 1)                       ' 横坐标钳制
            p.Y = XuMath.Clamp(p.Y, 0, 1)                       ' 纵坐标钳制
        Next
        pts.Sort(Function(a, b) a.X.CompareTo(b.X))             ' 按 X 升序
        Dim filtered As New List(Of XuCurvePoint)()             ' 去重结果
        For Each p As XuCurvePoint In pts
            If filtered.Count = 0 OrElse Math.Abs(p.X - filtered(filtered.Count - 1).X) > 1.0E-05 Then
                filtered.Add(p)                                 ' 不重复就保留
            End If
        Next
        If filtered.Count < 2 Then                              ' 过滤后不足
            filtered.Clear()                                    ' 清空
            filtered.Add(New XuCurvePoint(0, 0))                ' 线性端点
            filtered.Add(New XuCurvePoint(1, 1))                ' 线性端点
        End If
        pts.Clear()                                             ' 写回
        pts.AddRange(filtered)
    End Sub

    ''' <summary>Fritsch-Carlson 单调三次 Hermite 求值，保证不过冲。</summary>
    Public Shared Function SampleCurve(points As List(Of XuCurvePoint), x As Double) As Double
        Dim pts As New List(Of XuCurvePoint)()                  ' 复制一份，避免改动原曲线
        For Each p As XuCurvePoint In points
            pts.Add(New XuCurvePoint(p.X, p.Y))                 ' 深拷贝
        Next
        NormalizeCurve(pts)                                     ' 规范化
        Return MonotoneCurve(pts, XuMath.Clamp(x, 0, 1))        ' 求值
    End Function

    ''' <summary>内部：真正的 Hermite 插值，切线会被限制以防过冲。</summary>
    Private Shared Function MonotoneCurve(pts As List(Of XuCurvePoint), x As Double) As Double
        Dim n As Integer = pts.Count                            ' 点数
        If n = 0 Then Return x                                  ' 恒等
        If n = 1 Then Return pts(0).Y                           ' 单点
        If x <= pts(0).X Then Return pts(0).Y                   ' 左外
        If x >= pts(n - 1).X Then Return pts(n - 1).Y           ' 右外
        Dim i As Integer = 0                                    ' 区间索引
        While i < n - 2 AndAlso x > pts(i + 1).X                ' 找区间
            i += 1
        End While
        Dim x0 As Double = pts(i).X, x1 As Double = pts(i + 1).X     ' 区间端点
        Dim y0 As Double = pts(i).Y, y1 As Double = pts(i + 1).Y     ' 区间端点
        Dim h As Double = Math.Max(1.0E-06, x1 - x0)                 ' 宽度防零除
        Dim t As Double = (x - x0) / h                               ' 归一化位置
        Dim d0 As Double = If(i > 0, (y0 - pts(i - 1).Y) / Math.Max(1.0E-06, x0 - pts(i - 1).X), (y1 - y0) / h)   ' 左切线
        Dim d1 As Double = If(i + 2 < n, (pts(i + 2).Y - y1) / Math.Max(1.0E-06, pts(i + 2).X - x1), (y1 - y0) / h)   ' 右切线
        Dim slope As Double = (y1 - y0) / h                          ' 平均斜率
        Dim m0 As Double = If(d0 * slope <= 0, 0, d0)                ' 限制切线，防过冲
        Dim m1 As Double = If(d1 * slope <= 0, 0, d1)                ' 限制切线，防过冲
        Dim t2 As Double = t * t                                     ' t²
        Dim t3 As Double = t2 * t                                    ' t³
        Dim h00 As Double = 2 * t3 - 3 * t2 + 1                      ' Hermite 基函数
        Dim h10 As Double = t3 - 2 * t2 + t                          ' Hermite 基函数
        Dim h01 As Double = -2 * t3 + 3 * t2                         ' Hermite 基函数
        Dim h11 As Double = t3 - t2                                  ' Hermite 基函数
        Dim value As Double = h00 * y0 + h10 * h * m0 + h01 * y1 + h11 * h * m1   ' 求值
        Return XuMath.Clamp(value, 0, 1)                             ' 钳制输出
    End Function

    ''' <summary>把曲线展开成 256 项 LUT。</summary>
    Public Shared Function BuildCurveLut(points As List(Of XuCurvePoint)) As Integer()
        Dim lut(255) As Integer                                     ' 结果
        For i = 0 To 255
            lut(i) = CInt(Math.Round(XuMath.Clamp(SampleCurve(points, i / 255.0), 0, 1) * 255.0))   ' 采样
        Next
        Return lut                                                   ' 返回
    End Function
End Class
