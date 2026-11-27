// =============================================================================
// XuParams.cs —— 全部可调参数的统一数据模型
// 作者：徐某
// 设计要点：界面只改参数，引擎只读参数；撤销、预设、批量、保存全都只需这一份表。
// 徐某把字段按界面页签顺序排列，方便一边看 UI 一边核对，少漏项。
// =============================================================================
using System;                                   // 基础类型
using System.Collections.Generic;              // List 等
using System.Text.Json;                        // JSON 序列化
using System.Text.Json.Nodes;                  // JSON 节点，方便增量读写

namespace XuVision                            // 统一命名空间
{
    /// <summary>曲线上的一个控制点：X 输入、Y 输出，都是 0..1。</summary>
    public class XuCurvePoint                   // 简单数据类
    {
        /// <summary>输入值（横坐标）。</summary>
        public double X;                        // 由 Newtonsoft 风格的对象序列化读写
        /// <summary>输出值（纵坐标）。</summary>
        public double Y;                        // 同上
        /// <summary>无参构造，JSON 反序列化需要。</summary>
        public XuCurvePoint() { }               // 留空即可
        /// <summary>带参构造，代码里建点更方便。</summary>
        public XuCurvePoint(double x, double y) { X = x; Y = y; } // 直接赋值
    }

    /// <summary>一组曲线：RGB 主曲线 + 红/绿/蓝三条通道曲线。</summary>
    public class XuCurveSet                    // 曲线集合
    {
        /// <summary>是否启用曲线。关闭时三条通道曲线也不生效。</summary>
        public bool Enabled = false;            // 默认关闭
        /// <summary>主 RGB 曲线。</summary>
        public List<XuCurvePoint> Rgb = XuCurveSet.Linear();       // 默认线性
        /// <summary>红通道曲线。</summary>
        public List<XuCurvePoint> Red = XuCurveSet.Linear();       // 默认线性
        /// <summary>绿通道曲线。</summary>
        public List<XuCurvePoint> Green = XuCurveSet.Linear();     // 默认线性
        /// <summary>蓝通道曲线。</summary>
        public List<XuCurvePoint> Blue = XuCurveSet.Linear();      // 默认线性

        /// <summary>生成一条从 (0,0) 到 (1,1) 的线性曲线。</summary>
        public static List<XuCurvePoint> Linear()
        {
            return new List<XuCurvePoint> { new XuCurvePoint(0, 0), new XuCurvePoint(1, 1) }; // 两个端点
        }

        /// <summary>恢复四条曲线为线性（不动 Enabled）。</summary>
        public void Reset()
        {
            Rgb = Linear();                     // 主曲线
            Red = Linear();                     // 红
            Green = Linear();                   // 绿
            Blue = Linear();                    // 蓝
        }

        /// <summary>深拷贝，撤销栈需要互不影响。</summary>
        public XuCurveSet Clone()
        {
            XuCurveSet c = new XuCurveSet();     // 新对象
            c.Enabled = Enabled;                // 复制开关
            c.Rgb = CloneList(Rgb);             // 复制点
            c.Red = CloneList(Red);             // 复制点
            c.Green = CloneList(Green);         // 复制点
            c.Blue = CloneList(Blue);           // 复制点
            return c;                           // 返回
        }

        // 内部小工具：复制点列表。
        private static List<XuCurvePoint> CloneList(List<XuCurvePoint> list)
        {
            List<XuCurvePoint> r = new List<XuCurvePoint>(); // 结果
            if (list != null)                                // 防空
                foreach (XuCurvePoint p in list)             // 遍历
                    r.Add(new XuCurvePoint(p.X, p.Y));       // 深拷贝每个点
            return r;                                        // 返回
        }
    }

    /// <summary>单个色相区的 HSL 调整量（-100..100）。</summary>
    public class XuHslBand                    // 八色区之一
    {
        /// <summary>色相偏移。</summary>
        public double Hue = 0.0;              // 默认不动
        /// <summary>饱和度调整。</summary>
        public double Saturation = 0.0;       // 默认不动
        /// <summary>明度调整。</summary>
        public double Luminance = 0.0;        // 默认不动
    }

    /// <summary>特效枚举，顺序必须与 UI 下拉框、JSON 一致。</summary>
    public enum XuEffectType
    {
        None = 0,           // 无
        Blur,               // 高斯模糊
        MotionBlur,         // 动感模糊
        RadialBlur,         // 径向模糊
        Pixelate,           // 像素化
        Posterize,          // 色调分离
        PseudoColor,        // 伪彩色
        Sobel,              // 边缘
        Threshold,          // 二值化
        Emboss,             // 浮雕
        SoftGlow,           // 柔光
        Duotone,            // 双色调
        Sketch,             // 素描
        Invert              // 反色
    }

    /// <summary>视觉工具的函数变换类型。</summary>
    public enum XuToneFunction
    {
        Log = 0,            // 对数
        Negative,           // 反色
        ContrastStretch,    // 分段线性拉伸
        Posterize,          // 色调分离
        PseudoColor         // 伪彩色
    }

    /// <summary>水印九宫格位置 + 平铺。</summary>
    public enum XuWatermarkPosition
    {
        TopLeft = 0, TopCenter, TopRight,       // 上排
        MiddleLeft, Center, MiddleRight,        // 中排
        BottomLeft, BottomCenter, BottomRight,  // 下排
        Tiled                                   // 平铺
    }

