<?php
// =============================================================================
// xu_io.php —— 光影工坊 XuVision Studio 的文件输入输出（PHP 8 + GD）
// 作者：徐某
// 说明：GD 负责常见格式的解码/编码；BMP、TIFF（8/16 位）、ICO 由徐某手写，
//       保证在只启用 GD 的便携 PHP 上也能完成全部导出。RAW 采用“扫描内嵌最大 JPEG 预览”
//       的兜底路线，TIFF 读取支持未压缩与 PackBits，足够应付常见相机导出。
//       本文件只做文件层的事，不改变任何像素算法。
// =============================================================================

// 读取文件扩展名（小写，不含点）。
function xuFileExt($path)
{
    return strtolower(pathinfo($path, PATHINFO_EXTENSION));
} // 简单可靠

// 确保目录存在；只在本程序自己的释放目录里创建。
function xuEnsureDir($dir)
{
    if (!is_dir($dir)) @mkdir($dir, 0777, true);
    return is_dir($dir);
} // 递归创建

// 把 GD 图像转成平面图像：先让 GD 输出 BMP，再手写解析，避开逐像素 imagecolorat。
function xuGdToPlanar($gd)
{ // 徐某测过，BMP 中转比 imagecolorat 快很多
    $w = imagesx($gd);
    $h = imagesy($gd); // 尺寸
    if (function_exists('imagepalettetotruecolor')) @imagepalettetotruecolor($gd); // 调色板图转真彩
    ob_start(); // 开启缓冲
    imagebmp($gd); // 输出 BMP
    $bmp = ob_get_clean(); // 取出字节
    if (strlen($bmp) < 54 || substr($bmp, 0, 2) !== 'BM') return null; // 非法
    $offset = unpack('V', substr($bmp, 10, 4))[1]; // 像素数据偏移
    $bpp = unpack('v', substr($bmp, 28, 2))[1]; // 位深
    $compression = unpack('V', substr($bmp, 30, 4))[1]; // 压缩
    if ($compression !== 0) return null; // 只支持无压缩
    $bpp = max(24, (int)$bpp); // GD 可能是 24 或 32
    $rowBytes = (int)(ceil(($w * $bpp / 8) / 4) * 4); // 行字节数（4 字节对齐）
    $n = $w * $h; // 像素数
    $r = str_repeat("\0", $n);
    $g = str_repeat("\0", $n);
    $b = str_repeat("\0", $n); // 三条平面
    for ($y = 0; $y < $h; $y++) { // 逐行
        $srcRow = $offset + ($h - 1 - $y) * $rowBytes; // BMP 自下而上
        if ($srcRow + $rowBytes > strlen($bmp)) return null; // 越界保护
        $line = substr($bmp, $srcRow, $rowBytes); // 取一行
        $base = $y * $w; // 目标行起点
        for ($x = 0; $x < $w; $x++) { // 逐列
            $p = $x * ($bpp / 8); // 源偏移
            $i = $base + $x; // 目标下标
            $r[$i] = $line[(int)$p + 2]; // BMP 是 BGR，红在第三
            $g[$i] = $line[(int)$p + 1]; // 绿
            $b[$i] = $line[(int)$p]; // 蓝
        }
    }
    return ['w' => $w, 'h' => $h, 'r' => $r, 'g' => $g, 'b' => $b]; // 返回
}

// 保存平面图像缓存：8 字节头（宽高）+ R/G/B 三条平面。
function xuSavePlanarCache($im, $path)
{ // 徐某用它把解码成本摊到第一次
    $bytes = pack('VV', $im['w'], $im['h']) . $im['r'] . $im['g'] . $im['b']; // 组装
    return @file_put_contents($path, $bytes) !== false; // 写文件
}

