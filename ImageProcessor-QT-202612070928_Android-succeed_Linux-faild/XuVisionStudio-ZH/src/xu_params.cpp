#include "xu_cn_keywords.h"
// -----------------------------------------------------------------------------
// xu_params.cpp —— 参数模型的序列化、曲线数学与默认值
// 作者：徐某
// -----------------------------------------------------------------------------
#include "xu_params.h"                                                          // 引入自身头文件

#include <QJsonArray>                                                           // JSON 数组
#include <QJsonDocument>                                                        // JSON 文档
#include <QJsonValue>                                                           // JSON 值
#include <QByteArray>                                                           // 字节数组
#include <algorithm>                                                            // 排序等算法
#include <cmath>                                                                // 数学函数

// 构造函数：只做需要额外初始化的部分，其余字段在头文件里已给出默认值
参数集合::参数集合() // 构造函数实现
{
    曲线.恢复默认(); // 初始化曲线为线性
}

// 恢复默认参数：直接重新构造一个默认对象再赋值，保证不会漏掉任何字段
空类型 参数集合::恢复默认() // 重置实现
{
    *this = 参数集合(); // 使用默认构造结果覆盖自身
}

// ------------------------------ 曲线数学 ------------------------------------

// 规范化曲线点：保证至少两个点、x 在 0..1、按 x 升序，并去掉过近的重复点
空类型 规范化曲线(曲线点集& points) // 曲线规范化
{
    如果(points.size() < 2) // 点太少
    {
        points = {{0.0, 0.0}, {1.0, 1.0}}; // 退回线性曲线
        返回; // 结束
    }
    对于(QPointF & p: points) // 遍历每个点
    {
        p.setX(std::clamp(p.x(), 0.0, 1.0)); // 钳制输入
        p.setY(std::clamp(p.y(), 0.0, 1.0)); // 钳制输出
    }
    std::sort(points.begin(), points.end(), [](常量 QPointF& a, 常量 QPointF& b)
    {
        返回
        a.x() < b.x(); // 按 x 升序排序
    });
    曲线点集 filtered; // 过滤后的列表
    对于(常量 QPointF & p: points) // 遍历排序结果
    {
        如果(filtered.isEmpty() || std::fabs(p.x() - filtered.last().x()) > 1e-4) // 避免 x 重复
        filtered.append(p); // 保留有效点
    }
    如果(filtered.size() < 2) // 过滤后仍不足两点
    filtered = {{0.0, 0.0}, {1.0, 1.0}}; // 退回线性
    points = filtered; // 写回
}

// 单调三次插值（Fritsch-Carlson）：曲线平滑且不会出现“过冲”造成的假细节
静态 双精度 xuMonotoneCurve(常量 曲线点集& pts, 双精度 x) // 单调曲线求值
{
    常量 整数 n = pts.size(); // 点数
    如果(n == 0) // 空曲线
    返回 x; // 恒等映射
    如果(n == 1) // 只有一个点
    返回 pts[0]
    .
    y(); // 返回该点输出
    如果(x <= pts[0].x()) // 左端外
    返回 pts[0]
    .
    y(); // 取第一个点
    如果(x >= pts[n - 1].x()) // 右端外
    返回 pts[n - 1]
    .
    y(); // 取最后一个点
    整数 i = 0; // 区间索引
    当(i < n - 2 && x > pts[i + 1].x()) // 找到 x 所在区间


    
    ++i; // 向右移动
    常量 双精度 x0 = pts[i].x(); // 区间左端 x
    常量 双精度 x1 = pts[i + 1].x(); // 区间右端 x
    常量 双精度 y0 = pts[i].y(); // 区间左端 y
    常量 双精度 y1 = pts[i + 1].y(); // 区间右端 y
    常量 双精度 h = std::max(1e-6, x1 - x0); // 区间宽度（防零除）
    常量 双精度 t = (x - x0) / h; // 归一化位置
    // 用相邻斜率估计切线；端点使用单侧差分
    常量 双精度 d0 = (i > 0) ? (y0 - pts[i - 1].y()) / std::max(1e-6, x0 - pts[i - 1].x()) : (y1 - y0) / h;
    常量 双精度 d1 = (i + 2 < n) ? (pts[i + 2].y() - y1) / std::max(1e-6, pts[i + 2].x() - x1) : (y1 - y0) / h;
    常量 双精度 slope = (y1 - y0) / h; // 当前区间平均斜率
    // 限制切线，保证单调性，避免 S 形曲线过冲
    常量 双精度 m0 = (d0 * slope <= 0.0) ? 0.0 : d0; // 左切线
    常量 双精度 m1 = (d1 * slope <= 0.0) ? 0.0 : d1; // 右切线
    常量 双精度 t2 = t * t; // t 的平方
    常量 双精度 t3 = t2 * t; // t 的立方
    // 三次 Hermite 基函数插值
    常量 双精度 h00 = 2.0 * t3 - 3.0 * t2 + 1.0; // 端点 0 基函数
    常量 双精度 h10 = t3 - 2.0 * t2 + t; // 切线 0 基函数
    常量 双精度 h01 = -2.0 * t3 + 3.0 * t2; // 端点 1 基函数
    常量 双精度 h11 = t3 - t2; // 切线 1 基函数
    常量 双精度 value = h00 * y0 + h10 * h * m0 + h01 * y1 + h11 * h * m1; // Hermite 求值
    返回 std::clamp(value, 0.0, 1.0); // 输出钳制到合法范围
}

