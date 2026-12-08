<?php
// =============================================================================
// api.php —— 光影工坊 XuVision Studio 的本地 HTTP 接口（PHP 8 + GD）
// 作者：徐某
// 说明：由 php -S 内置服务器托管。上传、参数处理、导出、批处理、预设、元信息
//       全部走本文件；图片只写在本程序自己释放的 data 目录，绝不碰系统目录。
//       返回的预览是 JPEG data URL，导出用真正的二进制下载响应。
// =============================================================================

// 关闭错误直出，避免污染 JSON 与二进制响应。
ini_set('display_errors', '0'); // 线上安静
ini_set('log_errors', '1'); // 写日志
$logDir = __DIR__ . '/../logs'; // 运行时日志目录
if (!is_dir($logDir)) @mkdir($logDir, 0777, true); // 确保存在
ini_set('error_log', $logDir . '/api_error.log'); // 错误日志

require_once __DIR__ . '/xu_core.php'; // 数学/参数/算法
require_once __DIR__ . '/xu_io.php'; // 文件读写
require_once __DIR__ . '/xu_engine.php'; // 渲染流水线
require_once __DIR__ . '/presets.php'; // 预设

// 目录常量：全部在 app/data 下。
define('XU_UPLOAD_DIR', __DIR__ . '/data/uploads'); // 上传目录
define('XU_EXPORT_DIR', __DIR__ . '/data/exports'); // 批量导出目录
define('XU_INDEX_FILE', __DIR__ . '/data/uploads/index.json'); // 上传索引

// 输出 JSON 并结束。
function xuJson($data, $status = 200)
{ // 徐某的统一出口
    http_response_code($status); // 状态码
    header('Content-Type: application/json; charset=utf-8'); // JSON 头
    echo json_encode($data, JSON_UNESCAPED_UNICODE | JSON_UNESCAPED_SLASHES); // 输出
    exit; // 结束
}

// 读取 JSON 请求体。
function xuRequestBody()
{ // 返回数组
    $raw = file_get_contents('php://input'); // 原始体
    if ($raw === false || $raw === '') return []; // 空
    $json = json_decode($raw, true); // 解析
    return is_array($json) ? $json : []; // 返回数组
}

// 读取上传索引。
function xuLoadIndex()
{ // 返回 ['uploads'=>[...]]
    if (!is_file(XU_INDEX_FILE)) return ['uploads' => []]; // 没有
    $txt = @file_get_contents(XU_INDEX_FILE); // 读取
    $json = $txt === false ? null : json_decode($txt, true); // 解析
    if (!is_array($json) || !isset($json['uploads'])) return ['uploads' => []]; // 损坏
    return $json; // 返回
}

// 保存上传索引。
function xuSaveIndex($index)
{ // 返回是否成功
    xuEnsureDir(dirname(XU_INDEX_FILE)); // 目录
    return @file_put_contents(XU_INDEX_FILE, json_encode($index, JSON_UNESCAPED_UNICODE | JSON_PRETTY_PRINT)) !== false; // 写
}

// 按 id 查找上传记录；id 必须是 16 位十六进制，杜绝路径穿越。
function xuFindUpload($id)
{ // 返回记录或 null
    if (!preg_match('/^[a-f0-9]{16}$/', (string)$id)) return null; // 校验
    $index = xuLoadIndex(); // 读索引
    if (!isset($index['uploads'][$id])) return null; // 没有
    $rec = $index['uploads'][$id]; // 记录
    if (!is_file($rec['file'] ?? '')) return null; // 文件丢失
    return $rec; // 返回
}

// 读取上传的完整平面图：优先用 .raw 缓存，避免每次重新解码。
function xuRecSource($rec)
{ // 徐某的第一次解码缓存
    $cache = $rec['file'] . '.raw'; // 缓存路径
    $im = xuLoadPlanarCache($cache); // 尝试缓存
    if ($im) return $im; // 命中
    $loaded = xuLoadImageFile($rec['file']); // 解码
    xuSavePlanarCache($loaded['image'], $cache); // 写缓存
    return $loaded['image']; // 返回
}

