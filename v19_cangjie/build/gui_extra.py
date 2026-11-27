import os, json, urllib.request
from playwright.sync_api import sync_playwright

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
SAMPLE = os.path.join(ROOT, 'versions', 'v03_c_win32', 'sample.jpg')
OUTDIR = os.path.join(ROOT, 'versions', 'v19_cangjie', 'docs', 'assets')
BUILD = os.path.join(ROOT, 'versions', 'v19_cangjie', 'build', 'verify')
os.makedirs(BUILD, exist_ok=True)

with sync_playwright() as pw:
    b = pw.chromium.launch(
        executable_path=r'C:\Users\Happy\AppData\Local\ms-playwright\chromium-1148\chrome-win\chrome.exe',
        args=['--disable-gpu', '--force-device-scale-factor=1'])
    page = b.new_page(viewport={'width': 1440, 'height': 900})
    page.goto('http://127.0.0.1:18119/', wait_until='networkidle')
    page.wait_for_timeout(600)
    page.fill('#pathInput', SAMPLE)
    page.click('text=打开该路径')
    page.wait_for_timeout(1200)

    # 预设页套用内置预设
    page.click('.tab:has-text("预设")')
    page.wait_for_timeout(300)
    page.click('.preset:has-text("电影青橙")')
    page.wait_for_timeout(1200)
    print('preset msg=', page.text_content('#stMsg'))

    # 设置对话框
    page.click('#btnSettings')
    page.wait_for_timeout(300)
    page.fill('#seGlass', '70')
    page.fill('#sePreview', '720')
    page.click('#seGo')
    page.wait_for_timeout(1500)
    print('settings msg=', page.text_content('#stMsg'))

    # 批处理对话框（当前目录全部）
    page.click('#btnBatch')
    page.wait_for_timeout(300)
    page.fill('#baOut', os.path.join(BUILD, 'gui_batch'))
    page.select_option('#baFormat', 'jpg')
    page.click('#baGo')
    page.wait_for_timeout(6000)
    print('batch log=', page.text_content('#baLog')[:300])
    page.click('text=关闭')
    page.wait_for_timeout(300)

    # 16 位 TIFF 导出
    page.click('#btnExport')
    page.wait_for_timeout(300)
    page.select_option('#exFormat', 'tif')
    page.check('#ex16')
    page.fill('#exPath', os.path.join(BUILD, 'gui16.tif'))
    page.click('#exGo')
    page.wait_for_timeout(3000)
    print('tif exists=', os.path.exists(os.path.join(BUILD, 'gui16.tif')))

    # 8 套主题逐一截图（用于可选的主题拼图）
    for t in range(8):
        page.select_option('#themeSel', str(t))
        page.wait_for_timeout(350)
        page.screenshot(path=os.path.join(BUILD, 'theme_%d.png' % t), full_page=True)

    # 日志接口
    log = page.evaluate("fetch('/api/log').then(r=>r.text())")
    print('log tail=', log[-160:].replace('\n', ' | '))
    b.close()
