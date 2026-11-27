# -*- coding: utf-8 -*-
# =============================================================================
# xu_engine.rb —— 渲染引擎：参数表 → 最终图像（Ruby 版）
# 作者：徐某
# 说明：预览与导出共用同一条流水线，保证“所见即所得”。顺序绝对不能乱：
#       几何 → 白平衡 → 曝光 → 胶片/空间 → 明暗/曲线 → 颜色 → 细节 → 特效
#       → 视觉工具 → 颗粒 → 水印 → 色彩空间 → 缩放。
#       徐某把这条顺序写在便签上贴在显示器边，谁打乱它他就跟谁急。
# =============================================================================

require 'date' # 徐某写下这一行：文件名模板的日期时间
require 'fileutils' # 徐某写下这一行：目录操作
require_relative 'xu_math' # 徐某写下这一行：公共数学
require_relative 'xu_params' # 徐某写下这一行：曲线采样
require_relative 'xu_bitmap' # 徐某写下这一行：位图
require_relative 'xu_ops' # 徐某写下这一行：像素算子
require_relative 'xu_film' # 徐某写下这一行：胶片库
require_relative 'xu_gdi' # 徐某写下这一行：文字水印渲染

module XuEngine # 徐某写下这一行：引擎模块
  module_function # 徐某写下这一行：模块方法

  def apply_geometry(source, p)
    # 徐某写下这一行：几何变换
    image = source # 徐某写下这一行：当前图
    image = image.rotate_quarter(p.quarterTurns) if p.quarterTurns % 4 != 0 # 徐某写下这一行：90 度旋转
    image = image.flip(p.flipH, p.flipV) if p.flipH || p.flipV # 徐某写下这一行：翻转
    image = image.rotate_free(p.straighten) if p.straighten.abs > 1e-6 # 徐某写下这一行：任意角校正
    if p.cropEnabled # 徐某写下这一行：裁剪
      x = XuMath.clamp(p.cropX, 0.0, 0.999) # 徐某写下这一行：左
      y = XuMath.clamp(p.cropY, 0.0, 0.999) # 徐某写下这一行：上
      w = XuMath.clamp(p.cropW, 0.001, 1 - x) # 徐某写下这一行：宽
      h = XuMath.clamp(p.cropH, 0.001, 1 - y) # 徐某写下这一行：高
      sx = XuMath.clamp_int((x * image.width).round, 0, image.width - 1) # 徐某写下这一行：像素左
      sy = XuMath.clamp_int((y * image.height).round, 0, image.height - 1) # 徐某写下这一行：像素上
      sw = XuMath.clamp_int((w * image.width).round, 1, image.width - sx) # 徐某写下这一行：像素宽
      sh = XuMath.clamp_int((h * image.height).round, 1, image.height - sy) # 徐某写下这一行：像素高
      image = image.crop(sx, sy, sw, sh) # 徐某写下这一行：裁剪
    end # 徐某写下这一行：结束裁剪
    image # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束几何

  def apply_adjustments(source, p, preview = false)
    # 徐某写下这一行：明暗/胶片/颜色/细节
    image = source # 徐某写下这一行：当前图
    image = XuOps.apply_white_balance(image, p.temperature, p.tint, p.wbShiftR, p.wbShiftG, p.wbShiftB) if p.wbEnabled # 徐某写下这一行：白平衡
    image = XuOps.apply_exposure(image, p.exposure) if p.exposure.abs > 1e-6 # 徐某写下这一行：曝光
    image = XuFilm.apply(image, p, preview) # 徐某写下这一行：胶片
    image = XuOps.scene_latitude(image, p.sceneHighRoom, p.sceneShadowRoom, p.sceneRolloff) if p.sceneLatitudeEnabled # 徐某写下这一行：宽容度
    image = XuOps.gaussian_blur(image, [0.4, p.lensBlur * 0.15].max) if p.lensBlur > 0 # 徐某写下这一行：镜头柔化
    image = XuOps.contrast_mask(image, p.contrastMaskHighlights, p.contrastMaskShadows) if p.contrastMaskEnabled # 徐某写下这一行：对比遮罩
    image = XuOps.halation(image, p.halationAmount, p.halationScale, p.halationProtect) if p.halationEnabled # 徐某写下这一行：光晕
    image = XuOps.glare(image, p.glareAmount, p.glareThreshold) if p.glareEnabled # 徐某写下这一行：眩光
    image = XuOps.diffusion(image, p.diffusionType, p.diffusionStrength) if p.diffusionEnabled # 徐某写下这一行：柔光镜
    image = XuOps.apply_brightness_contrast(image, p.brightness, p.contrast) # 徐某写下这一行：亮度对比
    image = XuOps.apply_highlights_shadows(image, p.highlights, p.shadows) # 徐某写下这一行：高光阴影
    need_lut = p.blackPoint.abs > 1e-6 || (p.whitePoint - 1).abs > 1e-6 || (p.gamma - 1).abs > 1e-6 || p.whites.abs > 1e-6 || p.blacks.abs > 1e-6 || p.curve.enabled # 徐某写下这一行：是否需要合成 LUT
    if need_lut # 徐某写下这一行：需要
      base_lut = Array.new(256) # 徐某写下这一行：基础映射
      256.times do |i|
        # 徐某写下这一行：逐级
        v = i / 255.0 # 徐某写下这一行：归一
        v = (v - p.blackPoint) / [1e-4, p.whitePoint - p.blackPoint].max # 徐某写下这一行：黑白场
        v = XuMath.clamp(v, 0.0, 1.0) # 徐某写下这一行：钳制
        v += (p.whites / 100.0) * 0.35 * v * v * v # 徐某写下这一行：白阶
        v += (p.blacks / 100.0) * 0.35 * (1 - v) * (1 - v) * (1 - v) # 徐某写下这一行：黑阶
        v = XuMath.clamp(v, 0.0, 1.0) # 徐某写下这一行：再钳制
        v = v ** (1.0 / [0.05, p.gamma].max) if (p.gamma - 1).abs > 1e-6 # 徐某写下这一行：伽马
        base_lut[i] = XuMath.clamp_int((v * 255.0).round, 0, 255) # 徐某写下这一行：写表
      end # 徐某写下这一行：结束
      if p.curve.enabled # 徐某写下这一行：曲线
        master = XuParams.build_curve_lut(p.curve.rgb) # 徐某写下这一行：主曲线
        red = XuParams.build_curve_lut(p.curve.red) # 徐某写下这一行：红
        green = XuParams.build_curve_lut(p.curve.green) # 徐某写下这一行：绿
        blue = XuParams.build_curve_lut(p.curve.blue) # 徐某写下这一行：蓝
        red_lut = Array.new(256) { |i| red[master[base_lut[i]]] } # 徐某写下这一行：红组合
        green_lut = Array.new(256) { |i| green[master[base_lut[i]]] } # 徐某写下这一行：绿组合
        blue_lut = Array.new(256) { |i| blue[master[base_lut[i]]] } # 徐某写下这一行：蓝组合
      else
        # 徐某写下这一行：无曲线
        red_lut = base_lut # 徐某写下这一行：红
        green_lut = base_lut # 徐某写下这一行：绿
        blue_lut = base_lut # 徐某写下这一行：蓝
      end # 徐某写下这一行：结束曲线
      image = XuOps.apply_channel_luts(image, red_lut, green_lut, blue_lut) # 徐某写下这一行：应用
    end # 徐某写下这一行：结束 LUT
    image = XuOps.apply_color_adjust(image, p.saturation, p.vibrance, p.hueShift) if p.saturation.abs > 1e-6 || p.vibrance.abs > 1e-6 || p.hueShift.abs > 1e-6 # 徐某写下这一行：饱和色相
    any_hsl = p.hsl.any? { |b| b.hue.abs > 1e-6 || b.saturation.abs > 1e-6 || b.luminance.abs > 1e-6 } # 徐某写下这一行：是否有 HSL
    image = XuOps.apply_hsl_bands(image, p.hsl.map(&:hue), p.hsl.map(&:saturation), p.hsl.map(&:luminance)) if any_hsl # 徐某写下这一行：八色区
    balance_sum = p.colorBalanceShadow.sum(&:abs) + p.colorBalanceMid.sum(&:abs) + p.colorBalanceHigh.sum(&:abs) # 徐某写下这一行：颜色平衡总和
    image = XuOps.apply_color_balance(image, p.colorBalanceShadow, p.colorBalanceMid, p.colorBalanceHigh) if balance_sum > 1e-6 # 徐某写下这一行：三色调
    image = XuOps.apply_split_tone(image, p.splitShadowHue, p.splitShadowSat, p.splitHighlightHue, p.splitHighlightSat, p.splitBalance) if p.splitToneEnabled # 徐某写下这一行：分离色调
    image = XuOps.dehaze(image, p.dehaze) if p.dehaze.abs > 1e-6 # 徐某写下这一行：去雾
    image = XuOps.clarity(image, p.clarity, [3, [image.width, image.height].min / 60].max) if p.clarity.abs > 1e-6 # 徐某写下这一行：清晰度
    image = XuOps.unsharp_mask(image, 1.2, p.texture / 100.0, 0) if p.texture.abs > 1e-6 # 徐某写下这一行：纹理
    image = XuOps.unsharp_mask(image, p.sharpenRadius, p.sharpenAmount / 100.0 * 1.5, p.sharpenThreshold) if p.sharpenAmount > 0 # 徐某写下这一行：锐化
    image = XuOps.denoise(image, p.denoiseLuma, p.denoiseChroma) if p.denoiseLuma > 0 || p.denoiseChroma > 0 # 徐某写下这一行：降噪
    image = XuOps.vignette(image, p.vignetteAmount, p.vignetteMidpoint, p.vignetteFeather) if p.vignetteEnabled # 徐某写下这一行：暗角
    image # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束调整

  def apply_effects(source, p)
    # 徐某写下这一行：内置特效
    return source if p.effectType.to_i.zero? # 徐某写下这一行：无特效
    amount = XuMath.clamp(p.effectAmount, 0, 100) / 100.0 # 徐某写下这一行：强度
    t = p.effectType.to_i # 徐某写下这一行：类型
    case t # 徐某写下这一行：分发
    when 1 then XuOps.gaussian_blur(source, [0.5, p.effectRadius * amount * 3.0].max) # 徐某写下这一行：高斯模糊
    when 2 then XuOps.motion_blur(source, p.effectAngle, [2, (p.effectRadius * amount * 4.0).to_i].max) # 徐某写下这一行：动感模糊
    when 3 then XuOps.radial_blur(source, p.effectAmount.to_i) # 徐某写下这一行：径向模糊
    when 4 then XuOps.pixelate(source, [2, p.pixelSize.to_i].max) # 徐某写下这一行：像素化
    when 5 then XuOps.posterize(source, p.posterizeLevels) # 徐某写下这一行：色调分离
    when 6 then XuOps.pseudo_color(source) # 徐某写下这一行：伪彩色
    when 7 then p.sobelOverlay ? XuOps.sobel_overlay(source, p.thresholdValue, 0.85) : XuOps.sobel(source) # 徐某写下这一行：Sobel
    when 8 then p.thresholdAdaptive ? XuOps.threshold_adaptive(source)[0] : XuOps.threshold_fixed(source, p.thresholdValue) # 徐某写下这一行：二值化
    when 9 then XuOps.emboss(source) # 徐某写下这一行：浮雕
    when 10 then XuOps.soft_glow(source, p.softGlowThreshold, p.effectAmount, [2.0, p.effectRadius].max) # 徐某写下这一行：柔光
    when 11 then XuOps.duotone(source, p.duotoneShadow, p.duotoneHighlight) # 徐某写下这一行：双色调
    when 12 then XuOps.sketch(source) # 徐某写下这一行：素描
    when 13 then XuOps.invert(source) # 徐某写下这一行：反色
    else source # 徐某写下这一行：其它原样
    end # 徐某写下这一行：结束分发
  end

  # 徐某写下这一行：结束特效

  def apply_cv_tools(source, p)
    # 徐某写下这一行：视觉工具
    face_rect = nil # 徐某写下这一行：人脸框
    image = source # 徐某写下这一行：当前图
    return [image, face_rect] unless p.cvEnabled # 徐某写下这一行：未启用
    image = XuOps.to_grayscale(image, p.grayWeightR, p.grayWeightG, p.grayWeightB) if p.cvUseGray # 徐某写下这一行：灰度
    image = XuOps.mean_filter(image, p.meanRadius) if p.meanRadius > 0 # 徐某写下这一行：均值
    image = XuOps.apply_gamma(image, p.cvGamma) if (p.cvGamma - 1).abs > 1e-6 # 徐某写下这一行：伽马
    case p.cvToneFunction.to_i # 徐某写下这一行：函数变换
    when 0 then image = XuOps.tone_log(image, [0.01, p.cvToneParam / 100.0].max) # 徐某写下这一行：对数
    when 1 then image = XuOps.invert(image) # 徐某写下这一行：反色
    when 2 then image = XuOps.contrast_stretch(image, p.cvToneParam) # 徐某写下这一行：分段线性
    when 3 then image = XuOps.posterize(image, [2, p.cvToneParam / 10].max) # 徐某写下这一行：色调分离
    when 4 then image = XuOps.pseudo_color(image) # 徐某写下这一行：伪彩色
    end # 徐某写下这一行：结束变换
    if p.faceDetectEnabled || p.faceEnhance # 徐某写下这一行：人脸
      face = detect_largest_face(image) # 徐某写下这一行：检测
      face_rect = face # 徐某写下这一行：记录
      if p.faceEnhance && face && face[2] > 4 && face[3] > 4 # 徐某写下这一行：增强
        fx, fy, fw, fh = face # 徐某写下这一行：拆框
        region = image.crop(fx, fy, fw, fh) # 徐某写下这一行：抠脸
        region = XuOps.denoise(region, 28, 18) # 徐某写下这一行：轻柔降噪
        region = XuOps.soft_glow(region, 45, 18, [2.0, fw / 30.0].max) # 徐某写下这一行：柔光
        double_blend(image, region, fx, fy, 0.85) # 徐某写下这一行：混回
      end # 徐某写下这一行：结束增强
    end # 徐某写下这一行：结束人脸
    [image, face_rect] # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束视觉

  def double_blend(dst, patch, ox, oy, opacity)
    # 徐某写下这一行：补丁混回
    x0 = [0, ox].max # 徐某写下这一行：起点
    y0 = [0, oy].max # 徐某写下这一行：起点
    x1 = [dst.width, ox + patch.width].min # 徐某写下这一行：终点
    y1 = [dst.height, oy + patch.height].min # 徐某写下这一行：终点
    return if x1 <= x0 || y1 <= y0 # 徐某写下这一行：越界
    (y0...y1).each do |y|
      # 徐某写下这一行：逐行
      (x0...x1).each do |x|
        # 徐某写下这一行：逐列
        p = patch.rgba_at(x - ox, y - oy) # 徐某写下这一行：补丁像素
        base = (y * dst.width + x) * 4 # 徐某写下这一行：目标下标
        3.times do |c|
          # 徐某写下这一行：三通道
          v = dst.data.getbyte(base + c) * (1 - opacity) + p[c] * opacity # 徐某写下这一行：混合
          dst.data.setbyte(base + c, XuMath.clamp_int(v.round, 0, 255)) # 徐某写下这一行：写回
        end # 徐某写下这一行：结束通道
      end # 徐某写下这一行：结束列
    end # 徐某写下这一行：结束行
  end

  # 徐某写下这一行：结束混合

  def detect_largest_face(image)
    # 徐某写下这一行：纯手写人脸定位
    sw = [160, image.width].min # 徐某写下这一行：缩略宽
    sh = [160, image.height].min # 徐某写下这一行：缩略高
    small = image.resample(sw, sh) # 徐某写下这一行：缩小
    mask = Array.new(sw * sh, false) # 徐某写下这一行：肤色掩膜
    y = 0 # 徐某写下这一行：行
    while y < sh # 徐某写下这一行：逐行
      x = 0 # 徐某写下这一行：列
      while x < sw # 徐某写下这一行：逐列
        i = (y * sw + x) * 4 # 徐某写下这一行：下标
        r = small.data.getbyte(i) # 徐某写下这一行：红
        g = small.data.getbyte(i + 1) # 徐某写下这一行：绿
        b = small.data.getbyte(i + 2) # 徐某写下这一行：蓝
        cb = 128 - 0.168736 * r - 0.331264 * g + 0.5 * b # 徐某写下这一行：YCbCr 蓝差
        cr = 128 + 0.5 * r - 0.418688 * g - 0.081312 * b # 徐某写下这一行：YCbCr 红差
        mask[y * sw + x] = cb >= 77 && cb <= 127 && cr >= 133 && cr <= 173 && r > 60 && g > 30 # 徐某写下这一行：肤色判断
        x += 1 # 徐某写下这一行：下一个
      end # 徐某写下这一行：结束列
      y += 1 # 徐某写下这一行：下一行
    end # 徐某写下这一行：结束行
    visited = Array.new(sw * sh, false) # 徐某写下这一行：访问标记
    best = nil # 徐某写下这一行：最佳框
    best_area = 0 # 徐某写下这一行：最佳面积
    sy = 0 # 徐某写下这一行：行
    while sy < sh # 徐某写下这一行：逐行
      sx = 0 # 徐某写下这一行：列
      while sx < sw # 徐某写下这一行：逐列
        idx = sy * sw + sx # 徐某写下这一行：下标
        if mask[idx] && !visited[idx] # 徐某写下这一行：新连通域
          queue = [[sx, sy]] # 徐某写下这一行：BFS 队列
          visited[idx] = true # 徐某写下这一行：标记
          min_x = max_x = sx # 徐某写下这一行：边界
          min_y = max_y = sy # 徐某写下这一行：边界
          area = 0 # 徐某写下这一行：面积
          head = 0 # 徐某写下这一行：队头
          while head < queue.length # 徐某写下这一行：遍历
            cx, cy = queue[head] # 徐某写下这一行：取点
            head += 1 # 徐某写下这一行：队头后移
            area += 1 # 徐某写下这一行：计数
            min_x = cx if cx < min_x # 徐某写下这一行：更新
            max_x = cx if cx > max_x # 徐某写下这一行：更新
            min_y = cy if cy < min_y # 徐某写下这一行：更新
            max_y = cy if cy > max_y # 徐某写下这一行：更新
            dy = -1 # 徐某写下这一行：8 邻域
            while dy <= 1 # 徐某写下这一行：8 邻域
              dx = -1 # 徐某写下这一行：8 邻域
              while dx <= 1 # 徐某写下这一行：8 邻域
                nx = cx + dx # 徐某写下这一行：邻域
                ny = cy + dy # 徐某写下这一行：邻域
                if nx >= 0 && nx < sw && ny >= 0 && ny < sh # 徐某写下这一行：边界
                  ni = ny * sw + nx # 徐某写下这一行：下标
                  if mask[ni] && !visited[ni] # 徐某写下这一行：未访问肤色
                    visited[ni] = true # 徐某写下这一行：标记
                    queue << [nx, ny] # 徐某写下这一行：入队
                  end # 徐某写下这一行：结束判断
                end # 徐某写下这一行：结束边界
                dx += 1 # 徐某写下这一行：下一个
              end # 徐某写下这一行：结束列
              dy += 1 # 徐某写下这一行：下一个
            end # 徐某写下这一行：结束行
          end # 徐某写下这一行：结束连通域
          ww = max_x - min_x + 1 # 徐某写下这一行：宽
          hh = max_y - min_y + 1 # 徐某写下这一行：高
          aspect = ww.to_f / [1, hh].max # 徐某写下这一行：长宽比
          if area > best_area && area > 40 && aspect > 0.45 && aspect < 1.3 && hh >= ww * 0.7 # 徐某写下这一行：打分
            best_area = area # 徐某写下这一行：更新
            best = [min_x, min_y, ww, hh] # 徐某写下这一行：更新框
          end # 徐某写下这一行：结束打分
        end # 徐某写下这一行：结束连通域判断
        sx += 1 # 徐某写下这一行：下一列
      end # 徐某写下这一行：结束列
      sy += 1 # 徐某写下这一行：下一行
    end # 徐某写下这一行：结束行
    return nil if best.nil? # 徐某写下这一行：没找到
    scale_x = [1, image.width / sw].max # 徐某写下这一行：横向比例
    scale_y = [1, image.height / sh].max # 徐某写下这一行：纵向比例
    fx = best[0] * scale_x # 徐某写下这一行：放大 x
    fy = best[1] * scale_y # 徐某写下这一行：放大 y
    fw = best[2] * scale_x # 徐某写下这一行：放大宽
    fh = best[3] * scale_y # 徐某写下这一行：放大高
    fx = XuMath.clamp_int(fx - fw / 10, 0, image.width - 1) # 徐某写下这一行：扩边
    fy = XuMath.clamp_int(fy - fh / 10, 0, image.height - 1) # 徐某写下这一行：扩边
    fw = XuMath.clamp_int(fw + fw / 5, 1, image.width - fx) # 徐某写下这一行：扩宽
    fh = XuMath.clamp_int(fh + fh / 5, 1, image.height - fy) # 徐某写下这一行：扩高
    [fx, fy, fw, fh] # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束人脸

  def apply_watermark(source, p)
    # 徐某写下这一行：水印
    return source unless p.wmEnabled # 徐某写下这一行：未启用
    has_text = !p.wmText.to_s.strip.empty? # 徐某写下这一行：有文字
    wm_image = nil # 徐某写下这一行：图片水印
    if !p.wmImagePath.to_s.empty? && File.file?(p.wmImagePath) # 徐某写下这一行：路径有效
      wm_image = XuBitmap.from_file(p.wmImagePath) rescue nil # 徐某写下这一行：读图失败忽略
    end # 徐某写下这一行：结束图片判断
    return source if !has_text && wm_image.nil? # 徐某写下这一行：没内容
    w = source.width # 徐某写下这一行：宽
    h = source.height # 徐某写下这一行：高
    short_edge = [1, [w, h].min].max # 徐某写下这一行：短边
    margin = (p.wmMargin / 100.0 * short_edge).round # 徐某写下这一行：边距
    opacity = XuMath.clamp(p.wmOpacity / 100.0, 0.0, 1.0) # 徐某写下这一行：不透明度
    alpha = XuMath.clamp_int((255 * opacity * (XuMath.a_of(p.wmColor) / 255.0)).round, 0, 255) # 徐某写下这一行：最终 alpha
    base = source.clone # 徐某写下这一行：底图
    if has_text # 徐某写下这一行：文字水印
      pixel = [6, (short_edge * p.wmSize / 100.0).round].max # 徐某写下这一行：字号
      res = XuGdi.render_text_rgba(p.wmText, p.wmFontFamily, pixel, XuMath.r_of(p.wmColor), XuMath.g_of(p.wmColor), XuMath.b_of(p.wmColor), 255) # 徐某写下这一行：渲染文字
      if res # 徐某写下这一行：渲染成功
        text_bmp = XuBitmap.new(res[0], res[1], res[2]) # 徐某写下这一行：文字位图
        multiply_alpha!(text_bmp, alpha / 255.0) # 徐某写下这一行：乘透明度
        text_bmp = text_bmp.rotate_free(-p.wmRotation) if p.wmRotation.abs > 1e-6 # 徐某写下这一行：旋转
        if p.wmTile # 徐某写下这一行：平铺
          step_x = [1, text_bmp.width + short_edge / 18].max # 徐某写下这一行：水平间距
          step_y = [1, text_bmp.height + short_edge / 40].max # 徐某写下这一行：垂直间距
          yy = -text_bmp.height # 徐某写下这一行：起点
          while yy < h # 徐某写下这一行：逐行
            xx = -text_bmp.width # 徐某写下这一行：起点
            while xx < w # 徐某写下这一行：逐列
              base.draw_bitmap!(text_bmp, xx, yy, 1.0) # 徐某写下这一行：绘制
              xx += step_x # 徐某写下这一行：步进
            end # 徐某写下这一行：结束列
            yy += step_y # 徐某写下这一行：步进
          end # 徐某写下这一行：结束行
        else
          # 徐某写下这一行：单点
          pos = p.wmPosition.to_i # 徐某写下这一行：位置
          x = margin # 徐某写下这一行：默认左
          y = margin # 徐某写下这一行：默认上
          x = (w - text_bmp.width) / 2 if [1, 4, 7].include?(pos) # 徐某写下这一行：居中
          x = w - text_bmp.width - margin if [2, 5, 8].include?(pos) # 徐某写下这一行：靠右
          y = (h - text_bmp.height) / 2 if [3, 4, 5].include?(pos) # 徐某写下这一行：垂直居中
          y = h - text_bmp.height - margin if [6, 7, 8].include?(pos) # 徐某写下这一行：靠下
          base.draw_bitmap!(text_bmp, x, y, 1.0) # 徐某写下这一行：合成
        end # 徐某写下这一行：结束单点
      end # 徐某写下这一行：结束渲染判断
    end # 徐某写下这一行：结束文字
    if wm_image # 徐某写下这一行：图片水印
      target_w = [8, (w * p.wmImageScale / 100.0).round].max # 徐某写下这一行：目标宽
      target_h = [1, (wm_image.height * target_w.to_f / wm_image.width).round].max # 徐某写下这一行：目标高
      scaled = wm_image.resample(target_w, target_h) # 徐某写下这一行：缩放
      multiply_alpha!(scaled, opacity) # 徐某写下这一行：透明度
      pos = p.wmPosition.to_i # 徐某写下这一行：位置
      x = margin # 徐某写下这一行：默认左
      y = margin # 徐某写下这一行：默认上
      x = (w - target_w) / 2 if [1, 4, 7].include?(pos) # 徐某写下这一行：居中
      x = w - target_w - margin if [2, 5, 8].include?(pos) # 徐某写下这一行：靠右
      y = (h - target_h) / 2 if [3, 4, 5].include?(pos) # 徐某写下这一行：垂直居中
      y = h - target_h - margin if [6, 7, 8].include?(pos) # 徐某写下这一行：靠下
      base.draw_bitmap!(scaled, x, y, 1.0) # 徐某写下这一行：合成
    end # 徐某写下这一行：结束图片
    base # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束水印

  def multiply_alpha!(bmp, factor)
    # 徐某写下这一行：整体乘 alpha
    n = bmp.width * bmp.height # 徐某写下这一行：像素数
    i = 0 # 徐某写下这一行：下标
    while i < n # 徐某写下这一行：逐像素
      base = i * 4 # 徐某写下这一行：基址
      bmp.data.setbyte(base + 3, XuMath.clamp_int((bmp.data.getbyte(base + 3) * factor).round, 0, 255)) # 徐某写下这一行：乘
      i += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束
    bmp # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束乘 alpha

  def render_pipeline(source, p, preview = false)
    # 徐某写下这一行：完整流水线
    image = apply_geometry(source, p) # 徐某写下这一行：1 几何
    image = apply_adjustments(image, p, preview) # 徐某写下这一行：2 调整
    image = apply_effects(image, p) # 徐某写下这一行：3 特效
    image, face_rect = apply_cv_tools(image, p) # 徐某写下这一行：4 视觉
    image = XuOps.film_grain(image, p.grainAmount, p.grainSize, p.grainRoughness, p.grainColor) if p.grainEnabled # 徐某写下这一行：5 颗粒
    image = apply_watermark(image, p) # 徐某写下这一行：6 水印
    image = XuOps.convert_color_space(image, p.colorSpace) if p.colorSpace && p.colorSpace.downcase != 'srgb' # 徐某写下这一行：7 色彩空间
    if p.resizeEnabled # 徐某写下这一行：8 缩放
      tw = p.resizeWidth.to_i # 徐某写下这一行：目标宽
      th = p.resizeHeight.to_i # 徐某写下这一行：目标高
      if p.resizeKeepAspect # 徐某写下这一行：保持比例
        if tw > 0 && th <= 0 # 徐某写下这一行：只给宽
          th = (image.height * tw.to_f / image.width).round # 徐某写下这一行：算高
        elsif th > 0 && tw <= 0 # 徐某写下这一行：只给高
          tw = (image.width * th.to_f / image.height).round # 徐某写下这一行：算宽
        elsif tw > 0 && th > 0 # 徐某写下这一行：都给以宽为准
          th = (image.height * tw.to_f / image.width).round # 徐某写下这一行：按宽
        end # 徐某写下这一行：结束比例
      end # 徐某写下这一行：结束比例判断
      if tw > 0 || th > 0 # 徐某写下这一行：有效
        tw = image.width if tw <= 0 # 徐某写下这一行：兜底
        th = image.height if th <= 0 # 徐某写下这一行：兜底
        image = image.resample(tw, th) # 徐某写下这一行：缩放
      end # 徐某写下这一行：结束缩放
    end # 徐某写下这一行：结束缩放开关
    [image, face_rect] # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束流水线

  def export_cube_lut(p, path, size = 33)
    # 徐某写下这一行：导出 .cube
    n = XuMath.clamp_int(size, 2, 64) # 徐某写下这一行：LUT 边长
    grid = XuBitmap.new(n * n, n, nil, 255) # 徐某写下这一行：网格图
    b = 0 # 徐某写下这一行：蓝
    while b < n # 徐某写下这一行：蓝外层
      gg = 0 # 徐某写下这一行：绿
      while gg < n # 徐某写下这一行：绿中层
        r = 0 # 徐某写下这一行：红
        while r < n # 徐某写下这一行：红内层
          grid.set_rgba(r, b * n + gg, (255.0 * r / (n - 1)).round, (255.0 * gg / (n - 1)).round, (255.0 * b / (n - 1)).round, 255) # 徐某写下这一行：写网格
          r += 1 # 徐某写下这一行：下一个
        end # 徐某写下这一行：结束红
        gg += 1 # 徐某写下这一行：下一个
      end # 徐某写下这一行：结束绿
      b += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束蓝
    q = p.clone # 徐某写下这一行：只保留逐像素参数
    q.quarterTurns = 0 # 徐某写下这一行：关几何
    q.straighten = 0.0 # 徐某写下这一行：关角度
    q.flipH = false # 徐某写下这一行：关翻转
    q.flipV = false # 徐某写下这一行：关翻转
    q.cropEnabled = false # 徐某写下这一行：关裁剪
    q.resizeEnabled = false # 徐某写下这一行：关缩放
    q.grainEnabled = false # 徐某写下这一行：关颗粒
    q.halationEnabled = false # 徐某写下这一行：关光晕
    q.glareEnabled = false # 徐某写下这一行：关眩光
    q.diffusionEnabled = false # 徐某写下这一行：关柔光镜
    q.contrastMaskEnabled = false # 徐某写下这一行：关对比遮罩
    q.sceneLatitudeEnabled = false # 徐某写下这一行：关宽容度
    q.vignetteEnabled = false # 徐某写下这一行：关暗角
    q.lensBlur = 0.0 # 徐某写下这一行：关镜头柔化
    q.sharpenAmount = 0.0 # 徐某写下这一行：关锐化
    q.denoiseLuma = 0.0 # 徐某写下这一行：关降噪
    q.denoiseChroma = 0.0 # 徐某写下这一行：关降噪
    q.clarity = 0.0 # 徐某写下这一行：关清晰度
    q.texture = 0.0 # 徐某写下这一行：关纹理
    q.dehaze = 0.0 # 徐某写下这一行：关去雾
    q.wmEnabled = false # 徐某写下这一行：关水印
    q.effectType = 0 # 徐某写下这一行：关特效
    q.cvEnabled = false # 徐某写下这一行：关 CV
    q.colorSpace = 'sRGB' # 徐某写下这一行：按 sRGB 烘焙
    rendered, = render_pipeline(grid, q, false) # 徐某写下这一行：跑管线
    lines = ['TITLE "XuVision Studio LUT"', "LUT_3D_SIZE #{n}", 'DOMAIN_MIN 0.0 0.0 0.0', 'DOMAIN_MAX 1.0 1.0 1.0'] # 徐某写下这一行：文件头
    bb = 0 # 徐某写下这一行：蓝
    while bb < n # 徐某写下这一行：蓝外层
      g2 = 0 # 徐某写下这一行：绿
      while g2 < n # 徐某写下这一行：绿
        rr = 0 # 徐某写下这一行：红
        while rr < n # 徐某写下这一行：红
          px = rendered.rgba_at(rr, bb * n + g2) # 徐某写下这一行：取像素
          lines << format('%.6f %.6f %.6f', px[0] / 255.0, px[1] / 255.0, px[2] / 255.0) # 徐某写下这一行：三通道
          rr += 1 # 徐某写下这一行：下一个
        end # 徐某写下这一行：结束红
        g2 += 1 # 徐某写下这一行：下一个
      end # 徐某写下这一行：结束绿
      bb += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束蓝
    File.write(path, lines.join("\n") + "\n", encoding: 'UTF-8') # 徐某写下这一行：写文件
    [true, ''] # 徐某写下这一行：成功
  rescue StandardError => e # 徐某写下这一行：失败
    [false, e.message] # 徐某写下这一行：返回错误
  end

  # 徐某写下这一行：结束 LUT

  def save_tiff16(image, path)
    # 徐某写下这一行：手写 16 位未压缩 TIFF
    w = image.width # 徐某写下这一行：宽
    h = image.height # 徐某写下这一行：高
    data_size = w * h * 3 * 2 # 徐某写下这一行：数据字节数
    entries = 11 # 徐某写下这一行：IFD 条目数
    ifd_offset = 8 # 徐某写下这一行：IFD 偏移
    extra_offset = ifd_offset + 2 + entries * 12 + 4 # 徐某写下这一行：附加数据起点
    bits_offset = extra_offset # 徐某写下这一行：BitsPerSample 位置
    strip_offset = bits_offset + 6 # 徐某写下这一行：像素数据起点
    File.open(path, 'wb') do |f|
      # 徐某写下这一行：二进制写
      f.write('II') # 徐某写下这一行：小端
      f.write([42].pack('v')) # 徐某写下这一行：魔数
      f.write([ifd_offset].pack('V')) # 徐某写下这一行：IFD 偏移
      f.write([entries].pack('v')) # 徐某写下这一行：条目数
      entry = lambda do |tag, typ, cnt, value|
        # 徐某写下这一行：写条目
        f.write([tag, typ, cnt, value].pack('vvVV')) # 徐某写下这一行：12 字节
      end # 徐某写下这一行：结束条目
      entry.call(256, 4, 1, w) # 徐某写下这一行：宽
      entry.call(257, 4, 1, h) # 徐某写下这一行：高
      entry.call(258, 3, 3, bits_offset) # 徐某写下这一行：每样本位数
      entry.call(259, 3, 1, 1) # 徐某写下这一行：不压缩
      entry.call(262, 3, 1, 2) # 徐某写下这一行：RGB
      entry.call(273, 4, 1, strip_offset) # 徐某写下这一行：数据偏移
      entry.call(277, 3, 1, 3) # 徐某写下这一行：三样本
      entry.call(278, 4, 1, h) # 徐某写下这一行：每带行数
      entry.call(279, 4, 1, data_size) # 徐某写下这一行：数据字节数
      entry.call(284, 3, 1, 1) # 徐某写下这一行：平面配置
      entry.call(274, 3, 1, 1) # 徐某写下这一行：方向
      f.write([0].pack('V')) # 徐某写下这一行：下一个 IFD
      f.write([16, 16, 16].pack('v3')) # 徐某写下这一行：BitsPerSample
      s = image.data # 徐某写下这一行：RGBA
      row = Array.new(w * 3) # 徐某写下这一行：一行 RGB16
      y = 0 # 徐某写下这一行：行
      while y < h # 徐某写下这一行：逐行
        x = 0 # 徐某写下这一行：列
        while x < w # 徐某写下这一行：逐列
          base = (y * w + x) * 4 # 徐某写下这一行：源下标
          row[x * 3] = s.getbyte(base) * 257 # 徐某写下这一行：红 8→16
          row[x * 3 + 1] = s.getbyte(base + 1) * 257 # 徐某写下这一行：绿
          row[x * 3 + 2] = s.getbyte(base + 2) * 257 # 徐某写下这一行：蓝
          x += 1 # 徐某写下这一行：下一个
        end # 徐某写下这一行：结束列
        f.write(row.pack('v*')) # 徐某写下这一行：写一行
        y += 1 # 徐某写下这一行：下一行
      end # 徐某写下这一行：结束行
    end # 徐某写下这一行：结束文件
    true # 徐某写下这一行：成功
  end

  # 徐某写下这一行：结束 TIFF16

  def build_export_file_name(pattern, source_path, p, index)
    # 徐某写下这一行：文件名模板
    name = File.basename((source_path || 'image').to_s, '.*') # 徐某写下这一行：原名
    film = XuFilm.find_film(p.filmStock) # 徐某写下这一行：胶片
    paper = XuFilm.find_print(p.printStock) # 徐某写下这一行：相纸
    result = (pattern.to_s.empty? ? '%name%' : pattern.to_s) # 徐某写下这一行：模板兜底
    result = result.gsub('%name%', name) # 徐某写下这一行：原名
    result = result.gsub('%film%', film ? film[:id] : 'none') # 徐某写下这一行：胶片
    result = result.gsub('%paper%', paper ? paper[:id] : 'none') # 徐某写下这一行：相纸
    now = Time.now # 徐某写下这一行：现在
    result = result.gsub('%date%', now.strftime('%Y%m%d')) # 徐某写下这一行：日期
    result = result.gsub('%time%', now.strftime('%H%M%S')) # 徐某写下这一行：时间
    result = result.gsub('%index%', format('%04d', index.to_i)) # 徐某写下这一行：序号
    result # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束模板
end # 徐某写下这一行：结束引擎
