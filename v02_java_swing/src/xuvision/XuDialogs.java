package xuvision; // 徐某把对话框收进同一个文件，像把暗房的几块门牌一次钉好

import java.awt.BorderLayout;    // 边界布局
import java.awt.Color;           // 颜色
import java.awt.Dialog;          // 对话框基类
import java.awt.Dimension;       // 尺寸
import java.awt.FlowLayout;      // 流式布局
import java.awt.GridLayout;      // 网格布局
import java.awt.Window;          // 窗口
import java.io.File;             // 文件
import java.nio.file.Files;      // 建目录
import java.util.List;           // 列表
import javax.swing.BorderFactory; // 边框
import javax.swing.JButton;       // 按钮
import javax.swing.JCheckBox;     // 复选框
import javax.swing.JComboBox;     // 下拉框
import javax.swing.JDialog;       // 对话框
import javax.swing.JFileChooser;  // 文件选择
import javax.swing.JLabel;        // 标签
import javax.swing.JList;         // 列表
import javax.swing.JOptionPane;   // 简单提示
import javax.swing.JPanel;        // 面板
import javax.swing.JProgressBar;  // 进度条
import javax.swing.JScrollPane;   // 滚动
import javax.swing.JSlider;       // 滑块
import javax.swing.JSpinner;      // 数字框
import javax.swing.JTextArea;     // 多行文本
import javax.swing.JTextField;    // 单行文本
import javax.swing.SpinnerNumberModel; // 数字模型
import javax.swing.SwingWorker;   // 后台任务
import javax.swing.DefaultListModel; // 列表模型

/**
 * XuDialogs —— 对话框与批处理（作者：徐某）。
 * 关于、首选项、导出、批量四扇门，都用手排布局钉在深色木板上；
 * 设置仍存 %APPDATA%\XuMou Studio\XuVisionStudio\settings.json，
 * 导出对话框承载格式/质量/尺寸/16 位/LUT，批量对话框逐张执行并报进度。
 */
public final class XuDialogs { // 纯静态工具，内部类才是窗口

    /**
     * 对话框统一深色背景，徐某觉得这才像暗房。
     */
    private static final Color DARK = new Color(26, 30, 38); // 深底
    /**
     * 对话框文字色。
     */
    private static final Color TEXT = new Color(225, 232, 242); // 浅字
    /**
     * 按钮蓝。
     */
    private static final Color BUTTON = new Color(58, 96, 146); // 蓝底

    /**
     * 私有构造。
     */
    private XuDialogs() {
    }

    /**
     * 内部：造一个统一风格的按钮。
     */
    private static JButton button(String text) { // 按钮工厂
        JButton b = new JButton(text); // 新按钮
        b.setUI(new javax.swing.plaf.basic.BasicButtonUI()); // 基础 UI 才吃自定义配色
        b.setOpaque(true); // 不透明
        b.setContentAreaFilled(true); // 填充背景
        b.setBackground(BUTTON); // 蓝底
        b.setForeground(Color.WHITE); // 白字
        b.setFocusPainted(false); // 去焦点框
        return b; // 返回
    }

    /**
     * 内部：造一个统一风格的标签。
     */
    private static JLabel label(String text) { // 标签工厂
        JLabel l = new JLabel(text); // 新标签
        l.setForeground(TEXT); // 浅字
        return l; // 返回
    }

    /**
     * 内部：造一个统一风格的文本输入框。
     */
    private static JTextField field(String text) { // 输入框工厂
        JTextField f = new JTextField(text); // 新输入框
        f.setBackground(new Color(36, 42, 56)); // 深底
        f.setForeground(new Color(235, 240, 250)); // 浅字
        f.setCaretColor(new Color(235, 240, 250)); // 光标
        return f; // 返回
    }

    /**
     * 内部：绑定父窗口。
     */
    private static JDialog dialog(Window owner, String title, int w, int h) { // 对话框工厂
        JDialog d = new JDialog(owner, title, Dialog.ModalityType.APPLICATION_MODAL); // 模态
        d.setSize(w, h); // 尺寸
        d.setLocationRelativeTo(owner); // 居中
        d.getContentPane().setBackground(DARK); // 深底
        d.setLayout(null); // 手排
        return d; // 返回
    }

