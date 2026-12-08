#include "xu_cn_keywords.h"
// -----------------------------------------------------------------------------
// xu_film.cpp —— 胶片/相纸资料库与外观渲染
// 作者：徐某
// -----------------------------------------------------------------------------
#include "xu_film.h"                                                            // 自身接口
#include "xu_common.h"                                                          // 公共工具
#include "xu_image.h"                                                           // 自动曝光等

#include <QColor>                                                               // 颜色
#include <cmath>                                                                // 数学
#include <cstring>                                                              // 内存复制

// 内部工具：构造一条胶片资料，减少重复代码
静态 胶片资料 makeFilm(常量 QString& id, 常量 QString& zh, 常量 QString& en, 常量 QString& group,
                 双精度 对比度, 双精度 饱和度, 双精度 warmth, 双精度 lift,
                 双精度 shoulder, 双精度 toe, 双精度 颗粒, 双精度 halation,
                 布尔 mono, 双精度 rBias, 双精度 gBias, 双精度 bBias) // 构造胶片
{
    胶片资料 p; // 结果
    p.id = id; // id
    p.nameZh = zh; // 中文名
    p.nameEn = en; // 英文名
    p.group = group; // 分组
    p.对比度 = 对比度; // 对比
    p.饱和度 = 饱和度; // 饱和
    p.warmth = warmth; // 暖调
    p.lift = lift; // 暗部抬升
    p.shoulder = shoulder; // 肩部
    p.toe = toe; // 趾部
    p.grainHint = 颗粒; // 颗粒
    p.halationHint = halation; // 光晕
    p.monochrome = mono; // 黑白
    p.redBias = rBias; // 红偏置
    p.greenBias = gBias; // 绿偏置
    p.blueBias = bBias; // 蓝偏置
    返回 p; // 返回
}

// 内部工具：设置色彩矩阵（单位矩阵 + 交叉项）
静态 空类型 setMatrix(胶片资料& p, 双精度 rr, 双精度 rg, 双精度 rb,
                 双精度 gr, 双精度 gg, 双精度 gb, 双精度 br, 双精度 bg, 双精度 bb) // 设置矩阵
{
    p.matrix[0] = rr;
    p.matrix[1] = rg;
    p.matrix[2] = rb; // 第一行
    p.matrix[3] = gr;
    p.matrix[4] = gg;
    p.matrix[5] = gb; // 第二行
    p.matrix[6] = br;
    p.matrix[7] = bg;
    p.matrix[8] = bb; // 第三行
}

// 内部工具：设置染色
静态 空类型 setTints(胶片资料& p, 双精度 sr, 双精度 sg, 双精度 sb,
                双精度 hr, 双精度 hg, 双精度 hb) // 设置染色
{
    p.shadowTint[0] = sr;
    p.shadowTint[1] = sg;
    p.shadowTint[2] = sb; // 暗部
    p.highlightTint[0] = hr;
    p.highlightTint[1] = hg;
    p.highlightTint[2] = hb; // 高光
}

