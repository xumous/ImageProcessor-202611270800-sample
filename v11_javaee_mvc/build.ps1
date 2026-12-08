# =============================================================================
# build.ps1 —— 光影工坊 XuVision Studio JavaEE MVC 版完整构建脚本（作者：徐某）
# 步骤：编译模型/控制器 → 组装 WAR → 部署 Tomcat → jlink 运行时 →
#       组装 dist 发布目录 → csc 编译原生启动器 → 真实 HTTP 自检 → 打包 ZIP。
# 用法：powershell -ExecutionPolicy Bypass -File versions\v10_jsp_mvc\build.ps1
# =============================================================================
param(
    [switch]$SkipVerify # 可选：只构建不跑验证（默认跑全套）
)

$ErrorActionPreference = 'Stop' # 任何一步失败就停下，不带着半成品往下走
$root = Split-Path -Parent $MyInvocation.MyCommand.Path # 本版本目录
$ws = (Resolve-Path (Join-Path $root '..\..')).Path # 工作区根
Set-Location $root # 后续相对路径都从版本目录算
$logPath = Join-Path $root 'build.log' # 构建日志
if (Test-Path $logPath) { Remove-Item $logPath -Force } # 每次重建日志

# 日志函数：同时写控制台与文件。
function Log([string]$msg) { # 统一输出
    $line = '[' + (Get-Date -Format 'yyyy-MM-dd HH:mm:ss') + '] ' + $msg # 加时间戳
    Write-Host $line # 控制台
    Add-Content -Path $logPath -Value $line -Encoding UTF8 # 文件
}

# 环境：JDK 17（本机固定路径）。
$jdk = 'C:\jdk17-tmp\jdk-17.0.21+9' # JDK 17
if (!(Test-Path (Join-Path $jdk 'bin\javac.exe'))) { throw "缺少 JDK：$jdk" } # 检查
$env:JAVA_HOME = $jdk # JAVA_HOME
$env:PATH = (Join-Path $jdk 'bin') + ';' + $env:PATH # PATH
$java = Join-Path $jdk 'bin\java.exe' # java
$javac = Join-Path $jdk 'bin\javac.exe' # javac
$jar = Join-Path $jdk 'bin\jar.exe' # jar
$jlink = Join-Path $jdk 'bin\jlink.exe' # jlink