// 读取平面图像缓存；损坏或尺寸不符返回 null。
function xuLoadPlanarCache($path)
{ // 快速路径
    if (!is_file($path)) return null; // 没有
    $bytes = @file_get_contents($path); // 读取
    if ($bytes === false || strlen($bytes) < 8) return null; // 太短
    $wh = unpack('Vw/Vh', substr($bytes, 0, 8)); // 宽高
    $w = (int)$wh['w'];
    $h = (int)$wh['h']; // 解包
    $n = $w * $h; // 像素数
    if ($n <= 0 || strlen($bytes) < 8 + $n * 3) return null; // 长度不符
    return ['w' => $w, 'h' => $h, // 返回
        'r' => substr($bytes, 8, $n), // 红
        'g' => substr($bytes, 8 + $n, $n), // 绿
        'b' => substr($bytes, 8 + $n * 2, $n)]; // 蓝
}

// 把平面图像编码成 24 位 BMP 字节（自下而上，4 字节对齐）。
function xuEncodeBmpBytes($im)
{ // 手写 54 字节头 + 像素
    $w = $im['w'];
    $h = $im['h']; // 尺寸
    $rowBytes = (int)(ceil(($w * 3) / 4) * 4); // 行字节
    $dataSize = $rowBytes * $h; // 像素区大小
    $fileSize = 54 + $dataSize; // 文件大小
    $head = 'BM' . pack('V', $fileSize) . pack('vv', 0, 0) . pack('V', 54); // 文件头
    $head .= pack('VVVvvVVVVVV', 40, $w, $h, 1, 24, 0, $dataSize, 2835, 2835, 0, 0); // DIB 头
    $body = str_repeat("\0", $dataSize); // 预分配
    for ($y = 0; $y < $h; $y++) { // 逐行
        $src = ($h - 1 - $y) * $w; // BMP 自下而上
        $dst = $y * $rowBytes; // 目标行
        for ($x = 0; $x < $w; $x++) { // 逐列
            $p = $dst + $x * 3;
            $i = $src + $x; // 偏移/下标
            $body[$p] = $im['b'][$i]; // 蓝
            $body[$p + 1] = $im['g'][$i]; // 绿
            $body[$p + 2] = $im['r'][$i]; // 红
        }
    }
    return $head . $body; // 拼接返回
}

// 平面图像转 GD 图像：用自己写的 BMP 字节喂给 imagecreatefromstring。
function xuPlanarToGd($im)
{ // 返回 GD 资源，失败返回 false
    $bytes = xuEncodeBmpBytes($im); // 手写 BMP
    $gd = @imagecreatefromstring($bytes); // GD 解码
    return $gd ?: false; // 返回
}

// 把平面图像编码成 GD 支持的格式字节（JPG/PNG/WEBP）。
function xuEncodeViaGd($im, $format, $quality)
{ // 内部使用
    $gd = xuPlanarToGd($im); // 转 GD
    if (!$gd) return false; // 失败
    ob_start(); // 缓冲
    if ($format === 'png') imagepng($gd, null, 6); // PNG
    elseif ($format === 'webp') imagewebp($gd, null, xuClampInt($quality, 1, 100)); // WEBP
    else imagejpeg($gd, null, xuClampInt($quality, 1, 100)); // JPG
    $bytes = ob_get_clean(); // 取出
    imagedestroy($gd); // 释放
    return $bytes; // 返回
}