// 读取预览尺寸的平面图：按长边缓存，调参时省掉缩放。
function xuRecPreviewSource($rec, $maxEdge)
{ // 预览专用
    $full = xuRecSource($rec); // 完整图
    $long = max($full['w'], $full['h']); // 长边
    if ($long <= $maxEdge) return $full; // 不用缩
    $cache = $rec['file'] . '.p' . (int)$maxEdge . '.raw'; // 预览缓存
    $im = xuLoadPlanarCache($cache); // 尝试
    if ($im) return $im; // 命中
    $scale = $maxEdge / $long; // 比例
    $im = xuResize($full, max(1, (int)round($full['w'] * $scale)), max(1, (int)round($full['h'] * $scale))); // 缩放
    xuSavePlanarCache($im, $cache); // 写缓存
    return $im; // 返回
}

// 生成预览 data URL。
function xuPreviewUrl($im, $maxEdge, $quality = 88)
{ // 返回字符串
    $long = max($im['w'], $im['h']); // 长边
    if ($long > $maxEdge) { // 需要缩
        $s = $maxEdge / $long; // 比例
        $im = xuResize($im, max(1, (int)round($im['w'] * $s)), max(1, (int)round($im['h'] * $s))); // 缩放
    }
    return xuPlanarToDataUrl($im, $quality); // 编码
}

// 把一组文件条目压成 ZIP（手写 store 模式，不依赖 zip 扩展）。
function xuZipStore(array $files)
{ // 返回二进制
    $locals = '';
    $central = '';
    $offset = 0; // 累积
    $dosTime = (int)((date('H') << 11) | (date('i') << 5) | (int)(date('s') / 2)); // DOS 时间
    $dosDate = (int)(((date('Y') - 1980) << 9) | (date('n') << 5) | date('j')); // DOS 日期
    foreach ($files as $name => $bytes) { // 逐文件
        $name = str_replace('\\', '/', $name); // 正斜杠
        $crc = crc32($bytes); // CRC
        $size = strlen($bytes); // 长度
        $local = pack('VvvvvvVVVvv', 0x04034b50, 20, 0x0800, 0, $dosTime, $dosDate, $crc, $size, $size, strlen($name), 0) . $name; // 本地头
        $locals .= $local . $bytes; // 数据
        $central .= pack('VvvvvvvVVVvvvvvVV', 0x02014b50, 20, 20, 0x0800, 0, $dosTime, $dosDate, $crc, $size, $size, strlen($name), 0, 0, 0, 0, 0, $offset) . $name; // 中央目录
        $offset += strlen($local) + $size; // 偏移
    }
    $cdOffset = strlen($locals); // 中央目录偏移
    $eocd = pack('VvvvvVVv', 0x06054b50, 0, 0, count($files), count($files), strlen($central), $cdOffset, 0); // 结束记录
    return $locals . $central . $eocd; // 拼接
}

// 发送下载响应。
function xuSendDownload($bytes, $filename, $mime)
{ // 结束请求
    header('Content-Type: ' . $mime); // 类型
    $ascii = preg_replace('/[^\x20-\x7E]/', '_', $filename); // ASCII 兜底
    header('Content-Disposition: attachment; filename="' . $ascii . '"; filename*=UTF-8\'\'' . rawurlencode($filename)); // 文件名
    header('Content-Length: ' . strlen($bytes)); // 长度
    header('Cache-Control: no-store'); // 不缓存
    echo $bytes; // 输出
    exit; // 结束
}

// ------------------------------ 动作实现 ------------------------------------