# 路径常量。
$tomcat = Join-Path $root 'tools\tomcat10' # 开发用 Tomcat（按任务要求放在版本目录内）
$dist = Join-Path $ws 'dist' # 产物目录
$release = Join-Path $dist 'XuVisionStudio_JavaEE_release' # 发布目录
$warName = 'XuVisionStudio.war' # WAR 名（决定上下文路径）
$warPath = Join-Path $root ('build\' + $warName) # 构建出的 WAR
$buildClasses = Join-Path $root 'build\classes' # 编译输出
$webClasses = Join-Path $root 'webapp\WEB-INF\classes' # WAR 内类目录
$demo = Join-Path $root 'webapp\data\demo.png' # 自检用图

Log '===== XuVision Studio JavaEE 版构建开始（作者：徐某） ====='
Log ("工作区：" + $ws)
Log ("JDK：" + $jdk)

# ---------------------------------------------------------------------------
# 0. 确保 Tomcat 10 存在
# ---------------------------------------------------------------------------
if (!(Test-Path (Join-Path $tomcat 'bin\bootstrap.jar'))) { # 没有才下载
    Log '未找到 tools\tomcat10，开始下载 Apache Tomcat 10.1.62 …'
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12 # TLS
    New-Item -ItemType Directory -Force (Join-Path $root 'tools') | Out-Null # tools 目录
    $zip = Join-Path $root 'tools\tomcat10.zip' # 压缩包
    $url = 'https://archive.apache.org/dist/tomcat/tomcat-10/v10.1.62/bin/apache-tomcat-10.1.62-windows-x64.zip' # 归档地址
    if (!(Test-Path $zip)) { Invoke-WebRequest -Uri $url -OutFile $zip -UseBasicParsing } # 下载
    Expand-Archive $zip -DestinationPath (Join-Path $root 'tools\tomcat10_tmp') -Force # 解压
    $inner = Get-ChildItem (Join-Path $root 'tools\tomcat10_tmp') | Select-Object -First 1 # 顶层目录
    Move-Item $inner.FullName $tomcat # 改名
    Remove-Item (Join-Path $root 'tools\tomcat10_tmp') -Recurse -Force # 清理
    Log 'Tomcat 10.1.62 就绪'
}

# ---------------------------------------------------------------------------
# 1. 编译模型层与控制器
# ---------------------------------------------------------------------------
Log '编译模型与控制器 …'
if (Test-Path (Join-Path $root 'build')) { Remove-Item (Join-Path $root 'build') -Recurse -Force } # 清构建目录
New-Item -ItemType Directory -Force $buildClasses | Out-Null # 新建
$servletApi = Join-Path $tomcat 'lib\servlet-api.jar' # Servlet API
$sources = @() # 源文件列表
$sources += Get-ChildItem (Join-Path $root 'src\model\xuvision\*.java') | ForEach-Object { $_.FullName } # 模型：引擎 + XuSessionStore
$sources += Get-ChildItem (Join-Path $root 'src\service\xuvision\service\*.java') | ForEach-Object { $_.FullName } # Service：渲染/预设/导出
$sources += Get-ChildItem (Join-Path $root 'src\dto\xuvision\dto\*.java') | ForEach-Object { $_.FullName } # DTO：视图与结果载体
$sources += Get-ChildItem (Join-Path $root 'src\controller\xuvision\web\*.java') | ForEach-Object { $_.FullName } # Controller/Filter/Listener
$compileArgs = @('-encoding', 'UTF-8', '-source', '17', '-target', '17', '-cp', $servletApi, '-d', $buildClasses) + $sources # 参数
& $javac @compileArgs 2>&1 | ForEach-Object { Log ('javac: ' + $_) } # 编译并记录
if ($LASTEXITCODE -ne 0) { throw "javac 失败，退出码 $LASTEXITCODE" } # 检查
Log ('编译完成：' + $sources.Count + ' 个 Java 文件')

# ---------------------------------------------------------------------------
# 2. 类文件放进 WEB-INF/classes
# ---------------------------------------------------------------------------
Log '组装 webapp/WEB-INF/classes …'
if (Test-Path $webClasses) { Remove-Item (Join-Path $webClasses '*') -Recurse -Force } # 清空
Copy-Item (Join-Path $buildClasses '*') $webClasses -Recurse -Force # 复制
New-Item -ItemType Directory -Force (Join-Path $root 'build') | Out-Null # 确保 build
Log '类文件已就位'

# ---------------------------------------------------------------------------
# 3. 打 WAR
# ---------------------------------------------------------------------------
Log '打包 WAR …'
if (Test-Path $warPath) { Remove-Item $warPath -Force } # 旧包
& $jar --create --file $warPath -C (Join-Path $root 'webapp') . 2>&1 | ForEach-Object { Log ('jar: ' + $_) } # 打包
if ($LASTEXITCODE -ne 0) { throw "jar 打包失败" } # 检查
Log ('WAR 大小：' + (Get-Item $warPath).Length + ' 字节')

# ---------------------------------------------------------------------------
# 4. 配置 Tomcat（端口 / AJP / 编码）
# ---------------------------------------------------------------------------
function Configure-Tomcat([string]$dir, [int]$port) { # 复用配置函数
    $conf = Join-Path $dir 'conf\server.xml' # 配置文件
    if (!(Test-Path $conf)) { throw "缺少 server.xml：$conf" } # 检查
    $text = Get-Content $conf -Raw -Encoding UTF8 # 读取
    $text = [regex]::Replace($text, '<Connector port="\d+" protocol="HTTP/1.1"(?:\s+URIEncoding="[^"]*")*', '<Connector port="' + $port + '" protocol="HTTP/1.1" URIEncoding="UTF-8"') # HTTP 端口
    $text = [regex]::Replace($text, '<Server port="\d+"', '<Server port="18005"') # 关闭端口
        [IO.File]::WriteAllText($conf, $text, ([Text.UTF8Encoding]::new($false))) # 写回
}

Log '配置开发 Tomcat（HTTP 18080，禁用 AJP）…'
Configure-Tomcat $tomcat 18080 # 开发实例
Get-ChildItem (Join-Path $tomcat 'webapps') -ErrorAction SilentlyContinue | Remove-Item -Recurse -Force -ErrorAction SilentlyContinue # 清旧应用
Copy-Item $warPath (Join-Path $tomcat ('webapps\' + $warName)) -Force # 部署

# ---------------------------------------------------------------------------
# 5. 组装 dist 发布目录
# ---------------------------------------------------------------------------
Log '组装 dist 发布目录 …'
if (Test-Path $release) { Remove-Item $release -Recurse -Force } # 清旧
New-Item -ItemType Directory -Force $release | Out-Null # 新建
New-Item -ItemType Directory -Force (Join-Path $release 'lib\classes') | Out-Null # 自检类
Copy-Item (Join-Path $buildClasses '*') (Join-Path $release 'lib\classes') -Recurse -Force # 类
Log '复制 Tomcat 到发布目录 …'
Copy-Item $tomcat (Join-Path $release 'tomcat10') -Recurse -Force # 复制整个实例
Get-ChildItem (Join-Path $release 'tomcat10\webapps') -ErrorAction SilentlyContinue | Remove-Item -Recurse -Force -ErrorAction SilentlyContinue # 清应用
Copy-Item $warPath (Join-Path $release ('tomcat10\webapps\' + $warName)) -Force # 部署 WAR
Configure-Tomcat (Join-Path $release 'tomcat10') 18080 # 发布版配置
Get-ChildItem (Join-Path $release 'tomcat10\logs') -ErrorAction SilentlyContinue | Remove-Item -Force -ErrorAction SilentlyContinue # 清日志
Get-ChildItem (Join-Path $release 'tomcat10\temp') -ErrorAction SilentlyContinue | Remove-Item -Recurse -Force -ErrorAction SilentlyContinue # 清临时
Get-ChildItem (Join-Path $release 'tomcat10\work') -ErrorAction SilentlyContinue | Remove-Item -Recurse -Force -ErrorAction SilentlyContinue # 清工作目录
New-Item -ItemType Directory -Force (Join-Path $release 'war') | Out-Null # WAR 备份目录
Copy-Item $warPath (Join-Path $release ('war\' + $warName)) -Force # WAR 备份

# 发布说明。
$readme = @'
光影工坊 XuVision Studio · JavaEE MVC 版（作者：徐某）
=====================================================
启动：双击 XuVisionStudio_JavaEE.exe，浏览 http://127.0.0.1:18080/XuVisionStudio/
参数：--port 18080 指定端口；--no-browser 只启服务。
自检：--self-test 输入 输出 [--16bit] / --lut-test 输出.cube / --server-test
组成：runtime（jlink JDK 17）、tomcat10（含 XuVisionStudio.war）、lib/classes（引擎与自检类）。
说明：图片与预设只存在 tomcat10/XuVisionStudioJavaEE 会话目录，原图永不修改。
架构：Tomcat 10.1 / jakarta.servlet 6.0 / JSP 3.1；@WebServlet + Filter + Listener + Service + DTO。
许可：GPL-3.0-or-later；作者署名：徐某。
'@
[IO.File]::WriteAllText((Join-Path $release 'README.txt'), $readme, ([Text.UTF8Encoding]::new($false))) # 写说明
$startCmd = '@echo off' + "`r`n" + 'cd /d "%~dp0"' + "`r`n" + '"%~dp0XuVisionStudio_JavaEE.exe" --no-browser --port 18080' + "`r`n" # 启动脚本
[IO.File]::WriteAllText((Join-Path $release 'start-server.cmd'), $startCmd, ([Text.ASCIIEncoding]::new())) # 写启动脚本

# ---------------------------------------------------------------------------
# 6. jlink 运行时（失败就复制整个 JDK）
# ---------------------------------------------------------------------------
$runtime = Join-Path $release 'runtime' # 运行时目录
Log '用 jlink 裁剪运行时 …'
$modules = 'java.base,java.desktop,java.instrument,java.logging,java.management,java.naming,java.prefs,java.rmi,java.security.jgss,java.security.sasl,java.sql,java.sql.rowset,java.transaction.xa,java.xml,jdk.crypto.ec,jdk.unsupported,jdk.zipfs' # 模块集
& $jlink --add-modules $modules --strip-debug --no-header-files --no-man-pages --compress=2 --output $runtime 2>&1 | ForEach-Object { Log ('jlink: ' + $_) } # 裁剪
if ($LASTEXITCODE -ne 0 -or !(Test-Path (Join-Path $runtime 'bin\java.exe'))) { # 失败
    Log 'jlink 失败，改为复制整个 JDK'
    if (Test-Path $runtime) { Remove-Item $runtime -Recurse -Force } # 清残件
    Copy-Item $jdk $runtime -Recurse -Force # 整份复制
}
Log ('运行时大小：' + [math]::Round(((Get-ChildItem $runtime -Recurse -File | Measure-Object Length -Sum).Sum / 1MB), 1) + ' MB')

# ---------------------------------------------------------------------------
# 7. 编译原生启动器
# ---------------------------------------------------------------------------
Log '编译 C# 启动器 …'
$csc = 'C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe' # .NET Framework 4 编译器
if (!(Test-Path $csc)) { throw "缺少 csc：$csc" } # 检查
$ico = Join-Path $ws 'app.ico' # 图标
New-Item -ItemType Directory -Force $dist | Out-Null # dist
$exe = Join-Path $dist 'XuVisionStudio_JavaEE.exe' # 输出
& $csc /nologo /codepage:65001 /target:exe /platform:anycpu /optimize+ "/win32icon:$ico" "/out:$exe" (Join-Path $root 'launcher\XuJavaEELauncher.cs') 2>&1 | ForEach-Object { Log ('csc: ' + $_) } # 编译
if ($LASTEXITCODE -ne 0 -or !(Test-Path $exe)) { throw "csc 编译失败" } # 检查
Copy-Item $exe (Join-Path $release 'XuVisionStudio_JavaEE.exe') -Force # 发布目录也放一份
Log ('启动器大小：' + (Get-Item $exe).Length + ' 字节')

# ---------------------------------------------------------------------------
# 8. 真实 HTTP 自检
# ---------------------------------------------------------------------------
function Start-DevTomcat { # 启动开发 Tomcat
    $cp = (Join-Path $tomcat 'bin\bootstrap.jar') + ';' + (Join-Path $tomcat 'bin\tomcat-juli.jar') # classpath
    $env:CATALINA_HOME = $tomcat # 环境
    $env:CATALINA_BASE = $tomcat # 环境
    $env:CATALINA_TMPDIR = (Join-Path $tomcat 'temp') # 环境
    $logOut = Join-Path $root 'build\tomcat-console.log' # 控制台日志
    $argList = @( # java 参数
        '-Dcatalina.home="' + $tomcat + '"',
        '-Dcatalina.base="' + $tomcat + '"',
        '-Djava.io.tmpdir="' + (Join-Path $tomcat 'temp') + '"',
        '-Dfile.encoding=UTF-8',
        '-Djava.util.logging.config.file="' + (Join-Path $tomcat 'conf\logging.properties') + '"',
        '-Djava.util.logging.manager=org.apache.juli.ClassLoaderLogManager',
        '-classpath', ('"' + $cp + '"'),
        'org.apache.catalina.startup.Bootstrap', 'start'
    )
    $p = Start-Process -FilePath $java -ArgumentList $argList -WorkingDirectory $tomcat -PassThru -WindowStyle Hidden -RedirectStandardOutput $logOut -RedirectStandardError ($logOut + '.err') # 启动
    return $p # 返回进程
}

function Stop-ProcessTree([int]$processId) { # 结束进程树
    $oldEap = $ErrorActionPreference; $ErrorActionPreference = 'SilentlyContinue'; & taskkill /PID $processId /T /F 2>$null | Out-Null; $ErrorActionPreference = $oldEap # 强制
}

if (!$SkipVerify) { # 可选跳过
    Log '启动开发 Tomcat 做真实 HTTP 自检 …'
    $proc = Start-DevTomcat # 启动
    try { # 无论成败都停
        $base = 'http://127.0.0.1:18080/XuVisionStudio' # 基地址
        $ready = $false # 就绪标记
        for ($i = 0; $i -lt 120; $i++) { # 最多等 60 秒
            try { # 健康检查
                $h = Invoke-WebRequest -Uri ($base + '/api/health') -UseBasicParsing -TimeoutSec 3 # 请求
                if ($h.StatusCode -eq 200) { $ready = $true; break } # 就绪
            } catch { } # 继续等
            Start-Sleep -Milliseconds 500 # 半秒
        }
        if (!$ready) { throw 'Tomcat 未就绪，请查看 build\tomcat-console.log' } # 失败
        Log 'Tomcat 已就绪，开始接口验证'

        Add-Type -AssemblyName System.Net.Http # HTTP 客户端
        $handler = New-Object System.Net.Http.HttpClientHandler # 处理器
        $handler.CookieContainer = (New-Object System.Net.CookieContainer) # 会话 Cookie
        $client = New-Object System.Net.Http.HttpClient($handler) # 客户端
        $client.Timeout = [TimeSpan]::FromSeconds(180) # 超时

        function Get-XuText([string]$url) { # GET 文本
            $r = $client.GetAsync($url).Result # 请求
            if (!$r.IsSuccessStatusCode) { throw ("GET " + $url + " -> " + $r.StatusCode) } # 检查
            return $r.Content.ReadAsStringAsync().Result # 文本
        }
        function Post-XuJsonText([string]$url, [string]$json) { # POST JSON 文本
            $c = New-Object System.Net.Http.StringContent($json, [Text.Encoding]::UTF8, 'application/json') # 内容
            $r = $client.PostAsync($url, $c).Result # 请求
            $t = $r.Content.ReadAsStringAsync().Result # 文本
            if (!$r.IsSuccessStatusCode) { throw ("POST " + $url + " -> " + $r.StatusCode + " " + $t) } # 检查
            return $t # 返回
        }
        function Post-XuJsonBytes([string]$url, [string]$json, [string]$outFile) { # POST JSON 二进制
            $c = New-Object System.Net.Http.StringContent($json, [Text.Encoding]::UTF8, 'application/json') # 内容
            $r = $client.PostAsync($url, $c).Result # 请求
            $b = $r.Content.ReadAsByteArrayAsync().Result # 字节
            if (!$r.IsSuccessStatusCode) { throw ("POST " + $url + " -> " + $r.StatusCode + " " + [Text.Encoding]::UTF8.GetString($b)) } # 检查
            [IO.File]::WriteAllBytes($outFile, $b) # 落盘
            return $b # 返回
        }
        function Post-XuFile([string]$url, [string]$path) { # multipart 上传
            $mc = New-Object System.Net.Http.MultipartFormDataContent # 表单
            $bytes = [IO.File]::ReadAllBytes($path) # 文件字节
            $bc = New-Object System.Net.Http.ByteArrayContent(,$bytes) # 内容
            $bc.Headers.ContentType = [System.Net.Http.Headers.MediaTypeHeaderValue]::Parse('image/png') # MIME
            $mc.Add($bc, 'files[]', [IO.Path]::GetFileName($path)) # 加入
            $r = $client.PostAsync($url, $mc).Result # 请求
            $t = $r.Content.ReadAsStringAsync().Result # 文本
            if (!$r.IsSuccessStatusCode) { throw ("UPLOAD -> " + $r.StatusCode + " " + $t) } # 检查
            return $t # 返回
        }

        $homeHtml = Get-XuText ($base + '/') # 首页
        Log ('HTTP 首页：200，字符数 ' + $homeHtml.Length + '，含标题=' + $homeHtml.Contains('光影工坊')) # 状态与内容
        if (!$homeHtml.Contains('光影工坊')) { throw '首页内容异常' } # 检查

        $uploadJson = Post-XuFile ($base + '/api/upload') $demo # 上传
        $m = [regex]::Match($uploadJson, '"id"\s*:\s*"([0-9a-fA-F]{16})') # 取 id
        if (!$m.Success) { throw ('上传未返回 id：' + $uploadJson) } # 检查
        $id = $m.Groups[1].Value # id
        Log ('HTTP /api/upload：200，id=' + $id) # 状态与 id

        $previewBody = '{"id":"' + $id + '","params":{"filmStock":"kodak_portra_400","filmStrength":0.8,"exposure":0.2},"previewMaxEdge":900}' # 预览参数
        $previewBytes = Post-XuJsonBytes ($base + '/api/preview') $previewBody (Join-Path $root 'build\http_preview.jpg') # 预览
        $jpegOk = ($previewBytes.Length -gt 1000 -and $previewBytes[0] -eq 0xFF -and $previewBytes[1] -eq 0xD8) # JPEG 魔数
        Log ('HTTP /api/preview：200，' + $previewBytes.Length + ' 字节，JPEG=' + $jpegOk) # 状态与字节
        if (!$jpegOk) { throw '预览不是有效 JPEG' } # 检查

        $jpgBytes = Post-XuJsonBytes ($base + '/api/export') ('{"id":"' + $id + '","params":{},"format":"jpg","quality":92}') (Join-Path $root 'build\http_export.jpg') # JPG
        $pngBytes = Post-XuJsonBytes ($base + '/api/export') ('{"id":"' + $id + '","params":{},"format":"png"}') (Join-Path $root 'build\http_export.png') # PNG
        $tifBytes = Post-XuJsonBytes ($base + '/api/export') ('{"id":"' + $id + '","params":{},"format":"tif","bit16":true}') (Join-Path $root 'build\http_export16.tif') # TIFF16
        $cubeBytes = Post-XuJsonBytes ($base + '/api/export') ('{"id":"' + $id + '","params":{},"format":"cube"}') (Join-Path $root 'build\http_export.cube') # LUT
        $cubeText = [Text.Encoding]::UTF8.GetString($cubeBytes) # LUT 文本
        Log ('HTTP /api/export JPG：200，' + $jpgBytes.Length + ' 字节') # 状态与字节
        Log ('HTTP /api/export PNG：200，' + $pngBytes.Length + ' 字节') # 状态与字节
        Log ('HTTP /api/export TIFF16：200，' + $tifBytes.Length + ' 字节') # 状态与字节
        Log ('HTTP /api/export cube：200，' + $cubeBytes.Length + ' 字节，含 LUT_3D_SIZE 33=' + $cubeText.Contains('LUT_3D_SIZE 33')) # 状态与字节
        if ($jpgBytes.Length -lt 1000) { throw 'JPG 导出过小' } # 检查
        if ($pngBytes[0] -ne 0x89) { throw 'PNG 魔数不对' } # 检查
        if ($tifBytes[0] -ne 0x49 -or $tifBytes[1] -ne 0x49) { throw 'TIFF 魔数不对' } # 检查
        if (!$cubeText.Contains('LUT_3D_SIZE 33')) { throw 'LUT 内容不对' } # 检查

        $save = Post-XuJsonText ($base + '/api/preset') '{"op":"save","name":"build-log-test","params":{"exposure":0.33,"contrast":7}}' # 保存预设
        $list = Get-XuText ($base + '/api/preset') # 列表
        $got = Post-XuJsonText ($base + '/api/preset') '{"op":"get","name":"build-log-test"}' # 往返
        $del = Post-XuJsonText ($base + '/api/preset') '{"op":"delete","name":"build-log-test"}' # 删除
        Log ('HTTP /api/preset：200，保存=' + $save.Contains('"ok":true') + '，列表含预设=' + $list.Contains('build-log-test') + '，取回参数=' + $got.Contains('exposure')) # 状态与结果
        if (!$save.Contains('"ok":true') -or !$list.Contains('build-log-test') -or !$got.Contains('exposure')) { throw '预设往返失败' } # 检查
        if (!$del.Contains('"ok":true')) { throw '预设删除失败' } # 检查

        $stateText = Get-XuText ($base + '/api/state') # 状态
        Log ('HTTP /api/state：200，' + $stateText.Length + ' 字符，ok=' + $stateText.Contains('"ok":true')) # 状态与长度

        $imgRes = $client.GetAsync($base + '/api/image?id=' + $id + '&kind=thumb').Result # 原图缩略
        $imgBytes = $imgRes.Content.ReadAsByteArrayAsync().Result # 字节
        Log ('HTTP /api/image：' + [int]$imgRes.StatusCode + '，' + $imgBytes.Length + ' 字节，JPEG=' + ($imgBytes[0] -eq 0xFF -and $imgBytes[1] -eq 0xD8)) # 状态与字节
        if ([int]$imgRes.StatusCode -ne 200 -or $imgBytes.Length -lt 1000) { throw '/api/image 失败' } # 检查

        $batchText = Post-XuJsonText ($base + '/api/batch') ('{"ids":["' + $id + '"],"format":"jpg","quality":90}') # 批量
        Log ('HTTP /api/batch：200，ok=' + $batchText.Contains('"ok":true') + '，含结果=' + $batchText.Contains('"results"')) # 状态与结果
        if (!$batchText.Contains('"ok":true') -or !$batchText.Contains('"results"')) { throw '/api/batch 失败' } # 检查
    }
    finally { # 收尾
        Stop-ProcessTree $proc.Id # 结束
        Start-Sleep -Seconds 2 # 等端口释放
        Remove-Item Env:CATALINA_HOME -ErrorAction SilentlyContinue # 清环境
        Remove-Item Env:CATALINA_BASE -ErrorAction SilentlyContinue # 清环境
        Remove-Item Env:CATALINA_TMPDIR -ErrorAction SilentlyContinue # 清环境
    }

    # -----------------------------------------------------------------------
    # 9. 启动器自检（管线 / LUT / 服务）
    # -----------------------------------------------------------------------
    Log '运行启动器 --self-test / --lut-test / --server-test …'
    $selfJpg = Join-Path $root 'build\selftest_javaee.jpg' # 8 位输出
    $selfTif = Join-Path $root 'build\selftest_javaee16.tif' # 16 位输出
    $selfCube = Join-Path $root 'build\selftest_javaee.cube' # LUT 输出
    $out1 = & $exe --self-test $demo $selfJpg 2>&1 | Out-String # 管线
    $code1 = $LASTEXITCODE # 退出码
    Log ('--self-test 输出：' + $out1.Trim() + '（退出码 ' + $code1 + '）')
    if ($code1 -ne 0) { throw '--self-test 失败' } # 检查
    $out2 = & $exe --self-test $demo $selfTif --16bit 2>&1 | Out-String # 16 位
    $code2 = $LASTEXITCODE # 退出码
    Log ('--self-test --16bit 输出：' + $out2.Trim() + '（退出码 ' + $code2 + '）')
    if ($code2 -ne 0) { throw '--self-test --16bit 失败' } # 检查
    $out3 = & $exe --lut-test $selfCube 2>&1 | Out-String # LUT
    $code3 = $LASTEXITCODE # 退出码
    Log ('--lut-test 输出：' + $out3.Trim() + '（退出码 ' + $code3 + '）')
    if ($code3 -ne 0) { throw '--lut-test 失败' } # 检查
    $out4 = & $exe --server-test 2>&1 | Out-String # 服务自检
    $code4 = $LASTEXITCODE # 退出码
    Log ('--server-test 输出：' + $out4.Trim() + '（退出码 ' + $code4 + '）')
    if ($code4 -ne 0) { throw '--server-test 失败' } # 检查
}

# ---------------------------------------------------------------------------
# 9.5. 清理发布目录里的运行痕迹（会话、解压后的应用、日志）
Log '等待发布版 Tomcat 完全退出后清理运行痕迹 …'
Start-Sleep -Seconds 4 # 给 taskkill 与文件句柄释放留时间
$relTomcat = Join-Path $release 'tomcat10'
Remove-Item (Join-Path $relTomcat 'webapps\XuVisionStudio') -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item (Join-Path $relTomcat 'XuVisionStudioJavaEE') -Recurse -Force -ErrorAction SilentlyContinue
# 有些文件句柄释放慢，重试几次，确保解压目录与会话目录不进入 ZIP
for ($retry = 0; $retry -lt 5; $retry++) { # 最多重试五轮
    $exploded = Join-Path $relTomcat 'webapps\XuVisionStudio' # 解压目录
    $sessionDir = Join-Path $relTomcat 'XuVisionStudioJavaEE' # 会话目录
    if (!(Test-Path $exploded) -and !(Test-Path $sessionDir)) { break } # 都清掉了
    Start-Sleep -Seconds 2 # 等句柄
    Remove-Item $exploded -Recurse -Force -ErrorAction SilentlyContinue # 再删
    Remove-Item $sessionDir -Recurse -Force -ErrorAction SilentlyContinue # 再删
} # 结束重试
Get-ChildItem (Join-Path $relTomcat 'logs') -ErrorAction SilentlyContinue | Remove-Item -Force -ErrorAction SilentlyContinue
Get-ChildItem (Join-Path $relTomcat 'temp') -ErrorAction SilentlyContinue | Remove-Item -Recurse -Force -ErrorAction SilentlyContinue
Get-ChildItem (Join-Path $relTomcat 'work') -ErrorAction SilentlyContinue | Remove-Item -Recurse -Force -ErrorAction SilentlyContinue
$webappsLeft = (Get-ChildItem (Join-Path $relTomcat 'webapps') -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Name) -join ', '
Log ('发布目录 webapps 清理后：' + $webappsLeft) # 只应剩 XuVisionStudio.war
if (Test-Path (Join-Path $relTomcat 'webapps\XuVisionStudio')) { throw '发布目录仍有解压应用，拒绝打包' } # 防止脏包
if (Test-Path (Join-Path $relTomcat 'XuVisionStudioJavaEE')) { throw '发布目录仍有会话数据，拒绝打包' } # 防止脏包

# 10. 打包 dist/XuVisionStudio_JavaEE.zip
# ---------------------------------------------------------------------------
Log '打包 dist/XuVisionStudio_JavaEE.zip …'
$zipOut = Join-Path $dist 'XuVisionStudio_JavaEE.zip' # 输出
if (Test-Path $zipOut) { Remove-Item $zipOut -Force } # 旧包
$stage = Join-Path $root 'build\zipstage' # 暂存
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force } # 清
New-Item -ItemType Directory -Force $stage | Out-Null # 新建
Copy-Item $warPath (Join-Path $stage $warName) -Force # WAR
Copy-Item (Join-Path $release 'README.txt') (Join-Path $stage 'README.txt') -Force # 说明
Compress-Archive -Path (Join-Path $release '*'), (Join-Path $stage '*') -DestinationPath $zipOut -CompressionLevel Optimal -Force # 打包
Log ('ZIP 大小：' + (Get-Item $zipOut).Length + ' 字节')

Log '===== 构建完成 ====='
Log ('EXE：' + $exe)
Log ('发布目录：' + $release)
Log ('ZIP：' + $zipOut)
