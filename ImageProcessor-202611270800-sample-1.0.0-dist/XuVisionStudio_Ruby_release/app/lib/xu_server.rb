# -*- coding: utf-8 -*-
# =============================================================================
# xu_server.rb —— 本地 HTTP 服务 + 工作区状态机（Ruby 版 GUI 后端）
# 作者：徐某
# 说明：RubyInstaller 默认不带 Tk，徐某根据交付规则的允许条款，采用
#       “Ruby 服务 + 本地网页 UI”的等价桌面界面：Ruby 负责全部像素算法、
#       参数、撤销、预设、导出、批处理；网页只做控件与画布渲染。
#       服务只监听 127.0.0.1，随机端口，不写系统目录、不联网。
# =============================================================================

require 'socket' # 徐某写下这一行：TCP 服务
require 'json' # 徐某写下这一行：API 数据
require 'uri' # 徐某写下这一行：URL 解码
require 'cgi' # 徐某写下这一行：HTML 转义
require 'fileutils' # 徐某写下这一行：目录
require 'tmpdir' # 徐某写下这一行：临时目录
require_relative 'xu_math' # 徐某写下这一行：数学
require_relative 'xu_params' # 徐某写下这一行：参数
require_relative 'xu_bitmap' # 徐某写下这一行：位图
require_relative 'xu_ops' # 徐某写下这一行：算子
require_relative 'xu_film' # 徐某写下这一行：胶片
require_relative 'xu_engine' # 徐某写下这一行：引擎
require_relative 'xu_presets' # 徐某写下这一行：预设
require_relative 'xu_settings' # 徐某写下这一行：设置
require_relative 'xu_gdi' # 徐某写下这一行：系统对话框/剪贴板

THEMES = [# 徐某写下这一行：8 套主题
  { 'name' => '透明浅玻璃', 'bg' => '#EEF4FA', 'panel' => '#FFFFFF', 'text' => '#202C3C', 'sub' => '#5B6B80', 'accent' => '#4A90D9', 'canvas' => '#0E1016', 'dark' => false }, # 徐某写下这一行：浅玻璃
  { 'name' => '午夜深玻璃', 'bg' => '#141A24', 'panel' => '#1C222E', 'text' => '#E8F0FA', 'sub' => '#93A3BA', 'accent' => '#6FB4FF', 'canvas' => '#0E1016', 'dark' => true }, # 徐某写下这一行：深玻璃
  { 'name' => '简约浅玻璃', 'bg' => '#F4F7FB', 'panel' => '#FFFFFF', 'text' => '#212D3A', 'sub' => '#5E6E82', 'accent' => '#3A86C8', 'canvas' => '#0E1016', 'dark' => false }, # 徐某写下这一行：简约浅
  { 'name' => '玫瑰晨光', 'bg' => '#FCF4F7', 'panel' => '#FFFAFC', 'text' => '#342228', 'sub' => '#8A6B74', 'accent' => '#E27B9E', 'canvas' => '#140F12', 'dark' => false }, # 徐某写下这一行：玫瑰
  { 'name' => '森林翡翠', 'bg' => '#12201A', 'panel' => '#182822', 'text' => '#E8F8F0', 'sub' => '#8FBBA6', 'accent' => '#3FBF8F', 'canvas' => '#0B120E', 'dark' => true }, # 徐某写下这一行：森林
  { 'name' => '极简纯白', 'bg' => '#FAFAFC', 'panel' => '#FFFFFF', 'text' => '#20242A', 'sub' => '#616873', 'accent' => '#46607A', 'canvas' => '#0E1016', 'dark' => false }, # 徐某写下这一行：纯白
  { 'name' => '极简深空', 'bg' => '#181A1E', 'panel' => '#202228', 'text' => '#E6EAF0', 'sub' => '#98A0AC', 'accent' => '#8FA6C4', 'canvas' => '#0C0D10', 'dark' => true }, # 徐某写下这一行：深空
  { 'name' => '蓝紫霓虹', 'bg' => '#161222', 'panel' => '#1E1830', 'text' => '#E1DCFF', 'sub' => '#A79CD0', 'accent' => '#9A7BFF', 'canvas' => '#0B0812', 'dark' => true } # 徐某写下这一行：霓虹
].freeze # 徐某写下这一行：冻结

