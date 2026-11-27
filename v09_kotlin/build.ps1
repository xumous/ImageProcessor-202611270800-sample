# =============================================================================
# build.ps1 —— 光影工坊 XuVision Studio · Kotlin 版完整可复现构建脚本（作者：徐某）
# 流程：javac 编译 Java 引擎 → kotlinc 编译 Kotlin UI → 打胖 jar（含 stdlib）
#       → jlink 裁剪运行时（失败则整体复制 JDK）→ 组装 release 文件夹
#       → csc 编译 release 内启动器与 dist 根启动器（带 app.ico）。
# 所有中间产物与日志都留在 versions/v09_kotlin/build 下，方便复核。
# =============================================================================

$ErrorActionPreference = 'Continue'                               # 让原生命令的 stderr 警告不直接中断，由退出码判定
$root = Split-Path -Parent $MyInvocation.MyCommand.Path           # 脚本所在目录（v09_kotlin）
Set-Location $root                                                # 切到版本目录
$log = Join-Path $root 'build.log'                                # 构建日志
if (Test-Path $log) { Remove-Item $log -Force }                   # 每次重新记录
function Log($text) {                                             # 徐某的小日志函数
    $line = "[{0}] {1}" -f (Get-Date -Format 'HH:mm:ss'), $text   # 加时间戳
    Write-Host $line                                              # 控制台可见
    Add-Content -Path $log -Value $line -Encoding UTF8            # 同时写日志文件
}

$env:JAVA_HOME = 'C:\jdk17-tmp\jdk-17.0.21+9'                     # 探明的 JDK 17
$env:PATH = "$env:JAVA_HOME\bin;$env:PATH"                        # 让 java/javac/jlink/jpackage 可用
$env:JAVA_OPTS = '-Xmx1200M -Xms128M'                             # kotlinc.bat 会把 JAVA_OPTS 传给 JVM，限制编译器堆
$kotlinc = Join-Path $root 'tools\kotlinc\bin\kotlinc.bat'        # Kotlin 编译器
$csc = 'C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe'  # .NET Framework 自带 C# 编译器
$icon = Join-Path $root '..\..\app.ico'                            # 唯一图标来源
$build = Join-Path $root 'build'                                  # 构建目录
$classes = Join-Path $build 'classes'                             # class 输出
$jarinput = Join-Path $build 'jarinput'                           # jar 输入
$jarPath = Join-Path $jarinput 'XuVisionStudio_Kotlin.jar'        # 应用 jar
$runtime = Join-Path $build 'runtime'                             # jlink 运行时
$release = Join-Path $build 'release\XuVisionStudio_Kotlin_release' # release 文件夹
$dist = Join-Path $root '..\..\dist'                              # 仓库根 dist

Log "=== 光影工坊 XuVision Studio Kotlin 版构建开始 ==="
Log "root=$root"
if (!(Test-Path $kotlinc)) { Log "缺少 Kotlin 编译器：$kotlinc"; throw 'kotlinc missing' } # 提前检查
if (!(Test-Path $csc)) { Log "缺少 csc：$csc"; throw 'csc missing' }                       # 提前检查
if (!(Test-Path $icon)) { Log "缺少图标：$icon"; throw 'icon missing' }                     # 提前检查

# 1) 清理并建目录
Remove-Item -Recurse -Force $classes, $jarinput, $runtime, (Join-Path $build 'release') -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $classes, $jarinput | Out-Null
Log "清理完成，准备编译"

# 2) javac 编译 Java 引擎（保留原有逐行中文注释）
$javaFiles = Get-ChildItem (Join-Path $root 'src\xuvision\*.java') | ForEach-Object { $_.FullName }
Log "javac 编译 $($javaFiles.Count) 个 Java 引擎文件"
& javac -encoding UTF-8 -d $classes $javaFiles 2>&1 | Tee-Object -FilePath $log -Append
if ($LASTEXITCODE -ne 0) { Log "javac 失败，退出码 $LASTEXITCODE"; throw 'javac failed' }
Log "javac 成功"

# 3) kotlinc 编译 Kotlin UI（classpath 指向 Java 输出）
$ktFiles = Get-ChildItem (Join-Path $root 'src\xuvision\*.kt') | ForEach-Object { $_.FullName }
Log "kotlinc 编译 $($ktFiles.Count) 个 Kotlin 文件"
& $kotlinc -jvm-target 17 -classpath $classes -d $classes $ktFiles 2>&1 | Tee-Object -FilePath $log -Append
if ($LASTEXITCODE -ne 0) { Log "kotlinc 失败，退出码 $LASTEXITCODE"; throw 'kotlinc failed' }
Log "kotlinc 成功"