    /// <summary>
    /// 主参数表。徐某把原作 100 多个字段一个不落地搬过来；
    /// 任何界面控件都应该对应这里的某个字段，反之亦然。
    /// </summary>
    public class XuParams
    {
        // ---------------- 几何 ----------------
        /// <summary>90 度旋转次数 0..3。</summary>
        public int QuarterTurns = 0;
        /// <summary>任意角度校正 -45..45 度。</summary>
        public double Straighten = 0.0;
        /// <summary>水平翻转。</summary>
        public bool FlipH = false;
        /// <summary>垂直翻转。</summary>
        public bool FlipV = false;
        /// <summary>裁剪开关。</summary>
        public bool CropEnabled = false;
        /// <summary>裁剪左边界（0..1）。</summary>
        public double CropX = 0.0;
        /// <summary>裁剪上边界（0..1）。</summary>
        public double CropY = 0.0;
        /// <summary>裁剪宽度（0..1）。</summary>
        public double CropW = 1.0;
        /// <summary>裁剪高度（0..1）。</summary>
        public double CropH = 1.0;
        /// <summary>输出缩放开关。</summary>
        public bool ResizeEnabled = false;
        /// <summary>目标宽度，0 表示跟随比例。</summary>
        public int ResizeWidth = 0;
        /// <summary>目标高度，0 表示跟随比例。</summary>
        public int ResizeHeight = 0;
        /// <summary>保持宽高比。</summary>
        public bool ResizeKeepAspect = true;
        /// <summary>输出色彩空间。</summary>
        public string ColorSpace = "sRGB";

        // ---------------- 白平衡 ----------------
        /// <summary>色温 2000..12000K。</summary>
        public double Temperature = 6500.0;
        /// <summary>色调 -100..100（正=洋红）。</summary>
        public double Tint = 0.0;
        /// <summary>白平衡开关。</summary>
        public bool WbEnabled = true;
        /// <summary>红通道微调。</summary>
        public double WbShiftR = 0.0;
        /// <summary>绿通道微调。</summary>
        public double WbShiftG = 0.0;
        /// <summary>蓝通道微调。</summary>
        public double WbShiftB = 0.0;

        // ---------------- 明暗 ----------------
        /// <summary>曝光补偿 EV。</summary>
        public double Exposure = 0.0;
        /// <summary>对比度 -100..100。</summary>
        public double Contrast = 0.0;
        /// <summary>高光 -100..100。</summary>
        public double Highlights = 0.0;
        /// <summary>阴影 -100..100。</summary>
        public double Shadows = 0.0;
        /// <summary>白色色阶。</summary>
        public double Whites = 0.0;
        /// <summary>黑色色阶。</summary>
        public double Blacks = 0.0;
        /// <summary>亮度。</summary>
        public double Brightness = 0.0;
        /// <summary>伽马 0.1..3.0。</summary>
        public double Gamma = 1.0;
        /// <summary>输入黑场 0..0.5。</summary>
        public double BlackPoint = 0.0;
        /// <summary>输入白场 0.5..1。</summary>
        public double WhitePoint = 1.0;
        /// <summary>曲线集合。</summary>
        public XuCurveSet Curve = new XuCurveSet();

        // ---------------- 颜色 ----------------
        /// <summary>饱和度。</summary>
        public double Saturation = 0.0;
        /// <summary>自然饱和度。</summary>
        public double Vibrance = 0.0;
        /// <summary>全局色相偏移。</summary>
        public double HueShift = 0.0;
        /// <summary>阴影 RGB 平衡。</summary>
        public double[] ColorBalanceShadow = { 0, 0, 0 };
        /// <summary>中间调 RGB 平衡。</summary>
        public double[] ColorBalanceMid = { 0, 0, 0 };
        /// <summary>高光 RGB 平衡。</summary>
        public double[] ColorBalanceHigh = { 0, 0, 0 };
        /// <summary>分离色调开关。</summary>
        public bool SplitToneEnabled = false;
        /// <summary>阴影色相。</summary>
        public double SplitShadowHue = 220.0;
        /// <summary>阴影饱和。</summary>
        public double SplitShadowSat = 0.0;
        /// <summary>高光色相。</summary>
        public double SplitHighlightHue = 45.0;
        /// <summary>高光饱和。</summary>
        public double SplitHighlightSat = 0.0;
        /// <summary>分离平衡。</summary>
        public double SplitBalance = 0.0;
        /// <summary>八色区 HSL。</summary>
        public XuHslBand[] Hsl = NewHsl();     // 构造时创建八个区

        // ---------------- 细节 ----------------
        /// <summary>清晰度。</summary>
        public double Clarity = 0.0;
        /// <summary>去雾。</summary>
        public double Dehaze = 0.0;
        /// <summary>纹理。</summary>
        public double Texture = 0.0;
        /// <summary>锐化强度。</summary>
        public double SharpenAmount = 0.0;
        /// <summary>锐化半径。</summary>
        public double SharpenRadius = 1.0;
        /// <summary>锐化阈值。</summary>
        public double SharpenThreshold = 0.0;
        /// <summary>亮度降噪。</summary>
        public double DenoiseLuma = 0.0;
        /// <summary>色彩降噪。</summary>
        public double DenoiseChroma = 0.0;

