# -*- coding: utf-8 -*-
# =============================================================================
# xu_params.rb —— 全部可调参数、JSON、曲线数学、界面控件描述
# 作者：徐某
# 说明：界面只改参数，引擎只读参数；撤销、预设、批量、保存都只操作这一份表。
#       徐某把字段按页签顺序排列，字段名沿用 C# 版的驼峰命名，JSON 可原样互通。
#       本文件后半段是“界面描述表”（SCHEMA），Ruby 生成，网页端据此搭出 10 个页签，
#       这样参数、标签、范围只写一遍，不会出现“文档有、界面没有”的漏项。
# =============================================================================

require 'json' # 徐某写下这一行：JSON 读写，预设与设置都要用
require_relative 'xu_math' # 徐某写下这一行：钳制与取通道

class XuCurvePoint # 徐某写下这一行：曲线上的一个控制点
  attr_accessor :x, :y # 徐某写下这一行：输入、输出都归一化到 0..1
  def initialize(x = 0.0, y = 0.0)
    # 徐某写下这一行：构造
    @x = x.to_f # 徐某写下这一行：横坐标
    @y = y.to_f # 徐某写下这一行：纵坐标
  end

  # 徐某写下这一行：结束构造
  def clone # 徐某写下这一行：深拷贝
    XuCurvePoint.new(@x, @y) # 徐某写下这一行：新对象
  end

  # 徐某写下这一行：结束复制
  def to_h # 徐某写下这一行：序列化
    { 'x' => @x, 'y' => @y } # 徐某写下这一行：两个键
  end

  # 徐某写下这一行：结束序列化
  def self.from_h(h)
    # 徐某写下这一行：从字典还原
    XuCurvePoint.new((h['x'] || 0).to_f, (h['y'] || 0).to_f) # 徐某写下这一行：坏数据给 0
  end

  # 徐某写下这一行：结束还原
end

# 徐某写下这一行：结束曲线点

class XuCurveSet # 徐某写下这一行：RGB 主曲线 + 三通道曲线
  attr_accessor :enabled, :rgb, :red, :green, :blue # 徐某写下这一行：四条曲线与总开关
  def initialize # 徐某写下这一行：构造
    @enabled = false # 徐某写下这一行：默认关闭
    @rgb = self.class.linear # 徐某写下这一行：主曲线
    @red = self.class.linear # 徐某写下这一行：红
    @green = self.class.linear # 徐某写下这一行：绿
    @blue = self.class.linear # 徐某写下这一行：蓝
  end

  # 徐某写下这一行：结束构造
  def self.linear # 徐某写下这一行：恒等曲线
    [XuCurvePoint.new(0, 0), XuCurvePoint.new(1, 1)] # 徐某写下这一行：两个端点
  end

  # 徐某写下这一行：结束恒等曲线
  def reset # 徐某写下这一行：四条都复位
    @rgb = self.class.linear # 徐某写下这一行：主
    @red = self.class.linear # 徐某写下这一行：红
    @green = self.class.linear # 徐某写下这一行：绿
    @blue = self.class.linear # 徐某写下这一行：蓝
  end

  # 徐某写下这一行：结束复位
  def clone # 徐某写下这一行：深拷贝
    c = XuCurveSet.new # 徐某写下这一行：新对象
    c.enabled = @enabled # 徐某写下这一行：开关
    c.rgb = @rgb.map(&:clone) # 徐某写下这一行：主曲线
    c.red = @red.map(&:clone) # 徐某写下这一行：红
    c.green = @green.map(&:clone) # 徐某写下这一行：绿
    c.blue = @blue.map(&:clone) # 徐某写下这一行：蓝
    c # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束复制
  def to_h # 徐某写下这一行：序列化
    { 'enabled' => @enabled, 'rgb' => @rgb.map(&:to_h), 'red' => @red.map(&:to_h), 'green' => @green.map(&:to_h), 'blue' => @blue.map(&:to_h) } # 徐某写下这一行：完整结构
  end

  # 徐某写下这一行：结束序列化
  def from_h(h)
    # 徐某写下这一行：从字典读取
    return unless h.is_a?(Hash) # 徐某写下这一行：非字典不理
    @enabled = !!h['enabled'] # 徐某写下这一行：开关
    @rgb = self.class.read_list(h['rgb'], @rgb) # 徐某写下这一行：主曲线
    @red = self.class.read_list(h['red'], @red) # 徐某写下这一行：红
    @green = self.class.read_list(h['green'], @green) # 徐某写下这一行：绿
    @blue = self.class.read_list(h['blue'], @blue) # 徐某写下这一行：蓝
  end

  # 徐某写下这一行：结束读取
  def self.read_list(raw, fallback)
    # 徐某写下这一行：读一组点
    return fallback unless raw.is_a?(Array) && raw.length >= 2 # 徐某写下这一行：至少两点
    pts = raw.select { |p| p.is_a?(Hash) }.map { |p| XuCurvePoint.from_h(p) } # 徐某写下这一行：逐点
    pts.length >= 2 ? pts : fallback # 徐某写下这一行：不够就兜底
  end

  # 徐某写下这一行：结束读点
end

# 徐某写下这一行：结束曲线组

class XuHslBand # 徐某写下这一行：单个色相区的 HSL 调整
  attr_accessor :hue, :saturation, :luminance # 徐某写下这一行：三个量
  def initialize # 徐某写下这一行：构造
    @hue = 0.0 # 徐某写下这一行：色相
    @saturation = 0.0 # 徐某写下这一行：饱和
    @luminance = 0.0 # 徐某写下这一行：明度
  end

  # 徐某写下这一行：结束构造
  def clone # 徐某写下这一行：深拷贝
    b = XuHslBand.new # 徐某写下这一行：新对象
    b.hue = @hue # 徐某写下这一行：复制
    b.saturation = @saturation # 徐某写下这一行：复制
    b.luminance = @luminance # 徐某写下这一行：复制
    b # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束复制
end

# 徐某写下这一行：结束 HSL 色区

EFFECT_NAMES = ['无', '高斯模糊', '动感模糊', '径向模糊', '像素化', '色调分离', '伪彩色', 'Sobel 边缘', '二值化', '浮雕', '柔光', '双色调', '素描', '反色'].freeze # 徐某写下这一行：特效 0..13
TONE_FUNCTION_NAMES = ['对数变换', '反色', '分段线性拉伸', '色调分离', '伪彩色'].freeze # 徐某写下这一行：视觉页函数
WM_POSITION_NAMES = ['左上', '上中', '右上', '左中', '正中', '右中', '左下', '下中', '右下'].freeze # 徐某写下这一行：九宫格
COLOR_SPACES = %w[sRGB AdobeRGB ProPhoto DisplayP3 Rec2020].freeze # 徐某写下这一行：输出色彩空间
BAND_NAMES = %w[红 橙 黄 绿 青 蓝 紫 洋红].freeze # 徐某写下这一行：HSL 八色区名称