// 手写 TIFF：8 位或 16 位未压缩 RGB，小端。
function xuEncodeTiffBytes($im, $bits)
{ // 徐某对照 TIFF 6.0 规范写的
    $w = $im['w'];
    $h = $im['h']; // 尺寸
    $bytesPerSample = $bits === 16 ? 2 : 1; // 每样本字节
    $dataSize = $w * $h * 3 * $bytesPerSample; // 数据大小
    $entries = 11; // IFD 条目数
    $ifdOffset = 8; // IFD 起点
    $extraOffset = $ifdOffset + 2 + $entries * 12 + 4; // 附加数据起点
    $bitsOffset = $extraOffset; // BitsPerSample 数组位置
    $stripOffset = $bitsOffset + 6; // 像素数据起点
    $head = 'II' . pack('v', 42) . pack('V', $ifdOffset); // TIFF 文件头
    $ifd = pack('v', $entries); // 条目数
    $entry = function ($tag, $type, $count, $value) {
        return pack('vvVV', $tag, $type, $count, $value);
    }; // 写条目
    $ifd .= $entry(256, 4, 1, $w); // 宽
    $ifd .= $entry(257, 4, 1, $h); // 高
    $ifd .= $entry(258, 3, 3, $bitsOffset); // 每样本位数
    $ifd .= $entry(259, 3, 1, 1); // 不压缩
    $ifd .= $entry(262, 3, 1, 2); // RGB
    $ifd .= $entry(273, 4, 1, $stripOffset); // 数据偏移
    $ifd .= $entry(274, 3, 1, 1); // 方向正常
    $ifd .= $entry(277, 3, 1, 3); // 三样本
    $ifd .= $entry(278, 4, 1, $h); // 每带行数
    $ifd .= $entry(279, 4, 1, $dataSize); // 数据字节数
    $ifd .= $entry(284, 3, 1, 1); // 平面配置
    $ifd .= pack('V', 0); // 下一个 IFD
    $ifd .= pack('vvv', $bits, $bits, $bits); // BitsPerSample 数组
    $body = str_repeat("\0", $dataSize); // 预分配
    $n = $w * $h; // 像素数
    if ($bits === 16) { // 16 位
        for ($i = 0; $i < $n; $i++) { // 逐像素
            $p = $i * 6; // 偏移
            $body[$p] = $im['r'][$i];
            $body[$p + 1] = $im['r'][$i]; // 红 * 257
            $body[$p + 2] = $im['g'][$i];
            $body[$p + 3] = $im['g'][$i]; // 绿 * 257
            $body[$p + 4] = $im['b'][$i];
            $body[$p + 5] = $im['b'][$i]; // 蓝 * 257
        }
    } else { // 8 位
        for ($i = 0; $i < $n; $i++) { // 逐像素
            $p = $i * 3; // 偏移
            $body[$p] = $im['r'][$i];
            $body[$p + 1] = $im['g'][$i];
            $body[$p + 2] = $im['b'][$i]; // RGB
        }
    }
    return $head . $ifd . $body; // 拼接返回
}

// 手写 ICO：单张 PNG 压缩的 256 像素图标。
function xuEncodeIcoBytes($im)
{ // 徐某用最省事的 PNG-in-ICO
    $size = 256; // 图标边长
    $small = xuResize($im, $size, $size); // 缩放
    $gd = xuPlanarToGd($small); // 转 GD
    if (!$gd) return false; // 失败
    ob_start();
    imagepng($gd);
    $png = ob_get_clean();
    imagedestroy($gd); // 取 PNG
    $head = pack('vvv', 0, 1, 1); // 保留/类型/数量
    $head .= pack('CCCCvvVV', 0, 0, 0, 0, 1, 32, strlen($png), 22); // 目录项（0 表示 256）
    return $head . $png; // 拼接
}

// 解压 PackBits（TIFF 32773）。
function xuPackBitsDecode($data)
{ // 徐某按 Apple 白皮书实现
    $out = '';
    $i = 0;
    $n = strlen($data); // 输入
    while ($i < $n) { // 逐段
        $b = ord($data[$i++]); // 控制字节
        if ($b < 128) { // 字面量
            $len = $b + 1; // 长度
            $out .= substr($data, $i, $len);
            $i += $len; // 复制
        } elseif ($b > 128) { // 重复
            $len = 257 - $b; // 长度
            if ($i < $n) {
                $out .= str_repeat($data[$i], $len);
                $i++;
            } // 重复
        }
    }
    return $out; // 返回
}

