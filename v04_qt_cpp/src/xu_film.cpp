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
static XuFilmProfile makeFilm(const QString& id, const QString& zh, const QString& en, const QString& group,
                              double contrast, double saturation, double warmth, double lift,
                              double shoulder, double toe, double grain, double halation,
                              bool mono, double rBias, double gBias, double bBias) // 构造胶片
{
    XuFilmProfile p; // 结果
    p.id = id; // id
    p.nameZh = zh; // 中文名
    p.nameEn = en; // 英文名
    p.group = group; // 分组
    p.contrast = contrast; // 对比
    p.saturation = saturation; // 饱和
    p.warmth = warmth; // 暖调
    p.lift = lift; // 暗部抬升
    p.shoulder = shoulder; // 肩部
    p.toe = toe; // 趾部
    p.grainHint = grain; // 颗粒
    p.halationHint = halation; // 光晕
    p.monochrome = mono; // 黑白
    p.redBias = rBias; // 红偏置
    p.greenBias = gBias; // 绿偏置
    p.blueBias = bBias; // 蓝偏置
    return p; // 返回
}

// 内部工具：设置色彩矩阵（单位矩阵 + 交叉项）
static void setMatrix(XuFilmProfile& p, double rr, double rg, double rb,
                      double gr, double gg, double gb, double br, double bg, double bb) // 设置矩阵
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
static void setTints(XuFilmProfile& p, double sr, double sg, double sb,
                     double hr, double hg, double hb) // 设置染色
{
    p.shadowTint[0] = sr;
    p.shadowTint[1] = sg;
    p.shadowTint[2] = sb; // 暗部
    p.highlightTint[0] = hr;
    p.highlightTint[1] = hg;
    p.highlightTint[2] = hb; // 高光
}

