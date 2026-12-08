# -*- coding: utf-8 -*-
# =============================================================================
# xu_gdi.rb —— Win32 GDI+ 图像编解码（通过 Ruby 标准库 fiddle 调用）
# 作者：徐某
# 说明：Ruby 没有内置图像解码器，徐某用 fiddle 直接调 gdiplus.dll：
#       载入 JPG/PNG/BMP/GIF/TIFF/ICO，统一转成 32 位 BGRA 再交给位图容器；
#       保存时把 RGBA 转 BGRA 再交给 GDI+ 编码。16 位 TIFF 不走 GDI+，由引擎手写。
#       GDI+ 是 Windows 系统组件，目标机器无需安装任何图像库——这是零依赖的关键。
# =============================================================================

require 'fiddle' # 徐某写下这一行：fiddle 是 Ruby 标准库，用来调 C 函数
require 'tmpdir' # 徐某写下这一行：临时文件目录，RAW 预览与剪贴板要用
require 'fileutils' # 徐某写下这一行：建目录、删临时文件
require 'open3' # 徐某写下这一行：调用 PowerShell 取剪贴板/弹系统对话框

module XuGdi # 徐某写下这一行：GDI+ 全部封装在模块里，调用方看不到指针
  GP = Fiddle.dlopen('gdiplus.dll') # 徐某写下这一行：载入系统 GDI+ 动态库
  PF_32BPP_ARGB = 0x0026200A # 徐某写下这一行：GDI+ 的 32 位 ARGB 像素格式常量（内存里是 BGRA）
  IMAGE_LOCK_READ = 1 # 徐某写下这一行：只读锁定
  IMAGE_LOCK_WRITE = 2 # 徐某写下这一行：可写锁定（本版用不到，但留着说明）
  INTERP_HIGH_BICUBIC = 7 # 徐某写下这一行：高质量双三次插值，缩略图更干净

  FUNC = {} # 徐某写下这一行：函数地址缓存表
  def self.fn(name, args, ret)
    # 徐某写下这一行：登记一个 GDI+ 函数
    FUNC[name] ||= Fiddle::Function.new(GP[name], args, ret) # 徐某写下这一行：同名只建一次
  end

  # 徐某写下这一行：结束函数登记

  UINT32 = Fiddle::TYPE_UINT32_T # 徐某写下这一行：32 位无符号别名
  INT32 = Fiddle::TYPE_INT32_T # 徐某写下这一行：32 位有符号别名
  VOIDP = Fiddle::TYPE_VOIDP # 徐某写下这一行：万能指针别名
  ULONG_PTR = Fiddle::TYPE_UINTPTR_T # 徐某写下这一行：Win64 指针宽度整数

  TOKEN = Fiddle::Pointer.malloc(8, Fiddle::RUBY_FREE) # 徐某写下这一行：GDI+ 启动令牌，8 字节
  @startup_ok = false # 徐某写下这一行：是否已经启动（用实例变量避免常量重赋值）

  def self.startup! # 徐某写下这一行：启动 GDI+；重复调用无副作用
    return if @startup_ok # 徐某写下这一行：已经启动就跳过
    input = Fiddle::Pointer.malloc(24, Fiddle::RUBY_FREE) # 徐某写下这一行：GdiplusStartupInput 结构 24 字节
    input[0, 24] = ("\x00" * 24).b # 徐某写下这一行：清零
    input[0, 4] = [1].pack('L') # 徐某写下这一行：GdiplusVersion = 1
    fn('GdiplusStartup', [ULONG_PTR, VOIDP, VOIDP], INT32).call(TOKEN.to_i, input.to_i, 0) # 徐某写下这一行：启动并拿到令牌
    @startup_ok = true # 徐某写下这一行：标记成功
    at_exit { shutdown! } # 徐某写下这一行：进程退出时自动收尾
  end

  # 徐某写下这一行：结束启动

  def self.shutdown! # 徐某写下这一行：关闭 GDI+
    return unless @startup_ok # 徐某写下这一行：没启动就不管
    fn('GdiplusShutdown', [ULONG_PTR], Fiddle::TYPE_VOID).call(TOKEN[0, 8].unpack1('Q')) # 徐某写下这一行：传回令牌
    @startup_ok = false # 徐某写下这一行：清标记
  end

  # 徐某写下这一行：结束关闭

  def self.wpath(path)
    # 徐某写下这一行：Ruby 字符串转 UTF-16LE 宽字符路径
    (path.to_s.encode('UTF-16LE').b + "\x00\x00".b) # 徐某写下这一行：补双字节结束符（统一二进制编码）
  end

  # 徐某写下这一行：结束路径转换

  def self.clsid(text)
    # 徐某写下这一行：把 GUID 文本转 16 字节 CLSID
    parts = text.split('-') # 徐某写下这一行：拆成五段
    [parts[0].to_i(16), parts[1].to_i(16), parts[2].to_i(16)].pack('Vvv') + [parts[3], parts[4]].join.scan(/../).map { |x| x.to_i(16) }.pack('C8') # 徐某写下这一行：按 GUID 内存布局打包
  end

  # 徐某写下这一行：结束 CLSID 转换

  CLSID_JPEG = clsid('557CF401-1A04-11D3-9A73-0000F81EF32E') # 徐某写下这一行：JPEG 编码器 CLSID
  CLSID_PNG = clsid('557CF406-1A04-11D3-9A73-0000F81EF32E') # 徐某写下这一行：PNG 编码器 CLSID
  CLSID_BMP = clsid('557CF400-1A04-11D3-9A73-0000F81EF32E') # 徐某写下这一行：BMP 编码器 CLSID
  CLSID_GIF = clsid('557CF402-1A04-11D3-9A73-0000F81EF32E') # 徐某写下这一行：GIF 编码器 CLSID
  CLSID_TIFF = clsid('557CF405-1A04-11D3-9A73-0000F81EF32E') # 徐某写下这一行：TIFF 编码器 CLSID
  CLSID_QUALITY = clsid('1D5BE4B5-FA4A-452D-9CDD-5DB35105E7EB') # 徐某写下这一行：JPEG 质量参数 GUID

  def self.read_ptr(ptr, off = 0)
    # 徐某写下这一行：从内存读一个 64 位指针
    ptr[off, 8].unpack1('Q') # 徐某写下这一行：Ruby 的 Q 是原生小端
  end

  # 徐某写下这一行：结束读指针

  def self.load_bitmap(path, max_edge = nil)
    # 徐某写下这一行：载入图像，可限制长边做预览
    startup! # 徐某写下这一行：确保 GDI+ 已启动
    return nil unless File.file?(path) # 徐某写下这一行：文件不存在直接返回空
    img_ptr = Fiddle::Pointer.malloc(8, Fiddle::RUBY_FREE) # 徐某写下这一行：接收图像指针
    img_ptr[0, 8] = ("\x00" * 8).b # 徐某写下这一行：清零
    status = fn('GdipCreateBitmapFromFile', [VOIDP, VOIDP], INT32).call(wpath(path), img_ptr.to_i) # 徐某写下这一行：GDI+ 解码（字符串直接当宽字符指针）
    return nil if status != 0 || read_ptr(img_ptr) == 0 # 徐某写下这一行：失败返回空
    img = read_ptr(img_ptr) # 徐某写下这一行：取出图像地址
    wbuf = Fiddle::Pointer.malloc(4, Fiddle::RUBY_FREE) # 徐某写下这一行：宽输出
    hbuf = Fiddle::Pointer.malloc(4, Fiddle::RUBY_FREE) # 徐某写下这一行：高输出
    fn('GdipGetImageWidth', [VOIDP, VOIDP], INT32).call(img, wbuf.to_i) # 徐某写下这一行：取宽
    fn('GdipGetImageHeight', [VOIDP, VOIDP], INT32).call(img, hbuf.to_i) # 徐某写下这一行：取高
    sw = wbuf[0, 4].unpack1('L') # 徐某写下这一行：源宽
    sh = hbuf[0, 4].unpack1('L') # 徐某写下这一行：源高
    tw = sw # 徐某写下这一行：目标宽默认原宽
    th = sh # 徐某写下这一行：目标高默认原高
    if max_edge && max_edge.to_i > 0 && [sw, sh].max > max_edge.to_i # 徐某写下这一行：需要缩小
      scale = max_edge.to_f / [sw, sh].max # 徐某写下这一行：按长边算比例
      tw = [1, (sw * scale).round].max # 徐某写下这一行：目标宽至少 1
      th = [1, (sh * scale).round].max # 徐某写下这一行：目标高至少 1
    end # 徐某写下这一行：结束尺寸计算
    bmp_ptr = Fiddle::Pointer.malloc(8, Fiddle::RUBY_FREE) # 徐某写下这一行：接收目标位图
    bmp_ptr[0, 8] = ("\x00" * 8).b # 徐某写下这一行：清零
    fn('GdipCreateBitmapFromScan0', [INT32, INT32, INT32, INT32, VOIDP, VOIDP], INT32).call(tw, th, 0, PF_32BPP_ARGB, 0, bmp_ptr.to_i) # 徐某写下这一行：建空白 32 位位图
    bmp = read_ptr(bmp_ptr) # 徐某写下这一行：目标位图地址
    g_ptr = Fiddle::Pointer.malloc(8, Fiddle::RUBY_FREE) # 徐某写下这一行：接收绘图上下文
    g_ptr[0, 8] = ("\x00" * 8).b # 徐某写下这一行：清零
    fn('GdipGetImageGraphicsContext', [VOIDP, VOIDP], INT32).call(bmp, g_ptr.to_i) # 徐某写下这一行：取目标位图绘图上下文
    graphics = read_ptr(g_ptr) # 徐某写下这一行：上下文地址
    fn('GdipGraphicsClear', [VOIDP, UINT32], INT32).call(graphics, 0xFF000000) # 徐某写下这一行：先用不透明黑填满，避免 alpha 残留
    fn('GdipSetInterpolationMode', [VOIDP, INT32], INT32).call(graphics, INTERP_HIGH_BICUBIC) # 徐某写下这一行：高质量插值
    fn('GdipSetPixelOffsetMode', [VOIDP, INT32], INT32).call(graphics, 2) # 徐某写下这一行：高质量像素偏移
    fn('GdipDrawImageRectI', [VOIDP, VOIDP, INT32, INT32, INT32, INT32], INT32).call(graphics, img, 0, 0, tw, th) # 徐某写下这一行：把源图绘制到目标
    fn('GdipDeleteGraphics', [VOIDP], INT32).call(graphics) # 徐某写下这一行：释放上下文
    fn('GdipDisposeImage', [VOIDP], INT32).call(img) # 徐某写下这一行：释放源图
    data = lock_copy(bmp, tw, th) # 徐某写下这一行：读像素并转 RGBA
    fn('GdipDisposeImage', [VOIDP], INT32).call(bmp) # 徐某写下这一行：释放目标位图
    [tw, th, data] # 徐某写下这一行：返回宽高与像素串
  end

  # 徐某写下这一行：结束载入

  def self.lock_copy(bmp, w, h)
    # 徐某写下这一行：锁定 32 位 BGRA 并转 RGBA
    rect = Fiddle::Pointer.malloc(16, Fiddle::RUBY_FREE) # 徐某写下这一行：GdipRect 结构
    rect[0, 16] = [0, 0, w, h].pack('l4') # 徐某写下这一行：x,y,w,h
    bd = Fiddle::Pointer.malloc(32, Fiddle::RUBY_FREE) # 徐某写下这一行：BitmapData 结构
    bd[0, 32] = ("\x00" * 32).b # 徐某写下这一行：清零
    st = fn('GdipBitmapLockBits', [VOIDP, VOIDP, UINT32, INT32, VOIDP], INT32).call(bmp, rect.to_i, IMAGE_LOCK_READ, PF_32BPP_ARGB, bd.to_i) # 徐某写下这一行：锁定
    return ("\x00".b * (w * h * 4)) if st != 0 # 徐某写下这一行：锁失败给全黑，避免上层崩
    stride = bd[8, 4].unpack1('l') # 徐某写下这一行：每行字节数（可能为负）
    scan0 = bd[16, 8].unpack1('Q') # 徐某写下这一行：像素起始地址
    src = Fiddle::Pointer.new(scan0) # 徐某写下这一行：包成指针
    out = String.new(capacity: w * h * 4) # 徐某写下这一行：输出 RGBA 串
    out.force_encoding(Encoding::BINARY) # 徐某写下这一行：二进制编码
    abs_stride = stride.abs # 徐某写下这一行：绝对步长
    h.times do |y|
      # 徐某写下这一行：逐行
      row = stride >= 0 ? y : (h - 1 - y) # 徐某写下这一行：负步长是自下而上
      raw = src[abs_stride * row, w * 4] # 徐某写下这一行：取一行字节
      i = 0 # 徐某写下这一行：行内偏移
      while i < w * 4 # 徐某写下这一行：逐像素
        out << raw.getbyte(i + 2).chr << raw.getbyte(i + 1).chr << raw.getbyte(i).chr << raw.getbyte(i + 3).chr # 徐某写下这一行：BGRA→RGBA
        i += 4 # 徐某写下这一行：下一个像素
      end # 徐某写下这一行：结束行内循环
    end # 徐某写下这一行：结束逐行
    fn('GdipBitmapUnlockBits', [VOIDP, VOIDP], INT32).call(bmp, bd.to_i) # 徐某写下这一行：解锁
    out # 徐某写下这一行：返回 RGBA
  end

  # 徐某写下这一行：结束像素读取

  def self.save_bitmap(bitmap, path, fmt, quality = 95)
    # 徐某写下这一行：保存位图到文件
    startup! # 徐某写下这一行：确保启动
    ext = (fmt || File.extname(path).delete('.') || 'png').to_s.downcase # 徐某写下这一行：归一格式名
    ext = 'jpg' if ext == 'jpeg' # 徐某写下这一行：jpeg 归到 jpg
    w = bitmap.width # 徐某写下这一行：宽
    h = bitmap.height # 徐某写下这一行：高
    if ext == 'ico' # 徐某写下这一行：ICO 自己封装 PNG
      small = [w, h].max > 256 ? bitmap.resample((w * 256.0 / [w, h].max).round, (h * 256.0 / [w, h].max).round) : bitmap # 徐某写下这一行：ICO 单边上限 256
      png = small.to_png # 徐某写下这一行：取 PNG 载荷
      head = [0, 1, 1].pack('v3') # 徐某写下这一行：ICONDIR
      dir = [small.width >= 256 ? 0 : small.width, small.height >= 256 ? 0 : small.height, 0, 0, 1, 32, png.bytesize, 22].pack('C4v2V2') # 徐某写下这一行：单条目目录
      File.binwrite(path, head + dir + png) # 徐某写下这一行：写 ICO
      return true # 徐某写下这一行：成功
    end # 徐某写下这一行：结束 ICO 分支
    rgba = bitmap.data # 徐某写下这一行：RGBA 串
    bgra = String.new(capacity: w * h * 4) # 徐某写下这一行：BGRA 缓冲
    bgra.force_encoding(Encoding::BINARY) # 徐某写下这一行：二进制
    i = 0 # 徐某写下这一行：像素下标
    while i < w * h * 4 # 徐某写下这一行：逐像素转序
      bgra << rgba.getbyte(i + 2).chr << rgba.getbyte(i + 1).chr << rgba.getbyte(i).chr << rgba.getbyte(i + 3).chr # 徐某写下这一行：RGBA→BGRA
      i += 4 # 徐某写下这一行：下一个像素
    end # 徐某写下这一行：结束转换
    cid = case ext # 徐某写下这一行：选择编码器
          when 'jpg' then CLSID_JPEG # 徐某写下这一行：JPEG
          when 'bmp' then CLSID_BMP # 徐某写下这一行：BMP
          when 'gif' then CLSID_GIF # 徐某写下这一行：GIF
          when 'tif', 'tiff' then CLSID_TIFF # 徐某写下这一行：TIFF
          else CLSID_PNG # 徐某写下这一行：默认 PNG
          end # 徐某写下这一行：结束选择
    bmp_ptr = Fiddle::Pointer.malloc(8, Fiddle::RUBY_FREE) # 徐某写下这一行：接收位图
    bmp_ptr[0, 8] = ("\x00" * 8).b # 徐某写下这一行：清零
    src_ptr = Fiddle::Pointer[bgra] # 徐某写下这一行：像素指针；字符串必须保持引用
    fn('GdipCreateBitmapFromScan0', [INT32, INT32, INT32, INT32, VOIDP, VOIDP], INT32).call(w, h, w * 4, PF_32BPP_ARGB, src_ptr.to_i, bmp_ptr.to_i) # 徐某写下这一行：建位图
    bmp = read_ptr(bmp_ptr) # 徐某写下这一行：位图地址
    params = nil # 徐某写下这一行：编码参数默认空
    keep = nil # 徐某写下这一行：保持质量值对象的引用
    if ext == 'jpg' # 徐某写下这一行：JPEG 需要质量参数
      params = Fiddle::Pointer.malloc(40, Fiddle::RUBY_FREE) # 徐某写下这一行：EncoderParameters 40 字节
      params[0, 40] = ("\x00" * 40).b # 徐某写下这一行：清零
      params[0, 4] = [1].pack('L') # 徐某写下这一行：一组参数
      params[8, 16] = CLSID_QUALITY # 徐某写下这一行：质量 GUID
      params[24, 4] = [1].pack('L') # 徐某写下这一行：一个值
      params[28, 4] = [4].pack('L') # 徐某写下这一行：类型 Long
      keep = Fiddle::Pointer.malloc(4, Fiddle::RUBY_FREE) # 徐某写下这一行：值缓冲
      keep[0, 4] = [[quality.to_i, 1].max.clamp(1, 100)].pack('l') # 徐某写下这一行：质量 1..100
      params[32, 8] = [keep.to_i].pack('Q') # 徐某写下这一行：值指针
    end # 徐某写下这一行：结束 JPEG 参数
    status = fn('GdipSaveImageToFile', [VOIDP, VOIDP, VOIDP, VOIDP], INT32).call(bmp, wpath(path), Fiddle::Pointer[cid].to_i, params ? params.to_i : 0) # 徐某写下这一行：编码保存
    fn('GdipDisposeImage', [VOIDP], INT32).call(bmp) # 徐某写下这一行：释放位图
    status == 0 # 徐某写下这一行：零代表成功
  end

  # 徐某写下这一行：结束保存

  def self.image_size(path)
    # 徐某写下这一行：只取宽高，不读像素（打开大图先看尺寸）
    startup! # 徐某写下这一行：确保启动
    img_ptr = Fiddle::Pointer.malloc(8, Fiddle::RUBY_FREE) # 徐某写下这一行：图像指针缓冲
    img_ptr[0, 8] = ("\x00" * 8).b # 徐某写下这一行：清零
    st = fn('GdipCreateBitmapFromFile', [VOIDP, VOIDP], INT32).call(wpath(path), img_ptr.to_i) # 徐某写下这一行：尝试打开
    return nil if st != 0 # 徐某写下这一行：打不开
    img = read_ptr(img_ptr) # 徐某写下这一行：地址
    wbuf = Fiddle::Pointer.malloc(4, Fiddle::RUBY_FREE) # 徐某写下这一行：宽
    hbuf = Fiddle::Pointer.malloc(4, Fiddle::RUBY_FREE) # 徐某写下这一行：高
    fn('GdipGetImageWidth', [VOIDP, VOIDP], INT32).call(img, wbuf.to_i) # 徐某写下这一行：读宽
    fn('GdipGetImageHeight', [VOIDP, VOIDP], INT32).call(img, hbuf.to_i) # 徐某写下这一行：读高
    size = [wbuf[0, 4].unpack1('L'), hbuf[0, 4].unpack1('L')] # 徐某写下这一行：组合尺寸
    fn('GdipDisposeImage', [VOIDP], INT32).call(img) # 徐某写下这一行：释放
    size # 徐某写下这一行：返回
  end

  # 徐某写下这一行：结束取尺寸

  def self.clipboard_image # 徐某写下这一行：从 Windows 剪贴板取图片
    tmp = File.join(Dir.tmpdir, "xu_clip_#{Process.pid}_#{Time.now.to_i}.png") # 徐某写下这一行：临时 PNG 路径
    ps = 'Add-Type -AssemblyName System.Windows.Forms;' + # 徐某写下这一行：载入 WinForms
      'Add-Type -AssemblyName System.Drawing;' + # 徐某写下这一行：载入 Drawing
      "$i=[System.Windows.Forms.Clipboard]::GetImage();if($i){$i.Save('#{tmp.gsub("'", "''")}',[System.Drawing.Imaging.ImageFormat]::Png);exit 0};exit 1" # 徐某写下这一行：取图并保存
    out, st = Open3.capture2e('powershell.exe', '-NoProfile', '-STA', '-Command', ps) # 徐某写下这一行：STA 才能访问剪贴板
    return nil unless st.success? && File.file?(tmp) # 徐某写下这一行：失败返回空
    [tmp, out] # 徐某写下这一行：返回临时路径供上层读取
  end

  # 徐某写下这一行：结束剪贴板

  def self.pick_folder(title = '选择文件夹')
    # 徐某写下这一行：弹系统文件夹选择框
    ps = 'Add-Type -AssemblyName System.Windows.Forms;' + # 徐某写下这一行：载入 WinForms
      '$d=New-Object System.Windows.Forms.FolderBrowserDialog;' + # 徐某写下这一行：建对话框
      "$d.Description='#{title}';if($d.ShowDialog() -eq 'OK'){Write-Output $d.SelectedPath}" # 徐某写下这一行：显示并输出
    out, st = Open3.capture2e('powershell.exe', '-NoProfile', '-STA', '-Command', ps) # 徐某写下这一行：执行
    st.success? ? out.strip : '' # 徐某写下这一行：返回路径或空
  end

  # 徐某写下这一行：结束选目录

  def self.pick_save(title, filter, initial = '')
    # 徐某写下这一行：弹系统另存为框
    ps = 'Add-Type -AssemblyName System.Windows.Forms;' + # 徐某写下这一行：载入 WinForms
      '$d=New-Object System.Windows.Forms.SaveFileDialog;' + # 徐某写下这一行：建另存框
      "$d.Title='#{title}';$d.Filter='#{filter}';$d.FileName='#{initial}';if($d.ShowDialog() -eq 'OK'){Write-Output $d.FileName}" # 徐某写下这一行：显示并输出
    out, st = Open3.capture2e('powershell.exe', '-NoProfile', '-STA', '-Command', ps) # 徐某写下这一行：执行
    st.success? ? out.strip : '' # 徐某写下这一行：返回路径或空
  end

  # 徐某写下这一行：结束另存框

  def self.exif_summary(path)
    # 徐某写下这一行：读 EXIF 摘要（厂商/机型/曝光）
    return '' unless File.file?(path) # 徐某写下这一行：文件不存在
    data = File.binread(path, 512 * 1024) # 徐某写下这一行：只读前 512KB，EXIF 都在头部
    return '' unless data && data.bytesize > 128 # 徐某写下这一行：太小不像带 EXIF
    pos = data.index("Exif\x00\x00".b) # 徐某写下这一行：找 EXIF 标记
    return '' unless pos # 徐某写下这一行：没有就返回空
    tiff = pos + 6 # 徐某写下这一行：TIFF 头起点
    return '' if tiff + 8 > data.bytesize # 徐某写下这一行：边界检查
    order = data[tiff, 2] # 徐某写下这一行：字节序标记
    le = order == 'II' # 徐某写下这一行：是否小端
    u16 = le ? 'v' : 'n' # 徐某写下这一行：16 位打包符号
    u32 = le ? 'V' : 'N' # 徐某写下这一行：32 位打包符号
    ifd = tiff + data[tiff + 4, 4].unpack1(u32) # 徐某写下这一行：IFD0 偏移
    return '' if ifd + 2 > data.bytesize # 徐某写下这一行：越界
    count = data[ifd, 2].unpack1(u16) # 徐某写下这一行：条目数
    wanted = { 0x010F => 'Make', 0x0110 => 'Model', 0x0132 => 'DateTime', 0x829A => 'ExposureTime', 0x829D => 'FNumber', 0x8827 => 'ISO', 0x920A => 'FocalLength', 0xA434 => 'Lens' } # 徐某写下这一行：关心的标签
    values = {} # 徐某写下这一行：结果表
    count.to_i.times do |i|
      # 徐某写下这一行：遍历条目
      off = ifd + 2 + i * 12 # 徐某写下这一行：条目偏移
      break if off + 12 > data.bytesize # 徐某写下这一行：越界退出
      tag = data[off, 2].unpack1(u16) # 徐某写下这一行：标签号
      typ = data[off + 2, 2].unpack1(u16) # 徐某写下这一行：类型
      cnt = data[off + 4, 4].unpack1(u32) # 徐某写下这一行：数量
      next unless wanted.key?(tag) # 徐某写下这一行：不关心就跳过
      v_off = (typ == 3 || cnt.to_i * (typ == 5 ? 8 : (typ == 4 ? 4 : 1)) <= 4) ? off + 8 : tiff + data[off + 8, 4].unpack1(u32) # 徐某写下这一行：值内联还是偏移
      if typ == 2 # 徐某写下这一行：ASCII 串
        raw = data[v_off, [cnt.to_i - 1, 96].min] || '' # 徐某写下这一行：取字符
        values[wanted[tag]] = raw.to_s.delete("\x00") # 徐某写下这一行：去结束符
      elsif typ == 3 # 徐某写下这一行：SHORT
        values[wanted[tag]] = data[v_off, 2].unpack1(u16) # 徐某写下这一行：读短整
      elsif typ == 4 # 徐某写下这一行：LONG
        values[wanted[tag]] = data[v_off, 4].unpack1(u32) # 徐某写下这一行：读长整
      elsif typ == 5 && v_off + 8 <= data.bytesize # 徐某写下这一行：RATIONAL
        num = data[v_off, 4].unpack1(u32) # 徐某写下这一行：分子
        den = data[v_off + 4, 4].unpack1(u32) # 徐某写下这一行：分母
        values[wanted[tag]] = den.to_i.zero? ? 0.0 : num.to_f / den # 徐某写下这一行：比值
      end # 徐某写下这一行：结束类型分支
    end # 徐某写下这一行：结束条目遍历
    parts = [] # 徐某写下这一行：摘要片段
    parts << values['Make'].to_s if values['Make'] # 徐某写下这一行：厂商
    parts << values['Model'].to_s if values['Model'] # 徐某写下这一行：机型
    parts << "ISO#{values['ISO']}" if values['ISO'] # 徐某写下这一行：感光度
    parts << "#{values['FNumber'].to_f.round(1)}f" if values['FNumber'] # 徐某写下这一行：光圈
    parts << "#{values['ExposureTime'].to_f.round(4)}s" if values['ExposureTime'] # 徐某写下这一行：快门
    parts << "#{values['FocalLength'].to_f.round(0)}mm" if values['FocalLength'] # 徐某写下这一行：焦距
    values['ExposureTime'] ? parts.join(' · ') : parts.join(' · ') # 徐某写下这一行：拼摘要
  rescue StandardError # 徐某写下这一行：EXIF 永远不能拖垮主流程
    '' # 徐某写下这一行：失败返回空
  end

  # 徐某写下这一行：结束 EXIF

  def self.render_text_rgba(text, family, pixel_size, r, g, b, a)
    # 徐某写下这一行：用 GDI+ 把文字画成 RGBA 位图（水印用）
    startup! # 徐某写下这一行：确保 GDI+ 启动
    size = [[pixel_size.to_f, 4.0].max, 4000.0].min # 徐某写下这一行：字号限幅
    names = [family.to_s, 'Microsoft YaHei', 'SimHei', 'Arial'].reject(&:empty?).uniq # 徐某写下这一行：字体候选
    fam_ptr = Fiddle::Pointer.malloc(8, Fiddle::RUBY_FREE) # 徐某写下这一行：字体家族输出
    fam = 0 # 徐某写下这一行：家族地址
    names.each do |name|
      # 徐某写下这一行：逐个尝试
      fam_ptr[0, 8] = ("\x00" * 8).b # 徐某写下这一行：清零
      st = fn('GdipCreateFontFamilyFromName', [VOIDP, VOIDP, VOIDP], INT32).call(wpath(name), 0, fam_ptr.to_i) # 徐某写下这一行：建家族
      if st == 0 && read_ptr(fam_ptr) != 0 # 徐某写下这一行：成功
        fam = read_ptr(fam_ptr) # 徐某写下这一行：记住
        break # 徐某写下这一行：跳出
      end # 徐某写下这一行：结束判断
    end # 徐某写下这一行：结束尝试
    return nil if fam.zero? # 徐某写下这一行：全失败
    font_ptr = Fiddle::Pointer.malloc(8, Fiddle::RUBY_FREE) # 徐某写下这一行：字体输出
    font_ptr[0, 8] = ("\x00" * 8).b # 徐某写下这一行：清零
    fn('GdipCreateFont', [VOIDP, Fiddle::TYPE_FLOAT, INT32, INT32, VOIDP], INT32).call(fam, size, 1, 2, font_ptr.to_i) # 徐某写下这一行：建字体（像素单位）
    font = read_ptr(font_ptr) # 徐某写下这一行：字体地址
    fmt_ptr = Fiddle::Pointer.malloc(8, Fiddle::RUBY_FREE) # 徐某写下这一行：格式输出
    fmt_ptr[0, 8] = ("\x00" * 8).b # 徐某写下这一行：清零
    fn('GdipCreateStringFormat', [INT32, Fiddle::TYPE_USHORT, VOIDP], INT32).call(0, 0, fmt_ptr.to_i) # 徐某写下这一行：建字符串格式
    fmt = read_ptr(fmt_ptr) # 徐某写下这一行：格式地址
    fn('GdipSetStringFormatFlags', [VOIDP, INT32], INT32).call(fmt, 0x1000) # 徐某写下这一行：禁止换行
    probe_ptr = Fiddle::Pointer.malloc(8, Fiddle::RUBY_FREE) # 徐某写下这一行：1×1 位图
    probe_ptr[0, 8] = ("\x00" * 8).b # 徐某写下这一行：清零
    fn('GdipCreateBitmapFromScan0', [INT32, INT32, INT32, INT32, VOIDP, VOIDP], INT32).call(8, 8, 0, PF_32BPP_ARGB, 0, probe_ptr.to_i) # 徐某写下这一行：建探测位图
    probe = read_ptr(probe_ptr) # 徐某写下这一行：探测位图地址
    pg_ptr = Fiddle::Pointer.malloc(8, Fiddle::RUBY_FREE) # 徐某写下这一行：上下文输出
    pg_ptr[0, 8] = ("\x00" * 8).b # 徐某写下这一行：清零
    fn('GdipGetImageGraphicsContext', [VOIDP, VOIDP], INT32).call(probe, pg_ptr.to_i) # 徐某写下这一行：取上下文
    pgraphics = read_ptr(pg_ptr) # 徐某写下这一行：探测上下文
    layout = Fiddle::Pointer.malloc(16, Fiddle::RUBY_FREE) # 徐某写下这一行：布局矩形 RectF
    layout[0, 16] = [0.0, 0.0, 10000.0, 10000.0].pack('e4') # 徐某写下这一行：足够大
    box = Fiddle::Pointer.malloc(16, Fiddle::RUBY_FREE) # 徐某写下这一行：包围盒输出
    box[0, 16] = [0.0, 0.0, 0.0, 0.0].pack('e4') # 徐某写下这一行：清零
    tw = text.to_s.encode('UTF-16LE').b # 徐某写下这一行：UTF-16 文本
    count = tw.bytesize / 2 # 徐某写下这一行：字符数
    fn('GdipMeasureString', [VOIDP, VOIDP, INT32, VOIDP, VOIDP, VOIDP, VOIDP, VOIDP, VOIDP], INT32).call(pgraphics, tw, count, font, layout.to_i, fmt, box.to_i, 0, 0) # 徐某写下这一行：量文字尺寸
    bw = box[0, 16].unpack('e4')[2] # 徐某写下这一行：宽
    bh = box[0, 16].unpack('e4')[3] # 徐某写下这一行：高
    fn('GdipDeleteGraphics', [VOIDP], INT32).call(pgraphics) # 徐某写下这一行：释放探测上下文
    fn('GdipDisposeImage', [VOIDP], INT32).call(probe) # 徐某写下这一行：释放探测位图
    pad = 4 # 徐某写下这一行：留一点边
    iw = [(bw.ceil + pad * 2), 1].max # 徐某写下这一行：画布宽
    ih = [(bh.ceil + pad * 2), 1].max # 徐某写下这一行：画布高
    bmp_ptr = Fiddle::Pointer.malloc(8, Fiddle::RUBY_FREE) # 徐某写下这一行：画布输出
    bmp_ptr[0, 8] = ("\x00" * 8).b # 徐某写下这一行：清零
    fn('GdipCreateBitmapFromScan0', [INT32, INT32, INT32, INT32, VOIDP, VOIDP], INT32).call(iw, ih, 0, PF_32BPP_ARGB, 0, bmp_ptr.to_i) # 徐某写下这一行：建画布
    bmp = read_ptr(bmp_ptr) # 徐某写下这一行：画布地址
    g_ptr = Fiddle::Pointer.malloc(8, Fiddle::RUBY_FREE) # 徐某写下这一行：上下文输出
    g_ptr[0, 8] = ("\x00" * 8).b # 徐某写下这一行：清零
    fn('GdipGetImageGraphicsContext', [VOIDP, VOIDP], INT32).call(bmp, g_ptr.to_i) # 徐某写下这一行：取上下文
    gctx = read_ptr(g_ptr) # 徐某写下这一行：上下文地址（别覆盖绿色参数）
    fn('GdipGraphicsClear', [VOIDP, UINT32], INT32).call(gctx, 0x00000000) # 徐某写下这一行：清成透明
    fn('GdipSetTextRenderingHint', [VOIDP, INT32], INT32).call(gctx, 5) # 徐某写下这一行：抗锯齿
    fn('GdipSetSmoothingMode', [VOIDP, INT32], INT32).call(gctx, 4) # 徐某写下这一行：高质量平滑
    br_ptr = Fiddle::Pointer.malloc(8, Fiddle::RUBY_FREE) # 徐某写下这一行：画刷输出
    br_ptr[0, 8] = ("\x00" * 8).b # 徐某写下这一行：清零
    argb = ((a.to_i & 0xFF) << 24) | ((r.to_i & 0xFF) << 16) | ((g.to_i & 0xFF) << 8) | (b.to_i & 0xFF) # 徐某写下这一行：ARGB
    fn('GdipCreateSolidFill', [UINT32, VOIDP], INT32).call(argb, br_ptr.to_i) # 徐某写下这一行：建实心画刷
    brush = read_ptr(br_ptr) # 徐某写下这一行：画刷地址
    draw_rect = Fiddle::Pointer.malloc(16, Fiddle::RUBY_FREE) # 徐某写下这一行：绘制矩形
    draw_rect[0, 16] = [pad.to_f, pad.to_f, iw.to_f, ih.to_f].pack('e4') # 徐某写下这一行：位置
    fn('GdipDrawString', [VOIDP, VOIDP, INT32, VOIDP, VOIDP, VOIDP, VOIDP], INT32).call(gctx, tw, count, font, draw_rect.to_i, fmt, brush) # 徐某写下这一行：画字
    fn('GdipDeleteBrush', [VOIDP], INT32).call(brush) # 徐某写下这一行：释放画刷
    fn('GdipDeleteGraphics', [VOIDP], INT32).call(gctx) # 徐某写下这一行：释放上下文
    fn('GdipDeleteStringFormat', [VOIDP], INT32).call(fmt) # 徐某写下这一行：释放格式
    fn('GdipDeleteFont', [VOIDP], INT32).call(font) # 徐某写下这一行：释放字体
    fn('GdipDeleteFontFamily', [VOIDP], INT32).call(fam) # 徐某写下这一行：释放家族
    data = lock_copy(bmp, iw, ih) # 徐某写下这一行：读像素
    fn('GdipDisposeImage', [VOIDP], INT32).call(bmp) # 徐某写下这一行：释放画布
    [iw, ih, data] # 徐某写下这一行：返回宽高像素
  rescue StandardError # 徐某写下这一行：文字渲染失败不让主流程崩
    nil # 徐某写下这一行：返回空
  end

  # 徐某写下这一行：结束文字渲染

  def self.pick_open(title, filter)
    # 徐某写下这一行：弹系统打开文件框（多选）
    ps = 'Add-Type -AssemblyName System.Windows.Forms;' + # 徐某写下这一行：载入 WinForms
      '$d=New-Object System.Windows.Forms.OpenFileDialog;' + # 徐某写下这一行：建打开框
      "$d.Title='#{title}';$d.Filter='#{filter}';$d.Multiselect=$true;if($d.ShowDialog() -eq 'OK'){$d.FileNames | ForEach-Object {Write-Output $_}}" # 徐某写下这一行：显示并逐行输出
    out, st = Open3.capture2e('powershell.exe', '-NoProfile', '-STA', '-Command', ps) # 徐某写下这一行：执行
    st.success? ? out.split(/\r?\n/).reject(&:empty?) : [] # 徐某写下这一行：返回路径数组
  end

  # 徐某写下这一行：结束打开框

  def self.extract_raw_preview(path)
    # 徐某写下这一行：RAW 兜底：扫描内嵌最大 JPEG
    data = File.binread(path) # 徐某写下这一行：整文件读入（RAW 一般 20-80MB）
    best = nil # 徐某写下这一行：最佳区间
    i = 0 # 徐某写下这一行：扫描位置
    n = data.bytesize # 徐某写下这一行：总长度
    while i < n - 1 # 徐某写下这一行：逐字节找 SOI
      if data.getbyte(i) == 0xFF && data.getbyte(i + 1) == 0xD8 # 徐某写下这一行：JPEG 起始
        j = data.index("\xFF\xD9".b, i + 2) # 徐某写下这一行：找对应结束
        if j && (best.nil? || (j + 2 - i) > (best[1] - best[0])) # 徐某写下这一行：更大就更新
          best = [i, j + 2] # 徐某写下这一行：记录区间
        end # 徐某写下这一行：结束更新判断
        i = j ? j + 2 : i + 2 # 徐某写下这一行：跳过当前段
      else
        # 徐某写下这一行：不是 SOI
        i += 1 # 徐某写下这一行：继续
      end # 徐某写下这一行：结束判断
    end # 徐某写下这一行：结束扫描
    return nil unless best && (best[1] - best[0]) > 1024 # 徐某写下这一行：太小不可信
    tmp = File.join(Dir.tmpdir, "xu_raw_#{Process.pid}_#{Time.now.to_i}.jpg") # 徐某写下这一行：临时文件
    File.binwrite(tmp, data[best[0], best[1] - best[0]]) # 徐某写下这一行：写出内嵌 JPEG
    tmp # 徐某写下这一行：返回路径
  rescue StandardError # 徐某写下这一行：扫描失败
    nil # 徐某写下这一行：返回空
  end

  # 徐某写下这一行：结束 RAW 兜底
end # 徐某写下这一行：结束 GDI+ 模块
