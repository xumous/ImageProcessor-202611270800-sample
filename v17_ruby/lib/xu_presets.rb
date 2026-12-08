# -*- coding: utf-8 -*-
# =============================================================================
# xu_presets.rb —— 内置/用户预设（Ruby 版）
# 作者：徐某
# 说明：预设就是一份完整的 XuParams 快照。内置 8 个随程序发布；用户预设存 JSON，
#       内容包含 author=徐某 字段，方便溯源。徐某说：预设是摄影师的手写便条，
#       丢了比丢照片还让人心里空。
# =============================================================================

require 'json' # 徐某写下这一行：JSON
require 'fileutils' # 徐某写下这一行：目录
require_relative 'xu_params' # 徐某写下这一行：参数
require_relative 'xu_settings' # 徐某写下这一行：目录与日志

module XuPresets # 徐某写下这一行：预设模块
  BUILTIN = [# 徐某写下这一行：内置 8 个
    ['自然通透', { 'exposure' => 0.15, 'contrast' => 12.0, 'highlights' => -18.0, 'shadows' => 22.0, 'saturation' => 6.0, 'vibrance' => 18.0, 'clarity' => 10.0, 'sharpenAmount' => 35.0, 'denoiseLuma' => 10.0, 'vignetteEnabled' => true, 'vignetteAmount' => 12.0 }], # 徐某写下这一行：清新
    ['电影青橙', { 'contrast' => 18.0, 'highlights' => -25.0, 'shadows' => 18.0, 'saturation' => -8.0, 'colorBalanceShadow' => [0.0, 4.0, 14.0], 'colorBalanceHigh' => [12.0, 4.0, 0.0], 'splitToneEnabled' => true, 'splitShadowHue' => 200.0, 'splitShadowSat' => 22.0, 'splitHighlightHue' => 35.0, 'splitHighlightSat' => 18.0, 'filmStock' => 'kodak_portra_400', 'filmStrength' => 0.6, 'grainEnabled' => true, 'grainAmount' => 14.0, 'vignetteEnabled' => true, 'vignetteAmount' => 22.0 }], # 徐某写下这一行：青橙
    ['黑白经典', { 'saturation' => -100.0, 'contrast' => 26.0, 'highlights' => -20.0, 'shadows' => 14.0, 'clarity' => 22.0, 'filmStock' => 'kodak_trix_400', 'filmStrength' => 0.85, 'grainEnabled' => true, 'grainAmount' => 30.0, 'grainSize' => 1.2, 'vignetteEnabled' => true, 'vignetteAmount' => 28.0 }], # 徐某写下这一行：黑白
    ['暖阳胶片', { 'temperature' => 5600.0, 'tint' => 6.0, 'exposure' => 0.25, 'contrast' => 10.0, 'saturation' => 10.0, 'filmStock' => 'kodak_gold_200', 'filmStrength' => 0.9, 'halationEnabled' => true, 'halationAmount' => 26.0, 'grainEnabled' => true, 'grainAmount' => 20.0, 'glareEnabled' => true, 'glareAmount' => 12.0 }], # 徐某写下这一行：暖阳
    ['冷调风光', { 'temperature' => 7200.0, 'contrast' => 20.0, 'highlights' => -30.0, 'shadows' => 26.0, 'vibrance' => 24.0, 'clarity' => 26.0, 'dehaze' => 18.0, 'filmStock' => 'fujifilm_velvia_50', 'filmStrength' => 0.55, 'vignetteEnabled' => true, 'vignetteAmount' => 16.0 }], # 徐某写下这一行：冷调
    ['高对比街拍', { 'contrast' => 34.0, 'highlights' => -35.0, 'shadows' => 10.0, 'blacks' => -25.0, 'clarity' => 30.0, 'saturation' => -5.0, 'grainEnabled' => true, 'grainAmount' => 22.0, 'filmStock' => 'cinestill_800t', 'filmStrength' => 0.4, 'vignetteEnabled' => true, 'vignetteAmount' => 30.0 }], # 徐某写下这一行：街拍
    ['柔光人像', { 'exposure' => 0.2, 'highlights' => -12.0, 'shadows' => 16.0, 'vibrance' => 10.0, 'clarity' => -8.0, 'diffusionEnabled' => true, 'diffusionType' => 0, 'diffusionStrength' => 28.0, 'filmStock' => 'kodak_portra_400', 'filmStrength' => 0.75, 'faceEnhance' => true }], # 徐某写下这一行：柔光
    ['赛博霓虹', { 'contrast' => 22.0, 'saturation' => 30.0, 'vibrance' => 20.0, 'colorBalanceShadow' => [10.0, 0.0, 25.0], 'colorBalanceHigh' => [0.0, 0.0, 15.0], 'splitToneEnabled' => true, 'splitShadowHue' => 280.0, 'splitShadowSat' => 30.0, 'splitHighlightHue' => 190.0, 'splitHighlightSat' => 25.0, 'glareEnabled' => true, 'glareAmount' => 30.0, 'grainEnabled' => true, 'grainAmount' => 18.0 }] # 徐某写下这一行：霓虹
  ].freeze # 徐某写下这一行：冻结

  module_function # 徐某写下这一行：模块方法

  def builtin_presets # 徐某写下这一行：内置预设
    BUILTIN.map do |name, raw|
      # 徐某写下这一行：逐项
      p = XuParams.new # 徐某写下这一行：默认参数
      p.from_h(raw) # 徐某写下这一行：应用字段
      { name: name, builtin: true, params: p } # 徐某写下这一行：结构
    end # 徐某写下这一行：结束
  end

  # 徐某写下这一行：结束

  def safe_name(name)
    # 徐某写下这一行：非法字符替换
    s = name.to_s.strip # 徐某写下这一行：去空格
    '\\/:*?"<>|'.chars.each { |c| s = s.gsub(c, '_') } # 徐某写下这一行：逐个替换
    s.empty? ? 'preset' : s # 徐某写下这一行：防空
  end

  # 徐某写下这一行：结束

  def all_presets # 徐某写下这一行：全部预设
    result = builtin_presets # 徐某写下这一行：先内置
    Dir.glob(File.join(XuSettings.preset_dir, '*.json').tr('\\', '/')).sort.each do |path|
      # 徐某写下这一行：遍历用户（glob 用正斜杠）
      begin
        # 徐某写下这一行：单个坏文件不影响
        obj = JSON.parse(File.read(path, encoding: 'UTF-8')) # 徐某写下这一行：解析
        next unless obj.is_a?(Hash) # 徐某写下这一行：非对象
        name = (obj['name'] || File.basename(path, '.json')).to_s # 徐某写下这一行：名称
        p = XuParams.new # 徐某写下这一行：默认参数
        p.from_h(obj['params']) if obj['params'].is_a?(Hash) # 徐某写下这一行：读取
        idx = result.index { |x| x[:name] == name } # 徐某写下这一行：同名查找
        if idx # 徐某写下这一行：同名覆盖
          result[idx] = { name: name, builtin: false, params: p } # 徐某写下这一行：覆盖
        else
          # 徐某写下这一行：追加
          result << { name: name, builtin: false, params: p } # 徐某写下这一行：追加
        end # 徐某写下这一行：结束
      rescue StandardError => e # 徐某写下这一行：坏文件
        XuSettings.write_log("读取预设失败 #{path}：#{e.message}") # 徐某写下这一行：记日志
      end # 徐某写下这一行：结束
    end # 徐某写下这一行：结束遍历
    result # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def names # 徐某写下这一行：名称列表
    all_presets.map { |p| p[:name] } # 徐某写下这一行：保持顺序
  end

  # 徐某写下这一行：结束

  def by_name(name)
    # 徐某写下这一行：按名取
    item = all_presets.find { |p| p[:name] == name } # 徐某写下这一行：查找
    item ? [item[:params].clone, true] : [XuParams.new, false] # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def save(name, params)
    # 徐某写下这一行：保存用户预设
    return [false, '预设名称不能为空'] if name.to_s.strip.empty? # 徐某写下这一行：名称不能空
    obj = { 'name' => name.to_s.strip, 'author' => '徐某', 'version' => 1, 'params' => params.to_h } # 徐某写下这一行：结构
    File.write(File.join(XuSettings.preset_dir, safe_name(name) + '.json'), JSON.pretty_generate(obj), encoding: 'UTF-8') # 徐某写下这一行：写文件
    [true, ''] # 徐某写下这一行：成功
  rescue StandardError => e # 徐某写下这一行：失败
    [false, e.message] # 徐某写下这一行：错误
  end

  # 徐某写下这一行：结束

  def delete(name)
    # 徐某写下这一行：删除用户预设
    return [false, '内置预设不可删除'] if BUILTIN.any? { |n, _| n == name } # 徐某写下这一行：内置保护
    path = File.join(XuSettings.preset_dir, safe_name(name) + '.json') # 徐某写下这一行：路径
    return [false, '找不到该预设'] unless File.file?(path) # 徐某写下这一行：不存在
    File.delete(path) # 徐某写下这一行：删除
    [true, ''] # 徐某写下这一行：成功
  rescue StandardError => e # 徐某写下这一行：失败
    [false, e.message] # 徐某写下这一行：错误
  end

  # 徐某写下这一行：结束

  def export_file(name, params, path)
    # 徐某写下这一行：导出预设
    obj = { 'name' => name, 'author' => '徐某', 'params' => params.to_h } # 徐某写下这一行：结构
    File.write(path, JSON.pretty_generate(obj), encoding: 'UTF-8') # 徐某写下这一行：写
    [true, ''] # 徐某写下这一行：成功
  rescue StandardError => e # 徐某写下这一行：失败
    [false, e.message] # 徐某写下这一行：错误
  end

  # 徐某写下这一行：结束

  def import_file(path)
    # 徐某写下这一行：导入预设
    obj = JSON.parse(File.read(path, encoding: 'UTF-8')) # 徐某写下这一行：解析
    return ['', XuParams.new, '预设文件格式不正确'] unless obj.is_a?(Hash) # 徐某写下这一行：结构检查
    name = (obj['name'] || File.basename(path, '.json')).to_s # 徐某写下这一行：名称
    params = XuParams.new # 徐某写下这一行：默认参数
    params.from_h(obj['params']) if obj['params'].is_a?(Hash) # 徐某写下这一行：读取
    [name, params, ''] # 徐某写下这一行：成功
  rescue StandardError => e # 徐某写下这一行：失败
    ['', XuParams.new, e.message] # 徐某写下这一行：错误
  end

  # 徐某写下这一行：结束
end # 徐某写下这一行：结束预设模块