    /**
     * 关于对话框：唯一公开出现作者署名的地方。
     */
    public static void showAbout(Window owner) { // 关于
        JDialog d = dialog(owner, "关于 光影工坊 XuVision Studio（Java 版）", 580, 450); // 对话框
        JLabel title = new JLabel("光影工坊 XuVision Studio"); // 主标题
        title.setFont(XuTheme.font(22, true)); // 字号
        title.setForeground(Color.WHITE); // 白字
        title.setBounds(24, 18, 520, 34); // 位置
        JLabel author = new JLabel("作者：徐某"); // 署名
        author.setFont(XuTheme.font(14, true)); // 字号
        author.setForeground(XuTheme.accent()); // 强调色
        author.setBounds(24, 60, 520, 24); // 位置
        JTextArea body = new JTextArea(
                "版本 1.0.0（Java 17 / Swing 单文件夹发布版）\n\n"
                        + "一款参数化、非破坏性专业图像处理器：\n"
                        + "RAW 预览兜底 · 15 款胶片/7 款相纸 · 曲线 · HSL 八色区\n"
                        + "光晕/眩光/柔光镜/颗粒/暗角 · 13 种特效 · 人脸定位 · 水印\n"
                        + "批处理 · 预设 · 8 套主题 · 33³ .cube LUT 导出\n\n"
                        + "零第三方图像库：全部像素算法为手写实现。\n"
                        + "设置与预设目录：%APPDATA%\\XuMou Studio\\XuVisionStudio\n\n"
                        + "快捷键：Ctrl+O/S/E/B/Z/Y，\\ 对比，W 吸管，F 人脸，F11 全屏。\n\n"
                        + "免责声明：胶片/相纸名称仅用于描述外观风格，商标归各自权利人。"); // 正文
        body.setEditable(false); // 只读
        body.setLineWrap(true); // 自动换行
        body.setWrapStyleWord(true); // 按词换行
        body.setOpaque(false); // 透明
        body.setForeground(TEXT); // 浅字
        body.setFont(XuTheme.font(12, false)); // 字体
        body.setBounds(24, 96, 530, 300); // 位置
        JButton ok = button("知道了"); // 按钮
        ok.setBounds(430, 400, 120, 34); // 位置
        ok.addActionListener(e -> d.dispose()); // 关闭
        d.add(title);
        d.add(author);
        d.add(body);
        d.add(ok); // 加入
        d.getRootPane().setDefaultButton(ok); // 回车关闭
        d.setVisible(true); // 显示
    }

    /**
     * 首选项对话框：修改并保存设置。
     */
    public static void showSettings(Window owner, XuSettingsData data, Runnable onApplied) { // 首选项
        JDialog d = dialog(owner, "首选项", 540, 400); // 对话框
        JLabel l1 = label("主题");
        l1.setBounds(24, 26, 140, 22); // 主题标签
        JComboBox<String> theme = new JComboBox<>(XuTheme.NAMES); // 主题下拉
        theme.setSelectedIndex(XuMath.clampInt(data.theme, 0, 7)); // 初值
        theme.setBounds(170, 22, 330, 26); // 位置
        JLabel l2 = label("预览长边");
        l2.setBounds(24, 66, 140, 22); // 预览标签
        JSpinner preview = new JSpinner(new SpinnerNumberModel(XuMath.clampInt(data.previewEdge, 320, 6000), 320, 6000, 10)); // 预览
        preview.setBounds(170, 62, 120, 26); // 位置
        JLabel l3 = label("线程数(0=自动)");
        l3.setBounds(24, 106, 140, 22); // 线程标签
        JSpinner threads = new JSpinner(new SpinnerNumberModel(XuMath.clampInt(data.threads, 0, 128), 0, 128, 1)); // 线程
        threads.setBounds(170, 102, 120, 26); // 位置
        JLabel l4 = label("撤销层数");
        l4.setBounds(24, 146, 140, 22); // 撤销标签
        JSpinner undo = new JSpinner(new SpinnerNumberModel(XuMath.clampInt(data.undoLevels, 10, 300), 10, 300, 1)); // 撤销
        undo.setBounds(170, 142, 120, 26); // 位置
        JLabel l5 = label("玻璃不透明度");
        l5.setBounds(24, 186, 140, 22); // 玻璃标签
        JSlider glass = new JSlider(30, 100, XuMath.clampInt(data.glassOpacity, 30, 100)); // 玻璃
        glass.setBounds(170, 182, 300, 26); // 位置
        glass.setOpaque(false); // 透明
        JButton ok = button("确定"); // 确定
        ok.setBounds(390, 330, 110, 34); // 位置
        ok.addActionListener(e -> { // 点确定
            data.theme = theme.getSelectedIndex(); // 主题
            data.previewEdge = (Integer) preview.getValue(); // 预览
            data.threads = (Integer) threads.getValue(); // 线程
            data.undoLevels = (Integer) undo.getValue(); // 撤销
            data.glassOpacity = glass.getValue(); // 玻璃
            data.save(); // 保存
            d.dispose(); // 关闭
            if (onApplied != null) { // 有回调
                onApplied.run(); // 应用
            }
        });
        d.add(l1);
        d.add(theme);
        d.add(l2);
        d.add(preview);
        d.add(l3);
        d.add(threads); // 加入
        d.add(l4);
        d.add(undo);
        d.add(l5);
        d.add(glass);
        d.add(ok); // 加入
        d.getRootPane().setDefaultButton(ok); // 回车确定
        d.setVisible(true); // 显示
    }