class XuParams # 徐某写下这一行：主参数表
  attr_accessor :quarterTurns, :straighten, :flipH, :flipV, :cropEnabled, :cropX, :cropY, :cropW, :cropH, # 徐某写下这一行：几何
                :resizeEnabled, :resizeWidth, :resizeHeight, :resizeKeepAspect, :colorSpace, # 徐某写下这一行：缩放与色彩空间
                :temperature, :tint, :wbEnabled, :wbShiftR, :wbShiftG, :wbShiftB, # 徐某写下这一行：白平衡
                :exposure, :contrast, :highlights, :shadows, :whites, :blacks, :brightness, :gamma, # 徐某写下这一行：明暗
                :blackPoint, :whitePoint, :curve, # 徐某写下这一行：黑白场与曲线
                :saturation, :vibrance, :hueShift, :colorBalanceShadow, :colorBalanceMid, :colorBalanceHigh, # 徐某写下这一行：颜色
                :splitToneEnabled, :splitShadowHue, :splitShadowSat, :splitHighlightHue, :splitHighlightSat, # 徐某写下这一行：分离色调
                :splitBalance, :hsl, # 徐某写下这一行：平衡与 HSL
                :clarity, :dehaze, :texture, :sharpenAmount, :sharpenRadius, :sharpenThreshold, # 徐某写下这一行：细节
                :denoiseLuma, :denoiseChroma, # 徐某写下这一行：降噪
                :filmStock, :filmStrength, :filmExposure, :autoExposure, :printStock, :printExposure, # 徐某写下这一行：胶片
                :printY, :printM, :preflash, :edrEnabled, # 徐某写下这一行：滤镜与 EDR
                :grainEnabled, :grainAmount, :grainSize, :grainRoughness, :grainColor, # 徐某写下这一行：颗粒
                :halationEnabled, :halationAmount, :halationScale, :halationProtect, # 徐某写下这一行：光晕
                :glareEnabled, :glareAmount, :glareThreshold, # 徐某写下这一行：眩光
                :diffusionEnabled, :diffusionType, :diffusionStrength, # 徐某写下这一行：柔光镜
                :contrastMaskEnabled, :contrastMaskHighlights, :contrastMaskShadows, # 徐某写下这一行：对比遮罩
                :sceneLatitudeEnabled, :sceneHighRoom, :sceneShadowRoom, :sceneRolloff, # 徐某写下这一行：场景宽容度
                :lensBlur, :vignetteEnabled, :vignetteAmount, :vignetteMidpoint, :vignetteFeather, # 徐某写下这一行：镜头柔化与暗角
                :effectType, :effectAmount, :effectRadius, :effectAngle, :posterizeLevels, # 徐某写下这一行：特效
                :thresholdValue, :thresholdAdaptive, :sobelOverlay, :pixelSize, :duotoneShadow, # 徐某写下这一行：特效
                :duotoneHighlight, :softGlowThreshold, # 徐某写下这一行：柔光阈值
                :cvEnabled, :cvUseGray, :grayWeightR, :grayWeightG, :grayWeightB, :meanRadius, # 徐某写下这一行：视觉
                :cvGamma, :cvToneFunction, :cvToneParam, :faceDetectEnabled, :faceEnhance, # 徐某写下这一行：视觉
                :wmEnabled, :wmText, :wmFontFamily, :wmSize, :wmColor, :wmOpacity, :wmPosition, # 徐某写下这一行：水印
                :wmRotation, :wmMargin, :wmTile, :wmImagePath, :wmImageScale, # 徐某写下这一行：水印
                :exportQuality, :exportFormat, :exportKeepMetadata, :exportFileNamePattern # 徐某写下这一行：导出

  def initialize # 徐某写下这一行：构造，全部字段给默认值
    @quarterTurns = 0 # 徐某写下这一行：90 度次数
    @straighten = 0.0 # 徐某写下这一行：任意角校正
    @flipH = false # 徐某写下这一行：水平翻转
    @flipV = false # 徐某写下这一行：垂直翻转
    @cropEnabled = false # 徐某写下这一行：裁剪开关
    @cropX = 0.0 # 徐某写下这一行：裁剪左
    @cropY = 0.0 # 徐某写下这一行：裁剪上
    @cropW = 1.0 # 徐某写下这一行：裁剪宽
    @cropH = 1.0 # 徐某写下这一行：裁剪高
    @resizeEnabled = false # 徐某写下这一行：输出缩放
    @resizeWidth = 0 # 徐某写下这一行：目标宽
    @resizeHeight = 0 # 徐某写下这一行：目标高
    @resizeKeepAspect = true # 徐某写下这一行：保持比例
    @colorSpace = 'sRGB' # 徐某写下这一行：色彩空间
    @temperature = 6500.0 # 徐某写下这一行：色温
    @tint = 0.0 # 徐某写下这一行：色调
    @wbEnabled = true # 徐某写下这一行：白平衡开关
    @wbShiftR = 0.0 # 徐某写下这一行：红微调
    @wbShiftG = 0.0 # 徐某写下这一行：绿微调
    @wbShiftB = 0.0 # 徐某写下这一行：蓝微调
    @exposure = 0.0 # 徐某写下这一行：曝光
    @contrast = 0.0 # 徐某写下这一行：对比
    @highlights = 0.0 # 徐某写下这一行：高光
    @shadows = 0.0 # 徐某写下这一行：阴影
    @whites = 0.0 # 徐某写下这一行：白色色阶
    @blacks = 0.0 # 徐某写下这一行：黑色色阶
    @brightness = 0.0 # 徐某写下这一行：亮度
    @gamma = 1.0 # 徐某写下这一行：伽马
    @blackPoint = 0.0 # 徐某写下这一行：输入黑场
    @whitePoint = 1.0 # 徐某写下这一行：输入白场
    @curve = XuCurveSet.new # 徐某写下这一行：曲线组
    @saturation = 0.0 # 徐某写下这一行：饱和
    @vibrance = 0.0 # 徐某写下这一行：自然饱和
    @hueShift = 0.0 # 徐某写下这一行：色相偏移
    @colorBalanceShadow = [0.0, 0.0, 0.0] # 徐某写下这一行：阴影平衡
    @colorBalanceMid = [0.0, 0.0, 0.0] # 徐某写下这一行：中间调
    @colorBalanceHigh = [0.0, 0.0, 0.0] # 徐某写下这一行：高光
    @splitToneEnabled = false # 徐某写下这一行：分离色调
    @splitShadowHue = 220.0 # 徐某写下这一行：阴影色相
    @splitShadowSat = 0.0 # 徐某写下这一行：阴影饱和
    @splitHighlightHue = 45.0 # 徐某写下这一行：高光色相
    @splitHighlightSat = 0.0 # 徐某写下这一行：高光饱和
    @splitBalance = 0.0 # 徐某写下这一行：平衡
    @hsl = Array.new(8) { XuHslBand.new } # 徐某写下这一行：八色区
    @clarity = 0.0 # 徐某写下这一行：清晰度
    @dehaze = 0.0 # 徐某写下这一行：去雾
    @texture = 0.0 # 徐某写下这一行：纹理
    @sharpenAmount = 0.0 # 徐某写下这一行：锐化强度
    @sharpenRadius = 1.0 # 徐某写下这一行：锐化半径
    @sharpenThreshold = 0.0 # 徐某写下这一行：锐化阈值
    @denoiseLuma = 0.0 # 徐某写下这一行：亮度降噪
    @denoiseChroma = 0.0 # 徐某写下这一行：色彩降噪
    @filmStock = 'none' # 徐某写下这一行：胶片 id
    @filmStrength = 1.0 # 徐某写下这一行：胶片强度
    @filmExposure = 0.0 # 徐某写下这一行：胶片曝光
    @autoExposure = false # 徐某写下这一行：自动测光
    @printStock = 'none' # 徐某写下这一行：相纸 id
    @printExposure = 0.0 # 徐某写下这一行：放大曝光
    @printY = 0.0 # 徐某写下这一行：黄滤镜
    @printM = 0.0 # 徐某写下这一行：洋红滤镜
    @preflash = 0.0 # 徐某写下这一行：预闪
    @edrEnabled = false # 徐某写下这一行：EDR
    @grainEnabled = false # 徐某写下这一行：颗粒开关
    @grainAmount = 25.0 # 徐某写下这一行：颗粒强度
    @grainSize = 1.0 # 徐某写下这一行：颗粒大小
    @grainRoughness = 50.0 # 徐某写下这一行：颗粒粗糙度
    @grainColor = 0.0 # 徐某写下这一行：彩色颗粒
    @halationEnabled = false # 徐某写下这一行：光晕开关
    @halationAmount = 40.0 # 徐某写下这一行：光晕强度
    @halationScale = 1.0 # 徐某写下这一行：光晕范围
    @halationProtect = 4.0 # 徐某写下这一行：高光保护
    @glareEnabled = false # 徐某写下这一行：眩光开关
    @glareAmount = 20.0 # 徐某写下这一行：眩光强度
    @glareThreshold = 70.0 # 徐某写下这一行：眩光阈值
    @diffusionEnabled = false # 徐某写下这一行：柔光镜开关
    @diffusionType = 0 # 徐某写下这一行：柔光类型
    @diffusionStrength = 35.0 # 徐某写下这一行：柔光强度
    @contrastMaskEnabled = false # 徐某写下这一行：对比遮罩
    @contrastMaskHighlights = 0.0 # 徐某写下这一行：高光扩展
    @contrastMaskShadows = 0.0 # 徐某写下这一行：阴影压缩
    @sceneLatitudeEnabled = false # 徐某写下这一行：宽容度开关
    @sceneHighRoom = 0.0 # 徐某写下这一行：高光容纳
    @sceneShadowRoom = 0.0 # 徐某写下这一行：阴影容纳
    @sceneRolloff = 2.0 # 徐某写下这一行：过渡柔和
    @lensBlur = 0.0 # 徐某写下这一行：镜头柔化
    @vignetteEnabled = false # 徐某写下这一行：暗角开关
    @vignetteAmount = 0.0 # 徐某写下这一行：暗角强度
    @vignetteMidpoint = 50.0 # 徐某写下这一行：暗角中心
    @vignetteFeather = 60.0 # 徐某写下这一行：暗角羽化
    @effectType = 0 # 徐某写下这一行：特效类型
    @effectAmount = 50.0 # 徐某写下这一行：特效强度
    @effectRadius = 8.0 # 徐某写下这一行：特效半径
    @effectAngle = 0.0 # 徐某写下这一行：特效角度
    @posterizeLevels = 8 # 徐某写下这一行：色调分离级数
    @thresholdValue = 128 # 徐某写下这一行：二值化阈值
    @thresholdAdaptive = false # 徐某写下这一行：自适应阈值
    @sobelOverlay = false # 徐某写下这一行：Sobel 叠加
    @pixelSize = 12.0 # 徐某写下这一行：像素块
    @duotoneShadow = 0xFF182654 # 徐某写下这一行：双色调暗部
    @duotoneHighlight = 0xFFF4C678 # 徐某写下这一行：双色调亮部
    @softGlowThreshold = 60.0 # 徐某写下这一行：柔光阈值
    @cvEnabled = false # 徐某写下这一行：CV 开关
    @cvUseGray = true # 徐某写下这一行：先灰度
    @grayWeightR = 1 # 徐某写下这一行：灰度权重
    @grayWeightG = 1 # 徐某写下这一行：灰度权重
    @grayWeightB = 1 # 徐某写下这一行：灰度权重
    @meanRadius = 0 # 徐某写下这一行：均值半径
    @cvGamma = 1.0 # 徐某写下这一行：CV 伽马
    @cvToneFunction = 0 # 徐某写下这一行：函数变换
    @cvToneParam = 50 # 徐某写下这一行：函数参数
    @faceDetectEnabled = false # 徐某写下这一行：人脸检测
    @faceEnhance = false # 徐某写下这一行：人脸增强
    @wmEnabled = false # 徐某写下这一行：水印开关
    @wmText = '' # 徐某写下这一行：水印文字
    @wmFontFamily = 'Microsoft YaHei' # 徐某写下这一行：字体
    @wmSize = 4.0 # 徐某写下这一行：字号
    @wmColor = 0xD2FFFFFF # 徐某写下这一行：颜色 ARGB
    @wmOpacity = 70.0 # 徐某写下这一行：不透明度
    @wmPosition = 8 # 徐某写下这一行：位置
    @wmRotation = 0.0 # 徐某写下这一行：旋转
    @wmMargin = 3.0 # 徐某写下这一行：边距
    @wmTile = false # 徐某写下这一行：平铺
    @wmImagePath = '' # 徐某写下这一行：图片水印
    @wmImageScale = 15.0 # 徐某写下这一行：图片比例
    @exportQuality = 95 # 徐某写下这一行：导出质量
    @exportFormat = 'jpg' # 徐某写下这一行：导出格式
    @exportKeepMetadata = true # 徐某写下这一行：保留元数据
    @exportFileNamePattern = '%name%_%film%' # 徐某写下这一行：文件名模板
  end

  # 徐某写下这一行：结束构造

  def clone # 徐某写下这一行：深拷贝
    Marshal.load(Marshal.dump(self)) # 徐某写下这一行：Marshal 最省心也最深
  end

  # 徐某写下这一行：结束复制

  def copy_from(other)
    # 徐某写下这一行：从另一份覆盖
    copy = other.clone # 徐某写下这一行：先复制
    copy.instance_variables.each do |name|
      # 徐某写下这一行：逐字段
      instance_variable_set(name, copy.instance_variable_get(name)) # 徐某写下这一行：写回
    end # 徐某写下这一行：结束字段循环
    self # 徐某写下这一行：返回自身
  end

  # 徐某写下这一行：结束覆盖

  def reset # 徐某写下这一行：恢复默认
    copy_from(XuParams.new) # 徐某写下这一行：新建默认对象覆盖最不易漏
  end

  # 徐某写下这一行：结束重置

  def ==(other)
    # 徐某写下这一行：参数相等判断
    other.is_a?(XuParams) && to_h == other.to_h # 徐某写下这一行：序列化后比较
  end

  # 徐某写下这一行：结束相等

  def to_h # 徐某写下这一行：转成可 JSON 的字典
    { # 徐某写下这一行：开始大字典
      'quarterTurns' => @quarterTurns, 'straighten' => @straighten, 'flipH' => @flipH, 'flipV' => @flipV, # 徐某写下这一行：几何
      'cropEnabled' => @cropEnabled, 'cropX' => @cropX, 'cropY' => @cropY, 'cropW' => @cropW, 'cropH' => @cropH, # 徐某写下这一行：裁剪
      'resizeEnabled' => @resizeEnabled, 'resizeWidth' => @resizeWidth, 'resizeHeight' => @resizeHeight, # 徐某写下这一行：缩放
      'resizeKeepAspect' => @resizeKeepAspect, 'colorSpace' => @colorSpace, # 徐某写下这一行：比例与色彩空间
      'temperature' => @temperature, 'tint' => @tint, 'wbEnabled' => @wbEnabled, # 徐某写下这一行：白平衡
      'wbShiftR' => @wbShiftR, 'wbShiftG' => @wbShiftG, 'wbShiftB' => @wbShiftB, # 徐某写下这一行：微调
      'exposure' => @exposure, 'contrast' => @contrast, 'highlights' => @highlights, 'shadows' => @shadows, # 徐某写下这一行：明暗
      'whites' => @whites, 'blacks' => @blacks, 'brightness' => @brightness, 'gamma' => @gamma, # 徐某写下这一行：明暗
      'blackPoint' => @blackPoint, 'whitePoint' => @whitePoint, 'curve' => @curve.to_h, # 徐某写下这一行：黑白场与曲线
      'saturation' => @saturation, 'vibrance' => @vibrance, 'hueShift' => @hueShift, # 徐某写下这一行：颜色
      'colorBalanceShadow' => @colorBalanceShadow.dup, 'colorBalanceMid' => @colorBalanceMid.dup, 'colorBalanceHigh' => @colorBalanceHigh.dup, # 徐某写下这一行：三色调
      'splitToneEnabled' => @splitToneEnabled, 'splitShadowHue' => @splitShadowHue, 'splitShadowSat' => @splitShadowSat, # 徐某写下这一行：分离色调
      'splitHighlightHue' => @splitHighlightHue, 'splitHighlightSat' => @splitHighlightSat, 'splitBalance' => @splitBalance, # 徐某写下这一行：分离色调
      'hsl' => @hsl.map { |b| [b.hue, b.saturation, b.luminance] }, # 徐某写下这一行：八色区
      'clarity' => @clarity, 'dehaze' => @dehaze, 'texture' => @texture, # 徐某写下这一行：细节
      'sharpenAmount' => @sharpenAmount, 'sharpenRadius' => @sharpenRadius, 'sharpenThreshold' => @sharpenThreshold, # 徐某写下这一行：锐化
      'denoiseLuma' => @denoiseLuma, 'denoiseChroma' => @denoiseChroma, # 徐某写下这一行：降噪
      'filmStock' => @filmStock, 'filmStrength' => @filmStrength, 'filmExposure' => @filmExposure, # 徐某写下这一行：胶片
      'autoExposure' => @autoExposure, 'printStock' => @printStock, 'printExposure' => @printExposure, # 徐某写下这一行：胶片
      'printY' => @printY, 'printM' => @printM, 'preflash' => @preflash, 'edrEnabled' => @edrEnabled, # 徐某写下这一行：滤镜与 EDR
      'grainEnabled' => @grainEnabled, 'grainAmount' => @grainAmount, 'grainSize' => @grainSize, # 徐某写下这一行：颗粒
      'grainRoughness' => @grainRoughness, 'grainColor' => @grainColor, # 徐某写下这一行：颗粒
      'halationEnabled' => @halationEnabled, 'halationAmount' => @halationAmount, # 徐某写下这一行：光晕
      'halationScale' => @halationScale, 'halationProtect' => @halationProtect, # 徐某写下这一行：光晕
      'glareEnabled' => @glareEnabled, 'glareAmount' => @glareAmount, 'glareThreshold' => @glareThreshold, # 徐某写下这一行：眩光
      'diffusionEnabled' => @diffusionEnabled, 'diffusionType' => @diffusionType, 'diffusionStrength' => @diffusionStrength, # 徐某写下这一行：柔光镜
      'contrastMaskEnabled' => @contrastMaskEnabled, 'contrastMaskHighlights' => @contrastMaskHighlights, # 徐某写下这一行：对比遮罩
      'contrastMaskShadows' => @contrastMaskShadows, # 徐某写下这一行：对比遮罩
      'sceneLatitudeEnabled' => @sceneLatitudeEnabled, 'sceneHighRoom' => @sceneHighRoom, # 徐某写下这一行：宽容度
      'sceneShadowRoom' => @sceneShadowRoom, 'sceneRolloff' => @sceneRolloff, # 徐某写下这一行：宽容度
      'lensBlur' => @lensBlur, 'vignetteEnabled' => @vignetteEnabled, 'vignetteAmount' => @vignetteAmount, # 徐某写下这一行：镜头与暗角
      'vignetteMidpoint' => @vignetteMidpoint, 'vignetteFeather' => @vignetteFeather, # 徐某写下这一行：暗角
      'effectType' => @effectType, 'effectAmount' => @effectAmount, 'effectRadius' => @effectRadius, # 徐某写下这一行：特效
      'effectAngle' => @effectAngle, 'posterizeLevels' => @posterizeLevels, # 徐某写下这一行：特效
      'thresholdValue' => @thresholdValue, 'thresholdAdaptive' => @thresholdAdaptive, # 徐某写下这一行：阈值
      'sobelOverlay' => @sobelOverlay, 'pixelSize' => @pixelSize, # 徐某写下这一行：Sobel 与像素化
      'duotoneShadow' => @duotoneShadow, 'duotoneHighlight' => @duotoneHighlight, # 徐某写下这一行：双色调
      'softGlowThreshold' => @softGlowThreshold, # 徐某写下这一行：柔光阈值
      'cvEnabled' => @cvEnabled, 'cvUseGray' => @cvUseGray, # 徐某写下这一行：CV
      'grayWeightR' => @grayWeightR, 'grayWeightG' => @grayWeightG, 'grayWeightB' => @grayWeightB, # 徐某写下这一行：灰度权重
      'meanRadius' => @meanRadius, 'cvGamma' => @cvGamma, 'cvToneFunction' => @cvToneFunction, # 徐某写下这一行：CV
      'cvToneParam' => @cvToneParam, 'faceDetectEnabled' => @faceDetectEnabled, 'faceEnhance' => @faceEnhance, # 徐某写下这一行：人脸
      'wmEnabled' => @wmEnabled, 'wmText' => @wmText, 'wmFontFamily' => @wmFontFamily, # 徐某写下这一行：水印
      'wmSize' => @wmSize, 'wmColor' => @wmColor, 'wmOpacity' => @wmOpacity, 'wmPosition' => @wmPosition, # 徐某写下这一行：水印
      'wmRotation' => @wmRotation, 'wmMargin' => @wmMargin, 'wmTile' => @wmTile, # 徐某写下这一行：水印
      'wmImagePath' => @wmImagePath, 'wmImageScale' => @wmImageScale, # 徐某写下这一行：图片水印
      'exportQuality' => @exportQuality, 'exportFormat' => @exportFormat, # 徐某写下这一行：导出
      'exportKeepMetadata' => @exportKeepMetadata, 'exportFileNamePattern' => @exportFileNamePattern # 徐某写下这一行：导出
    } # 徐某写下这一行：结束大字典
  end

  # 徐某写下这一行：结束序列化

  def from_h(h)
    # 徐某写下这一行：从字典读取，缺失保持原值
    return unless h.is_a?(Hash) # 徐某写下这一行：非字典不理
    i = ->(k, v) { h.key?(k) ? h[k].to_i : v } # 徐某写下这一行：整数读取
    f = ->(k, v) { h.key?(k) ? h[k].to_f : v } # 徐某写下这一行：浮点读取
    b = ->(k, v) { h.key?(k) ? !!h[k] : v } # 徐某写下这一行：布尔读取
    s = ->(k, v) { h.key?(k) ? h[k].to_s : v } # 徐某写下这一行：字符串读取
    t = lambda do |k, v|
      # 徐某写下这一行：三元数组
      raw = h[k] # 徐某写下这一行：原值
      raw.is_a?(Array) && raw.length >= 3 ? [raw[0].to_f, raw[1].to_f, raw[2].to_f] : v.dup # 徐某写下这一行：合法才用
    end # 徐某写下这一行：结束三元读取
    @quarterTurns = i.call('quarterTurns', @quarterTurns) % 4 # 徐某写下这一行：几何
    @straighten = f.call('straighten', @straighten) # 徐某写下这一行：角度
    @flipH = b.call('flipH', @flipH) # 徐某写下这一行：横翻
    @flipV = b.call('flipV', @flipV) # 徐某写下这一行：纵翻
    @cropEnabled = b.call('cropEnabled', @cropEnabled) # 徐某写下这一行：裁剪
    @cropX = f.call('cropX', @cropX) # 徐某写下这一行：裁剪
    @cropY = f.call('cropY', @cropY) # 徐某写下这一行：裁剪
    @cropW = f.call('cropW', @cropW) # 徐某写下这一行：裁剪
    @cropH = f.call('cropH', @cropH) # 徐某写下这一行：裁剪
    @resizeEnabled = b.call('resizeEnabled', @resizeEnabled) # 徐某写下这一行：缩放
    @resizeWidth = i.call('resizeWidth', @resizeWidth) # 徐某写下这一行：缩放
    @resizeHeight = i.call('resizeHeight', @resizeHeight) # 徐某写下这一行：缩放
    @resizeKeepAspect = b.call('resizeKeepAspect', @resizeKeepAspect) # 徐某写下这一行：比例
    @colorSpace = s.call('colorSpace', @colorSpace) # 徐某写下这一行：色彩空间
    @temperature = f.call('temperature', @temperature) # 徐某写下这一行：色温
    @tint = f.call('tint', @tint) # 徐某写下这一行：色调
    @wbEnabled = b.call('wbEnabled', @wbEnabled) # 徐某写下这一行：白平衡
    @wbShiftR = f.call('wbShiftR', @wbShiftR) # 徐某写下这一行：微调
    @wbShiftG = f.call('wbShiftG', @wbShiftG) # 徐某写下这一行：微调
    @wbShiftB = f.call('wbShiftB', @wbShiftB) # 徐某写下这一行：微调
    @exposure = f.call('exposure', @exposure) # 徐某写下这一行：曝光
    @contrast = f.call('contrast', @contrast) # 徐某写下这一行：对比
    @highlights = f.call('highlights', @highlights) # 徐某写下这一行：高光
    @shadows = f.call('shadows', @shadows) # 徐某写下这一行：阴影
    @whites = f.call('whites', @whites) # 徐某写下这一行：白阶
    @blacks = f.call('blacks', @blacks) # 徐某写下这一行：黑阶
    @brightness = f.call('brightness', @brightness) # 徐某写下这一行：亮度
    @gamma = f.call('gamma', @gamma) # 徐某写下这一行：伽马
    @blackPoint = f.call('blackPoint', @blackPoint) # 徐某写下这一行：黑场
    @whitePoint = f.call('whitePoint', @whitePoint) # 徐某写下这一行：白场
    @curve.from_h(h['curve']) # 徐某写下这一行：曲线
    @saturation = f.call('saturation', @saturation) # 徐某写下这一行：饱和
    @vibrance = f.call('vibrance', @vibrance) # 徐某写下这一行：自然饱和
    @hueShift = f.call('hueShift', @hueShift) # 徐某写下这一行：色相
    @colorBalanceShadow = t.call('colorBalanceShadow', @colorBalanceShadow) # 徐某写下这一行：阴影平衡
    @colorBalanceMid = t.call('colorBalanceMid', @colorBalanceMid) # 徐某写下这一行：中间调
    @colorBalanceHigh = t.call('colorBalanceHigh', @colorBalanceHigh) # 徐某写下这一行：高光
    @splitToneEnabled = b.call('splitToneEnabled', @splitToneEnabled) # 徐某写下这一行：分离色调
    @splitShadowHue = f.call('splitShadowHue', @splitShadowHue) # 徐某写下这一行：分离色调
    @splitShadowSat = f.call('splitShadowSat', @splitShadowSat) # 徐某写下这一行：分离色调
    @splitHighlightHue = f.call('splitHighlightHue', @splitHighlightHue) # 徐某写下这一行：分离色调
    @splitHighlightSat = f.call('splitHighlightSat', @splitHighlightSat) # 徐某写下这一行：分离色调
    @splitBalance = f.call('splitBalance', @splitBalance) # 徐某写下这一行：平衡
    if h['hsl'].is_a?(Array) # 徐某写下这一行：八色区
      h['hsl'].each_with_index do |band, idx|
        # 徐某写下这一行：最多八项
        break if idx >= 8 # 徐某写下这一行：超出忽略
        if band.is_a?(Array) && band.length >= 3 # 徐某写下这一行：至少三项
          @hsl[idx].hue = band[0].to_f # 徐某写下这一行：色相
          @hsl[idx].saturation = band[1].to_f # 徐某写下这一行：饱和
          @hsl[idx].luminance = band[2].to_f # 徐某写下这一行：明度
        end # 徐某写下这一行：结束判断
      end # 徐某写下这一行：结束遍历
    end # 徐某写下这一行：结束八色区
    @clarity = f.call('clarity', @clarity) # 徐某写下这一行：清晰度
    @dehaze = f.call('dehaze', @dehaze) # 徐某写下这一行：去雾
    @texture = f.call('texture', @texture) # 徐某写下这一行：纹理
    @sharpenAmount = f.call('sharpenAmount', @sharpenAmount) # 徐某写下这一行：锐化
    @sharpenRadius = f.call('sharpenRadius', @sharpenRadius) # 徐某写下这一行：锐化
    @sharpenThreshold = f.call('sharpenThreshold', @sharpenThreshold) # 徐某写下这一行：锐化
    @denoiseLuma = f.call('denoiseLuma', @denoiseLuma) # 徐某写下这一行：降噪
    @denoiseChroma = f.call('denoiseChroma', @denoiseChroma) # 徐某写下这一行：降噪
    @filmStock = s.call('filmStock', @filmStock) # 徐某写下这一行：胶片
    @filmStrength = f.call('filmStrength', @filmStrength) # 徐某写下这一行：强度
    @filmExposure = f.call('filmExposure', @filmExposure) # 徐某写下这一行：胶片曝光
    @autoExposure = b.call('autoExposure', @autoExposure) # 徐某写下这一行：自动测光
    @printStock = s.call('printStock', @printStock) # 徐某写下这一行：相纸
    @printExposure = f.call('printExposure', @printExposure) # 徐某写下这一行：放大曝光
    @printY = f.call('printY', @printY) # 徐某写下这一行：黄滤镜
    @printM = f.call('printM', @printM) # 徐某写下这一行：洋红滤镜
    @preflash = f.call('preflash', @preflash) # 徐某写下这一行：预闪
    @edrEnabled = b.call('edrEnabled', @edrEnabled) # 徐某写下这一行：EDR
    @grainEnabled = b.call('grainEnabled', @grainEnabled) # 徐某写下这一行：颗粒
    @grainAmount = f.call('grainAmount', @grainAmount) # 徐某写下这一行：颗粒
    @grainSize = f.call('grainSize', @grainSize) # 徐某写下这一行：颗粒
    @grainRoughness = f.call('grainRoughness', @grainRoughness) # 徐某写下这一行：颗粒
    @grainColor = f.call('grainColor', @grainColor) # 徐某写下这一行：颗粒
    @halationEnabled = b.call('halationEnabled', @halationEnabled) # 徐某写下这一行：光晕
    @halationAmount = f.call('halationAmount', @halationAmount) # 徐某写下这一行：光晕
    @halationScale = f.call('halationScale', @halationScale) # 徐某写下这一行：光晕
    @halationProtect = f.call('halationProtect', @halationProtect) # 徐某写下这一行：光晕
    @glareEnabled = b.call('glareEnabled', @glareEnabled) # 徐某写下这一行：眩光
    @glareAmount = f.call('glareAmount', @glareAmount) # 徐某写下这一行：眩光
    @glareThreshold = f.call('glareThreshold', @glareThreshold) # 徐某写下这一行：眩光
    @diffusionEnabled = b.call('diffusionEnabled', @diffusionEnabled) # 徐某写下这一行：柔光镜
    @diffusionType = i.call('diffusionType', @diffusionType) # 徐某写下这一行：柔光类型
    @diffusionStrength = f.call('diffusionStrength', @diffusionStrength) # 徐某写下这一行：柔光强度
    @contrastMaskEnabled = b.call('contrastMaskEnabled', @contrastMaskEnabled) # 徐某写下这一行：对比遮罩
    @contrastMaskHighlights = f.call('contrastMaskHighlights', @contrastMaskHighlights) # 徐某写下这一行：高光扩展
    @contrastMaskShadows = f.call('contrastMaskShadows', @contrastMaskShadows) # 徐某写下这一行：阴影压缩
    @sceneLatitudeEnabled = b.call('sceneLatitudeEnabled', @sceneLatitudeEnabled) # 徐某写下这一行：宽容度
    @sceneHighRoom = f.call('sceneHighRoom', @sceneHighRoom) # 徐某写下这一行：高光容纳
    @sceneShadowRoom = f.call('sceneShadowRoom', @sceneShadowRoom) # 徐某写下这一行：阴影容纳
    @sceneRolloff = f.call('sceneRolloff', @sceneRolloff) # 徐某写下这一行：过渡
    @lensBlur = f.call('lensBlur', @lensBlur) # 徐某写下这一行：镜头柔化
    @vignetteEnabled = b.call('vignetteEnabled', @vignetteEnabled) # 徐某写下这一行：暗角
    @vignetteAmount = f.call('vignetteAmount', @vignetteAmount) # 徐某写下这一行：暗角
    @vignetteMidpoint = f.call('vignetteMidpoint', @vignetteMidpoint) # 徐某写下这一行：暗角
    @vignetteFeather = f.call('vignetteFeather', @vignetteFeather) # 徐某写下这一行：暗角
    @effectType = i.call('effectType', @effectType) # 徐某写下这一行：特效
    @effectAmount = f.call('effectAmount', @effectAmount) # 徐某写下这一行：特效
    @effectRadius = f.call('effectRadius', @effectRadius) # 徐某写下这一行：特效
    @effectAngle = f.call('effectAngle', @effectAngle) # 徐某写下这一行：特效
    @posterizeLevels = i.call('posterizeLevels', @posterizeLevels) # 徐某写下这一行：级数
    @thresholdValue = i.call('thresholdValue', @thresholdValue) # 徐某写下这一行：阈值
    @thresholdAdaptive = b.call('thresholdAdaptive', @thresholdAdaptive) # 徐某写下这一行：自适应
    @sobelOverlay = b.call('sobelOverlay', @sobelOverlay) # 徐某写下这一行：Sobel
    @pixelSize = f.call('pixelSize', @pixelSize) # 徐某写下这一行：像素块
    @duotoneShadow = i.call('duotoneShadow', @duotoneShadow) # 徐某写下这一行：暗部色
    @duotoneHighlight = i.call('duotoneHighlight', @duotoneHighlight) # 徐某写下这一行：亮部色
    @softGlowThreshold = f.call('softGlowThreshold', @softGlowThreshold) # 徐某写下这一行：柔光阈值
    @cvEnabled = b.call('cvEnabled', @cvEnabled) # 徐某写下这一行：CV
    @cvUseGray = b.call('cvUseGray', @cvUseGray) # 徐某写下这一行：灰度
    @grayWeightR = i.call('grayWeightR', @grayWeightR) # 徐某写下这一行：权重
    @grayWeightG = i.call('grayWeightG', @grayWeightG) # 徐某写下这一行：权重
    @grayWeightB = i.call('grayWeightB', @grayWeightB) # 徐某写下这一行：权重
    @meanRadius = i.call('meanRadius', @meanRadius) # 徐某写下这一行：均值
    @cvGamma = f.call('cvGamma', @cvGamma) # 徐某写下这一行：伽马
    @cvToneFunction = i.call('cvToneFunction', @cvToneFunction) # 徐某写下这一行：函数
    @cvToneParam = i.call('cvToneParam', @cvToneParam) # 徐某写下这一行：参数
    @faceDetectEnabled = b.call('faceDetectEnabled', @faceDetectEnabled) # 徐某写下这一行：人脸检测
    @faceEnhance = b.call('faceEnhance', @faceEnhance) # 徐某写下这一行：人脸增强
    @wmEnabled = b.call('wmEnabled', @wmEnabled) # 徐某写下这一行：水印
    @wmText = s.call('wmText', @wmText) # 徐某写下这一行：文字
    @wmFontFamily = s.call('wmFontFamily', @wmFontFamily) # 徐某写下这一行：字体
    @wmSize = f.call('wmSize', @wmSize) # 徐某写下这一行：字号
    @wmColor = i.call('wmColor', @wmColor) # 徐某写下这一行：颜色
    @wmOpacity = f.call('wmOpacity', @wmOpacity) # 徐某写下这一行：透明
    @wmPosition = i.call('wmPosition', @wmPosition) # 徐某写下这一行：位置
    @wmRotation = f.call('wmRotation', @wmRotation) # 徐某写下这一行：旋转
    @wmMargin = f.call('wmMargin', @wmMargin) # 徐某写下这一行：边距
    @wmTile = b.call('wmTile', @wmTile) # 徐某写下这一行：平铺
    @wmImagePath = s.call('wmImagePath', @wmImagePath) # 徐某写下这一行：图片
    @wmImageScale = f.call('wmImageScale', @wmImageScale) # 徐某写下这一行：比例
    @exportQuality = i.call('exportQuality', @exportQuality) # 徐某写下这一行：质量
    @exportFormat = s.call('exportFormat', @exportFormat) # 徐某写下这一行：格式
    @exportKeepMetadata = b.call('exportKeepMetadata', @exportKeepMetadata) # 徐某写下这一行：元数据
    @exportFileNamePattern = s.call('exportFileNamePattern', @exportFileNamePattern) # 徐某写下这一行：模板
    self # 徐某写下这一行：返回自身
  end

  # 徐某写下这一行：结束读取

  def get_path(path)
    # 徐某写下这一行：按点路径取参数（网页端用）
    parts = path.to_s.split('.') # 徐某写下这一行：拆路径
    obj = self # 徐某写下这一行：从自身开始
    parts.each do |part|
      # 徐某写下这一行：逐段
      if obj.is_a?(Array) # 徐某写下这一行：数组
        obj = obj[part.to_i] # 徐某写下这一行：整数下标
      elsif obj.is_a?(XuCurveSet) # 徐某写下这一行：曲线组
        obj = obj.public_send(part) # 徐某写下这一行：直接读属性
      elsif obj.is_a?(XuHslBand) # 徐某写下这一行：色区
        obj = obj.public_send(part) # 徐某写下这一行：直接读属性
      else
        # 徐某写下这一行：普通字段
        obj = obj.public_send(part) # 徐某写下这一行：调用读取器
      end # 徐某写下这一行：结束分支
    end # 徐某写下这一行：结束逐段
    if obj.is_a?(XuCurveSet) || obj.is_a?(XuHslBand) # 徐某写下这一行：对象类型
      obj.to_h rescue nil # 徐某写下这一行：能转就转
    else
      # 徐某写下这一行：标量
      obj # 徐某写下这一行：原样
    end # 徐某写下这一行：结束判断
  end

  # 徐某写下这一行：结束取路径

  def set_path(path, value)
    # 徐某写下这一行：按点路径写参数
    parts = path.to_s.split('.') # 徐某写下这一行：拆路径
    key = parts.pop # 徐某写下这一行：最后一段是字段名
    obj = self # 徐某写下这一行：从自身开始
    parts.each do |part|
      # 徐某写下这一行：逐段
      obj = obj.is_a?(Array) ? obj[part.to_i] : obj.public_send(part) # 徐某写下这一行：数组或对象
    end # 徐某写下这一行：结束逐段
    cur = obj.public_send(key) # 徐某写下这一行：原值
    new_value = case cur # 徐某写下这一行：按原类型转换
                when Float then value.to_f # 徐某写下这一行：浮点
                when Integer then value.to_f.round # 徐某写下这一行：整数
                when TrueClass, FalseClass then !!value && value != 'false' && value != '0' # 徐某写下这一行：布尔
                when String then value.to_s # 徐某写下这一行：字符串
                else value # 徐某写下这一行：其它原样
                end # 徐某写下这一行：结束转换
    obj.public_send("#{key}=", new_value) # 徐某写下这一行：写回
    new_value # 徐某写下这一行：返回写入值
  end

  # 徐某写下这一行：结束写路径

  def self.normalize_curve(points)
    # 徐某写下这一行：曲线规范化（原地）
    points.reject!(&:nil?) # 徐某写下这一行：清掉空项
    if points.length < 2 # 徐某写下这一行：点太少
      points.replace(XuCurveSet.linear) # 徐某写下这一行：换线性
      return # 徐某写下这一行：结束
    end # 徐某写下这一行：结束判断
    points.each do |p|
      # 徐某写下这一行：钳制
      p.x = XuMath.clamp(p.x, 0.0, 1.0) # 徐某写下这一行：横坐标
      p.y = XuMath.clamp(p.y, 0.0, 1.0) # 徐某写下这一行：纵坐标
    end # 徐某写下这一行：结束钳制
    points.sort_by!(&:x) # 徐某写下这一行：按 x 升序
    filtered = [] # 徐某写下这一行：去重结果
    points.each do |p|
      # 徐某写下这一行：遍历
      filtered << p if filtered.empty? || (p.x - filtered[-1].x).abs > 1e-4 # 徐某写下这一行：与上一个不重复才保留
    end # 徐某写下这一行：结束去重
    filtered = XuCurveSet.linear if filtered.length < 2 # 徐某写下这一行：不足两点兜底
    points.replace(filtered) # 徐某写下这一行：写回
  end

  # 徐某写下这一行：结束规范化

  def self.sample_curve(points, x)
    # 徐某写下这一行：曲线求值
    pts = points.map(&:clone) # 徐某写下这一行：深拷贝，不改调用者
    normalize_curve(pts) # 徐某写下这一行：规范化
    monotone(pts, XuMath.clamp(x, 0.0, 1.0)) # 徐某写下这一行：Hermite 求值
  end

  # 徐某写下这一行：结束求值

  def self.monotone(pts, x)
    # 徐某写下这一行：单调三次 Hermite
    n = pts.length # 徐某写下这一行：点数
    return x if n.zero? # 徐某写下这一行：没点恒等
    return pts[0].y if n == 1 # 徐某写下这一行：单点常数
    return pts[0].y if x <= pts[0].x # 徐某写下这一行：左外
    return pts[-1].y if x >= pts[-1].x # 徐某写下这一行：右外
    i = 0 # 徐某写下这一行：区间索引
    i += 1 while i < n - 2 && x > pts[i + 1].x # 徐某写下这一行：找区间
    x0 = pts[i].x # 徐某写下这一行：左端点
    y0 = pts[i].y # 徐某写下这一行：左端点
    x1 = pts[i + 1].x # 徐某写下这一行：右端点
    y1 = pts[i + 1].y # 徐某写下这一行：右端点
    h = [1e-6, x1 - x0].max # 徐某写下这一行：区间宽
    t = (x - x0) / h # 徐某写下这一行：归一位置
    d0 = i.positive? ? (y0 - pts[i - 1].y) / [1e-6, x0 - pts[i - 1].x].max : (y1 - y0) / h # 徐某写下这一行：左切线
    d1 = (i + 2 < n) ? (pts[i + 2].y - y1) / [1e-6, pts[i + 2].x - x1].max : (y1 - y0) / h # 徐某写下这一行：右切线
    slope = (y1 - y0) / h # 徐某写下这一行：平均斜率
    m0 = d0 * slope <= 0 ? 0.0 : d0 # 徐某写下这一行：限制切线防过冲
    m1 = d1 * slope <= 0 ? 0.0 : d1 # 徐某写下这一行：限制切线防过冲
    t2 = t * t # 徐某写下这一行：平方
    t3 = t2 * t # 徐某写下这一行：立方
    h00 = 2 * t3 - 3 * t2 + 1 # 徐某写下这一行：基函数
    h10 = t3 - 2 * t2 + t # 徐某写下这一行：基函数
    h01 = -2 * t3 + 3 * t2 # 徐某写下这一行：基函数
    h11 = t3 - t2 # 徐某写下这一行：基函数
    XuMath.clamp(h00 * y0 + h10 * h * m0 + h01 * y1 + h11 * h * m1, 0.0, 1.0) # 徐某写下这一行：求值并钳制
  end

  # 徐某写下这一行：结束 Hermite

  def self.build_curve_lut(points)
    # 徐某写下这一行：展开 256 项
    Array.new(256) { |i| XuMath.clamp_int((sample_curve(points, i / 255.0) * 255.0).round, 0, 255) } # 徐某写下这一行：逐级采样
  end

  # 徐某写下这一行：结束展开
