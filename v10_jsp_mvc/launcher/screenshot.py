# -*- coding: utf-8 -*-
# screenshot.py —— 用 Playwright + 本机 Edge 打开真实浏览器，等演示图与渲染完成后截图（作者：徐某）
import sys
from playwright.sync_api import sync_playwright

url = sys.argv[1] if len(sys.argv) > 1 else "http://127.0.0.1:18080/XuVisionStudio/?demo=1"
out = sys.argv[2] if len(sys.argv) > 2 else "docs/assets/main.png"
edge = r"C:\Program Files (x86)\Microsoft\EdgeCore\157.0.4341.60\msedge.exe"

with sync_playwright() as p:
    browser = p.chromium.launch(headless=True, executable_path=edge)
    page = browser.new_page(viewport={"width": 1600, "height": 1000}, device_scale_factor=1)
    errors = []
    page.on("pageerror", lambda e: errors.append("PAGEERROR: " + str(e)))
    page.on("console",
            lambda m: errors.append("CONSOLE " + m.type + ": " + m.text) if m.type in ("error", "warning") else None)
    page.goto(url, wait_until="networkidle", timeout=60000)
    page.wait_for_timeout(4000)
    print("THUMBS:", page.evaluate("document.querySelectorAll('.thumb').length"))
    for e in errors[:30]:
        print(e)
    try:
        page.wait_for_selector(".thumb", timeout=20000)
    except Exception as ex:
        print("WAIT_FAIL:", ex)
        page.screenshot(path=out)
        print("SHOT_EMPTY", out)
        browser.close()
        sys.exit(1)
    page.wait_for_timeout(2500)
    page.click('#tabs button[data-tab="film"]')
    page.wait_for_timeout(800)
    page.screenshot(path=out)
    print("SHOT_OK", out)
    browser.close()