// 全部胶片资料：延迟初始化，只创建一次
const std::vector<XuFilmProfile>& xuFilmProfiles() // 胶片列表
{
    static std::vector<XuFilmProfile> list; // 静态列表
    if (!list.empty()) // 已初始化
        return list; // 直接返回
    // 中性（关闭胶片模拟）
    XuFilmProfile none = makeFilm(QStringLiteral("none"), QStringLiteral("无（数字直出）"),
                                  QStringLiteral("None (Digital)"), QStringLiteral("none"),
                                  0.35, 1.0, 0.0, 0.0, 0.1, 0.0, 0.0, 0.0, false, 0, 0, 0);
    list.push_back(none); // 加入
    // 柯达 Portra 400：肤色柔和、暖调、宽容度高
    XuFilmProfile portra = makeFilm(QStringLiteral("kodak_portra_400"), QStringLiteral("柯达 Portra 400"),
                                    QStringLiteral("Kodak Portra 400"), QStringLiteral("negative"),
                                    0.42, 0.98, 0.22, 0.020, 0.45, 0.18, 18.0, 28.0, false, 0.0, 0.0, 0.0);
    setMatrix(portra, 1.04, 0.02, -0.01, -0.01, 1.01, 0.02, 0.0, 0.01, 0.97); // 轻微暖矩阵
    setTints(portra, 0.012, 0.006, 0.020, 0.020, 0.014, -0.004); // 青暗部/暖高光
    list.push_back(portra); // 加入
    // 柯达 Ektar 100：高饱和、细颗粒、冷艳
    XuFilmProfile ektar = makeFilm(QStringLiteral("kodak_ektar_100"), QStringLiteral("柯达 Ektar 100"),
                                   QStringLiteral("Kodak Ektar 100"), QStringLiteral("negative"),
                                   0.58, 1.16, -0.04, 0.004, 0.30, 0.30, 10.0, 16.0, false, 0, 0, 0);
    setMatrix(ektar, 1.08, -0.02, 0.0, -0.02, 1.04, 0.0, 0.0, -0.02, 1.05); // 高饱和矩阵
    setTints(ektar, -0.004, 0.0, 0.010, 0.006, 0.010, -0.004); // 冷暗部
    list.push_back(ektar); // 加入
    // 柯达 Gold 200：金色暖调、颗粒明显
    XuFilmProfile gold = makeFilm(QStringLiteral("kodak_gold_200"), QStringLiteral("柯达 Gold 200"),
                                  QStringLiteral("Kodak Gold 200"), QStringLiteral("negative"),
                                  0.50, 1.06, 0.30, 0.026, 0.42, 0.22, 26.0, 22.0, false, 0, 0, 0);
    setTints(gold, 0.018, 0.010, -0.006, 0.030, 0.018, -0.012); // 金暖
    list.push_back(gold); // 加入
    // 柯达 UltraMax 400：日用万能卷
    XuFilmProfile ultra = makeFilm(QStringLiteral("kodak_ultramax_400"), QStringLiteral("柯达 UltraMax 400"),
                                   QStringLiteral("Kodak UltraMax 400"), QStringLiteral("negative"),
                                   0.47, 1.04, 0.18, 0.030, 0.40, 0.24, 30.0, 26.0, false, 0, 0, 0);
    setTints(ultra, 0.012, 0.008, 0.0, 0.022, 0.014, -0.008); // 暖调
    list.push_back(ultra); // 加入
    // 富士 Superia 400：绿调、冷色阴影
    XuFilmProfile superia = makeFilm(QStringLiteral("fujifilm_superia_400"), QStringLiteral("富士 Superia 400"),
                                     QStringLiteral("Fujifilm Superia 400"), QStringLiteral("negative"),
                                     0.50, 1.08, -0.10, 0.018, 0.38, 0.26, 28.0, 20.0, false, 0, 0, 0);
    setMatrix(superia, 0.99, 0.0, 0.0, 0.015, 1.03, -0.01, 0.0, 0.02, 1.0); // 绿调矩阵
    setTints(superia, -0.010, 0.012, 0.016, 0.004, 0.010, -0.010); // 青绿
    list.push_back(superia); // 加入
    // 富士 Velvia 50：风光反转片，极高饱和
    XuFilmProfile velvia = makeFilm(QStringLiteral("fujifilm_velvia_50"), QStringLiteral("富士 Velvia 50"),
                                    QStringLiteral("Fujifilm Velvia 50"), QStringLiteral("positive"),
                                    0.72, 1.30, -0.06, 0.0, 0.22, 0.42, 8.0, 10.0, false, 0, 0, 0);
    setMatrix(velvia, 1.10, -0.03, 0.0, -0.02, 1.10, -0.02, -0.02, -0.03, 1.10); // 强饱和矩阵
    setTints(velvia, -0.006, 0.0, 0.012, 0.010, 0.006, -0.006); // 冷暗部
    list.push_back(velvia); // 加入
    // 富士 Provia 100F：中性反转片
    XuFilmProfile provia = makeFilm(QStringLiteral("fujifilm_provia_100f"), QStringLiteral("富士 Provia 100F"),
                                    QStringLiteral("Fujifilm Provia 100F"), QStringLiteral("positive"),
                                    0.56, 1.10, -0.02, 0.006, 0.32, 0.28, 12.0, 12.0, false, 0, 0, 0);
    list.push_back(provia); // 加入
    // 柯达 Portra 800：高感、暖、宽容度极大
    XuFilmProfile portra800 = makeFilm(QStringLiteral("kodak_portra_800"), QStringLiteral("柯达 Portra 800"),
                                       QStringLiteral("Kodak Portra 800"), QStringLiteral("negative"),
                                       0.44, 0.98, 0.26, 0.035, 0.52, 0.18, 34.0, 34.0, false, 0, 0, 0);
    setTints(portra800, 0.014, 0.008, 0.020, 0.024, 0.016, -0.008); // 暖
    list.push_back(portra800); // 加入
    // Cinestill 800T：钨丝灯平衡、强烈红色光晕
    XuFilmProfile cinestill = makeFilm(QStringLiteral("cinestill_800t"), QStringLiteral("Cinestill 800T"),
                                       QStringLiteral("Cinestill 800T"), QStringLiteral("negative"),
                                       0.48, 1.02, -0.24, 0.030, 0.46, 0.20, 32.0, 82.0, false, 0, 0, 0);
    setMatrix(cinestill, 1.02, 0.0, 0.02, 0.0, 1.0, 0.04, 0.02, 0.0, 1.08); // 冷蓝
    setTints(cinestill, -0.012, 0.0, 0.030, 0.030, 0.010, -0.010); // 蓝青
    list.push_back(cinestill); // 加入
    // 柯达 Tri-X 400：经典黑白
    XuFilmProfile trix = makeFilm(QStringLiteral("kodak_trix_400"), QStringLiteral("柯达 Tri-X 400"),
                                  QStringLiteral("Kodak Tri-X 400"), QStringLiteral("bw"),
                                  0.68, 0.0, 0.0, 0.020, 0.35, 0.40, 38.0, 0.0, true, 0, 0, 0);
    list.push_back(trix); // 加入
    // 伊尔福 HP5 Plus 400：粗颗粒黑白
    XuFilmProfile hp5 = makeFilm(QStringLiteral("ilford_hp5_400"), QStringLiteral("伊尔福 HP5 Plus 400"),
                                 QStringLiteral("Ilford HP5 Plus 400"), QStringLiteral("bw"),
                                 0.60, 0.0, 0.0, 0.030, 0.42, 0.34, 44.0, 0.0, true, 0, 0, 0);
    list.push_back(hp5); // 加入
    // 富士 Acros 100：细腻黑白
    XuFilmProfile acros = makeFilm(QStringLiteral("fujifilm_acros_100"), QStringLiteral("富士 Acros 100 II"),
                                   QStringLiteral("Fujifilm Acros 100 II"), QStringLiteral("bw"),
                                   0.55, 0.0, 0.0, 0.010, 0.30, 0.36, 12.0, 0.0, true, 0, 0, 0);
    list.push_back(acros); // 加入
    // 柯达 Kodachrome 64：复古暖调、红黄突出
    XuFilmProfile kchrome = makeFilm(QStringLiteral("kodak_kodachrome_64"), QStringLiteral("柯达 Kodachrome 64"),
                                     QStringLiteral("Kodak Kodachrome 64"), QStringLiteral("positive"),
                                     0.66, 1.14, 0.12, 0.008, 0.30, 0.38, 14.0, 14.0, false, 0, 0, 0);
    setTints(kchrome, 0.010, 0.0, -0.008, 0.020, 0.012, -0.014); // 暖红
    list.push_back(kchrome); // 加入
    // 爱克发 Vista 200：欧洲暖调
    XuFilmProfile vista = makeFilm(QStringLiteral("agfa_vista_200"), QStringLiteral("爱克发 Vista 200"),
                                   QStringLiteral("Agfa Vista 200"), QStringLiteral("negative"),
                                   0.52, 1.10, 0.16, 0.024, 0.40, 0.28, 30.0, 24.0, false, 0, 0, 0);
    setTints(vista, 0.016, 0.004, -0.004, 0.024, 0.010, -0.012); // 暖
    list.push_back(vista); // 加入
    // 乐魔 Color 800：夸张色偏
    XuFilmProfile lomo = makeFilm(QStringLiteral("lomography_color_800"), QStringLiteral("乐魔 Color 800"),
                                  QStringLiteral("Lomography Color 800"), QStringLiteral("negative"),
                                  0.58, 1.22, 0.10, 0.040, 0.48, 0.30, 40.0, 30.0, false, 0, 0, 0);
    setMatrix(lomo, 1.10, 0.0, -0.02, 0.0, 1.06, -0.04, -0.02, 0.0, 1.12); // 夸张
    setTints(lomo, 0.020, -0.004, 0.018, 0.020, 0.016, -0.006); // 洋红
    list.push_back(lomo); // 加入
    return list; // 返回列表
}

