# =============================================================================
# build_apk.ps1 —— 徐某的手工 Android 构建脚本（不联网、不依赖 Gradle 插件）
# 工具链：aapt2 -> javac -> d8 -> zip(classes.dex) -> zipalign -> apksigner
# 用法：powershell -ExecutionPolicy Bypass -File .\build_apk.ps1
# =============================================================================
$ErrorActionPreference = "Stop"                                                 # 徐某让任何一步失败都立刻停手
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12  # 老机器上先开 TLS1.2，虽然本脚本并不联网

$VersionDir = Split-Path -Parent $MyInvocation.MyCommand.Path                   # 版本目录
$Root = Split-Path -Parent (Split-Path -Parent $VersionDir)                     # 仓库根
$Sdk = "C:\Users\Happy\AppData\Local\Android\Sdk"                               # Android SDK
$BuildTools = Join-Path $Sdk "build-tools\36.1.0"                                # 构建工具版本
$AndroidJar = Join-Path $Sdk "platforms\android-33\android.jar"                  # compileSdk 33
$JavaHome = "C:\jdk17-tmp\jdk-17.0.21+9"                                        # JDK 17
$env:JAVA_HOME = $JavaHome                                                      # d8/apksigner 都靠 JAVA_HOME 找 java
$env:PATH = "$JavaHome\bin;$env:PATH"                                           # 顺手把 java 放进 PATH
$Javac = Join-Path $JavaHome "bin\javac.exe"                                    # javac
$Jar = Join-Path $JavaHome "bin\jar.exe"                                        # jar（用来往 APK 里塞 classes.dex）
$Keytool = Join-Path $JavaHome "bin\keytool.exe"                                # keytool
$Aapt2 = Join-Path $BuildTools "aapt2.exe"                                      # aapt2
$D8 = Join-Path $BuildTools "d8.bat"                                            # d8
$ZipAlign = Join-Path $BuildTools "zipalign.exe"                                # zipalign
$ApkSigner = Join-Path $BuildTools "apksigner.bat"                              # apksigner

$Build = Join-Path $VersionDir "build"                                          # 构建目录
$ResZip = Join-Path $Build "res.zip"                                            # 编译资源包
$GenDir = Join-Path $Build "gen"                                                # R.java
$ClassesDir = Join-Path $Build "classes"                                        # class 文件
$DexDir = Join-Path $Build "dex"                                                # dex
$Unsigned = Join-Path $Build "app-unsigned.apk"                                 # 未签名 APK（发行）
$Aligned = Join-Path $Build "app-aligned.apk"                                   # 对齐后 APK（发行）
$UnsignedDebug = Join-Path $Build "app-unsigned-debug.apk"                      # 未签名 APK（调试）
$AlignedDebug = Join-Path $Build "app-aligned-debug.apk"                        # 对齐后 APK（调试）
$Dist = Join-Path $Root "dist"                                                  # 交付目录
$ReleaseKs = Join-Path $VersionDir "XuVisionAndroid.keystore"                   # 发行密钥库
$DebugKs = Join-Path $VersionDir "XuVisionAndroid.debug.keystore"               # 调试密钥库
$StorePass = "XuVision2026!"                                                    # 发行密码（README 同步写明）
$KeyPass = "XuVision2026!"                                                      # 发行私钥密码
$Alias = "xuvision"                                                             # 发行别名

Write-Host "== 清理构建目录 ==" -ForegroundColor Cyan                           # 徐某先擦干净工作台
foreach ($dir in @($Build, $GenDir, $ClassesDir, $DexDir)) {                    # 逐个目录
    if (Test-Path $dir) { Remove-Item $dir -Recurse -Force }                    # 删除旧产物
}                                                                               # 循环结束
New-Item -ItemType Directory -Force $Build, $GenDir, $ClassesDir, $DexDir, $Dist | Out-Null  # 重建目录

Write-Host "== 1/8 aapt2 编译资源 ==" -ForegroundColor Cyan                     # 资源
& $Aapt2 compile --dir (Join-Path $VersionDir "app\src\main\res") -o $ResZip     # 编译 res
if ($LASTEXITCODE -ne 0) { throw "aapt2 compile 失败" }                         # 检查

Write-Host "== 2/8 aapt2 链接与生成 R.java ==" -ForegroundColor Cyan             # 链接
& $Aapt2 link -o $Unsigned -I $AndroidJar --manifest (Join-Path $VersionDir "app\src\main\AndroidManifest.xml") -R $ResZip --java $GenDir --min-sdk-version 28 --target-sdk-version 33 --version-code 1 --version-name 1.0.0 --auto-add-overlay  # 发行链接
if ($LASTEXITCODE -ne 0) { throw "aapt2 link 失败" }                            # 检查
& $Aapt2 link -o $UnsignedDebug -I $AndroidJar --manifest (Join-Path $VersionDir "app\src\main\AndroidManifest.xml") -R $ResZip --java $GenDir --min-sdk-version 28 --target-sdk-version 33 --version-code 1 --version-name 1.0.0 --auto-add-overlay --debug-mode  # 调试链接（写入 debuggable=true）
if ($LASTEXITCODE -ne 0) { throw "aapt2 link 调试失败" }                        # 检查