        // ---------------- 胶片 ----------------
        /// <summary>胶片 id。</summary>
        public string FilmStock = "none";
        /// <summary>胶片强度 0..1。</summary>
        public double FilmStrength = 1.0;
        /// <summary>胶片曝光。</summary>
        public double FilmExposure = 0.0;
        /// <summary>自动测光。</summary>
        public bool AutoExposure = false;
        /// <summary>相纸 id。</summary>
        public string PrintStock = "none";
        /// <summary>放大机曝光。</summary>
        public double PrintExposure = 0.0;
        /// <summary>黄滤镜偏移。</summary>
        public double PrintY = 0.0;
        /// <summary>洋红滤镜偏移。</summary>
        public double PrintM = 0.0;
        /// <summary>预闪。</summary>
        public double Preflash = 0.0;
        /// <summary>颗粒开关。</summary>
        public bool GrainEnabled = false;
        /// <summary>颗粒强度。</summary>
        public double GrainAmount = 25.0;
        /// <summary>颗粒大小。</summary>
        public double GrainSize = 1.0;
        /// <summary>颗粒粗糙度。</summary>
        public double GrainRoughness = 50.0;
        /// <summary>彩色颗粒比例。</summary>
        public double GrainColor = 0.0;
        /// <summary>光晕开关。</summary>
        public bool HalationEnabled = false;
        /// <summary>光晕强度。</summary>
        public double HalationAmount = 40.0;
        /// <summary>光晕范围。</summary>
        public double HalationScale = 1.0;
        /// <summary>高光保护。</summary>
        public double HalationProtect = 4.0;
        /// <summary>眩光开关。</summary>
        public bool GlareEnabled = false;
        /// <summary>眩光强度。</summary>
        public double GlareAmount = 20.0;
        /// <summary>眩光阈值。</summary>
        public double GlareThreshold = 70.0;
        /// <summary>柔光镜开关。</summary>
        public bool DiffusionEnabled = false;
        /// <summary>柔光镜类型 0 黑柔 1 白柔 2 珠光。</summary>
        public int DiffusionType = 0;
        /// <summary>柔光强度。</summary>
        public double DiffusionStrength = 35.0;
        /// <summary>对比遮罩开关。</summary>
        public bool ContrastMaskEnabled = false;
        /// <summary>高光扩展。</summary>
        public double ContrastMaskHighlights = 0.0;
        /// <summary>阴影压缩。</summary>
        public double ContrastMaskShadows = 0.0;
        /// <summary>场景宽容度开关。</summary>
        public bool SceneLatitudeEnabled = false;
        /// <summary>高光容纳。</summary>
        public double SceneHighRoom = 0.0;
        /// <summary>阴影容纳。</summary>
        public double SceneShadowRoom = 0.0;
        /// <summary>过渡柔和度。</summary>
        public double SceneRolloff = 2.0;
        /// <summary>镜头柔化。</summary>
        public double LensBlur = 0.0;
        /// <summary>扩展动态范围。</summary>
        public bool EdrEnabled = false;
        /// <summary>暗角开关。</summary>
        public bool VignetteEnabled = false;
        /// <summary>暗角强度。</summary>
        public double VignetteAmount = 0.0;
        /// <summary>暗角中心。</summary>
        public double VignetteMidpoint = 50.0;
        /// <summary>暗角羽化。</summary>
        public double VignetteFeather = 60.0;

        // ---------------- 特效 ----------------
        /// <summary>特效类型。</summary>
        public XuEffectType EffectType = XuEffectType.None;
        /// <summary>特效强度。</summary>
        public double EffectAmount = 50.0;
        /// <summary>模糊半径等。</summary>
        public double EffectRadius = 8.0;
        /// <summary>动感模糊角度。</summary>
        public double EffectAngle = 0.0;
        /// <summary>色调分离级数。</summary>
        public int PosterizeLevels = 8;
        /// <summary>二值化阈值。</summary>
        public int ThresholdValue = 128;
        /// <summary>自适应阈值。</summary>
        public bool ThresholdAdaptive = false;
        /// <summary>Sobel 叠加。</summary>
        public bool SobelOverlay = false;
        /// <summary>像素块大小。</summary>
        public double PixelSize = 12.0;
        /// <summary>双色调暗部颜色（0xAARRGGBB）。</summary>
        public int DuotoneShadow = unchecked((int)0xFF182654);
        /// <summary>双色调亮部颜色。</summary>
        public int DuotoneHighlight = unchecked((int)0xFFF4C678);
        /// <summary>柔光阈值。</summary>
        public double SoftGlowThreshold = 60.0;

        // ---------------- 视觉工具 ----------------
        /// <summary>CV 总开关。</summary>
        public bool CvEnabled = false;
        /// <summary>是否灰度化。</summary>
        public bool CvUseGray = true;
        /// <summary>灰度权重 R。</summary>
        public int GrayWeightR = 1;
        /// <summary>灰度权重 G。</summary>
        public int GrayWeightG = 1;
        /// <summary>灰度权重 B。</summary>
        public int GrayWeightB = 1;
        /// <summary>均值滤波半径。</summary>
        public int MeanRadius = 0;
        /// <summary>CV 伽马。</summary>
        public double CvGamma = 1.0;
        /// <summary>CV 函数变换。</summary>
        public XuToneFunction CvToneFunction = XuToneFunction.Log;
        /// <summary>CV 函数参数。</summary>
        public int CvToneParam = 50;
        /// <summary>人脸检测开关。</summary>
        public bool FaceDetectEnabled = false;
        /// <summary>人脸增强开关。</summary>
        public bool FaceEnhance = false;

        // ---------------- 水印 ----------------
        /// <summary>水印开关。</summary>
        public bool WmEnabled = false;
        /// <summary>文字水印内容。</summary>
        public string WmText = "";
        /// <summary>水印字体。</summary>
        public string WmFontFamily = "Microsoft YaHei";
        /// <summary>字号（短边百分比）。</summary>
        public double WmSize = 4.0;
        /// <summary>水印颜色（0xAARRGGBB）。</summary>
        public int WmColor = unchecked((int)0xD2FFFFFF);
        /// <summary>不透明度 0..100。</summary>
        public double WmOpacity = 70.0;
        /// <summary>水印位置。</summary>
        public XuWatermarkPosition WmPosition = XuWatermarkPosition.BottomRight;
        /// <summary>旋转角度。</summary>
        public double WmRotation = 0.0;
        /// <summary>边距百分比。</summary>
        public double WmMargin = 3.0;
        /// <summary>是否平铺。</summary>
        public bool WmTile = false;
        /// <summary>图片水印路径。</summary>
        public string WmImagePath = "";
        /// <summary>图片水印宽度百分比。</summary>
        public double WmImageScale = 15.0;

        // ---------------- 导出 ----------------
        /// <summary>JPEG 质量。</summary>
        public int ExportQuality = 95;
        /// <summary>默认导出格式。</summary>
        public string ExportFormat = "jpg";
        /// <summary>保留元数据。</summary>
        public bool ExportKeepMetadata = true;
        /// <summary>文件名模板。</summary>
        public string ExportFileNamePattern = "%name%_%film%";

        /// <summary>构造：创建八个色相区实例。</summary>
        public XuParams()
        {
            Hsl = NewHsl();                     // 避免字段初始化和构造重复时为空
        }