// 全部相纸资料
const std::vector<XuPrintProfile>& xuPrintProfiles() // 相纸列表
{
    static std::vector<XuPrintProfile> list; // 静态列表
    if (!list.empty()) // 已初始化
        return list; // 返回
    auto makePrint = [](const QString& id, const QString& zh, const QString& en, const QString& group,
                        double contrast, double white, double black, double warmth,
                        double saturation, double gamma, bool mono)
    {
        // 构造相纸
        XuPrintProfile p; // 结果
        p.id = id;
        p.nameZh = zh;
        p.nameEn = en;
        p.group = group; // 基础字段
        p.contrast = contrast;
        p.paperWhite = white;
        p.blackDensity = black; // 影调
        p.warmth = warmth;
        p.saturation = saturation;
        p.gamma = gamma; // 色彩
        p.monochrome = mono; // 黑白
        return p; // 返回
    };
    list.push_back(makePrint(QStringLiteral("none"), QStringLiteral("无（直接扫描）"),
                             QStringLiteral("None (Direct Scan)"), QStringLiteral("none"),
                             0.40, 1.0, 0.0, 0.0, 1.0, 1.0, false)); // 无相纸
    list.push_back(makePrint(QStringLiteral("kodak_portra_endura"), QStringLiteral("柯达 Portra Endura"),
                             QStringLiteral("Kodak Portra Endura"), QStringLiteral("still"),
                             0.45, 0.975, 0.035, 0.10, 1.02, 1.0, false)); // 人像相纸
    list.push_back(makePrint(QStringLiteral("kodak_supra_endura"), QStringLiteral("柯达 Supra Endura"),
                             QStringLiteral("Kodak Supra Endura"), QStringLiteral("still"),
                             0.50, 0.965, 0.045, 0.04, 1.06, 1.02, false)); // 高饱和相纸
    list.push_back(makePrint(QStringLiteral("fujifilm_crystal_archive"), QStringLiteral("富士 Crystal Archive"),
                             QStringLiteral("Fujifilm Crystal Archive"), QStringLiteral("still"),
                             0.48, 0.985, 0.030, -0.06, 1.04, 1.0, false)); // 富士相纸
    list.push_back(makePrint(QStringLiteral("kodak_ektacolor_edge"), QStringLiteral("柯达 Ektacolor Edge"),
                             QStringLiteral("Kodak Ektacolor Edge"), QStringLiteral("cine"),
                             0.55, 0.955, 0.055, 0.02, 1.08, 1.05, false)); // 电影相纸
    list.push_back(makePrint(QStringLiteral("cinestill_c41"), QStringLiteral("Cinestill C-41"),
                             QStringLiteral("Cinestill C-41"), QStringLiteral("cine"),
                             0.52, 0.950, 0.060, -0.02, 1.05, 1.03, false)); // C41
    list.push_back(makePrint(QStringLiteral("ilford_multigrade_rc"), QStringLiteral("伊尔福 Multigrade RC"),
                             QStringLiteral("Ilford Multigrade RC"), QStringLiteral("bw"),
                             0.62, 0.970, 0.040, 0.0, 0.0, 1.0, true)); // 黑白相纸
    list.push_back(makePrint(QStringLiteral("kodak_polycontrast"), QStringLiteral("柯达 Polycontrast"),
                             QStringLiteral("Kodak Polycontrast"), QStringLiteral("bw"),
                             0.58, 0.965, 0.045, 0.0, 0.0, 1.0, true)); // 黑白相纸
    return list; // 返回
}

