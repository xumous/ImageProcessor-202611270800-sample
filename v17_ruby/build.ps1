# =============================================================================
# build.ps1 —— 打包 XuVision Studio Ruby 版
# 作者：徐某
# 说明：把 Ruby 3.3 运行时 + 源码 + 图标收进 dist\XuVisionStudio_Ruby_release，
#       再用 .NET Framework csc 编译 dist\XuVisionStudio_Ruby.exe 作为原生启动器。
#       不写系统目录、不写注册表；GUI 用 rubyw.exe，自检用 ruby.exe。
# 用法：在任意目录执行 powershell -ExecutionPolicy Bypass -File versions\v17_ruby\build.ps1
# =============================================================================

$ErrorActionPreference = 'Stop'                                                # 徐某写下这一行：出错即停
$versionDir = $PSScriptRoot                                                    # 徐某写下这一行：本版本目录
$root = Split-Path (Split-Path $versionDir -Parent) -Parent                    # 徐某写下这一行：工作区根
$dist = Join-Path $root 'dist'                                                 # 徐某写下这一行：dist
$release = Join-Path $dist 'XuVisionStudio_Ruby_release'                       # 徐某写下这一行：release 目录
$log = Join-Path $versionDir 'build.log'                                       # 徐某写下这一行：构建日志

"=== XuVision Studio Ruby build $(Get-Date -Format s) ===" | Set-Content -Encoding UTF8 $log # 徐某写下这一行：日志头
function Say($text) {                                                          # 徐某写下这一行：同时输出与记录
  Write-Host $text                                                             # 徐某写下这一行：控制台
  Add-Content -Encoding UTF8 $log $text                                        # 徐某写下这一行：日志
}

$rubyRoot = 'C:\ruby33'                                                        # 徐某写下这一行：默认运行时
if (-not (Test-Path (Join-Path $rubyRoot 'bin\ruby.exe'))) {                    # 徐某写下这一行：找不到就查 PATH
  $cmd = Get-Command ruby -ErrorAction SilentlyContinue                        # 徐某写下这一行：PATH 中的 ruby
  if ($cmd) { $rubyRoot = Split-Path (Split-Path $cmd.Source -Parent) -Parent } # 徐某写下这一行：推根目录
}
if (-not (Test-Path (Join-Path $rubyRoot 'bin\ruby.exe'))) { throw '找不到 Ruby 运行时' } # 徐某写下这一行：失败
Say "ruby root: $rubyRoot"                                                     # 徐某写下这一行：记录

if (Test-Path $release) {                                                      # 徐某写下这一行：清旧（逐项，避免整目录锁）
  Get-ChildItem $release -Force | ForEach-Object {                             # 徐某写下这一行：逐项
    Remove-Item -Recurse -Force $_.FullName -ErrorAction SilentlyContinue      # 徐某写下这一行：删；被占用就跳过
  }
}                                                                              # 徐某写下这一行：结束清理
New-Item -ItemType Directory -Force $release | Out-Null                        # 徐某写下这一行：建目录
$rubyDst = Join-Path $release 'ruby'                                           # 徐某写下这一行：运行时目标
$appDst = Join-Path $release 'app'                                             # 徐某写下这一行：源码目标
New-Item -ItemType Directory -Force (Join-Path $rubyDst 'bin') | Out-Null       # 徐某写下这一行：bin
New-Item -ItemType Directory -Force (Join-Path $rubyDst 'lib') | Out-Null       # 徐某写下这一行：lib
New-Item -ItemType Directory -Force $appDst | Out-Null                         # 徐某写下这一行：app

Say '复制 Ruby 可执行文件…'                                                     # 徐某写下这一行：提示
Copy-Item (Join-Path $rubyRoot 'bin\ruby.exe') (Join-Path $rubyDst 'bin') -Force # 徐某写下这一行：ruby
Copy-Item (Join-Path $rubyRoot 'bin\rubyw.exe') (Join-Path $rubyDst 'bin') -Force # 徐某写下这一行：rubyw
Copy-Item (Join-Path $rubyRoot 'bin\*.dll') (Join-Path $rubyDst 'bin') -Force     # 徐某写下这一行：运行时 DLL
$builtin = Join-Path $rubyRoot 'bin\ruby_builtin_dlls'                           # 徐某写下这一行：内置 DLL 目录
if (Test-Path $builtin) { Copy-Item $builtin (Join-Path $rubyDst 'bin') -Recurse -Force } # 徐某写下这一行：复制

Say '复制 Ruby 标准库与默认 gems…'                                               # 徐某写下这一行：提示
Copy-Item (Join-Path $rubyRoot 'lib\ruby') (Join-Path $rubyDst 'lib') -Recurse -Force # 徐某写下这一行：整份 stdlib
Copy-Item (Join-Path $rubyRoot 'lib\ruby\gems') (Join-Path $rubyDst 'lib\ruby') -Recurse -Force -ErrorAction SilentlyContinue # 徐某写下这一行：默认 gems

Say '复制应用源码…'                                                             # 徐某写下这一行：提示
Copy-Item (Join-Path $versionDir 'main.rb') $appDst -Force                       # 徐某写下这一行：入口
Copy-Item (Join-Path $versionDir 'lib') $appDst -Recurse -Force                  # 徐某写下这一行：模块
Copy-Item (Join-Path $versionDir 'ui') $appDst -Recurse -Force                   # 徐某写下这一行：界面
$iconSrc = Join-Path $root 'app.ico'                                             # 徐某写下这一行：图标
if (Test-Path $iconSrc) { Copy-Item $iconSrc $appDst -Force }                    # 徐某写下这一行：图标随包

$csc = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'      # 徐某写下这一行：csc 路径
if (-not (Test-Path $csc)) { $csc = Join-Path $env:WINDIR 'Microsoft.NET\Framework\v4.0.30319\csc.exe' } # 徐某写下这一行：32 位兜底
if (-not (Test-Path $csc)) { throw '找不到 csc.exe' }                            # 徐某写下这一行：失败
Say "csc: $csc"                                                                 # 徐某写下这一行：记录
$exe = Join-Path $dist 'XuVisionStudio_Ruby.exe'                                # 徐某写下这一行：产物
$launcher = Join-Path $versionDir 'launcher\Launcher.cs'                        # 徐某写下这一行：启动器源码
$args = @('/nologo', '/target:winexe', '/platform:x64', '/optimize+')           # 徐某写下这一行：编译参数
if (Test-Path $iconSrc) { $args += "/win32icon:$iconSrc" }                       # 徐某写下这一行：图标
$args += "/out:$exe"                                                             # 徐某写下这一行：输出
$args += $launcher                                                               # 徐某写下这一行：输入
& $csc @args 2>&1 | Tee-Object -FilePath $log -Append                            # 徐某写下这一行：编译
if ($LASTEXITCODE -ne 0) { throw "csc 失败：$LASTEXITCODE" }                      # 徐某写下这一行：失败

$size = (Get-ChildItem $release -Recurse -File | Measure-Object Length -Sum).Sum # 徐某写下这一行：release 大小
$hash = (Get-FileHash $exe -Algorithm SHA256).Hash                              # 徐某写下这一行：EXE 哈希
Say ("EXE: {0}  {1:N0} bytes  SHA256 {2}" -f $exe, (Get-Item $exe).Length, $hash) # 徐某写下这一行：输出
Say ("release: {0}  {1:N0} bytes" -f $release, $size)                           # 徐某写下这一行：输出
Say 'DONE'                                                                      # 徐某写下这一行：完成


