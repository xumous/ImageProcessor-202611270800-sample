package xuvision; // 徐某把控件工厂放在 xuvision，界面代码只管点菜

import android.app.AlertDialog; // 徐某用系统对话框做颜色与文字输入
import android.content.Context; // 上下文
import android.graphics.Color; // 颜色
import android.graphics.Typeface; // 字体
import android.graphics.drawable.GradientDrawable; // 圆角
import android.text.InputType; // 输入类型
import android.view.Gravity; // 对齐
import android.view.View; // 视图
import android.view.ViewGroup; // 布局参数
import android.widget.AdapterView; // 下拉事件
import android.widget.ArrayAdapter; // 下拉适配器
import android.widget.CheckBox; // 开关
import android.widget.EditText; // 文本输入
import android.widget.LinearLayout; // 线性布局
import android.widget.SeekBar; // 滑块
import android.widget.Spinner; // 下拉
import android.widget.TextView; // 文字

import java.util.List; // 列表

/**
 * XuUi —— 参数控件工厂（作者：徐某）。
 * 整个界面由 Java 代码搭建，没有一行 XML 布局；徐某把“滑块行/开关行/下拉行”
 * 这些重复劳动收在这里，页签代码只负责把参数一个个摆上去。
 */
public final class XuUi { // 徐某的控件车间

    /**
     * 私有构造。
     */
    private XuUi() {
    } // 徐某不许 new

    /**
     * 生成一个纵向容器。
     */
    public static LinearLayout column(Context context, XuTheme theme) { // 纵向
        LinearLayout layout = new LinearLayout(context); // 新建
        layout.setOrientation(LinearLayout.VERTICAL); // 纵向
        layout.setBackgroundColor(Color.TRANSPARENT); // 透明
        return layout; // 返回
    } // 容器结束

    /**
     * 生成一个横向容器。
     */
    public static LinearLayout row(Context context) { // 横向
        LinearLayout layout = new LinearLayout(context); // 新建
        layout.setOrientation(LinearLayout.HORIZONTAL); // 横向
        layout.setGravity(Gravity.CENTER_VERTICAL); // 垂直居中
        return layout; // 返回
    } // 横向结束