// 查找胶片
const XuFilmProfile* xuFindFilm(const QString& id) // 查找
{
    const std::vector<XuFilmProfile>& list = xuFilmProfiles(); // 列表
    for (const XuFilmProfile& p : list) // 遍历
    {
        if (p.id == id) // 匹配
            return &p; // 返回指针
    }
    return nullptr; // 未找到
}

// 查找相纸
const XuPrintProfile* xuFindPrint(const QString& id) // 查找
{
    const std::vector<XuPrintProfile>& list = xuPrintProfiles(); // 列表
    for (const XuPrintProfile& p : list) // 遍历
    {
        if (p.id == id) // 匹配
            return &p; // 返回
    }
    return nullptr; // 未找到
}

// 自动测光
double xuFilmAutoExposureEv(const QImage& source, const XuFilmProfile* film) // 自动测光
{
    const double ev = XuImageOps::estimateAutoExposureEv(source); // 数字测光
    if (!film) // 没有胶片
        return ev * 0.8; // 轻微调整
    // 反转片宽容度低，自动曝光更保守；负片宽容度高，允许更大调整
    if (film->group == QStringLiteral("positive")) // 反转片
        return ev * 0.7; // 保守
    if (film->group == QStringLiteral("bw")) // 黑白
        return ev * 0.9; // 适中
    return ev * 1.0; // 负片正常
}