// 读取 TIFF：支持 8/16 位、RGB/灰度、未压缩/PackBits。
function xuDecodeTiffFile($path)
{ // 只覆盖常见基线 TIFF
    $buf = @file_get_contents($path); // 读文件
    if ($buf === false || strlen($buf) < 8) return null; // 失败
    $le = substr($buf, 0, 2) === 'II'; // 小端
    $u16 = function ($off) use ($buf, $le) {
        $v = unpack($le ? 'v' : 'n', substr($buf, $off, 2));
        return $v[1];
    }; // 读 16
    $u32 = function ($off) use ($buf, $le) {
        $v = unpack($le ? 'V' : 'N', substr($buf, $off, 4));
        return $v[1];
    }; // 读 32
    if ($u16(2) !== 42) return null; // 魔数
    $ifd = $u32(4); // IFD 偏移
    $count = $u16($ifd); // 条目数
    $tags = []; // 标签表
    for ($i = 0; $i < $count; $i++) { // 遍历条目
        $e = $ifd + 2 + $i * 12; // 条目位置
        $tag = $u16($e);
        $type = $u16($e + 2);
        $num = $u32($e + 4);
        $val = $u32($e + 8); // 字段
        $tags[$tag] = [$type, $num, $val, $e + 8]; // 记录
    }
    $getInt = function ($tag, $def = 0) use ($tags, $u16, $u32) { // 取单值
        if (!isset($tags[$tag])) return $def; // 缺省
        [$type, $num, $val, $pos] = $tags[$tag]; // 解包
        if ($type === 3) return $u16($pos); // SHORT
        if ($type === 4) return $val; // LONG
        return $def; // 其它
    };
    $w = $getInt(256);
    $h = $getInt(257); // 尺寸
    if ($w <= 0 || $h <= 0) return null; // 非法
    $bits = $getInt(258, 8); // 位深（取第一个）
    $compression = $getInt(259, 1); // 压缩
    $photo = $getInt(262, 2); // 光度
    $samples = $getInt(277, $photo === 2 ? 3 : 1); // 样本数
    $rowsPerStrip = $getInt(278, $h); // 每带行数
    // 读取 StripOffsets / StripByteCounts（可能是数组）。
    $readArray = function ($tag) use ($tags, $u16, $u32, $buf) { // 数组字段
        if (!isset($tags[$tag])) return []; // 缺省
        [$type, $num, $val, $pos] = $tags[$tag]; // 解包
        $arr = []; // 结果
        if ($num === 1) {
            $arr[] = ($type === 3) ? $u16($pos) : $val;
            return $arr;
        } // 单值
        $off = $val; // 数据偏移
        for ($i = 0; $i < $num; $i++) $arr[] = ($type === 3) ? $u16($off + $i * 2) : $u32($off + $i * 4); // 逐项
        return $arr; // 返回
    };
    $offsets = $readArray(273);
    $byteCounts = $readArray(279); // 带偏移/长度
    if (!$offsets) return null; // 没有数据
    $raw = ''; // 拼起来的像素数据
    foreach ($offsets as $k => $off) { // 逐带
        $len = $byteCounts[$k] ?? (strlen($buf) - $off); // 长度
        $chunk = substr($buf, $off, $len); // 取带
        if ($compression === 32773) $chunk = xuPackBitsDecode($chunk); // PackBits
        elseif ($compression !== 1) return null; // 其它压缩不支持
        $raw .= $chunk; // 拼接
    }
    $bps = max(1, (int)($bits / 8)); // 每样本字节
    $n = $w * $h; // 像素数
    $r = str_repeat("\0", $n);
    $g = str_repeat("\0", $n);
    $b = str_repeat("\0", $n); // 平面
    for ($i = 0; $i < $n; $i++) { // 逐像素
        if ($samples >= 3) { // 彩色
            $p = $i * 3 * $bps; // 偏移
            if ($p + 2 * $bps >= strlen($raw)) break; // 越界
            $rv = $bps === 2 ? ord($raw[$p]) : ord($raw[$p]); // 16 位取高字节
            $gv = $bps === 2 ? ord($raw[$p + 2]) : ord($raw[$p + 1]); // 绿
            $bv = $bps === 2 ? ord($raw[$p + 4]) : ord($raw[$p + 2]); // 蓝
        } else { // 灰度
            $p = $i * $bps; // 偏移
            if ($p >= strlen($raw)) break; // 越界
            $rv = $gv = $bv = ord($raw[$p]); // 同值
            if ($photo === 0) {
                $rv = 255 - $rv;
                $gv = 255 - $gv;
                $bv = 255 - $bv;
            } // 白底反相
        }
        $r[$i] = chr($rv);
        $g[$i] = chr($gv);
        $b[$i] = chr($bv); // 写入
    }
    return ['w' => $w, 'h' => $h, 'r' => $r, 'g' => $g, 'b' => $b]; // 返回
}

