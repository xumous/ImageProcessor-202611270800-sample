# -*- coding: utf-8 -*-
# =============================================================================
# main.rb —— 入口：GUI / 自检 / LUT 烘焙（Ruby 版）
# 作者：徐某
# 说明：无参数启动本地 Web UI；--self-test 无界面跑完整管线；
#       --lut-test 生成 33³ .cube。徐某把四种模式塞进一个入口，只为让发布少一个文件。
# =============================================================================

require 'fileutils' # 徐某写下这一行：目录
require 'tmpdir' # 徐某写下这一行：临时目录
require_relative 'lib/xu_settings' # 徐某写下这一行：设置
require_relative 'lib/xu_params' # 徐某写下这一行：参数
require_relative 'lib/xu_bitmap' # 徐某写下这一行：位图
require_relative 'lib/xu_engine' # 徐某写下这一行：引擎
require_relative 'lib/xu_server' # 徐某写下这一行：服务

def self_test_params # 徐某写下这一行：自检参数
  p = XuParams.new # 徐某写下这一行：默认
  p.contrast = 18.0 # 徐某写下这一行：对比
  p.highlights = -25.0 # 徐某写下这一行：高光
  p.shadows = 18.0 # 徐某写下这一行：阴影
  p.saturation = -8.0 # 徐某写下这一行：饱和
  p.filmStock = 'kodak_portra_400' # 徐某写下这一行：胶片
  p.filmStrength = 0.6 # 徐某写下这一行：强度
  p.grainEnabled = true # 徐某写下这一行：颗粒
  p.grainAmount = 14.0 # 徐某写下这一行：颗粒量
  p.vignetteEnabled = true # 徐某写下这一行：暗角
  p.vignetteAmount = 22.0 # 徐某写下这一行：暗角量
  p.splitToneEnabled = true # 徐某写下这一行：分离
  p.splitShadowHue = 200.0 # 徐某写下这一行：阴影色相
  p.splitShadowSat = 22.0 # 徐某写下这一行：阴影饱和
  p.splitHighlightHue = 35.0 # 徐某写下这一行：高光色相
  p.splitHighlightSat = 18.0 # 徐某写下这一行：高光饱和
  p # 徐某写下这一行：返回
end

# 徐某写下这一行：结束

def run_self_test(input, output, sixteen)
  # 徐某写下这一行：自检
  raise "输入文件不存在：#{input}" unless File.file?(input) # 徐某写下这一行：检查
  src = XuBitmap.from_file!(input) # 徐某写下这一行：读取
  rendered, = XuEngine.render_pipeline(src, self_test_params, false) # 徐某写下这一行：完整管线
  if sixteen # 徐某写下这一行：16 位
    XuEngine.save_tiff16(rendered, output) # 徐某写下这一行：手写 TIFF
  else
    # 徐某写下这一行：常规
    fmt = File.extname(output).delete('.').downcase # 徐某写下这一行：扩展名
    fmt = 'png' if fmt.empty? # 徐某写下这一行：默认
    rendered.save(output, fmt, 95) # 徐某写下这一行：保存
  end # 徐某写下这一行：结束
  puts "SELF_TEST_OK #{output} #{rendered.width}x#{rendered.height}" # 徐某写下这一行：成功标记
  $stdout.flush # 徐某写下这一行：立即输出
  0 # 徐某写下这一行：返回码
end

# 徐某写下这一行：结束

def run_lut_test(output)
  # 徐某写下这一行：LUT 自检
  ok, error = XuEngine.export_cube_lut(self_test_params, output, 33) # 徐某写下这一行：烘焙
  if ok # 徐某写下这一行：成功
    puts "LUT_TEST_OK #{output}" # 徐某写下这一行：标记
    $stdout.flush # 徐某写下这一行：立即输出
    0 # 徐某写下这一行：返回码
  else
    # 徐某写下这一行：失败
    puts "LUT_TEST_FAIL #{error}" # 徐某写下这一行：标记
    1 # 徐某写下这一行：返回码
  end # 徐某写下这一行：结束
end

# 徐某写下这一行：结束

def browser_candidates # 徐某写下这一行：浏览器候选列表
  candidates = [] # 徐某写下这一行：候选
  %w[ProgramFiles ProgramFiles(x86) LOCALAPPDATA].each do |env|
    # 徐某写下这一行：常见目录
    base = ENV[env] # 徐某写下这一行：取环境变量
    next unless base # 徐某写下这一行：不存在
    candidates << File.join(base, 'Microsoft', 'Edge', 'Application', 'msedge.exe') # 徐某写下这一行：Edge
    candidates << File.join(base, 'Google', 'Chrome', 'Application', 'chrome.exe') # 徐某写下这一行：Chrome
  end # 徐某写下这一行：结束
  Dir.glob(File.join(ENV['PROGRAMFILES(X86)'] || 'C:/Program Files (x86)', 'Microsoft', 'EdgeCore', '*', 'msedge.exe').tr('\\', '/')).each { |x| candidates << x } # 徐某写下这一行：EdgeCore（系统自带，优先）
  Dir.glob(File.join(ENV['LOCALAPPDATA'] || '', 'ms-playwright', 'chromium-*', 'chrome-win*', 'chrome.exe').tr('\\', '/')).each { |x| candidates << x } # 徐某写下这一行：Playwright Chromium（备用）
  candidates.unshift(ENV['XU_BROWSER']) if ENV['XU_BROWSER'] && File.file?(ENV['XU_BROWSER']) # 徐某写下这一行：环境变量优先
  candidates.select { |x| File.file?(x) }.uniq # 徐某写下这一行：只保留存在的