# 4) 打胖 jar：把 kotlin-stdlib 解进 classes，再整体打成一个 jar
$stdlib = Join-Path $root 'tools\kotlinc\lib\kotlin-stdlib.jar'
if (!(Test-Path $stdlib)) { Log "缺少 kotlin-stdlib.jar"; throw 'stdlib missing' } # 提前检查
Push-Location $classes                                            # 进 classes 目录
& jar xf $stdlib 2>&1 | Tee-Object -FilePath $log -Append          # 解出 stdlib
Pop-Location                                                      # 回到版本目录
if ($LASTEXITCODE -ne 0) { Log "解压 stdlib 失败"; throw 'unzip stdlib failed' }
& jar --create --file $jarPath --main-class xuvision.MainKt -C $classes . 2>&1 | Tee-Object -FilePath $log -Append
if ($LASTEXITCODE -ne 0) { Log "打 jar 失败"; throw 'jar failed' }
Log "jar 完成：$jarPath（$((Get-Item $jarPath).Length) 字节）"

# 5) jlink 裁剪运行时；失败就整体复制 JDK
Log "jlink 裁剪运行时"
& jlink --add-modules java.base,java.desktop,java.logging,java.xml,java.prefs,jdk.unsupported `
    --strip-debug --no-header-files --no-man-pages --compress=2 --output $runtime 2>&1 | Tee-Object -FilePath $log -Append
if ($LASTEXITCODE -ne 0 -or !(Test-Path (Join-Path $runtime 'bin\java.exe'))) {   # jlink 失败
    Log "jlink 失败或产物不完整，改为整体复制 JDK 目录"
    Remove-Item -Recurse -Force $runtime -ErrorAction SilentlyContinue            # 清掉半成品
    Copy-Item -Recurse $env:JAVA_HOME $runtime                                    # 整体复制
}
if (!(Test-Path (Join-Path $runtime 'bin\java.exe'))) { Log "运行时仍缺失 java.exe"; throw 'runtime missing' }
Log "运行时就绪：$runtime"

# 6) 组装 release 文件夹
New-Item -ItemType Directory -Force $release, (Join-Path $release 'app') | Out-Null
Copy-Item $jarPath (Join-Path $release 'app\XuVisionStudio_Kotlin.jar') -Force     # 应用 jar
Copy-Item -Recurse $runtime (Join-Path $release 'runtime')                        # 运行时
Log "release 目录已组装"

# 7) 编译 release 内启动器（ReleaseLauncher）
$releaseExe = Join-Path $release 'XuVisionStudio_Kotlin.exe'                        # release 启动器路径
$launcherCs = Join-Path $root 'launcher\Launcher.cs'                               # 启动器源码
$cscArgs = @('/nologo', '/codepage:65001', '/target:exe', '/main:XuVisionKotlin.ReleaseLauncher',
    "/out:$releaseExe", "/win32icon:$icon", '/reference:System.Windows.Forms.dll', $launcherCs) # 参数数组
& $csc $cscArgs 2>&1 | Tee-Object -FilePath $log -Append
if ($LASTEXITCODE -ne 0) { Log "release 启动器编译失败"; throw 'csc release failed' }
Log "release 启动器编译成功"

# 8) 复制到 dist
New-Item -ItemType Directory -Force $dist | Out-Null                              # 确保 dist 存在
Remove-Item -Recurse -Force (Join-Path $dist 'XuVisionStudio_Kotlin_release'), (Join-Path $dist 'XuVisionStudio_Kotlin.exe') -ErrorAction SilentlyContinue
Copy-Item -Recurse $release (Join-Path $dist 'XuVisionStudio_Kotlin_release')      # 整个运行时文件夹
Log "release 复制到 dist"

# 9) 编译 dist 根启动器（Launcher）
$distExe = Join-Path $dist 'XuVisionStudio_Kotlin.exe'                            # dist 启动器路径
$distCscArgs = @('/nologo', '/codepage:65001', '/target:exe', '/main:XuVisionKotlin.Launcher',
    "/out:$distExe", "/win32icon:$icon", '/reference:System.Windows.Forms.dll', $launcherCs) # 参数数组
& $csc $distCscArgs 2>&1 | Tee-Object -FilePath $log -Append
if ($LASTEXITCODE -ne 0) { Log "dist 启动器编译失败"; throw 'csc dist failed' }
Log "dist 启动器编译成功"

# 10) 汇报产物
$exe = Join-Path $dist 'XuVisionStudio_Kotlin.exe'
$relExe = Join-Path $dist 'XuVisionStudio_Kotlin_release\XuVisionStudio_Kotlin.exe'
Log "dist 启动器：$exe（$((Get-Item $exe).Length) 字节）"
Log "release 启动器：$relExe（$((Get-Item $relExe).Length) 字节）"
Log "runtime 大小：$((Get-ChildItem (Join-Path $dist 'XuVisionStudio_Kotlin_release\runtime') -Recurse -File | Measure-Object Length -Sum).Sum) 字节"
Log "=== 构建完成 ==="