// 读取 ICO：取面积最大的条目，支持 32 位 BGRA 与 24 位 BGR。
function xuDecodeIcoFile($path)
{ // 徐某只做单帧图标，足够当输入
    $buf = @file_get_contents($path); // 读文件
    if ($buf === false || strlen($buf) < 6) return null; // 失败
    $count = unpack('v', substr($buf, 4, 2))[1]; // 数量
    $best = null;
    $bestArea = 0; // 最佳条目
    for ($i = 0; $i < $count; $i++) { // 遍历
        $e = 6 + $i * 16; // 条目位置
        if ($e + 16 > strlen($buf)) break; // 越界
        $w = ord($buf[$e]) ?: 256;
        $h = ord($buf[$e + 1]) ?: 256; // 宽高（0=256）
        $bpp = unpack('v', substr($buf, $e + 6, 2))[1]; // 位深
        $size = unpack('V', substr($buf, $e + 8, 4))[1]; // 大小
        $off = unpack('V', substr($buf, $e + 12, 4))[1]; // 偏移
        if ($w * $h > $bestArea && $off + $size <= strlen($buf)) {
            $bestArea = $w * $h;
            $best = [$w, $h, $bpp, $size, $off];
        } // 记录
    }
    if (!$best) return null; // 没有可用
    [$w, $h, $bpp, $size, $off] = $best; // 解包
    $data = substr($buf, $off, $size); // 数据
    if (substr($data, 0, 8) === "\x89PNG\r\n\x1A\n") { // PNG 压缩条目
        $gd = @imagecreatefromstring($data); // 交给 GD
        return $gd ? xuGdToPlanar($gd) : null; // 返回
    }
    if (strlen($data) < 40) return null; // 太短
    $dibSize = unpack('V', substr($data, 0, 4))[1]; // DIB 大小
    $bw = unpack('V', substr($data, 4, 4))[1]; // 宽
    $bh = unpack('V', substr($data, 8, 4))[1]; // 高（含掩码，双倍）
    $planes = unpack('v', substr($data, 12, 2))[1]; // 平面
    $bits = unpack('v', substr($data, 14, 2))[1]; // 位深
    $ih = (int)($bh / 2); // 真实高
    $pixelOff = $dibSize; // 像素起点
    $stride = (int)(ceil(($bw * $bits / 8) / 4) * 4); // 行字节
    $n = $bw * $ih; // 像素数
    $r = str_repeat("\0", $n);
    $g = str_repeat("\0", $n);
    $b = str_repeat("\0", $n); // 平面
    for ($y = 0; $y < $ih; $y++) { // 逐行
        $row = $pixelOff + ($ih - 1 - $y) * $stride; // 自下而上
        for ($x = 0; $x < $bw; $x++) { // 逐列
            $p = $row + $x * ($bits / 8); // 偏移
            if ($p + 3 > strlen($data)) continue; // 越界
            $i = $y * $bw + $x; // 下标
            $b[$i] = $data[$p];
            $g[$i] = $data[$p + 1];
            $r[$i] = $data[$p + 2]; // BGR
        }
    }
    return ['w' => $bw, 'h' => $ih, 'r' => $r, 'g' => $g, 'b' => $b]; // 返回
}

// 从 RAW 里扫描最大的内嵌 JPEG 预览（SOI/EOI）。
function xuExtractLargestJpeg($buf)
{ // 徐某只在字节流里找 FFD8FF 与 FFD9
    $best = null;
    $bestLen = 0;
    $pos = 0;
    $len = strlen($buf); // 状态
    while (($start = strpos($buf, "\xFF\xD8\xFF", $pos)) !== false) { // 找 SOI
        $end = strpos($buf, "\xFF\xD9", $start + 3); // 找 EOI
        if ($end === false) break; // 没有结尾
        $segLen = $end + 2 - $start; // 段长
        if ($segLen > $bestLen && $segLen > 1024) {
            $bestLen = $segLen;
            $best = substr($buf, $start, $segLen);
        } // 更新最佳
        $pos = $end + 2; // 继续
    }
    return $best; // 返回最大段
}

