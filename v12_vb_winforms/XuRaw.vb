' =============================================================================
' XuRaw.vb —— RAW 兜底：扫描文件里的内嵌最大 JPEG 预览（作者：徐某）
' 为什么这样做：.NET 没有内置 RAW 解码器，而多数相机在 RAW 里塞了一张全尺寸
' JPEG 预览。徐某用最朴素的办法：找 SOI(FFD8) 与 EOI(FFD9)，取最大的一段，
' 交给 GDI+ 解码。能出图，且没有第三方依赖，符合“零依赖单文件”的要求。
' 徐某把这段“考古式”扫描写在独立模块里，主流程只负责调用与报错。
' =============================================================================
Imports System                                    ' Array、Math
Imports System.IO                                 ' File、MemoryStream
Imports System.Drawing                           ' Bitmap

''' <summary>RAW 内嵌预览提取器。</summary>
Public Module XuRaw
    ''' <summary>
    ''' 尝试从任意文件里提取最大的 JPEG 预览；找不到返回 Nothing。
    ''' 这是兜底逻辑，不保证所有相机格式，但覆盖绝大多数 ARW/NEF/CR2/DNG/RAF/ORF/RW2/PEF。
    ''' </summary>
    Public Function TryExtractEmbeddedPreview(path As String) As XuBitmap
        Try
            Dim bytes As Byte() = File.ReadAllBytes(path)     ' 整文件读入内存（RAW 通常几十 MB，可接受）
            Dim bestStart As Integer = -1                     ' 最佳 JPEG 起点
            Dim bestLength As Integer = 0                     ' 最佳 JPEG 长度
            Dim i As Integer = 0                              ' 扫描游标
            While i < bytes.Length - 1                        ' 留一位给 i+1
                ' JPEG 以 0xFFD8 开头；徐某称它为“图片界的门牌号”。
                If bytes(i) = &HFF AndAlso bytes(i + 1) = &HD8 Then
                    Dim start As Integer = i                  ' 记录起点
                    Dim j As Integer = i + 2                  ' 从 SOI 之后找 EOI
                    While j < bytes.Length - 1                ' 找结束标记
                        If bytes(j) = &HFF AndAlso bytes(j + 1) = &HD9 Then   ' 找到 EOI
                            Dim len As Integer = j + 2 - start                 ' 整段长度
                            If len > bestLength Then                           ' 更大就刷新
                                bestStart = start
                                bestLength = len
                            End If
                            Exit While                                         ' 结束本段
                        End If
                        j += 1                                                 ' 继续找
                    End While
                    i = Math.Max(i + 2, j)                    ' 跳过本段，别在原地打转
                Else
                    i += 1                                    ' 继续扫描
                End If
            End While
            ' 太小可能是缩略图，1KB 以下直接放弃；徐某不想拿糊图糊弄用户。
            If bestStart < 0 OrElse bestLength < 1024 Then Return Nothing
            Dim jpeg(bestLength - 1) As Byte                  ' 复制出来
            Array.Copy(bytes, bestStart, jpeg, 0, bestLength) ' 复制
            Using ms As New MemoryStream(jpeg)                ' 内存流
                Using bmp As New Bitmap(ms)                   ' GDI+ 解码
                    Return XuBitmap.FromBitmap(bmp)           ' 转数组容器
                End Using
            End Using
        Catch
            Return Nothing                                    ' 任何异常都视为失败，交给上层提示
        End Try
    End Function
End Module