// 全部胶片资料：延迟初始化，只创建一次
常量 std::vector<胶片资料>& 胶片资料列表() // 胶片列表
{
    静态 std::vector<胶片资料> list; // 静态列表
    如果(!list.empty()) // 已初始化
    返回 list; // 直接返回
    // 中性（关闭胶片模拟）
    胶片资料 none = makeFilm(QStringLiteral("none"), QStringLiteral("无（数字直出）"),
                         QStringLiteral("None (Digital)"), QStringLiteral("none"),
                         0.35, 1.0, 0.0, 0.0, 0.1, 0.0, 0.0, 0.0, 假, 0, 0, 0);
    list.push_back(none); // 加入
    // 柯达 Portra 400：肤色柔和、暖调、宽容度高
    胶片资料 portra = makeFilm(QStringLiteral("kodak_portra_400"), QStringLiteral("柯达 Portra 400"),
                           QStringLiteral("Kodak Portra 400"), QStringLiteral("negative"),
                           0.42, 0.98, 0.22, 0.020, 0.45, 0.18, 18.0, 28.0, 假, 0.0, 0.0, 0.0);
    setMatrix(portra, 1.04, 0.02, -0.01, -0.01, 1.01, 0.02, 0.0, 0.01, 0.97); // 轻微暖矩阵
    setTints(portra, 0.012, 0.006, 0.020, 0.020, 0.014, -0.004); // 青暗部/暖高光
    list.push_back(portra); // 加入
    // 柯达 Ektar 100：高饱和、细颗粒、冷艳
    胶片资料 ektar = makeFilm(QStringLiteral("kodak_ektar_100"), QStringLiteral("柯达 Ektar 100"),
                          QStringLiteral("Kodak Ektar 100"), QStringLiteral("negative"),
                          0.58, 1.16, -0.04, 0.004, 0.30, 0.30, 10.0, 16.0, 假, 0, 0, 0);
    setMatrix(ektar, 1.08, -0.02, 0.0, -0.02, 1.04, 0.0, 0.0, -0.02, 1.05); // 高饱和矩阵
    setTints(ektar, -0.004, 0.0, 0.010, 0.006, 0.010, -0.004); // 冷暗部
    list.push_back(ektar); // 加入
    // 柯达 Gold 200：金色暖调、颗粒明显
    胶片资料 gold = makeFilm(QStringLiteral("kodak_gold_200"), QStringLiteral("柯达 Gold 200"),
                         QStringLiteral("Kodak Gold 200"), QStringLiteral("negative"),
                         0.50, 1.06, 0.30, 0.026, 0.42, 0.22, 26.0, 22.0, 假, 0, 0, 0);
    setTints(gold, 0.018, 0.010, -0.006, 0.030, 0.018, -0.012); // 金暖
    list.push_back(gold); // 加入
    // 柯达 UltraMax 400：日用万能卷
    胶片资料 ultra = makeFilm(QStringLiteral("kodak_ultramax_400"), QStringLiteral("柯达 UltraMax 400"),
                          QStringLiteral("Kodak UltraMax 400"), QStringLiteral("negative"),
                          0.47, 1.04, 0.18, 0.030, 0.40, 0.24, 30.0, 26.0, 假, 0, 0, 0);
    setTints(ultra, 0.012, 0.008, 0.0, 0.022, 0.014, -0.008); // 暖调
    list.push_back(ultra); // 加入
    // 富士 Superia 400：绿调、冷色阴影
    胶片资料 superia = makeFilm(QStringLiteral("fujifilm_superia_400"), QStringLiteral("富士 Superia 400"),
                            QStringLiteral("Fujifilm Superia 400"), QStringLiteral("negative"),
                            0.50, 1.08, -0.10, 0.018, 0.38, 0.26, 28.0, 20.0, 假, 0, 0, 0);
    setMatrix(superia, 0.99, 0.0, 0.0, 0.015, 1.03, -0.01, 0.0, 0.02, 1.0); // 绿调矩阵
    setTints(superia, -0.010, 0.012, 0.016, 0.004, 0.010, -0.010); // 青绿
    list.push_back(superia); // 加入
    // 富士 Velvia 50：风光反转片，极高饱和
    胶片资料 velvia = makeFilm(QStringLiteral("fujifilm_velvia_50"), QStringLiteral("富士 Velvia 50"),
                           QStringLiteral("Fujifilm Velvia 50"), QStringLiteral("positive"),
                           0.72, 1.30, -0.06, 0.0, 0.22, 0.42, 8.0, 10.0, 假, 0, 0, 0);
    setMatrix(velvia, 1.10, -0.03, 0.0, -0.02, 1.10, -0.02, -0.02, -0.03, 1.10); // 强饱和矩阵
    setTints(velvia, -0.006, 0.0, 0.012, 0.010, 0.006, -0.006); // 冷暗部
    list.push_back(velvia); // 加入
    // 富士 Provia 100F：中性反转片
    胶片资料 provia = makeFilm(QStringLiteral("fujifilm_provia_100f"), QStringLiteral("富士 Provia 100F"),
                           QStringLiteral("Fujifilm Provia 100F"), QStringLiteral("positive"),
                           0.56, 1.10, -0.02, 0.006, 0.32, 0.28, 12.0, 12.0, 假, 0, 0, 0);
    list.push_back(provia); // 加入
    // 柯达 Portra 800：高感、暖、宽容度极大
    胶片资料 portra800 = makeFilm(QStringLiteral("kodak_portra_800"), QStringLiteral("柯达 Portra 800"),
                              QStringLiteral("Kodak Portra 800"), QStringLiteral("negative"),
                              0.44, 0.98, 0.26, 0.035, 0.52, 0.18, 34.0, 34.0, 假, 0, 0, 0);
    setTints(portra800, 0.014, 0.008, 0.020, 0.024, 0.016, -0.008); // 暖
    list.push_back(portra800); // 加入
    // Cinestill 800T：钨丝灯平衡、强烈红色光晕
    胶片资料 cinestill = makeFilm(QStringLiteral("cinestill_800t"), QStringLiteral("Cinestill 800T"),
                              QStringLiteral("Cinestill 800T"), QStringLiteral("negative"),
                              0.48, 1.02, -0.24, 0.030, 0.46, 0.20, 32.0, 82.0, 假, 0, 0, 0);
    setMatrix(cinestill, 1.02, 0.0, 0.02, 0.0, 1.0, 0.04, 0.02, 0.0, 1.08); // 冷蓝
    setTints(cinestill, -0.012, 0.0, 0.030, 0.030, 0.010, -0.010); // 蓝青
    list.push_back(cinestill); // 加入
    // 柯达 Tri-X 400：经典黑白
    胶片资料 trix = makeFilm(QStringLiteral("kodak_trix_400"), QStringLiteral("柯达 Tri-X 400"),
                         QStringLiteral("Kodak Tri-X 400"), QStringLiteral("bw"),
                         0.68, 0.0, 0.0, 0.020, 0.35, 0.40, 38.0, 0.0, 真, 0, 0, 0);
    list.push_back(trix); // 加入
    // 伊尔福 HP5 Plus 400：粗颗粒黑白
    胶片资料 hp5 = makeFilm(QStringLiteral("ilford_hp5_400"), QStringLiteral("伊尔福 HP5 Plus 400"),
                        QStringLiteral("Ilford HP5 Plus 400"), QStringLiteral("bw"),
                        0.60, 0.0, 0.0, 0.030, 0.42, 0.34, 44.0, 0.0, 真, 0, 0, 0);
    list.push_back(hp5); // 加入
    // 富士 Acros 100：细腻黑白
    胶片资料 acros = makeFilm(QStringLiteral("fujifilm_acros_100"), QStringLiteral("富士 Acros 100 II"),
                          QStringLiteral("Fujifilm Acros 100 II"), QStringLiteral("bw"),
                          0.55, 0.0, 0.0, 0.010, 0.30, 0.36, 12.0, 0.0, 真, 0, 0, 0);
    list.push_back(acros); // 加入
    // 柯达 Kodachrome 64：复古暖调、红黄突出
    胶片资料 kchrome = makeFilm(QStringLiteral("kodak_kodachrome_64"), QStringLiteral("柯达 Kodachrome 64"),
                            QStringLiteral("Kodak Kodachrome 64"), QStringLiteral("positive"),
                            0.66, 1.14, 0.12, 0.008, 0.30, 0.38, 14.0, 14.0, 假, 0, 0, 0);
    setTints(kchrome, 0.010, 0.0, -0.008, 0.020, 0.012, -0.014); // 暖红
    list.push_back(kchrome); // 加入
    // 爱克发 Vista 200：欧洲暖调
    胶片资料 vista = makeFilm(QStringLiteral("agfa_vista_200"), QStringLiteral("爱克发 Vista 200"),
                          QStringLiteral("Agfa Vista 200"), QStringLiteral("negative"),
                          0.52, 1.10, 0.16, 0.024, 0.40, 0.28, 30.0, 24.0, 假, 0, 0, 0);
    setTints(vista, 0.016, 0.004, -0.004, 0.024, 0.010, -0.012); // 暖
    list.push_back(vista); // 加入
    // 乐魔 Color 800：夸张色偏
    胶片资料 lomo = makeFilm(QStringLiteral("lomography_color_800"), QStringLiteral("乐魔 Color 800"),
                         QStringLiteral("Lomography Color 800"), QStringLiteral("negative"),
                         0.58, 1.22, 0.10, 0.040, 0.48, 0.30, 40.0, 30.0, 假, 0, 0, 0);
    setMatrix(lomo, 1.10, 0.0, -0.02, 0.0, 1.06, -0.04, -0.02, 0.0, 1.12); // 夸张
    setTints(lomo, 0.020, -0.004, 0.018, 0.020, 0.016, -0.006); // 洋红
    list.push_back(lomo); // 加入
    返回 list; // 返回列表
}