// 读取 EXIF 摘要：只取摄影常用的几项。
function xuReadExifSummary($path)
{ // 前端信息面板显示
    $out = []; // 结果
    if (!function_exists('exif_read_data')) return $out; // 扩展未开
    $ext = xuFileExt($path); // 扩展名
    if (!in_array($ext, ['jpg', 'jpeg', 'tif', 'tiff'], true)) return $out; // 只读这些
    $ex = @exif_read_data($path, 'IFD0,EXIF', true); // 读取
    if (!is_array($ex)) return $out; // 失败
    $pick = function ($keys) use ($ex) {
        foreach ($keys as $k) {
            if (isset($ex['IFD0'][$k])) return $ex['IFD0'][$k];
            if (isset($ex['EXIF'][$k])) return $ex['EXIF'][$k];
            if (isset($ex[$k])) return $ex[$k];
        }
        return '';
    }; // 查找
    $out['make'] = (string)$pick(['Make']); // 厂商
    $out['model'] = (string)$pick(['Model']); // 机型
    $out['date'] = (string)$pick(['DateTimeOriginal', 'DateTime']); // 时间
    $out['exposure'] = (string)$pick(['ExposureTime']); // 快门
    $out['aperture'] = (string)$pick(['FNumber', 'ApertureValue']); // 光圈
    $out['iso'] = (string)$pick(['ISOSpeedRatings', 'PhotographicSensitivity']); // ISO
    $out['focal'] = (string)$pick(['FocalLength']); // 焦距
    return array_filter($out, function ($v) {
        return $v !== '';
    }); // 去掉空值
}

// 读取 EXIF 方向并按 1..8 纠正。
function xuApplyExifOrientation($gd, $path)
{ // 手机照片必需
    if (!function_exists('exif_read_data')) return $gd; // 没扩展
    $ex = @exif_read_data($path); // 读取
    $ori = isset($ex['Orientation']) ? (int)$ex['Orientation'] : 1; // 方向
    if ($ori <= 1 || $ori > 8) return $gd; // 正常
    $angle = 0;
    $flipH = false;
    $flipV = false; // 操作
    if ($ori === 2) {
        $flipH = true;
    } // 水平镜像
    elseif ($ori === 3) {
        $angle = 180;
    } // 180°
    elseif ($ori === 4) {
        $flipV = true;
    } // 垂直镜像
    elseif ($ori === 5) {
        $angle = -90;
        $flipH = true;
    } // 转置
    elseif ($ori === 6) {
        $angle = -90;
    } // 顺时针 90
    elseif ($ori === 7) {
        $angle = 90;
        $flipH = true;
    } // 反转置
    elseif ($ori === 8) {
        $angle = 90;
    } // 逆时针 90
    $im = $gd; // 当前
    if ($flipH) {
        imageflip($im, IMG_FLIP_HORIZONTAL);
    } // 水平
    if ($flipV) {
        imageflip($im, IMG_FLIP_VERTICAL);
    } // 垂直
    if ($angle !== 0) {
        $im = imagerotate($im, $angle, 0);
    } // 旋转
    return $im; // 返回
}