    /**
     * 导出对话框；取消时返回 null。
     */
    public static ExportOptions showExport(Window owner, String sourcePath, XuParams p, String defaultDir) { // 导出
        JDialog d = dialog(owner, "导出", 600, 490); // 对话框
        String base = XuEngine.buildExportFileName(p.exportFileNamePattern, sourcePath == null ? "image.jpg" : sourcePath, p, 1); // 模板名
        if (base == null || base.trim().isEmpty()) { // 空名
            base = "image"; // 兜底
        }
        JLabel lPath = label("输出文件");
        lPath.setBounds(24, 4, 540, 18); // 标签
        JTextField path = field((defaultDir == null ? "" : defaultDir + File.separator) + base + "." + p.exportFormat); // 路径
        path.setBounds(24, 24, 420, 26); // 位置
        JButton browse = button("浏览…");
        browse.setBounds(452, 24, 110, 26); // 浏览
        browse.addActionListener(e -> { // 浏览
            JFileChooser chooser = new JFileChooser(); // 文件框
            chooser.setSelectedFile(new File(path.getText())); // 预选
            if (chooser.showSaveDialog(d) == JFileChooser.APPROVE_OPTION) { // 确认
                path.setText(chooser.getSelectedFile().getAbsolutePath()); // 更新
            }
        });
        JLabel lFmt = label("格式 / 质量");
        lFmt.setBounds(24, 58, 200, 18); // 标签
        JComboBox<String> format = new JComboBox<>(new String[]{"jpg", "png", "bmp", "tif"}); // 格式
        format.setSelectedItem(p.exportFormat); // 初值
        format.setBounds(24, 78, 140, 26); // 位置
        JSpinner quality = new JSpinner(new SpinnerNumberModel(XuMath.clampInt(p.exportQuality, 1, 100), 1, 100, 1)); // 质量
        quality.setBounds(180, 78, 90, 26); // 位置
        JCheckBox sixteen = new JCheckBox("16 位 TIFF"); // 16 位
        sixteen.setForeground(TEXT);
        sixteen.setOpaque(false); // 样式
        sixteen.setBounds(290, 78, 130, 26); // 位置
        JCheckBox resize = new JCheckBox("输出尺寸"); // 缩放
        resize.setForeground(TEXT);
        resize.setOpaque(false); // 样式
        resize.setBounds(24, 114, 100, 26); // 位置
        JSpinner width = new JSpinner(new SpinnerNumberModel(0, 0, 30000, 1)); // 宽
        width.setBounds(130, 114, 90, 26); // 位置
        JSpinner height = new JSpinner(new SpinnerNumberModel(0, 0, 30000, 1)); // 高
        height.setBounds(230, 114, 90, 26); // 位置
        JCheckBox keep = new JCheckBox("保持比例", true); // 比例
        keep.setForeground(TEXT);
        keep.setOpaque(false); // 样式
        keep.setBounds(330, 114, 120, 26); // 位置
        JCheckBox lut = new JCheckBox("同时导出 33³ .cube LUT"); // LUT
        lut.setForeground(TEXT);
        lut.setOpaque(false); // 样式
        lut.setBounds(24, 150, 260, 26); // 位置
        JTextField lutPath = field((defaultDir == null ? "" : defaultDir + File.separator) + base + ".cube"); // LUT 路径
        lutPath.setBounds(290, 150, 272, 26); // 位置
        JLabel wm = label("水印设置请到左侧“特效”页签底部；导出会沿用当前参数。"); // 提示
        wm.setForeground(new Color(150, 170, 190)); // 灰蓝
        wm.setBounds(24, 188, 540, 20); // 位置
        ExportOptions[] result = new ExportOptions[1]; // 结果容器
        JButton ok = button("导出"); // 确定
        ok.setBounds(330, 420, 110, 34); // 位置
        JButton cancel = button("取消"); // 取消
        cancel.setBounds(452, 420, 110, 34); // 位置
        ok.addActionListener(e -> { // 导出
            ExportOptions o = new ExportOptions(); // 新选项
            o.path = path.getText(); // 路径
            o.format = (String) format.getSelectedItem(); // 格式
            o.quality = (Integer) quality.getValue(); // 质量
            o.resize = resize.isSelected(); // 缩放
            o.width = (Integer) width.getValue(); // 宽
            o.height = (Integer) height.getValue(); // 高
            o.keepAspect = keep.isSelected(); // 比例
            o.sixteenBit = sixteen.isSelected(); // 16 位
            o.exportLut = lut.isSelected(); // LUT
            o.lutPath = lutPath.getText(); // LUT 路径
            result[0] = o; // 保存结果
            d.dispose(); // 关闭
        });
        cancel.addActionListener(e -> d.dispose()); // 取消
        d.add(lPath);
        d.add(path);
        d.add(browse);
        d.add(lFmt);
        d.add(format);
        d.add(quality);
        d.add(sixteen); // 加入
        d.add(resize);
        d.add(width);
        d.add(height);
        d.add(keep);
        d.add(lut);
        d.add(lutPath);
        d.add(wm); // 加入
        d.add(ok);
        d.add(cancel); // 加入
        d.getRootPane().setDefaultButton(ok); // 回车导出
        d.setVisible(true); // 显示
        return result[0]; // 返回结果（取消为 null）
    }

