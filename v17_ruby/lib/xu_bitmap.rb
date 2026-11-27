# -*- coding: utf-8 -*-
# =============================================================================
# xu_bitmap.rb —— 位图容器：RGBA 字节串 + 几何/缩放/编码
# 作者：徐某
# 说明：C# 版用 int[] 存 0xAARRGGBB；Ruby 版用一条二进制字符串存 RGBA，
#       每像素四字节，索引 = (y*宽 + x)*4。字符串的 getbyte/setbyte 在 Ruby 里
#       比数组更快也更省内存。徐某把“取像素、双线性、旋转、裁剪、PNG 编码”
#       集中在这里，算法文件就干净了。
# =============================================================================

require 'zlib' # 徐某写下这一行：PNG 的 IDAT 要 zlib 压缩
require_relative 'xu_math' # 徐某写下这一行：钳制、亮度、ARGB
require_relative 'xu_gdi' # 徐某写下这一行：JPEG/PNG/BMP/TIFF 解码编码

class XuBitmap # 徐某写下这一行：一张 RGBA 位图
  attr_accessor :width, :height, :data # 徐某写下这一行：宽、高、RGBA 字节串

  def initialize(width, height, data = nil, fill_alpha = 0)
    # 徐某写下这一行：构造：可给现成像素串
    @width = [1, width.to_i].max # 徐某写下这一行：宽至少 1，避免除零
    @height = [1, height.to_i].max # 徐某写下这一行：高至少 1
    if data # 徐某写下这一行：有现成数据
      @data = data.b # 徐某写下这一行：强制二进制编码
    else
      # 徐某写下这一行：没有就新建
      @data = ("\x00".b * (@width * @height * 4)) # 徐某写下这一行：全零缓冲
      if fill_alpha.to_i > 0 # 徐某写下这一行：需要不透明底色
        a = XuMath.clamp_int(fill_alpha, 0, 255) # 徐某写下这一行：alpha 钳制
        i = 3 # 徐某写下这一行：alpha 字节下标
        total = @width * @height * 4 # 徐某写下这一行：总字节数
        while i < total # 徐某写下这一行：逐像素写 alpha
          @data.setbyte(i, a) # 徐某写下这一行：写入
          i += 4 # 徐某写下这一行：下一个像素
        end # 徐某写下这一行：结束 alpha 填充
      end # 徐某写下这一行：结束底色分支
    end # 徐某写下这一行：结束构造分支
  end

  # 徐某写下这一行：结束构造

  def self.from_file(path, max_edge = nil)
    # 徐某写下这一行：从文件读取（可限制长边）
    res = XuGdi.load_bitmap(path, max_edge) # 徐某写下这一行：先走 GDI+
    if res.nil? # 徐某写下这一行：常规解码失败
      raw = XuGdi.extract_raw_preview(path) # 徐某写下这一行：尝试 RAW 内嵌 JPEG
      if raw # 徐某写下这一行：找到了
        begin
          # 徐某写下这一行：读临时文件可能失败
          res = XuGdi.load_bitmap(raw, max_edge) # 徐某写下这一行：解码预览
        ensure
          # 徐某写下这一行：无论成败
          File.delete(raw) if File.file?(raw) # 徐某写下这一行：清掉临时文件
        end # 徐某写下这一行：结束清理
      end # 徐某写下这一行：结束 RAW 分支
    end # 徐某写下这一行：结束兜底
    return nil unless res # 徐某写下这一行：仍然失败
    new(res[0], res[1], res[2]) # 徐某写下这一行：包装成位图
  end

  # 徐某写下这一行：结束读取

  def self.from_file!(path, max_edge = nil)
    # 徐某写下这一行：读取失败就抛异常，给界面显示原因
    bmp = from_file(path, max_edge) # 徐某写下这一行：尝试读取
    raise "无法解码图像：#{path}" unless bmp # 徐某写下这一行：失败抛出中文信息
    bmp # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束强制读取

  def clone # 徐某写下这一行：深拷贝，算法标准起手式
    XuBitmap.new(@width, @height, @data.dup) # 徐某写下这一行：复制像素串
  end

  # 徐某写下这一行：结束复制

  def byte_size # 徐某写下这一行：像素占用字节数
    @data.bytesize # 徐某写下这一行：直接问字符串
  end

  # 徐某写下这一行：结束字节数

  def get(x, y)
    # 徐某写下这一行：取像素 0xAARRGGBB，越界钳边
    cx = XuMath.clamp_int(x, 0, @width - 1) # 徐某写下这一行：x 钳制
    cy = XuMath.clamp_int(y, 0, @height - 1) # 徐某写下这一行：y 钳制
    i = (cy * @width + cx) * 4 # 徐某写下这一行：字节下标
    XuMath.argb(@data.getbyte(i + 3), @data.getbyte(i), @data.getbyte(i + 1), @data.getbyte(i + 2)) # 徐某写下这一行：合成 ARGB
  end

  # 徐某写下这一行：结束取像素

  def rgba_at(x, y)
    # 徐某写下这一行：取 [r,g,b,a]
    return [0, 0, 0, 0] if x < 0 || y < 0 || x >= @width || y >= @height # 徐某写下这一行：越界给透明
    i = (y * @width + x) * 4 # 徐某写下这一行：下标
    [@data.getbyte(i), @data.getbyte(i + 1), @data.getbyte(i + 2), @data.getbyte(i + 3)] # 徐某写下这一行：四字节
  end

  # 徐某写下这一行：结束取 RGBA

  def set_rgba(x, y, r, g, b, a = 255)
    # 徐某写下这一行：写像素
    return if x < 0 || y < 0 || x >= @width || y >= @height # 徐某写下这一行：越界忽略
    i = (y * @width + x) * 4 # 徐某写下这一行：下标
    @data.setbyte(i, r.to_i & 0xFF) # 徐某写下这一行：红
    @data.setbyte(i + 1, g.to_i & 0xFF) # 徐某写下这一行：绿
    @data.setbyte(i + 2, b.to_i & 0xFF) # 徐某写下这一行：蓝
    @data.setbyte(i + 3, a.to_i & 0xFF) # 徐某写下这一行：alpha
  end

  # 徐某写下这一行：结束写像素

  def sample_bilinear(x, y)
    # 徐某写下这一行：双线性采样，返回 [r,g,b,a]
    cx = XuMath.clamp(x.to_f, 0.0, @width - 1) # 徐某写下这一行：x 钳制
    cy = XuMath.clamp(y.to_f, 0.0, @height - 1) # 徐某写下这一行：y 钳制
    x0 = cx.floor # 徐某写下这一行：左列
    y0 = cy.floor # 徐某写下这一行：上行
    x1 = [x0 + 1, @width - 1].min # 徐某写下这一行：右列
    y1 = [y0 + 1, @height - 1].min # 徐某写下这一行：下行
    fx = cx - x0 # 徐某写下这一行：横向权重
    fy = cy - y0 # 徐某写下这一行：纵向权重
    i00 = (y0 * @width + x0) * 4 # 徐某写下这一行：左上
    i10 = (y0 * @width + x1) * 4 # 徐某写下这一行：右上
    i01 = (y1 * @width + x0) * 4 # 徐某写下这一行：左下
    i11 = (y1 * @width + x1) * 4 # 徐某写下这一行：右下
    w00 = (1 - fx) * (1 - fy) # 徐某写下这一行：左上权重
    w10 = fx * (1 - fy) # 徐某写下这一行：右上权重
    w01 = (1 - fx) * fy # 徐某写下这一行：左下权重
    w11 = fx * fy # 徐某写下这一行：右下权重
    out = [0, 0, 0, 0] # 徐某写下这一行：输出四通道
    4.times do |c|
      # 徐某写下这一行：逐通道插值
      v = @data.getbyte(i00 + c) * w00 + @data.getbyte(i10 + c) * w10 + @data.getbyte(i01 + c) * w01 + @data.getbyte(i11 + c) * w11 # 徐某写下这一行：四邻域加权
      out[c] = XuMath.clamp_int(v.round, 0, 255) # 徐某写下这一行：四舍五入并钳制
    end # 徐某写下这一行：结束通道循环
    out # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束双线性

  def resample(width, height)
    # 徐某写下这一行：双线性缩放
    width = [1, width.to_i].max # 徐某写下这一行：目标宽至少 1
    height = [1, height.to_i].max # 徐某写下这一行：目标高至少 1
    sx = @width.to_f / width # 徐某写下这一行：横向比例
    sy = @height.to_f / height # 徐某写下这一行：纵向比例
    xmap = Array.new(width) # 徐某写下这一行：预计算源 x
    width.times do |x|
      # 徐某写下这一行：逐列
      xmap[x] = XuMath.clamp((x + 0.5) * sx - 0.5, 0.0, @width - 1) # 徐某写下这一行：像素中心对齐
    end # 徐某写下这一行：结束列预计算
    out = String.new(capacity: width * height * 4) # 徐某写下这一行：输出缓冲
    out.force_encoding(Encoding::BINARY) # 徐某写下这一行：二进制
    height.times do |y|
      # 徐某写下这一行：逐行
      yf = XuMath.clamp((y + 0.5) * sy - 0.5, 0.0, @height - 1) # 徐某写下这一行：源 y
      y0 = yf.floor # 徐某写下这一行：上行
      y1 = [y0 + 1, @height - 1].min # 徐某写下这一行：下行
      fy = yf - y0 # 徐某写下这一行：纵向权重
      base0 = y0 * @width * 4 # 徐某写下这一行：上行基址
      base1 = y1 * @width * 4 # 徐某写下这一行：下行基址
      width.times do |x|
        # 徐某写下这一行：逐列
        xf = xmap[x] # 徐某写下这一行：源 x
        x0 = xf.floor # 徐某写下这一行：左列
        x1 = [x0 + 1, @width - 1].min # 徐某写下这一行：右列
        fx = xf - x0 # 徐某写下这一行：横向权重
        i00 = base0 + x0 * 4 # 徐某写下这一行：左上
        i10 = base0 + x1 * 4 # 徐某写下这一行：右上
        i01 = base1 + x0 * 4 # 徐某写下这一行：左下
        i11 = base1 + x1 * 4 # 徐某写下这一行：右下
        w00 = (1 - fx) * (1 - fy) # 徐某写下这一行：权重
        w10 = fx * (1 - fy) # 徐某写下这一行：权重
        w01 = (1 - fx) * fy # 徐某写下这一行：权重
        w11 = fx * fy # 徐某写下这一行：权重
        4.times do |c|
          # 徐某写下这一行：逐通道
          v = @data.getbyte(i00 + c) * w00 + @data.getbyte(i10 + c) * w10 + @data.getbyte(i01 + c) * w01 + @data.getbyte(i11 + c) * w11 # 徐某写下这一行：插值
          out << XuMath.clamp_int(v.round, 0, 255).chr # 徐某写下这一行：写入
        end # 徐某写下这一行：结束通道
      end # 徐某写下这一行：结束列
    end # 徐某写下这一行：结束行
    XuBitmap.new(width, height, out) # 徐某写下这一行：返回新位图
  end

  # 徐某写下这一行：结束缩放

  def fit_preview(max_edge)
    # 徐某写下这一行：按长边限制缩放
    long_edge = [@width, @height].max # 徐某写下这一行：原长边
    return clone if long_edge <= max_edge.to_i # 徐某写下这一行：够小就复制
    scale = max_edge.to_f / long_edge # 徐某写下这一行：比例
    resample((@width * scale).round, (@height * scale).round) # 徐某写下这一行：缩放
  end

  # 徐某写下这一行：结束预览缩放

  def rotate_quarter(turns)
    # 徐某写下这一行：90 度旋转（顺时针）
    t = ((turns.to_i % 4) + 4) % 4 # 徐某写下这一行：归一到 0..3
    return clone if t == 0 # 徐某写下这一行：不转
    if t == 2 # 徐某写下这一行：180 度
      out = String.new(capacity: @data.bytesize) # 徐某写下这一行：输出
      out.force_encoding(Encoding::BINARY) # 徐某写下这一行：二进制
      n = @width * @height # 徐某写下这一行：像素数
      n.times do |i|
        # 徐某写下这一行：倒序复制
        j = (n - 1 - i) * 4 # 徐某写下这一行：源下标
        out << @data.getbyte(j).chr << @data.getbyte(j + 1).chr << @data.getbyte(j + 2).chr << @data.getbyte(j + 3).chr # 徐某写下这一行：四字节
      end # 徐某写下这一行：结束复制
      return XuBitmap.new(@width, @height, out) # 徐某写下这一行：返回
    end # 徐某写下这一行：结束 180
    nw = @height # 徐某写下这一行：新宽等于旧高
    nh = @width # 徐某写下这一行：新高等于旧宽
    out = String.new(capacity: @data.bytesize) # 徐某写下这一行：输出
    out.force_encoding(Encoding::BINARY) # 徐某写下这一行：二进制
    if t == 1 # 徐某写下这一行：顺时针 90
      nw.times do |x|
        # 徐某写下这一行：新列
        nh.times do |y|
          # 徐某写下这一行：新行
          sx = y # 徐某写下这一行：源 x
          sy = @height - 1 - x # 徐某写下这一行：源 y
          i = (sy * @width + sx) * 4 # 徐某写下这一行：源下标
          out << @data.getbyte(i).chr << @data.getbyte(i + 1).chr << @data.getbyte(i + 2).chr << @data.getbyte(i + 3).chr # 徐某写下这一行：复制
        end # 徐某写下这一行：结束行
      end # 徐某写下这一行：结束列
    else
      # 徐某写下这一行：顺时针 270
      nw.times do |x|
        # 徐某写下这一行：新列
        nh.times do |y|
          # 徐某写下这一行：新行
          sx = @width - 1 - y # 徐某写下这一行：源 x
          sy = x # 徐某写下这一行：源 y
          i = (sy * @width + sx) * 4 # 徐某写下这一行：源下标
          out << @data.getbyte(i).chr << @data.getbyte(i + 1).chr << @data.getbyte(i + 2).chr << @data.getbyte(i + 3).chr # 徐某写下这一行：复制
        end # 徐某写下这一行：结束行
      end # 徐某写下这一行：结束列
    end # 徐某写下这一行：结束 270
    XuBitmap.new(nw, nh, out) # 徐某写下这一行：返回旋转结果
  end

  # 徐某写下这一行：结束 90 度旋转

  def flip(horizontal, vertical)
    # 徐某写下这一行：水平/垂直翻转
    return clone unless horizontal || vertical # 徐某写下这一行：都不用翻
    out = String.new(capacity: @data.bytesize) # 徐某写下这一行：输出
    out.force_encoding(Encoding::BINARY) # 徐某写下这一行：二进制
    @height.times do |y|
      # 徐某写下这一行：逐行
      sy = vertical ? (@height - 1 - y) : y # 徐某写下这一行：源行
      @width.times do |x|
        # 徐某写下这一行：逐列
        sx = horizontal ? (@width - 1 - x) : x # 徐某写下这一行：源列
        i = (sy * @width + sx) * 4 # 徐某写下这一行：源下标
        out << @data.getbyte(i).chr << @data.getbyte(i + 1).chr << @data.getbyte(i + 2).chr << @data.getbyte(i + 3).chr # 徐某写下这一行：复制
      end # 徐某写下这一行：结束列
    end # 徐某写下这一行：结束行
    XuBitmap.new(@width, @height, out) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束翻转

  def rotate_free(degrees)
    # 徐某写下这一行：任意角旋转（透明填充后裁边）
    return clone if degrees.abs < 1e-6 # 徐某写下这一行：零度不转
    rad = degrees.to_f * XuMath::DEG2RAD # 徐某写下这一行：转弧度
    cos = Math.cos(rad) # 徐某写下这一行：余弦
    sin = Math.sin(rad) # 徐某写下这一行：正弦
    cw = (@width * cos).abs + (@height * sin).abs # 徐某写下这一行：包围盒宽
    ch = (@width * sin).abs + (@height * cos).abs # 徐某写下这一行：包围盒高
    nw = [1, cw.ceil].max # 徐某写下这一行：新宽
    nh = [1, ch.ceil].max # 徐某写下这一行：新高
    cx = (@width - 1) / 2.0 # 徐某写下这一行：原中心
    cy = (@height - 1) / 2.0 # 徐某写下这一行：原中心
    ncx = (nw - 1) / 2.0 # 徐某写下这一行：新中心
    ncy = (nh - 1) / 2.0 # 徐某写下这一行：新中心
    out = String.new(capacity: nw * nh * 4) # 徐某写下这一行：输出
    out.force_encoding(Encoding::BINARY) # 徐某写下这一行：二进制
    nh.times do |y|
      # 徐某写下这一行：逐行
      dy = y - ncy # 徐某写下这一行：相对中心
      nw.times do |x|
        # 徐某写下这一行：逐列
        dx = x - ncx # 徐某写下这一行：相对中心
        sx = dx * cos + dy * sin + cx # 徐某写下这一行：逆变换 x
        sy = -dx * sin + dy * cos + cy # 徐某写下这一行：逆变换 y
        if sx >= 0 && sy >= 0 && sx <= @width - 1 && sy <= @height - 1 # 徐某写下这一行：有效区
          p = sample_bilinear(sx, sy) # 徐某写下这一行：双线性
          out << p[0].chr << p[1].chr << p[2].chr << 255.chr # 徐某写下这一行：不透明写入
        else
          # 徐某写下这一行：透明区
          out << "\x00\x00\x00\x00".b # 徐某写下这一行：四字节零
        end # 徐某写下这一行：结束判断
      end # 徐某写下这一行：结束列
    end # 徐某写下这一行：结束行
    XuBitmap.new(nw, nh, out).trim_transparent # 徐某写下这一行：裁掉透明边
  end

  # 徐某写下这一行：结束任意角旋转

  def trim_transparent # 徐某写下这一行：裁掉全透明边缘
    min_x = @width # 徐某写下这一行：左边界初值
    min_y = @height # 徐某写下这一行：上边界初值
    max_x = -1 # 徐某写下这一行：右边界初值
    max_y = -1 # 徐某写下这一行：下边界初值
    @height.times do |y|
      # 徐某写下这一行：逐行
      base = y * @width * 4 # 徐某写下这一行：行基址
      @width.times do |x|
        # 徐某写下这一行：逐列
        if @data.getbyte(base + x * 4 + 3) > 8 # 徐某写下这一行：不透明
          min_x = x if x < min_x # 徐某写下这一行：更新左
          max_x = x if x > max_x # 徐某写下这一行：更新右
          min_y = y if y < min_y # 徐某写下这一行：更新上
          max_y = y if y > max_y # 徐某写下这一行：更新下
        end # 徐某写下这一行：结束判断
      end # 徐某写下这一行：结束列
    end # 徐某写下这一行：结束行
    return clone if max_x < 0 # 徐某写下这一行：全透明返回副本
    return clone if min_x == 0 && min_y == 0 && max_x == @width - 1 && max_y == @height - 1 # 徐某写下这一行：无可裁
    crop(min_x, min_y, max_x - min_x + 1, max_y - min_y + 1) # 徐某写下这一行：裁剪
  end

  # 徐某写下这一行：结束裁透明边

  def crop(x, y, w, h)
    # 徐某写下这一行：像素级裁剪
    w = XuMath.clamp_int(w, 1, @width) # 徐某写下这一行：宽钳制
    h = XuMath.clamp_int(h, 1, @height) # 徐某写下这一行：高钳制
    x = XuMath.clamp_int(x, 0, @width - w) # 徐某写下这一行：左钳制
    y = XuMath.clamp_int(y, 0, @height - h) # 徐某写下这一行：上钳制
    out = String.new(capacity: w * h * 4) # 徐某写下这一行：输出
    out.force_encoding(Encoding::BINARY) # 徐某写下这一行：二进制
    h.times do |row|
      # 徐某写下这一行：逐行
      start = ((y + row) * @width + x) * 4 # 徐某写下这一行：源起点
      out << @data.byteslice(start, w * 4) # 徐某写下这一行：整行切片
    end # 徐某写下这一行：结束行
    XuBitmap.new(w, h, out) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束裁剪

  def draw_bitmap!(src, ox, oy, opacity = 1.0)
    # 徐某写下这一行：把另一张图 alpha 合成到本图
    a = XuMath.clamp(opacity.to_f, 0.0, 1.0) # 徐某写下这一行：全局不透明度
    sw = src.width # 徐某写下这一行：源宽
    sh = src.height # 徐某写下这一行：源高
    x0 = [0, ox].max # 徐某写下这一行：目标起点
    y0 = [0, oy].max # 徐某写下这一行：目标起点
    x1 = [@width, ox + sw].min # 徐某写下这一行：目标终点
    y1 = [@height, oy + sh].min # 徐某写下这一行：目标终点
    return if x1 <= x0 || y1 <= y0 # 徐某写下这一行：完全越界
    (y0...y1).each do |y|
      # 徐某写下这一行：逐行
      (x0...x1).each do |x|
        # 徐某写下这一行：逐列
        sp = src.rgba_at(x - ox, y - oy) # 徐某写下这一行：源像素
        sa = (sp[3] / 255.0) * a # 徐某写下这一行：源 alpha × 全局
        next if sa <= 0.0 # 徐某写下这一行：全透明跳过
        i = (y * @width + x) * 4 # 徐某写下这一行：目标下标
        da = @data.getbyte(i + 3) / 255.0 # 徐某写下这一行：目标 alpha
        oa = sa + da * (1 - sa) # 徐某写下这一行：over 合成 alpha
        oa = 1e-6 if oa <= 1e-6 # 徐某写下这一行：防零除
        3.times do |c|
          # 徐某写下这一行：三通道
          dv = @data.getbyte(i + c) # 徐某写下这一行：目标值
          @data.setbyte(i + c, XuMath.clamp_int(((sp[c] * sa + dv * da * (1 - sa)) / oa).round, 0, 255)) # 徐某写下这一行：over 合成
        end # 徐某写下这一行：结束通道
        @data.setbyte(i + 3, XuMath.clamp_int((oa * 255).round, 0, 255)) # 徐某写下这一行：写 alpha
      end # 徐某写下这一行：结束列
    end # 徐某写下这一行：结束行
    self # 徐某写下这一行：返回自身
  end

  # 徐某写下这一行：结束合成

  def save(path, fmt = nil, quality = 95)
    # 徐某写下这一行：保存到文件
    XuGdi.save_bitmap(self, path, fmt, quality) # 徐某写下这一行：交给 GDI+（ICO 自己封装）
  end

  # 徐某写下这一行：结束保存

  def to_png # 徐某写下这一行：纯 Ruby PNG 编码，供网页预览
    raw = String.new(capacity: (@width * 4 + 1) * @height) # 徐某写下这一行：扫描行缓冲
    raw.force_encoding(Encoding::BINARY) # 徐某写下这一行：二进制
    @height.times do |y|
      # 徐某写下这一行：逐行
      raw << "\x00".b # 徐某写下这一行：过滤器 0
      raw << @data.byteslice(y * @width * 4, @width * 4) # 徐某写下这一行：整行 RGBA
    end # 徐某写下这一行：结束行
    z = Zlib::Deflate.deflate(raw, 6) # 徐某写下这一行：压缩
    png = "\x89PNG\r\n\x1a\n".b # 徐某写下这一行：PNG 签名
    ihdr = [@width, @height, 8, 6, 0, 0, 0].pack('N2C5') # 徐某写下这一行：IHDR（8 位 RGBA）
    png << chunk('IHDR', ihdr) # 徐某写下这一行：头块
    png << chunk('IDAT', z) # 徐某写下这一行：数据块
    png << chunk('IEND', ''.b) # 徐某写下这一行：结束块
    png # 徐某写下这一行：返回 PNG 字节
  end

  # 徐某写下这一行：结束 PNG 编码

  def chunk(type, body)
    # 徐某写下这一行：PNG 块：长度+类型+数据+CRC
    [body.bytesize].pack('N') + type.b + body.b + [Zlib.crc32(type.b + body.b)].pack('N') # 徐某写下这一行：标准结构
  end

  # 徐某写下这一行：结束块构造

  def average_color # 徐某写下这一行：平均颜色（采样），返回 ARGB
    step_x = [1, @width / 200].max # 徐某写下这一行：横向步长
    step_y = [1, @height / 200].max # 徐某写下这一行：纵向步长
    sr = sg = sb = count = 0 # 徐某写下这一行：累加器
    y = 0 # 徐某写下这一行：行指针
    while y < @height # 徐某写下这一行：逐采样行
      base = y * @width * 4 # 徐某写下这一行：行基址
      x = 0 # 徐某写下这一行：列指针
      while x < @width # 徐某写下这一行：逐采样列
        i = base + x * 4 # 徐某写下这一行：下标
        sr += @data.getbyte(i) # 徐某写下这一行：累加红
        sg += @data.getbyte(i + 1) # 徐某写下这一行：累加绿
        sb += @data.getbyte(i + 2) # 徐某写下这一行：累加蓝
        count += 1 # 徐某写下这一行：计数
        x += step_x # 徐某写下这一行：步进
      end # 徐某写下这一行：结束列
      y += step_y # 徐某写下这一行：步进
    end # 徐某写下这一行：结束行
    return 0 if count.zero? # 徐某写下这一行：空图
    XuMath.argb(255, (sr / count).round, (sg / count).round, (sb / count).round) # 徐某写下这一行：合成
  end

  # 徐某写下这一行：结束平均色
end

# 徐某写下这一行：结束位图类
