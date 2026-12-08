// =============================================================================
// main.go —— 程序入口：GUI / 自检 / LUT 烘焙 三种模式（Go 版）
// 作者：徐某
// 说明：带 --self-test 时无界面跑完整胶片管线，方便在没有显示器的机器上验证；
//       带 --lut-test 时生成 .cube；否则正常打开主窗口。
//       编译命令（徐某实测）：
//         go build -ldflags "-H windowsgui -s -w" -o XuVisionStudio_Go.exe .
// =============================================================================
package main // 主包

import (
	"fmt"           // 打印
	"os"            // 参数与退出码
	"path/filepath" // 扩展名
	"strings"       // 小写
)

// main 是入口，按参数分流。
func main() {
	// 记录未处理异常，避免用户只看到“程序已停止工作”。
	defer func() {
		if r := recover(); r != nil { // 捕获 panic
			msg := fmt.Sprintf("未处理异常：%v", r) // 说明
			xuLogLine(msg)                         // 写日志
			fmt.Println("SELF_TEST_FAIL " + msg)   // 控制台
			os.Exit(2)                             // 返回码
		}
	}()
	args := os.Args[1:] // 去掉程序名
	// 命令行：自检模式，无界面渲染一张图。
	if len(args) >= 3 && args[0] == "--self-test" {
		input := args[1]                                  // 输入
		output := args[2]                                 // 输出
		sixteen := len(args) >= 4 && args[3] == "--16bit" // 16 位
		src, err := xuLoadBitmap(input)                   // 读取
		if err != nil {
			fmt.Println("SELF_TEST_FAIL " + err.Error())
			os.Exit(2)
		}
		rendered := xuRenderPipeline(src, xuSelfTestParams(), false).Image // 渲染
		if sixteen {                                                       // 16 位 TIFF
			err = xuSaveTIFF16(rendered, output)
		} else { // 常规
			ext := strings.ToLower(strings.TrimPrefix(filepath.Ext(output), "."))
			err = xuSaveBitmap(rendered, output, ext, 95)
		}
		if err != nil {
			fmt.Println("SELF_TEST_FAIL " + err.Error())
			os.Exit(2)
		}
		fmt.Printf("SELF_TEST_OK %s %dx%d\n", output, rendered.W, rendered.H) // 标记
		xuLogLine(fmt.Sprintf("SELF_TEST_OK %s %dx%d", output, rendered.W, rendered.H))
		return
	}
	// 命令行：LUT 测试。
	if len(args) >= 2 && args[0] == "--lut-test" {
		path := args[1]                                      // 输出
		err := xuExportCubeLut(xuSelfTestParams(), path, 33) // 烘焙
		if err != nil {
			fmt.Println("LUT_TEST_FAIL " + err.Error())
			os.Exit(1)
		}
		fmt.Println("LUT_TEST_OK " + path)
		xuLogLine("LUT_TEST_OK " + path)
		return
	}
	// 正常 GUI 模式。
	initial := "" // 启动文件
	if len(args) >= 1 {
		if _, err := os.Stat(args[0]); err == nil { // 文件存在
			initial = args[0]
		}
	}
	xuRunGUI(initial) // 运行主窗口
}

// xuSelfTestParams 是自检用参数（电影青橙预设 + 完整胶片链）。
func xuSelfTestParams() *XuParams {
	p := xuDefaultParams() // 默认
	p.Contrast = 18        // 影调
	p.Highlights = -25
	p.Shadows = 18
	p.Saturation = -8
	p.FilmStock = "kodak_portra_400" // 胶片
	p.FilmStrength = 0.6
	p.GrainEnabled = true // 颗粒
	p.GrainAmount = 14
	p.VignetteEnabled = true // 暗角
	p.VignetteAmount = 22
	p.SplitToneEnabled = true // 分离色调
	p.SplitShadowHue = 200
	p.SplitShadowSat = 22
	p.SplitHighlightHue = 35
	p.SplitHighlightSat = 18
	return p // 返回
}
