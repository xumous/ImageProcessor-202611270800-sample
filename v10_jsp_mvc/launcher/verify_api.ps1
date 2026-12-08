# =============================================================================
# verify_api.ps1 —— 对运行中的 JSP 服务做补充接口验证（作者：徐某）
# 覆盖：demo、batch、batch zip、autowb、preset export/import、image。
# 用法：powershell -ExecutionPolicy Bypass -File verify_api.ps1 -Base http://127.0.0.1:18080/XuVisionStudio
# =============================================================================
param(
    [string]$Base = 'http://127.0.0.1:18080/XuVisionStudio',
    [string]$LogPath = ''
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Net.Http
$handler = New-Object System.Net.Http.HttpClientHandler
$handler.CookieContainer = (New-Object System.Net.CookieContainer)
$client = New-Object System.Net.Http.HttpClient($handler)
$client.Timeout = [TimeSpan]::FromSeconds(180)

function Log([string]$m) {
    Write-Host $m
    if ($LogPath -ne '') { Add-Content -Path $LogPath -Value ('[' + (Get-Date -Format 'yyyy-MM-dd HH:mm:ss') + '] ' + $m) -Encoding UTF8 }
}
function Get-Text([string]$u) { $r = $client.GetAsync($u).Result; if (!$r.IsSuccessStatusCode) { throw "GET $u -> $($r.StatusCode)" }; return $r.Content.ReadAsStringAsync().Result }
function Get-Bytes([string]$u) { $r = $client.GetAsync($u).Result; if (!$r.IsSuccessStatusCode) { throw "GET $u -> $($r.StatusCode)" }; return $r.Content.ReadAsByteArrayAsync().Result }
function Post-Text([string]$u, [string]$j) { $c = New-Object System.Net.Http.StringContent($j, [Text.Encoding]::UTF8, 'application/json'); $r = $client.PostAsync($u, $c).Result; $t = $r.Content.ReadAsStringAsync().Result; if (!$r.IsSuccessStatusCode) { throw "POST $u -> $($r.StatusCode) $t" }; return $t }
function Post-Bytes([string]$u, [string]$j) { $c = New-Object System.Net.Http.StringContent($j, [Text.Encoding]::UTF8, 'application/json'); $r = $client.PostAsync($u, $c).Result; $b = $r.Content.ReadAsByteArrayAsync().Result; if (!$r.IsSuccessStatusCode) { throw "POST $u -> $($r.StatusCode)" }; return $b }

$demo = Get-Text ($Base + '/api/demo')
$id = [regex]::Match($demo, '"id"\s*:\s*"([0-9a-fA-F]{16})"').Groups[1].Value
if ($id -eq '') { throw 'demo 未返回 id' }
Log ('补充验证：demo id=' + $id)

$batch = Post-Text ($Base + '/api/batch') ('{"ids":["' + $id + '"],"params":{},"format":"jpg","quality":92}')
if (!$batch.Contains('"ok":true') -or !$batch.Contains('"ms"')) { throw ('batch 失败：' + $batch) }
Log ('补充验证：/api/batch -> ' + $batch.Length + ' 字符，含结果=' + $batch.Contains('"name"'))

$zip = Post-Bytes ($Base + '/api/batch?zip=1') ('{"ids":["' + $id + '"],"params":{},"format":"png"}')
if ($zip.Length -lt 1000 -or $zip[0] -ne 0x50 -or $zip[1] -ne 0x4B) { throw 'batch zip 不是有效 ZIP' }
Log ('补充验证：/api/batch?zip=1 -> ' + $zip.Length + ' 字节，PK=' + ($zip[0] -eq 0x50))

$awb = Post-Text ($Base + '/api/autowb') ('{"id":"' + $id + '"}')
if (!$awb.Contains('wbShiftR')) { throw ('autowb 失败：' + $awb) }
Log ('补充验证：/api/autowb -> ' + $awb)

$exp = Post-Bytes ($Base + '/api/preset') '{"op":"export"}'
$expText = [Text.Encoding]::UTF8.GetString($exp)
if (!$expText.Contains('"presets"')) { throw 'preset export 失败' }
Log ('补充验证：/api/preset export -> ' + $exp.Length + ' 字节')

$imp = Post-Text ($Base + '/api/preset') '{"op":"import","json":"{\"name\":\"api-import-test\",\"params\":{\"exposure\":0.1}}"}'
if (!$imp.Contains('"ok":true')) { throw ('preset import 失败：' + $imp) }
$del = Post-Text ($Base + '/api/preset') '{"op":"delete","name":"api-import-test"}'
Log ('补充验证：/api/preset import/delete -> ' + $imp.Contains('api-import-test') + '/' + $del.Contains('"ok":true'))

$thumb = Get-Bytes ($Base + '/api/image?id=' + $id + '&kind=thumb')
if ($thumb.Length -lt 500 -or $thumb[0] -ne 0xFF -or $thumb[1] -ne 0xD8) { throw 'image thumb 不是 JPEG' }
Log ('补充验证：/api/image thumb -> ' + $thumb.Length + ' 字节，JPEG=' + ($thumb[0] -eq 0xFF))
Log 'API_EXTRA_OK'
