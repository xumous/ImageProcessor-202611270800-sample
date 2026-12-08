// =============================================================================
// app.js —— 小程序入口
// 作者：徐某
// 说明：这里只做全局初始化；真正的图像算法在 utils/xu_core.js，
//       页面逻辑在 pages/index/index.js。徐某把“主题色”放在 globalData，
//       页面里任何地方要用都从 getApp().globalData 取，改主题只需改一处。
// =============================================================================
App({
    // 全局数据：主题色、作者署名、版本号。
    globalData: {
        author: "徐某",                         // 作者署名（关于页显示）
        version: "1.0.0",                       // 版本
        theme: {                                // 深色玻璃主题
            bg: "#10141d",                        // 背景
            panel: "#1a2230",                     // 面板
            text: "#e8f0fa",                      // 文字
            accent: "#78beff",                    // 强调色
            line: "#2c3a4e"                       // 分隔线
        }
    },
    // 小程序启动时执行一次。
    onLaunch() {
        // 徐某在这里预读本地缓存的参数，避免用户每次进来都要重调。
        try {
            const saved = wx.getStorageSync("xu_params"); // 读取缓存
            if (saved) this.globalData.savedParams = saved; // 暂存到全局
        } catch (e) {
            // 读取失败不影响启动，直接忽略。
        }
    },
    // 全局错误兜底：写入本地日志，方便排查。
    onError(err) {
        try {
            const logs = wx.getStorageSync("xu_logs") || []; // 读取已有日志
            logs.push(new Date().toISOString() + " " + err);  // 追加
            wx.setStorageSync("xu_logs", logs.slice(-50));    // 只保留最近 50 条
        } catch (e) {
            // 日志失败也不能影响主流程。
        }
    }
});