// 上传：支持多文件，返回 id、尺寸、缩略图、原图预览、EXIF。
function xuActionUpload()
{ // 徐某把原图保存下来，预览只回传小图
    xuEnsureDir(XU_UPLOAD_DIR); // 确保目录
    if (!isset($_FILES['files'])) xuJson(['ok' => false, 'error' => '没有收到文件'], 400); // 检查
    $files = $_FILES['files']; // 文件数组
    $names = is_array($files['name']) ? $files['name'] : [$files['name']]; // 名字
    $tmps = is_array($files['tmp_name']) ? $files['tmp_name'] : [$files['tmp_name']]; // 临时名
    $errors = is_array($files['error']) ? $files['error'] : [$files['error']]; // 错误码
    $sizes = is_array($files['size']) ? $files['size'] : [$files['size']]; // 大小
    $index = xuLoadIndex(); // 读索引
    $out = []; // 结果
    foreach ($names as $i => $origName) { // 遍历
        if (($errors[$i] ?? UPLOAD_ERR_NO_FILE) !== UPLOAD_ERR_OK) continue; // 跳过失败
        if (($sizes[$i] ?? 0) > 64 * 1024 * 1024) continue; // 超过 64MB 跳过
        $ext = xuFileExt($origName); // 扩展名
        $allowed = ['jpg', 'jpeg', 'png', 'bmp', 'gif', 'tif', 'tiff', 'ico', 'webp', 'arw', 'nef', 'dng', 'cr2', 'cr3', 'raf', 'orf', 'rw2', 'pef']; // 允许
        if (!in_array($ext, $allowed, true)) continue; // 不支持
        $id = bin2hex(random_bytes(8)); // 新 id
        $path = XU_UPLOAD_DIR . '/' . $id . '.' . $ext; // 目标
        if (!@move_uploaded_file($tmps[$i], $path)) continue; // 移动
        try { // 尝试解码
            $loaded = xuLoadImageFile($path); // 读取
            $im = $loaded['image']; // 平面图
            xuSavePlanarCache($im, $path . '.raw'); // 写解码缓存，后续调参更快
            $thumb = xuPreviewUrl($im, 280, 78); // 缩略图
            $preview = xuPreviewUrl($im, 1600, 90); // 原图预览
            $rec = ['id' => $id, 'file' => $path, 'name' => basename($origName), 'ext' => $ext, 'w' => $im['w'], 'h' => $im['h'], // 记录
                'size' => filesize($path), 'format' => $loaded['meta']['format'] ?? strtoupper($ext), // 信息
                'exif' => $loaded['meta']['exif'] ?? [], 'uploaded' => date('c')]; // 信息
            $index['uploads'][$id] = $rec; // 入索引
            $out[] = ['ok' => true, 'id' => $id, 'name' => $rec['name'], 'w' => $rec['w'], 'h' => $rec['h'], // 返回
                'size' => $rec['size'], 'format' => $rec['format'], 'exif' => $rec['exif'], // 返回
                'thumb' => $thumb, 'preview' => $preview]; // 图
        } catch (Throwable $e) { // 解码失败
            @unlink($path); // 删除残file
            $out[] = ['ok' => false, 'name' => basename($origName), 'error' => $e->getMessage()]; // 记录错误
        }
    }
    xuSaveIndex($index); // 保存索引
    usort($out, function ($a, $b) {
        return !empty($a['ok']) ? -1 : 1;
    }); // 成功的排前面
    xuJson(['ok' => true, 'files' => $out]); // 返回
}