        // 内部工具：创建八个空色区。
        private static XuHslBand[] NewHsl()
        {
            XuHslBand[] bands = new XuHslBand[8]; // 八个
            for (int i = 0; i < 8; i++)           // 逐个
                bands[i] = new XuHslBand();        // 新建
            return bands;                          // 返回
        }

        /// <summary>恢复出厂默认（直接新建一份再逐字段拷贝，避免漏字段）。</summary>
        public void Reset()
        {
            XuParams d = new XuParams();           // 默认实例
            CopyFrom(d);                           // 拷贝
        }

        /// <summary>从另一份参数深拷贝。</summary>
        public void CopyFrom(XuParams o)
        {
            QuarterTurns = o.QuarterTurns; Straighten = o.Straighten; FlipH = o.FlipH; FlipV = o.FlipV;
            CropEnabled = o.CropEnabled; CropX = o.CropX; CropY = o.CropY; CropW = o.CropW; CropH = o.CropH;
            ResizeEnabled = o.ResizeEnabled; ResizeWidth = o.ResizeWidth; ResizeHeight = o.ResizeHeight;
            ResizeKeepAspect = o.ResizeKeepAspect; ColorSpace = o.ColorSpace;
            Temperature = o.Temperature; Tint = o.Tint; WbEnabled = o.WbEnabled;
            WbShiftR = o.WbShiftR; WbShiftG = o.WbShiftG; WbShiftB = o.WbShiftB;
            Exposure = o.Exposure; Contrast = o.Contrast; Highlights = o.Highlights; Shadows = o.Shadows;
            Whites = o.Whites; Blacks = o.Blacks; Brightness = o.Brightness; Gamma = o.Gamma;
            BlackPoint = o.BlackPoint; WhitePoint = o.WhitePoint; Curve = o.Curve.Clone();
            Saturation = o.Saturation; Vibrance = o.Vibrance; HueShift = o.HueShift;
            ColorBalanceShadow = (double[])o.ColorBalanceShadow.Clone(); ColorBalanceMid = (double[])o.ColorBalanceMid.Clone();
            ColorBalanceHigh = (double[])o.ColorBalanceHigh.Clone();
            SplitToneEnabled = o.SplitToneEnabled; SplitShadowHue = o.SplitShadowHue; SplitShadowSat = o.SplitShadowSat;
            SplitHighlightHue = o.SplitHighlightHue; SplitHighlightSat = o.SplitHighlightSat; SplitBalance = o.SplitBalance;
            for (int i = 0; i < 8; i++) { Hsl[i].Hue = o.Hsl[i].Hue; Hsl[i].Saturation = o.Hsl[i].Saturation; Hsl[i].Luminance = o.Hsl[i].Luminance; }
            Clarity = o.Clarity; Dehaze = o.Dehaze; Texture = o.Texture;
            SharpenAmount = o.SharpenAmount; SharpenRadius = o.SharpenRadius; SharpenThreshold = o.SharpenThreshold;
            DenoiseLuma = o.DenoiseLuma; DenoiseChroma = o.DenoiseChroma;
            FilmStock = o.FilmStock; FilmStrength = o.FilmStrength; FilmExposure = o.FilmExposure; AutoExposure = o.AutoExposure;
            PrintStock = o.PrintStock; PrintExposure = o.PrintExposure; PrintY = o.PrintY; PrintM = o.PrintM; Preflash = o.Preflash;
            GrainEnabled = o.GrainEnabled; GrainAmount = o.GrainAmount; GrainSize = o.GrainSize;
            GrainRoughness = o.GrainRoughness; GrainColor = o.GrainColor;
            HalationEnabled = o.HalationEnabled; HalationAmount = o.HalationAmount; HalationScale = o.HalationScale; HalationProtect = o.HalationProtect;
            GlareEnabled = o.GlareEnabled; GlareAmount = o.GlareAmount; GlareThreshold = o.GlareThreshold;
            DiffusionEnabled = o.DiffusionEnabled; DiffusionType = o.DiffusionType; DiffusionStrength = o.DiffusionStrength;
            ContrastMaskEnabled = o.ContrastMaskEnabled; ContrastMaskHighlights = o.ContrastMaskHighlights; ContrastMaskShadows = o.ContrastMaskShadows;
            SceneLatitudeEnabled = o.SceneLatitudeEnabled; SceneHighRoom = o.SceneHighRoom; SceneShadowRoom = o.SceneShadowRoom; SceneRolloff = o.SceneRolloff;
            LensBlur = o.LensBlur; EdrEnabled = o.EdrEnabled;
            VignetteEnabled = o.VignetteEnabled; VignetteAmount = o.VignetteAmount; VignetteMidpoint = o.VignetteMidpoint; VignetteFeather = o.VignetteFeather;
            EffectType = o.EffectType; EffectAmount = o.EffectAmount; EffectRadius = o.EffectRadius; EffectAngle = o.EffectAngle;
            PosterizeLevels = o.PosterizeLevels; ThresholdValue = o.ThresholdValue; ThresholdAdaptive = o.ThresholdAdaptive;
            SobelOverlay = o.SobelOverlay; PixelSize = o.PixelSize; DuotoneShadow = o.DuotoneShadow; DuotoneHighlight = o.DuotoneHighlight; SoftGlowThreshold = o.SoftGlowThreshold;
            CvEnabled = o.CvEnabled; CvUseGray = o.CvUseGray; GrayWeightR = o.GrayWeightR; GrayWeightG = o.GrayWeightG; GrayWeightB = o.GrayWeightB;
            MeanRadius = o.MeanRadius; CvGamma = o.CvGamma; CvToneFunction = o.CvToneFunction; CvToneParam = o.CvToneParam;
            FaceDetectEnabled = o.FaceDetectEnabled; FaceEnhance = o.FaceEnhance;
            WmEnabled = o.WmEnabled; WmText = o.WmText; WmFontFamily = o.WmFontFamily; WmSize = o.WmSize; WmColor = o.WmColor;
            WmOpacity = o.WmOpacity; WmPosition = o.WmPosition; WmRotation = o.WmRotation; WmMargin = o.WmMargin; WmTile = o.WmTile;
            WmImagePath = o.WmImagePath; WmImageScale = o.WmImageScale;
            ExportQuality = o.ExportQuality; ExportFormat = o.ExportFormat; ExportKeepMetadata = o.ExportKeepMetadata; ExportFileNamePattern = o.ExportFileNamePattern;
        }

