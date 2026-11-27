# =============================================================================
# build.ps1 —— 光影工坊仓颉版构建脚本（作者：徐某）
# 作用：设置仓颉环境 → 调 cjc 编译链接（静态运行库 + GDI+）→ 产出单文件 EXE
# → 复制到 dist → 跑一次无界面自检，并把全部真实输出写入 build.log。
# 用法：powershell -ExecutionPolicy Bypass -File build.ps1
# =============================================================================

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Definition
$log = Join-Path $root 'build.log'
$build = Join-Path $root 'build'
$workspace = Split-Path -Parent (Split-Path -Parent $root)
$dist = Join-Path $workspace 'dist'
$outExe = Join-Path $build 'XuVisionStudio_Cangjie.exe'

# 清空日志并写入时间
"==== XuVision Studio Cangjie build $(Get-Date -Format s) ====" | Out-File -FilePath $log -Encoding utf8

# 定位仓颉 SDK：优先环境变量，其次 C:\cangjie
$cjHome = $env:CANGJIE_HOME
if ([string]::IsNullOrWhiteSpace($cjHome)) { $cjHome = 'C:\cangjie' }
"SDK: $cjHome" | Out-File -FilePath $log -Append -Encoding utf8

# 设置环境变量
$env:CANGJIE_HOME = $cjHome
$env:Path = "$cjHome\runtime\lib\windows_x86_64_cjnative;$cjHome\lib\windows_x86_64_cjnative;$cjHome\bin;$cjHome\tools\bin;$cjHome\tools\lib;" + $env:Path

# 源文件清单（模块化）
$sources = @(
  'src\main.cj', 'src\xu_common.cj', 'src\xu_params.cj', 'src\xu_image.cj',
  'src\xu_ops.cj', 'src\xu_ops_color.cj', 'src\xu_film.cj', 'src\xu_engine.cj',
  'src\xu_ui.cj', 'src\xu_page.cj'
) | ForEach-Object { Join-Path $root $_ }

if (-not (Test-Path $build)) { New-Item -ItemType Directory -Path $build | Out-Null }
if (-not (Test-Path $dist)) { New-Item -ItemType Directory -Path $dist | Out-Null }

# 真实执行的编译命令：-O2 优化、--static 静态链接运行库、GDI+ 导入库
$cjc = Join-Path $cjHome 'bin\cjc.exe'
$argsList = @('-O2', '--static', '-Woff', 'unused', '-Woff', 'deprecated') + $sources + @(
  '-L', 'C:\Windows\System32', '-l', 'gdiplus', '-o', $outExe
)
"COMMAND: $cjc $($argsList -join ' ')" | Out-File -FilePath $log -Append -Encoding utf8

# 执行编译
$output = & $cjc @argsList 2>&1
$code = $LASTEXITCODE
$output | Out-File -FilePath $log -Append -Encoding utf8
"EXITCODE: $code" | Out-File -FilePath $log -Append -Encoding utf8
if ($code -ne 0) { Write-Host '编译失败，详见 build.log'; exit $code }

# 版本与产物信息
(& $cjc --version 2>&1) | Out-File -FilePath $log -Append -Encoding utf8
if (Test-Path $outExe) {
  $item = Get-Item $outExe
  "PRODUCT: $($item.FullName) $($item.Length) bytes" | Out-File -FilePath $log -Append -Encoding utf8
} else {
  'PRODUCT missing' | Out-File -FilePath $log -Append -Encoding utf8
  exit 2
}

# 复制到 dist（单文件，无需伴随运行库）
$distExe = Join-Path $dist 'XuVisionStudio_Cangjie.exe'
Copy-Item -Path $outExe -Destination $distExe -Force
"COPIED: $distExe" | Out-File -FilePath $log -Append -Encoding utf8

# 无界面自检：跑完整管线，输出 SELF_TEST_OK
$sample = Join-Path (Split-Path -Parent $root) 'v03_c_win32\sample.jpg'
if (Test-Path $sample) {
  $stOut = Join-Path $build 'selftest.png'
  $stLog = & $outExe '--self-test' $sample $stOut 2>&1
  "SELFTEST: $stLog" | Out-File -FilePath $log -Append -Encoding utf8
  "SELFTEST_EXIT: $LASTEXITCODE" | Out-File -FilePath $log -Append -Encoding utf8
}

# 输出摘要
Write-Host '构建完成：'
Get-Item $distExe | Select-Object FullName, Length