// 载入演示图：把 app/data/demo.jpg 复制成一次上传，方便截图与自测。
function xuActionDemo()
{ // 徐某给文档截图留的后门
    $src = __DIR__ . '/data/demo.jpg'; // 演示图
    if (!is_file($src)) xuJson(['ok' => false, 'error' => '缺少 data/demo.jpg'], 404); // 没有
    xuEnsureDir(XU_UPLOAD_DIR); // 目录
    $id = bin2hex(random_bytes(8)); // 新 id
    $path = XU_UPLOAD_DIR . '/' . $id . '.jpg'; // 目标
    copy($src, $path); // 复制
    $loaded = xuLoadImageFile($path); // 读取
    $im = $loaded['image']; // 平面
    xuSavePlanarCache($im, $path . '.raw'); // 写解码缓存
    $rec = ['id' => $id, 'file' => $path, 'name' => 'demo.jpg', 'ext' => 'jpg', 'w' => $im['w'], 'h' => $im['h'], 'size' => filesize($path), 'format' => 'JPEG', 'exif' => [], 'uploaded' => date('c')]; // 记录
    $index = xuLoadIndex();
    $index['uploads'][$id] = $rec;
    xuSaveIndex($index); // 入索引
    xuJson(['ok' => true, 'files' => [['ok' => true, 'id' => $id, 'name' => 'demo.jpg', 'w' => $im['w'], 'h' => $im['h'], 'size' => $rec['size'], 'format' => 'JPEG', 'exif' => [], 'thumb' => xuPreviewUrl($im, 280, 78), 'preview' => xuPreviewUrl($im, 1600, 90)]]]); // 返回
}

// 原图预览：最近文件重新打开时用。
function xuActionPreview()
{ // 返回与上传相同的字段
    $rec = xuFindUpload($_GET['id'] ?? ''); // 上传
    if (!$rec) xuJson(['ok' => false, 'error' => '图片不存在或已被清理'], 404); // 没有
    try { // 读取
        $prev = xuRecPreviewSource($rec, 1600); // 预览尺寸缓存
        xuJson(['ok' => true, 'id' => $rec['id'], 'name' => $rec['name'], 'w' => $rec['w'], 'h' => $rec['h'], // 返回
            'size' => $rec['size'], 'format' => $rec['format'] ?? '', 'exif' => $rec['exif'] ?? [], // 信息
            'thumb' => xuPreviewUrl($prev, 280, 78), 'preview' => xuPreviewUrl($prev, 1600, 90)]); // 图
    } catch (Throwable $e) {
        xuJson(['ok' => false, 'error' => $e->getMessage()], 500);
    } // 失败
}

// 灰世界自动白平衡：返回三个微调值。
function xuActionAutoWB()
{ // 颜色页按钮
    $body = xuRequestBody(); // 请求体
    $rec = xuFindUpload($body['id'] ?? ''); // 上传
    if (!$rec) xuJson(['ok' => false, 'error' => '图片不存在'], 404); // 没有
    try { // 读取
        $source = xuRecSource($rec); // 完整平面图（带缓存）
        $r = xuEstimateGrayWorld($source); // 估计
        xuJson(['ok' => true, 'wbShiftR' => round($r['wbShiftR'], 2), 'wbShiftG' => round($r['wbShiftG'], 2), 'wbShiftB' => round($r['wbShiftB'], 2), 'count' => $r['count']]); // 返回
    } catch (Throwable $e) {
        xuJson(['ok' => false, 'error' => $e->getMessage()], 500);
    } // 失败
}

// 处理：返回预览图 + 直方图 + 耗时。
function xuActionProcess()
{ // 前端每次调参都打这里
    $body = xuRequestBody(); // 请求体
    $rec = xuFindUpload($body['id'] ?? ''); // 找上传
    if (!$rec) xuJson(['ok' => false, 'error' => '图片不存在或已被清理'], 404); // 没有
    $p = xuNormalizeParams($body['params'] ?? []); // 清空参数
    $maxEdge = xuClampInt($body['previewMaxEdge'] ?? 1100, 320, 3200); // 预览长边
    try { // 解码
        $t0 = microtime(true); // 计时
        $source = xuRecSource($rec); // 完整图（带缓存）
        $work = xuRecPreviewSource($rec, $maxEdge); // 预览尺寸（带缓存）
        $faceRect = null; // 人脸框初值
        $im = xuRenderPipeline($work, $p, $faceRect); // 跑同一条流水线
        $hist = xuHistogram($im); // 直方图
        $url = xuPlanarToDataUrl($im, 90); // data URL
        xuJson(['ok' => true, 'image' => $url, 'w' => $im['w'], 'h' => $im['h'], // 返回
            'sourceW' => $source['w'], 'sourceH' => $source['h'], 'elapsed' => round((microtime(true) - $t0) * 1000, 1), // 返回
            'histogram' => $hist, 'faceRect' => $faceRect, 'previewMaxEdge' => $maxEdge]); // 返回
    } catch (Throwable $e) { // 出错
        xuJson(['ok' => false, 'error' => $e->getMessage()], 500); // 返回错误
    }
}