        /// <summary>深拷贝一份参数。</summary>
        public XuParams Clone()
        {
            XuParams p = new XuParams();           // 新实例
            p.CopyFrom(this);                      // 拷贝
            return p;                              // 返回
        }

        /// <summary>参数完全相等（用于跳过无意义渲染）。</summary>
        public bool Equals(XuParams o)
        {
            if (o == null) return false;           // 空不等
            return ToJson().ToJsonString() == o.ToJson().ToJsonString(); // 序列化后比较，简单可靠
        }

        /// <summary>转成 JSON 对象，供预设、设置、撤销使用。</summary>
        public JsonObject ToJson()
        {
            JsonObject o = new JsonObject();       // 结果对象
            o["quarterTurns"] = QuarterTurns; o["straighten"] = Straighten; o["flipH"] = FlipH; o["flipV"] = FlipV;
            o["cropEnabled"] = CropEnabled; o["cropX"] = CropX; o["cropY"] = CropY; o["cropW"] = CropW; o["cropH"] = CropH;
            o["resizeEnabled"] = ResizeEnabled; o["resizeWidth"] = ResizeWidth; o["resizeHeight"] = ResizeHeight;
            o["resizeKeepAspect"] = ResizeKeepAspect; o["colorSpace"] = ColorSpace;
            o["temperature"] = Temperature; o["tint"] = Tint; o["wbEnabled"] = WbEnabled;
            o["wbShiftR"] = WbShiftR; o["wbShiftG"] = WbShiftG; o["wbShiftB"] = WbShiftB;
            o["exposure"] = Exposure; o["contrast"] = Contrast; o["highlights"] = Highlights; o["shadows"] = Shadows;
            o["whites"] = Whites; o["blacks"] = Blacks; o["brightness"] = Brightness; o["gamma"] = Gamma;
            o["blackPoint"] = BlackPoint; o["whitePoint"] = WhitePoint;
            JsonObject c = new JsonObject();       // 曲线对象
            c["enabled"] = Curve.Enabled;          // 开关
            c["rgb"] = CurveToJson(Curve.Rgb); c["red"] = CurveToJson(Curve.Red);
            c["green"] = CurveToJson(Curve.Green); c["blue"] = CurveToJson(Curve.Blue);
            o["curve"] = c;                        // 挂上曲线
            o["saturation"] = Saturation; o["vibrance"] = Vibrance; o["hueShift"] = HueShift;
            o["colorBalanceShadow"] = TripleToJson(ColorBalanceShadow); o["colorBalanceMid"] = TripleToJson(ColorBalanceMid); o["colorBalanceHigh"] = TripleToJson(ColorBalanceHigh);
            o["splitToneEnabled"] = SplitToneEnabled; o["splitShadowHue"] = SplitShadowHue; o["splitShadowSat"] = SplitShadowSat;
            o["splitHighlightHue"] = SplitHighlightHue; o["splitHighlightSat"] = SplitHighlightSat; o["splitBalance"] = SplitBalance;
            JsonArray hsl = new JsonArray();       // 八色区数组
            for (int i = 0; i < 8; i++)            // 遍历
            {
                JsonArray band = new JsonArray();   // 单个区
                band.Add(Hsl[i].Hue); band.Add(Hsl[i].Saturation); band.Add(Hsl[i].Luminance); // 三个值
                hsl.Add(band);                      // 加入
            }
            o["hsl"] = hsl;                        // 挂上
            o["clarity"] = Clarity; o["dehaze"] = Dehaze; o["texture"] = Texture;
            o["sharpenAmount"] = SharpenAmount; o["sharpenRadius"] = SharpenRadius; o["sharpenThreshold"] = SharpenThreshold;
            o["denoiseLuma"] = DenoiseLuma; o["denoiseChroma"] = DenoiseChroma;
            o["filmStock"] = FilmStock; o["filmStrength"] = FilmStrength; o["filmExposure"] = FilmExposure; o["autoExposure"] = AutoExposure;
            o["printStock"] = PrintStock; o["printExposure"] = PrintExposure; o["printY"] = PrintY; o["printM"] = PrintM; o["preflash"] = Preflash;
            o["grainEnabled"] = GrainEnabled; o["grainAmount"] = GrainAmount; o["grainSize"] = GrainSize;
            o["grainRoughness"] = GrainRoughness; o["grainColor"] = GrainColor;
            o["halationEnabled"] = HalationEnabled; o["halationAmount"] = HalationAmount; o["halationScale"] = HalationScale; o["halationProtect"] = HalationProtect;
            o["glareEnabled"] = GlareEnabled; o["glareAmount"] = GlareAmount; o["glareThreshold"] = GlareThreshold;
            o["diffusionEnabled"] = DiffusionEnabled; o["diffusionType"] = DiffusionType; o["diffusionStrength"] = DiffusionStrength;
            o["contrastMaskEnabled"] = ContrastMaskEnabled; o["contrastMaskHighlights"] = ContrastMaskHighlights; o["contrastMaskShadows"] = ContrastMaskShadows;
            o["sceneLatitudeEnabled"] = SceneLatitudeEnabled; o["sceneHighRoom"] = SceneHighRoom; o["sceneShadowRoom"] = SceneShadowRoom; o["sceneRolloff"] = SceneRolloff;
            o["lensBlur"] = LensBlur; o["edrEnabled"] = EdrEnabled;
            o["vignetteEnabled"] = VignetteEnabled; o["vignetteAmount"] = VignetteAmount; o["vignetteMidpoint"] = VignetteMidpoint; o["vignetteFeather"] = VignetteFeather;
            o["effectType"] = (int)EffectType; o["effectAmount"] = EffectAmount; o["effectRadius"] = EffectRadius; o["effectAngle"] = EffectAngle;
            o["posterizeLevels"] = PosterizeLevels; o["thresholdValue"] = ThresholdValue; o["thresholdAdaptive"] = ThresholdAdaptive;
            o["sobelOverlay"] = SobelOverlay; o["pixelSize"] = PixelSize;
            o["duotoneShadow"] = DuotoneShadow; o["duotoneHighlight"] = DuotoneHighlight; o["softGlowThreshold"] = SoftGlowThreshold;
            o["cvEnabled"] = CvEnabled; o["cvUseGray"] = CvUseGray; o["grayWeightR"] = GrayWeightR; o["grayWeightG"] = GrayWeightG; o["grayWeightB"] = GrayWeightB;
            o["meanRadius"] = MeanRadius; o["cvGamma"] = CvGamma; o["cvToneFunction"] = (int)CvToneFunction; o["cvToneParam"] = CvToneParam;
            o["faceDetectEnabled"] = FaceDetectEnabled; o["faceEnhance"] = FaceEnhance;
            o["wmEnabled"] = WmEnabled; o["wmText"] = WmText; o["wmFontFamily"] = WmFontFamily; o["wmSize"] = WmSize;
            o["wmColor"] = WmColor; o["wmOpacity"] = WmOpacity; o["wmPosition"] = (int)WmPosition; o["wmRotation"] = WmRotation;
            o["wmMargin"] = WmMargin; o["wmTile"] = WmTile; o["wmImagePath"] = WmImagePath; o["wmImageScale"] = WmImageScale;
            o["exportQuality"] = ExportQuality; o["exportFormat"] = ExportFormat;
            o["exportKeepMetadata"] = ExportKeepMetadata; o["exportFileNamePattern"] = ExportFileNamePattern;
            return o;                              // 返回
        }