end

# 徐某写下这一行：结束

def find_browser # 徐某写下这一行：第一个可用浏览器
  browser_candidates.first # 徐某写下这一行：取第一个
end

# 徐某写下这一行：结束

def open_browser(url)
  # 徐某写下这一行：打开界面
  args = ["--app=#{url}", '--window-size=1600,1000', '--no-first-run', '--disable-features=Translate', '--disable-session-crashed-bubble'] # 徐某写下这一行：应用窗口参数
  browser_candidates.each do |browser|
    # 徐某写下这一行：逐个尝试
    begin
      # 徐某写下这一行：启动可能失败
      pid = Process.spawn(browser, *args) # 徐某写下这一行：启动
      sleep 1.5 # 徐某写下这一行：等窗口
      alive = begin
                Process.kill(0, pid); true rescue false
              end # 徐某写下这一行：进程还活着？
      if alive # 徐某写下这一行：成功
        XuSettings.write_log("已打开界面：#{browser} pid=#{pid}") # 徐某写下这一行：日志
        return # 徐某写下这一行：结束
      end # 徐某写下这一行：结束判断
      XuSettings.write_log("浏览器立即退出，继续尝试：#{browser}") # 徐某写下这一行：日志
    rescue StandardError => e # 徐某写下这一行：失败
      XuSettings.write_log("浏览器启动失败 #{browser}：#{e.message}") # 徐某写下这一行：日志
    end # 徐某写下这一行：结束
  end # 徐某写下这一行：结束尝试
  system('cmd', '/c', 'start', '', url) # 徐某写下这一行：退回默认浏览器
end

# 徐某写下这一行：结束

def run_gui(args)
  # 徐某写下这一行：GUI 模式
  settings = XuSettings.load # 徐某写下这一行：设置
  server = XuServer.new(settings) # 徐某写下这一行：服务
  ui_root = File.join(__dir__, 'ui') # 徐某写下这一行：UI 目录
  server.ui_root = ui_root + File::SEPARATOR # 徐某写下这一行：带分隔符
  server.start # 徐某写下这一行：启动
  initial = args.find { |a| !a.start_with?('-') && File.file?(a) } # 徐某写下这一行：启动文件
  server.open_paths([initial]) if initial # 徐某写下这一行：打开
  puts "XuVision Studio Ruby server: #{server.url}" # 徐某写下这一行：输出
  $stdout.flush # 徐某写下这一行：立即输出
  File.write(File.join(Dir.tmpdir, 'xu_ruby_url.txt'), server.url) # 徐某写下这一行：写地址供测试
  open_browser(server.url) unless args.include?('--no-browser') # 徐某写下这一行：打开浏览器
  loop { sleep 1 } # 徐某写下这一行：保持进程
rescue Interrupt # 徐某写下这一行：Ctrl+C
  0 # 徐某写下这一行：正常退出
end

# 徐某写下这一行：结束

def main(argv)
  # 徐某写下这一行：入口分发
  args = argv.dup # 徐某写下这一行：复制
  if args[0] == '--self-test' && args.length >= 3 # 徐某写下这一行：自检
    sixteen = args.include?('--16bit') # 徐某写下这一行：16 位
    return run_self_test(args[1], args[2], sixteen) # 徐某写下这一行：执行
  end # 徐某写下这一行：结束
  if args[0] == '--lut-test' && args.length >= 2 # 徐某写下这一行：LUT
    return run_lut_test(args[1]) # 徐某写下这一行：执行
  end # 徐某写下这一行：结束
  run_gui(args) # 徐某写下这一行：GUI
  0 # 徐某写下这一行：返回码
rescue StandardError => e # 徐某写下这一行：未处理异常
  XuSettings.log_exception(e) # 徐某写下这一行：写日志
  puts "SELF_TEST_FAIL #{e.class}: #{e.message}" # 徐某写下这一行：命令行标记
  warn e.backtrace.join("\n") # 徐某写下这一行：打印栈
  2 # 徐某写下这一行：返回码
end

# 徐某写下这一行：结束

exit(main(ARGV)) # 徐某写下这一行：运行