    /**
     * 批量处理对话框。
     */
    public static void showBatch(Window owner, XuParams current, String defaultDir) { // 批量
        JDialog d = dialog(owner, "批量处理", 700, 560); // 对话框
        DefaultListModel<String> model = new DefaultListModel<>(); // 列表模型
        JList<String> list = new JList<>(model); // 列表
        list.setBackground(new Color(20, 24, 32)); // 深底
        list.setForeground(new Color(225, 232, 242)); // 浅字
        JScrollPane listScroll = new JScrollPane(list); // 滚动
        listScroll.setBounds(24, 24, 380, 200); // 位置
        java.util.List<File> files = new java.util.ArrayList<>(); // 待处理文件
        JButton add = button("加入文件…");
        add.setBounds(420, 24, 110, 32); // 加文件
        add.addActionListener(e -> { // 加文件
            JFileChooser chooser = new JFileChooser(); // 文件框
            chooser.setMultiSelectionEnabled(true); // 多选
            if (chooser.showOpenDialog(d) == JFileChooser.APPROVE_OPTION) { // 确认
                for (File f : chooser.getSelectedFiles()) { // 逐个
                    files.add(f); // 加入
                    model.addElement(f.getName()); // 显示
                }
                d.setTitle("批量处理（" + files.size() + " 张）"); // 标题计数
            }
        });
        JButton addFolder = button("加入文件夹…");
        addFolder.setBounds(420, 62, 110, 32); // 加文件夹
        addFolder.addActionListener(e -> { // 加文件夹
            JFileChooser chooser = new JFileChooser(); // 文件框
            chooser.setFileSelectionMode(JFileChooser.DIRECTORIES_ONLY); // 只选目录
            if (chooser.showOpenDialog(d) == JFileChooser.APPROVE_OPTION) { // 确认
                File[] kids = chooser.getSelectedFile().listFiles(); // 子文件
                if (kids != null) { // 有文件
                    for (File f : kids) { // 逐个
                        if (f.isFile() && isImage(f.getName())) { // 图片
                            files.add(f); // 加入
                            model.addElement(f.getName()); // 显示
                        }
                    }
                }
                d.setTitle("批量处理（" + files.size() + " 张）"); // 标题计数
            }
        });
        JButton clear = button("清空");
        clear.setBounds(420, 100, 110, 32); // 清空
        clear.addActionListener(e -> {
            files.clear();
            model.clear();
            d.setTitle("批量处理");
        }); // 清空
        JLabel pl = label("套用预设");
        pl.setBounds(24, 246, 90, 22); // 预设标签
        JComboBox<String> preset = new JComboBox<>(); // 预设下拉
        preset.addItem("（使用当前调整）"); // 第一项
        for (String name : XuPresets.presetNames()) { // 逐个预设
            preset.addItem(name); // 加入
        }
        preset.setBounds(120, 242, 220, 26); // 位置
        JLabel dl = label("输出目录");
        dl.setBounds(24, 282, 90, 22); // 目录标签
        JTextField dir = field(defaultDir == null ? "" : defaultDir); // 目录框
        dir.setBounds(120, 278, 320, 26); // 位置
        JButton dirButton = button("…");
        dirButton.setBounds(448, 278, 50, 26); // 目录按钮
        dirButton.addActionListener(e -> { // 选目录
            JFileChooser chooser = new JFileChooser(); // 文件框
            chooser.setFileSelectionMode(JFileChooser.DIRECTORIES_ONLY); // 只选目录
            if (chooser.showOpenDialog(d) == JFileChooser.APPROVE_OPTION) { // 确认
                dir.setText(chooser.getSelectedFile().getAbsolutePath()); // 更新
            }
        });
        JLabel fl = label("格式/质量");
        fl.setBounds(24, 318, 90, 22); // 格式标签
        JComboBox<String> format = new JComboBox<>(new String[]{"jpg", "png", "bmp", "tif"}); // 格式
        format.setSelectedItem(current.exportFormat); // 初值
        format.setBounds(120, 314, 120, 26); // 位置
        JSpinner quality = new JSpinner(new SpinnerNumberModel(XuMath.clampInt(current.exportQuality, 1, 100), 1, 100, 1)); // 质量
        quality.setBounds(260, 314, 90, 26); // 位置
        JProgressBar progress = new JProgressBar(0, 1); // 进度
        progress.setBounds(24, 356, 640, 22); // 位置
        JTextArea log = new JTextArea(); // 日志
        log.setEditable(false); // 只读
        log.setBackground(new Color(20, 24, 32)); // 深底
        log.setForeground(new Color(150, 200, 240)); // 浅蓝
        JScrollPane logScroll = new JScrollPane(log); // 滚动
        logScroll.setBounds(24, 388, 640, 100); // 位置
        JButton run = button("开始处理");
        run.setBounds(450, 500, 120, 36); // 运行
        JButton close = button("关闭");
        close.setBounds(586, 500, 80, 36); // 关闭
        close.addActionListener(e -> d.dispose()); // 关闭
        run.addActionListener(e -> { // 开始
            if (files.isEmpty()) { // 没文件
                JOptionPane.showMessageDialog(d, "请先加入文件", "批量", JOptionPane.INFORMATION_MESSAGE); // 提示
                return; // 结束
            }
            XuParams p; // 参数
            if (preset.getSelectedIndex() > 0) { // 套预设
                boolean[] found = new boolean[1]; // 找到标记
                p = XuPresets.byName((String) preset.getSelectedItem(), found); // 查预设
                if (!found[0]) { // 没找到
                    p = current.clone(); // 回退当前
                }
            } else { // 当前
                p = current.clone(); // 当前参数
            }
            String outDir = dir.getText() == null || dir.getText().trim().isEmpty() ? (defaultDir == null ? "." : defaultDir) : dir.getText(); // 目录
            String fmt = (String) format.getSelectedItem(); // 格式
            int q = (Integer) quality.getValue(); // 质量
            XuParams finalParams = p; // 捕获
            String finalDir = outDir; // 捕获
            String finalFormat = fmt; // 捕获
            int finalQuality = q; // 捕获
            progress.setMaximum(files.size()); // 进度上限
            progress.setValue(0); // 归零
            run.setEnabled(false); // 防重复点击
            new SwingWorker<Void, String>() { // 后台任务
                int failed = 0; // 失败数

                @Override
                protected Void doInBackground() { // 后台执行
                    try {
                        Files.createDirectories(java.nio.file.Paths.get(finalDir)); // 确保目录
                    } catch (Exception ex) {
                        publish("无法创建输出目录：" + ex.getMessage()); // 日志
                    }
                    int index = 0; // 序号
                    for (File file : files) { // 逐张
                        index++; // 计数
                        publish("处理 " + file.getName() + " …"); // 日志
                        try {
                            XuBitmap src = XuBitmap.fromFile(file.getAbsolutePath()); // 读取
                            XuBitmap out = XuEngine.renderPipeline(src, finalParams).image; // 渲染
                            String name = XuEngine.buildExportFileName(finalParams.exportFileNamePattern, file.getAbsolutePath(), finalParams, index); // 文件名
                            String outPath = new File(finalDir, name + "." + finalFormat).getAbsolutePath(); // 完整路径
                            out.save(outPath, finalFormat, finalQuality); // 保存
                        } catch (Exception ex) {
                            failed++; // 失败加一
                            publish("失败：" + file.getName() + " — " + ex.getMessage()); // 日志
                        }
                        setProgress(index); // 进度
                    }
                    publish("批量完成：共 " + files.size() + " 张，成功 " + (files.size() - failed) + " 张，输出到 " + finalDir); // 完成
                    return null; // 结束
                }

                @Override
                protected void process(List<String> chunks) { // 主线程更新
                    for (String s : chunks) { // 逐条
                        log.append(s + "\n"); // 追加日志
                        log.setCaretPosition(log.getDocument().getLength()); // 滚到底
                    }
                }

                @Override
                protected void done() { // 完成
                    progress.setValue(files.size()); // 满格
                    run.setEnabled(true); // 恢复按钮
                    JOptionPane.showMessageDialog(d, "批量处理完成。\n输出目录：" + finalDir, "批量", JOptionPane.INFORMATION_MESSAGE); // 提示
                }
            }.execute(); // 启动
        });
        d.add(listScroll);
        d.add(add);
        d.add(addFolder);
        d.add(clear); // 加入
        d.add(pl);
        d.add(preset);
        d.add(dl);
        d.add(dir);
        d.add(dirButton); // 加入
        d.add(fl);
        d.add(format);
        d.add(quality);
        d.add(progress);
        d.add(logScroll); // 加入
        d.add(run);
        d.add(close); // 加入
        d.setVisible(true); // 显示
    }