// 导出：完整管线 + 二进制下载；可选把 33³ LUT 一起打包。
function xuActionExport()
{ // 徐某把下载响应写在这里
    $body = xuRequestBody(); // 请求体
    $rec = xuFindUpload($body['id'] ?? ''); // 找上传
    if (!$rec) xuJson(['ok' => false, 'error' => '图片不存在'], 404); // 没有
    $p = xuNormalizeParams($body['params'] ?? []); // 参数
    $format = strtolower((string)($body['format'] ?? 'jpg')); // 格式
    $quality = xuClampInt($body['quality'] ?? $p['exportQuality'], 1, 100); // 质量
    $bit16 = !empty($body['bit16']); // 16 位
    $wantLut = !empty($body['lut']); // 是否带 LUT
    $index = (int)($body['index'] ?? 1); // 序号
    try { // 渲染
        $source = xuRecSource($rec); // 完整平面图（带缓存）
        $r = xuRenderFull($source, $p); // 全尺寸
        $name = xuBuildExportFileName($p['exportFileNamePattern'], $rec['name'] ?? $rec['file'], $p, $index); // 文件名（用原始文件名）
        if ($format === 'cube') { // 只导出 LUT
            xuSendDownload(xuBakeCubeString($p, 33), $name . '.cube', 'text/plain; charset=utf-8'); // 下载
        }
        [$bytes, $ext, $mime] = xuEncodeExportBytes($r['image'], $format, $quality, $bit16); // 编码
        if ($bytes === false) xuJson(['ok' => false, 'error' => '编码失败'], 500); // 失败
        if ($wantLut) { // 打包图片 + LUT
            $cube = xuBakeCubeString($p, 33); // 烘焙
            $zip = xuZipStore([$name . '.' . $ext => $bytes, $name . '.cube' => $cube]); // 打包
            xuSendDownload($zip, $name . '_lut.zip', 'application/zip'); // 下载
        }
        xuSendDownload($bytes, $name . '.' . $ext, $mime); // 下载
    } catch (Throwable $e) { // 出错
        xuJson(['ok' => false, 'error' => $e->getMessage()], 500); // 返回
    }
}

// 预设：GET 列表；POST 保存/删除/导入/导出。
function xuActionPresets()
{ // 服务端 JSON + 前端 localStorage 双份
    if ($_SERVER['REQUEST_METHOD'] === 'GET') { // 列表
        xuJson(['ok' => true, 'presets' => xuListPresets(), 'author' => '徐某']); // 返回
    }
    $body = xuRequestBody(); // 请求体
    $op = $body['op'] ?? ''; // 操作
    if ($op === 'save') { // 保存
        $res = xuSaveUserPreset($body['name'] ?? '', $body['params'] ?? []); // 调用
        xuJson(['ok' => $res[0], 'message' => $res[1], 'presets' => xuListPresets()]); // 返回
    }
    if ($op === 'delete') { // 删除
        $res = xuDeleteUserPreset($body['name'] ?? ''); // 调用
        xuJson(['ok' => $res[0], 'message' => $res[1], 'presets' => xuListPresets()]); // 返回
    }
    if ($op === 'import') { // 导入
        $res = xuImportPresets($body['json'] ?? ($body['presets'] ?? [])); // 调用
        xuJson(['ok' => $res[0], 'message' => $res[1], 'presets' => xuListPresets()]); // 返回
    }
    if ($op === 'export') { // 导出
        xuSendDownload(xuExportPresetsJson(), 'XuVisionStudio_presets.json', 'application/json; charset=utf-8'); // 下载
    }
    xuJson(['ok' => false, 'error' => '未知的预设操作'], 400); // 未知
}