// 单点采样：规范曲线后求值
双精度 采样曲线(常量 曲线点集& points, 双精度 x) // 单点采样实现
{
    曲线点集 copy = points; // 复制一份避免修改调用者数据
    规范化曲线(copy); // 先规范化
    返回 xuMonotoneCurve(copy, std::clamp(x, 0.0, 1.0)); // 求值并返回
}

// 构建 256 项查找表：把所有曲线点一次性展开，后续逐像素只查表
空类型 构建曲线查找表(常量 曲线点集& points, 整数 lut[256]) // LUT 构建实现
{
    曲线点集 copy = points; // 复制并规范化
    规范化曲线(copy); // 规范化
    对于(整数 i = 0;
    i < 256;
    ++i
    ) // 遍历 256 个输入级别
    {
        常量 双精度 x = 双精度(i) / 255.0; // 归一化输入
        常量 双精度 y = xuMonotoneCurve(copy, x); // 曲线求值
        lut[i] = 整数(std::lround(std::clamp(y, 0.0, 1.0) * 255.0)); // 转 0..255 整数
    }
}

// ------------------------------ JSON 序列化 ----------------------------------

// 内部工具：把颜色写成 "#AARRGGBB" 字符串
静态 QString xuColorToString(常量 QColor& color) // 颜色转字符串
{
    返回
    color.name(QColor::HexArgb); // Qt 自带 ARGB 十六进制
}

// 内部工具：从字符串读颜色，非法时返回 fallback
静态 QColor xuColorFromString(常量 QString& text, 常量 QColor& fallback) // 字符串转颜色
{
    常量 QColor color(text); // 尝试解析
    返回
    color.isValid() ? color : fallback; // 解析失败用默认色
}

// 内部工具：曲线点转 JSON 数组
静态 QJsonArray xuCurveToJson(常量 曲线点集& points) // 曲线转 JSON
{
    QJsonArray array; // 结果数组
    对于(常量 QPointF & p: points) // 遍历控制点
    {
        QJsonObject item; // 单个点对象
        item.insert(QStringLiteral("x"), p.x()); // 写入 x
        item.insert(QStringLiteral("y"), p.y()); // 写入 y
        array.append(item); // 加入数组
    }
    返回 array; // 返回
}

// 内部工具：从 JSON 数组读取曲线点
静态 曲线点集 xuCurveFromJson(常量 QJsonValue& value, 常量 曲线点集& fallback)
{
    如果(!value.isArray()) // 不是数组
    返回 fallback; // 使用默认曲线
    曲线点集 result; // 结果
    常量 QJsonArray array = value.toArray(); // 转数组
    对于(常量 QJsonValue & item: array) // 遍历每一项
    {
        如果(!item.isObject()) // 非法项
        继续; // 跳过
        常量 QJsonObject object = item.toObject(); // 转对象
        常量 双精度 x = object.value(QStringLiteral("x")).toDouble(); // 读取 x
        常量 双精度 y = object.value(QStringLiteral("y")).toDouble(); // 读取 y
        result.append(QPointF(x, y)); // 追加点
    }
    如果(result.size() < 2) // 点数不足
    返回 fallback; // 用默认曲线
    返回 result; // 返回读取结果
}