        // 内部工具：曲线转 JSON 数组。
        private static JsonArray CurveToJson(List<XuCurvePoint> pts)
        {
            JsonArray a = new JsonArray();         // 数组
            foreach (XuCurvePoint p in pts)        // 遍历点
            {
                JsonObject item = new JsonObject();// 单点对象
                item["x"] = p.X; item["y"] = p.Y;  // 写坐标
                a.Add(item);                       // 加入
            }
            return a;                              // 返回
        }

        // 内部工具：三元数组转 JSON。
        private static JsonArray TripleToJson(double[] v)
        {
            return new JsonArray { v[0], v[1], v[2] }; // 直接构造
        }

        /// <summary>从 JSON 读取；缺失字段保持默认值，保证向后兼容。</summary>
        public void FromJson(JsonObject o)
        {
            if (o == null) return;                 // 空对象直接返回
            // 一组小工具，读不到就保持默认；徐某用局部函数避免到处写类型判断。
            double D(string k, double def) => o.ContainsKey(k) && o[k] != null ? o[k].GetValue<double>() : def;
            int I(string k, int def) => o.ContainsKey(k) && o[k] != null ? o[k].GetValue<int>() : def;
            bool B(string k, bool def) => o.ContainsKey(k) && o[k] != null ? o[k].GetValue<bool>() : def;
            string S(string k, string def) => o.ContainsKey(k) && o[k] != null ? o[k].GetValue<string>() : def;
            double[] T(string k, double[] def)             // 三元组读取
            {
                if (!o.ContainsKey(k) || o[k] is not JsonArray a || a.Count < 3) return def; // 非数组返回默认
                return new[] { a[0].GetValue<double>(), a[1].GetValue<double>(), a[2].GetValue<double>() }; // 三个值
            }
            QuarterTurns = I("quarterTurns", QuarterTurns); Straighten = D("straighten", Straighten);
            FlipH = B("flipH", FlipH); FlipV = B("flipV", FlipV);
            CropEnabled = B("cropEnabled", CropEnabled); CropX = D("cropX", CropX); CropY = D("cropY", CropY);
            CropW = D("cropW", CropW); CropH = D("cropH", CropH);
            ResizeEnabled = B("resizeEnabled", ResizeEnabled); ResizeWidth = I("resizeWidth", ResizeWidth);
            ResizeHeight = I("resizeHeight", ResizeHeight); ResizeKeepAspect = B("resizeKeepAspect", ResizeKeepAspect);
            ColorSpace = S("colorSpace", ColorSpace);
            Temperature = D("temperature", Temperature); Tint = D("tint", Tint); WbEnabled = B("wbEnabled", WbEnabled);
            WbShiftR = D("wbShiftR", WbShiftR); WbShiftG = D("wbShiftG", WbShiftG); WbShiftB = D("wbShiftB", WbShiftB);
            Exposure = D("exposure", Exposure); Contrast = D("contrast", Contrast); Highlights = D("highlights", Highlights);
            Shadows = D("shadows", Shadows); Whites = D("whites", Whites); Blacks = D("blacks", Blacks);
            Brightness = D("brightness", Brightness); Gamma = D("gamma", Gamma);
            BlackPoint = D("blackPoint", BlackPoint); WhitePoint = D("whitePoint", WhitePoint);
            if (o.ContainsKey("curve") && o["curve"] is JsonObject co) // 曲线
            {
                Curve.Enabled = B("enabled", Curve.Enabled); // 注意这里的 B 作用于参数对象，下面单独处理曲线对象
                Curve.Enabled = co.ContainsKey("enabled") && co["enabled"] != null ? co["enabled"].GetValue<bool>() : Curve.Enabled;
                Curve.Rgb = ReadCurve(co["rgb"], Curve.Rgb); Curve.Red = ReadCurve(co["red"], Curve.Red);
                Curve.Green = ReadCurve(co["green"], Curve.Green); Curve.Blue = ReadCurve(co["blue"], Curve.Blue);
            }
            Saturation = D("saturation", Saturation); Vibrance = D("vibrance", Vibrance); HueShift = D("hueShift", HueShift);
            ColorBalanceShadow = T("colorBalanceShadow", ColorBalanceShadow); ColorBalanceMid = T("colorBalanceMid", ColorBalanceMid);
            ColorBalanceHigh = T("colorBalanceHigh", ColorBalanceHigh);
            SplitToneEnabled = B("splitToneEnabled", SplitToneEnabled); SplitShadowHue = D("splitShadowHue", SplitShadowHue);
            SplitShadowSat = D("splitShadowSat", SplitShadowSat); SplitHighlightHue = D("splitHighlightHue", SplitHighlightHue);
            SplitHighlightSat = D("splitHighlightSat", SplitHighlightSat); SplitBalance = D("splitBalance", SplitBalance);
            if (o.ContainsKey("hsl") && o["hsl"] is JsonArray ha) // 八色区
                for (int i = 0; i < 8 && i < ha.Count; i++)       // 逐个读
                    if (ha[i] is JsonArray band && band.Count >= 3) // 至少三个值
                    {
                        Hsl[i].Hue = band[0].GetValue<double>(); Hsl[i].Saturation = band[1].GetValue<double>(); Hsl[i].Luminance = band[2].GetValue<double>();
                    }
            Clarity = D("clarity", Clarity); Dehaze = D("dehaze", Dehaze); Texture = D("texture", Texture);
            SharpenAmount = D("sharpenAmount", SharpenAmount); SharpenRadius = D("sharpenRadius", SharpenRadius);
            SharpenThreshold = D("sharpenThreshold", SharpenThreshold);
            DenoiseLuma = D("denoiseLuma", DenoiseLuma); DenoiseChroma = D("denoiseChroma", DenoiseChroma);
            FilmStock = S("filmStock", FilmStock); FilmStrength = D("filmStrength", FilmStrength);
            FilmExposure = D("filmExposure", FilmExposure); AutoExposure = B("autoExposure", AutoExposure);
            PrintStock = S("printStock", PrintStock); PrintExposure = D("printExposure", PrintExposure);
            PrintY = D("printY", PrintY); PrintM = D("printM", PrintM); Preflash = D("preflash", Preflash);
            GrainEnabled = B("grainEnabled", GrainEnabled); GrainAmount = D("grainAmount", GrainAmount);
            GrainSize = D("grainSize", GrainSize); GrainRoughness = D("grainRoughness", GrainRoughness); GrainColor = D("grainColor", GrainColor);
            HalationEnabled = B("halationEnabled", HalationEnabled); HalationAmount = D("halationAmount", HalationAmount);
            HalationScale = D("halationScale", HalationScale); HalationProtect = D("halationProtect", HalationProtect);
            GlareEnabled = B("glareEnabled", GlareEnabled); GlareAmount = D("glareAmount", GlareAmount); GlareThreshold = D("glareThreshold", GlareThreshold);
            DiffusionEnabled = B("diffusionEnabled", DiffusionEnabled); DiffusionType = I("diffusionType", DiffusionType); DiffusionStrength = D("diffusionStrength", DiffusionStrength);
            ContrastMaskEnabled = B("contrastMaskEnabled", ContrastMaskEnabled); ContrastMaskHighlights = D("contrastMaskHighlights", ContrastMaskHighlights);
            ContrastMaskShadows = D("contrastMaskShadows", ContrastMaskShadows);
            SceneLatitudeEnabled = B("sceneLatitudeEnabled", SceneLatitudeEnabled); SceneHighRoom = D("sceneHighRoom", SceneHighRoom);
            SceneShadowRoom = D("sceneShadowRoom", SceneShadowRoom); SceneRolloff = D("sceneRolloff", SceneRolloff);
            LensBlur = D("lensBlur", LensBlur); EdrEnabled = B("edrEnabled", EdrEnabled);
            VignetteEnabled = B("vignetteEnabled", VignetteEnabled); VignetteAmount = D("vignetteAmount", VignetteAmount);
            VignetteMidpoint = D("vignetteMidpoint", VignetteMidpoint); VignetteFeather = D("vignetteFeather", VignetteFeather);
            EffectType = (XuEffectType)I("effectType", (int)EffectType); EffectAmount = D("effectAmount", EffectAmount);
            EffectRadius = D("effectRadius", EffectRadius); EffectAngle = D("effectAngle", EffectAngle);
            PosterizeLevels = I("posterizeLevels", PosterizeLevels); ThresholdValue = I("thresholdValue", ThresholdValue);
            ThresholdAdaptive = B("thresholdAdaptive", ThresholdAdaptive); SobelOverlay = B("sobelOverlay", SobelOverlay);
            PixelSize = D("pixelSize", PixelSize); DuotoneShadow = I("duotoneShadow", DuotoneShadow);
            DuotoneHighlight = I("duotoneHighlight", DuotoneHighlight); SoftGlowThreshold = D("softGlowThreshold", SoftGlowThreshold);
            CvEnabled = B("cvEnabled", CvEnabled); CvUseGray = B("cvUseGray", CvUseGray);
            GrayWeightR = I("grayWeightR", GrayWeightR); GrayWeightG = I("grayWeightG", GrayWeightG); GrayWeightB = I("grayWeightB", GrayWeightB);
            MeanRadius = I("meanRadius", MeanRadius); CvGamma = D("cvGamma", CvGamma);
            CvToneFunction = (XuToneFunction)I("cvToneFunction", (int)CvToneFunction); CvToneParam = I("cvToneParam", CvToneParam);
            FaceDetectEnabled = B("faceDetectEnabled", FaceDetectEnabled); FaceEnhance = B("faceEnhance", FaceEnhance);
            WmEnabled = B("wmEnabled", WmEnabled); WmText = S("wmText", WmText); WmFontFamily = S("wmFontFamily", WmFontFamily);
            WmSize = D("wmSize", WmSize); WmColor = I("wmColor", WmColor); WmOpacity = D("wmOpacity", WmOpacity);
            WmPosition = (XuWatermarkPosition)I("wmPosition", (int)WmPosition); WmRotation = D("wmRotation", WmRotation);
            WmMargin = D("wmMargin", WmMargin); WmTile = B("wmTile", WmTile); WmImagePath = S("wmImagePath", WmImagePath);
            WmImageScale = D("wmImageScale", WmImageScale);
            ExportQuality = I("exportQuality", ExportQuality); ExportFormat = S("exportFormat", ExportFormat);
            ExportKeepMetadata = B("exportKeepMetadata", ExportKeepMetadata); ExportFileNamePattern = S("exportFileNamePattern", ExportFileNamePattern);
        }