class XuServer # 徐某写下这一行：服务类
  attr_reader :port, :settings # 徐某写下这一行：端口与设置

  def initialize(settings)
    # 徐某写下这一行：构造
    @settings = settings # 徐某写下这一行：设置
    @params = XuParams.new # 徐某写下这一行：参数
    @source_path = nil # 徐某写下这一行：原图路径
    @source_size = [0, 0] # 徐某写下这一行：原图尺寸
    @preview_source = nil # 徐某写下这一行：预览源图
    @rendered = nil # 徐某写下这一行：渲染结果
    @rendered_img = nil # 徐某写下这一行：原始预览（对比）
    @hist = nil # 徐某写下这一行：直方图
    @face = nil # 徐某写下这一行：人脸框
    @render_ms = 0.0 # 徐某写下这一行：渲染耗时
    @files = [] # 徐某写下这一行：文件列表
    @index = -1 # 徐某写下这一行：当前索引
    @thumb_cache = {} # 徐某写下这一行：缩略图缓存
    @undo = [] # 徐某写下这一行：撤销栈
    @redo = [] # 徐某写下这一行：重做栈
    @last_undo = 0.0 # 徐某写下这一行：上次入栈时间
    @clipboard = nil # 徐某写下这一行：设置剪贴板
    @rev = 0 # 徐某写下这一行：参数版本
    @rendered_rev = 0 # 徐某写下这一行：已渲染版本
    @dirty = true # 徐某写下这一行：需要渲染
    @status = '就绪 · 打开照片或把文件拖进窗口' # 徐某写下这一行：状态
    @mutex = Mutex.new # 徐某写下这一行：互斥锁
    @cv = ConditionVariable.new # 徐某写下这一行：条件变量
    @batch = { files: [], out_dir: '', preset: '', format: 'jpg', quality: 95, running: false, done: 0, total: 0, log: '共 0 张' } # 徐某写下这一行：批处理
    @export_dir = settings['exportDir'].to_s # 徐某写下这一行：导出目录
    @settings['previewEdge'] = [[@settings['previewEdge'].to_i, 240].max, 480].min # 徐某写下这一行：Ruby 纯 CPU 预览上限 480，保证响应
    @exif = '' # 徐某写下这一行：EXIF 摘要
    @started = Time.now # 徐某写下这一行：启动时间
    @render_thread = nil # 徐某写下这一行：渲染线程
  end

  # 徐某写下这一行：结束构造

  def start # 徐某写下这一行：启动服务
    @server = TCPServer.new('127.0.0.1', 0) # 徐某写下这一行：随机端口
    @port = @server.addr[1] # 徐某写下这一行：记录端口
    @render_thread = Thread.new { render_loop } # 徐某写下这一行：渲染线程
    @accept_thread = Thread.new { accept_loop } # 徐某写下这一行：接收线程
    self # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束启动

  def url # 徐某写下这一行：访问地址
    "http://127.0.0.1:#{@port}/" # 徐某写下这一行：本机地址
  end

  # 徐某写下这一行：结束

  def accept_loop # 徐某写下这一行：接收循环
    loop do
      # 徐某写下这一行：永不停止
      client = @server.accept rescue break # 徐某写下这一行：接受连接
      Thread.new(client) { |c| handle_client(c) } # 徐某写下这一行：每连接一线程
    end # 徐某写下这一行：结束循环
  end

  # 徐某写下这一行：结束接收

  def handle_client(client)
    # 徐某写下这一行：处理一个请求
    request = client.gets # 徐某写下这一行：请求行
    return unless request # 徐某写下这一行：空
    method, target, = request.split(' ') # 徐某写下这一行：拆分
    headers = {} # 徐某写下这一行：头
    while (line = client.gets) # 徐某写下这一行：读头
      break if line == "\r\n" || line == "\n" # 徐某写下这一行：结束
      k, v = line.split(':', 2) # 徐某写下这一行：拆键值
      headers[k.to_s.downcase] = v.to_s.strip if k # 徐某写下这一行：保存
    end # 徐某写下这一行：结束头
    length = headers['content-length'].to_i # 徐某写下这一行：体长度
    body = length.positive? ? client.read(length) : '' # 徐某写下这一行：读体（上传时保持二进制）
    uri = URI.parse(target.to_s) # 徐某写下这一行：解析 URL
    path = uri.path # 徐某写下这一行：路径
    query = URI.decode_www_form(uri.query.to_s).to_h rescue {} # 徐某写下这一行：查询参数
    status, ctype, payload = route(method, path, query, headers, body) # 徐某写下这一行：路由
    client.write("HTTP/1.1 #{status} #{status == 200 ? 'OK' : 'ERR'}\r\n") # 徐某写下这一行：状态行
    client.write("Content-Type: #{ctype}\r\n") # 徐某写下这一行：类型
    client.write("Content-Length: #{payload.bytesize}\r\n") # 徐某写下这一行：长度
    client.write("Cache-Control: no-store\r\nConnection: close\r\n") # 徐某写下这一行：不缓存
    client.write("\r\n") # 徐某写下这一行：空行
    client.write(payload) # 徐某写下这一行：正文
  rescue StandardError => e # 徐某写下这一行：异常
    XuSettings.write_log("HTTP 处理失败：#{e.class}: #{e.message}") # 徐某写下这一行：日志
    begin
      # 徐某写下这一行：尝试回错误
      client.write("HTTP/1.1 500 ERR\r\nContent-Type: text/plain; charset=utf-8\r\nContent-Length: 3\r\nConnection: close\r\n\r\nERR") # 徐某写下这一行：错误
    rescue StandardError # 徐某写下这一行：连接可能已断
      nil # 徐某写下这一行：忽略
    end # 徐某写下这一行：结束
  ensure
    # 徐某写下这一行：收尾
    client.close rescue nil # 徐某写下这一行：关闭
  end

  # 徐某写下这一行：结束处理

  def route(method, path, query, headers, body)
    # 徐某写下这一行：路由
    return [200, 'text/html; charset=utf-8', File.binread(@ui_root + 'index.html')] if path == '/' || path == '/index.html' # 徐某写下这一行：主页
    return [200, 'text/javascript; charset=utf-8', File.binread(@ui_root + 'app.js')] if path == '/app.js' # 徐某写下这一行：脚本
    return [200, 'text/css; charset=utf-8', File.binread(@ui_root + 'style.css')] if path == '/style.css' # 徐某写下这一行：样式
    return [204, 'text/plain', ''] if path == '/favicon.ico' # 徐某写下这一行：图标占位
    if path == '/api/state' # 徐某写下这一行：状态
      return json(state) # 徐某写下这一行：返回
    end # 徐某写下这一行：结束
    if path == '/api/preview' # 徐某写下这一行：预览 PNG
      rev = query['rev'].to_i # 徐某写下这一行：版本
      img = wait_preview(rev) # 徐某写下这一行：等待渲染
      return [200, 'image/png', img.to_png] # 徐某写下这一行：返回
    end # 徐某写下这一行：结束
    if path == '/api/original' # 徐某写下这一行：原图 PNG
      img = @mutex.synchronize { @preview_source } # 徐某写下这一行：预览源
      img ||= XuBitmap.new(8, 8, nil, 255) # 徐某写下这一行：占位
      return [200, 'image/png', img.to_png] # 徐某写下这一行：返回
    end # 徐某写下这一行：结束
    if path == '/api/thumb' # 徐某写下这一行：缩略图
      i = query['i'].to_i # 徐某写下这一行：索引
      img = thumb(i) # 徐某写下这一行：取缩略图
      return [200, 'image/png', img.to_png] # 徐某写下这一行：返回
    end # 徐某写下这一行：结束
    return [404, 'text/plain; charset=utf-8', 'Not Found'] unless method == 'POST' # 徐某写下这一行：其它只接受 POST
    json_body = body.dup.force_encoding(Encoding::UTF_8) # 徐某写下这一行：JSON 按 UTF-8
    json_body = json_body.valid_encoding? ? json_body : json_body.scrub # 徐某写下这一行：非法字节替换
    data = (JSON.parse(json_body) rescue {}) # 徐某写下这一行：解析 JSON
    case path # 徐某写下这一行：分发
    when '/api/open' then api_open(data) # 徐某写下这一行：打开
    when '/api/open_folder' then api_open_folder(data) # 徐某写下这一行：打开文件夹
    when '/api/clipboard' then api_clipboard # 徐某写下这一行：剪贴板
    when '/api/upload' then api_upload(headers, body) # 徐某写下这一行：上传
    when '/api/param' then api_param(data) # 徐某写下这一行：改参数
    when '/api/curve' then api_curve(data) # 徐某写下这一行：改曲线
    when '/api/theme' then api_theme(data) # 徐某写下这一行：换主题
    when '/api/settings' then api_settings(data) # 徐某写下这一行：改设置
    when '/api/undo' then api_undo # 徐某写下这一行：撤销
    when '/api/redo' then api_redo # 徐某写下这一行：重做
    when '/api/reset' then api_reset # 徐某写下这一行：重置
    when '/api/reset_curve' then api_reset_curve # 徐某写下这一行：曲线复位
    when '/api/copy' then api_copy # 徐某写下这一行：复制设置
    when '/api/paste' then api_paste # 徐某写下这一行：粘贴设置
    when '/api/auto_wb' then api_auto_wb # 徐某写下这一行：自动白平衡
    when '/api/auto_exposure' then api_auto_exposure # 徐某写下这一行：自动曝光
    when '/api/face' then api_face # 徐某写下这一行：人脸
    when '/api/pick' then api_pick(data) # 徐某写下这一行：吸管
    when '/api/rotate' then api_rotate(data) # 徐某写下这一行：旋转
    when '/api/preset' then api_preset(data) # 徐某写下这一行：预设
    when '/api/export' then api_export(data) # 徐某写下这一行：导出
    when '/api/save' then api_save(data) # 徐某写下这一行：保存
    when '/api/batch' then api_batch(data) # 徐某写下这一行：批处理
    when '/api/dialog' then api_dialog(data) # 徐某写下这一行：系统对话框
    when '/api/next' then api_next(data) # 徐某写下这一行：切换图片
    when '/api/select' then api_select(data) # 徐某写下这一行：选择图片
    when '/api/close' then Thread.new { sleep 0.2; exit 0 }; json({ ok: true }) # 徐某写下这一行：退出
    else [404, 'text/plain; charset=utf-8', 'Not Found'] # 徐某写下这一行：未找到
    end # 徐某写下这一行：结束分发
  rescue StandardError => e # 徐某写下这一行：异常
    XuSettings.write_log("API #{path} 失败：#{e.class}: #{e.message}\n#{Array(e.backtrace).join("\n")}") # 徐某写下这一行：日志
    json({ ok: false, error: e.message }) # 徐某写下这一行：返回错误
  end

  # 徐某写下这一行：结束路由

  def json(obj)
    # 徐某写下这一行：JSON 响应
    [200, 'application/json; charset=utf-8', JSON.generate(obj)] # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def ui_root=(path)
    # 徐某写下这一行：设置 UI 目录
    @ui_root = path # 徐某写下这一行：保存
  end

  # 徐某写下这一行：结束

  def state # 徐某写下这一行：状态快照
    @mutex.synchronize do
      # 徐某写下这一行：加锁
      params = @params # 徐某写下这一行：参数
      hist = @hist || { red: Array.new(256, 0), green: Array.new(256, 0), blue: Array.new(256, 0), luma: Array.new(256, 0), max: 1 } # 徐某写下这一行：直方图
      { # 徐某写下这一行：状态字典开始
        'ok' => true, 'rev' => @rev, 'renderMs' => @render_ms.round(0), 'status' => @status, # 徐某写下这一行：基本
        'params' => params.to_h, 'schema' => XuSchema.schema, # 徐某写下这一行：参数与界面
        'themes' => THEMES, 'theme' => @settings['theme'], 'glass' => @settings['glassOpacity'], # 徐某写下这一行：主题
        'settings' => @settings, # 徐某写下这一行：设置
        'films' => XuFilm.films.map { |f| { 'id' => f[:id], 'label' => f[:zh], 'group' => f[:group] } }, # 徐某写下这一行：胶片
        'prints' => XuFilm.prints.map { |p| { 'id' => p[:id], 'label' => p[:zh], 'group' => p[:group] } }, # 徐某写下这一行：相纸
        'files' => @files.map { |f| File.basename(f) }, 'paths' => @files, 'index' => @index, # 徐某写下这一行：文件
        'meta' => meta, # 徐某写下这一行：信息
        'hist' => { 'red' => hist[:red], 'green' => hist[:green], 'blue' => hist[:blue], 'luma' => hist[:luma], 'max' => hist[:max] }, # 徐某写下这一行：直方图
        'face' => @face, # 徐某写下这一行：人脸
        'curves' => curve_state, # 徐某写下这一行：曲线
        'presets' => XuPresets.names, 'recent' => @settings['recent'], # 徐某写下这一行：预设与最近
        'clipboard' => !@clipboard.nil?, # 徐某写下这一行：设置剪贴板
        'canUndo' => !@undo.empty?, 'canRedo' => !@redo.empty?, # 徐某写下这一行：撤销状态
        'batch' => @batch, # 徐某写下这一行：批处理
        'exportDir' => @export_dir, # 徐某写下这一行：导出目录
        'previewEdge' => @settings['previewEdge'], # 徐某写下这一行：预览长边
        'exe' => 'XuVisionStudio_Ruby.exe', 'flavor' => XuSettings::APP_FLAVOR # 徐某写下这一行：可执行信息
      } # 徐某写下这一行：结束字典
    end # 徐某写下这一行：释放锁
  end

  # 徐某写下这一行：结束

  def meta # 徐某写下这一行：图像信息
    return { 'name' => '', 'width' => 0, 'height' => 0, 'previewW' => 0, 'previewH' => 0, 'exif' => '', 'avg' => '#000000' } unless @preview_source # 徐某写下这一行：无图
    avg = @preview_source.average_color # 徐某写下这一行：平均色
    { 'name' => @source_path ? File.basename(@source_path) : 'clipboard.png', 'width' => @source_size[0], 'height' => @source_size[1], # 徐某写下这一行：尺寸
      'previewW' => @preview_source.width, 'previewH' => @preview_source.height, # 徐某写下这一行：预览
      'exif' => @exif, 'avg' => format('#%02X%02X%02X', XuMath.r_of(avg), XuMath.g_of(avg), XuMath.b_of(avg)) } # 徐某写下这一行：EXIF/平均色
  end

  # 徐某写下这一行：结束

  def curve_state # 徐某写下这一行：曲线状态
    c = @params.curve # 徐某写下这一行：曲线组
    { 'enabled' => c.enabled, # 徐某写下这一行：开关
      'points' => { 'rgb' => c.rgb.map(&:to_h), 'red' => c.red.map(&:to_h), 'green' => c.green.map(&:to_h), 'blue' => c.blue.map(&:to_h) }, # 徐某写下这一行：点
      'lut' => { 'rgb' => XuParams.build_curve_lut(c.rgb), 'red' => XuParams.build_curve_lut(c.red), 'green' => XuParams.build_curve_lut(c.green), 'blue' => XuParams.build_curve_lut(c.blue) } } # 徐某写下这一行：采样
  end

  # 徐某写下这一行：结束

  def before_change # 徐某写下这一行：改动前入撤销栈
    now = Time.now.to_f # 徐某写下这一行：现在
    if now - @last_undo > 0.5 # 徐某写下这一行：合并窗口
      @undo << @params.clone # 徐某写下这一行：入栈
      limit = [5, @settings['undoLevels'].to_i].max # 徐某写下这一行：层数
      @undo.shift while @undo.length > limit # 徐某写下这一行：丢最旧
      @redo.clear # 徐某写下这一行：清重做
      @last_undo = now # 徐某写下这一行：记录
    end # 徐某写下这一行：结束
  end

  # 徐某写下这一行：结束

  def touch(status = nil)
    # 徐某写下这一行：安排渲染
    @status = status if status # 徐某写下这一行：状态
    @rev += 1 # 徐某写下这一行：新版本
    @dirty = true # 徐某写下这一行：脏
    @cv.signal # 徐某写下这一行：唤醒渲染线程
    @rev # 徐某写下这一行：返回版本
  end

  # 徐某写下这一行：结束

  def render_loop # 徐某写下这一行：渲染线程
    loop do
      # 徐某写下这一行：永不停止
      rev = nil # 徐某写下这一行：版本
      src = nil # 徐某写下这一行：源
      p = nil # 徐某写下这一行：参数
      @mutex.synchronize do
        # 徐某写下这一行：加锁
        @cv.wait(@mutex) while !@dirty # 徐某写下这一行：等脏
        @dirty = false # 徐某写下这一行：清除
        rev = @rev # 徐某写下这一行：快照
        src = @preview_source # 徐某写下这一行：源
        p = @params.clone # 徐某写下这一行：参数快照
      end # 徐某写下这一行：释放
      next if src.nil? # 徐某写下这一行：无图
      t0 = Process.clock_gettime(Process::CLOCK_MONOTONIC) # 徐某写下这一行：计时
      begin
        # 徐某写下这一行：渲染可能失败
        img, face = XuEngine.render_pipeline(src, p, true) # 徐某写下这一行：跑管线
        hist = XuOps.histogram(img) # 徐某写下这一行：直方图
        ms = (Process.clock_gettime(Process::CLOCK_MONOTONIC) - t0) * 1000.0 # 徐某写下这一行：毫秒
        @mutex.synchronize do
          # 徐某写下这一行：写结果
          if rev >= @rendered_rev # 徐某写下这一行：不过期
            @rendered = img # 徐某写下这一行：渲染图
            @rendered_rev = rev # 徐某写下这一行：版本
            @render_ms = ms # 徐某写下这一行：耗时
            @hist = hist # 徐某写下这一行：直方图
            @face = face # 徐某写下这一行：人脸
            @status = format('渲染 %.0f ms · 预览 %d×%d · 线程 %d', ms, img.width, img.height, Thread.list.length) # 徐某写下这一行：状态
            @cv.broadcast # 徐某写下这一行：唤醒等待者
          end # 徐某写下这一行：结束
        end # 徐某写下这一行：释放
      rescue StandardError => e # 徐某写下这一行：失败
        XuSettings.write_log("预览渲染失败：#{e.class}: #{e.message}\n#{Array(e.backtrace).join("\n")}") # 徐某写下这一行：日志
        @mutex.synchronize { @rendered_rev = rev; @cv.broadcast } # 徐某写下这一行：放行
      end # 徐某写下这一行：结束
    end # 徐某写下这一行：结束循环
  end

  # 徐某写下这一行：结束渲染线程

  def wait_preview(rev)
    # 徐某写下这一行：等待预览
    deadline = Time.now + 180 # 徐某写下这一行：超时
    @mutex.synchronize do
      # 徐某写下这一行：加锁
      while @rendered_rev < rev && Time.now < deadline # 徐某写下这一行：等待
        @cv.wait(@mutex, 0.5) # 徐某写下这一行：最多半秒
      end # 徐某写下这一行：结束
      img = @rendered # 徐某写下这一行：结果
      return img if img # 徐某写下这一行：有就返回
      return @preview_source if @preview_source # 徐某写下这一行：退回原图
      XuBitmap.new(16, 16, nil, 255) # 徐某写下这一行：占位
    end # 徐某写下这一行：释放
  end

  # 徐某写下这一行：结束

  def thumb(index)
    # 徐某写下这一行：缩略图
    path = @files[index] # 徐某写下这一行：路径
    return XuBitmap.new(16, 16, nil, 255) unless path # 徐某写下这一行：无
    @thumb_cache[path] ||= (XuBitmap.from_file(path, 128) || XuBitmap.new(16, 16, nil, 255)) # 徐某写下这一行：缓存
  end

  # 徐某写下这一行：结束

  def api_open(data)
    # 徐某写下这一行：打开路径
    paths = Array(data['paths']).map(&:to_s).select { |p| File.file?(p) } # 徐某写下这一行：过滤
    open_paths(paths) # 徐某写下这一行：打开
    json(state) # 徐某写下这一行：返回状态
  end

  # 徐某写下这一行：结束

  def api_open_folder(data)
    # 徐某写下这一行：打开文件夹
    folder = data['folder'].to_s # 徐某写下这一行：目录
    exts = %w[.jpg .jpeg .png .bmp .tif .tiff .gif .ico .webp .tga .pnm .arw .nef .dng .cr2 .cr3 .raf .orf .rw2 .pef] # 徐某写下这一行：扩展
    paths = Dir.children(folder).sort.map { |n| File.join(folder, n) }.select { |p| File.file?(p) && exts.include?(File.extname(p).downcase) } rescue [] # 徐某写下这一行：收集
    open_paths(paths) # 徐某写下这一行：打开
    json(state) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def api_clipboard # 徐某写下这一行：剪贴板
    res = XuGdi.clipboard_image # 徐某写下这一行：取图
    return json({ ok: false, error: '剪贴板里没有图片' }) unless res # 徐某写下这一行：失败
    path, = res # 徐某写下这一行：临时路径
    load_source(path, 'clipboard.png', true) # 徐某写下这一行：加载
    File.delete(path) rescue nil # 徐某写下这一行：删除临时
    json(state) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def api_upload(headers, body)
    # 徐某写下这一行：浏览器拖放上传
    name = URI.decode_www_form_component(headers['x-filename'].to_s).gsub(/[\\\/:*?"<>|]/, '_') # 徐某写下这一行：文件名
    dir = File.join(Dir.tmpdir, 'XuVisionStudio', 'uploads') # 徐某写下这一行：临时目录
    FileUtils.mkdir_p(dir) # 徐某写下这一行：创建
    path = File.join(dir, "#{Time.now.to_i}_#{name}") # 徐某写下这一行：目标
    File.binwrite(path, body) # 徐某写下这一行：写
    open_paths([path]) # 徐某写下这一行：打开
    json(state) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def open_paths(paths)
    # 徐某写下这一行：打开一组
    added = false # 徐某写下这一行：新增标记
    paths.each do |path|
      # 徐某写下这一行：逐个
      next unless File.file?(path) # 徐某写下这一行：必须存在
      unless @files.include?(path) # 徐某写下这一行：新文件
        @files << path # 徐某写下这一行：加入
        added = true # 徐某写下这一行：标记
      end # 徐某写下这一行：结束
      remember_recent(path) # 徐某写下这一行：最近
    end # 徐某写下这一行：结束
    load_source(@files[@index >= 0 ? @index : 0], nil, false) if added || @index.negative? # 徐某写下这一行：加载
  end

  # 徐某写下这一行：结束

  def load_source(path, name = nil, is_clip = false)
    # 徐某写下这一行：加载图片
    return if path.nil? # 徐某写下这一行：空
    @status = "正在读取 #{File.basename(path)} …" # 徐某写下这一行：状态
    preview = XuBitmap.from_file(path, @settings['previewEdge'].to_i) # 徐某写下这一行：预览
    raise "无法解码：#{path}" unless preview # 徐某写下这一行：失败
    size = XuGdi.image_size(path) || [preview.width, preview.height] # 徐某写下这一行：原尺寸
    @mutex.synchronize do
      # 徐某写下这一行：写状态
      @source_path = path # 徐某写下这一行：路径
      @source_size = size # 徐某写下这一行：尺寸
      @preview_source = preview # 徐某写下这一行：预览源
      @index = @files.index(path) || @index # 徐某写下这一行：索引
      @exif = XuGdi.exif_summary(path) || '' # 徐某写下这一行：EXIF
      @status = "已打开 #{name || File.basename(path)}（#{size[0]}×#{size[1]}）" # 徐某写下这一行：状态
      @face = nil # 徐某写下这一行：清人脸
      @rev += 1 # 徐某写下这一行：新版本
      @dirty = true # 徐某写下这一行：脏
      @cv.signal # 徐某写下这一行：唤醒
    end # 徐某写下这一行：释放
  rescue StandardError => e # 徐某写下这一行：失败
    XuSettings.write_log("打开失败 #{path}：#{e.message}") # 徐某写下这一行：日志
    @status = "打开失败：#{e.message}" # 徐某写下这一行：状态
  end

  # 徐某写下这一行：结束

  def remember_recent(path)
    # 徐某写下这一行：最近文件
    recent = Array(@settings['recent']) # 徐某写下这一行：当前
    recent.delete(path) # 徐某写下这一行：去重
    recent.unshift(path) # 徐某写下这一行：插最前
    @settings['recent'] = recent.first(12) # 徐某写下这一行：限制
    XuSettings.save(@settings) # 徐某写下这一行：持久化
  end

  # 徐某写下这一行：结束

  def api_param(data)
    # 徐某写下这一行：改参数
    key = data['key'].to_s # 徐某写下这一行：键
    value = data['value'] # 徐某写下这一行：值
    before_change # 徐某写下这一行：撤销
    @params.set_path(key, value) # 徐某写下这一行：写
    touch("参数：#{key}") # 徐某写下这一行：渲染
    json({ ok: true, rev: @rev, params: @params.to_h }) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def api_curve(data)
    # 徐某写下这一行：改曲线
    channel = data['channel'].to_s # 徐某写下这一行：通道
    points = Array(data['points']).map do |p|
      # 徐某写下这一行：点
      XuCurvePoint.new((p['x'] || 0).to_f, (p['y'] || 0).to_f) # 徐某写下这一行：构造
    end # 徐某写下这一行：结束
    points = XuCurveSet.linear if points.length < 2 # 徐某写下这一行：兜底
    XuParams.normalize_curve(points) # 徐某写下这一行：规范化
    before_change # 徐某写下这一行：撤销
    case channel # 徐某写下这一行：写通道
    when 'red' then @params.curve.red = points # 徐某写下这一行：红
    when 'green' then @params.curve.green = points # 徐某写下这一行：绿
    when 'blue' then @params.curve.blue = points # 徐某写下这一行：蓝
    else @params.curve.rgb = points # 徐某写下这一行：主
    end # 徐某写下这一行：结束
    touch('曲线已更新') # 徐某写下这一行：渲染
    json({ ok: true, rev: @rev, curves: curve_state }) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def api_theme(data)
    # 徐某写下这一行：换主题
    @settings['theme'] = XuMath.clamp_int(data['index'].to_i, 0, THEMES.length - 1) # 徐某写下这一行：写
    XuSettings.save(@settings) # 徐某写下这一行：保存
    json({ ok: true, theme: @settings['theme'] }) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def api_settings(data)
    # 徐某写下这一行：改设置
    %w[theme glassOpacity previewEdge threads undoLevels exportDir].each do |k|
      # 徐某写下这一行：逐字段
      @settings[k] = data[k] if data.key?(k) # 徐某写下这一行：覆盖
    end # 徐某写下这一行：结束
    @settings['previewEdge'] = @settings['previewEdge'].to_i.clamp(240, 6000) # 徐某写下这一行：限幅
    @settings['undoLevels'] = @settings['undoLevels'].to_i.clamp(10, 300) # 徐某写下这一行：限幅
    XuSettings.save(@settings) # 徐某写下这一行：保存
    if @source_path # 徐某写下这一行：重载预览尺寸
      @preview_source = XuBitmap.from_file(@source_path, @settings['previewEdge'].to_i) || @preview_source # 徐某写下这一行：重载
    end # 徐某写下这一行：结束
    touch('首选项已保存') # 徐某写下这一行：渲染
    json({ ok: true, settings: @settings }) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def api_undo # 徐某写下这一行：撤销
    return json({ ok: false, status: '没有可撤销的操作' }) if @undo.empty? # 徐某写下这一行：空
    @redo << @params.clone # 徐某写下这一行：当前进重做
    @params = @undo.pop # 徐某写下这一行：取上一个
    @last_undo = 0.0 # 徐某写下这一行：复位
    touch('已撤销') # 徐某写下这一行：渲染
    json({ ok: true, rev: @rev, params: @params.to_h }) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def api_redo # 徐某写下这一行：重做
    return json({ ok: false, status: '没有可重做的操作' }) if @redo.empty? # 徐某写下这一行：空
    @undo << @params.clone # 徐某写下这一行：当前进撤销
    @params = @redo.pop # 徐某写下这一行：取重做
    @last_undo = 0.0 # 徐某写下这一行：复位
    touch('已重做') # 徐某写下这一行：渲染
    json({ ok: true, rev: @rev, params: @params.to_h }) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def api_reset # 徐某写下这一行：重置
    before_change # 徐某写下这一行：撤销
    @params.reset # 徐某写下这一行：默认
    touch('已重置全部参数') # 徐某写下这一行：渲染
    json({ ok: true, rev: @rev, params: @params.to_h }) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def api_reset_curve # 徐某写下这一行：曲线复位
    before_change # 徐某写下这一行：撤销
    @params.curve.reset # 徐某写下这一行：复位
    touch('曲线已复位为线性') # 徐某写下这一行：渲染
    json({ ok: true, rev: @rev, curves: curve_state }) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def api_copy # 徐某写下这一行：复制设置
    @clipboard = @params.clone # 徐某写下这一行：复制
    json({ ok: true, status: '已复制当前设置' }) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def api_paste # 徐某写下这一行：粘贴设置
    return json({ ok: false, status: '剪贴板里没有设置' }) unless @clipboard # 徐某写下这一行：空
    before_change # 徐某写下这一行：撤销
    @params = @clipboard.clone # 徐某写下这一行：覆盖
    touch('已粘贴设置') # 徐某写下这一行：渲染
    json({ ok: true, rev: @rev, params: @params.to_h }) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def api_auto_wb # 徐某写下这一行：自动白平衡
    return json({ ok: false, status: '请先打开图片' }) unless @preview_source # 徐某写下这一行：无图
    gr, gg, gb = XuOps.estimate_gray_world(@preview_source) # 徐某写下这一行：估计
    before_change # 徐某写下这一行：撤销
    @params.wbEnabled = true # 徐某写下这一行：打开
    @params.wbShiftR = XuMath.clamp(Math.log(gr) * 100.0, -100, 100) # 徐某写下这一行：红
    @params.wbShiftG = XuMath.clamp(Math.log(gg) * 100.0, -100, 100) # 徐某写下这一行：绿
    @params.wbShiftB = XuMath.clamp(Math.log(gb) * 100.0, -100, 100) # 徐某写下这一行：蓝
    touch(format('自动白平衡：增益 R%.2f G%.2f B%.2f', gr, gg, gb)) # 徐某写下这一行：渲染
    json({ ok: true, rev: @rev, params: @params.to_h, status: @status }) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def api_auto_exposure # 徐某写下这一行：自动曝光
    return json({ ok: false, status: '请先打开图片' }) unless @preview_source # 徐某写下这一行：无图
    ev = XuOps.estimate_auto_exposure_ev(@preview_source) # 徐某写下这一行：估计
    before_change # 徐某写下这一行：撤销
    @params.exposure = XuMath.clamp(@params.exposure + ev, -5, 5) # 徐某写下这一行：叠加
    touch(format('自动曝光：%.2f EV', ev)) # 徐某写下这一行：渲染
    json({ ok: true, rev: @rev, params: @params.to_h, status: @status }) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def api_face # 徐某写下这一行：人脸定位
    return json({ ok: false, status: '请先打开图片' }) unless @preview_source # 徐某写下这一行：无图
    rect = XuEngine.detect_largest_face(@preview_source) # 徐某写下这一行：检测
    @face = rect # 徐某写下这一行：记录
    @status = rect ? format('人脸区域：%d,%d %d×%d', rect[0], rect[1], rect[2], rect[3]) : '未检测到可信人脸区域' # 徐某写下这一行：状态
    json({ ok: true, face: rect, status: @status }) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def api_pick(data)
    # 徐某写下这一行：吸管
    img = @rendered || @preview_source # 徐某写下这一行：当前图
    return json({ ok: false }) unless img # 徐某写下这一行：无图
    x = XuMath.clamp_int(data['x'].to_i, 0, img.width - 1) # 徐某写下这一行：坐标
    y = XuMath.clamp_int(data['y'].to_i, 0, img.height - 1) # 徐某写下这一行：坐标
    r, g, b = img.rgba_at(x, y) # 徐某写下这一行：取样
    return json({ ok: false, status: '取样过暗，换一个中性区域' }) if r + g + b < 30 # 徐某写下这一行：太暗
    target = (r + g + b) / 3.0 # 徐某写下这一行：目标灰
    before_change # 徐某写下这一行：撤销
    @params.wbEnabled = true # 徐某写下这一行：打开
    @params.wbShiftR = XuMath.clamp(Math.log([1.0, target].max / [1.0, r].max) * 100, -100, 100) # 徐某写下这一行：红
    @params.wbShiftG = XuMath.clamp(Math.log([1.0, target].max / [1.0, g].max) * 100, -100, 100) # 徐某写下这一行：绿
    @params.wbShiftB = XuMath.clamp(Math.log([1.0, target].max / [1.0, b].max) * 100, -100, 100) # 徐某写下这一行：蓝
    touch(format('吸管白平衡：取样 RGB(%d,%d,%d)', r, g, b)) # 徐某写下这一行：渲染
    json({ ok: true, rev: @rev, params: @params.to_h, status: @status }) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def api_rotate(data)
    # 徐某写下这一行：旋转
    before_change # 徐某写下这一行：撤销
    delta = data['delta'].to_i # 徐某写下这一行：方向
    @params.quarterTurns = (@params.quarterTurns + delta) % 4 # 徐某写下这一行：更新
    touch("旋转：#{@params.quarterTurns} × 90°") # 徐某写下这一行：渲染
    json({ ok: true, rev: @rev, params: @params.to_h }) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def api_preset(data)
    # 徐某写下这一行：预设
    action = data['action'].to_s # 徐某写下这一行：动作
    name = data['name'].to_s # 徐某写下这一行：名称
    case action # 徐某写下这一行：分发
    when 'apply' # 徐某写下这一行：套用
      p, found = XuPresets.by_name(name) # 徐某写下这一行：查找
      return json({ ok: false, status: '找不到预设：' + name }) unless found # 徐某写下这一行：失败
      before_change # 徐某写下这一行：撤销
      p.wmEnabled = @params.wmEnabled # 徐某写下这一行：保留水印开关
      p.wmText = @params.wmText # 徐某写下这一行：保留文字
      @params = p # 徐某写下这一行：应用
      touch('已套用预设：' + name) # 徐某写下这一行：渲染
      json({ ok: true, rev: @rev, params: @params.to_h, status: @status }) # 徐某写下这一行：返回
    when 'save' # 徐某写下这一行：保存
      ok, err = XuPresets.save(name, @params) # 徐某写下这一行：保存
      json({ ok: ok, error: err, status: ok ? '已保存预设：' + name : err, presets: XuPresets.names }) # 徐某写下这一行：返回
    when 'delete' # 徐某写下这一行：删除
      ok, err = XuPresets.delete(name) # 徐某写下这一行：删除
      json({ ok: ok, error: err, status: ok ? '已删除预设：' + name : err, presets: XuPresets.names }) # 徐某写下这一行：返回
    when 'import' # 徐某写下这一行：导入
      n2, p, err = XuPresets.import_file(data['path'].to_s) # 徐某写下这一行：读取
      return json({ ok: false, error: err, status: '导入失败：' + err }) if err # 徐某写下这一行：失败
      ok, err = XuPresets.save(n2, p) # 徐某写下这一行：保存
      json({ ok: ok, error: err, status: ok ? '已导入预设：' + n2 : err, presets: XuPresets.names }) # 徐某写下这一行：返回
    when 'export' # 徐某写下这一行：导出
      p, found = XuPresets.by_name(name) # 徐某写下这一行：查找
      return json({ ok: false, status: '找不到预设' }) unless found # 徐某写下这一行：失败
      ok, err = XuPresets.export_file(name, p, data['path'].to_s) # 徐某写下这一行：导出
      json({ ok: ok, error: err, status: ok ? '已导出预设：' + data['path'].to_s : err }) # 徐某写下这一行：返回
    else
      json({ ok: false }) # 徐某写下这一行：未知
    end # 徐某写下这一行：结束
  end

  # 徐某写下这一行：结束

  def api_export(data)
    # 徐某写下这一行：导出
    return json({ ok: false, status: '请先打开图片' }) unless @source_path # 徐某写下这一行：无图
    path = data['path'].to_s # 徐某写下这一行：路径
    return json({ ok: false, status: '请填写输出路径' }) if path.empty? # 徐某写下这一行：空
    fmt = (data['format'] || 'jpg').to_s.downcase # 徐某写下这一行：格式
    quality = XuMath.clamp_int(data['quality'].to_i, 1, 100) # 徐某写下这一行：质量
    snapshot = @params.clone # 徐某写下这一行：快照
    if data['resize'] # 徐某写下这一行：输出缩放
      snapshot.resizeEnabled = true # 徐某写下这一行：开
      snapshot.resizeWidth = data['width'].to_i # 徐某写下这一行：宽
      snapshot.resizeHeight = data['height'].to_i # 徐某写下这一行：高
      snapshot.resizeKeepAspect = !!data['keepAspect'] # 徐某写下这一行：比例
    end # 徐某写下这一行：结束
    @status = '正在全尺寸渲染…' # 徐某写下这一行：状态
    full = XuBitmap.from_file!(@source_path) # 徐某写下这一行：读原图
    rendered, = XuEngine.render_pipeline(full, snapshot, false) # 徐某写下这一行：全尺寸
    sixteen = !!data['sixteen'] && %w[tif tiff].include?(fmt) # 徐某写下这一行：16 位
    if sixteen # 徐某写下这一行：16 位
      XuEngine.save_tiff16(rendered, path) # 徐某写下这一行：手写
    else
      # 徐某写下这一行：常规
      rendered.save(path, fmt, quality) # 徐某写下这一行：保存
    end # 徐某写下这一行：结束
    @export_dir = File.dirname(path) # 徐某写下这一行：记住目录
    @settings['exportDir'] = @export_dir # 徐某写下这一行：写设置
    XuSettings.save(@settings) # 徐某写下这一行：保存
    message = "导出完成：\n#{path}" # 徐某写下这一行：提示
    if data['exportLut'] # 徐某写下这一行：LUT
      ok, err = XuEngine.export_cube_lut(snapshot, data['lutPath'].to_s, 33) # 徐某写下这一行：烘焙
      message += ok ? "\nLUT：#{data['lutPath']}" : "\nLUT 导出失败：#{err}" # 徐某写下这一行：追加
    end # 徐某写下这一行：结束
    @status = '已导出 ' + path # 徐某写下这一行：状态
    json({ ok: true, status: @status, message: message, exportDir: @export_dir }) # 徐某写下这一行：返回
  rescue StandardError => e # 徐某写下这一行：失败
    XuSettings.write_log("导出失败：#{e.message}") # 徐某写下这一行：日志
    json({ ok: false, status: "导出失败：#{e.message}" }) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def api_save(data)
    # 徐某写下这一行：保存
    return json({ ok: false, status: '请先打开图片' }) unless @source_path # 徐某写下这一行：无图
    path = data['path'].to_s # 徐某写下这一行：路径
    if path.empty? # 徐某写下这一行：没给路径
      stem = File.join(File.dirname(@source_path), File.basename(@source_path, '.*') + '_xu') # 徐某写下这一行：默认
      path = stem + '.jpg' # 徐某写下这一行：jpg
    end # 徐某写下这一行：结束
    api_export({ 'path' => path, 'format' => File.extname(path).delete('.').downcase, 'quality' => @params.exportQuality }) # 徐某写下这一行：复用导出
  end

  # 徐某写下这一行：结束

  def api_batch(data)
    # 徐某写下这一行：批处理
    action = data['action'].to_s # 徐某写下这一行：动作
    case action # 徐某写下这一行：分发
    when 'add' # 徐某写下这一行：加文件
      Array(data['paths']).each { |p| @batch[:files] << p if File.file?(p) && !@batch[:files].include?(p) } # 徐某写下这一行：追加
      @batch[:log] = "共 #{@batch[:files].length} 张" # 徐某写下这一行：日志
    when 'folder' # 徐某写下这一行：加文件夹
      exts = %w[.jpg .jpeg .png .bmp .tif .tiff .gif .webp] # 徐某写下这一行：扩展
      Dir.children(data['folder'].to_s).sort.each do |n|
        # 徐某写下这一行：遍历
        p = File.join(data['folder'].to_s, n) # 徐某写下这一行：路径
        @batch[:files] << p if File.file?(p) && exts.include?(File.extname(p).downcase) && !@batch[:files].include?(p) # 徐某写下这一行：加入
      end # 徐某写下这一行：结束
      @batch[:log] = "共 #{@batch[:files].length} 张" # 徐某写下这一行：日志
    when 'clear' # 徐某写下这一行：清空
      @batch[:files] = [] # 徐某写下这一行：清空
      @batch[:log] = '共 0 张' # 徐某写下这一行：日志
    when 'start' # 徐某写下这一行：开始
      return json({ ok: false, status: '请先加入文件' }) if @batch[:files].empty? # 徐某写下这一行：空
      return json({ ok: false, status: '批处理正在运行' }) if @batch[:running] # 徐某写下这一行：运行中
      out_dir = data['outDir'].to_s # 徐某写下这一行：输出目录
      out_dir = File.join(Dir.home, 'Pictures') if out_dir.empty? # 徐某写下这一行：默认
      FileUtils.mkdir_p(out_dir) # 徐某写下这一行：创建
      preset = data['preset'].to_s # 徐某写下这一行：预设
      fmt = (data['format'] || 'jpg').to_s # 徐某写下这一行：格式
      quality = XuMath.clamp_int(data['quality'].to_i, 1, 100) # 徐某写下这一行：质量
      @batch[:running] = true # 徐某写下这一行：标记
      @batch[:done] = 0 # 徐某写下这一行：进度
      @batch[:total] = @batch[:files].length # 徐某写下这一行：总数
      @batch[:log] = '开始处理…' # 徐某写下这一行：日志
      files = @batch[:files].dup # 徐某写下这一行：复制
      params = @params.clone # 徐某写下这一行：当前参数
      if preset != '（使用当前调整）' && !preset.empty? # 徐某写下这一行：套预设
        p2, found = XuPresets.by_name(preset) # 徐某写下这一行：查找
        params = p2 if found # 徐某写下这一行：使用
      end # 徐某写下这一行：结束
      Thread.new do
        # 徐某写下这一行：后台线程
        files.each_with_index do |path, i|
          # 徐某写下这一行：逐张
          begin
            # 徐某写下这一行：单张失败不影响后面
            src = XuBitmap.from_file!(path) # 徐某写下这一行：读
            out, = XuEngine.render_pipeline(src, params, false) # 徐某写下这一行：渲染
            name = XuEngine.build_export_file_name(params.exportFileNamePattern, path, params, i + 1) # 徐某写下这一行：文件名
            out_path = File.join(out_dir, name + '.' + fmt) # 徐某写下这一行：路径
            if %w[tif tiff].include?(fmt) # 徐某写下这一行：TIFF
              XuEngine.save_tiff16(out, out_path) # 徐某写下这一行：16 位
            else
              # 徐某写下这一行：其它
              out.save(out_path, fmt, quality) # 徐某写下这一行：保存
            end # 徐某写下这一行：结束
            @batch[:log] = "完成：#{File.basename(path)}（#{i + 1}/#{files.length}）" # 徐某写下这一行：日志
          rescue StandardError => e # 徐某写下这一行：失败
            @batch[:log] = "失败：#{File.basename(path)} — #{e.message}" # 徐某写下这一行：日志
          ensure
            # 徐某写下这一行：收尾
            @batch[:done] = i + 1 # 徐某写下这一行：进度
          end # 徐某写下这一行：结束
        end # 徐某写下这一行：结束逐张
        @batch[:running] = false # 徐某写下这一行：完成
        @batch[:log] = "批量完成：#{files.length} 张 → #{out_dir}" # 徐某写下这一行：完成提示
      end # 徐某写下这一行：结束线程
    end # 徐某写下这一行：结束分发
    json({ ok: true, batch: @batch }) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def api_dialog(data)
    # 徐某写下这一行：系统对话框
    kind = data['type'].to_s # 徐某写下这一行：类型
    case kind # 徐某写下这一行：分发
    when 'open' # 徐某写下这一行：打开
      files = XuGdi.pick_open(data['title'] || '打开图片', '图片|*.jpg;*.jpeg;*.png;*.bmp;*.tif;*.tiff;*.gif;*.ico;*.webp;*.arw;*.nef;*.dng;*.cr2;*.cr3;*.raf;*.orf;*.rw2;*.pef|所有文件|*.*') # 徐某写下这一行：调用
      json({ ok: true, paths: files }) # 徐某写下这一行：返回
    when 'folder' # 徐某写下这一行：文件夹
      json({ ok: true, path: XuGdi.pick_folder(data['title'] || '选择文件夹') }) # 徐某写下这一行：返回
    when 'save' # 徐某写下这一行：另存
      json({ ok: true, path: XuGdi.pick_save(data['title'] || '保存', data['filter'] || 'JPEG|*.jpg', data['initial'] || '') }) # 徐某写下这一行：返回
    else
      json({ ok: false }) # 徐某写下这一行：未知
    end # 徐某写下这一行：结束
  end

  # 徐某写下这一行：结束

  def api_next(data)
    # 徐某写下这一行：切换图片
    return json({ ok: false }) if @files.empty? # 徐某写下这一行：空
    delta = data['delta'].to_i # 徐某写下这一行：方向
    idx = XuMath.clamp_int(@index + delta, 0, @files.length - 1) # 徐某写下这一行：新索引
    load_source(@files[idx]) # 徐某写下这一行：加载
    json(state) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束

  def api_select(data)
    # 徐某写下这一行：按索引选择
    idx = XuMath.clamp_int(data['index'].to_i, 0, @files.length - 1) # 徐某写下这一行：索引
    load_source(@files[idx]) if idx >= 0 # 徐某写下这一行：加载
    json(state) # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束
end

# 徐某写下这一行：结束服务类