// 读取任意支持的图片文件，返回平面图像 + 元信息。
function xuLoadImageFile($path)
{ // 统一入口
    if (!is_file($path)) throw new RuntimeException('文件不存在：' . $path); // 检查
    $ext = xuFileExt($path); // 扩展名
    $rawExts = ['arw', 'nef', 'dng', 'cr2', 'cr3', 'raf', 'orf', 'rw2', 'pef']; // RAW
    if (in_array($ext, $rawExts, true)) { // RAW 兜底
        $buf = file_get_contents($path); // 读字节
        $jpeg = xuExtractLargestJpeg($buf); // 找预览
        if ($jpeg === null) throw new RuntimeException('该 RAW 未找到可用的内嵌 JPEG 预览'); // 失败
        $gd = imagecreatefromstring($jpeg); // 解码
        if (!$gd) throw new RuntimeException('RAW 内嵌 JPEG 解码失败'); // 失败
        $im = xuGdToPlanar($gd);
        imagedestroy($gd); // 转平面
        return ['image' => $im, 'meta' => ['format' => strtoupper($ext) . ' (embedded JPEG)', 'exif' => []]]; // 返回
    }
    if ($ext === 'tif' || $ext === 'tiff') { // TIFF
        $im = @xuDecodeTiffFile($path); // 手写解码
        if ($im) return ['image' => $im, 'meta' => ['format' => 'TIFF', 'exif' => xuReadExifSummary($path)]]; // 成功
        // 手写失败再让 GD 试一次（有些构建带 TIFF 支持）。
    }
    if ($ext === 'ico') { // ICO
        $im = @xuDecodeIcoFile($path); // 手写解码
        if ($im) return ['image' => $im, 'meta' => ['format' => 'ICO', 'exif' => []]]; // 成功
    }
    $bytes = @file_get_contents($path); // 其它格式读字节
    if ($bytes === false) throw new RuntimeException('无法读取文件'); // 失败
    $gd = @imagecreatefromstring($bytes); // GD 解码
    if (!$gd) throw new RuntimeException('不支持的图片格式：' . $ext); // 失败
    $gd = xuApplyExifOrientation($gd, $path); // 纠正方向
    $im = xuGdToPlanar($gd);
    imagedestroy($gd); // 转平面
    if (!$im) throw new RuntimeException('图像转换失败'); // 失败
    return ['image' => $im, 'meta' => ['format' => strtoupper($ext), 'exif' => xuReadExifSummary($path)]]; // 返回
}

// 把平面图编码成导出字节：返回 [bytes, ext, mime]。
function xuEncodeExportBytes($im, $format, $quality, $bit16)
{ // 导出与批处理共用
    $format = strtolower($format); // 统一
    if ($format === 'jpg' || $format === 'jpeg') return [xuEncodeViaGd($im, 'jpg', $quality), 'jpg', 'image/jpeg']; // JPG
    if ($format === 'png') return [xuEncodeViaGd($im, 'png', 100), 'png', 'image/png']; // PNG
    if ($format === 'bmp') return [xuEncodeBmpBytes($im), 'bmp', 'image/bmp']; // BMP
    if ($format === 'tif' || $format === 'tiff') return [xuEncodeTiffBytes($im, $bit16 ? 16 : 8), 'tif', 'image/tiff']; // TIFF
    if ($format === 'ico') return [xuEncodeIcoBytes($im), 'ico', 'image/x-icon']; // ICO
    if ($format === 'webp') return [xuEncodeViaGd($im, 'webp', $quality), 'webp', 'image/webp']; // WEBP
    throw new RuntimeException('不支持的导出格式：' . $format); // 失败
}

// 保存图像到文件。
function xuSaveImageFile($im, $path, $format, $quality, $bit16)
{ // 批处理用
    xuEnsureDir(dirname($path)); // 确保目录
    [$bytes, $ext, $mime] = xuEncodeExportBytes($im, $format, $quality, $bit16); // 编码
    if ($bytes === false) throw new RuntimeException('编码失败'); // 失败
    if (file_put_contents($path, $bytes) === false) throw new RuntimeException('写入失败：' . $path); // 写文件
    return $path; // 返回
}

// 按模板生成导出文件名：%name% %film% %paper% %date% %time% %index%。
function xuBuildExportFileName($pattern, $sourcePath, $params, $index)
{ // 徐某把模板做成小函数
    $name = pathinfo($sourcePath, PATHINFO_FILENAME); // 原名
    $film = $params['filmStock'] ?: 'none'; // 胶片
    $paper = $params['printStock'] ?: 'none'; // 相纸
    $result = $pattern ?: '%name%'; // 模板
    $result = str_replace('%name%', $name, $result); // 原名
    $result = str_replace('%film%', $film, $result); // 胶片
    $result = str_replace('%paper%', $paper, $result); // 相纸
    $result = str_replace('%date%', date('Ymd'), $result); // 日期
    $result = str_replace('%time%', date('His'), $result); // 时间
    $result = str_replace('%index%', str_pad((string)$index, 4, '0', STR_PAD_LEFT), $result); // 序号
    $result = preg_replace('/[\\\\\/:*?"<>|]/', '_', $result); // 去掉非法字符
    return $result; // 返回
}