// 胶片外观渲染
QImage xuApplyFilm(const QImage& source, const XuParams& params) // 渲染
{
    QImage image = xuToArgb32(source); // 统一格式
    if (image.isNull()) // 空图
        return image; // 返回
    const XuFilmProfile* film = xuFindFilm(params.filmStock); // 胶片
    const XuPrintProfile* paper = xuFindPrint(params.printStock); // 相纸
    if ((!film && !paper) || params.filmStrength <= 0.0) // 没有任何胶片
        return image; // 返回原图
    if (film && film->id == QStringLiteral("none") && paper && paper->id == QStringLiteral("none")
        && std::fabs(params.filmExposure) < 1e-6 && std::fabs(params.printExposure) < 1e-6) // 全部中性
        return image; // 直接返回
    double autoEv = 0.0; // 自动曝光
    if (params.autoExposure) // 需要自动测光
        autoEv = xuFilmAutoExposureEv(image, film); // 计算
    const double exposureGain = std::pow(2.0, params.filmExposure + params.printExposure + autoEv); // 总曝光
    const double strength = xuClamp(params.filmStrength, 0.0, 1.0); // 混合强度
    const double preflashLift = xuClamp(params.preflash / 100.0, 0.0, 1.0) * 0.10; // 预闪：线性底灰抬升
    // 放大机黄/洋红滤镜：黄滤镜压蓝、洋红滤镜压绿，负值反向
    const double yShift = xuClamp(params.printY / 100.0, -1.0, 1.0); // 黄滤镜
    const double mShift = xuClamp(params.printM / 100.0, -1.0, 1.0); // 洋红滤镜
    const double filterGainB = xuClamp(1.0 - yShift * 0.18, 0.45, 1.8); // 蓝通道增益
    const double filterGainG = xuClamp(1.0 - mShift * 0.18, 0.45, 1.8); // 绿通道增益
    const bool edr = params.edrEnabled; // 扩展动态范围
    // 预计算 sRGB→线性 查找表
    double decode[256]; // 解码表
    for (int i = 0; i < 256; ++i) // 构建
        decode[i] = xuSrgbToLinear(i / 255.0); // sRGB 解码
    // 组合“胶片特性曲线 + 相纸映射”为一张 1025 项查找表
    const int LUT_N = 1024; // 表长
    std::vector<double> toneLut(LUT_N + 1); // 表
    const double contrast = film ? film->contrast : 0.4; // 对比
    const double toe = film ? film->toe : 0.15; // 趾部
    const double shoulder = film ? film->shoulder : 0.3; // 肩部
    const double lift = film ? film->lift : 0.0; // 抬升
    const double paperContrast = paper ? paper->contrast : 0.4; // 相纸对比
    const double paperWhite = paper ? paper->paperWhite : 1.0; // 纸白
    const double blackDensity = paper ? paper->blackDensity : 0.0; // 黑密度
    const double paperGamma = paper ? paper->gamma : 1.0; // 相纸伽马
    for (int i = 0; i <= LUT_N; ++i) // 构建查找表
    {
        double x = double(i) / LUT_N; // 输入
        // 胶片肩部/趾部：用两个 smoothstep 塑造 S 形
        double s = xuSmoothStep(0.0, 1.0, x); // 基础 S 曲线
        double y = xuLerp(x, s, contrast * 0.75); // 按对比混合
        y = y * (1.0 - toe * 0.25 * (1.0 - y) * (1.0 - y)); // 压暗深阴影
        y = 1.0 - (1.0 - y) * (1.0 - shoulder * 0.25 * y * y); // 压缩高光
        y = y * (1.0 - lift) + lift * (1.0 - std::exp(-x * 6.0)); // 抬升暗部
        // 相纸映射：黑密度到纸白，再套相纸对比与伽马
        double printV = blackDensity + y * (paperWhite - blackDensity); // 映射
        printV = xuClamp(printV, 0.0, 1.0); // 钳制
        printV = std::pow(printV, 1.0 / std::max(0.2, paperGamma)); // 相纸伽马
        printV = xuLerp(printV, xuSmoothStep(0.0, 1.0, printV), paperContrast * 0.5); // 相纸对比
        toneLut[i] = xuClamp(printV, 0.0, 1.0); // 写入表
    }
    // 预计算线性→sRGB 编码表（4097 项，足够精度）
    const int ENC_N = 4096; // 编码表长
    std::vector<int> encode(ENC_N + 1); // 表
    for (int i = 0; i <= ENC_N; ++i) // 构建
        encode[i] = xuUnitToByte(xuLinearToSrgb(double(i) / ENC_N)); // 编码
    // 胶片色彩矩阵
    double m[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; // 默认单位矩阵
    if (film) // 有胶片
    {
        for (int i = 0; i < 9; ++i) // 复制矩阵
            m[i] = film->matrix[i]; // 逐项
    }
    const double saturation = film ? film->saturation : 1.0; // 饱和
    const double warmth = (film ? film->warmth : 0.0) + (paper ? paper->warmth : 0.0); // 暖调
    const double paperSat = paper ? paper->saturation : 1.0; // 相纸饱和
    const double totalSat = saturation * paperSat; // 总饱和
    const bool mono = (film && film->monochrome) || (paper && paper->monochrome); // 黑白
    const int w = image.width(); // 宽
    const int h = image.height(); // 高
    xuParallelRows(h, [&](int y0, int y1)
    {
        // 并行
        for (int y = y0; y < y1; ++y) // 每行
        {
            QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y)); // 行指针
            for (int x = 0; x < w; ++x) // 每像素
            {
                const QRgb p = line[x]; // 原像素
                const double origR = qRed(p) / 255.0; // 原始红
                const double origG = qGreen(p) / 255.0; // 原始绿
                const double origB = qBlue(p) / 255.0; // 原始蓝
                double r = decode[qRed(p)] * exposureGain + preflashLift; // 线性红 + 曝光 + 预闪
                double g = decode[qGreen(p)] * exposureGain + preflashLift; // 线性绿
                double b = decode[qBlue(p)] * exposureGain + preflashLift; // 线性蓝
                b *= filterGainB; // 黄滤镜影响蓝
                g *= filterGainG; // 洋红滤镜影响绿
                // 色彩矩阵
                const double mr = m[0] * r + m[1] * g + m[2] * b; // 新红
                const double mg = m[3] * r + m[4] * g + m[5] * b; // 新绿
                const double mb = m[6] * r + m[7] * g + m[8] * b; // 新蓝
                r = mr;
                g = mg;
                b = mb; // 写回
                // 逐通道套用特性曲线
                auto applyTone = [&](double v)
                {
                    // 局部函数
                    const double idx = xuClamp(v, 0.0, 1.0) * LUT_N; // 表下标
                    const int i0 = int(idx); // 下界
                    const int i1 = std::min(LUT_N, i0 + 1); // 上界
                    const double frac = idx - i0; // 小数部分
                    return xuLerp(toneLut[i0], toneLut[i1], frac); // 线性插值
                };
                r = applyTone(r); // 红
                g = applyTone(g); // 绿
                b = applyTone(b); // 蓝
                if (mono) // 黑白胶片
                {
                    const double luma = 0.28 * r + 0.62 * g + 0.10 * b; // 黑白权重
                    r = g = b = luma; // 三通道相同
                }
                else // 彩色
                {
                    const double luma = xuLuma709f(r, g, b); // 亮度
                    r = xuLerp(luma, r, totalSat); // 饱和度
                    g = xuLerp(luma, g, totalSat); // 饱和度
                    b = xuLerp(luma, b, totalSat); // 饱和度
                }
                // 暖调与染色：暗部/高光分别加色
                const double luma2 = xuLuma709f(r, g, b); // 当前亮度
                const double shadowWeight = (1.0 - luma2) * (1.0 - luma2); // 暗部权重
                const double highWeight = luma2 * luma2; // 高光权重
                double tintR = 0.0, tintG = 0.0, tintB = 0.0; // 染色累加
                if (film) // 有胶片染色
                {
                    tintR += film->shadowTint[0] * shadowWeight + film->highlightTint[0] * highWeight;
                    tintG += film->shadowTint[1] * shadowWeight + film->highlightTint[1] * highWeight;
                    tintB += film->shadowTint[2] * shadowWeight + film->highlightTint[2] * highWeight;
                }
                tintR += warmth * 0.02 * (0.4 + highWeight); // 暖调红
                tintB -= warmth * 0.02 * (0.4 + highWeight); // 暖调蓝
                r = xuClamp(r + tintR, 0.0, 1.0); // 红染色
                g = xuClamp(g + tintG, 0.0, 1.0); // 绿染色
                b = xuClamp(b + tintB, 0.0, 1.0); // 蓝染色
                if (edr) // 扩展动态范围：软压缩高光、抬升暗部
                {
                    auto edrCurve = [](double v)
                    {
                        // 小型 Reinhard 曲线
                        const double k = 0.12; // 强度
                        return (v * (1.0 + k)) / (1.0 + k * v); // 保端点、压高光
                    };
                    r = edrCurve(r); // 红
                    g = edrCurve(g); // 绿
                    b = edrCurve(b); // 蓝
                }
                // 编码回 sRGB
                const int er = encode[xuClampInt(int(r * ENC_N + 0.5), 0, ENC_N)]; // 红编码
                const int eg = encode[xuClampInt(int(g * ENC_N + 0.5), 0, ENC_N)]; // 绿编码
                const int eb = encode[xuClampInt(int(b * ENC_N + 0.5), 0, ENC_N)]; // 蓝编码
                // 按强度与原图混合
                const int fr = int(origR * 255 * (1 - strength) + er * strength + 0.5); // 最终红
                const int fg = int(origG * 255 * (1 - strength) + eg * strength + 0.5); // 最终绿
                const int fb = int(origB * 255 * (1 - strength) + eb * strength + 0.5); // 最终蓝
                line[x] = qRgba(xuClampInt(fr, 0, 255), xuClampInt(fg, 0, 255), xuClampInt(fb, 0, 255),
                                qAlpha(p)); // 写入
            }
        }
    });
    return image; // 返回
}