// 全部相纸资料
常量 std::vector<相纸资料>& 相纸资料列表() // 相纸列表
{
    静态 std::vector<相纸资料> list; // 静态列表
    如果(!list.empty()) // 已初始化
    返回 list; // 返回
    自动 makePrint = [](常量 QString& id, 常量 QString& zh, 常量 QString& en, 常量 QString& group,
                      双精度 对比度, 双精度 white, 双精度 black, 双精度 warmth,
                      双精度 饱和度, 双精度 伽马, 布尔 mono)
    {
        // 构造相纸
        相纸资料 p; // 结果
        p.id = id;
        p.nameZh = zh;
        p.nameEn = en;
        p.group = group; // 基础字段
        p.对比度 = 对比度;
        p.paperWhite = white;
        p.blackDensity = black; // 影调
        p.warmth = warmth;
        p.饱和度 = 饱和度;
        p.伽马 = 伽马; // 色彩
        p.monochrome = mono; // 黑白
        返回 p; // 返回
    };
    list.push_back(makePrint(QStringLiteral("none"), QStringLiteral("无（直接扫描）"),
                             QStringLiteral("None (Direct Scan)"), QStringLiteral("none"),
                             0.40, 1.0, 0.0, 0.0, 1.0, 1.0, 假)); // 无相纸
    list.push_back(makePrint(QStringLiteral("kodak_portra_endura"), QStringLiteral("柯达 Portra Endura"),
                             QStringLiteral("Kodak Portra Endura"), QStringLiteral("still"),
                             0.45, 0.975, 0.035, 0.10, 1.02, 1.0, 假)); // 人像相纸
    list.push_back(makePrint(QStringLiteral("kodak_supra_endura"), QStringLiteral("柯达 Supra Endura"),
                             QStringLiteral("Kodak Supra Endura"), QStringLiteral("still"),
                             0.50, 0.965, 0.045, 0.04, 1.06, 1.02, 假)); // 高饱和相纸
    list.push_back(makePrint(QStringLiteral("fujifilm_crystal_archive"), QStringLiteral("富士 Crystal Archive"),
                             QStringLiteral("Fujifilm Crystal Archive"), QStringLiteral("still"),
                             0.48, 0.985, 0.030, -0.06, 1.04, 1.0, 假)); // 富士相纸
    list.push_back(makePrint(QStringLiteral("kodak_ektacolor_edge"), QStringLiteral("柯达 Ektacolor Edge"),
                             QStringLiteral("Kodak Ektacolor Edge"), QStringLiteral("cine"),
                             0.55, 0.955, 0.055, 0.02, 1.08, 1.05, 假)); // 电影相纸
    list.push_back(makePrint(QStringLiteral("cinestill_c41"), QStringLiteral("Cinestill C-41"),
                             QStringLiteral("Cinestill C-41"), QStringLiteral("cine"),
                             0.52, 0.950, 0.060, -0.02, 1.05, 1.03, 假)); // C41
    list.push_back(makePrint(QStringLiteral("ilford_multigrade_rc"), QStringLiteral("伊尔福 Multigrade RC"),
                             QStringLiteral("Ilford Multigrade RC"), QStringLiteral("bw"),
                             0.62, 0.970, 0.040, 0.0, 0.0, 1.0, 真)); // 黑白相纸
    list.push_back(makePrint(QStringLiteral("kodak_polycontrast"), QStringLiteral("柯达 Polycontrast"),
                             QStringLiteral("Kodak Polycontrast"), QStringLiteral("bw"),
                             0.58, 0.965, 0.045, 0.0, 0.0, 1.0, 真)); // 黑白相纸
    返回 list; // 返回
}

