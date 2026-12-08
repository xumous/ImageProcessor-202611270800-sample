import time, os, urllib.request
from playwright.sync_api import sync_playwright

BASE = 'http://127.0.0.1:18119/'
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
SAMPLE = os.path.join(ROOT, 'versions', 'v03_c_win32', 'sample.jpg')
EXIFJPG = os.path.join(ROOT, 'versions', 'v19_cangjie', 'build', 'exif_test.jpg')
OUTDIR = os.path.join(ROOT, 'versions', 'v19_cangjie', 'docs', 'assets')
os.makedirs(OUTDIR, exist_ok=True)

with sync_playwright() as pw:
    browser = pw.chromium.launch(
        executable_path=r'C:\Users\Happy\AppData\Local\ms-playwright\chromium-1148\chrome-win\chrome.exe',
        args=['--force-device-scale-factor=1', '--disable-gpu', '--disable-software-rasterizer'])
    page = browser.new_page(viewport={'width': 1440, 'height': 900})
    errors = []
    page.on('pageerror', lambda e: errors.append(str(e)))
    page.goto(BASE, wait_until='networkidle')
    page.wait_for_timeout(700)
    print('title=', page.title())

    # 打开图片：导入页的路径输入框
    page.fill('#pathInput', SAMPLE)
    page.click('text=打开该路径')
    page.wait_for_timeout(1500)
    print('msg=', page.text_content('#stMsg'))
    print('size=', page.text_content('#stSize'))

    # 切到快速页签并真实拖动"对比"滑块
    page.click('.tab:has-text("快速")')
    page.wait_for_timeout(300)
    sliders = page.query_selector_all('#panel input[type=range]')
    contrast = sliders[1]
    box = contrast.bounding_box()
    page.mouse.move(box['x'] + box['width'] * 0.5, box['y'] + box['height'] / 2)
    page.mouse.down()
    page.mouse.move(box['x'] + box['width'] * 0.72, box['y'] + box['height'] / 2, steps=8)
    page.mouse.up()
    page.wait_for_timeout(900)
    print('after drag stTime=', page.text_content('#stTime'))

    # 撤销 / 重做（快捷键）
    page.keyboard.press('Control+z')
    page.wait_for_timeout(700)
    print('undo msg=', page.text_content('#stMsg'))
    page.keyboard.press('Control+y')
    page.wait_for_timeout(700)

    # 切换胶片页签，选择 Portra 400
    page.click('.tab:has-text("胶片")')
    page.wait_for_timeout(300)
    page.select_option('select[data-key=filmStock]', 'kodak_portra_400')
    page.wait_for_timeout(900)

    # 主题：默认午夜深玻璃
    page.select_option('#themeSel', '1')
    page.wait_for_timeout(500)
    page.screenshot(path=os.path.join(OUTDIR, 'main.png'), full_page=True)
    print('screenshot main.png saved')

    # 上传另一张图片（模拟拖放/文件选择）
    page.set_input_files('#filePicker', EXIFJPG)
    page.wait_for_timeout(1800)
    print('upload msg=', page.text_content('#stMsg'))
    page.click('.tab:has-text("导入")')
    page.wait_for_timeout(400)
    page.screenshot(path=os.path.join(OUTDIR, 'import_tab.png'), full_page=True)

    # 回到原图（切回导入页）
    page.click('.tab:has-text("导入")')
    page.wait_for_timeout(300)
    page.fill('#pathInput', SAMPLE)
    page.click('text=打开该路径')
    page.wait_for_timeout(1500)

    # 水印页（导入页底部）启用文字水印 + 导出
    wm = page.query_selector('#panel input[data-key=wmEnabled]')
    if wm:
        page.fill('#panel input[placeholder="水印文字"]', 'XuVision 徐某')
        wm.check()
        page.wait_for_timeout(1200)
    export_path = os.path.join(ROOT, 'versions', 'v19_cangjie', 'build', 'gui_export.png')
    page.click('#btnExport')
    page.wait_for_timeout(300)
    page.select_option('#exFormat', 'png')
    page.fill('#exPath', export_path)
    page.click('#exGo')
    page.wait_for_timeout(2500)
    print('export exists=', os.path.exists(export_path))

    # 深色主题截图
    page.select_option('#themeSel', '6')
    page.wait_for_timeout(600)
    page.screenshot(path=os.path.join(OUTDIR, 'theme_dark.png'), full_page=True)

    # 明暗页 + 曲线截图
    page.click('.tab:has-text("明暗")')
    page.wait_for_timeout(500)
    page.screenshot(path=os.path.join(OUTDIR, 'tone_tab.png'), full_page=True)

    # 预设页截图
    page.click('.tab:has-text("预设")')
    page.wait_for_timeout(300)
    page.screenshot(path=os.path.join(OUTDIR, 'presets_tab.png'), full_page=True)

    print('js errors=', errors)
    browser.close()
