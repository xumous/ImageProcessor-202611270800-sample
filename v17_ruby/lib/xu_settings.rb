# -*- coding: utf-8 -*-
# =============================================================================
# xu_settings.rb —— 设置持久化、目录约定、崩溃日志（Ruby 版）
# 作者：徐某
# 说明：设置存 %APPDATA%\XuMou Studio\XuVisionStudio\settings.json；
#       用户预设存同目录 presets\*.json；日志写 %USERPROFILE%\XuVisionStudio\logs\xu_vision.log。
#       徐某故意与 C#/Python 版共用同一套路径，两个版本可以互相读设置，像老友串门。
# =============================================================================

require 'json' # 徐某写下这一行：JSON
require 'fileutils' # 徐某写下这一行：建目录
require 'time' # 徐某写下这一行：时间戳
require 'tmpdir' # 徐某写下这一行：临时目录兜底

module XuSettings # 徐某写下这一行：设置模块
  APP_NAME = '光影工坊 XuVision Studio' # 徐某写下这一行：应用名
  APP_VERSION = '1.0.0' # 徐某写下这一行：版本
  APP_FLAVOR = 'Ruby 3.3 / 本地 Web UI 版' # 徐某写下这一行：风味

  module_function # 徐某写下这一行：模块方法

  def appdata_dir # 徐某写下这一行：设置根目录
    base = ENV['APPDATA'] || File.join(Dir.home, 'AppData', 'Roaming') # 徐某写下这一行：AppData
    path = File.join(base, 'XuMou Studio', 'XuVisionStudio') # 徐某写下这一行：子目录
    FileUtils.mkdir_p(path) # 徐某写下这一行：自动创建
    path # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def preset_dir # 徐某写下这一行：预设目录
    path = File.join(appdata_dir, 'presets') # 徐某写下这一行：子目录
    FileUtils.mkdir_p(path) # 徐某写下这一行：创建
    path # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def log_dir # 徐某写下这一行：日志目录
    path = File.join(Dir.home, 'XuVisionStudio', 'logs') # 徐某写下这一行：路径
    FileUtils.mkdir_p(path) rescue path = Dir.tmpdir # 徐某写下这一行：失败退回临时目录
    path # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def write_log(text)
    # 徐某写下这一行：追加日志
    File.open(File.join(log_dir, 'xu_vision.log'), 'a:UTF-8') do |f|
      # 徐某写下这一行：打开
      f.puts("#{Time.now.strftime('%Y-%m-%dT%H:%M:%S')}  #{text}") # 徐某写下这一行：时间+内容
    end # 徐某写下这一行：结束
  rescue StandardError # 徐某写下这一行：日志失败不影响主流程
    nil # 徐某写下这一行：静默
  end

  # 徐某写下这一行：结束

  def log_exception(exc)
    # 徐某写下这一行：记录异常
    write_log("未处理异常：#{exc.class}: #{exc.message}\n#{Array(exc.backtrace).join("\n")}") # 徐某写下这一行：完整栈
  end

  # 徐某写下这一行：结束

  DEFAULTS = { # 徐某写下这一行：默认设置
               'theme' => 1, 'glassOpacity' => 82, 'previewEdge' => 520, 'threads' => 0, # 徐某写下这一行：主题/玻璃/预览/线程
               'undoLevels' => 60, 'exportDir' => '', 'windowWidth' => 1440, # 徐某写下这一行：撤销/导出/窗口
               'windowHeight' => 900, 'recent' => [] # 徐某写下这一行：窗口/最近
  }.freeze # 徐某写下这一行：冻结

  def file_path # 徐某写下这一行：设置文件路径
    File.join(appdata_dir, 'settings.json') # 徐某写下这一行：固定文件名
  end

  # 徐某写下这一行：结束

  def load # 徐某写下这一行：读取设置
    data = DEFAULTS.dup # 徐某写下这一行：默认值
    data['recent'] = [] # 徐某写下这一行：最近文件独立数组
    return data unless File.file?(file_path) # 徐某写下这一行：不存在
    obj = JSON.parse(File.read(file_path, encoding: 'UTF-8')) # 徐某写下这一行：解析
    return data unless obj.is_a?(Hash) # 徐某写下这一行：非法结构
    DEFAULTS.each_key do |k|
      # 徐某写下这一行：逐字段
      data[k] = obj[k] if obj.key?(k) # 徐某写下这一行：覆盖
    end # 徐某写下这一行：结束
    data['recent'] = obj['recent'].select { |x| x.is_a?(String) }.first(12) if obj['recent'].is_a?(Array) # 徐某写下这一行：最近文件
    data # 徐某写下这一行：返回
  rescue StandardError => e # 徐某写下这一行：失败
    write_log("读取设置失败：#{e.message}") # 徐某写下这一行：记日志
    DEFAULTS.dup # 徐某写下这一行：默认
  end

  # 徐某写下这一行：结束

  def save(data)
    # 徐某写下这一行：保存设置
    File.write(file_path, JSON.pretty_generate(data), encoding: 'UTF-8') # 徐某写下这一行：写文件
    true # 徐某写下这一行：成功
  rescue StandardError => e # 徐某写下这一行：失败
    write_log("保存设置失败：#{e.message}") # 徐某写下这一行：记日志
    false # 徐某写下这一行：失败
  end

  # 徐某写下这一行：结束
end # 徐某写下这一行：结束设置模块