// 查找胶片
常量 胶片资料* 查找胶片(常量 QString& id) // 查找
{
    常量 std::vector<胶片资料>& list = 胶片资料列表(); // 列表
    对于(常量 胶片资料 & p: list) // 遍历
    {
        如果(p.id == id) // 匹配
        返回& p; // 返回指针
    }
    返回 空; // 未找到
}

// 查找相纸
常量 相纸资料* 查找相纸(常量 QString& id) // 查找
{
    常量 std::vector<相纸资料>& list = 相纸资料列表(); // 列表
    对于(常量 相纸资料 & p: list) // 遍历
    {
        如果(p.id == id) // 匹配
        返回& p; // 返回
    }
    返回 空; // 未找到
}

// 自动测光
双精度 胶片自动测光(常量 QImage& 源图, 常量 胶片资料* 胶片) // 自动测光
{
    常量 双精度 ev = XuImageOps::estimateAutoExposureEv(源图); // 数字测光
    如果(!胶片) // 没有胶片
    返回 ev *


    
    0.8; // 轻微调整
    // 反转片宽容度低，自动曝光更保守；负片宽容度高，允许更大调整
    如果(胶片->group == QStringLiteral("positive")) // 反转片
    返回 ev *


    
    0.7; // 保守
    如果(胶片->group == QStringLiteral("bw")) // 黑白
    返回 ev *


    
    0.9; // 适中
    返回 ev *


    
    1.0; // 负片正常
}

