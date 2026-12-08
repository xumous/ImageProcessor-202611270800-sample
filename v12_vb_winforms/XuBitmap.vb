' =============================================================================
' XuBitmap.vb —— 位图容器：把 GDI+ 的 Bitmap 变成可高速运算的 Integer 数组（作者：徐某）
' 为什么这样做：GDI+ 的 GetPixel/SetPixel 极慢；先一次性 LockBits 拷进 Integer()，
' 所有算法都在数组上跑，最后再一次性写回 Bitmap，速度能快几十倍。
' 徐某把“宽、高、0xAARRGGBB 像素数组”三件套封成轻量容器，算法层就不必关心 GDI+。
' =============================================================================
Imports System                                    ' 基础类型与 Array
Imports System.Drawing                           ' Bitmap / Graphics / Font 等
Imports System.Drawing.Imaging                   ' PixelFormat、ImageCodecInfo、Encoder
Imports System.IO                                 ' MemoryStream 等
Imports System.Runtime.InteropServices            ' Marshal 拷贝非托管内存

''' <summary>徐某的图像容器：宽、高、0xAARRGGBB 像素数组。</summary>
Public Class XuBitmap
    ''' <summary>宽度（像素）。</summary>
    Public Width As Integer                       ' 公开字段，算法里直接读，少一次属性调用
    ''' <summary>高度（像素）。</summary>
    Public Height As Integer                      ' 公开字段，算法里直接读
    ''' <summary>像素数组，长度 = Width*Height，格式 0xAARRGGBB。</summary>
    Public Pixels As Integer()                    ' 与 GDI+ 的 Format32bppArgb 一致

    ''' <summary>构造空图（尺寸非法时会是 1×1，避免后续除零）。</summary>
    Public Sub New(width As Integer, height As Integer)
        Me.Width = Math.Max(1, width)             ' 宽至少 1
        Me.Height = Math.Max(1, height)           ' 高至少 1
        Me.Pixels = New Integer(Me.Width * Me.Height - 1) {}   ' 分配像素，默认全 0（透明黑）
    End Sub

    ''' <summary>从 Bitmap 构造（会转成 32 位 ARGB 并深拷贝）。</summary>
    Public Shared Function FromBitmap(bitmap As Bitmap) As XuBitmap
        If bitmap Is Nothing Then Return Nothing   ' 空图返回空
        ' 先统一像素格式，保证每个像素都是 4 字节的 ARGB。
        Using bmp As New Bitmap(bitmap.Width, bitmap.Height, PixelFormat.Format32bppArgb)
            Using g As Graphics = Graphics.FromImage(bmp)
                g.DrawImage(bitmap, 0, 0, bitmap.Width, bitmap.Height)   ' 用 Graphics 做格式转换
            End Using
            Dim result As New XuBitmap(bmp.Width, bmp.Height)            ' 结果容器
            ' 锁定位图内存，一次性复制到 Integer()。
            Dim data As BitmapData = bmp.LockBits(New Rectangle(0, 0, bmp.Width, bmp.Height), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb)
            Try
                Dim bytes As Integer = Math.Abs(data.Stride) * bmp.Height  ' 总字节数（行跨度可能带填充）
                Dim byteBuf(bytes - 1) As Byte                              ' 临时缓冲
                Marshal.Copy(data.Scan0, byteBuf, 0, bytes)                 ' 从非托管内存拷贝
                Buffer.BlockCopy(byteBuf, 0, result.Pixels, 0, Math.Min(bytes, result.Pixels.Length * 4))   ' 字节转 Integer
            Finally
                bmp.UnlockBits(data)                                       ' 一定要解锁，否则位图被占用
            End Try
            Return result                                                  ' 返回深拷贝
        End Using
    End Function

    ''' <summary>从文件读取（支持常见格式与 RAW 内嵌预览）。</summary>
    Public Shared Function FromFile(path As String) As XuBitmap
        Try
            ' 先尝试常规解码；GDI+ 能读 JPG/PNG/BMP/GIF/TIF/ICO 等。
            Using bmp As New Bitmap(path)
                Return FromBitmap(bmp)                ' 转成数组容器
            End Using
        Catch
            ' 常规解码失败，尝试扫描 RAW 内嵌 JPEG 预览；这是零依赖兜底路线。
            Dim raw As XuBitmap = XuRaw.TryExtractEmbeddedPreview(path)
            If raw IsNot Nothing Then Return raw     ' 找到内嵌预览就用
            Throw                                     ' 都失败则抛给上层提示
        End Try
    End Function

    ''' <summary>转回 Bitmap（显示、保存都要用）。</summary>
    Public Function ToBitmap() As Bitmap
        Dim bmp As New Bitmap(Width, Height, PixelFormat.Format32bppArgb)    ' 目标位图
        Dim data As BitmapData = bmp.LockBits(New Rectangle(0, 0, Width, Height), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb)
        Try
            Dim byteBuf(Math.Abs(data.Stride) * Height - 1) As Byte         ' 行跨度可能带填充
            Buffer.BlockCopy(Pixels, 0, byteBuf, 0, Pixels.Length * 4)      ' Integer() 转字节
            Marshal.Copy(byteBuf, 0, data.Scan0, byteBuf.Length)            ' 写回非托管内存
        Finally
            bmp.UnlockBits(data)                                            ' 解锁
        End Try
        Return bmp                                                          ' 返回 GDI+ 位图
    End Function

    ''' <summary>深拷贝。</summary>
    Public Function Clone() As XuBitmap
        Dim c As New XuBitmap(Width, Height)          ' 新容器
        Array.Copy(Pixels, c.Pixels, Pixels.Length)   ' 复制像素
        Return c                                      ' 返回
    End Function

    ''' <summary>取像素（越界钳制到边缘，算法里省去大量判断）。</summary>
    Public Function [Get](x As Integer, y As Integer) As Integer
        x = XuMath.ClampInt(x, 0, Width - 1)          ' 钳制 x；Get 是 VB 关键字，方括号转义
        y = XuMath.ClampInt(y, 0, Height - 1)         ' 钳制 y
        Return Pixels(y * Width + x)                  ' 行优先下标
    End Function

    ''' <summary>写像素（越界忽略）。</summary>
    Public Sub [Set](x As Integer, y As Integer, argb As Integer)
        If x < 0 OrElse y < 0 OrElse x >= Width OrElse y >= Height Then Return   ' 越界不写
        Pixels(y * Width + x) = argb                  ' 写入
    End Sub

    ''' <summary>单通道双线性插值小工具：四个角像素 + 横纵权重。</summary>
    Private Shared Function BlendChannel(p00 As Integer, p10 As Integer, p01 As Integer, p11 As Integer,
                                         fx As Double, fy As Double, shift As Integer) As Integer
        ' 标准双线性：先横后纵，权重相乘；shift 决定取哪个通道。
        Dim v As Double = (1 - fx) * (1 - fy) * ((p00 >> shift) And &HFF) +
                          fx * (1 - fy) * ((p10 >> shift) And &HFF) +
                          (1 - fx) * fy * ((p01 >> shift) And &HFF) +
                          fx * fy * ((p11 >> shift) And &HFF)
        Return XuMath.ClampInt(CInt(v + 0.5), 0, 255)  ' 四舍五入并钳制
    End Function

    ''' <summary>双线性采样：坐标可为小数，越界钳制。</summary>
    Public Function SampleBilinear(x As Double, y As Double) As Integer
        Dim cx As Double = XuMath.Clamp(x, 0.0, Width - 1)      ' 钳制 x
        Dim cy As Double = XuMath.Clamp(y, 0.0, Height - 1)     ' 钳制 y
        Dim x0 As Integer = CInt(Math.Floor(cx))                ' 左上整数坐标
        Dim y0 As Integer = CInt(Math.Floor(cy))                ' 左上整数坐标
        Dim x1 As Integer = Math.Min(x0 + 1, Width - 1)         ' 右下
        Dim y1 As Integer = Math.Min(y0 + 1, Height - 1)        ' 右下
        Dim fx As Double = cx - x0                              ' 横向权重
        Dim fy As Double = cy - y0                              ' 纵向权重
        Dim p00 As Integer = Pixels(y0 * Width + x0)            ' 左上
        Dim p10 As Integer = Pixels(y0 * Width + x1)            ' 右上
        Dim p01 As Integer = Pixels(y1 * Width + x0)            ' 左下
        Dim p11 As Integer = Pixels(y1 * Width + x1)            ' 右下
        ' 四个通道分别做双线性插值，再合成 ARGB。
        Return XuMath.Argb(BlendChannel(p00, p10, p01, p11, fx, fy, 24),
                           BlendChannel(p00, p10, p01, p11, fx, fy, 16),
                           BlendChannel(p00, p10, p01, p11, fx, fy, 8),
                           BlendChannel(p00, p10, p01, p11, fx, fy, 0))
    End Function

    ''' <summary>平滑缩放（双线性），目标尺寸任意。</summary>
    Public Function Resample(width As Integer, height As Integer) As XuBitmap
        width = Math.Max(1, width)                     ' 宽至少 1
        height = Math.Max(1, height)                   ' 高至少 1
        Dim dst As New XuBitmap(width, height)         ' 目标
        Dim sx As Double = Me.Width / width            ' 横向比例（VB 的 / 是浮点除）
        Dim sy As Double = Me.Height / height          ' 纵向比例
        ' 逐行并行，宽高比换算后双线性采样；像素中心对齐避免整体偏移半像素。
        System.Threading.Tasks.Parallel.For(0, height,
            Sub(y)
                Dim srcY As Double = (y + 0.5) * sy - 0.5     ' 对齐像素中心
                For x = 0 To width - 1
                    Dim srcX As Double = (x + 0.5) * sx - 0.5 ' 对齐像素中心
                    dst.Pixels(y * width + x) = SampleBilinear(srcX, srcY)   ' 采样
                Next
            End Sub)
        Return dst                                     ' 返回
    End Function

    ''' <summary>按长边限制缩放，用于预览加速。</summary>
    Public Function FitPreview(maxEdge As Integer) As XuBitmap
        Dim longEdge As Integer = Math.Max(Width, Height)          ' 原长边
        If longEdge <= maxEdge Then Return Clone()                 ' 已够小就复制
        Dim scale As Double = maxEdge / longEdge                   ' 比例
        Return Resample(CInt(Math.Round(Width * scale)), CInt(Math.Round(Height * scale)))   ' 缩放
    End Function

    ''' <summary>90 度旋转，turns 取 0..3。</summary>
    Public Function RotateQuarter(turns As Integer) As XuBitmap
        Dim t As Integer = ((turns Mod 4) + 4) Mod 4               ' 归一到 0..3
        If t = 0 Then Return Clone()                               ' 不转
        If t = 2 Then                                               ' 180 度
            Dim r As New XuBitmap(Width, Height)                   ' 同尺寸
            For y = 0 To Height - 1
                For x = 0 To Width - 1
                    r.Pixels((Height - 1 - y) * Width + (Width - 1 - x)) = Pixels(y * Width + x)   ' 对角翻转
                Next
            Next
            Return r
        End If
        ' 90 或 270 度：宽高互换。
        Dim outBmp As New XuBitmap(Height, Width)
        For y = 0 To Height - 1
            For x = 0 To Width - 1
                Dim nx As Integer = If(t = 1, Height - 1 - y, y)   ' 顺时针/逆时针 x
                Dim ny As Integer = If(t = 1, x, Width - 1 - x)    ' 顺时针/逆时针 y
                outBmp.Pixels(ny * outBmp.Width + nx) = Pixels(y * Width + x)   ' 写入
            Next
        Next
        Return outBmp
    End Function

    ''' <summary>水平/垂直翻转。</summary>
    Public Function Flip(horizontal As Boolean, vertical As Boolean) As XuBitmap
        Dim r As New XuBitmap(Width, Height)                      ' 结果
        For y = 0 To Height - 1
            For x = 0 To Width - 1
                Dim nx As Integer = If(horizontal, Width - 1 - x, x)   ' 横坐标
                Dim ny As Integer = If(vertical, Height - 1 - y, y)    ' 纵坐标
                r.Pixels(ny * Width + nx) = Pixels(y * Width + x)      ' 写入
            Next
        Next
        Return r
    End Function

    ''' <summary>任意角度旋转：扩画布、透明填充，旋转后自动裁掉透明角。</summary>
    Public Function RotateFree(degrees As Double) As XuBitmap
        Dim rad As Double = degrees * XuMath.Deg2Rad               ' 转弧度
        Dim cosV As Double = Math.Cos(rad), sinV As Double = Math.Sin(rad)   ' 三角函数预计算
        ' 先算旋转后包围盒，避免裁掉四角。
        Dim cw As Double = Math.Abs(Width * cosV) + Math.Abs(Height * sinV)
        Dim ch As Double = Math.Abs(Width * sinV) + Math.Abs(Height * cosV)
        Dim nw As Integer = Math.Max(1, CInt(Math.Ceiling(cw)))    ' 新宽
        Dim nh As Integer = Math.Max(1, CInt(Math.Ceiling(ch)))    ' 新高
        Dim rotated As New XuBitmap(nw, nh)                        ' 新画布（默认全 0，即透明黑）
        Dim cx As Double = (Width - 1) / 2.0, cy As Double = (Height - 1) / 2.0      ' 原中心
        Dim ncx As Double = (nw - 1) / 2.0, ncy As Double = (nh - 1) / 2.0           ' 新中心
        System.Threading.Tasks.Parallel.For(0, nh,
            Sub(y)
                For x = 0 To nw - 1
                    ' 逆变换：把目标坐标转回原图坐标再采样。
                    Dim dx As Double = x - ncx, dy As Double = y - ncy
                    Dim sx As Double = dx * cosV + dy * sinV + cx
                    Dim sy As Double = -dx * sinV + dy * cosV + cy
                    If sx >= 0 AndAlso sy >= 0 AndAlso sx <= Width - 1 AndAlso sy <= Height - 1 Then
                        rotated.Pixels(y * nw + x) = SampleBilinear(sx, sy)   ' 只填有效区
                    Else
                        rotated.Pixels(y * nw + x) = 0                        ' 透明
                    End If
                Next
            End Sub)
        Return rotated.TrimTransparent()                            ' 裁掉透明边
    End Function

    ''' <summary>裁掉全透明边缘（旋转后常见）。</summary>
    Public Function TrimTransparent() As XuBitmap
        Dim minX As Integer = Width, minY As Integer = Height, maxX As Integer = -1, maxY As Integer = -1   ' 边界
        For y = 0 To Height - 1
            For x = 0 To Width - 1
                If ((Pixels(y * Width + x) >> 24) And &HFF) > 8 Then     ' 不透明
                    If x < minX Then minX = x                            ' 更新左边界
                    If x > maxX Then maxX = x                            ' 更新右边界
                    If y < minY Then minY = y                            ' 更新上边界
                    If y > maxY Then maxY = y                            ' 更新下边界
                End If
            Next
        Next
        ' 找不到不透明像素，或本来就满幅：无需裁剪。
        If maxX < minX OrElse (minX = 0 AndAlso minY = 0 AndAlso maxX = Width - 1 AndAlso maxY = Height - 1) Then
            Return Me
        End If
        Return Crop(minX, minY, maxX - minX + 1, maxY - minY + 1)        ' 裁剪
    End Function

    ''' <summary>像素级裁剪。</summary>
    Public Function Crop(x As Integer, y As Integer, w As Integer, h As Integer) As XuBitmap
        w = XuMath.ClampInt(w, 1, Width)                 ' 宽
        h = XuMath.ClampInt(h, 1, Height)                ' 高
        x = XuMath.ClampInt(x, 0, Width - w)             ' 左
        y = XuMath.ClampInt(y, 0, Height - h)            ' 上
        Dim r As New XuBitmap(w, h)                      ' 结果
        For j = 0 To h - 1
            Array.Copy(Pixels, (y + j) * Width + x, r.Pixels, j * w, w)   ' 逐行复制
        Next
        Return r
    End Function

    ''' <summary>保存为常见格式；quality 只对 JPEG 生效。</summary>
    Public Sub Save(path As String, format As String, quality As Integer)
        Dim ext As String = If(format, "png").ToLowerInvariant()       ' 统一小写
        Using bmp As Bitmap = ToBitmap()                               ' 转 GDI+
            If ext = "jpg" OrElse ext = "jpeg" Then                     ' JPEG 用编码参数
                Dim codec As ImageCodecInfo = GetEncoder(ImageFormat.Jpeg)   ' 取编码器
                Dim p As New EncoderParameters(1)                       ' 一个参数
                p.Param(0) = New EncoderParameter(Encoder.Quality, CLng(XuMath.ClampInt(quality, 1, 100)))   ' 质量
                bmp.Save(path, codec, p)                                ' 保存
            ElseIf ext = "bmp" Then
                bmp.Save(path, ImageFormat.Bmp)                         ' BMP
            ElseIf ext = "gif" Then
                bmp.Save(path, ImageFormat.Gif)                         ' GIF
            ElseIf ext = "ico" Then
                bmp.Save(path, ImageFormat.Icon)                        ' ICO
            ElseIf ext = "tif" OrElse ext = "tiff" Then
                bmp.Save(path, ImageFormat.Tiff)                        ' 8 位 TIFF
            Else
                bmp.Save(path, ImageFormat.Png)                         ' 默认 PNG
            End If
        End Using
    End Sub

    ''' <summary>按格式找系统编码器。</summary>
    Private Shared Function GetEncoder(fmt As ImageFormat) As ImageCodecInfo
        For Each codec As ImageCodecInfo In ImageCodecInfo.GetImageEncoders()   ' 遍历系统编码器
            If codec.FormatID = fmt.Guid Then Return codec                       ' 命中
        Next
        Return Nothing                                                           ' 没找到
    End Function

    ''' <summary>把一张 Bitmap 合成到本图指定位置（水印用）。</summary>
    Public Sub DrawBitmap(src As XuBitmap, x As Integer, y As Integer, opacity As Double)
        Dim a As Integer = XuMath.ClampInt(CInt(opacity * 255), 0, 255)   ' 全局不透明度
        For j = 0 To src.Height - 1
            Dim ty As Integer = y + j                                     ' 目标行
            If ty < 0 OrElse ty >= Height Then Continue For               ' 越界跳过
            For i = 0 To src.Width - 1
                Dim tx As Integer = x + i                                 ' 目标列
                If tx < 0 OrElse tx >= Width Then Continue For            ' 越界跳过
                Dim sp As Integer = src.Pixels(j * src.Width + i)         ' 源像素
                Dim sa As Integer = ((sp >> 24) And &HFF) * a \ 255        ' 源透明 × 全局
                If sa <= 0 Then Continue For                             ' 全透明跳过
                Dim dp As Integer = Pixels(ty * Width + tx)               ' 目标像素
                ' 按 alpha 做标准 over 混合。
                Dim rr As Integer = (((sp >> 16) And &HFF) * sa + ((dp >> 16) And &HFF) * (255 - sa)) \ 255
                Dim gg As Integer = (((sp >> 8) And &HFF) * sa + ((dp >> 8) And &HFF) * (255 - sa)) \ 255
                Dim bb As Integer = ((sp And &HFF) * sa + (dp And &HFF) * (255 - sa)) \ 255
                Dim da As Integer = Math.Max(((dp >> 24) And &HFF), sa)   ' 目标透明度取大
                Pixels(ty * Width + tx) = XuMath.Argb(da, rr, gg, bb)     ' 写回
            Next
        Next
    End Sub
End Class