Write-Host "== 3/8 javac 编译 Java 源码 ==" -ForegroundColor Cyan                # Java
$Sources = @(Get-ChildItem (Join-Path $VersionDir "app\src\main\java") -Recurse -Filter *.java | ForEach-Object { $_.FullName })  # 全部源码
$Sources += @(Get-ChildItem $GenDir -Recurse -Filter *.java | ForEach-Object { $_.FullName })                                        # R.java
& $Javac -encoding UTF-8 -source 8 -target 8 -classpath $AndroidJar -d $ClassesDir $Sources                                       # 编译（lambda 需要 JDK 的 metafactory，所以不用 bootclasspath）
if ($LASTEXITCODE -ne 0) { throw "javac 失败" }                                 # 检查

Write-Host "== 4/8 d8 生成 dex ==" -ForegroundColor Cyan                        # dex
$ClassFiles = @(Get-ChildItem $ClassesDir -Recurse -Filter *.class | ForEach-Object { $_.FullName })  # class 列表
& $D8 --min-api 28 --lib $AndroidJar --output $DexDir $ClassFiles               # 转 dex
if ($LASTEXITCODE -ne 0) { throw "d8 失败" }                                    # 检查

Write-Host "== 5/8 把 classes.dex 装进 APK ==" -ForegroundColor Cyan            # 装 dex
& $Jar uf $Unsigned -C $DexDir "classes.dex"                                    # 发行包装 dex
if ($LASTEXITCODE -ne 0) { throw "打包 dex 失败" }                              # 检查
& $Jar uf $UnsignedDebug -C $DexDir "classes.dex"                               # 调试包装 dex
if ($LASTEXITCODE -ne 0) { throw "打包调试 dex 失败" }                          # 检查

Write-Host "== 6/8 zipalign ==" -ForegroundColor Cyan                           # 对齐
& $ZipAlign -f -p 4 $Unsigned $Aligned                                          # 发行对齐
if ($LASTEXITCODE -ne 0) { throw "zipalign 失败" }                              # 检查
& $ZipAlign -f -p 4 $UnsignedDebug $AlignedDebug                                # 调试对齐
if ($LASTEXITCODE -ne 0) { throw "zipalign 调试失败" }                          # 检查

Write-Host "== 7/8 生成密钥库 ==" -ForegroundColor Cyan                         # 密钥
if (-not (Test-Path $ReleaseKs)) {                                              # 发行密钥
    & $Keytool -genkeypair -keystore $ReleaseKs -alias $Alias -keyalg RSA -keysize 2048 -validity 365250 -storepass $StorePass -keypass $KeyPass -dname "CN=徐某, OU=XuVision Studio, O=XuMou Studio, L=Shanghai, ST=Shanghai, C=CN"  # 1000 年
    if ($LASTEXITCODE -ne 0) { throw "生成发行密钥失败" }                        # 检查
}                                                                               # 判断结束
if (-not (Test-Path $DebugKs)) {                                                # 调试密钥
    & $Keytool -genkeypair -keystore $DebugKs -alias androiddebugkey -keyalg RSA -keysize 2048 -validity 36500 -storepass android -keypass android -dname "CN=Android Debug, O=Android, C=US"  # 100 年
    if ($LASTEXITCODE -ne 0) { throw "生成调试密钥失败" }                        # 检查
}                                                                               # 判断结束

Write-Host "== 8/8 签名并复制到 dist ==" -ForegroundColor Cyan                   # 签名
$DebugApk = Join-Path $Build "XuVisionStudio_Android_debug.apk"                 # 调试产物
$ReleaseApk = Join-Path $Build "XuVisionStudio_Android_release.apk"             # 发行产物
& $ApkSigner sign --ks $DebugKs --ks-key-alias androiddebugkey --ks-pass pass:android --key-pass pass:android --min-sdk-version 28 --v1-signing-enabled true --v2-signing-enabled true --v3-signing-enabled true --out $DebugApk $AlignedDebug  # 调试签名（debuggable=true）
if ($LASTEXITCODE -ne 0) { throw "调试签名失败" }                                # 检查
& $ApkSigner sign --ks $ReleaseKs --ks-key-alias $Alias --ks-pass "pass:$StorePass" --key-pass "pass:$KeyPass" --min-sdk-version 28 --v1-signing-enabled true --v2-signing-enabled true --v3-signing-enabled true --out $ReleaseApk $Aligned  # 发行签名
if ($LASTEXITCODE -ne 0) { throw "发行签名失败" }                                # 检查
Copy-Item $DebugApk (Join-Path $Dist "XuVisionStudio_Android_debug.apk") -Force  # 交付调试
Copy-Item $ReleaseApk (Join-Path $Dist "XuVisionStudio_Android_release.apk") -Force  # 交付发行

Write-Host "== 构建完成 ==" -ForegroundColor Green                               # 完成
Get-Item $DebugApk, $ReleaseApk | Select-Object Name, Length                    # 列出大小
