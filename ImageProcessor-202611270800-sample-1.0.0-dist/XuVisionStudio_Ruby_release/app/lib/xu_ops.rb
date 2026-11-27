# -*- coding: utf-8 -*-
# =============================================================================
# xu_ops.rb —— 手写像素算子库（Ruby 版）
# 作者：徐某
# 说明：照 C#/Python 参考实现逐条翻译，没有调用 OpenCV 或 ImageMagick。
#       每个函数都按规格里的公式做，输入输出都是 XuBitmap，只改 RGB，alpha 原样保留。
#       纯 Ruby 逐像素循环比 numpy 慢，所以预览用降采样；导出仍是全尺寸。
# =============================================================================

require_relative 'xu_math' # 徐某写下这一行：钳制、sRGB、HSV、色温
require_relative 'xu_bitmap' # 徐某写下这一行：位图容器

module XuOps # 徐某写下这一行：像素算子模块
  module_function # 徐某写下这一行：模块方法直接调用

  def apply_channel_luts(src, lr, lg, lb)
    # 徐某写下这一行：三条 256 项通道表
    dst = src.data.dup # 徐某写下这一行：复制保留 alpha
    d = dst # 徐某写下这一行：局部变量加速
    s = src.data # 徐某写下这一行：源
    i = 0 # 徐某写下这一行：字节下标
    n = src.width * src.height # 徐某写下这一行：像素数
    while i < n # 徐某写下这一行：逐像素
      b = i * 4 # 徐某写下这一行：基址
      d.setbyte(b, lr[s.getbyte(b)]) # 徐某写下这一行：红查表
      d.setbyte(b + 1, lg[s.getbyte(b + 1)]) # 徐某写下这一行：绿查表
      d.setbyte(b + 2, lb[s.getbyte(b + 2)]) # 徐某写下这一行：蓝查表
      i += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束
    XuBitmap.new(src.width, src.height, dst) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束通道表

  def apply_exposure(src, ev)
    # 徐某写下这一行：曝光补偿
    return src.clone if ev.abs < 1e-6 # 徐某写下这一行：无需
    gain = 2.0 ** ev.to_f # 徐某写下这一行：线性增益
    lut = Array.new(256) # 徐某写下这一行：单通道表
    256.times do |i|
      # 徐某写下这一行：逐级
      lin = XuMath.srgb_to_linear(i / 255.0) * gain # 徐某写下这一行：线性光乘增益
      lut[i] = XuMath.clamp_int((XuMath.linear_to_srgb(lin) * 255.0).round, 0, 255) # 徐某写下这一行：编码回 sRGB
    end # 徐某写下这一行：结束
    apply_channel_luts(src, lut, lut, lut) # 徐某写下这一行：应用
  end

  # 徐某写下这一行：结束曝光

  def apply_brightness_contrast(src, brightness, contrast)
    # 徐某写下这一行：亮度/对比
    b = brightness.to_f / 100.0 # 徐某写下这一行：亮度归一
    c = 1.0 + contrast.to_f / 100.0 # 徐某写下这一行：对比系数
    lut = Array.new(256) # 徐某写下这一行：表
    256.times do |i|
      # 徐某写下这一行：逐级
      v = i / 255.0 # 徐某写下这一行：归一
      v = (v - 0.5) * c + 0.5 + b * 0.5 # 徐某写下这一行：公式
      lut[i] = XuMath.clamp_int((v * 255.0).round, 0, 255) # 徐某写下这一行：转字节
    end # 徐某写下这一行：结束
    apply_channel_luts(src, lut, lut, lut) # 徐某写下这一行：应用
  end

  # 徐某写下这一行：结束亮度对比

  def apply_highlights_shadows(src, highlights, shadows)
    # 徐某写下这一行：高光/阴影
    return src.clone if highlights.abs < 1e-6 && shadows.abs < 1e-6 # 徐某写下这一行：无需
    s = src.data.unpack('C*') # 徐某写下这一行：解包
    out = Array.new(s.length) # 徐某写下这一行：输出
    hi = highlights.to_f / 100.0 # 徐某写下这一行：高光系数
    sh = shadows.to_f / 100.0 # 徐某写下这一行：阴影系数
    i = 0 # 徐某写下这一行：下标
    while i < src.width * src.height # 徐某写下这一行：逐像素
      base = i * 4 # 徐某写下这一行：基址
      r = s[base] / 255.0 # 徐某写下这一行：归一红
      g = s[base + 1] / 255.0 # 徐某写下这一行：归一绿
      b = s[base + 2] / 255.0 # 徐某写下这一行：归一蓝
      luma = 0.2126 * r + 0.7152 * g + 0.0722 * b # 徐某写下这一行：亮度
      delta = hi * luma * luma * 0.45 + sh * (1 - luma) * (1 - luma) * 0.45 # 徐某写下这一行：增量公式
      out[base] = ((r + delta) * 255.0).round.clamp(0, 255) # 徐某写下这一行：红
      out[base + 1] = ((g + delta) * 255.0).round.clamp(0, 255) # 徐某写下这一行：绿
      out[base + 2] = ((b + delta) * 255.0).round.clamp(0, 255) # 徐某写下这一行：蓝
      out[base + 3] = s[base + 3] # 徐某写下这一行：alpha
      i += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束
    XuBitmap.new(src.width, src.height, out.pack('C*')) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束高光阴影

  def apply_white_balance(src, temperature, tint, shift_r, shift_g, shift_b)
    # 徐某写下这一行：白平衡
    br, bg, bb = XuMath.kelvin_to_rgb(6500.0) # 徐某写下这一行：基准白
    tr, tg, tb = XuMath.kelvin_to_rgb(temperature) # 徐某写下这一行：目标白
    gr = tr > 1e-4 ? br / tr : 4.0 # 徐某写下这一行：红增益
    gg = tg > 1e-4 ? bg / tg : 4.0 # 徐某写下这一行：绿增益
    gb = tb > 1e-4 ? bb / tb : 4.0 # 徐某写下这一行：蓝增益
    gg *= 1.0 / (1.0 + tint.to_f / 200.0) # 徐某写下这一行：色调
    gr *= Math.exp(shift_r.to_f / 100.0) # 徐某写下这一行：红微调
    gg *= Math.exp(shift_g.to_f / 100.0) # 徐某写下这一行：绿微调
    gb *= Math.exp(shift_b.to_f / 100.0) # 徐某写下这一行：蓝微调
    gr = XuMath.clamp(gr, 0.2, 5.0) # 徐某写下这一行：限幅
    gg = XuMath.clamp(gg, 0.2, 5.0) # 徐某写下这一行：限幅
    gb = XuMath.clamp(gb, 0.2, 5.0) # 徐某写下这一行：限幅
    s = src.data.unpack('C*') # 徐某写下这一行：解包
    out = Array.new(s.length) # 徐某写下这一行：输出
    i = 0 # 徐某写下这一行：下标
    while i < src.width * src.height # 徐某写下这一行：逐像素
      base = i * 4 # 徐某写下这一行：基址
      out[base] = (s[base] * gr).round.clamp(0, 255) # 徐某写下这一行：红
      out[base + 1] = (s[base + 1] * gg).round.clamp(0, 255) # 徐某写下这一行：绿
      out[base + 2] = (s[base + 2] * gb).round.clamp(0, 255) # 徐某写下这一行：蓝
      out[base + 3] = s[base + 3] # 徐某写下这一行：alpha
      i += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束
    XuBitmap.new(src.width, src.height, out.pack('C*')) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束白平衡

  def apply_color_adjust(src, saturation, vibrance, hue_shift)
    # 徐某写下这一行：饱和/自然饱和/色相
    return src.clone if saturation.abs < 1e-6 && vibrance.abs < 1e-6 && hue_shift.abs < 1e-6 # 徐某写下这一行：无需
    s = src.data.unpack('C*') # 徐某写下这一行：解包
    out = Array.new(s.length) # 徐某写下这一行：输出
    sat_factor = 1.0 + saturation.to_f / 100.0 # 徐某写下这一行：饱和系数
    vib_factor = vibrance.to_f / 100.0 # 徐某写下这一行：自然饱和系数
    i = 0 # 徐某写下这一行：下标
    while i < src.width * src.height # 徐某写下这一行：逐像素
      base = i * 4 # 徐某写下这一行：基址
      r = s[base] / 255.0 # 徐某写下这一行：归一红
      g = s[base + 1] / 255.0 # 徐某写下这一行：归一绿
      b = s[base + 2] / 255.0 # 徐某写下这一行：归一蓝
      if hue_shift.abs > 1e-6 # 徐某写下这一行：色相旋转
        h, sat, v = XuMath.rgb_to_hsv(r, g, b) # 徐某写下这一行：转 HSV
        r, g, b = XuMath.hsv_to_rgb((h + hue_shift + 360.0) % 360.0, sat, v) # 徐某写下这一行：旋转后转回
      end # 徐某写下这一行：结束色相
      luma = 0.2126 * r + 0.7152 * g + 0.0722 * b # 徐某写下这一行：亮度
      r = luma + (r - luma) * sat_factor # 徐某写下这一行：饱和红
      g = luma + (g - luma) * sat_factor # 徐某写下这一行：饱和绿
      b = luma + (b - luma) * sat_factor # 徐某写下这一行：饱和蓝
      max_c = r > g ? (r > b ? r : b) : (g > b ? g : b) # 徐某写下这一行：最大通道
      min_c = r < g ? (r < b ? r : b) : (g < b ? g : b) # 徐某写下这一行：最小通道
      cur_sat = max_c <= 1e-6 ? 0.0 : (max_c - min_c) / max_c # 徐某写下这一行：当前饱和
      vib = vib_factor * (1.0 - cur_sat) * 0.8 # 徐某写下这一行：低饱和增强更多
      r = luma + (r - luma) * (1.0 + vib) # 徐某写下这一行：自然饱和红
      g = luma + (g - luma) * (1.0 + vib) # 徐某写下这一行：自然饱和绿
      b = luma + (b - luma) * (1.0 + vib) # 徐某写下这一行：自然饱和蓝
      out[base] = (r * 255).round.clamp(0, 255) # 徐某写下这一行：写红
      out[base + 1] = (g * 255).round.clamp(0, 255) # 徐某写下这一行：写绿
      out[base + 2] = (b * 255).round.clamp(0, 255) # 徐某写下这一行：写蓝
      out[base + 3] = s[base + 3] # 徐某写下这一行：alpha
      i += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束
    XuBitmap.new(src.width, src.height, out.pack('C*')) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束颜色调整

  def apply_gamma(src, gamma)
    # 徐某写下这一行：伽马
    return src.clone if (gamma - 1.0).abs < 1e-6 # 徐某写下这一行：无需
    inv = 1.0 / [0.01, gamma.to_f].max # 徐某写下这一行：指数
    lut = Array.new(256) { |i| XuMath.clamp_int(((i / 255.0) ** inv * 255.0).round, 0, 255) } # 徐某写下这一行：表
    apply_channel_luts(src, lut, lut, lut) # 徐某写下这一行：应用
  end

  # 徐某写下这一行：结束伽马

  def to_grayscale(src, wr, wg, wb)
    # 徐某写下这一行：灰度化
    dst = src.data.dup # 徐某写下这一行：结果
    s = src.data # 徐某写下这一行：源
    total = [1, wr.to_i.abs + wg.to_i.abs + wb.to_i.abs].max # 徐某写下这一行：权重绝对值和
    n = src.width * src.height # 徐某写下这一行：像素数
    i = 0 # 徐某写下这一行：下标
    while i < n # 徐某写下这一行：逐像素
      b = i * 4 # 徐某写下这一行：基址
      gray = (s.getbyte(b) * wr + s.getbyte(b + 1) * wg + s.getbyte(b + 2) * wb).to_f / total # 徐某写下这一行：加权
      v = XuMath.clamp_int(gray.round, 0, 255) # 徐某写下这一行：钳制
      dst.setbyte(b, v) # 徐某写下这一行：红
      dst.setbyte(b + 1, v) # 徐某写下这一行：绿
      dst.setbyte(b + 2, v) # 徐某写下这一行：蓝
      i += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束
    XuBitmap.new(src.width, src.height, dst) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束灰度

  def box_blur(src, radius)
    # 徐某写下这一行：盒式模糊（行列前缀和）
    r = radius.to_i # 徐某写下这一行：半径
    return src.clone if r <= 0 # 徐某写下这一行：非法
    r = [r, [1, [src.width, src.height].max / 2].max].min # 徐某写下这一行：限幅
    w = src.width # 徐某写下这一行：宽
    h = src.height # 徐某写下这一行：高
    s = src.data # 徐某写下这一行：源
    work = Array.new(w * h, 0.0) # 徐某写下这一行：单通道浮点缓冲
    out = s.dup # 徐某写下这一行：输出
    3.times do |ch|
      # 徐某写下这一行：三通道
      y = 0 # 徐某写下这一行：行
      while y < h # 徐某写下这一行：逐行
        base = y * w # 徐某写下这一行：行基址
        pref = Array.new(w + 1, 0) # 徐某写下这一行：行前缀和
        x = 0 # 徐某写下这一行：列
        acc = 0 # 徐某写下这一行：前缀累加
        while x < w # 徐某写下这一行：逐列
          acc += s.getbyte((base + x) * 4 + ch) # 徐某写下这一行：累加
          pref[x + 1] = acc # 徐某写下这一行：存前缀
          x += 1 # 徐某写下这一行：下一个
        end # 徐某写下这一行：结束列
        x = 0 # 徐某写下这一行：重置列
        while x < w # 徐某写下这一行：逐列
          l = x - r # 徐某写下这一行：左边界
          l = 0 if l < 0 # 徐某写下这一行：钳制
          rr = x + r # 徐某写下这一行：右边界
          rr = w - 1 if rr >= w # 徐某写下这一行：钳制
          work[base + x] = (pref[rr + 1] - pref[l]).to_f / (rr - l + 1) # 徐某写下这一行：横向均值
          x += 1 # 徐某写下这一行：下一个
        end # 徐某写下这一行：结束列
        y += 1 # 徐某写下这一行：下一行
      end # 徐某写下这一行：结束行
      x = 0 # 徐某写下这一行：列
      while x < w # 徐某写下这一行：逐列做纵向
        pref = Array.new(h + 1, 0) # 徐某写下这一行：列前缀
        y = 0 # 徐某写下这一行：行
        acc = 0 # 徐某写下这一行：前缀累加
        while y < h # 徐某写下这一行：逐行
          acc += work[y * w + x] # 徐某写下这一行：累加
          pref[y + 1] = acc # 徐某写下这一行：存
          y += 1 # 徐某写下这一行：下一个
        end # 徐某写下这一行：结束行
        y = 0 # 徐某写下这一行：重置
        while y < h # 徐某写下这一行：逐行
          t = y - r # 徐某写下这一行：上边界
          t = 0 if t < 0 # 徐某写下这一行：钳制
          bb = y + r # 徐某写下这一行：下边界
          bb = h - 1 if bb >= h # 徐某写下这一行：钳制
          v = (pref[bb + 1] - pref[t]).to_f / (bb - t + 1) # 徐某写下这一行：纵向均值
          out.setbyte((y * w + x) * 4 + ch, XuMath.clamp_int(v.round, 0, 255)) # 徐某写下这一行：写回
          y += 1 # 徐某写下这一行：下一个
        end # 徐某写下这一行：结束行
        x += 1 # 徐某写下这一行：下一列
      end # 徐某写下这一行：结束列
    end # 徐某写下这一行：结束通道
    XuBitmap.new(w, h, out) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束盒式模糊

  def mean_filter(src, radius)
    # 徐某写下这一行：均值滤波
    radius.to_i <= 0 ? src.clone : box_blur(src, radius) # 徐某写下这一行：复用盒式
  end

  # 徐某写下这一行：结束均值

  def gaussian_blur(src, sigma)
    # 徐某写下这一行：高斯模糊（三次盒式近似）
    return src.clone if sigma.to_f <= 0.1 # 徐某写下这一行：太小
    r1 = [1, (sigma.to_f * 0.75).round].max # 徐某写下这一行：第一次半径
    r2 = [1, (sigma.to_f * 0.6).round].max # 徐某写下这一行：第二次半径
    box_blur(box_blur(box_blur(src, r1), r2), r1) # 徐某写下这一行：三次
  end

  # 徐某写下这一行：结束高斯

  def motion_blur(src, angle_degrees, length)
    # 徐某写下这一行：动感模糊
    return src.clone if length.to_i <= 1 # 徐某写下这一行：无需
    rad = angle_degrees.to_f * XuMath::DEG2RAD # 徐某写下这一行：转弧度
    dx = Math.cos(rad) # 徐某写下这一行：方向
    dy = Math.sin(rad) # 徐某写下这一行：方向
    half = [1, length.to_i / 2].max # 徐某写下这一行：半长
    w = src.width # 徐某写下这一行：宽
    h = src.height # 徐某写下这一行：高
    s = src.data # 徐某写下这一行：源
    out = String.new(capacity: s.bytesize) # 徐某写下这一行：输出
    out.force_encoding(Encoding::BINARY) # 徐某写下这一行：二进制
    n = half * 2 + 1 # 徐某写下这一行：样本数
    y = 0 # 徐某写下这一行：行
    while y < h # 徐某写下这一行：逐行
      x = 0 # 徐某写下这一行：列
      while x < w # 徐某写下这一行：逐列
        ar = ag = ab = aa = 0.0 # 徐某写下这一行：累加器
        k = -half # 徐某写下这一行：采样偏移
        while k <= half # 徐某写下这一行：沿方向
          px = x + dx * k # 徐某写下这一行：源 x
          py = y + dy * k # 徐某写下这一行：源 y
          px = 0.0 if px < 0 # 徐某写下这一行：钳制
          px = (w - 1).to_f if px > w - 1 # 徐某写下这一行：钳制
          py = 0.0 if py < 0 # 徐某写下这一行：钳制
          py = (h - 1).to_f if py > h - 1 # 徐某写下这一行：钳制
          x0 = px.floor # 徐某写下这一行：左列
          y0 = py.floor # 徐某写下这一行：上行
          x1 = [x0 + 1, w - 1].min # 徐某写下这一行：右列
          y1 = [y0 + 1, h - 1].min # 徐某写下这一行：下行
          fx = px - x0 # 徐某写下这一行：横向权重
          fy = py - y0 # 徐某写下这一行：纵向权重
          i00 = (y0 * w + x0) * 4 # 徐某写下这一行：四邻域
          i10 = (y0 * w + x1) * 4 # 徐某写下这一行：四邻域
          i01 = (y1 * w + x0) * 4 # 徐某写下这一行：四邻域
          i11 = (y1 * w + x1) * 4 # 徐某写下这一行：四邻域
          w00 = (1 - fx) * (1 - fy) # 徐某写下这一行：权重
          w10 = fx * (1 - fy) # 徐某写下这一行：权重
          w01 = (1 - fx) * fy # 徐某写下这一行：权重
          w11 = fx * fy # 徐某写下这一行：权重
          ar += s.getbyte(i00) * w00 + s.getbyte(i10) * w10 + s.getbyte(i01) * w01 + s.getbyte(i11) * w11 # 徐某写下这一行：红
          ag += s.getbyte(i00 + 1) * w00 + s.getbyte(i10 + 1) * w10 + s.getbyte(i01 + 1) * w01 + s.getbyte(i11 + 1) * w11 # 徐某写下这一行：绿
          ab += s.getbyte(i00 + 2) * w00 + s.getbyte(i10 + 2) * w10 + s.getbyte(i01 + 2) * w01 + s.getbyte(i11 + 2) * w11 # 徐某写下这一行：蓝
          aa += s.getbyte(i00 + 3) * w00 + s.getbyte(i10 + 3) * w10 + s.getbyte(i01 + 3) * w01 + s.getbyte(i11 + 3) * w11 # 徐某写下这一行：alpha
          k += 1 # 徐某写下这一行：下一个采样
        end # 徐某写下这一行：结束采样
        out << (ar / n).round.clamp(0, 255).chr << (ag / n).round.clamp(0, 255).chr << (ab / n).round.clamp(0, 255).chr << (aa / n).round.clamp(0, 255).chr # 徐某写下这一行：平均并写
        x += 1 # 徐某写下这一行：下一列
      end # 徐某写下这一行：结束列
      y += 1 # 徐某写下这一行：下一行
    end # 徐某写下这一行：结束行
    XuBitmap.new(w, h, out) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束动感模糊

  def radial_blur(src, strength)
    # 徐某写下这一行：径向模糊
    return src.clone if strength.to_f <= 0 # 徐某写下这一行：无需
    w = src.width # 徐某写下这一行：宽
    h = src.height # 徐某写下这一行：高
    cx = (w - 1) / 2.0 # 徐某写下这一行：中心 x
    cy = (h - 1) / 2.0 # 徐某写下这一行：中心 y
    samples = [[4, strength.to_i].max, 24].min # 徐某写下这一行：采样数
    s = src.data # 徐某写下这一行：源
    out = String.new(capacity: s.bytesize) # 徐某写下这一行：输出
    out.force_encoding(Encoding::BINARY) # 徐某写下这一行：二进制
    y = 0 # 徐某写下这一行：行
    while y < h # 徐某写下这一行：逐行
      x = 0 # 徐某写下这一行：列
      while x < w # 徐某写下这一行：逐列
        ar = ag = ab = aa = 0.0 # 徐某写下这一行：累加器
        k = 0 # 徐某写下这一行：采样序号
        while k < samples # 徐某写下这一行：径向采样
          t = 1.0 - (k.to_f / samples) * (strength.to_f / 100.0) # 徐某写下这一行：缩放比例
          px = cx + (x - cx) * t # 徐某写下这一行：源 x
          py = cy + (y - cy) * t # 徐某写下这一行：源 y
          px = 0.0 if px < 0 # 徐某写下这一行：钳制
          px = (w - 1).to_f if px > w - 1 # 徐某写下这一行：钳制
          py = 0.0 if py < 0 # 徐某写下这一行：钳制
          py = (h - 1).to_f if py > h - 1 # 徐某写下这一行：钳制
          x0 = px.floor # 徐某写下这一行：左
          y0 = py.floor # 徐某写下这一行：上
          x1 = [x0 + 1, w - 1].min # 徐某写下这一行：右
          y1 = [y0 + 1, h - 1].min # 徐某写下这一行：下
          fx = px - x0 # 徐某写下这一行：权重
          fy = py - y0 # 徐某写下这一行：权重
          i00 = (y0 * w + x0) * 4 # 徐某写下这一行：下标
          i10 = (y0 * w + x1) * 4 # 徐某写下这一行：下标
          i01 = (y1 * w + x0) * 4 # 徐某写下这一行：下标
          i11 = (y1 * w + x1) * 4 # 徐某写下这一行：下标
          w00 = (1 - fx) * (1 - fy) # 徐某写下这一行：权重
          w10 = fx * (1 - fy) # 徐某写下这一行：权重
          w01 = (1 - fx) * fy # 徐某写下这一行：权重
          w11 = fx * fy # 徐某写下这一行：权重
          ar += s.getbyte(i00) * w00 + s.getbyte(i10) * w10 + s.getbyte(i01) * w01 + s.getbyte(i11) * w11 # 徐某写下这一行：红
          ag += s.getbyte(i00 + 1) * w00 + s.getbyte(i10 + 1) * w10 + s.getbyte(i01 + 1) * w01 + s.getbyte(i11 + 1) * w11 # 徐某写下这一行：绿
          ab += s.getbyte(i00 + 2) * w00 + s.getbyte(i10 + 2) * w10 + s.getbyte(i01 + 2) * w01 + s.getbyte(i11 + 2) * w11 # 徐某写下这一行：蓝
          aa += s.getbyte(i00 + 3) * w00 + s.getbyte(i10 + 3) * w10 + s.getbyte(i01 + 3) * w01 + s.getbyte(i11 + 3) * w11 # 徐某写下这一行：alpha
          k += 1 # 徐某写下这一行：下一个
        end # 徐某写下这一行：结束采样
        out << (ar / samples).round.clamp(0, 255).chr << (ag / samples).round.clamp(0, 255).chr << (ab / samples).round.clamp(0, 255).chr << (aa / samples).round.clamp(0, 255).chr # 徐某写下这一行：平均
        x += 1 # 徐某写下这一行：下一列
      end # 徐某写下这一行：结束列
      y += 1 # 徐某写下这一行：下一行
    end # 徐某写下这一行：结束行
    XuBitmap.new(w, h, out) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束径向模糊

  def unsharp_mask(src, radius, amount, threshold)
    # 徐某写下这一行：反锐化掩模
    return src.clone if amount.abs <= 1e-6 # 徐某写下这一行：无需
    blur = gaussian_blur(src, [0.3, radius.to_f].max) # 徐某写下这一行：模糊版
    dst = src.data.dup # 徐某写下这一行：结果
    p = src.data # 徐某写下这一行：原图
    b = blur.data # 徐某写下这一行：模糊
    thr = threshold.to_f * 2.55 # 徐某写下这一行：阈值换算
    n = src.width * src.height # 徐某写下这一行：像素数
    i = 0 # 徐某写下这一行：下标
    while i < n # 徐某写下这一行：逐像素
      base = i * 4 # 徐某写下这一行：基址
      dr = p.getbyte(base) - b.getbyte(base) # 徐某写下这一行：红差
      dg = p.getbyte(base + 1) - b.getbyte(base + 1) # 徐某写下这一行：绿差
      db = p.getbyte(base + 2) - b.getbyte(base + 2) # 徐某写下这一行：蓝差
      max_diff = [dr.abs, dg.abs, db.abs].max # 徐某写下这一行：最大差
      if max_diff >= thr # 徐某写下这一行：过阈值才锐化
        dst.setbyte(base, XuMath.clamp_int((p.getbyte(base) + dr * amount).round, 0, 255)) # 徐某写下这一行：红
        dst.setbyte(base + 1, XuMath.clamp_int((p.getbyte(base + 1) + dg * amount).round, 0, 255)) # 徐某写下这一行：绿
        dst.setbyte(base + 2, XuMath.clamp_int((p.getbyte(base + 2) + db * amount).round, 0, 255)) # 徐某写下这一行：蓝
      end # 徐某写下这一行：结束判断
      i += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束
    XuBitmap.new(src.width, src.height, dst) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束锐化

  def denoise(src, luma, chroma)
    # 徐某写下这一行：边缘保留降噪
    return src.clone if luma.to_f <= 0 && chroma.to_f <= 0 # 徐某写下这一行：无需
    w = src.width # 徐某写下这一行：宽
    h = src.height # 徐某写下这一行：高
    s = src.data # 徐某写下这一行：源
    tmp = String.new(capacity: s.bytesize) # 徐某写下这一行：双边结果
    tmp.force_encoding(Encoding::BINARY) # 徐某写下这一行：二进制
    sigma = [1.0, luma.to_f / 100.0 * 55.0].max # 徐某写下这一行：相似度阈值
    denom = 2 * sigma * sigma + 1e-6 # 徐某写下这一行：分母
    keep = 1.0 - luma.to_f / 200.0 # 徐某写下这一行：保留比例
    y = 0 # 徐某写下这一行：行
    while y < h # 徐某写下这一行：逐行
      x = 0 # 徐某写下这一行：列
      while x < w # 徐某写下这一行：逐列
        base = (y * w + x) * 4 # 徐某写下这一行：中心
        cr = s.getbyte(base) # 徐某写下这一行：中心红
        cg = s.getbyte(base + 1) # 徐某写下这一行：中心绿
        cb = s.getbyte(base + 2) # 徐某写下这一行：中心蓝
        ca = s.getbyte(base + 3) # 徐某写下这一行：中心 alpha
        sr = sg = sb = sw = 0.0 # 徐某写下这一行：加权和
        dy = -1 # 徐某写下这一行：行偏移
        while dy <= 1 # 徐某写下这一行：3×3
          ny = y + dy # 徐某写下这一行：邻居行
          ny = 0 if ny < 0 # 徐某写下这一行：钳制
          ny = h - 1 if ny >= h # 徐某写下这一行：钳制
          dx = -1 # 徐某写下这一行：列偏移
          while dx <= 1 # 徐某写下这一行：3×3
            nx = x + dx # 徐某写下这一行：邻居列
            nx = 0 if nx < 0 # 徐某写下这一行：钳制
            nx = w - 1 if nx >= w # 徐某写下这一行：钳制
            ni = (ny * w + nx) * 4 # 徐某写下这一行：邻居下标
            nr = s.getbyte(ni) # 徐某写下这一行：邻居红
            ng = s.getbyte(ni + 1) # 徐某写下这一行：邻居绿
            nb = s.getbyte(ni + 2) # 徐某写下这一行：邻居蓝
            diff = (nr - cr).abs + (ng - cg).abs + (nb - cb).abs # 徐某写下这一行：颜色差
            wt = Math.exp(-(diff * diff) / denom) # 徐某写下这一行：高斯权重
            sr += nr * wt # 徐某写下这一行：累加
            sg += ng * wt # 徐某写下这一行：累加
            sb += nb * wt # 徐某写下这一行：累加
            sw += wt # 徐某写下这一行：权重和
            dx += 1 # 徐某写下这一行：下一个
          end # 徐某写下这一行：结束列偏移
          dy += 1 # 徐某写下这一行：下一个
        end # 徐某写下这一行：结束行偏移
        sw = 1e-6 if sw <= 1e-6 # 徐某写下这一行：防零除
        mr = sr / sw # 徐某写下这一行：双边均值
        mg = sg / sw # 徐某写下这一行：双边均值
        mb = sb / sw # 徐某写下这一行：双边均值
        tmp << XuMath.clamp_int((cr * keep + mr * (1 - keep)).round, 0, 255).chr # 徐某写下这一行：融合红
        tmp << XuMath.clamp_int((cg * keep + mg * (1 - keep)).round, 0, 255).chr # 徐某写下这一行：融合绿
        tmp << XuMath.clamp_int((cb * keep + mb * (1 - keep)).round, 0, 255).chr # 徐某写下这一行：融合蓝
        tmp << ca.chr # 徐某写下这一行：alpha
        x += 1 # 徐某写下这一行：下一列
      end # 徐某写下这一行：结束列
      y += 1 # 徐某写下这一行：下一行
    end # 徐某写下这一行：结束行
    return XuBitmap.new(w, h, tmp) if chroma.to_f <= 0 # 徐某写下这一行：不做色度就返回
    blur = box_blur(XuBitmap.new(w, h, tmp), 1) # 徐某写下这一行：轻微模糊
    out = tmp.dup # 徐某写下这一行：结果
    q = blur.data # 徐某写下这一行：模糊像素
    mix = chroma.to_f / 100.0 * 0.7 # 徐某写下这一行：混合比例
    i = 0 # 徐某写下这一行：下标
    while i < w * h # 徐某写下这一行：逐像素
      base = i * 4 # 徐某写下这一行：基址
      p0r = tmp.getbyte(base) # 徐某写下这一行：当前红
      p0g = tmp.getbyte(base + 1) # 徐某写下这一行：当前绿
      p0b = tmp.getbyte(base + 2) # 徐某写下这一行：当前蓝
      bpr = q.getbyte(base) # 徐某写下这一行：模糊红
      bpg = q.getbyte(base + 1) # 徐某写下这一行：模糊绿
      bpb = q.getbyte(base + 2) # 徐某写下这一行：模糊蓝
      y0 = 0.2126 * p0r + 0.7152 * p0g + 0.0722 * p0b # 徐某写下这一行：当前亮度
      y1 = 0.2126 * bpr + 0.7152 * bpg + 0.0722 * bpb # 徐某写下这一行：模糊亮度
      out.setbyte(base, XuMath.clamp_int((p0r + ((bpr - y1) - (p0r - y0)) * mix).round, 0, 255)) # 徐某写下这一行：色度红
      out.setbyte(base + 1, XuMath.clamp_int((p0g + ((bpg - y1) - (p0g - y0)) * mix).round, 0, 255)) # 徐某写下这一行：色度绿
      out.setbyte(base + 2, XuMath.clamp_int((p0b + ((bpb - y1) - (p0b - y0)) * mix).round, 0, 255)) # 徐某写下这一行：色度蓝
      i += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束
    XuBitmap.new(w, h, out) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束降噪

  def clarity(src, amount, radius)
    # 徐某写下这一行：清晰度
    amount.abs < 1e-6 ? src.clone : unsharp_mask(src, [2, radius.to_i].max, amount.to_f / 100.0 * 0.9, 0) # 徐某写下这一行：复用
  end

  # 徐某写下这一行：结束清晰度

  def dehaze(src, amount)
    # 徐某写下这一行：去雾
    return src.clone if amount.abs < 1e-6 # 徐某写下这一行：无需
    radius = [2, [src.width, src.height].min / 40].max # 徐某写下这一行：雾估计半径
    veil = box_blur(src, radius) # 徐某写下这一行：雾层
    k = amount.to_f / 100.0 # 徐某写下这一行：强度
    dst = src.data.dup # 徐某写下这一行：结果
    p = src.data # 徐某写下这一行：原图
    v = veil.data # 徐某写下这一行：雾层
    n = src.width * src.height # 徐某写下这一行：像素数
    i = 0 # 徐某写下这一行：下标
    while i < n # 徐某写下这一行：逐像素
      base = i * 4 # 徐某写下这一行：基址
      if k < 0 # 徐某写下这一行：加雾
        mix = [-k, 1.0].min * 0.85 # 徐某写下这一行：混合比例
        3.times do |c|
          # 徐某写下这一行：三通道
          target = v.getbyte(base + c) * 0.55 + 245.0 * 0.45 # 徐某写下这一行：目标雾色
          dst.setbyte(base + c, XuMath.clamp_int((p.getbyte(base + c) * (1 - mix) + target * mix).round, 0, 255)) # 徐某写下这一行：混合
        end # 徐某写下这一行：结束通道
      else
        # 徐某写下这一行：去雾
        dark = [v.getbyte(base), v.getbyte(base + 1), v.getbyte(base + 2)].min # 徐某写下这一行：暗通道
        t = XuMath.clamp(1.0 - k * (dark / 255.0) * 0.85, 0.25, 1.0) # 徐某写下这一行：透射率
        3.times do |c|
          # 徐某写下这一行：三通道
          out_v = (p.getbyte(base + c) / 255.0 - 0.9 * (1 - t)) / t + (1 - t) * 0.15 # 徐某写下这一行：去雾公式
          dst.setbyte(base + c, XuMath.clamp_int((out_v * 255.0).round, 0, 255)) # 徐某写下这一行：写回
        end # 徐某写下这一行：结束通道
      end # 徐某写下这一行：结束分支
      i += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束
    XuBitmap.new(src.width, src.height, dst) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束去雾

  def convolve3x3(src, kernel, bias, gray_result)
    # 徐某写下这一行：3×3 卷积
    w = src.width # 徐某写下这一行：宽
    h = src.height # 徐某写下这一行：高
    s = src.data # 徐某写下这一行：源
    out = s.dup # 徐某写下这一行：输出
    y = 0 # 徐某写下这一行：行
    while y < h # 徐某写下这一行：逐行
      x = 0 # 徐某写下这一行：列
      while x < w # 徐某写下这一行：逐列
        sr = sg = sb = 0.0 # 徐某写下这一行：累加
        ky = -1 # 徐某写下这一行：核行
        while ky <= 1 # 徐某写下这一行：3 行
          ny = XuMath.clamp_int(y + ky, 0, h - 1) # 徐某写下这一行：邻居行钳制
          kx = -1 # 徐某写下这一行：核列
          while kx <= 1 # 徐某写下这一行：3 列
            nx = XuMath.clamp_int(x + kx, 0, w - 1) # 徐某写下这一行：邻居列钳制
            k = kernel[(ky + 1) * 3 + (kx + 1)].to_f # 徐某写下这一行：系数
            ni = (ny * w + nx) * 4 # 徐某写下这一行：邻居下标
            sr += s.getbyte(ni) * k # 徐某写下这一行：加权红
            sg += s.getbyte(ni + 1) * k # 徐某写下这一行：加权绿
            sb += s.getbyte(ni + 2) * k # 徐某写下这一行：加权蓝
            kx += 1 # 徐某写下这一行：下一个
          end # 徐某写下这一行：结束列
          ky += 1 # 徐某写下这一行：下一个
        end # 徐某写下这一行：结束行
        base = (y * w + x) * 4 # 徐某写下这一行：输出基址
        if gray_result # 徐某写下这一行：灰度输出
          g = XuMath.clamp_int(((sr + sg + sb) / 3.0 + bias).round, 0, 255) # 徐某写下这一行：三通道平均
          out.setbyte(base, g) # 徐某写下这一行：红
          out.setbyte(base + 1, g) # 徐某写下这一行：绿
          out.setbyte(base + 2, g) # 徐某写下这一行：蓝
        else
          # 徐某写下这一行：彩色输出
          out.setbyte(base, XuMath.clamp_int((sr + bias).round, 0, 255)) # 徐某写下这一行：红
          out.setbyte(base + 1, XuMath.clamp_int((sg + bias).round, 0, 255)) # 徐某写下这一行：绿
          out.setbyte(base + 2, XuMath.clamp_int((sb + bias).round, 0, 255)) # 徐某写下这一行：蓝
        end # 徐某写下这一行：结束分支
        x += 1 # 徐某写下这一行：下一列
      end # 徐某写下这一行：结束列
      y += 1 # 徐某写下这一行：下一行
    end # 徐某写下这一行：结束行
    XuBitmap.new(w, h, out) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束卷积

  def sobel(src)
    # 徐某写下这一行：Sobel 边缘
    gray = to_grayscale(src, 1, 1, 1) # 徐某写下这一行：先灰度
    w = src.width # 徐某写下这一行：宽
    h = src.height # 徐某写下这一行：高
    g = gray.data # 徐某写下这一行：灰度像素
    out = String.new(capacity: src.data.bytesize) # 徐某写下这一行：输出
    out.force_encoding(Encoding::BINARY) # 徐某写下这一行：二进制
    kx = [-1, 0, 1, -2, 0, 2, -1, 0, 1] # 徐某写下这一行：横向核
    ky = [-1, -2, -1, 0, 0, 0, 1, 2, 1] # 徐某写下这一行：纵向核
    y = 0 # 徐某写下这一行：行
    while y < h # 徐某写下这一行：逐行
      x = 0 # 徐某写下这一行：列
      while x < w # 徐某写下这一行：逐列
        gx = gy = 0.0 # 徐某写下这一行：梯度
        j = -1 # 徐某写下这一行：核行
        while j <= 1 # 徐某写下这一行：3 行
          ny = XuMath.clamp_int(y + j, 0, h - 1) # 徐某写下这一行：邻居行
          i2 = -1 # 徐某写下这一行：核列
          while i2 <= 1 # 徐某写下这一行：3 列
            nx = XuMath.clamp_int(x + i2, 0, w - 1) # 徐某写下这一行：邻居列
            v = g.getbyte((ny * w + nx) * 4) # 徐某写下这一行：灰度值
            idx = (j + 1) * 3 + (i2 + 1) # 徐某写下这一行：核下标
            gx += v * kx[idx] # 徐某写下这一行：横向
            gy += v * ky[idx] # 徐某写下这一行：纵向
            i2 += 1 # 徐某写下这一行：下一个
          end # 徐某写下这一行：结束列
          j += 1 # 徐某写下这一行：下一个
        end # 徐某写下这一行：结束行
        mag = XuMath.clamp_int(Math.sqrt(gx * gx + gy * gy).round, 0, 255) # 徐某写下这一行：幅值
        out << mag.chr << mag.chr << mag.chr << 255.chr # 徐某写下这一行：灰度写回
        x += 1 # 徐某写下这一行：下一列
      end # 徐某写下这一行：结束列
      y += 1 # 徐某写下这一行：下一行
    end # 徐某写下这一行：结束行
    XuBitmap.new(w, h, out) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束 Sobel

  def sobel_overlay(src, threshold, opacity)
    # 徐某写下这一行：Sobel 红色叠加
    edges = sobel(src) # 徐某写下这一行：边缘图
    dst = src.data.dup # 徐某写下这一行：结果
    p = src.data # 徐某写下这一行：原图
    e = edges.data # 徐某写下这一行：边缘
    a = XuMath.clamp(opacity.to_f, 0.0, 1.0) # 徐某写下这一行：不透明度
    n = src.width * src.height # 徐某写下这一行：像素数
    i = 0 # 徐某写下这一行：下标
    while i < n # 徐某写下这一行：逐像素
      base = i * 4 # 徐某写下这一行：基址
      if e.getbyte(base) >= threshold.to_i # 徐某写下这一行：过阈值
        dst.setbyte(base, XuMath.clamp_int((p.getbyte(base) * (1 - a) + 255.0 * a).round, 0, 255)) # 徐某写下这一行：红提亮
        dst.setbyte(base + 1, XuMath.clamp_int((p.getbyte(base + 1) * (1 - a) * 0.6 + p.getbyte(base + 1) * 0.4).round, 0, 255)) # 徐某写下这一行：压绿
        dst.setbyte(base + 2, XuMath.clamp_int((p.getbyte(base + 2) * (1 - a) * 0.6 + p.getbyte(base + 2) * 0.4).round, 0, 255)) # 徐某写下这一行：压蓝
      end # 徐某写下这一行：结束判断
      i += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束
    XuBitmap.new(src.width, src.height, dst) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束叠加

  def threshold_fixed(src, threshold)
    # 徐某写下这一行：固定阈值二值化
    gray = to_grayscale(src, 1, 1, 1) # 徐某写下这一行：灰度
    dst = gray.data.dup # 徐某写下这一行：结果
    t = threshold.to_i # 徐某写下这一行：阈值
    n = src.width * src.height # 徐某写下这一行：像素数
    i = 0 # 徐某写下这一行：下标
    while i < n # 徐某写下这一行：逐像素
      base = i * 4 # 徐某写下这一行：基址
      v = gray.data.getbyte(base) > t ? 255 : 0 # 徐某写下这一行：二值
      dst.setbyte(base, v) # 徐某写下这一行：红
      dst.setbyte(base + 1, v) # 徐某写下这一行：绿
      dst.setbyte(base + 2, v) # 徐某写下这一行：蓝
      i += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束
    XuBitmap.new(src.width, src.height, dst) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束固定阈值

  def threshold_adaptive(src)
    # 徐某写下这一行：自适应阈值
    gray = to_grayscale(src, 1, 1, 1) # 徐某写下这一行：灰度
    w = src.width # 徐某写下这一行：宽
    h = src.height # 徐某写下这一行：高
    sum = 0 # 徐某写下这一行：采样和
    count = 0 # 徐某写下这一行：采样数
    y = 0 # 徐某写下这一行：行
    while y < h # 徐某写下这一行：逐行
      base = y * w * 4 # 徐某写下这一行：行基址
      x = 0 # 徐某写下这一行：列
      while x < w # 徐某写下这一行：逐列
        sum += gray.data.getbyte(base + x * 4) # 徐某写下这一行：累加灰度
        count += 1 # 徐某写下这一行：计数
        x += 2 # 徐某写下这一行：隔点
      end # 徐某写下这一行：结束列
      y += 2 # 徐某写下这一行：隔行
    end # 徐某写下这一行：结束行
    used = count.zero? ? 128 : (sum.to_f / count).round # 徐某写下这一行：平均阈值
    [threshold_fixed(gray, used), used] # 徐某写下这一行：复用固定阈值
  end

  # 徐某写下这一行：结束自适应

  def posterize(src, levels)
    # 徐某写下这一行：色调分离
    n = XuMath.clamp_int(levels, 2, 32) # 徐某写下这一行：级数
    lut = Array.new(256) # 徐某写下这一行：表
    256.times do |i|
      # 徐某写下这一行：逐级
      level = (i / 255.0 * (n - 1)).round # 徐某写下这一行：量化
      lut[i] = ((level.to_f / (n - 1) * 255.0).round) # 徐某写下这一行：反量化
    end # 徐某写下这一行：结束
    apply_channel_luts(src, lut, lut, lut) # 徐某写下这一行：应用
  end

  # 徐某写下这一行：结束色调分离

  def pseudo_color(src)
    # 徐某写下这一行：伪彩色
    dst = src.data.dup # 徐某写下这一行：结果
    s = src.data # 徐某写下这一行：源
    n = src.width * src.height # 徐某写下这一行：像素数
    i = 0 # 徐某写下这一行：下标
    while i < n # 徐某写下这一行：逐像素
      base = i * 4 # 徐某写下这一行：基址
      luma = (0.2126 * s.getbyte(base) + 0.7152 * s.getbyte(base + 1) + 0.0722 * s.getbyte(base + 2)) / 255.0 # 徐某写下这一行：亮度
      hue = 270.0 - 270.0 * luma # 徐某写下这一行：色相
      sat = 0.85 # 徐某写下这一行：饱和
      v = XuMath.clamp(0.25 + luma * 0.9, 0.0, 1.0) # 徐某写下这一行：明度
      r, g, b = XuMath.hsv_to_rgb(hue, sat, v) # 徐某写下这一行：转 RGB
      dst.setbyte(base, XuMath.clamp_int((r * 255).round, 0, 255)) # 徐某写下这一行：红
      dst.setbyte(base + 1, XuMath.clamp_int((g * 255).round, 0, 255)) # 徐某写下这一行：绿
      dst.setbyte(base + 2, XuMath.clamp_int((b * 255).round, 0, 255)) # 徐某写下这一行：蓝
      i += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束
    XuBitmap.new(src.width, src.height, dst) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束伪彩色

  def tone_log(src, strength)
    # 徐某写下这一行：对数变换
    k = XuMath.clamp(strength.to_f, 0.0, 1.0) # 徐某写下这一行：强度
    denom = Math.log(256.0) # 徐某写下这一行：归一化分母
    lut = Array.new(256) # 徐某写下这一行：表
    256.times do |i|
      # 徐某写下这一行：逐级
      log_v = Math.log(1.0 + i) / denom * 255.0 # 徐某写下这一行：对数曲线
      mixed = i / 255.0 * (1 - k) + (log_v / 255.0) * k # 徐某写下这一行：混合
      lut[i] = XuMath.clamp_int((mixed * 255.0).round, 0, 255) # 徐某写下这一行：写表
    end # 徐某写下这一行：结束
    apply_channel_luts(src, lut, lut, lut) # 徐某写下这一行：应用
  end

  # 徐某写下这一行：结束对数

  def invert(src)
    # 徐某写下这一行：反色
    lut = Array.new(256) { |i| 255 - i } # 徐某写下这一行：反相表
    apply_channel_luts(src, lut, lut, lut) # 徐某写下这一行：应用
  end

  # 徐某写下这一行：结束反色

  def contrast_stretch(src, param)
    # 徐某写下这一行：分段线性拉伸
    knee = XuMath.clamp(param.to_f / 100.0, 0.05, 0.45) # 徐某写下这一行：拐点
    lut = Array.new(256) # 徐某写下这一行：表
    256.times do |i|
      # 徐某写下这一行：逐级
      x = i / 255.0 # 徐某写下这一行：输入
      y = if x < knee # 徐某写下这一行：暗部
            x * 0.5 # 徐某写下这一行：压暗
          elsif x > 1.0 - knee # 徐某写下这一行：亮部
            1.0 - (1.0 - x) * 0.5 # 徐某写下这一行：提亮
          else
            # 徐某写下这一行：中间
            0.5 + (x - 0.5) * 1.6 # 徐某写下这一行：拉开
          end # 徐某写下这一行：结束分支
      lut[i] = XuMath.clamp_int((y * 255.0).round, 0, 255) # 徐某写下这一行：写表
    end # 徐某写下这一行：结束
    apply_channel_luts(src, lut, lut, lut) # 徐某写下这一行：应用
  end

  # 徐某写下这一行：结束拉伸

  def pixelate(src, block)
    # 徐某写下这一行：像素化
    b = XuMath.clamp_int(block, 2, 256) # 徐某写下这一行：块大小
    w = src.width # 徐某写下这一行：宽
    h = src.height # 徐某写下这一行：高
    s = src.data # 徐某写下这一行：源
    nw = (w + b - 1) / b # 徐某写下这一行：块列数
    nh = (h + b - 1) / b # 徐某写下这一行：块行数
    sums = Array.new(nw * nh) { [0, 0, 0, 0, 0] } # 徐某写下这一行：每块累加
    y = 0 # 徐某写下这一行：行
    while y < h # 徐某写下这一行：逐行
      by = y / b # 徐某写下这一行：块行
      x = 0 # 徐某写下这一行：列
      while x < w # 徐某写下这一行：逐列
        bx = x / b # 徐某写下这一行：块列
        a = sums[by * nw + bx] # 徐某写下这一行：块累加器
        base = (y * w + x) * 4 # 徐某写下这一行：像素
        a[0] += s.getbyte(base) # 徐某写下这一行：红
        a[1] += s.getbyte(base + 1) # 徐某写下这一行：绿
        a[2] += s.getbyte(base + 2) # 徐某写下这一行：蓝
        a[3] += s.getbyte(base + 3) # 徐某写下这一行：alpha
        a[4] += 1 # 徐某写下这一行：计数
        x += 1 # 徐某写下这一行：下一个
      end # 徐某写下这一行：结束列
      y += 1 # 徐某写下这一行：下一行
    end # 徐某写下这一行：结束行
    dst = s.dup # 徐某写下这一行：结果
    y = 0 # 徐某写下这一行：行
    while y < h # 徐某写下这一行：逐行
      by = y / b # 徐某写下这一行：块行
      x = 0 # 徐某写下这一行：列
      while x < w # 徐某写下这一行：逐列
        bx = x / b # 徐某写下这一行：块列
        a = sums[by * nw + bx] # 徐某写下这一行：块累加
        base = (y * w + x) * 4 # 徐某写下这一行：像素
        cnt = [1, a[4]].max # 徐某写下这一行：计数防零
        dst.setbyte(base, (a[0] / cnt).round.clamp(0, 255)) # 徐某写下这一行：红均值
        dst.setbyte(base + 1, (a[1] / cnt).round.clamp(0, 255)) # 徐某写下这一行：绿均值
        dst.setbyte(base + 2, (a[2] / cnt).round.clamp(0, 255)) # 徐某写下这一行：蓝均值
        dst.setbyte(base + 3, (a[3] / cnt).round.clamp(0, 255)) # 徐某写下这一行：alpha 均值
        x += 1 # 徐某写下这一行：下一个
      end # 徐某写下这一行：结束列
      y += 1 # 徐某写下这一行：下一行
    end # 徐某写下这一行：结束行
    XuBitmap.new(w, h, dst) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束像素化

  def emboss(src)
    # 徐某写下这一行：浮雕
    convolve3x3(src, [-2, -1, 0, -1, 1, 1, 0, 1, 2], 128.0, true) # 徐某写下这一行：经典核
  end

  # 徐某写下这一行：结束浮雕

  def sketch(src)
    # 徐某写下这一行：素描
    gray = to_grayscale(src, 1, 1, 1) # 徐某写下这一行：灰度
    inv = invert(gray) # 徐某写下这一行：反相
    blur = gaussian_blur(inv, 6.0) # 徐某写下这一行：大模糊
    dst = gray.data.dup # 徐某写下这一行：结果
    g = gray.data # 徐某写下这一行：灰度
    b = blur.data # 徐某写下这一行：模糊
    n = src.width * src.height # 徐某写下这一行：像素数
    i = 0 # 徐某写下这一行：下标
    while i < n # 徐某写下这一行：逐像素
      base = i * 4 # 徐某写下这一行：基址
      gv = g.getbyte(base) # 徐某写下这一行：灰度值
      bv = b.getbyte(base) # 徐某写下这一行：模糊值
      dodge = bv >= 255 ? 255 : [255.0, gv * 255.0 / (255.0 - bv + 1.0)].min # 徐某写下这一行：颜色减淡
      v = dodge.round.clamp(0, 255) # 徐某写下这一行：转字节
      dst.setbyte(base, v) # 徐某写下这一行：红
      dst.setbyte(base + 1, v) # 徐某写下这一行：绿
      dst.setbyte(base + 2, v) # 徐某写下这一行：蓝
      i += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束
    XuBitmap.new(src.width, src.height, dst) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束素描

  def duotone(src, shadow, highlight)
    # 徐某写下这一行：双色调
    sr = XuMath.r_of(shadow) # 徐某写下这一行：暗部红
    sg = XuMath.g_of(shadow) # 徐某写下这一行：暗部绿
    sb = XuMath.b_of(shadow) # 徐某写下这一行：暗部蓝
    hr = XuMath.r_of(highlight) # 徐某写下这一行：亮部红
    hg = XuMath.g_of(highlight) # 徐某写下这一行：亮部绿
    hb = XuMath.b_of(highlight) # 徐某写下这一行：亮部蓝
    dst = src.data.dup # 徐某写下这一行：结果
    s = src.data # 徐某写下这一行：源
    n = src.width * src.height # 徐某写下这一行：像素数
    i = 0 # 徐某写下这一行：下标
    while i < n # 徐某写下这一行：逐像素
      base = i * 4 # 徐某写下这一行：基址
      luma = (0.2126 * s.getbyte(base) + 0.7152 * s.getbyte(base + 1) + 0.0722 * s.getbyte(base + 2)) / 255.0 # 徐某写下这一行：亮度
      dst.setbyte(base, XuMath.clamp_int((sr + (hr - sr) * luma).round, 0, 255)) # 徐某写下这一行：红插值
      dst.setbyte(base + 1, XuMath.clamp_int((sg + (hg - sg) * luma).round, 0, 255)) # 徐某写下这一行：绿
      dst.setbyte(base + 2, XuMath.clamp_int((sb + (hb - sb) * luma).round, 0, 255)) # 徐某写下这一行：蓝
      i += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束
    XuBitmap.new(src.width, src.height, dst) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束双色调

  def vignette(src, amount, midpoint, feather)
    # 徐某写下这一行：暗角
    return src.clone if amount.abs < 1e-6 # 徐某写下这一行：无需
    w = src.width # 徐某写下这一行：宽
    h = src.height # 徐某写下这一行：高
    cx = (w - 1) / 2.0 # 徐某写下这一行：中心
    cy = (h - 1) / 2.0 # 徐某写下这一行：中心
    max_dist = Math.sqrt(cx * cx + cy * cy) # 徐某写下这一行：最大距离
    mid = XuMath.clamp(midpoint.to_f / 100.0, 0.05, 0.95) # 徐某写下这一行：起始
    fk = XuMath.clamp(feather.to_f / 100.0, 0.01, 1.0) # 徐某写下这一行：羽化
    strength = amount.to_f / 100.0 # 徐某写下这一行：强度
    s = src.data.unpack('C*') # 徐某写下这一行：解包
    out = Array.new(s.length) # 徐某写下这一行：输出
    y = 0 # 徐某写下这一行：行
    while y < h # 徐某写下这一行：逐行
      dy = (y - cy) / max_dist # 徐某写下这一行：归一 y
      x = 0 # 徐某写下这一行：列
      while x < w # 徐某写下这一行：逐列
        dx = (x - cx) / max_dist # 徐某写下这一行：归一 x
        dist = Math.sqrt(dx * dx + dy * dy) # 徐某写下这一行：距离
        t = XuMath.smoothstep(mid, mid + fk, dist) # 徐某写下这一行：遮罩
        factor = 1.0 + strength * t # 徐某写下这一行：增益
        base = (y * w + x) * 4 # 徐某写下这一行：下标
        out[base] = (s[base] * factor).round.clamp(0, 255) # 徐某写下这一行：红
        out[base + 1] = (s[base + 1] * factor).round.clamp(0, 255) # 徐某写下这一行：绿
        out[base + 2] = (s[base + 2] * factor).round.clamp(0, 255) # 徐某写下这一行：蓝
        out[base + 3] = s[base + 3] # 徐某写下这一行：alpha
        x += 1 # 徐某写下这一行：下一个
      end # 徐某写下这一行：结束列
      y += 1 # 徐某写下这一行：下一行
    end # 徐某写下这一行：结束行
    XuBitmap.new(w, h, out.pack('C*')) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束暗角

  def soft_glow(src, threshold, amount, radius)
    # 徐某写下这一行：柔光
    return src.clone if amount.to_f <= 0 # 徐某写下这一行：无需
    blur = gaussian_blur(src, [2.0, radius.to_f].max) # 徐某写下这一行：模糊
    thr = XuMath.clamp(threshold.to_f / 100.0, 0.0, 1.0) # 徐某写下这一行：阈值
    k = XuMath.clamp(amount.to_f / 100.0, 0.0, 1.0) # 徐某写下这一行：强度
    dst = src.data.dup # 徐某写下这一行：结果
    p = src.data # 徐某写下这一行：原
    b = blur.data # 徐某写下这一行：模糊
    n = src.width * src.height # 徐某写下这一行：像素数
    i = 0 # 徐某写下这一行：下标
    while i < n # 徐某写下这一行：逐像素
      base = i * 4 # 徐某写下这一行：基址
      bl = (0.2126 * b.getbyte(base) + 0.7152 * b.getbyte(base + 1) + 0.0722 * b.getbyte(base + 2)) / 255.0 # 徐某写下这一行：亮度
      mask = XuMath.smoothstep(thr, 1.0, bl) # 徐某写下这一行：高光掩膜
      3.times do |c|
        # 徐某写下这一行：三通道
        dst.setbyte(base + c, XuMath.clamp_int((p.getbyte(base + c) + b.getbyte(base + c) * mask * k * 0.6).round, 0, 255)) # 徐某写下这一行：叠加
      end # 徐某写下这一行：结束通道
      i += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束
    XuBitmap.new(src.width, src.height, dst) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束柔光

  def halation(src, amount, scale, protect_ev)
    # 徐某写下这一行：光晕
    return src.clone if amount.to_f <= 0 # 徐某写下这一行：无需
    k = XuMath.clamp(amount.to_f / 100.0, 0.0, 1.0) # 徐某写下这一行：强度
    sigma = [2.0, [src.width, src.height].min / 90.0 * scale.to_f].max # 徐某写下这一行：扩散
    blur = gaussian_blur(src, sigma) # 徐某写下这一行：模糊
    protect = XuMath.clamp(1.0 - protect_ev.to_f / 10.0, 0.15, 1.0) # 徐某写下这一行：保护
    dst = src.data.dup # 徐某写下这一行：结果
    p = src.data # 徐某写下这一行：原
    b = blur.data # 徐某写下这一行：模糊
    n = src.width * src.height # 徐某写下这一行：像素数
    i = 0 # 徐某写下这一行：下标
    while i < n # 徐某写下这一行：逐像素
      base = i * 4 # 徐某写下这一行：基址
      bl = (0.2126 * b.getbyte(base) + 0.7152 * b.getbyte(base + 1) + 0.0722 * b.getbyte(base + 2)) / 255.0 # 徐某写下这一行：亮度
      mask = XuMath.smoothstep(0.55, 1.0, bl) * protect # 徐某写下这一行：掩膜
      dst.setbyte(base, XuMath.clamp_int((p.getbyte(base) + 200.0 * mask * k).round, 0, 255)) # 徐某写下这一行：偏红
      dst.setbyte(base + 1, XuMath.clamp_int((p.getbyte(base + 1) + 70.0 * mask * k).round, 0, 255)) # 徐某写下这一行：绿
      dst.setbyte(base + 2, XuMath.clamp_int((p.getbyte(base + 2) + 25.0 * mask * k).round, 0, 255)) # 徐某写下这一行：蓝
      i += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束
    XuBitmap.new(src.width, src.height, dst) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束光晕

  def glare(src, amount, threshold)
    # 徐某写下这一行：眩光
    return src.clone if amount.to_f <= 0 # 徐某写下这一行：无需
    k = XuMath.clamp(amount.to_f / 100.0, 0.0, 1.0) # 徐某写下这一行：强度
    blur = gaussian_blur(src, [6.0, [src.width, src.height].min / 25.0].max) # 徐某写下这一行：大模糊
    thr = XuMath.clamp(threshold.to_f / 100.0, 0.0, 1.0) # 徐某写下这一行：阈值
    dst = src.data.dup # 徐某写下这一行：结果
    p = src.data # 徐某写下这一行：原
    b = blur.data # 徐某写下这一行：模糊
    n = src.width * src.height # 徐某写下这一行：像素数
    i = 0 # 徐某写下这一行：下标
    while i < n # 徐某写下这一行：逐像素
      base = i * 4 # 徐某写下这一行：基址
      bl = (0.2126 * b.getbyte(base) + 0.7152 * b.getbyte(base + 1) + 0.0722 * b.getbyte(base + 2)) / 255.0 # 徐某写下这一行：亮度
      mask = XuMath.smoothstep(thr, 1.0, bl) # 徐某写下这一行：掩膜
      3.times do |c|
        # 徐某写下这一行：三通道
        dst.setbyte(base + c, XuMath.clamp_int((p.getbyte(base + c) + 255.0 * mask * k * 0.5).round, 0, 255)) # 徐某写下这一行：泛白
      end # 徐某写下这一行：结束通道
      i += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束
    XuBitmap.new(src.width, src.height, dst) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束眩光

  def diffusion(src, dtype, strength)
    # 徐某写下这一行：柔光镜
    return src.clone if strength.to_f <= 0 # 徐某写下这一行：无需
    k = XuMath.clamp(strength.to_f / 100.0, 0.0, 1.0) # 徐某写下这一行：强度
    blur = gaussian_blur(src, [2.0, [src.width, src.height].min / 120.0].max) # 徐某写下这一行：模糊
    tr, tg, tb = case dtype.to_i # 徐某写下这一行：色偏
                 when 0 then [1.05, 1.00, 0.94] # 徐某写下这一行：黑柔
                 when 1 then [1.02, 1.02, 1.02] # 徐某写下这一行：白柔
                 else [1.04, 0.98, 1.06] # 徐某写下这一行：珠光
                 end # 徐某写下这一行：结束色偏
    dst = src.data.dup # 徐某写下这一行：结果
    p = src.data # 徐某写下这一行：原
    b = blur.data # 徐某写下这一行：模糊
    n = src.width * src.height # 徐某写下这一行：像素数
    i = 0 # 徐某写下这一行：下标
    while i < n # 徐某写下这一行：逐像素
      base = i * 4 # 徐某写下这一行：基址
      dst.setbyte(base, XuMath.clamp_int((p.getbyte(base) * (1 - k * 0.6) + b.getbyte(base) * k * 0.6 * tr).round, 0, 255)) # 徐某写下这一行：红
      dst.setbyte(base + 1, XuMath.clamp_int((p.getbyte(base + 1) * (1 - k * 0.6) + b.getbyte(base + 1) * k * 0.6 * tg).round, 0, 255)) # 徐某写下这一行：绿
      dst.setbyte(base + 2, XuMath.clamp_int((p.getbyte(base + 2) * (1 - k * 0.6) + b.getbyte(base + 2) * k * 0.6 * tb).round, 0, 255)) # 徐某写下这一行：蓝
      i += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束
    XuBitmap.new(src.width, src.height, dst) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束柔光镜

  def scene_latitude(src, highlight_room, shadow_room, rolloff)
    # 徐某写下这一行：场景宽容度
    return src.clone if highlight_room.abs < 1e-6 && shadow_room.abs < 1e-6 # 徐某写下这一行：无需
    m = [1.0, rolloff.to_f].max # 徐某写下这一行：过渡指数
    dst = src.data.dup # 徐某写下这一行：结果
    s = src.data # 徐某写下这一行：源
    n = src.width * src.height # 徐某写下这一行：像素数
    i = 0 # 徐某写下这一行：下标
    while i < n # 徐某写下这一行：逐像素
      base = i * 4 # 徐某写下这一行：基址
      r = s.getbyte(base) / 255.0 # 徐某写下这一行：红
      g = s.getbyte(base + 1) / 255.0 # 徐某写下这一行：绿
      b = s.getbyte(base + 2) / 255.0 # 徐某写下这一行：蓝
      luma = 0.2126 * r + 0.7152 * g + 0.0722 * b # 徐某写下这一行：亮度
      mapped = luma # 徐某写下这一行：映射值
      if highlight_room > 0 && luma > 0.5 # 徐某写下这一行：高光压缩
        mapped = 0.5 + 0.5 * (((luma - 0.5) / 0.5).clamp(0, 1) ** (1.0 / (1.0 + highlight_room.to_f * 0.25))) # 徐某写下这一行：公式
      end # 徐某写下这一行：结束高光
      if shadow_room > 0 && luma < 0.5 # 徐某写下这一行：阴影提亮
        mapped = 0.5 - 0.5 * (((0.5 - luma) / 0.5).clamp(0, 1) ** (1.0 + shadow_room.to_f * 0.25)) # 徐某写下这一行：公式
      end # 徐某写下这一行：结束阴影
      ratio = luma > 1e-5 ? mapped / luma : 1.0 # 徐某写下这一行：比例
      scaled = 1.0 + (ratio - 1.0) / m # 徐某写下这一行：rolloff
      dst.setbyte(base, XuMath.clamp_int((r * scaled * 255).round, 0, 255)) # 徐某写下这一行：红
      dst.setbyte(base + 1, XuMath.clamp_int((g * scaled * 255).round, 0, 255)) # 徐某写下这一行：绿
      dst.setbyte(base + 2, XuMath.clamp_int((b * scaled * 255).round, 0, 255)) # 徐某写下这一行：蓝
      i += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束
    XuBitmap.new(src.width, src.height, dst) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束宽容度

  def contrast_mask(src, highlights, shadows)
    # 徐某写下这一行：对比遮罩
    return src.clone if highlights.abs < 1e-6 && shadows.abs < 1e-6 # 徐某写下这一行：无需
    base = gaussian_blur(src, [8.0, [src.width, src.height].min / 18.0].max) # 徐某写下这一行：低频
    dst = src.data.dup # 徐某写下这一行：结果
    p = src.data # 徐某写下这一行：原
    b = base.data # 徐某写下这一行：低频
    n = src.width * src.height # 徐某写下这一行：像素数
    i = 0 # 徐某写下这一行：下标
    while i < n # 徐某写下这一行：逐像素
      basei = i * 4 # 徐某写下这一行：基址
      local = (0.2126 * b.getbyte(basei) + 0.7152 * b.getbyte(basei + 1) + 0.0722 * b.getbyte(basei + 2)) / 255.0 # 徐某写下这一行：局部亮度
      mask = XuMath.smoothstep(0.5, 1.0, local) # 徐某写下这一行：高光权重
      delta = highlights.to_f / 100.0 * mask * 55.0 + shadows.to_f / 100.0 * (1 - mask) * 55.0 # 徐某写下这一行：增量
      3.times do |c|
        # 徐某写下这一行：三通道
        dst.setbyte(basei + c, XuMath.clamp_int((p.getbyte(basei + c) + delta).round, 0, 255)) # 徐某写下这一行：同加
      end # 徐某写下这一行：结束通道
      i += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束
    XuBitmap.new(src.width, src.height, dst) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束对比遮罩

  def film_grain(src, amount, size, roughness, color_ratio)
    # 徐某写下这一行：胶片颗粒
    return src.clone if amount.to_f <= 0 # 徐某写下这一行：无需
    k = XuMath.clamp(amount.to_f / 100.0, 0.0, 1.0) * 42.0 # 徐某写下这一行：幅度
    block = XuMath.clamp(size.to_f, 0.5, 4.0) # 徐某写下这一行：尺寸
    rough = XuMath.clamp(roughness.to_f / 100.0, 0.0, 1.0) # 徐某写下这一行：粗糙
    color = XuMath.clamp(color_ratio.to_f / 100.0, 0.0, 1.0) # 徐某写下这一行：彩色比例
    step = [1, (block * 1.5).round].max # 徐某写下这一行：采样步长
    w = src.width # 徐某写下这一行：宽
    h = src.height # 徐某写下这一行：高
    nw = (w + step - 1) / step # 徐某写下这一行：噪声列数
    nh = (h + step - 1) / step # 徐某写下这一行：噪声行数
    n0s = Array.new(nw * nh) # 徐某写下这一行：单色噪声表
    n1s = Array.new(nw * nh) # 徐某写下这一行：彩色噪声表
    n2s = Array.new(nw * nh) # 徐某写下这一行：彩色噪声表
    yy = 0 # 徐某写下这一行：噪声行
    while yy < nh # 徐某写下这一行：逐噪声行
      xx = 0 # 徐某写下这一行：噪声列
      while xx < nw # 徐某写下这一行：逐噪声列
        n0s[yy * nw + xx] = XuMath.noise_hash(xx, yy, 1337) # 徐某写下这一行：单色
        n1s[yy * nw + xx] = XuMath.noise_hash(xx, yy, 7331) # 徐某写下这一行：彩色
        n2s[yy * nw + xx] = XuMath.noise_hash(xx, yy, 4242) # 徐某写下这一行：彩色
        xx += 1 # 徐某写下这一行：下一个
      end # 徐某写下这一行：结束列
      yy += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束行
    s = src.data.unpack('C*') # 徐某写下这一行：解包，数组访问更快
    out = Array.new(s.length) # 徐某写下这一行：输出
    y = 0 # 徐某写下这一行：行
    while y < h # 徐某写下这一行：逐行
      gy = y / step # 徐某写下这一行：噪声行
      x = 0 # 徐某写下这一行：列
      while x < w # 徐某写下这一行：逐列
        base = (y * w + x) * 4 # 徐某写下这一行：基址
        nidx = gy * nw + x / step # 徐某写下这一行：噪声下标
        r = s[base] # 徐某写下这一行：红
        g = s[base + 1] # 徐某写下这一行：绿
        b = s[base + 2] # 徐某写下这一行：蓝
        luma = (0.2126 * r + 0.7152 * g + 0.0722 * b) / 255.0 # 徐某写下这一行：亮度
        weight = 0.35 + 0.65 * (1.0 - (luma - 0.5).abs * 2.0) # 徐某写下这一行：中间调权重
        mono = n0s[nidx] * k * weight * (1.0 - rough * 0.3) # 徐某写下这一行：单色
        out[base] = XuMath.clamp_int((r + mono * (1 - color) + n1s[nidx] * k * weight * color).round, 0, 255) # 徐某写下这一行：红
        out[base + 1] = XuMath.clamp_int((g + mono * (1 - color) + n2s[nidx] * k * weight * color).round, 0, 255) # 徐某写下这一行：绿
        out[base + 2] = XuMath.clamp_int((b + mono * (1 - color) + n0s[nidx] * k * weight * color).round, 0, 255) # 徐某写下这一行：蓝
        out[base + 3] = s[base + 3] # 徐某写下这一行：alpha
        x += 1 # 徐某写下这一行：下一个
      end # 徐某写下这一行：结束列
      y += 1 # 徐某写下这一行：下一行
    end # 徐某写下这一行：结束行
    XuBitmap.new(w, h, out.pack('C*')) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束颗粒

  def apply_hsl_bands(src, hue, sat, lum)
    # 徐某写下这一行：八色区 HSL
    dst = src.data.dup # 徐某写下这一行：结果
    s = src.data # 徐某写下这一行：源
    n = src.width * src.height # 徐某写下这一行：像素数
    i = 0 # 徐某写下这一行：下标
    while i < n # 徐某写下这一行：逐像素
      base = i * 4 # 徐某写下这一行：基址
      r = s.getbyte(base) / 255.0 # 徐某写下这一行：红
      g = s.getbyte(base + 1) / 255.0 # 徐某写下这一行：绿
      b = s.getbyte(base + 2) / 255.0 # 徐某写下这一行：蓝
      h, sa, v = XuMath.rgb_to_hsv(r, g, b) # 徐某写下这一行：转 HSV
      band = XuMath.clamp_int((h / 45.0).floor, 0, 7) # 徐某写下这一行：色区
      center = band * 45.0 + 22.5 # 徐某写下这一行：中心
      dist = (h - center).abs # 徐某写下这一行：距离
      dist = [dist, 360.0 - dist].min # 徐某写下这一行：环形距离
      weight = [0.0, 1.0 - dist / 30.0].max # 徐某写下这一行：权重
      h2 = (h + hue[band] * 0.3 * weight + 360.0) % 360.0 # 徐某写下这一行：色相
      s2 = XuMath.clamp(sa * (1.0 + sat[band] / 100.0 * weight), 0.0, 1.0) # 徐某写下这一行：饱和
      v2 = XuMath.clamp(v * (1.0 + lum[band] / 100.0 * weight), 0.0, 1.0) # 徐某写下这一行：明度
      nr, ng, nb = XuMath.hsv_to_rgb(h2, s2, v2) # 徐某写下这一行：转回
      dst.setbyte(base, XuMath.clamp_int((nr * 255).round, 0, 255)) # 徐某写下这一行：红
      dst.setbyte(base + 1, XuMath.clamp_int((ng * 255).round, 0, 255)) # 徐某写下这一行：绿
      dst.setbyte(base + 2, XuMath.clamp_int((nb * 255).round, 0, 255)) # 徐某写下这一行：蓝
      i += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束
    XuBitmap.new(src.width, src.height, dst) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束八色区

  def split_color(hue)
    # 徐某写下这一行：色相转纯色
    h = hue.to_f % 360.0 # 徐某写下这一行：归一
    c = 1.0 # 徐某写下这一行：色度
    x = 1.0 - ((h / 60.0) % 2.0 - 1.0).abs # 徐某写下这一行：中间
    return [c, x, 0.0] if h < 60 # 徐某写下这一行：红黄
    return [x, c, 0.0] if h < 120 # 徐某写下这一行：黄绿
    return [0.0, c, x] if h < 180 # 徐某写下这一行：绿青
    return [0.0, x, c] if h < 240 # 徐某写下这一行：青蓝
    return [x, 0.0, c] if h < 300 # 徐某写下这一行：蓝洋红
    [c, 0.0, x] # 徐某写下这一行：洋红红
  end

  # 徐某写下这一行：结束纯色

  def apply_split_tone(src, shadow_hue, shadow_sat, highlight_hue, highlight_sat, balance)
    # 徐某写下这一行：分离色调
    return src.clone if shadow_sat.to_f <= 0 && highlight_sat.to_f <= 0 # 徐某写下这一行：无需
    sr, sg, sb = split_color(shadow_hue) # 徐某写下这一行：阴影色
    hr, hg, hb = split_color(highlight_hue) # 徐某写下这一行：高光色
    split = XuMath.clamp(0.5 + balance.to_f / 200.0, 0.0, 1.0) # 徐某写下这一行：分界
    s_amount = XuMath.clamp(shadow_sat.to_f / 100.0, 0.0, 1.0) * 0.35 # 徐某写下这一行：阴影强度
    h_amount = XuMath.clamp(highlight_sat.to_f / 100.0, 0.0, 1.0) * 0.35 # 徐某写下这一行：高光强度
    smask = Array.new(256) # 徐某写下这一行：阴影掩膜表
    hmask = Array.new(256) # 徐某写下这一行：高光掩膜表
    bmask = Array.new(256) # 徐某写下这一行：原图权重表
    256.times do |i|
      # 徐某写下这一行：逐级
      luma = i / 255.0 # 徐某写下这一行：亮度
      sm = (1 - XuMath.smoothstep(0, split, luma)) * s_amount # 徐某写下这一行：阴影权重
      hm = XuMath.smoothstep(split, 1, luma) * h_amount # 徐某写下这一行：高光权重
      smask[i] = sm # 徐某写下这一行：存
      hmask[i] = hm # 徐某写下这一行：存
      bmask[i] = 1 - sm - hm # 徐某写下这一行：原图权重
    end # 徐某写下这一行：结束
    s = src.data.unpack('C*') # 徐某写下这一行：解包
    out = Array.new(s.length) # 徐某写下这一行：输出
    i = 0 # 徐某写下这一行：像素下标
    n = src.width * src.height # 徐某写下这一行：像素数
    while i < n # 徐某写下这一行：逐像素
      base = i * 4 # 徐某写下这一行：基址
      r = s[base] # 徐某写下这一行：红
      g = s[base + 1] # 徐某写下这一行：绿
      b = s[base + 2] # 徐某写下这一行：蓝
      li = (0.2126 * r + 0.7152 * g + 0.0722 * b).round.clamp(0, 255) # 徐某写下这一行：亮度下标
      sm = smask[li] # 徐某写下这一行：阴影权重
      hm = hmask[li] # 徐某写下这一行：高光权重
      bw = bmask[li] # 徐某写下这一行：原图权重
      out[base] = (r * bw + sr * 255 * sm + hr * 255 * hm).round.clamp(0, 255) # 徐某写下这一行：红
      out[base + 1] = (g * bw + sg * 255 * sm + hg * 255 * hm).round.clamp(0, 255) # 徐某写下这一行：绿
      out[base + 2] = (b * bw + sb * 255 * sm + hb * 255 * hm).round.clamp(0, 255) # 徐某写下这一行：蓝
      out[base + 3] = s[base + 3] # 徐某写下这一行：alpha
      i += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束
    XuBitmap.new(src.width, src.height, out.pack('C*')) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束分离色调

  def apply_color_balance(src, shadow, mid, high)
    # 徐某写下这一行：三色调平衡
    s = src.data.unpack('C*') # 徐某写下这一行：解包
    out = Array.new(s.length) # 徐某写下这一行：输出
    i = 0 # 徐某写下这一行：下标
    while i < src.width * src.height # 徐某写下这一行：逐像素
      base = i * 4 # 徐某写下这一行：基址
      r = s[base]; g = s[base + 1]; b = s[base + 2] # 徐某写下这一行：三通道
      luma = (0.2126 * r + 0.7152 * g + 0.0722 * b) / 255.0 # 徐某写下这一行：亮度
      sw = (1 - luma) * (1 - luma) # 徐某写下这一行：阴影权重
      mw = 1 - (luma - 0.5).abs * 2 # 徐某写下这一行：中间调
      hw = luma * luma # 徐某写下这一行：高光
      out[base] = (r + (shadow[0] * sw + mid[0] * mw + high[0] * hw) * 1.2).round.clamp(0, 255) # 徐某写下这一行：红
      out[base + 1] = (g + (shadow[1] * sw + mid[1] * mw + high[1] * hw) * 1.2).round.clamp(0, 255) # 徐某写下这一行：绿
      out[base + 2] = (b + (shadow[2] * sw + mid[2] * mw + high[2] * hw) * 1.2).round.clamp(0, 255) # 徐某写下这一行：蓝
      out[base + 3] = s[base + 3] # 徐某写下这一行：alpha
      i += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束
    XuBitmap.new(src.width, src.height, out.pack('C*')) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束颜色平衡

  def estimate_gray_world(src)
    # 徐某写下这一行：灰世界白平衡
    step_x = [1, src.width / 320].max # 徐某写下这一行：横向步长
    step_y = [1, src.height / 240].max # 徐某写下这一行：纵向步长
    sr = sg = sb = count = 0 # 徐某写下这一行：累加
    y = 0 # 徐某写下这一行：行
    while y < src.height # 徐某写下这一行：逐行
      base = y * src.width * 4 # 徐某写下这一行：行基址
      x = 0 # 徐某写下这一行：列
      while x < src.width # 徐某写下这一行：逐列
        i = base + x * 4 # 徐某写下这一行：下标
        r = src.data.getbyte(i) # 徐某写下这一行：红
        g = src.data.getbyte(i + 1) # 徐某写下这一行：绿
        b = src.data.getbyte(i + 2) # 徐某写下这一行：蓝
        luma = 0.2126 * r + 0.7152 * g + 0.0722 * b # 徐某写下这一行：亮度
        if luma >= 20 && luma <= 240 # 徐某写下这一行：排除极黑极白
          sr += r # 徐某写下这一行：累加
          sg += g # 徐某写下这一行：累加
          sb += b # 徐某写下这一行：累加
          count += 1 # 徐某写下这一行：计数
        end # 徐某写下这一行：结束判断
        x += step_x # 徐某写下这一行：步进
      end # 徐某写下这一行：结束列
      y += step_y # 徐某写下这一行：步进
    end # 徐某写下这一行：结束行
    return [1.0, 1.0, 1.0] if count.zero? # 徐某写下这一行：没样本
    ar = sr.to_f / count # 徐某写下这一行：平均红
    ag = sg.to_f / count # 徐某写下这一行：平均绿
    ab = sb.to_f / count # 徐某写下这一行：平均蓝
    gray = (ar + ag + ab) / 3.0 # 徐某写下这一行：目标灰
    [XuMath.clamp(gray / [1.0, ar].max, 0.4, 2.5), XuMath.clamp(gray / [1.0, ag].max, 0.4, 2.5), XuMath.clamp(gray / [1.0, ab].max, 0.4, 2.5)] # 徐某写下这一行：增益
  end

  # 徐某写下这一行：结束灰世界

  def estimate_auto_exposure_ev(src)
    # 徐某写下这一行：自动曝光
    step_x = [1, src.width / 400].max # 徐某写下这一行：横向步长
    step_y = [1, src.height / 300].max # 徐某写下这一行：纵向步长
    vals = [] # 徐某写下这一行：采样值
    y = 0 # 徐某写下这一行：行
    while y < src.height # 徐某写下这一行：逐行
      base = y * src.width * 4 # 徐某写下这一行：基址
      x = 0 # 徐某写下这一行：列
      while x < src.width # 徐某写下这一行：逐列
        i = base + x * 4 # 徐某写下这一行：下标
        vals << 0.2126 * src.data.getbyte(i) + 0.7152 * src.data.getbyte(i + 1) + 0.0722 * src.data.getbyte(i + 2) # 徐某写下这一行：亮度
        x += step_x # 徐某写下这一行：步进
      end # 徐某写下这一行：结束列
      y += step_y # 徐某写下这一行：步进
    end # 徐某写下这一行：结束行
    return 0.0 if vals.empty? # 徐某写下这一行：无样本
    vals.sort! # 徐某写下这一行：排序求中位数
    median = [1.0, vals[vals.length / 2]].max # 徐某写下这一行：中位数
    XuMath.clamp(Math.log2(0.46 * 255.0 / median), -3.0, 3.0) # 徐某写下这一行：EV
  end

  # 徐某写下这一行：结束自动曝光

  def histogram(src)
    # 徐某写下这一行：直方图
    red = Array.new(256, 0) # 徐某写下这一行：红桶
    green = Array.new(256, 0) # 徐某写下这一行：绿桶
    blue = Array.new(256, 0) # 徐某写下这一行：蓝桶
    luma = Array.new(256, 0) # 徐某写下这一行：亮度桶
    s = src.data.unpack('C*') # 徐某写下这一行：解包
    i = 0 # 徐某写下这一行：下标
    while i < src.width * src.height # 徐某写下这一行：逐像素
      base = i * 4 # 徐某写下这一行：基址
      r = s[base] # 徐某写下这一行：红
      g = s[base + 1] # 徐某写下这一行：绿
      b = s[base + 2] # 徐某写下这一行：蓝
      red[r] += 1 # 徐某写下这一行：红计数
      green[g] += 1 # 徐某写下这一行：绿计数
      blue[b] += 1 # 徐某写下这一行：蓝计数
      luma[(0.2126 * r + 0.7152 * g + 0.0722 * b).round.clamp(0, 255)] += 1 # 徐某写下这一行：亮度计数
      i += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束
    { red: red, green: green, blue: blue, luma: luma, max: [red.max, green.max, blue.max, 1].max } # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束直方图

  def convert_color_space(src, target_space)
    # 徐某写下这一行：色彩空间转换
    space = (target_space || 'sRGB').strip # 徐某写下这一行：目标
    return src.clone if space.empty? || space.downcase == 'srgb' # 徐某写下这一行：无需
    s = space.downcase # 徐某写下这一行：小写比较
    target = case s # 徐某写下这一行：目标矩阵
             when 'adobergb' then [0.5767309, 0.1855540, 0.1881852, 0.2973769, 0.6273491, 0.0752741, 0.0270343, 0.0706872, 0.9911085] # 徐某写下这一行：AdobeRGB
             when 'prophoto', 'prophoto rgb' then [0.7976749, 0.1351917, 0.0313534, 0.2880402, 0.7118741, 0.0000857, 0.0, 0.0, 0.8252100] # 徐某写下这一行：ProPhoto
             when 'displayp3', 'p3' then [0.4865709, 0.2656677, 0.1982173, 0.2289746, 0.6917385, 0.0792869, 0.0, 0.0451134, 1.0439444] # 徐某写下这一行：DisplayP3
             when 'rec2020', 'bt.2020' then [0.6369580, 0.1446169, 0.1688810, 0.2627002, 0.6779981, 0.0593017, 0.0, 0.0280727, 1.0609851] # 徐某写下这一行：Rec2020
             else nil # 徐某写下这一行：未知
             end # 徐某写下这一行：结束选择
    return src.clone unless target # 徐某写下这一行：不转
    gamma = case s # 徐某写下这一行：目标伽马
            when 'adobergb' then 2.19921875 # 徐某写下这一行：AdobeRGB
            when 'prophoto', 'prophoto rgb' then 1.8 # 徐某写下这一行：ProPhoto
            else 2.2 # 徐某写下这一行：P3/2020
            end # 徐某写下这一行：结束伽马
    srgb = [0.4124564, 0.3575761, 0.1804375, 0.2126729, 0.7151522, 0.0721750, 0.0193339, 0.1191920, 0.9503041] # 徐某写下这一行：sRGB→XYZ
    inv = XuMath.invert3x3(target) # 徐某写下这一行：目标逆矩阵
    combo = Array.new(9, 0.0) # 徐某写下这一行：组合矩阵
    3.times do |r|
      # 徐某写下这一行：行
      3.times do |c|
        # 徐某写下这一行：列
        v = 0.0 # 徐某写下这一行：累加
        3.times { |k| v += inv[r * 3 + k] * srgb[k * 3 + c] } # 徐某写下这一行：矩阵乘
        combo[r * 3 + c] = v # 徐某写下这一行：写入
      end # 徐某写下这一行：结束列
    end # 徐某写下这一行：结束行
    dst = src.data.dup # 徐某写下这一行：结果
    n = src.width * src.height # 徐某写下这一行：像素数
    i = 0 # 徐某写下这一行：下标
    while i < n # 徐某写下这一行：逐像素
      base = i * 4 # 徐某写下这一行：基址
      r = XuMath.srgb_to_linear(src.data.getbyte(base) / 255.0) # 徐某写下这一行：线性红
      g = XuMath.srgb_to_linear(src.data.getbyte(base + 1) / 255.0) # 徐某写下这一行：线性绿
      b = XuMath.srgb_to_linear(src.data.getbyte(base + 2) / 255.0) # 徐某写下这一行：线性蓝
      nr = combo[0] * r + combo[1] * g + combo[2] * b # 徐某写下这一行：矩阵红
      ng = combo[3] * r + combo[4] * g + combo[5] * b # 徐某写下这一行：矩阵绿
      nb = combo[6] * r + combo[7] * g + combo[8] * b # 徐某写下这一行：矩阵蓝
      dst.setbyte(base, XuMath.clamp_int((XuMath.clamp(nr, 0, 1) ** (1.0 / gamma) * 255).round, 0, 255)) # 徐某写下这一行：编码红
      dst.setbyte(base + 1, XuMath.clamp_int((XuMath.clamp(ng, 0, 1) ** (1.0 / gamma) * 255).round, 0, 255)) # 徐某写下这一行：编码绿
      dst.setbyte(base + 2, XuMath.clamp_int((XuMath.clamp(nb, 0, 1) ** (1.0 / gamma) * 255).round, 0, 255)) # 徐某写下这一行：编码蓝
      i += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束
    XuBitmap.new(src.width, src.height, dst) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束色彩空间
end # 徐某写下这一行：结束算子模块