    /**
     * 内部：是否为常见图片扩展名。
     */
    private static boolean isImage(String fileName) { // 扩展名判断
        String lower = fileName.toLowerCase(); // 小写
        return lower.endsWith(".jpg") || lower.endsWith(".jpeg") || lower.endsWith(".png") // JPEG/PNG
                || lower.endsWith(".bmp") || lower.endsWith(".tif") || lower.endsWith(".tiff") // BMP/TIFF
                || lower.endsWith(".gif") || lower.endsWith(".webp") || lower.endsWith(".ico") // 其它
                || lower.endsWith(".arw") || lower.endsWith(".nef") || lower.endsWith(".dng") // RAW
                || lower.endsWith(".cr2") || lower.endsWith(".cr3") || lower.endsWith(".raf") // RAW
                || lower.endsWith(".orf") || lower.endsWith(".rw2") || lower.endsWith(".pef"); // RAW
    }

    /**
     * 简易输入框；取消返回 null。
     */
    public static String prompt(Window owner, String title, String message, String defaultValue) { // 输入框
        JDialog d = dialog(owner, title, 400, 160); // 对话框
        JLabel l = label(message);
        l.setBounds(16, 18, 360, 22); // 标签
        JTextField t = field(defaultValue);
        t.setBounds(16, 46, 360, 28); // 输入
        JButton ok = button("确定");
        ok.setBounds(200, 96, 80, 32); // 确定
        JButton cancel = button("取消");
        cancel.setBounds(292, 96, 80, 32); // 取消
        String[] result = new String[1]; // 结果
        ok.addActionListener(e -> {
            result[0] = t.getText();
            d.dispose();
        }); // 确定
        cancel.addActionListener(e -> d.dispose()); // 取消
        d.add(l);
        d.add(t);
        d.add(ok);
        d.add(cancel); // 加入
        d.getRootPane().setDefaultButton(ok); // 回车确定
        d.setVisible(true); // 显示
        return result[0]; // 返回
    }

    /**
     * 导出选项。
     */
    public static class ExportOptions { // 导出参数
        /**
         * 输出路径。
         */
        public String path = "";
        /**
         * 格式 jpg/png/bmp/tif。
         */
        public String format = "jpg";
        /**
         * JPEG 质量。
         */
        public int quality = 95;
        /**
         * 是否缩放。
         */
        public boolean resize = false;
        /**
         * 目标宽。
         */
        public int width = 0;
        /**
         * 目标高。
         */
        public int height = 0;
        /**
         * 保持宽高比。
         */
        public boolean keepAspect = true;
        /**
         * 16 位 TIFF。
         */
        public boolean sixteenBit = false;
        /**
         * 同时导出 LUT。
         */
        public boolean exportLut = false;
        /**
         * LUT 路径。
         */
        public String lutPath = "";
    }
}