// 胶片外观渲染
QImage 应用胶片(常量 QImage& 源图, 常量 参数集合& params) // 渲染
{
    QImage image = 转ARGB32(源图); // 统一格式
    如果(image.isNull()) // 空图
    返回 image; // 返回
    常量 胶片资料* 胶片 = 查找胶片(params.胶片型号); // 胶片
    常量 相纸资料* 相纸 = 查找相纸(params.相纸型号); // 相纸
    如果((!胶片 && !相纸) || params.胶片强度 <= 0.0) // 没有任何胶片
    返回 image; // 返回原图
    如果(胶片 && 胶片->id == QStringLiteral("none") && 相纸 && 相纸->id == QStringLiteral("none")
        && std::fabs(params.胶片曝光) < 1e-6 && std::fabs(params.放大曝光) < 1e-6) // 全部中性
    返回 image; // 直接返回
    双精度 autoEv = 0.0; // 自动曝光
    如果(params.自动测光) // 需要自动测光
    autoEv = 胶片自动测光(image, 胶片); // 计算
    常量 双精度 exposureGain = std::pow(2.0, params.胶片曝光 + params.放大曝光 + autoEv); // 总曝光
    常量 双精度 strength = 钳制(params.胶片强度, 0.0, 1.0); // 混合强度
    常量 双精度 preflashLift = 钳制(params.预闪 / 100.0, 0.0, 1.0) * 0.10; // 预闪：线性底灰抬升
    // 放大机黄/洋红滤镜：黄滤镜压蓝、洋红滤镜压绿，负值反向
    常量 双精度 yShift = 钳制(params.黄滤镜 / 100.0, -1.0, 1.0); // 黄滤镜
    常量 双精度 mShift = 钳制(params.洋红滤镜 / 100.0, -1.0, 1.0); // 洋红滤镜
    常量 双精度 filterGainB = 钳制(1.0 - yShift * 0.18, 0.45, 1.8); // 蓝通道增益
    常量 双精度 filterGainG = 钳制(1.0 - mShift * 0.18, 0.45, 1.8); // 绿通道增益
    常量 布尔 edr = params.动态范围扩展; // 扩展动态范围
    // 预计算 sRGB→线性 查找表
    双精度 decode[256]; // 解码表
    对于(整数 i = 0;
    i < 256;
    ++i
    ) // 构建
    decode[i] = sRGB转线性(i / 255.0); // sRGB 解码
    // 组合“胶片特性曲线 + 相纸映射”为一张 1025 项查找表
    常量 整数 LUT_N = 1024; // 表长
    std::vector<双精度> toneLut(LUT_N + 1); // 表
    常量 双精度 对比度 = 胶片 ? 胶片->对比度 : 0.4; // 对比
    常量 双精度 toe = 胶片 ? 胶片->toe : 0.15; // 趾部
    常量 双精度 shoulder = 胶片 ? 胶片->shoulder : 0.3; // 肩部
    常量 双精度 lift = 胶片 ? 胶片->lift : 0.0; // 抬升
    常量 双精度 paperContrast = 相纸 ? 相纸->对比度 : 0.4; // 相纸对比
    常量 双精度 paperWhite = 相纸 ? 相纸->paperWhite : 1.0; // 纸白
    常量 双精度 blackDensity = 相纸 ? 相纸->blackDensity : 0.0; // 黑密度
    常量 双精度 paperGamma = 相纸 ? 相纸->伽马 : 1.0; // 相纸伽马
    对于(整数 i = 0;
    i <= LUT_N;
    ++i
    ) // 构建查找表
    {
        双精度 x = 双精度(i) / LUT_N; // 输入
        // 胶片肩部/趾部：用两个 smoothstep 塑造 S 形
        双精度 s = 平滑阶梯(0.0, 1.0, x); // 基础 S 曲线
        双精度 y = 线性插值(x, s, 对比度 * 0.75); // 按对比混合
        y = y * (1.0 - toe * 0.25 * (1.0 - y) * (1.0 - y)); // 压暗深阴影
        y = 1.0 - (1.0 - y) * (1.0 - shoulder * 0.25 * y * y); // 压缩高光
        y = y * (1.0 - lift) + lift * (1.0 - std::exp(-x * 6.0)); // 抬升暗部
        // 相纸映射：黑密度到纸白，再套相纸对比与伽马
        双精度 printV = blackDensity + y * (paperWhite - blackDensity); // 映射
        printV = 钳制(printV, 0.0, 1.0); // 钳制
        printV = std::pow(printV, 1.0 / std::max(0.2, paperGamma)); // 相纸伽马
        printV = 线性插值(printV, 平滑阶梯(0.0, 1.0, printV), paperContrast * 0.5); // 相纸对比
        toneLut[i] = 钳制(printV, 0.0, 1.0); // 写入表
    }
    // 预计算线性→sRGB 编码表（4097 项，足够精度）
    常量 整数 ENC_N = 4096; // 编码表长
    std::vector<整数> encode(ENC_N + 1); // 表
    对于(整数 i = 0;
    i <= ENC_N;
    ++i
    ) // 构建
    encode[i] = 单位转字节(线性转sRGB(双精度(i) / ENC_N)); // 编码
    // 胶片色彩矩阵
    双精度 m[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; // 默认单位矩阵
    如果(胶片) // 有胶片
    {
        对于(整数 i = 0;
        i < 9;
        ++i
        ) // 复制矩阵
        m[i] = 胶片->matrix[i]; // 逐项
    }
    常量 双精度 饱和度 = 胶片 ? 胶片->饱和度 : 1.0; // 饱和
    常量 双精度 warmth = (胶片 ? 胶片->warmth : 0.0) + (相纸 ? 相纸->warmth : 0.0); // 暖调
    常量 双精度 paperSat = 相纸 ? 相纸->饱和度 : 1.0; // 相纸饱和
    常量 双精度 totalSat = 饱和度 * paperSat; // 总饱和
    常量 布尔 mono = (胶片 && 胶片->monochrome) || (相纸 && 相纸->monochrome); // 黑白
    常量 整数 w = image.width(); // 宽
    常量 整数 h = image.height(); // 高
    并行按行(h, [&](整数 y0, 整数 y1)
    {
        // 并行
        对于(整数 y = y0;
        y < y1;
        ++y
        ) // 每行
        {
            QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行指针
            对于(整数 x = 0;
            x < w;
            ++x
            ) // 每像素
            {
                常量 QRgb p = line[x]; // 原像素
                常量 双精度 origR = qRed(p) / 255.0; // 原始红
                常量 双精度 origG = qGreen(p) / 255.0; // 原始绿
                常量 双精度 origB = qBlue(p) / 255.0; // 原始蓝
                双精度 r = decode[qRed(p)] * exposureGain + preflashLift; // 线性红 + 曝光 + 预闪
                双精度 g = decode[qGreen(p)] * exposureGain + preflashLift; // 线性绿
                双精度 b = decode[qBlue(p)] * exposureGain + preflashLift; // 线性蓝
                b *= filterGainB; // 黄滤镜影响蓝
                g *= filterGainG; // 洋红滤镜影响绿
                // 色彩矩阵
                常量 双精度 mr = m[0] * r + m[1] * g + m[2] * b; // 新红
                常量 双精度 mg = m[3] * r + m[4] * g + m[5] * b; // 新绿
                常量 双精度 mb = m[6] * r + m[7] * g + m[8] * b; // 新蓝
                r = mr;
                g = mg;
                b = mb; // 写回
                // 逐通道套用特性曲线
                自动 applyTone = [&](双精度 v)
                {
                    // 局部函数
                    常量 双精度 idx = 钳制(v, 0.0, 1.0) * LUT_N; // 表下标
                    常量 整数 i0 = 整数(idx); // 下界
                    常量 整数 i1 = std::min(LUT_N, i0 + 1); // 上界
                    常量 双精度 frac = idx - i0; // 小数部分
                    返回 线性插值(toneLut[i0], toneLut[i1], frac); // 线性插值
                };
                r = applyTone(r); // 红
                g = applyTone(g); // 绿
                b = applyTone(b); // 蓝
                如果(mono) // 黑白胶片
                {
                    常量 双精度 luma = 0.28 * r + 0.62 * g + 0.10 * b; // 黑白权重
                    r = g = b = luma; // 三通道相同
                }
                否则 // 彩色
                {
                    常量 双精度 luma = xuLuma709f(r, g, b);                    // 亮度
                    r = 线性插值(luma, r, totalSat);                              // 饱和度
                    g = 线性插值(luma, g, totalSat);                              // 饱和度
                    b = 线性插值(luma, b, totalSat);                              // 饱和度


                
                }
                // 暖调与染色：暗部/高光分别加色
                常量 双精度 luma2 = xuLuma709f(r, g, b); // 当前亮度
                常量 双精度 shadowWeight = (1.0 - luma2) * (1.0 - luma2); // 暗部权重
                常量 双精度 highWeight = luma2 * luma2; // 高光权重
                双精度 tintR = 0.0, tintG = 0.0, tintB = 0.0; // 染色累加
                如果(胶片) // 有胶片染色
                {
                    tintR += 胶片->shadowTint[0] * shadowWeight + 胶片->highlightTint[0] * highWeight;
                    tintG += 胶片->shadowTint[1] * shadowWeight + 胶片->highlightTint[1] * highWeight;
                    tintB += 胶片->shadowTint[2] * shadowWeight + 胶片->highlightTint[2] * highWeight;
                }
                tintR += warmth * 0.02 * (0.4 + highWeight); // 暖调红
                tintB -= warmth * 0.02 * (0.4 + highWeight); // 暖调蓝
                r = 钳制(r + tintR, 0.0, 1.0); // 红染色
                g = 钳制(g + tintG, 0.0, 1.0); // 绿染色
                b = 钳制(b + tintB, 0.0, 1.0); // 蓝染色
                如果(edr) // 扩展动态范围：软压缩高光、抬升暗部
                {
                    自动 edrCurve = [](双精度 v)
                    {
                        // 小型 Reinhard 曲线
                        常量 双精度 k = 0.12; // 强度
                        返回(v * (1.0 + k)) / (1.0 + k * v); // 保端点、压高光
                    };
                    r = edrCurve(r); // 红
                    g = edrCurve(g); // 绿
                    b = edrCurve(b); // 蓝
                }
                // 编码回 sRGB
                常量 整数 er = encode[钳制整数(整数(r * ENC_N + 0.5), 0, ENC_N)]; // 红编码
                常量 整数 eg = encode[钳制整数(整数(g * ENC_N + 0.5), 0, ENC_N)]; // 绿编码
                常量 整数 eb = encode[钳制整数(整数(b * ENC_N + 0.5), 0, ENC_N)]; // 蓝编码
                // 按强度与原图混合
                常量 整数 fr = 整数(origR * 255 * (1 - strength) + er * strength + 0.5); // 最终红
                常量 整数 fg = 整数(origG * 255 * (1 - strength) + eg * strength + 0.5); // 最终绿
                常量 整数 fb = 整数(origB * 255 * (1 - strength) + eb * strength + 0.5); // 最终蓝
                line[x] = qRgba(钳制整数(fr, 0, 255), 钳制整数(fg, 0, 255), 钳制整数(fb, 0, 255), qAlpha(p)); // 写入
            }
        }
    });
    返回 image; // 返回
}