        // 内部工具：读取曲线数组。
        private static List<XuCurvePoint> ReadCurve(JsonNode n, List<XuCurvePoint> fallback)
        {
            if (n is not JsonArray a || a.Count < 2) return fallback; // 非法返回默认
            List<XuCurvePoint> pts = new List<XuCurvePoint>();        // 结果
            foreach (JsonNode item in a)                              // 遍历
            {
                if (item is JsonObject p && p.ContainsKey("x") && p.ContainsKey("y")) // 合法点
                    pts.Add(new XuCurvePoint(p["x"].GetValue<double>(), p["y"].GetValue<double>())); // 加入
            }
            return pts.Count >= 2 ? pts : fallback;                   // 至少两点
        }

        // ---------------- 曲线数学（徐某从原作逐个搬来） ----------------

        /// <summary>规范化曲线：钳制、按 X 排序、去掉重复点、不足两点则退回线性。</summary>
        public static void NormalizeCurve(List<XuCurvePoint> pts)
        {
            if (pts == null || pts.Count < 2)            // 点太少
            {
                pts.Clear();                            // 清空
                pts.Add(new XuCurvePoint(0, 0));        // 起点
                pts.Add(new XuCurvePoint(1, 1));        // 终点
                return;                                 // 结束
            }
            foreach (XuCurvePoint p in pts)             // 钳制每个点
            {
                p.X = XuMath.Clamp(p.X, 0, 1);          // 横坐标
                p.Y = XuMath.Clamp(p.Y, 0, 1);          // 纵坐标
            }
            pts.Sort((a, b) => a.X.CompareTo(b.X));     // 按 X 升序
            List<XuCurvePoint> filtered = new List<XuCurvePoint>(); // 去重结果
            foreach (XuCurvePoint p in pts)             // 遍历
                if (filtered.Count == 0 || Math.Abs(p.X - filtered[filtered.Count - 1].X) > 1e-4) // 不重复
                    filtered.Add(p);                    // 保留
            if (filtered.Count < 2)                     // 过滤后不足
            {
                filtered.Clear();                       // 清空
                filtered.Add(new XuCurvePoint(0, 0));   // 线性端点
                filtered.Add(new XuCurvePoint(1, 1));   // 线性端点
            }
            pts.Clear();                                // 写回
            pts.AddRange(filtered);                     // 写回
        }