    /**
     * 加一段分组标题。
     */
    public static TextView section(Context context, XuTheme theme, LinearLayout parent, String title) { // 分组
        TextView view = new TextView(context); // 文字
        view.setText(title); // 内容
        theme.styleTitle(view); // 主题
        view.setPadding(0, XuTheme.dp(context, 14), 0, XuTheme.dp(context, 6)); // 间距
        parent.addView(view); // 加入
        View line = new View(context); // 细线
        line.setBackgroundColor(theme.divider); // 分隔色
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, Math.max(1, XuTheme.dp(context, 0.7f))); // 高度
        lp.bottomMargin = XuTheme.dp(context, 6); // 下边距
        parent.addView(line, lp); // 加入
        return view; // 返回
    } // 分组结束

    /**
     * 加一段说明文字。
     */
    public static TextView hint(Context context, XuTheme theme, LinearLayout parent, String text) { // 说明
        TextView view = new TextView(context); // 文字
        view.setText(text); // 内容
        theme.styleHint(view); // 样式
        view.setPadding(0, XuTheme.dp(context, 2), 0, XuTheme.dp(context, 4)); // 间距
        parent.addView(view); // 加入
        return view; // 返回
    } // 说明结束

    /**
     * 滑块行：标签 + 数值 + SeekBar。
     */
    public static LinearLayout slider(final Context context, final XuTheme theme, final LinearLayout parent,
                                      final String label, final double min, final double max, final double step,
                                      double value, final String unit, final boolean integer,
                                      final ChangeListener listener) { // 滑块
        final LinearLayout box = new LinearLayout(context); // 行容器
        box.setOrientation(LinearLayout.VERTICAL); // 纵向
        box.setPadding(0, XuTheme.dp(context, 5), 0, XuTheme.dp(context, 5)); // 间距
        final LinearLayout head = row(context); // 头行
        final TextView name = new TextView(context); // 标签
        name.setText(label); // 文字
        name.setTextColor(theme.text); // 主色
        name.setTextSize(13f); // 字号
        LinearLayout.LayoutParams nameLp = new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f); // 权重
        head.addView(name, nameLp); // 加入
        final TextView valueText = new TextView(context); // 数值
        valueText.setTextColor(theme.accent); // 强调
        valueText.setTextSize(13f); // 字号
        valueText.setGravity(Gravity.END); // 右对齐
        head.addView(valueText); // 加入
        box.addView(head); // 加入行
        final double safeStep = step <= 0 ? Math.max(0.001, (max - min) / 200.0) : step; // 防守
        final int steps = Math.max(1, (int) Math.round((max - min) / safeStep)); // 段数
        final SeekBar bar = new SeekBar(context); // 滑块
        bar.setMax(steps); // 最大
        bar.setProgress((int) Math.round((value - min) / safeStep)); // 初值
        bar.setPadding(XuTheme.dp(context, 2), 0, XuTheme.dp(context, 2), 0); // 内边距
        box.addView(bar); // 加入
        final Runnable updateText = () -> { // 文本刷新
            double v = min + bar.getProgress() * safeStep; // 当前值
            valueText.setText(integer ? String.valueOf((int) Math.round(v)) : format(v) + (unit == null ? "" : unit)); // 显示
        }; // 刷新结束
        updateText.run(); // 首次刷新
        bar.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() { // 监听
            private double lastValue = min + bar.getProgress() * safeStep; // 上次值

            @Override
            public void onProgressChanged(SeekBar seekBar, int progress, boolean fromUser) { // 变化
                if (!fromUser) { // 程序设置
                    return; // 忽略
                } // 判断结束
                double v = min + progress * safeStep; // 计算
                if (integer) { // 整数
                    v = Math.round(v); // 取整
                } // 判断结束
                lastValue = v; // 记录
                updateText.run(); // 刷新文字
                if (listener != null) listener.onValue(v); // 回调
            } // 变化结束

            @Override
            public void onStartTrackingTouch(SeekBar seekBar) { // 按下
                if (listener != null) listener.onStart(); // 开始一拍
            } // 按下结束

            @Override
            public void onStopTrackingTouch(SeekBar seekBar) { // 抬起
                if (listener != null) listener.onEnd(); // 结束一拍
            } // 抬起结束
        }); // 监听结束
        parent.addView(box); // 加入父容器
        return box; // 返回
    } // 滑块结束

    /**
     * 数字格式化：去掉多余小数。
     */
    public static String format(double v) { // 格式化
        if (Math.abs(v - Math.rint(v)) < 1e-6) { // 整数
            return String.valueOf((long) Math.rint(v)); // 无小数
        } // 判断结束
        return String.format(java.util.Locale.ROOT, "%.2f", v); // 两位小数
    } // 格式化结束

    /**
     * 开关行。
     */
    public static CheckBox check(Context context, XuTheme theme, LinearLayout parent, String label, boolean value, final Setter setter) { // 开关
        CheckBox box = new CheckBox(context); // 开关
        box.setText(label); // 文字
        box.setTextColor(theme.text); // 颜色
        box.setTextSize(13f); // 字号
        box.setChecked(value); // 初值
        box.setPadding(0, XuTheme.dp(context, 3), 0, XuTheme.dp(context, 3)); // 间距
        box.setOnCheckedChangeListener((buttonView, isChecked) -> setter.set(isChecked ? 1 : 0)); // 回调
        parent.addView(box); // 加入
        return box; // 返回
    } // 开关结束

    /**
     * 下拉行。
     */
    public static Spinner spinner(Context context, XuTheme theme, LinearLayout parent, String label, List<String> items, int selected, final Setter setter) { // 下拉
        LinearLayout box = row(context); // 行
        TextView name = new TextView(context); // 标签
        name.setText(label); // 文字
        name.setTextColor(theme.text); // 颜色
        name.setTextSize(13f); // 字号
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f); // 权重
        box.addView(name, lp); // 加入
        Spinner spinner = new Spinner(context); // 下拉
        ArrayAdapter<String> adapter = new ArrayAdapter<String>(context, android.R.layout.simple_spinner_item, items) { // 徐某自定义适配器
            @Override
            public View getView(int position, View convertView, ViewGroup parent) { // 收起状态
                View v = super.getView(position, convertView, parent); // 让系统先造
                if (v instanceof TextView) { // 是文字
                    TextView tv = (TextView) v; // 转型
                    tv.setTextColor(theme.text); // 深色主题也能看清
                    tv.setBackgroundColor(theme.panelAlt); // 与面板同色
                    tv.setTextSize(13f); // 统一字号
                } // 判断结束
                return v; // 返回
            } // 收起结束

            @Override
            public View getDropDownView(int position, View convertView, ViewGroup parent) { // 展开状态
                View v = super.getDropDownView(position, convertView, parent); // 让系统先造
                if (v instanceof TextView) { // 是文字
                    TextView tv = (TextView) v; // 转型
                    tv.setTextColor(theme.text); // 主文字
                    tv.setBackgroundColor(theme.panelAlt); // 面板底
                    tv.setTextSize(13f); // 字号
                    tv.setPadding(XuTheme.dp(context, 12), XuTheme.dp(context, 8), XuTheme.dp(context, 12), XuTheme.dp(context, 8)); // 内边距
                } // 判断结束
                return v; // 返回
            } // 展开结束
        }; // 适配器结束
        adapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item); // 下拉样式
        spinner.setAdapter(adapter); // 绑定
        spinner.setSelection(Math.max(0, Math.min(items.size() - 1, selected)), false); // 初值
        spinner.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() { // 监听
            @Override
            public void onItemSelected(AdapterView<?> parentView, View view, int position, long id) { // 选中
                setter.set(position); // 回调索引
            } // 选中结束

            @Override
            public void onNothingSelected(AdapterView<?> parentView) {
            } // 空
        }); // 监听结束
        box.addView(spinner, new LinearLayout.LayoutParams(XuTheme.dp(context, 154), ViewGroup.LayoutParams.WRAP_CONTENT)); // 加入（窄屏也放得下）
        parent.addView(box); // 加入父容器
        return spinner; // 返回
    } // 下拉结束

    /**
     * 普通按钮。
     */
    public static TextView button(Context context, XuTheme theme, LinearLayout parent, String text, View.OnClickListener click) { // 按钮
        TextView view = new TextView(context); // 用 TextView 画按钮，圆角更自由
        view.setText(text); // 文字
        view.setTextColor(theme.text); // 颜色
        view.setTextSize(13f); // 字号
        view.setGravity(Gravity.CENTER); // 居中
        view.setPadding(XuTheme.dp(context, 12), XuTheme.dp(context, 8), XuTheme.dp(context, 12), XuTheme.dp(context, 8)); // 内边距
        GradientDrawable bg = XuTheme.roundRect(theme.panelAlt, XuTheme.dp(context, 10), theme.divider, Math.max(1, XuTheme.dp(context, 0.7f))); // 圆角
        view.setBackground(bg); // 背景
        view.setOnClickListener(click); // 点击
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT); // 布局
        lp.rightMargin = XuTheme.dp(context, 8); // 右间距
        lp.bottomMargin = XuTheme.dp(context, 6); // 下间距
        parent.addView(view, lp); // 加入
        return view; // 返回
    } // 按钮结束

    /**
     * 强调按钮（导出、应用预设等）。
     */
    public static TextView primaryButton(Context context, XuTheme theme, LinearLayout parent, String text, View.OnClickListener click) { // 强调按钮
        TextView view = button(context, theme, parent, text, click); // 先造普通按钮
        view.setTextColor(0xFF10141B); // 深字
        view.setTypeface(Typeface.DEFAULT_BOLD); // 粗体
        view.setBackground(XuTheme.roundRect(theme.accent, XuTheme.dp(context, 10), theme.accent, 0)); // 实心强调底
        return view; // 返回
    } // 强调按钮结束

    /**
     * 文字输入行：点击弹出输入框。
     */
    public static TextView textInput(final Context context, final XuTheme theme, LinearLayout parent, String label, String value, final StringSetter setter) { // 文本
        final String[] current = {value == null ? "" : value}; // 徐某用一个格子保存最新值，免得再次点击还是旧文本
        final TextView view = new TextView(context); // 显示当前值
        view.setText(label + "：" + (current[0].isEmpty() ? "（空）" : current[0])); // 文字
        view.setTextColor(theme.text); // 颜色
        view.setTextSize(13f); // 字号
        view.setPadding(XuTheme.dp(context, 10), XuTheme.dp(context, 9), XuTheme.dp(context, 10), XuTheme.dp(context, 9)); // 内边距
        view.setBackground(XuTheme.roundRect(theme.panelAlt, XuTheme.dp(context, 9), theme.divider, 1)); // 底
        view.setOnClickListener(v -> { // 点击
            final EditText edit = new EditText(context); // 输入框
            edit.setText(current[0]); // 初值
            edit.setInputType(InputType.TYPE_CLASS_TEXT); // 文本
            new AlertDialog.Builder(context).setTitle(label).setView(edit) // 对话框
                    .setPositiveButton("确定", (dialog, which) -> { // 确定
                        String text = edit.getText().toString(); // 取值
                        current[0] = text; // 记下最新值
                        view.setText(label + "：" + (text.isEmpty() ? "（空）" : text)); // 刷新显示
                        setter.set(text); // 回调文本
                    }).setNegativeButton("取消", null).show(); // 取消
        }); // 点击结束
        parent.addView(view); // 加入
        return view; // 返回
    } // 文本结束

    /**
     * 颜色行：点击弹出 RGBA 调色。
     */
    public static View colorInput(final Context context, final XuTheme theme, LinearLayout parent, String label, int argb, final IntSetter setter) { // 颜色
        LinearLayout box = row(context); // 行
        TextView name = new TextView(context); // 标签
        name.setText(label); // 文字
        name.setTextColor(theme.text); // 颜色
        name.setTextSize(13f); // 字号
        box.addView(name, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f)); // 加入
        final View swatch = new View(context); // 色块
        swatch.setBackground(XuTheme.roundRect(argb, XuTheme.dp(context, 8), 0x55FFFFFF, 1)); // 显示颜色
        box.addView(swatch, new LinearLayout.LayoutParams(XuTheme.dp(context, 54), XuTheme.dp(context, 26))); // 加入
        box.setOnClickListener(v -> showColorDialog(context, theme, label, argb, color -> { // 弹窗
            swatch.setBackground(XuTheme.roundRect(color, XuTheme.dp(context, 8), 0x55FFFFFF, 1)); // 刷新色块
            setter.set(color); // 回调
        })); // 点击结束
        parent.addView(box); // 加入
        return box; // 返回
    } // 颜色结束

    /**
     * 显示 RGBA 调色对话框。
     */
    private static void showColorDialog(final Context context, XuTheme theme, String label, int argb, final IntSetter setter) { // 调色
        LinearLayout layout = new LinearLayout(context); // 容器
        layout.setOrientation(LinearLayout.VERTICAL); // 纵向
        layout.setBackgroundColor(theme.background); // 深色主题下也能看清
        layout.setPadding(XuTheme.dp(context, 16), XuTheme.dp(context, 8), XuTheme.dp(context, 16), 0); // 内边距
        final int[] value = {argb}; // 当前色
        final View preview = new View(context); // 预览块
        preview.setBackground(XuTheme.roundRect(argb, XuTheme.dp(context, 10), 0x55FFFFFF, 1)); // 初始
        layout.addView(preview, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, XuTheme.dp(context, 46))); // 加入
        final String[] names = {"红", "绿", "蓝", "透明度"}; // 通道名
        final int[] init = {(argb >> 16) & 0xFF, (argb >> 8) & 0xFF, argb & 0xFF, (argb >> 24) & 0xFF}; // 初值
        final TextView[] labels = new TextView[4]; // 标签
        for (int i = 0; i < 4; i++) { // 四个滑块
            final int channel = i; // 通道
            labels[i] = new TextView(context); // 标签
            labels[i].setText(names[i] + "：" + init[i]); // 初始文字
            labels[i].setTextColor(theme.text); // 颜色
            layout.addView(labels[i]); // 加入
            SeekBar bar = new SeekBar(context); // 滑块
            bar.setMax(255); // 0..255
            bar.setProgress(init[i]); // 初值
            bar.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() { // 监听
                @Override
                public void onProgressChanged(SeekBar seekBar, int progress, boolean fromUser) { // 变化
                    int a = channel == 3 ? progress : ((value[0] >> 24) & 0xFF); // alpha
                    int r = channel == 0 ? progress : ((value[0] >> 16) & 0xFF); // red
                    int g = channel == 1 ? progress : ((value[0] >> 8) & 0xFF); // green
                    int b = channel == 2 ? progress : (value[0] & 0xFF); // blue
                    value[0] = Color.argb(a, r, g, b); // 合成
                    labels[channel].setText(names[channel] + "：" + progress); // 刷新文字
                    preview.setBackground(XuTheme.roundRect(value[0], XuTheme.dp(context, 10), 0x55FFFFFF, 1)); // 预览
                } // 变化结束

                @Override
                public void onStartTrackingTouch(SeekBar seekBar) {
                } // 空

                @Override
                public void onStopTrackingTouch(SeekBar seekBar) {
                } // 空
            }); // 监听结束
            layout.addView(bar); // 加入
        } // 循环结束
        new AlertDialog.Builder(context).setTitle(label).setView(layout) // 对话框
                .setPositiveButton("确定", (dialog, which) -> setter.set(value[0])) // 确定
                .setNegativeButton("取消", null).show(); // 取消
    } // 调色结束

    /**
     * 数值回调：徐某用函数式接口省掉一堆匿名类。
     */
    public interface Setter { // 设置器
        void set(double value); // 写入数值
    } // 接口结束

    /**
     * 文本回调：徐某单独开一个口，免得把字符串硬塞进 double。
     */
    public interface StringSetter { // 文本设置器
        void set(String value); // 写入字符串
    } // 接口结束

    /**
     * 颜色回调。
     */
    public interface IntSetter { // 徐某的整型设置器
        void set(int value); // 写入
    } // 接口结束

    /**
     * 变更监听：拖动开始/过程/结束三拍，方便撤销合并。
     */
    public abstract static class ChangeListener { // 徐某的三拍
        public void onStart() {
        } // 默认空

        public abstract void onValue(double value); // 变化

        public void onEnd() {
        } // 默认空
    } // 监听结束
} // 徐某收起尺子与样板，参数面板终于有了秩序