// 序列化：把所有字段写入 JSON 对象（键名保持稳定的英文，兼容旧预设）
QJsonObject 参数集合::toJson() 常量 // 序列化实现
{
    QJsonObject o; // 结果对象
    // 几何
    o.insert(QStringLiteral("quarterTurns"), 四分之一转); // 90 度旋转次数
    o.insert(QStringLiteral("straighten"), 校正角度); // 校正角度
    o.insert(QStringLiteral("flipH"), 水平翻转); // 水平翻转
    o.insert(QStringLiteral("flipV"), 垂直翻转); // 垂直翻转
    o.insert(QStringLiteral("cropEnabled"), 裁剪启用); // 裁剪开关
    o.insert(QStringLiteral("cropX"), 裁剪左); // 裁剪左
    o.insert(QStringLiteral("cropY"), 裁剪上); // 裁剪上
    o.insert(QStringLiteral("cropW"), 裁剪宽); // 裁剪宽
    o.insert(QStringLiteral("cropH"), 裁剪高); // 裁剪高
    o.insert(QStringLiteral("resizeEnabled"), 缩放启用); // 缩放开关
    o.insert(QStringLiteral("resizeWidth"), 缩放宽); // 目标宽
    o.insert(QStringLiteral("resizeHeight"), 缩放高); // 目标高
    o.insert(QStringLiteral("resizeKeepAspect"), 缩放保持比例); // 保持比例
    o.insert(QStringLiteral("colorSpace"), 色彩空间); // 色彩空间
    // 白平衡
    o.insert(QStringLiteral("temperature"), 色温); // 色温
    o.insert(QStringLiteral("tint"), 色调); // 色调
    o.insert(QStringLiteral("wbEnabled"), 白平衡启用); // 白平衡开关
    o.insert(QStringLiteral("wbShiftR"), 白平衡红偏移); // 红微调
    o.insert(QStringLiteral("wbShiftG"), 白平衡绿偏移); // 绿微调
    o.insert(QStringLiteral("wbShiftB"), 白平衡蓝偏移); // 蓝微调
    // 明暗
    o.insert(QStringLiteral("exposure"), 曝光); // 曝光
    o.insert(QStringLiteral("contrast"), 对比度); // 对比度
    o.insert(QStringLiteral("highlights"), 高光); // 高光
    o.insert(QStringLiteral("shadows"), 阴影); // 阴影
    o.insert(QStringLiteral("whites"), 白色色阶); // 白色
    o.insert(QStringLiteral("blacks"), 黑色色阶); // 黑色
    o.insert(QStringLiteral("brightness"), 亮度); // 亮度
    o.insert(QStringLiteral("gamma"), 伽马); // 伽马
    o.insert(QStringLiteral("blackPoint"), 黑场); // 黑场
    o.insert(QStringLiteral("whitePoint"), 白场); // 白场
    // 曲线
    QJsonObject curveObject; // 曲线对象
    curveObject.insert(QStringLiteral("enabled"), 曲线.enabled); // 开关
    curveObject.insert(QStringLiteral("rgb"), xuCurveToJson(曲线.rgb)); // 主曲线
    curveObject.insert(QStringLiteral("red"), xuCurveToJson(曲线.red)); // 红曲线
    curveObject.insert(QStringLiteral("green"), xuCurveToJson(曲线.green)); // 绿曲线
    curveObject.insert(QStringLiteral("blue"), xuCurveToJson(曲线.blue)); // 蓝曲线
    o.insert(QStringLiteral("curve"), curveObject); // 写入
    // 颜色
    o.insert(QStringLiteral("saturation"), 饱和度); // 饱和度
    o.insert(QStringLiteral("vibrance"), 自然饱和度); // 自然饱和度
    o.insert(QStringLiteral("hueShift"), 色相偏移); // 色相偏移
    QJsonArray shadowArray{阴影颜色平衡[0], 阴影颜色平衡[1], 阴影颜色平衡[2]};
    o.insert(QStringLiteral("colorBalanceShadow"), shadowArray); // 阴影平衡
    QJsonArray midArray{中间调颜色平衡[0], 中间调颜色平衡[1], 中间调颜色平衡[2]};
    o.insert(QStringLiteral("colorBalanceMid"), midArray); // 中间调平衡
    QJsonArray highArray{高光颜色平衡[0], 高光颜色平衡[1], 高光颜色平衡[2]};
    o.insert(QStringLiteral("colorBalanceHigh"), highArray); // 高光平衡
    o.insert(QStringLiteral("splitToneEnabled"), 分离色调启用); // 分离色调开关
    o.insert(QStringLiteral("splitShadowHue"), 分离阴影色相); // 阴影色相
    o.insert(QStringLiteral("splitShadowSat"), 分离阴影饱和); // 阴影饱和度
    o.insert(QStringLiteral("splitHighlightHue"), 分离高光色相); // 高光色相
    o.insert(QStringLiteral("splitHighlightSat"), 分离高光饱和); // 高光饱和度
    o.insert(QStringLiteral("splitBalance"), 分离平衡); // 分离平衡
    QJsonArray hslArray; // 八色区数组
    对于(整数 i = 0;
    i < 色区数量;
    ++i
    ) // 遍历色区
    {
        QJsonArray band{hsl[i].hue, hsl[i].饱和度, hsl[i].luminance}; // 单个色区三值
        hslArray.append(band); // 加入
    }
    o.insert(QStringLiteral("hsl"), hslArray); // 写入
    // 细节
    o.insert(QStringLiteral("clarity"), 清晰度); // 清晰度
    o.insert(QStringLiteral("dehaze"), 去雾); // 去雾
    o.insert(QStringLiteral("texture"), 纹理); // 纹理
    o.insert(QStringLiteral("sharpenAmount"), 锐化强度); // 锐化强度
    o.insert(QStringLiteral("sharpenRadius"), 锐化半径); // 锐化半径
    o.insert(QStringLiteral("sharpenThreshold"), 锐化阈值); // 锐化阈值
    o.insert(QStringLiteral("denoiseLuma"), 亮度降噪); // 亮度降噪
    o.insert(QStringLiteral("denoiseChroma"), 色彩降噪); // 色彩降噪
    // 胶片
    o.insert(QStringLiteral("filmStock"), 胶片型号); // 胶片
    o.insert(QStringLiteral("filmStrength"), 胶片强度); // 胶片强度
    o.insert(QStringLiteral("filmExposure"), 胶片曝光); // 胶片曝光
    o.insert(QStringLiteral("autoExposure"), 自动测光); // 自动曝光
    o.insert(QStringLiteral("printStock"), 相纸型号); // 相纸
    o.insert(QStringLiteral("printExposure"), 放大曝光); // 放大曝光
    o.insert(QStringLiteral("printY"), 黄滤镜); // 黄滤镜
    o.insert(QStringLiteral("printM"), 洋红滤镜); // 洋红滤镜
    o.insert(QStringLiteral("preflash"), 预闪); // 预闪
    o.insert(QStringLiteral("grainEnabled"), 颗粒启用); // 颗粒开关
    o.insert(QStringLiteral("grainAmount"), 颗粒强度); // 颗粒强度
    o.insert(QStringLiteral("grainSize"), 颗粒大小); // 颗粒大小
    o.insert(QStringLiteral("grainRoughness"), 颗粒粗糙度); // 颗粒粗糙度
    o.insert(QStringLiteral("grainColor"), 彩色颗粒); // 彩色颗粒
    o.insert(QStringLiteral("halationEnabled"), 光晕启用); // 光晕开关
    o.insert(QStringLiteral("halationAmount"), 光晕强度); // 光晕强度
    o.insert(QStringLiteral("halationScale"), 光晕范围); // 光晕范围
    o.insert(QStringLiteral("halationProtect"), 光晕高光保护); // 高光保护
    o.insert(QStringLiteral("glareEnabled"), 眩光启用); // 眩光开关
    o.insert(QStringLiteral("glareAmount"), 眩光强度); // 眩光强度
    o.insert(QStringLiteral("glareThreshold"), 眩光阈值); // 眩光阈值
    o.insert(QStringLiteral("diffusionEnabled"), 柔光镜启用); // 柔光开关
    o.insert(QStringLiteral("diffusionType"), 柔光镜类型); // 柔光类型
    o.insert(QStringLiteral("diffusionStrength"), 柔光镜强度); // 柔光强度
    o.insert(QStringLiteral("contrastMaskEnabled"), 对比遮罩启用); // 对比遮罩
    o.insert(QStringLiteral("contrastMaskHighlights"), 对比遮罩高光); // 高光扩展
    o.insert(QStringLiteral("contrastMaskShadows"), 对比遮罩阴影); // 阴影压缩
    o.insert(QStringLiteral("sceneLatitudeEnabled"), 宽容度启用); // 宽容度开关
    o.insert(QStringLiteral("sceneHighRoom"), 高光容纳); // 高光容纳
    o.insert(QStringLiteral("sceneShadowRoom"), 阴影容纳); // 阴影容纳
    o.insert(QStringLiteral("sceneRolloff"), 宽容度过渡); // 过渡柔和度
    o.insert(QStringLiteral("lensBlur"), 镜头柔化); // 镜头柔化
    o.insert(QStringLiteral("edrEnabled"), 动态范围扩展); // 动态范围
    o.insert(QStringLiteral("vignetteEnabled"), 暗角启用); // 暗角开关
    o.insert(QStringLiteral("vignetteAmount"), 暗角强度); // 暗角强度
    o.insert(QStringLiteral("vignetteMidpoint"), 暗角中心); // 暗角中心
    o.insert(QStringLiteral("vignetteFeather"), 暗角羽化); // 暗角羽化
    // 特效
    o.insert(QStringLiteral("effectType"), 特效类型); // 特效类型
    o.insert(QStringLiteral("effectAmount"), 特效强度); // 特效强度
    o.insert(QStringLiteral("effectRadius"), 特效半径); // 特效半径
    o.insert(QStringLiteral("effectAngle"), 特效角度); // 动感角度
    o.insert(QStringLiteral("posterizeLevels"), 色调分离级数); // 分离级数
    o.insert(QStringLiteral("thresholdValue"), 阈值); // 二值阈值
    o.insert(QStringLiteral("thresholdAdaptive"), 自适应阈值); // 自适应阈值
    o.insert(QStringLiteral("sobelOverlay"), 边缘叠加); // 边缘叠加
    o.insert(QStringLiteral("pixelSize"), 像素块大小); // 像素块
    o.insert(QStringLiteral("duotoneShadow"), xuColorToString(双色调暗部)); // 双色调暗部
    o.insert(QStringLiteral("duotoneHighlight"), xuColorToString(双色调亮部)); // 双色调亮部
    o.insert(QStringLiteral("softGlowThreshold"), 柔光阈值); // 柔光阈值
    // CV
    o.insert(QStringLiteral("cvEnabled"), 视觉工具启用); // CV 总开关
    o.insert(QStringLiteral("cvUseGray"), 视觉先灰度); // 灰度化开关
    o.insert(QStringLiteral("grayWeightR"), 灰度红权重); // 灰度权重 R
    o.insert(QStringLiteral("grayWeightG"), 灰度绿权重); // 灰度权重 G
    o.insert(QStringLiteral("grayWeightB"), 灰度蓝权重); // 灰度权重 B
    o.insert(QStringLiteral("meanRadius"), 均值半径); // 均值滤波半径
    o.insert(QStringLiteral("cvGamma"), 视觉伽马); // CV 伽马
    o.insert(QStringLiteral("cvToneFunction"), 视觉函数); // 函数变换
    o.insert(QStringLiteral("cvToneParam"), 视觉函数参数); // 函数参数
    o.insert(QStringLiteral("faceDetectEnabled"), 人脸检测启用); // 人脸检测
    o.insert(QStringLiteral("faceEnhance"), 人脸增强); // 人脸增强
    // 水印
    o.insert(QStringLiteral("wmEnabled"), 水印启用); // 水印开关
    o.insert(QStringLiteral("wmText"), 水印文字); // 水印文字
    o.insert(QStringLiteral("wmFontFamily"), 水印字体); // 水印字体
    o.insert(QStringLiteral("wmSize"), 水印字号); // 字号
    o.insert(QStringLiteral("wmColor"), xuColorToString(水印颜色)); // 水印颜色
    o.insert(QStringLiteral("wmOpacity"), 水印不透明度); // 不透明度
    o.insert(QStringLiteral("wmPosition"), 水印位置); // 位置
    o.insert(QStringLiteral("wmRotation"), 水印旋转); // 旋转
    o.insert(QStringLiteral("wmMargin"), 水印边距); // 边距
    o.insert(QStringLiteral("wmTile"), 水印平铺); // 平铺
    o.insert(QStringLiteral("wmImagePath"), 水印图片); // 图片水印
    o.insert(QStringLiteral("wmImageScale"), 水印图片比例); // 图片比例
    // 导出
    o.insert(QStringLiteral("exportQuality"), 导出质量); // 质量
    o.insert(QStringLiteral("exportFormat"), 导出格式); // 格式
    o.insert(QStringLiteral("exportKeepMetadata"), 导出保留信息); // 元数据
    o.insert(QStringLiteral("exportFileNamePattern"), 导出文件名模板); // 文件名模板
    返回 o; // 返回完整对象
}

