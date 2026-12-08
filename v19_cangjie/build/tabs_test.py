from playwright.sync_api import sync_playwright

with sync_playwright() as pw:
    b = pw.chromium.launch(
        executable_path=r'C:\Users\Happy\AppData\Local\ms-playwright\chromium-1148\chrome-win\chrome.exe',
        args=['--disable-gpu'])
    p = b.new_page(viewport={'width': 1400, 'height': 900})
    errs = []
    p.on('pageerror', lambda e: errs.append(str(e)))
    p.goto('http://127.0.0.1:18119/', wait_until='networkidle')
    p.wait_for_timeout(500)
    tabs = ['导入', '快速', '胶片', '明暗', '颜色', '细节', '特效', '几何', '视觉', '预设']
    for t in tabs:
        p.click('.tab:has-text("%s")' % t)
        p.wait_for_timeout(150)
        print(t, len(p.eval_on_selector('#panel', 'e=>e.textContent')))
    colors = []
    for i in range(8):
        p.select_option('#themeSel', str(i))
        p.wait_for_timeout(120)
        colors.append(p.eval_on_selector('body', 'e=>getComputedStyle(e).backgroundColor'))
    print('themes', colors)
    print('errors', errs)
    b.close()
