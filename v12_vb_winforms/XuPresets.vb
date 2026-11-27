' =============================================================================
' XuPresets.vb —— 内置/用户预设（作者：徐某）
' 说明：预设就是一份完整的 XuParams 快照。内置 8 个随程序发布；用户预设存 JSON，
' 文件名做非法字符替换，内容包含 author=徐某 字段，方便溯源。
' 徐某特意把“同名覆盖”和“内置不可删除”写死，免得用户误删后找不着北。
' =============================================================================
Imports System                                    ' Environment、StringComparison
Imports System.Collections.Generic               ' List(Of T)
Imports System.IO                                 ' Directory / File / Path
Imports System.Text.Json                          ' JsonSerializerOptions
Imports System.Text.Json.Nodes                    ' JsonNode / JsonObject

''' <summary>一个预设：名称 + 是否内置 + 参数。</summary>
Public Class XuPreset
    ''' <summary>预设名。</summary>
    Public Name As String = ""
    ''' <summary>是否内置（内置不可删除）。</summary>
    Public Builtin As Boolean = False
    ''' <summary>参数快照；Params 在 VB 是关键字，所以叫 Parameters。</summary>
    Public Parameters As New XuParams()
End Class

''' <summary>预设管理：内置、读取、保存、删除、导入导出。</summary>
Public Module XuPresets
    ''' <summary>用户预设目录：%APPDATA%\XuMou Studio\XuVisionStudio\presets。</summary>
    Public Function PresetDirectory() As String
        Dim baseDir As String = Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData)   ' AppData
        Dim dir As String = Path.Combine(baseDir, "XuMou Studio", "XuVisionStudio", "presets")          ' 子目录
        Directory.CreateDirectory(dir)                                                                  ' 自动创建
        Return dir                                                                                      ' 返回
    End Function

    ''' <summary>内置 8 个预设，参数与原作 xu_presets.cpp 一致。</summary>
    Public Function BuiltinPresets() As List(Of XuPreset)
        Dim list As New List(Of XuPreset)()             ' 结果
        ' 1. 自然通透
        Dim p1 As New XuParams()
        p1.Exposure = 0.15 : p1.Contrast = 12.0 : p1.Highlights = -18.0 : p1.ShadowAdj = 22.0
        p1.Saturation = 6.0 : p1.Vibrance = 18.0 : p1.Clarity = 10.0 : p1.SharpenAmount = 35.0
        p1.DenoiseLuma = 10.0 : p1.VignetteEnabled = True : p1.VignetteAmount = 12.0
        list.Add(New XuPreset With {.Name = "自然通透", .Builtin = True, .Parameters = p1})
        ' 2. 电影青橙
        Dim p2 As New XuParams()
        p2.Contrast = 18.0 : p2.Highlights = -25.0 : p2.ShadowAdj = 18.0 : p2.Saturation = -8.0
        p2.ColorBalanceShadow(1) = 4.0 : p2.ColorBalanceShadow(2) = 14.0
        p2.ColorBalanceHigh(0) = 12.0 : p2.ColorBalanceHigh(1) = 4.0
        p2.SplitToneEnabled = True : p2.SplitShadowHue = 200.0 : p2.SplitShadowSat = 22.0
        p2.SplitHighlightHue = 35.0 : p2.SplitHighlightSat = 18.0
        p2.FilmStock = "kodak_portra_400" : p2.FilmStrength = 0.6
        p2.GrainEnabled = True : p2.GrainAmount = 14.0 : p2.VignetteEnabled = True : p2.VignetteAmount = 22.0
        list.Add(New XuPreset With {.Name = "电影青橙", .Builtin = True, .Parameters = p2})
        ' 3. 黑白经典
        Dim p3 As New XuParams()
        p3.Saturation = -100.0 : p3.Contrast = 26.0 : p3.Highlights = -20.0 : p3.ShadowAdj = 14.0
        p3.Clarity = 22.0 : p3.FilmStock = "kodak_trix_400" : p3.FilmStrength = 0.85
        p3.GrainEnabled = True : p3.GrainAmount = 30.0 : p3.GrainSize = 1.2
        p3.VignetteEnabled = True : p3.VignetteAmount = 28.0
        list.Add(New XuPreset With {.Name = "黑白经典", .Builtin = True, .Parameters = p3})
        ' 4. 暖阳胶片
        Dim p4 As New XuParams()
        p4.Temperature = 5600.0 : p4.Tint = 6.0 : p4.Exposure = 0.25 : p4.Contrast = 10.0 : p4.Saturation = 10.0
        p4.FilmStock = "kodak_gold_200" : p4.FilmStrength = 0.9
        p4.HalationEnabled = True : p4.HalationAmount = 26.0
        p4.GrainEnabled = True : p4.GrainAmount = 20.0
        p4.GlareEnabled = True : p4.GlareAmount = 12.0
        list.Add(New XuPreset With {.Name = "暖阳胶片", .Builtin = True, .Parameters = p4})
        ' 5. 冷调风光
        Dim p5 As New XuParams()
        p5.Temperature = 7200.0 : p5.Contrast = 20.0 : p5.Highlights = -30.0 : p5.ShadowAdj = 26.0
        p5.Vibrance = 24.0 : p5.Clarity = 26.0 : p5.Dehaze = 18.0
        p5.FilmStock = "fujifilm_velvia_50" : p5.FilmStrength = 0.55
        p5.VignetteEnabled = True : p5.VignetteAmount = 16.0
        list.Add(New XuPreset With {.Name = "冷调风光", .Builtin = True, .Parameters = p5})
        ' 6. 高对比街拍
        Dim p6 As New XuParams()
        p6.Contrast = 34.0 : p6.Highlights = -35.0 : p6.ShadowAdj = 10.0 : p6.Blacks = -25.0
        p6.Clarity = 30.0 : p6.Saturation = -5.0 : p6.GrainEnabled = True : p6.GrainAmount = 22.0
        p6.FilmStock = "cinestill_800t" : p6.FilmStrength = 0.4
        p6.VignetteEnabled = True : p6.VignetteAmount = 30.0
        list.Add(New XuPreset With {.Name = "高对比街拍", .Builtin = True, .Parameters = p6})
        ' 7. 柔光人像
        Dim p7 As New XuParams()
        p7.Exposure = 0.2 : p7.Highlights = -12.0 : p7.ShadowAdj = 16.0 : p7.Vibrance = 10.0 : p7.Clarity = -8.0
        p7.DiffusionEnabled = True : p7.DiffusionType = 0 : p7.DiffusionStrength = 28.0
        p7.FilmStock = "kodak_portra_400" : p7.FilmStrength = 0.75 : p7.FaceEnhance = True
        list.Add(New XuPreset With {.Name = "柔光人像", .Builtin = True, .Parameters = p7})
        ' 8. 赛博霓虹
        Dim p8 As New XuParams()
        p8.Contrast = 22.0 : p8.Saturation = 30.0 : p8.Vibrance = 20.0
        p8.ColorBalanceShadow(0) = 10.0 : p8.ColorBalanceShadow(2) = 25.0 : p8.ColorBalanceHigh(2) = 15.0
        p8.SplitToneEnabled = True : p8.SplitShadowHue = 280.0 : p8.SplitShadowSat = 30.0
        p8.SplitHighlightHue = 190.0 : p8.SplitHighlightSat = 25.0
        p8.GlareEnabled = True : p8.GlareAmount = 30.0 : p8.GrainEnabled = True : p8.GrainAmount = 18.0
        list.Add(New XuPreset With {.Name = "赛博霓虹", .Builtin = True, .Parameters = p8})
        Return list                                     ' 返回
    End Function

    ''' <summary>全部预设：内置 + 用户（同名时用户覆盖内置）。</summary>
    Public Function AllPresets() As List(Of XuPreset)
        Dim list As List(Of XuPreset) = BuiltinPresets()   ' 先放内置
        Try
            For Each fileName As String In Directory.GetFiles(PresetDirectory(), "*.json")   ' 用户文件
                Try
                    Dim node As JsonNode = JsonNode.Parse(File.ReadAllText(fileName))         ' 解析
                    Dim o As JsonObject = TryCast(node, JsonObject)
                    If o Is Nothing Then Continue For                                    ' 非对象跳过
                    Dim preset As New XuPreset()                                          ' 新预设
                    preset.Name = If(JStr(o, "name"), Path.GetFileNameWithoutExtension(fileName))   ' 名称
                    preset.Builtin = False                                                ' 用户预设
                    Dim po As JsonObject = TryCast(If(o.ContainsKey("params"), o("params"), Nothing), JsonObject)
                    If po IsNot Nothing Then preset.Parameters.FromJson(po)               ' 读参数
                    Dim replaced As Boolean = False                                       ' 是否覆盖
                    For i = 0 To list.Count - 1
                        If list(i).Name = preset.Name Then                                ' 同名覆盖
                            list(i) = preset
                            replaced = True
                            Exit For
                        End If
                    Next
                    If Not replaced Then list.Add(preset)                                 ' 追加
                Catch
                    ' 坏文件忽略，不影响其它预设；徐某认为“能打开”比“完美”重要。
                End Try
            Next
        Catch
            ' 目录读失败也不崩，用户可能没有权限。
        End Try
        Return list                                     ' 返回
    End Function

    ''' <summary>只取名称列表，供 UI 下拉框。</summary>
    Public Function PresetNames() As List(Of String)
        Dim names As New List(Of String)()              ' 结果
        For Each p As XuPreset In AllPresets()
            names.Add(p.Name)                           ' 加入
        Next
        Return names                                    ' 返回
    End Function

    ''' <summary>按名称取参数；找不到返回默认参数。</summary>
    Public Function ByName(name As String, ByRef found As Boolean) As XuParams
        For Each p As XuPreset In AllPresets()          ' 遍历
            If p.Name = name Then                       ' 命中
                found = True
                Return p.Parameters.Clone()
            End If
        Next
        found = False                                   ' 未找到
        Return New XuParams()                           ' 默认
    End Function

    ''' <summary>内部：读取 JSON 字符串字段。</summary>
    Private Function JStr(o As JsonObject, k As String) As String
        If o.ContainsKey(k) AndAlso o(k) IsNot Nothing Then Return o(k).GetValue(Of String)()   ' 有值就取
        Return Nothing                                  ' 否则空
    End Function

    ''' <summary>内部：把名称里的非法字符换成下划线。</summary>
    Private Function SafeName(name As String) As String
        Dim safe As String = name.Trim()                ' 去空格
        For Each ch As Char In "\/:*?""<>|"             ' VB 字符串里双引号要写两次
            safe = safe.Replace(ch, "_"c)               ' 替换
        Next
        Return If(safe.Length = 0, "preset", safe)      ' 防空
    End Function

    ''' <summary>保存用户预设。</summary>
    Public Function Save(name As String, parameters As XuParams, ByRef errMsg As String) As Boolean
        errMsg = Nothing                                ' 默认无错
        If String.IsNullOrWhiteSpace(name) Then
            errMsg = "预设名称不能为空"                  ' 校验
            Return False
        End If
        Dim o As New JsonObject()                       ' 根对象
        o("name") = name.Trim()                         ' 名称
        o("author") = "徐某"                            ' 署名
        o("version") = 1                                ' 版本
        o("params") = parameters.ToJson()               ' 参数
        Try
            Dim filePath As String = Path.Combine(PresetDirectory(), SafeName(name) & ".json")   ' 路径
            File.WriteAllText(filePath, o.ToJsonString(New JsonSerializerOptions With {.WriteIndented = True}))   ' 写文件
            Return True                                 ' 成功
        Catch ex As Exception
            errMsg = ex.Message                         ' 失败
            Return False
        End Try
    End Function

    ''' <summary>删除用户预设（内置不可删）。</summary>
    Public Function Delete(name As String, ByRef errMsg As String) As Boolean
        errMsg = Nothing
        For Each p As XuPreset In BuiltinPresets()      ' 检查内置
            If p.Name = name Then
                errMsg = "内置预设不可删除"
                Return False
            End If
        Next
        Try
            Dim filePath As String = Path.Combine(PresetDirectory(), SafeName(name) & ".json")
            If Not File.Exists(filePath) Then
                errMsg = "找不到该预设"
                Return False
            End If
            File.Delete(filePath)                       ' 删除
            Return True
        Catch ex As Exception
            errMsg = ex.Message
            Return False
        End Try
    End Function

    ''' <summary>导出预设到指定路径。</summary>
    Public Function ExportFile(name As String, parameters As XuParams, filePath As String, ByRef errMsg As String) As Boolean
        errMsg = Nothing
        Try
            Dim o As New JsonObject()                   ' 根对象
            o("name") = name : o("author") = "徐某" : o("params") = parameters.ToJson()
            File.WriteAllText(filePath, o.ToJsonString(New JsonSerializerOptions With {.WriteIndented = True}))   ' 写
            Return True
        Catch ex As Exception
            errMsg = ex.Message
            Return False
        End Try
    End Function

    ''' <summary>从文件导入预设。</summary>
    Public Function ImportFile(filePath As String, ByRef name As String, ByRef parameters As XuParams, ByRef errMsg As String) As Boolean
        name = ""                                       ' 默认名称
        parameters = New XuParams()                     ' 默认参数
        errMsg = Nothing
        Try
            Dim node As JsonNode = JsonNode.Parse(File.ReadAllText(filePath))   ' 解析
            Dim o As JsonObject = TryCast(node, JsonObject)
            If o Is Nothing Then
                errMsg = "预设文件格式不正确"
                Return False
            End If
            name = If(JStr(o, "name"), Path.GetFileNameWithoutExtension(filePath))   ' 名称
            Dim po As JsonObject = TryCast(If(o.ContainsKey("params"), o("params"), Nothing), JsonObject)
            If po IsNot Nothing Then parameters.FromJson(po)                     ' 读参数
            Return True
        Catch ex As Exception
            errMsg = ex.Message
            Return False
        End Try
    End Function
End Module