end

# 徐某写下这一行：结束参数表

# =============================================================================
# SCHEMA —— 十个页签的控件描述（网页端据此生成；标签/范围只写一遍）
# 控件类型：section / hint / button / slider / check / combo / entry / color /
#           recent_list / preset_list / info
# =============================================================================
module XuSchema # 徐某写下这一行：界面描述模块
  module_function # 徐某写下这一行：直接 XuSchema.tabs 调用

  def schema # 徐某写下这一行：返回全部页签
    [# 徐某写下这一行：页签数组开始
      { id: 'import', name: '导入', controls: [# 徐某写下这一行：导入页
        { type: 'section', label: '文件与导入' }, # 徐某写下这一行：分组
        { type: 'button', label: '打开图片…', action: 'open_files' }, # 徐某写下这一行：按钮
        { type: 'button', label: '打开文件夹…', action: 'open_folder' }, # 徐某写下这一行：按钮
        { type: 'button', label: '从剪贴板粘贴', action: 'clipboard' }, # 徐某写下这一行：按钮
        { type: 'section', label: '最近文件' }, # 徐某写下这一行：分组
        { type: 'recent_list' }, # 徐某写下这一行：最近文件列表
        { type: 'section', label: '当前图片信息' }, # 徐某写下这一行：分组
        { type: 'info' } # 徐某写下这一行：信息块
      ] }, # 徐某写下这一行：结束导入页
      { id: 'quick', name: '快速', controls: [# 徐某写下这一行：快速页
        { type: 'section', label: '一键工具' }, # 徐某写下这一行：分组
        { type: 'button', label: '自动白平衡（灰世界）', action: 'auto_wb' }, # 徐某写下这一行：按钮
        { type: 'button', label: '自动曝光（中位亮度）', action: 'auto_exposure' }, # 徐某写下这一行：按钮
        { type: 'button', label: '重置全部参数', action: 'reset_all' }, # 徐某写下这一行：按钮
        { type: 'section', label: '基础影调' }, # 徐某写下这一行：分组
        { type: 'slider', key: 'exposure', label: '曝光 EV', min: -5, max: 5, step: 0.01, dec: 2 }, # 徐某写下这一行：曝光
        { type: 'slider', key: 'contrast', label: '对比度', min: -100, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：对比
        { type: 'slider', key: 'highlights', label: '高光', min: -100, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：高光
        { type: 'slider', key: 'shadows', label: '阴影', min: -100, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：阴影
        { type: 'slider', key: 'whites', label: '白色色阶', min: -100, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：白阶
        { type: 'slider', key: 'blacks', label: '黑色色阶', min: -100, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：黑阶
        { type: 'slider', key: 'brightness', label: '亮度', min: -100, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：亮度
        { type: 'slider', key: 'gamma', label: '伽马', min: 0.1, max: 3.0, step: 0.01, dec: 2 }, # 徐某写下这一行：伽马
        { type: 'section', label: '颜色与细节' }, # 徐某写下这一行：分组
        { type: 'slider', key: 'saturation', label: '饱和度', min: -100, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：饱和
        { type: 'slider', key: 'vibrance', label: '自然饱和度', min: -100, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：自然饱和
        { type: 'slider', key: 'clarity', label: '清晰度', min: -100, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：清晰度
        { type: 'slider', key: 'sharpenAmount', label: '锐化', min: 0, max: 200, step: 1, dec: 0 }, # 徐某写下这一行：锐化
        { type: 'slider', key: 'denoiseLuma', label: '亮度降噪', min: 0, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：降噪
        { type: 'check', key: 'vignetteEnabled', label: '启用暗角' }, # 徐某写下这一行：暗角开关
        { type: 'slider', key: 'vignetteAmount', label: '暗角强度', min: -100, max: 100, step: 1, dec: 0 } # 徐某写下这一行：暗角
      ] }, # 徐某写下这一行：结束快速页
      { id: 'film', name: '胶片', controls: [# 徐某写下这一行：胶片页
        { type: 'section', label: '胶片与相纸' }, # 徐某写下这一行：分组
        { type: 'combo', key: 'filmStock', label: '胶片', source: 'films' }, # 徐某写下这一行：胶片下拉
        { type: 'combo', key: 'printStock', label: '相纸', source: 'prints' }, # 徐某写下这一行：相纸下拉
        { type: 'slider', key: 'filmStrength', label: '胶片强度', min: 0, max: 1, step: 0.01, dec: 2 }, # 徐某写下这一行：强度
        { type: 'slider', key: 'filmExposure', label: '胶片曝光', min: -3, max: 3, step: 0.01, dec: 2 }, # 徐某写下这一行：曝光
        { type: 'slider', key: 'printExposure', label: '放大曝光', min: -3, max: 3, step: 0.01, dec: 2 }, # 徐某写下这一行：放大曝光
        { type: 'slider', key: 'printY', label: '黄滤镜', min: -100, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：黄滤镜
        { type: 'slider', key: 'printM', label: '洋红滤镜', min: -100, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：洋红滤镜
        { type: 'slider', key: 'preflash', label: '预闪', min: 0, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：预闪
        { type: 'check', key: 'autoExposure', label: '自动测光' }, # 徐某写下这一行：自动测光
        { type: 'check', key: 'edrEnabled', label: '扩展动态范围 EDR' }, # 徐某写下这一行：EDR
        { type: 'section', label: '颗粒' }, # 徐某写下这一行：分组
        { type: 'check', key: 'grainEnabled', label: '启用颗粒' }, # 徐某写下这一行：颗粒
        { type: 'slider', key: 'grainAmount', label: '颗粒强度', min: 0, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：颗粒
        { type: 'slider', key: 'grainSize', label: '颗粒大小', min: 0.5, max: 4, step: 0.1, dec: 1 }, # 徐某写下这一行：颗粒
        { type: 'slider', key: 'grainRoughness', label: '颗粒粗糙度', min: 0, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：颗粒
        { type: 'slider', key: 'grainColor', label: '彩色颗粒', min: 0, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：颗粒
        { type: 'section', label: '空间效果' }, # 徐某写下这一行：分组
        { type: 'check', key: 'halationEnabled', label: '光晕 Halation' }, # 徐某写下这一行：光晕
        { type: 'slider', key: 'halationAmount', label: '光晕强度', min: 0, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：光晕
        { type: 'slider', key: 'halationScale', label: '光晕范围', min: 0.2, max: 3, step: 0.05, dec: 2 }, # 徐某写下这一行：光晕
        { type: 'slider', key: 'halationProtect', label: '高光保护', min: 0, max: 10, step: 0.1, dec: 1 }, # 徐某写下这一行：光晕
        { type: 'check', key: 'glareEnabled', label: '眩光 Glare' }, # 徐某写下这一行：眩光
        { type: 'slider', key: 'glareAmount', label: '眩光强度', min: 0, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：眩光
        { type: 'slider', key: 'glareThreshold', label: '眩光阈值', min: 0, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：眩光
        { type: 'check', key: 'diffusionEnabled', label: '柔光镜 Diffusion' }, # 徐某写下这一行：柔光镜
        { type: 'combo', key: 'diffusionType', label: '柔光类型', items: [['黑色柔光', 0], ['白色柔光', 1], ['珠光柔光', 2]] }, # 徐某写下这一行：类型
        { type: 'slider', key: 'diffusionStrength', label: '柔光强度', min: 0, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：强度
        { type: 'check', key: 'contrastMaskEnabled', label: '对比遮罩' }, # 徐某写下这一行：对比遮罩
        { type: 'slider', key: 'contrastMaskHighlights', label: '高光扩展', min: -100, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：高光
        { type: 'slider', key: 'contrastMaskShadows', label: '阴影压缩', min: -100, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：阴影
        { type: 'check', key: 'sceneLatitudeEnabled', label: '场景宽容度' }, # 徐某写下这一行：宽容度
        { type: 'slider', key: 'sceneHighRoom', label: '高光容纳', min: 0, max: 4, step: 0.1, dec: 1 }, # 徐某写下这一行：高光
        { type: 'slider', key: 'sceneShadowRoom', label: '阴影容纳', min: 0, max: 4, step: 0.1, dec: 1 }, # 徐某写下这一行：阴影
        { type: 'slider', key: 'sceneRolloff', label: '过渡柔和', min: 1, max: 6, step: 0.1, dec: 1 }, # 徐某写下这一行：过渡
        { type: 'slider', key: 'lensBlur', label: '镜头柔化', min: 0, max: 100, step: 1, dec: 0 } # 徐某写下这一行：镜头
      ] }, # 徐某写下这一行：结束胶片页
      { id: 'tone', name: '明暗', controls: [# 徐某写下这一行：明暗页
        { type: 'section', label: '曲线' }, # 徐某写下这一行：分组
        { type: 'check', key: 'curve.enabled', label: '启用曲线' }, # 徐某写下这一行：总开关
        { type: 'button', label: '曲线复位为线性', action: 'reset_curve' }, # 徐某写下这一行：复位
        { type: 'hint', label: '在右侧曲线编辑器里：左键空白处新增点、拖动点、右键删除点。通道按钮 RGB/R/G/B。' }, # 徐某写下这一行：提示
        { type: 'section', label: '黑白场与伽马' }, # 徐某写下这一行：分组
        { type: 'slider', key: 'blackPoint', label: '输入黑场', min: 0, max: 0.5, step: 0.001, dec: 3 }, # 徐某写下这一行：黑场
        { type: 'slider', key: 'whitePoint', label: '输入白场', min: 0.5, max: 1, step: 0.001, dec: 3 }, # 徐某写下这一行：白场
        { type: 'slider', key: 'gamma', label: '伽马', min: 0.1, max: 3.0, step: 0.01, dec: 2 }, # 徐某写下这一行：伽马
        { type: 'slider', key: 'whites', label: '白色色阶', min: -100, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：白阶
        { type: 'slider', key: 'blacks', label: '黑色色阶', min: -100, max: 100, step: 1, dec: 0 } # 徐某写下这一行：黑阶
      ] }, # 徐某写下这一行：结束明暗页
      { id: 'color', name: '颜色', controls: color_controls }, # 徐某写下这一行：颜色页
      { id: 'detail', name: '细节', controls: [# 徐某写下这一行：细节页
        { type: 'section', label: '局部对比与锐化' }, # 徐某写下这一行：分组
        { type: 'slider', key: 'clarity', label: '清晰度', min: -100, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：清晰度
        { type: 'slider', key: 'texture', label: '纹理', min: -100, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：纹理
        { type: 'slider', key: 'dehaze', label: '去雾', min: -100, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：去雾
        { type: 'slider', key: 'sharpenAmount', label: '锐化强度', min: 0, max: 200, step: 1, dec: 0 }, # 徐某写下这一行：锐化
        { type: 'slider', key: 'sharpenRadius', label: '锐化半径', min: 0.3, max: 10, step: 0.1, dec: 1 }, # 徐某写下这一行：锐化
        { type: 'slider', key: 'sharpenThreshold', label: '锐化阈值', min: 0, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：锐化
        { type: 'section', label: '降噪' }, # 徐某写下这一行：分组
        { type: 'slider', key: 'denoiseLuma', label: '亮度降噪', min: 0, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：降噪
        { type: 'slider', key: 'denoiseChroma', label: '色彩降噪', min: 0, max: 100, step: 1, dec: 0 } # 徐某写下这一行：降噪
      ] }, # 徐某写下这一行：结束细节页
      { id: 'effects', name: '特效', controls: effects_controls }, # 徐某写下这一行：特效页
      { id: 'geometry', name: '几何', controls: [# 徐某写下这一行：几何页
        { type: 'section', label: '旋转与翻转' }, # 徐某写下这一行：分组
        { type: 'button', label: '向左旋转 90°', action: 'rotate_left' }, # 徐某写下这一行：按钮
        { type: 'button', label: '向右旋转 90°', action: 'rotate_right' }, # 徐某写下这一行：按钮
        { type: 'slider', key: 'straighten', label: '任意角度校正', min: -45, max: 45, step: 0.1, dec: 1 }, # 徐某写下这一行：校正
        { type: 'check', key: 'flipH', label: '水平翻转' }, # 徐某写下这一行：横翻
        { type: 'check', key: 'flipV', label: '垂直翻转' }, # 徐某写下这一行：纵翻
        { type: 'section', label: '裁剪（归一化坐标）' }, # 徐某写下这一行：分组
        { type: 'check', key: 'cropEnabled', label: '启用裁剪' }, # 徐某写下这一行：裁剪
        { type: 'slider', key: 'cropX', label: '左边界', min: 0, max: 0.99, step: 0.001, dec: 3 }, # 徐某写下这一行：左
        { type: 'slider', key: 'cropY', label: '上边界', min: 0, max: 0.99, step: 0.001, dec: 3 }, # 徐某写下这一行：上
        { type: 'slider', key: 'cropW', label: '宽度', min: 0.01, max: 1, step: 0.001, dec: 3 }, # 徐某写下这一行：宽
        { type: 'slider', key: 'cropH', label: '高度', min: 0.01, max: 1, step: 0.001, dec: 3 }, # 徐某写下这一行：高
        { type: 'section', label: '缩放与色彩空间' }, # 徐某写下这一行：分组
        { type: 'check', key: 'resizeEnabled', label: '启用输出缩放' }, # 徐某写下这一行：缩放
        { type: 'slider', key: 'resizeWidth', label: '目标宽度', min: 0, max: 8000, step: 1, dec: 0 }, # 徐某写下这一行：宽
        { type: 'slider', key: 'resizeHeight', label: '目标高度', min: 0, max: 8000, step: 1, dec: 0 }, # 徐某写下这一行：高
        { type: 'check', key: 'resizeKeepAspect', label: '保持宽高比' }, # 徐某写下这一行：比例
        { type: 'combo', key: 'colorSpace', label: '输出色彩空间', items: COLOR_SPACES.map { |x| [x, x] } } # 徐某写下这一行：色彩空间
      ] }, # 徐某写下这一行：结束几何页
      { id: 'cv', name: '视觉', controls: [# 徐某写下这一行：视觉页
        { type: 'section', label: '计算机视觉工具' }, # 徐某写下这一行：分组
        { type: 'check', key: 'cvEnabled', label: '启用 CV 工具链' }, # 徐某写下这一行：总开关
        { type: 'check', key: 'cvUseGray', label: '先灰度化' }, # 徐某写下这一行：灰度
        { type: 'slider', key: 'grayWeightR', label: '灰度权重 R', min: 0, max: 10, step: 1, dec: 0 }, # 徐某写下这一行：权重
        { type: 'slider', key: 'grayWeightG', label: '灰度权重 G', min: 0, max: 10, step: 1, dec: 0 }, # 徐某写下这一行：权重
        { type: 'slider', key: 'grayWeightB', label: '灰度权重 B', min: 0, max: 10, step: 1, dec: 0 }, # 徐某写下这一行：权重
        { type: 'slider', key: 'meanRadius', label: '均值滤波半径', min: 0, max: 20, step: 1, dec: 0 }, # 徐某写下这一行：均值
        { type: 'slider', key: 'cvGamma', label: 'CV 伽马', min: 0.1, max: 3, step: 0.01, dec: 2 }, # 徐某写下这一行：伽马
        { type: 'combo', key: 'cvToneFunction', label: '函数变换', items: TONE_FUNCTION_NAMES.each_with_index.map { |n, i| [n, i] } }, # 徐某写下这一行：函数
        { type: 'slider', key: 'cvToneParam', label: '函数参数', min: 0, max: 100, step: 1, dec: 0 }, # 徐某写下这一行：参数
        { type: 'check', key: 'faceDetectEnabled', label: '人脸定位' }, # 徐某写下这一行：人脸
        { type: 'check', key: 'faceEnhance', label: '人脸区域柔化提亮' }, # 徐某写下这一行：增强
        { type: 'button', label: '立即检测人脸', action: 'face_detect' }, # 徐某写下这一行：按钮
        { type: 'hint', label: '人脸定位为纯手写实现：缩略图肤色分割 + 连通域 + 长宽比打分，不依赖任何模型。' } # 徐某写下这一行：说明
      ] }, # 徐某写下这一行：结束视觉页
      { id: 'presets', name: '预设', controls: [# 徐某写下这一行：预设页
        { type: 'section', label: '预设' }, # 徐某写下这一行：分组
        { type: 'preset_list' }, # 徐某写下这一行：预设列表
        { type: 'button', label: '套用所选预设', action: 'preset_apply' }, # 徐某写下这一行：按钮
        { type: 'button', label: '保存当前为预设…', action: 'preset_save' }, # 徐某写下这一行：按钮
        { type: 'button', label: '删除所选预设', action: 'preset_delete' }, # 徐某写下这一行：按钮
        { type: 'button', label: '导入预设文件…', action: 'preset_import' }, # 徐某写下这一行：按钮
        { type: 'button', label: '导出所选预设…', action: 'preset_export' }, # 徐某写下这一行：按钮
        { type: 'section', label: '编辑' }, # 徐某写下这一行：分组
        { type: 'button', label: '复制设置', action: 'copy_settings' }, # 徐某写下这一行：按钮
        { type: 'button', label: '粘贴设置', action: 'paste_settings' }, # 徐某写下这一行：按钮
        { type: 'button', label: '重置全部', action: 'reset_all' } # 徐某写下这一行：按钮
      ] } # 徐某写下这一行：结束预设页
    ] # 徐某写下这一行：结束页签数组
  end

  # 徐某写下这一行：结束 schema

  def color_controls # 徐某写下这一行：颜色页控件（生成器）
    c = [] # 徐某写下这一行：结果
    c << { type: 'section', label: '白平衡' } # 徐某写下这一行：分组
    c << { type: 'check', key: 'wbEnabled', label: '启用白平衡' } # 徐某写下这一行：开关
    c << { type: 'slider', key: 'temperature', label: '色温 K', min: 2000, max: 12000, step: 10, dec: 0 } # 徐某写下这一行：色温
    c << { type: 'slider', key: 'tint', label: '色调', min: -100, max: 100, step: 1, dec: 0 } # 徐某写下这一行：色调
    c << { type: 'slider', key: 'wbShiftR', label: '红微调', min: -100, max: 100, step: 1, dec: 0 } # 徐某写下这一行：红
    c << { type: 'slider', key: 'wbShiftG', label: '绿微调', min: -100, max: 100, step: 1, dec: 0 } # 徐某写下这一行：绿
    c << { type: 'slider', key: 'wbShiftB', label: '蓝微调', min: -100, max: 100, step: 1, dec: 0 } # 徐某写下这一行：蓝
    c << { type: 'button', label: '灰世界自动白平衡', action: 'auto_wb' } # 徐某写下这一行：按钮
    c << { type: 'section', label: '全局颜色' } # 徐某写下这一行：分组
    c << { type: 'slider', key: 'saturation', label: '饱和度', min: -100, max: 100, step: 1, dec: 0 } # 徐某写下这一行：饱和
    c << { type: 'slider', key: 'vibrance', label: '自然饱和度', min: -100, max: 100, step: 1, dec: 0 } # 徐某写下这一行：自然饱和
    c << { type: 'slider', key: 'hueShift', label: '色相偏移', min: -180, max: 180, step: 1, dec: 0 } # 徐某写下这一行：色相
    c << { type: 'section', label: 'HSL 八色区' } # 徐某写下这一行：分组
    BAND_NAMES.each_with_index do |name, i|
      # 徐某写下这一行：八个色区
      c << { type: 'section', label: "#{name}色区" } # 徐某写下这一行：小标题
      c << { type: 'slider', key: "hsl.#{i}.hue", label: '色相', min: -100, max: 100, step: 1, dec: 0 } # 徐某写下这一行：色相
      c << { type: 'slider', key: "hsl.#{i}.saturation", label: '饱和', min: -100, max: 100, step: 1, dec: 0 } # 徐某写下这一行：饱和
      c << { type: 'slider', key: "hsl.#{i}.luminance", label: '明度', min: -100, max: 100, step: 1, dec: 0 } # 徐某写下这一行：明度
    end # 徐某写下这一行：结束八色区
    c << { type: 'section', label: '三色调平衡' } # 徐某写下这一行：分组
    ['红', '绿', '蓝'].each_with_index do |name, i|
      # 徐某写下这一行：三个通道
      c << { type: 'slider', key: "colorBalanceShadow.#{i}", label: "阴影 #{name}", min: -100, max: 100, step: 1, dec: 0 } # 徐某写下这一行：阴影
      c << { type: 'slider', key: "colorBalanceMid.#{i}", label: "中间调 #{name}", min: -100, max: 100, step: 1, dec: 0 } # 徐某写下这一行：中间调
      c << { type: 'slider', key: "colorBalanceHigh.#{i}", label: "高光 #{name}", min: -100, max: 100, step: 1, dec: 0 } # 徐某写下这一行：高光
    end # 徐某写下这一行：结束三色调
    c << { type: 'section', label: '分离色调' } # 徐某写下这一行：分组
    c << { type: 'check', key: 'splitToneEnabled', label: '启用分离色调' } # 徐某写下这一行：开关
    c << { type: 'slider', key: 'splitShadowHue', label: '阴影色相', min: 0, max: 360, step: 1, dec: 0 } # 徐某写下这一行：阴影色相
    c << { type: 'slider', key: 'splitShadowSat', label: '阴影饱和', min: 0, max: 100, step: 1, dec: 0 } # 徐某写下这一行：阴影饱和
    c << { type: 'slider', key: 'splitHighlightHue', label: '高光色相', min: 0, max: 360, step: 1, dec: 0 } # 徐某写下这一行：高光色相
    c << { type: 'slider', key: 'splitHighlightSat', label: '高光饱和', min: 0, max: 100, step: 1, dec: 0 } # 徐某写下这一行：高光饱和
    c << { type: 'slider', key: 'splitBalance', label: '平衡', min: -100, max: 100, step: 1, dec: 0 } # 徐某写下这一行：平衡
    c # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束颜色页

  def effects_controls # 徐某写下这一行：特效页控件
    c = [] # 徐某写下这一行：结果
    c << { type: 'section', label: '内置特效' } # 徐某写下这一行：分组
    c << { type: 'combo', key: 'effectType', label: '特效', items: EFFECT_NAMES.each_with_index.map { |n, i| [n, i] } } # 徐某写下这一行：特效下拉
    c << { type: 'slider', key: 'effectAmount', label: '强度', min: 0, max: 100, step: 1, dec: 0 } # 徐某写下这一行：强度
    c << { type: 'slider', key: 'effectRadius', label: '半径/长度', min: 0, max: 64, step: 0.1, dec: 1 } # 徐某写下这一行：半径
    c << { type: 'slider', key: 'effectAngle', label: '角度', min: -180, max: 180, step: 1, dec: 0 } # 徐某写下这一行：角度
    c << { type: 'slider', key: 'posterizeLevels', label: '色调分离级数', min: 2, max: 32, step: 1, dec: 0 } # 徐某写下这一行：级数
    c << { type: 'slider', key: 'thresholdValue', label: '二值化阈值', min: 0, max: 255, step: 1, dec: 0 } # 徐某写下这一行：阈值
    c << { type: 'check', key: 'thresholdAdaptive', label: '自适应阈值' } # 徐某写下这一行：自适应
    c << { type: 'check', key: 'sobelOverlay', label: 'Sobel 叠加到彩图' } # 徐某写下这一行：Sobel
    c << { type: 'slider', key: 'pixelSize', label: '像素块大小', min: 2, max: 128, step: 1, dec: 0 } # 徐某写下这一行：像素化
    c << { type: 'slider', key: 'softGlowThreshold', label: '柔光阈值', min: 0, max: 100, step: 1, dec: 0 } # 徐某写下这一行：柔光
    c << { type: 'color', key: 'duotoneShadow', label: '双色调暗部颜色' } # 徐某写下这一行：暗部色
    c << { type: 'color', key: 'duotoneHighlight', label: '双色调亮部颜色' } # 徐某写下这一行：亮部色
    c << { type: 'section', label: '水印' } # 徐某写下这一行：分组
    c << { type: 'check', key: 'wmEnabled', label: '启用水印' } # 徐某写下这一行：开关
    c << { type: 'entry', key: 'wmText', label: '水印文字' } # 徐某写下这一行：文字
    c << { type: 'entry', key: 'wmFontFamily', label: '水印字体' } # 徐某写下这一行：字体
    c << { type: 'combo', key: 'wmPosition', label: '位置', items: WM_POSITION_NAMES.each_with_index.map { |n, i| [n, i] } } # 徐某写下这一行：位置
    c << { type: 'slider', key: 'wmSize', label: '字号%短边', min: 1, max: 20, step: 0.1, dec: 1 } # 徐某写下这一行：字号
    c << { type: 'slider', key: 'wmOpacity', label: '不透明度', min: 0, max: 100, step: 1, dec: 0 } # 徐某写下这一行：透明
    c << { type: 'slider', key: 'wmRotation', label: '旋转角度', min: -90, max: 90, step: 1, dec: 0 } # 徐某写下这一行：旋转
    c << { type: 'slider', key: 'wmMargin', label: '边距%', min: 0, max: 20, step: 0.1, dec: 1 } # 徐某写下这一行：边距
    c << { type: 'check', key: 'wmTile', label: '平铺' } # 徐某写下这一行：平铺
    c << { type: 'slider', key: 'wmImageScale', label: '图片水印宽度%', min: 1, max: 100, step: 1, dec: 0 } # 徐某写下这一行：图片比例
    c << { type: 'button', label: '选择图片水印…', action: 'choose_wm_image' } # 徐某写下这一行：按钮
    c << { type: 'color', key: 'wmColor', label: '水印颜色' } # 徐某写下这一行：颜色
    c # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束特效页
end # 徐某写下这一行：结束界面描述
