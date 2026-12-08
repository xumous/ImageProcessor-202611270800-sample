import os
from playwright.sync_api import sync_playwright

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
SAMPLE = os.path.join(ROOT, 'versions', 'v03_c_win32', 'sample.jpg')
EXIFJPG = os.path.join(ROOT, 'versions', 'v19_cangjie', 'build', 'exif_test.jpg')
ASSETS = os.path.join(ROOT, 'versions', 'v19_cangjie', 'docs', 'assets')
CHROME = r'C:\Users\Happy\AppData\Local\ms-playwright\chromium-1148\chrome-win\chrome.exe'


def run(shot_name, actions):
    with sync_playwright() as pw:
        b = pw.chromium.launch(executable_path=CHROME, args=['--disable-gpu', '--force-device-scale-factor=1'])
        p = b.new_page(viewport={'width': 1440, 'height': 900})
        p.goto('http://127.0.0.1:18119/', wait_until='networkidle')
        p.wait_for_timeout(500)
        actions(p)
        p.screenshot(path=os.path.join(ASSETS, shot_name), full_page=True)
        print('saved', shot_name)
        b.close()


def open_sample(p):
    p.fill('#pathInput', SAMPLE)
    p.click('text=打开该路径')
    p.wait_for_timeout(1500)


def import_shot(p):
    p.set_input_files('#filePicker', EXIFJPG)
    p.wait_for_timeout(2000)
    p.click('.tab:has-text("导入")')
    p.wait_for_timeout(500)


def tone_shot(p):
    open_sample(p)
    p.click('.tab:has-text("明暗")')
    p.wait_for_timeout(600)


def presets_shot(p):
    open_sample(p)
    p.click('.tab:has-text("预设")')
    p.wait_for_timeout(500)


def dark_shot(p):
    open_sample(p)
    p.select_option('#themeSel', '6')
    p.wait_for_timeout(700)


run('import_tab.png', import_shot)
run('tone_tab.png', tone_shot)
run('presets_tab.png', presets_shot)
run('theme_dark.png', dark_shot)
