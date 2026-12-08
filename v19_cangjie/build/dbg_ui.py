from playwright.sync_api import sync_playwright

with sync_playwright() as pw:
    b = pw.chromium.launch(
        executable_path=r'C:\Users\Happy\AppData\Local\ms-playwright\chromium-1148\chrome-win\chrome.exe')
    page = b.new_page()
    page.on('console', lambda m: print('CONSOLE', m.type, m.text))
    page.on('pageerror', lambda e: print('PAGEERROR', e))
    page.goto('http://127.0.0.1:18119/', wait_until='networkidle')
    page.wait_for_timeout(1500)
    print('tabs html len', page.eval_on_selector('#tabs', 'el => el.innerHTML.length'))
    print('panel text', page.eval_on_selector('#panel', 'el => el.textContent.slice(0,200)'))
    print('state', page.evaluate('typeof S + " " + Object.keys(S).length + " " + typeof P'))
    b.close()