// 反序列化：缺省字段保持当前值/默认值，兼容未来新增字段
空类型 参数集合::fromJson(常量 QJsonObject& o) // 反序列化实现
{
    // 小工具：读取 double/int/bool/string，字段不存在时保持原值
    自动 readDouble = [&](常量 字符* key, 双精度& target)
    {
        // 读 double
        常量 QJsonValue v = o.value(QLatin1String(key)); // 取值
        如果(v.isDouble())
        target = v.toDouble(); // 类型正确才覆盖
    };
    自动 readInt = [&](常量 字符* key, 整数& target)
    {
        // 读整数
        常量 QJsonValue v = o.value(QLatin1String(key)); // 取值
        如果(v.isDouble())
        target = v.toInt(); // 覆盖
    };
    自动 readBool = [&](常量 字符* key, 布尔& target)
    {
        // 读布尔
        常量 QJsonValue v = o.value(QLatin1String(key)); // 取值
        如果(v.isBool())
        target = v.toBool(); // 覆盖
    };
    自动 readString = [&](常量 字符* key, QString& target)
    {
        // 读字符串
        常量 QJsonValue v = o.value(QLatin1String(key)); // 取值
        如果(v.isString())
        target = v.toString(); // 覆盖
    };
    // 几何
    readInt("quarterTurns", 四分之一转); // 旋转次数
    readDouble("straighten", 校正角度); // 校正角
    readBool("flipH", 水平翻转); // 水平翻转
    readBool("flipV", 垂直翻转); // 垂直翻转
    readBool("cropEnabled", 裁剪启用); // 裁剪开关
    readDouble("cropX", 裁剪左); // 裁剪左
    readDouble("cropY", 裁剪上); // 裁剪上
    readDouble("cropW", 裁剪宽); // 裁剪宽
    readDouble("cropH", 裁剪高); // 裁剪高
    readBool("resizeEnabled", 缩放启用); // 缩放开关
    readInt("resizeWidth", 缩放宽); // 目标宽
    readInt("resizeHeight", 缩放高); // 目标高
    readBool("resizeKeepAspect", 缩放保持比例); // 保持比例
    readString("colorSpace", 色彩空间); // 色彩空间
    // 白平衡
    readDouble("temperature", 色温); // 色温
    readDouble("tint", 色调); // 色调
    readBool("wbEnabled", 白平衡启用); // 白平衡开关
    readDouble("wbShiftR", 白平衡红偏移); // 红微调
    readDouble("wbShiftG", 白平衡绿偏移); // 绿微调
    readDouble("wbShiftB", 白平衡蓝偏移); // 蓝微调
    // 明暗
    readDouble("exposure", 曝光); // 曝光
    readDouble("contrast", 对比度); // 对比度
    readDouble("highlights", 高光); // 高光
    readDouble("shadows", 阴影); // 阴影
    readDouble("whites", 白色色阶); // 白色
    readDouble("blacks", 黑色色阶); // 黑色
    readDouble("brightness", 亮度); // 亮度
    readDouble("gamma", 伽马); // 伽马
    readDouble("blackPoint", 黑场); // 黑场
    readDouble("whitePoint", 白场); // 白场
    // 曲线
    常量 QJsonValue curveValue = o.value(QStringLiteral("curve")); // 取曲线对象
    如果(curveValue.isObject()) // 是对象才读取
    {
        常量 QJsonObject c = curveValue.toObject(); // 转对象
        曲线.enabled = c.value(QStringLiteral("enabled")).toBool(曲线.enabled); // 显式读取
        曲线.rgb = xuCurveFromJson(c.value(QStringLiteral("rgb")), 曲线.rgb); // 主曲线
        曲线.red = xuCurveFromJson(c.value(QStringLiteral("red")), 曲线.red); // 红曲线
        曲线.green = xuCurveFromJson(c.value(QStringLiteral("green")), 曲线.green); // 绿曲线
        曲线.blue = xuCurveFromJson(c.value(QStringLiteral("blue")), 曲线.blue); // 蓝曲线
    }
    // 颜色
    readDouble("saturation", 饱和度); // 饱和度
    readDouble("vibrance", 自然饱和度); // 自然饱和度
    readDouble("hueShift", 色相偏移); // 色相偏移
    自动 readTriple = [&](常量 字符* key, 双精度 target[3])
    {
        // 读三元素数组
        常量 QJsonValue v = o.value(QLatin1String(key)); // 取值
        如果(!v.isArray())
        返回; // 非数组跳过
        常量 QJsonArray a = v.toArray(); // 转数组
        对于(整数 i = 0;
        i < 3 && i < a.size();
        ++i
        ) // 最多三个
        target[i] = a.at(i).toDouble(); // 逐项覆盖
    };
    readTriple("colorBalanceShadow", 阴影颜色平衡); // 阴影平衡
    readTriple("colorBalanceMid", 中间调颜色平衡); // 中间调平衡
    readTriple("colorBalanceHigh", 高光颜色平衡); // 高光平衡
    readBool("splitToneEnabled", 分离色调启用); // 分离色调开关
    readDouble("splitShadowHue", 分离阴影色相); // 阴影色相
    readDouble("splitShadowSat", 分离阴影饱和); // 阴影饱和
    readDouble("splitHighlightHue", 分离高光色相); // 高光色相
    readDouble("splitHighlightSat", 分离高光饱和); // 高光饱和
    readDouble("splitBalance", 分离平衡); // 分离平衡
    常量 QJsonValue hslValue = o.value(QStringLiteral("hsl")); // 取八色区
    如果(hslValue.isArray()) // 是数组才读
    {
        常量 QJsonArray hslArray = hslValue.toArray(); // 转数组
        对于(整数 i = 0;
        i < 色区数量 && i < hslArray.size();
        ++i
        ) // 逐色区
        {
            常量 QJsonArray band = hslArray.at(i).toArray(); // 单个色区
            如果(band.size() >= 3) // 至少三个值
            {
                hsl[i].hue = band.at(0).toDouble(); // 色相
                hsl[i].饱和度 = band.at(1).toDouble(); // 饱和度
                hsl[i].luminance = band.at(2).toDouble(); // 明度
            }
        }
    }
    // 细节
    readDouble("clarity", 清晰度); // 清晰度
    readDouble("dehaze", 去雾); // 去雾
    readDouble("texture", 纹理); // 纹理
    readDouble("sharpenAmount", 锐化强度); // 锐化强度
    readDouble("sharpenRadius", 锐化半径); // 锐化半径
    readDouble("sharpenThreshold", 锐化阈值); // 锐化阈值
    readDouble("denoiseLuma", 亮度降噪); // 亮度降噪
    readDouble("denoiseChroma", 色彩降噪); // 色彩降噪
    // 胶片
    readString("filmStock", 胶片型号); // 胶片
    readDouble("filmStrength", 胶片强度); // 胶片强度
    readDouble("filmExposure", 胶片曝光); // 胶片曝光
    readBool("autoExposure", 自动测光); // 自动曝光
    readString("printStock", 相纸型号); // 相纸
    readDouble("printExposure", 放大曝光); // 放大曝光
    readDouble("printY", 黄滤镜); // 黄滤镜
    readDouble("printM", 洋红滤镜); // 洋红滤镜
    readDouble("preflash", 预闪); // 预闪
    readBool("grainEnabled", 颗粒启用); // 颗粒开关
    readDouble("grainAmount", 颗粒强度); // 颗粒强度
    readDouble("grainSize", 颗粒大小); // 颗粒大小
    readDouble("grainRoughness", 颗粒粗糙度); // 颗粒粗糙度
    readDouble("grainColor", 彩色颗粒); // 彩色颗粒
    readBool("halationEnabled", 光晕启用); // 光晕开关
    readDouble("halationAmount", 光晕强度); // 光晕强度
    readDouble("halationScale", 光晕范围); // 光晕范围
    readDouble("halationProtect", 光晕高光保护); // 高光保护
    readBool("glareEnabled", 眩光启用); // 眩光开关
    readDouble("glareAmount", 眩光强度); // 眩光强度
    readDouble("glareThreshold", 眩光阈值); // 眩光阈值
    readBool("diffusionEnabled", 柔光镜启用); // 柔光开关
    readInt("diffusionType", 柔光镜类型); // 柔光类型
    readDouble("diffusionStrength", 柔光镜强度); // 柔光强度
    readBool("contrastMaskEnabled", 对比遮罩启用); // 对比遮罩
    readDouble("contrastMaskHighlights", 对比遮罩高光); // 高光扩展
    readDouble("contrastMaskShadows", 对比遮罩阴影); // 阴影压缩
    readBool("sceneLatitudeEnabled", 宽容度启用); // 宽容度开关
    readDouble("sceneHighRoom", 高光容纳); // 高光容纳
    readDouble("sceneShadowRoom", 阴影容纳); // 阴影容纳
    readDouble("sceneRolloff", 宽容度过渡); // 过渡柔和度
    readDouble("lensBlur", 镜头柔化); // 镜头柔化
    readBool("edrEnabled", 动态范围扩展); // 动态范围
    readBool("vignetteEnabled", 暗角启用); // 暗角开关
    readDouble("vignetteAmount", 暗角强度); // 暗角强度
    readDouble("vignetteMidpoint", 暗角中心); // 暗角中心
    readDouble("vignetteFeather", 暗角羽化); // 暗角羽化
    // 特效
    readInt("effectType", 特效类型); // 特效类型
    readDouble("effectAmount", 特效强度); // 强度
    readDouble("effectRadius", 特效半径); // 半径
    readDouble("effectAngle", 特效角度); // 角度
    readInt("posterizeLevels", 色调分离级数); // 分离级数
    readInt("thresholdValue", 阈值); // 阈值
    readBool("thresholdAdaptive", 自适应阈值); // 自适应
    readBool("sobelOverlay", 边缘叠加); // 边缘叠加
    readDouble("pixelSize", 像素块大小); // 像素块
    {
        常量 QJsonValue v = o.value(QStringLiteral("duotoneShadow")); // 读取暗部颜色
        如果(v.isString())
        双色调暗部 = xuColorFromString(v.toString(), 双色调暗部);
        常量 QJsonValue v2 = o.value(QStringLiteral("duotoneHighlight")); // 读取亮部颜色
        如果(v2.isString())
        双色调亮部 = xuColorFromString(v2.toString(), 双色调亮部);
    }
    readDouble("softGlowThreshold", 柔光阈值); // 柔光阈值
    // CV
    readBool("cvEnabled", 视觉工具启用); // CV 总开关
    readBool("cvUseGray", 视觉先灰度); // 灰度化
    readInt("grayWeightR", 灰度红权重); // 权重 R
    readInt("grayWeightG", 灰度绿权重); // 权重 G
    readInt("grayWeightB", 灰度蓝权重); // 权重 B
    readInt("meanRadius", 均值半径); // 均值滤波
    readDouble("cvGamma", 视觉伽马); // 伽马
    readInt("cvToneFunction", 视觉函数); // 函数类型
    readInt("cvToneParam", 视觉函数参数); // 函数参数
    readBool("faceDetectEnabled", 人脸检测启用); // 人脸检测
    readBool("faceEnhance", 人脸增强); // 人脸增强
    // 水印
    readBool("wmEnabled", 水印启用); // 水印开关
    readString("wmText", 水印文字); // 文字
    readString("wmFontFamily", 水印字体); // 字体
    readDouble("wmSize", 水印字号); // 字号
    {
        常量 QJsonValue v = o.value(QStringLiteral("wmColor")); // 颜色
        如果(v.isString())
        水印颜色 = xuColorFromString(v.toString(), 水印颜色);
    }
    readDouble("wmOpacity", 水印不透明度); // 不透明度
    readInt("wmPosition", 水印位置); // 位置
    readDouble("wmRotation", 水印旋转); // 旋转
    readDouble("wmMargin", 水印边距); // 边距
    readBool("wmTile", 水印平铺); // 平铺
    readString("wmImagePath", 水印图片); // 图片
    readDouble("wmImageScale", 水印图片比例); // 图片比例
    // 导出
    readInt("exportQuality", 导出质量); // 质量
    readString("exportFormat", 导出格式); // 格式
    readBool("exportKeepMetadata", 导出保留信息); // 元数据
    readString("exportFileNamePattern", 导出文件名模板); // 文件名模板
}

// 比较：直接比较序列化结果，JSON 键顺序由 QJsonObject 内部排序保证稳定
布尔 参数集合::是否相同(常量 参数集合& other) 常量 // 比较实现
{
    返回 转二进制()
    ==
    other.转二进制(); // 统一转二进制比较
}

// 二进制序列化：JSON → UTF-8 → zlib 压缩，体积小、读取快
QByteArray 参数集合::转二进制() 常量 // 序列化
{
    常量 QByteArray json = QJsonDocument(toJson()).toJson(QJsonDocument::Compact); // 紧凑 JSON
    返回 qCompress(json, 6); // 压缩级别 6
}

// 二进制反序列化：解压后按 JSON 读取
空类型 参数集合::读二进制(常量 QByteArray& bytes) // 反序列化
{
    常量 QByteArray json = qUncompress(bytes); // 解压
    如果(json.isEmpty()) // 解压失败
    返回; // 保持当前值
    常量 QJsonDocument document = QJsonDocument::fromJson(json); // 解析
    如果(document.isObject()) // 必须是对象
    fromJson(document.object()); // 应用
}