// 批量单张：渲染一张并写入 data/exports。
function xuActionBatchOne()
{ // 前端循环调用以显示进度
    $body = xuRequestBody(); // 请求体
    $rec = xuFindUpload($body['id'] ?? ''); // 上传
    if (!$rec) xuJson(['ok' => false, 'error' => '图片不存在'], 404); // 没有
    $base = xuNormalizeParams($body['params'] ?? []); // 参数
    if (!empty($body['preset'])) { // 套预设
        $pp = xuFindPresetParams($body['preset']); // 找预设
        if ($pp) $base = xuNormalizeParams(xuMergePresetParams($base, $pp)); // 合并
    }
    $format = strtolower((string)($body['format'] ?? $base['exportFormat'])); // 格式
    $quality = xuClampInt($body['quality'] ?? $base['exportQuality'], 1, 100); // 质量
    $bit16 = !empty($body['bit16']); // 16 位
    $index = (int)($body['index'] ?? 1); // 序号
    xuEnsureDir(XU_EXPORT_DIR); // 目录
    try { // 渲染
        $t0 = microtime(true); // 计时
        $loaded = xuRecSource($rec); // 完整平面图（带缓存）
        $r = xuRenderFull($loaded, $base); // 渲染
        $name = xuBuildExportFileName($base['exportFileNamePattern'], $rec['name'] ?? $rec['file'], $base, $index); // 文件名（用原始文件名）
        $extMap = ['jpg' => 'jpg', 'jpeg' => 'jpg', 'png' => 'png', 'bmp' => 'bmp', 'tif' => 'tif', 'tiff' => 'tif', 'ico' => 'ico', 'webp' => 'webp']; // 扩展
        $ext = $extMap[$format] ?? 'jpg'; // 扩展
        $outName = $name . '.' . $ext; // 输出名
        $outPath = XU_EXPORT_DIR . '/' . $outName; // 输出路径
        $n = 1;
        while (is_file($outPath)) {
            $outPath = XU_EXPORT_DIR . '/' . $name . '_' . $n . '.' . $ext;
            $outName = $name . '_' . $n . '.' . $ext;
            $n++;
        } // 避免覆盖
        xuSaveImageFile($r['image'], $outPath, $format, $quality, $bit16); // 保存
        xuJson(['ok' => true, 'name' => $outName, 'size' => filesize($outPath), 'ms' => round((microtime(true) - $t0) * 1000, 1), // 返回
            'w' => $r['image']['w'], 'h' => $r['image']['h'], 'log' => '已导出 ' . $outName]); // 返回
    } catch (Throwable $e) { // 出错
        xuJson(['ok' => false, 'error' => $e->getMessage()]); // 返回
    }
}

// 批量打包：把 data/exports 里的指定文件压成 ZIP 下载。
function xuActionBatchZip()
{ // 返回 zip 二进制
    $body = xuRequestBody(); // 请求体
    $names = $body['names'] ?? []; // 文件名
    if (!is_array($names) || !$names) xuJson(['ok' => false, 'error' => '没有要打包的文件'], 400); // 检查
    $files = []; // 文件
    foreach ($names as $n) { // 遍历
        $n = basename((string)$n); // 去路径
        $path = XU_EXPORT_DIR . '/' . $n; // 路径
        if (is_file($path)) $files[$n] = file_get_contents($path); // 读取
    }
    if (!$files) xuJson(['ok' => false, 'error' => '文件已不存在'], 404); // 没有
    xuSendDownload(xuZipStore($files), 'XuVisionStudio_batch_' . date('Ymd_His') . '.zip', 'application/zip'); // 下载
}

