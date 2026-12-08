from playwright.sync_api import sync_playwright
import os

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
SAMPLE = os.path.join(ROOT, 'versions', 'v03_c_win32', 'sample.jpg')
with sync_playwright() as pw:
    b = pw.chromium.launch(
        executable_path=r'C:\Users\Happy\AppData\Local\ms-playwright\chromium-1148\chrome-win\chrome.exe')
    page = b.new_page(viewport={'width': 1280, 'height': 800})
    page.goto('http://127.0.0.1:18119/', wait_until='networkidle')
    page.wait_for_timeout(500)
    page.fill('#pathInput', SAMPLE)
    page.click('text=打开该路径')
    page.wait_for_timeout(1200)
    page.click('.tab:has-text("快速")')
    page.wait_for_timeout(300)
    c = page.query_selector_all('#panel input[type=range]')[1]
    print('before', c.input_value())
    box = c.bounding_box()
    page.mouse.move(box['x'] + box['width'] * 0.5, box['y'] + box['height'] / 2)
    page.mouse.down()
    page.mouse.move(box['x'] + box['width'] * 0.8, box['y'] + box['height'] / 2, steps=6)
    page.mouse.up()
    page.wait_for_timeout(400)
    after = c.input_value()
    print('after drag', after)
    page.keyboard.press('Control+z')
    page.wait_for_timeout(700)
    print('after undo', c.input_value())
    page.keyboard.press('Control+y')
    page.wait_for_timeout(700)
    print('after redo', c.input_value())
    b.close()
