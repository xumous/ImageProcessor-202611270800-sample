# -*- coding: utf-8 -*-
# =============================================================================
# xu_film.rb —— 15 款胶片 + 7 款相纸资料与渲染（Ruby 版）
# 作者：徐某
# 说明：资料值与 shared/data/films.json 完全一致，徐某逐条核对过三遍。
#       渲染流程：sRGB→线性 → 曝光增益/预闪/黄洋红滤镜 → 色彩矩阵
#       → 1025 点特性曲线（对比/趾部/肩部/抬升/相纸映射/伽马/相纸对比）
#       → 黑白或彩色饱和 → 暗部/高光染色 + 暖调 → EDR → 编码回 sRGB → 按强度混合。
# =============================================================================

require_relative 'xu_math' # 徐某写下这一行：数学
require_relative 'xu_bitmap' # 徐某写下这一行：位图
require_relative 'xu_ops' # 徐某写下这一行：自动测光复用

module XuFilm # 徐某写下这一行：胶片模块
  FILMS = [# 徐某写下这一行：15 款胶片 + none
    { id: 'none', zh: '无（数字直出）', en: 'None (Digital)', group: 'none', contrast: 0.35, saturation: 1.00, warmth: 0.00, lift: 0.000, shoulder: 0.10, toe: 0.00, grain: 0.0, halation: 0.0, mono: false, st: [0.0, 0.0, 0.0], ht: [0.0, 0.0, 0.0], matrix: [1, 0, 0, 0, 1, 0, 0, 0, 1] }, # 徐某写下这一行：数字直出
    { id: 'kodak_portra_400', zh: '柯达 Portra 400', en: 'Kodak Portra 400', group: 'negative', contrast: 0.42, saturation: 0.98, warmth: 0.22, lift: 0.020, shoulder: 0.45, toe: 0.18, grain: 18.0, halation: 28.0, mono: false, st: [0.012, 0.006, 0.020], ht: [0.020, 0.014, -0.004], matrix: [1.04, 0.02, -0.01, -0.01, 1.01, 0.02, 0.0, 0.01, 0.97] }, # 徐某写下这一行：人像负片
    { id: 'kodak_ektar_100', zh: '柯达 Ektar 100', en: 'Kodak Ektar 100', group: 'negative', contrast: 0.58, saturation: 1.16, warmth: -0.04, lift: 0.004, shoulder: 0.30, toe: 0.30, grain: 10.0, halation: 16.0, mono: false, st: [-0.004, 0.0, 0.010], ht: [0.006, 0.010, -0.004], matrix: [1.08, -0.02, 0.0, -0.02, 1.04, 0.0, 0.0, -0.02, 1.05] }, # 徐某写下这一行：细腻负片
    { id: 'kodak_gold_200', zh: '柯达 Gold 200', en: 'Kodak Gold 200', group: 'negative', contrast: 0.50, saturation: 1.06, warmth: 0.30, lift: 0.026, shoulder: 0.42, toe: 0.22, grain: 26.0, halation: 22.0, mono: false, st: [0.018, 0.010, -0.006], ht: [0.030, 0.018, -0.012], matrix: [1, 0, 0, 0, 1, 0, 0, 0, 1] }, # 徐某写下这一行：暖调负片
    { id: 'kodak_ultramax_400', zh: '柯达 UltraMax 400', en: 'Kodak UltraMax 400', group: 'negative', contrast: 0.47, saturation: 1.04, warmth: 0.18, lift: 0.030, shoulder: 0.40, toe: 0.24, grain: 30.0, halation: 26.0, mono: false, st: [0.012, 0.008, 0.0], ht: [0.022, 0.014, -0.008], matrix: [1, 0, 0, 0, 1, 0, 0, 0, 1] }, # 徐某写下这一行：万能负片
    { id: 'fujifilm_superia_400', zh: '富士 Superia 400', en: 'Fujifilm Superia 400', group: 'negative', contrast: 0.50, saturation: 1.08, warmth: -0.10, lift: 0.018, shoulder: 0.38, toe: 0.26, grain: 28.0, halation: 20.0, mono: false, st: [-0.010, 0.012, 0.016], ht: [0.004, 0.010, -0.010], matrix: [0.99, 0.0, 0.0, 0.015, 1.03, -0.01, 0.0, 0.02, 1.0] }, # 徐某写下这一行：青调负片
    { id: 'fujifilm_velvia_50', zh: '富士 Velvia 50', en: 'Fujifilm Velvia 50', group: 'positive', contrast: 0.72, saturation: 1.30, warmth: -0.06, lift: 0.000, shoulder: 0.22, toe: 0.42, grain: 8.0, halation: 10.0, mono: false, st: [-0.006, 0.0, 0.012], ht: [0.010, 0.006, -0.006], matrix: [1.10, -0.03, 0.0, -0.02, 1.10, -0.02, -0.02, -0.03, 1.10] }, # 徐某写下这一行：风光反转片
    { id: 'fujifilm_provia_100f', zh: '富士 Provia 100F', en: 'Fujifilm Provia 100F', group: 'positive', contrast: 0.56, saturation: 1.10, warmth: -0.02, lift: 0.006, shoulder: 0.32, toe: 0.28, grain: 12.0, halation: 12.0, mono: false, st: [0.0, 0.0, 0.0], ht: [0.0, 0.0, 0.0], matrix: [1, 0, 0, 0, 1, 0, 0, 0, 1] }, # 徐某写下这一行：标准反转片
    { id: 'kodak_portra_800', zh: '柯达 Portra 800', en: 'Kodak Portra 800', group: 'negative', contrast: 0.44, saturation: 0.98, warmth: 0.26, lift: 0.035, shoulder: 0.52, toe: 0.18, grain: 34.0, halation: 34.0, mono: false, st: [0.014, 0.008, 0.020], ht: [0.024, 0.016, -0.008], matrix: [1, 0, 0, 0, 1, 0, 0, 0, 1] }, # 徐某写下这一行：高感人像
    { id: 'cinestill_800t', zh: 'Cinestill 800T', en: 'Cinestill 800T', group: 'negative', contrast: 0.48, saturation: 1.02, warmth: -0.24, lift: 0.030, shoulder: 0.46, toe: 0.20, grain: 32.0, halation: 82.0, mono: false, st: [-0.012, 0.0, 0.030], ht: [0.030, 0.010, -0.010], matrix: [1.02, 0.0, 0.02, 0.0, 1.0, 0.04, 0.02, 0.0, 1.08] }, # 徐某写下这一行：钨丝灯负片
    { id: 'kodak_trix_400', zh: '柯达 Tri-X 400', en: 'Kodak Tri-X 400', group: 'bw', contrast: 0.68, saturation: 0.00, warmth: 0.00, lift: 0.020, shoulder: 0.35, toe: 0.40, grain: 38.0, halation: 0.0, mono: true, st: [0.0, 0.0, 0.0], ht: [0.0, 0.0, 0.0], matrix: [1, 0, 0, 0, 1, 0, 0, 0, 1] }, # 徐某写下这一行：经典黑白
    { id: 'ilford_hp5_400', zh: '伊尔福 HP5 Plus 400', en: 'Ilford HP5 Plus 400', group: 'bw', contrast: 0.60, saturation: 0.00, warmth: 0.00, lift: 0.030, shoulder: 0.42, toe: 0.34, grain: 44.0, halation: 0.0, mono: true, st: [0.0, 0.0, 0.0], ht: [0.0, 0.0, 0.0], matrix: [1, 0, 0, 0, 1, 0, 0, 0, 1] }, # 徐某写下这一行：粗颗粒黑白
    { id: 'fujifilm_acros_100', zh: '富士 Acros 100 II', en: 'Fujifilm Acros 100 II', group: 'bw', contrast: 0.55, saturation: 0.00, warmth: 0.00, lift: 0.010, shoulder: 0.30, toe: 0.36, grain: 12.0, halation: 0.0, mono: true, st: [0.0, 0.0, 0.0], ht: [0.0, 0.0, 0.0], matrix: [1, 0, 0, 0, 1, 0, 0, 0, 1] }, # 徐某写下这一行：细腻黑白
    { id: 'kodak_kodachrome_64', zh: '柯达 Kodachrome 64', en: 'Kodak Kodachrome 64', group: 'positive', contrast: 0.66, saturation: 1.14, warmth: 0.12, lift: 0.008, shoulder: 0.30, toe: 0.38, grain: 14.0, halation: 14.0, mono: false, st: [0.010, 0.0, -0.008], ht: [0.020, 0.012, -0.014], matrix: [1, 0, 0, 0, 1, 0, 0, 0, 1] }, # 徐某写下这一行：老反转片
    { id: 'agfa_vista_200', zh: '爱克发 Vista 200', en: 'Agfa Vista 200', group: 'negative', contrast: 0.52, saturation: 1.10, warmth: 0.16, lift: 0.024, shoulder: 0.40, toe: 0.28, grain: 30.0, halation: 24.0, mono: false, st: [0.016, 0.004, -0.004], ht: [0.024, 0.010, -0.012], matrix: [1, 0, 0, 0, 1, 0, 0, 0, 1] }, # 徐某写下这一行：柔和负片
    { id: 'lomography_color_800', zh: '乐魔 Color 800', en: 'Lomography Color 800', group: 'negative', contrast: 0.58, saturation: 1.22, warmth: 0.10, lift: 0.040, shoulder: 0.48, toe: 0.30, grain: 40.0, halation: 30.0, mono: false, st: [0.020, -0.004, 0.018], ht: [0.020, 0.016, -0.006], matrix: [1.10, 0.0, -0.02, 0.0, 1.06, -0.04, -0.02, 0.0, 1.12] } # 徐某写下这一行：玩乐负片
  ].freeze # 徐某写下这一行：冻结，防误改

  PRINTS = [# 徐某写下这一行：7 款相纸 + none
    { id: 'none', zh: '无（直接扫描）', en: 'None (Direct Scan)', group: 'none', contrast: 0.40, paperWhite: 1.0, blackDensity: 0.0, warmth: 0.0, saturation: 1.0, gamma: 1.0, mono: false }, # 徐某写下这一行：无相纸
    { id: 'kodak_portra_endura', zh: '柯达 Portra Endura', en: 'Kodak Portra Endura', group: 'still', contrast: 0.45, paperWhite: 0.975, blackDensity: 0.035, warmth: 0.10, saturation: 1.02, gamma: 1.0, mono: false }, # 徐某写下这一行：人像相纸
    { id: 'kodak_supra_endura', zh: '柯达 Supra Endura', en: 'Kodak Supra Endura', group: 'still', contrast: 0.50, paperWhite: 0.965, blackDensity: 0.045, warmth: 0.04, saturation: 1.06, gamma: 1.02, mono: false }, # 徐某写下这一行：高饱和相纸
    { id: 'fujifilm_crystal_archive', zh: '富士 Crystal Archive', en: 'Fujifilm Crystal Archive', group: 'still', contrast: 0.48, paperWhite: 0.985, blackDensity: 0.030, warmth: -0.06, saturation: 1.04, gamma: 1.0, mono: false }, # 徐某写下这一行：冷调相纸
    { id: 'kodak_ektacolor_edge', zh: '柯达 Ektacolor Edge', en: 'Kodak Ektacolor Edge', group: 'cine', contrast: 0.55, paperWhite: 0.955, blackDensity: 0.055, warmth: 0.02, saturation: 1.08, gamma: 1.05, mono: false }, # 徐某写下这一行：电影相纸
    { id: 'cinestill_c41', zh: 'Cinestill C-41', en: 'Cinestill C-41', group: 'cine', contrast: 0.52, paperWhite: 0.950, blackDensity: 0.060, warmth: -0.02, saturation: 1.05, gamma: 1.03, mono: false }, # 徐某写下这一行：C41 相纸
    { id: 'ilford_multigrade_rc', zh: '伊尔福 Multigrade RC', en: 'Ilford Multigrade RC', group: 'bw', contrast: 0.62, paperWhite: 0.970, blackDensity: 0.040, warmth: 0.0, saturation: 0.0, gamma: 1.0, mono: true }, # 徐某写下这一行：黑白 RC
    { id: 'kodak_polycontrast', zh: '柯达 Polycontrast', en: 'Kodak Polycontrast', group: 'bw', contrast: 0.58, paperWhite: 0.965, blackDensity: 0.045, warmth: 0.0, saturation: 0.0, gamma: 1.0, mono: true } # 徐某写下这一行：黑白可变反差
  ].freeze # 徐某写下这一行：冻结

  module_function # 徐某写下这一行：模块方法

  def films # 徐某写下这一行：胶片列表
    FILMS # 徐某写下这一行：只读常量
  end

  # 徐某写下这一行：结束

  def prints # 徐某写下这一行：相纸列表
    PRINTS # 徐某写下这一行：只读常量
  end

  # 徐某写下这一行：结束

  def find_film(id)
    # 徐某写下这一行：按 id 找胶片
    FILMS.find { |f| f[:id] == id } # 徐某写下这一行：线性查找足够
  end

  # 徐某写下这一行：结束

  def find_print(id)
    # 徐某写下这一行：按 id 找相纸
    PRINTS.find { |p| p[:id] == id } # 徐某写下这一行：线性查找
  end

  # 徐某写下这一行：结束

  def auto_exposure_ev(source, film)
    # 徐某写下这一行：自动测光
    ev = XuOps.estimate_auto_exposure_ev(source) # 徐某写下这一行：数字测光
    return ev * 0.8 if film.nil? # 徐某写下这一行：没胶片保守
    return ev * 0.7 if film[:group] == 'positive' # 徐某写下这一行：反转片更保守
    return ev * 0.9 if film[:group] == 'bw' # 徐某写下这一行：黑白适中
    ev # 徐某写下这一行：负片正常
  end

  # 徐某写下这一行：结束测光

  def apply(source, p, fast = false)
    # 徐某写下这一行：胶片渲染主函数
    film = find_film(p.filmStock) # 徐某写下这一行：胶片
    paper = find_print(p.printStock) # 徐某写下这一行：相纸
    return source.clone if (film.nil? && paper.nil?) || p.filmStrength <= 0 # 徐某写下这一行：无胶片
    if film && film[:id] == 'none' && paper && paper[:id] == 'none' && p.filmExposure.abs < 1e-6 && p.printExposure.abs < 1e-6 # 徐某写下这一行：全中性
      return source.clone # 徐某写下这一行：省一次遍历
    end # 徐某写下这一行：结束中性判断
    return apply_lut(source, p, film, paper, 33) if fast # 徐某写下这一行：预览用 33³ LUT 加速（最近格点）
    auto_ev = p.autoExposure ? auto_exposure_ev(source, film) : 0.0 # 徐某写下这一行：自动测光
    gain = 2.0 ** (p.filmExposure + p.printExposure + auto_ev) # 徐某写下这一行：总曝光
    strength = XuMath.clamp(p.filmStrength, 0.0, 1.0) # 徐某写下这一行：混合强度
    preflash = XuMath.clamp(p.preflash / 100.0, 0.0, 1.0) * 0.10 # 徐某写下这一行：预闪底灰
    y_shift = XuMath.clamp(p.printY / 100.0, -1.0, 1.0) # 徐某写下这一行：黄滤镜
    m_shift = XuMath.clamp(p.printM / 100.0, -1.0, 1.0) # 徐某写下这一行：洋红滤镜
    fg_b = XuMath.clamp(1.0 - y_shift * 0.18, 0.45, 1.8) # 徐某写下这一行：蓝增益
    fg_g = XuMath.clamp(1.0 - m_shift * 0.18, 0.45, 1.8) # 徐某写下这一行：绿增益
    decode = Array.new(256) { |i| XuMath.srgb_to_linear(i / 255.0) } # 徐某写下这一行：解码表
    lut_n = 1024 # 徐某写下这一行：曲线采样数
    contrast = film ? film[:contrast] : 0.4 # 徐某写下这一行：胶片对比
    toe = film ? film[:toe] : 0.15 # 徐某写下这一行：趾部
    shoulder = film ? film[:shoulder] : 0.3 # 徐某写下这一行：肩部
    lift = film ? film[:lift] : 0.0 # 徐某写下这一行：抬升
    p_contrast = paper ? paper[:contrast] : 0.4 # 徐某写下这一行：相纸对比
    p_white = paper ? paper[:paperWhite] : 1.0 # 徐某写下这一行：纸白
    black_d = paper ? paper[:blackDensity] : 0.0 # 徐某写下这一行：黑密度
    p_gamma = paper ? paper[:gamma] : 1.0 # 徐某写下这一行：相纸伽马
    tone = Array.new(lut_n + 1, 0.0) # 徐某写下这一行：特性曲线
    (0..lut_n).each do |i|
      # 徐某写下这一行：逐点
      x = i.to_f / lut_n # 徐某写下这一行：输入
      s_curve = x * x * (3.0 - 2.0 * x) # 徐某写下这一行：S 曲线
      y = x * (1 - contrast * 0.75) + s_curve * (contrast * 0.75) # 徐某写下这一行：按对比混合
      y = y * (1.0 - toe * 0.25 * (1.0 - y) * (1.0 - y)) # 徐某写下这一行：压深阴影
      y = 1.0 - (1.0 - y) * (1.0 - shoulder * 0.25 * y * y) # 徐某写下这一行：压高光
      y = y * (1.0 - lift) + lift * (1.0 - Math.exp(-x * 6.0)) # 徐某写下这一行：抬暗部
      pv = black_d + y * (p_white - black_d) # 徐某写下这一行：相纸映射
      pv = XuMath.clamp(pv, 0.0, 1.0) # 徐某写下这一行：钳制
      pv = pv ** (1.0 / [0.2, p_gamma].max) # 徐某写下这一行：相纸伽马
      pv = pv * (1 - p_contrast * 0.5) + (pv * pv * (3.0 - 2.0 * pv)) * (p_contrast * 0.5) # 徐某写下这一行：相纸对比
      tone[i] = XuMath.clamp(pv, 0.0, 1.0) # 徐某写下这一行：写曲线
    end # 徐某写下这一行：结束曲线
    enc_n = 4096 # 徐某写下这一行：编码采样数
    encode = Array.new(enc_n + 1) # 徐某写下这一行：编码表
    (0..enc_n).each do |i|
      # 徐某写下这一行：逐点
      encode[i] = XuMath.clamp_int((XuMath.linear_to_srgb(i.to_f / enc_n) * 255.0).round, 0, 255) # 徐某写下这一行：编码
    end # 徐某写下这一行：结束编码表
    matrix = film ? film[:matrix] : [1, 0, 0, 0, 1, 0, 0, 0, 1] # 徐某写下这一行：矩阵
    saturation = film ? film[:saturation] : 1.0 # 徐某写下这一行：胶片饱和
    warmth = (film ? film[:warmth] : 0.0) + (paper ? paper[:warmth] : 0.0) # 徐某写下这一行：暖调
    total_sat = saturation * (paper ? paper[:saturation] : 1.0) # 徐某写下这一行：总饱和
    mono = (film && film[:mono]) || (paper && paper[:mono]) # 徐某写下这一行：黑白
    st = film ? film[:st] : [0.0, 0.0, 0.0] # 徐某写下这一行：阴影染色
    ht = film ? film[:ht] : [0.0, 0.0, 0.0] # 徐某写下这一行：高光染色
    w = source.width # 徐某写下这一行：宽
    h = source.height # 徐某写下这一行：高
    s = source.data # 徐某写下这一行：源
    out = String.new(capacity: s.bytesize) # 徐某写下这一行：输出
    out.force_encoding(Encoding::BINARY) # 徐某写下这一行：二进制
    y = 0 # 徐某写下这一行：行
    while y < h # 徐某写下这一行：逐行
      x = 0 # 徐某写下这一行：列
      while x < w # 徐某写下这一行：逐列
        base = (y * w + x) * 4 # 徐某写下这一行：基址
        orr = s.getbyte(base) # 徐某写下这一行：原红
        og = s.getbyte(base + 1) # 徐某写下这一行：原绿
        ob = s.getbyte(base + 2) # 徐某写下这一行：原蓝
        oa = s.getbyte(base + 3) # 徐某写下这一行：alpha
        r = decode[orr] * gain + preflash # 徐某写下这一行：线性化+曝光+预闪
        g = decode[og] * gain + preflash # 徐某写下这一行：绿
        b = decode[ob] * gain + preflash # 徐某写下这一行：蓝
        b *= fg_b # 徐某写下这一行：黄滤镜
        g *= fg_g # 徐某写下这一行：洋红滤镜
        mr = matrix[0] * r + matrix[1] * g + matrix[2] * b # 徐某写下这一行：矩阵红
        mg = matrix[3] * r + matrix[4] * g + matrix[5] * b # 徐某写下这一行：矩阵绿
        mb = matrix[6] * r + matrix[7] * g + matrix[8] * b # 徐某写下这一行：矩阵蓝
        r = tone_value(tone, mr, lut_n) # 徐某写下这一行：曲线红
        g = tone_value(tone, mg, lut_n) # 徐某写下这一行：曲线绿
        b = tone_value(tone, mb, lut_n) # 徐某写下这一行：曲线蓝
        if mono # 徐某写下这一行：黑白
          lm = 0.28 * r + 0.62 * g + 0.10 * b # 徐某写下这一行：黑白权重
          r = g = b = lm # 徐某写下这一行：三通道相等
        else
          # 徐某写下这一行：彩色饱和
          lm = 0.2126 * r + 0.7152 * g + 0.0722 * b # 徐某写下这一行：亮度
          r = lm + (r - lm) * total_sat # 徐某写下这一行：红
          g = lm + (g - lm) * total_sat # 徐某写下这一行：绿
          b = lm + (b - lm) * total_sat # 徐某写下这一行：蓝
        end # 徐某写下这一行：结束黑白
        lm2 = 0.2126 * r + 0.7152 * g + 0.0722 * b # 徐某写下这一行：染色亮度
        sw = (1 - lm2) * (1 - lm2) # 徐某写下这一行：阴影权重
        hw = lm2 * lm2 # 徐某写下这一行：高光权重
        r = XuMath.clamp(r + st[0] * sw + ht[0] * hw + warmth * 0.02 * (0.4 + hw), 0.0, 1.0) # 徐某写下这一行：红染色
        g = XuMath.clamp(g + st[1] * sw + ht[1] * hw, 0.0, 1.0) # 徐某写下这一行：绿染色
        b = XuMath.clamp(b + st[2] * sw + ht[2] * hw - warmth * 0.02 * (0.4 + hw), 0.0, 1.0) # 徐某写下这一行：蓝染色
        if p.edrEnabled # 徐某写下这一行：EDR
          kk = 0.12 # 徐某写下这一行：Reinhard 系数
          r = r * (1 + kk) / (1 + kk * r) # 徐某写下这一行：红
          g = g * (1 + kk) / (1 + kk * g) # 徐某写下这一行：绿
          b = b * (1 + kk) / (1 + kk * b) # 徐某写下这一行：蓝
        end # 徐某写下这一行：结束 EDR
        er = encode[(r * enc_n + 0.5).to_i.clamp(0, enc_n)] # 徐某写下这一行：编码红
        eg = encode[(g * enc_n + 0.5).to_i.clamp(0, enc_n)] # 徐某写下这一行：编码绿
        eb = encode[(b * enc_n + 0.5).to_i.clamp(0, enc_n)] # 徐某写下这一行：编码蓝
        out << (orr * (1 - strength) + er * strength).round.clamp(0, 255).chr # 徐某写下这一行：混合红
        out << (og * (1 - strength) + eg * strength).round.clamp(0, 255).chr # 徐某写下这一行：混合绿
        out << (ob * (1 - strength) + eb * strength).round.clamp(0, 255).chr # 徐某写下这一行：混合蓝
        out << oa.chr # 徐某写下这一行：alpha 原样
        x += 1 # 徐某写下这一行：下一个
      end # 徐某写下这一行：结束列
      y += 1 # 徐某写下这一行：下一行
    end # 徐某写下这一行：结束行
    XuBitmap.new(w, h, out) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束胶片

  def build_context(p, film, paper, source)
    # 徐某写下这一行：准备胶片渲染上下文
    auto_ev = p.autoExposure ? auto_exposure_ev(source, film) : 0.0 # 徐某写下这一行：自动测光
    gain = 2.0 ** (p.filmExposure + p.printExposure + auto_ev) # 徐某写下这一行：总曝光
    preflash = XuMath.clamp(p.preflash / 100.0, 0.0, 1.0) * 0.10 # 徐某写下这一行：预闪底灰
    y_shift = XuMath.clamp(p.printY / 100.0, -1.0, 1.0) # 徐某写下这一行：黄滤镜
    m_shift = XuMath.clamp(p.printM / 100.0, -1.0, 1.0) # 徐某写下这一行：洋红滤镜
    fg_b = XuMath.clamp(1.0 - y_shift * 0.18, 0.45, 1.8) # 徐某写下这一行：蓝增益
    fg_g = XuMath.clamp(1.0 - m_shift * 0.18, 0.45, 1.8) # 徐某写下这一行：绿增益
    decode = Array.new(256) { |i| XuMath.srgb_to_linear(i / 255.0) } # 徐某写下这一行：解码表
    lut_n = 1024 # 徐某写下这一行：曲线采样数
    contrast = film ? film[:contrast] : 0.4 # 徐某写下这一行：对比
    toe = film ? film[:toe] : 0.15 # 徐某写下这一行：趾部
    shoulder = film ? film[:shoulder] : 0.3 # 徐某写下这一行：肩部
    lift = film ? film[:lift] : 0.0 # 徐某写下这一行：抬升
    p_contrast = paper ? paper[:contrast] : 0.4 # 徐某写下这一行：相纸对比
    p_white = paper ? paper[:paperWhite] : 1.0 # 徐某写下这一行：纸白
    black_d = paper ? paper[:blackDensity] : 0.0 # 徐某写下这一行：黑密度
    p_gamma = paper ? paper[:gamma] : 1.0 # 徐某写下这一行：相纸伽马
    tone = Array.new(lut_n + 1, 0.0) # 徐某写下这一行：曲线
    (0..lut_n).each do |i|
      # 徐某写下这一行：逐点
      x = i.to_f / lut_n # 徐某写下这一行：输入
      s_curve = x * x * (3.0 - 2.0 * x) # 徐某写下这一行：S 曲线
      y = x * (1 - contrast * 0.75) + s_curve * (contrast * 0.75) # 徐某写下这一行：混合
      y = y * (1.0 - toe * 0.25 * (1.0 - y) * (1.0 - y)) # 徐某写下这一行：压阴影
      y = 1.0 - (1.0 - y) * (1.0 - shoulder * 0.25 * y * y) # 徐某写下这一行：压高光
      y = y * (1.0 - lift) + lift * (1.0 - Math.exp(-x * 6.0)) # 徐某写下这一行：抬暗部
      pv = black_d + y * (p_white - black_d) # 徐某写下这一行：相纸映射
      pv = XuMath.clamp(pv, 0.0, 1.0) # 徐某写下这一行：钳制
      pv = pv ** (1.0 / [0.2, p_gamma].max) # 徐某写下这一行：伽马
      pv = pv * (1 - p_contrast * 0.5) + (pv * pv * (3.0 - 2.0 * pv)) * (p_contrast * 0.5) # 徐某写下这一行：相纸对比
      tone[i] = XuMath.clamp(pv, 0.0, 1.0) # 徐某写下这一行：写
    end # 徐某写下这一行：结束曲线
    enc_n = 4096 # 徐某写下这一行：编码采样数
    encode = Array.new(enc_n + 1) # 徐某写下这一行：编码表
    (0..enc_n).each do |i|
      # 徐某写下这一行：逐点
      encode[i] = XuMath.clamp_int((XuMath.linear_to_srgb(i.to_f / enc_n) * 255.0).round, 0, 255) # 徐某写下这一行：编码
    end # 徐某写下这一行：结束编码表
    { gain: gain, preflash: preflash, fg_b: fg_b, fg_g: fg_g, decode: decode, tone: tone, lut_n: lut_n, # 徐某写下这一行：上下文
      encode: encode, enc_n: enc_n, matrix: film ? film[:matrix] : [1, 0, 0, 0, 1, 0, 0, 0, 1], # 徐某写下这一行：矩阵
      saturation: film ? film[:saturation] : 1.0, # 徐某写下这一行：饱和
      warmth: (film ? film[:warmth] : 0.0) + (paper ? paper[:warmth] : 0.0), # 徐某写下这一行：暖调
      total_sat: (film ? film[:saturation] : 1.0) * (paper ? paper[:saturation] : 1.0), # 徐某写下这一行：总饱和
      mono: (film && film[:mono]) || (paper && paper[:mono]), # 徐某写下这一行：黑白
      st: film ? film[:st] : [0.0, 0.0, 0.0], ht: film ? film[:ht] : [0.0, 0.0, 0.0], # 徐某写下这一行：染色
      edr: p.edrEnabled } # 徐某写下这一行：EDR
  end

  # 徐某写下这一行：结束上下文

  def transform_pixel(ri, gi, bi, c)
    # 徐某写下这一行：用 0..1 输入做完整胶片变换
    r = c[:decode][(ri * 255.0).round.clamp(0, 255)] * c[:gain] + c[:preflash] # 徐某写下这一行：线性化+曝光+预闪
    g = c[:decode][(gi * 255.0).round.clamp(0, 255)] * c[:gain] + c[:preflash] # 徐某写下这一行：绿
    b = c[:decode][(bi * 255.0).round.clamp(0, 255)] * c[:gain] + c[:preflash] # 徐某写下这一行：蓝
    b *= c[:fg_b] # 徐某写下这一行：黄滤镜
    g *= c[:fg_g] # 徐某写下这一行：洋红滤镜
    m = c[:matrix] # 徐某写下这一行：矩阵
    mr = m[0] * r + m[1] * g + m[2] * b # 徐某写下这一行：红
    mg = m[3] * r + m[4] * g + m[5] * b # 徐某写下这一行：绿
    mb = m[6] * r + m[7] * g + m[8] * b # 徐某写下这一行：蓝
    r = tone_value(c[:tone], mr, c[:lut_n]) # 徐某写下这一行：曲线
    g = tone_value(c[:tone], mg, c[:lut_n]) # 徐某写下这一行：曲线
    b = tone_value(c[:tone], mb, c[:lut_n]) # 徐某写下这一行：曲线
    if c[:mono] # 徐某写下这一行：黑白
      lm = 0.28 * r + 0.62 * g + 0.10 * b # 徐某写下这一行：黑白权重
      r = g = b = lm # 徐某写下这一行：三通道相等
    else
      # 徐某写下这一行：彩色
      lm = 0.2126 * r + 0.7152 * g + 0.0722 * b # 徐某写下这一行：亮度
      r = lm + (r - lm) * c[:total_sat] # 徐某写下这一行：饱和
      g = lm + (g - lm) * c[:total_sat] # 徐某写下这一行：饱和
      b = lm + (b - lm) * c[:total_sat] # 徐某写下这一行：饱和
    end # 徐某写下这一行：结束黑白
    lm2 = 0.2126 * r + 0.7152 * g + 0.0722 * b # 徐某写下这一行：染色亮度
    sw = (1 - lm2) * (1 - lm2) # 徐某写下这一行：阴影权重
    hw = lm2 * lm2 # 徐某写下这一行：高光权重
    st = c[:st] # 徐某写下这一行：阴影染色
    ht = c[:ht] # 徐某写下这一行：高光染色
    wm = c[:warmth] # 徐某写下这一行：暖调
    r = XuMath.clamp(r + st[0] * sw + ht[0] * hw + wm * 0.02 * (0.4 + hw), 0.0, 1.0) # 徐某写下这一行：红
    g = XuMath.clamp(g + st[1] * sw + ht[1] * hw, 0.0, 1.0) # 徐某写下这一行：绿
    b = XuMath.clamp(b + st[2] * sw + ht[2] * hw - wm * 0.02 * (0.4 + hw), 0.0, 1.0) # 徐某写下这一行：蓝
    if c[:edr] # 徐某写下这一行：EDR
      kk = 0.12 # 徐某写下这一行：系数
      r = r * (1 + kk) / (1 + kk * r) # 徐某写下这一行：红
      g = g * (1 + kk) / (1 + kk * g) # 徐某写下这一行：绿
      b = b * (1 + kk) / (1 + kk * b) # 徐某写下这一行：蓝
    end # 徐某写下这一行：结束 EDR
    [r, g, b] # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束单像素

  def apply_lut(source, p, film, paper, n = 17)
    # 徐某写下这一行：17³ LUT 快速胶片
    c = build_context(p, film, paper, source) # 徐某写下这一行：上下文
    strength = XuMath.clamp(p.filmStrength, 0.0, 1.0) # 徐某写下这一行：强度
    size = n * n * n # 徐某写下这一行：格点数
    lr = Array.new(size, 0.0) # 徐某写下这一行：红输出
    lg = Array.new(size, 0.0) # 徐某写下这一行：绿输出
    lb = Array.new(size, 0.0) # 徐某写下这一行：蓝输出
    bi = 0 # 徐某写下这一行：蓝索引
    while bi < n # 徐某写下这一行：蓝
      gi = 0 # 徐某写下这一行：绿
      while gi < n # 徐某写下这一行：绿
        ri = 0 # 徐某写下这一行：红
        while ri < n # 徐某写下这一行：红
          out = transform_pixel(ri.to_f / (n - 1), gi.to_f / (n - 1), bi.to_f / (n - 1), c) # 徐某写下这一行：变换
          idx = (bi * n + gi) * n + ri # 徐某写下这一行：索引
          lr[idx] = out[0] # 徐某写下这一行：红
          lg[idx] = out[1] # 徐某写下这一行：绿
          lb[idx] = out[2] # 徐某写下这一行：蓝
          ri += 1 # 徐某写下这一行：下一个
        end # 徐某写下这一行：结束红
        gi += 1 # 徐某写下这一行：下一个
      end # 徐某写下这一行：结束绿
      bi += 1 # 徐某写下这一行：下一个
    end # 徐某写下这一行：结束蓝
    w = source.width # 徐某写下这一行：宽
    h = source.height # 徐某写下这一行：高
    src = source.data.unpack('C*') # 徐某写下这一行：解包成数组，访问更快
    out = Array.new(src.length) # 徐某写下这一行：输出数组
    scale = (n - 1) / 255.0 # 徐某写下这一行：输入缩放
    y = 0 # 徐某写下这一行：行
    while y < h # 徐某写下这一行：逐行
      x = 0 # 徐某写下这一行：列
      while x < w # 徐某写下这一行：逐列
        base = (y * w + x) * 4 # 徐某写下这一行：基址
        ri = (src[base] * scale).round.clamp(0, n - 1) # 徐某写下这一行：最近格点红
        gi = (src[base + 1] * scale).round.clamp(0, n - 1) # 徐某写下这一行：最近格点绿
        bi = (src[base + 2] * scale).round.clamp(0, n - 1) # 徐某写下这一行：最近格点蓝
        idx = (bi * n + gi) * n + ri # 徐某写下这一行：索引（33³ 足够细，预览直接查表）
        vr = lr[idx] # 徐某写下这一行：红
        vg = lg[idx] # 徐某写下这一行：绿
        vb = lb[idx] # 徐某写下这一行：蓝
        out[base] = (src[base] * (1 - strength) + vr * 255.0 * strength).round.clamp(0, 255) # 徐某写下这一行：混合红
        out[base + 1] = (src[base + 1] * (1 - strength) + vg * 255.0 * strength).round.clamp(0, 255) # 徐某写下这一行：混合绿
        out[base + 2] = (src[base + 2] * (1 - strength) + vb * 255.0 * strength).round.clamp(0, 255) # 徐某写下这一行：混合蓝
        out[base + 3] = src[base + 3] # 徐某写下这一行：alpha
        x += 1 # 徐某写下这一行：下一个
      end # 徐某写下这一行：结束列
      y += 1 # 徐某写下这一行：下一行
    end # 徐某写下这一行：结束行
    XuBitmap.new(w, h, out.pack('C*')) # 徐某写下这一行：打包返回
  end

  # 徐某写下这一行：结束 LUT 胶片

  def tone_value(tone, v, n)
    # 徐某写下这一行：曲线表线性插值
    t = XuMath.clamp(v, 0.0, 1.0) * n # 徐某写下这一行：映射到表下标
    i0 = t.floor # 徐某写下这一行：下界
    i1 = [i0 + 1, n].min # 徐某写下这一行：上界
    f = t - i0 # 徐某写下这一行：小数
    tone[i0] * (1 - f) + tone[i1] * f # 徐某写下这一行：插值
  end

  # 徐某写下这一行：结束插值
end # 徐某写下这一行：结束胶片模块