// 元信息：胶片/相纸/预设/特效/主题等，前端一次拿全。
function xuActionMeta()
{ // 返回静态资料
    $films = [];
    foreach (xuFilms() as $f) $films[] = ['id' => $f['id'], 'nameZh' => $f['nameZh'], 'nameEn' => $f['nameEn'], 'group' => $f['group'], 'grain' => $f['grain'], 'halation' => $f['halation'], 'mono' => $f['mono']]; // 胶片
    $prints = [];
    foreach (xuPrints() as $p) $prints[] = ['id' => $p['id'], 'nameZh' => $p['nameZh'], 'nameEn' => $p['nameEn'], 'group' => $p['group'], 'mono' => $p['mono']]; // 相纸
    $presets = [];
    foreach (xuListPresets() as $p) $presets[] = ['name' => $p['name'], 'builtin' => $p['builtin'], 'author' => $p['author']]; // 预设
    xuJson(['ok' => true, 'films' => $films, 'prints' => $prints, 'presets' => $presets, // 返回
        'defaults' => xuDefaultParams(), // 默认参数表，前端不用重复抄一遍
        'effects' => ['无', '高斯模糊', '动感模糊', '径向模糊', '像素化', '色调分离', '伪彩色', 'Sobel 边缘', '二值化', '浮雕', '柔光', '双色调', '素描', '反色'], // 特效
        'positions' => ['左上', '上中', '右上', '左中', '正中', '右中', '左下', '下中', '右下', '平铺'], // 水印位置
        'colorSpaces' => ['sRGB', 'AdobeRGB', 'ProPhoto', 'DisplayP3', 'Rec2020'], // 色彩空间
        'themes' => ['glass-light', 'glass-dark', 'simple-light', 'rose', 'forest', 'pure-white', 'deep-space', 'neon'], // 主题
        'demo' => is_file(__DIR__ . '/data/demo.jpg'), // 是否有演示图
        'php' => PHP_VERSION, 'gd' => function_exists('gd_info') ? (gd_info()['GD Version'] ?? '') : '']); // 环境
}

// 健康检查：文档里的零依赖验证可以用。
function xuActionHealth()
{ // 返回环境信息
    xuJson(['ok' => true, 'php' => PHP_VERSION, 'sapi' => PHP_SAPI, // 版本
        'gd' => extension_loaded('gd'), 'gdVersion' => function_exists('gd_info') ? (gd_info()['GD Version'] ?? '') : '', // GD
        'exif' => function_exists('exif_read_data'), 'mbstring' => extension_loaded('mbstring'), // 扩展
        'formats' => function_exists('imagetypes') ? imagetypes() : 0, // 位掩码
        'memoryLimit' => ini_get('memory_limit'), 'uploadMax' => ini_get('upload_max_filesize')]); // 配置
}

// 路由分发。
$action = $_GET['action'] ?? ''; // 动作
try { // 统一捕获
    switch ($action) { // 分发
        case 'upload':
            xuActionUpload();
            break; // 上传
        case 'demo':
            xuActionDemo();
            break; // 演示图
        case 'preview':
            xuActionPreview();
            break; // 原图预览
        case 'autoWB':
            xuActionAutoWB();
            break; // 自动白平衡
        case 'process':
            xuActionProcess();
            break; // 处理
        case 'export':
            xuActionExport();
            break; // 导出
        case 'presets':
            xuActionPresets();
            break; // 预设
        case 'batchOne':
            xuActionBatchOne();
            break; // 批量单张
        case 'batchZip':
            xuActionBatchZip();
            break; // 批量打包
        case 'meta':
            xuActionMeta();
            break; // 元信息
        case 'health':
            xuActionHealth();
            break; // 健康
        default:
            xuJson(['ok' => false, 'error' => '未知动作：' . $action], 404); // 未知
    }
} catch (Throwable $e) { // 兜底
    error_log('[XuVision] ' . $e->getMessage() . "\n" . $e->getTraceAsString()); // 记录
    xuJson(['ok' => false, 'error' => $e->getMessage()], 500); // 返回
}