        /// <summary>Fritsch-Carlson 单调三次 Hermite 求值，保证不过冲。</summary>
        public static double SampleCurve(List<XuCurvePoint> points, double x)
        {
            List<XuCurvePoint> pts = new List<XuCurvePoint>(); // 复制
            foreach (XuCurvePoint p in points) pts.Add(new XuCurvePoint(p.X, p.Y)); // 深拷贝
            NormalizeCurve(pts);                        // 规范化
            return MonotoneCurve(pts, XuMath.Clamp(x, 0, 1)); // 求值
        }

        // 内部：真正的 Hermite 插值。
        private static double MonotoneCurve(List<XuCurvePoint> pts, double x)
        {
            int n = pts.Count;                          // 点数
            if (n == 0) return x;                       // 恒等
            if (n == 1) return pts[0].Y;                // 单点
            if (x <= pts[0].X) return pts[0].Y;         // 左外
            if (x >= pts[n - 1].X) return pts[n - 1].Y; // 右外
            int i = 0;                                  // 区间索引
            while (i < n - 2 && x > pts[i + 1].X) i++;  // 找区间
            double x0 = pts[i].X, x1 = pts[i + 1].X;    // 区间端点
            double y0 = pts[i].Y, y1 = pts[i + 1].Y;    // 区间端点
            double h = Math.Max(1e-6, x1 - x0);         // 宽度防零除
            double t = (x - x0) / h;                    // 归一化位置
            double d0 = i > 0 ? (y0 - pts[i - 1].Y) / Math.Max(1e-6, x0 - pts[i - 1].X) : (y1 - y0) / h; // 左切线
            double d1 = i + 2 < n ? (pts[i + 2].Y - y1) / Math.Max(1e-6, pts[i + 2].X - x1) : (y1 - y0) / h; // 右切线
            double slope = (y1 - y0) / h;               // 平均斜率
            double m0 = d0 * slope <= 0 ? 0 : d0;       // 限制切线，防过冲
            double m1 = d1 * slope <= 0 ? 0 : d1;       // 限制切线，防过冲
            double t2 = t * t;                          // t²
            double t3 = t2 * t;                         // t³
            double h00 = 2 * t3 - 3 * t2 + 1;           // Hermite 基函数
            double h10 = t3 - 2 * t2 + t;               // Hermite 基函数
            double h01 = -2 * t3 + 3 * t2;              // Hermite 基函数
            double h11 = t3 - t2;                       // Hermite 基函数
            double value = h00 * y0 + h10 * h * m0 + h01 * y1 + h11 * h * m1; // 求值
            return XuMath.Clamp(value, 0, 1);           // 钳制输出
        }

        /// <summary>把曲线展开成 256 项 LUT。</summary>
        public static int[] BuildCurveLut(List<XuCurvePoint> points)
        {
            int[] lut = new int[256];                   // 结果
            for (int i = 0; i < 256; i++)               // 逐级
                lut[i] = (int)Math.Round(XuMath.Clamp(SampleCurve(points, i / 255.0), 0, 1) * 255.0); // 采样
            return lut;                                 // 返回
        }
    }
}
