# -*- coding: utf-8 -*-
# verify_ui.py —— 用 Playwright 驱动 Edge 逐个页签检查控件与渲染（作者：徐某）
import sys
from playwright.sync_api import sync_playwright

edge = r"C:\Program Files (x86)\Microsoft\EdgeCore\157.0.4341.60\msedge.exe"
tabs = ["import", "quick", "film", "tone", "color", "detail", "effects", "geometry", "cv", "presets"]

with sync_playwright() as p:
    b = p.chromium.launch(headless=True, executable_path=edge)
    page = b.new_page(viewport={"width": 1600, "height": 1000})
    errs = []
    page.on("pageerror", lambda e: errs.append("PAGEERROR: " + str(e)))
    page.on("console", lambda m: errs.append("CONSOLE " + m.type + ": " + m.text) if m.type == "error" else None)
    page.goto("http://127.0.0.1:18080/XuVisionStudio/?demo=1", wait_until="networkidle", timeout=60000)
    page.wait_for_selector(".thumb", timeout=45000)
    page.wait_for_timeout(2000)
    for t in tabs:
        page.click('#tabs button[data-tab="' + t + '"]')
        page.wait_for_timeout(200)
        rows = page.evaluate("document.querySelectorAll('#panel-" + t + " .row').length")
        checks = page.evaluate("document.querySelectorAll('#panel-" + t + " .check-line').length")
        stocks = page.evaluate("document.querySelectorAll('#panel-" + t + " .stock-card').length")
        print("TAB", t, "rows=", rows, "checks=", checks, "stocks=", stocks)
    page.click('#tabs button[data-tab="quick"]')
    page.evaluate("""() => {
      const r = document.querySelector('#panel-quick input[type=range]');
      r.value = String(Number(r.value) + 0.5);
      r.dispatchEvent(new Event('input', {bubbles:true}));
    }""")
    page.wait_for_timeout(3500)
    status = page.evaluate("document.querySelector('#st-time').textContent")
    print("RENDER_STATUS", status)
    page.click('#btn-undo')
    page.wait_for_timeout(1200)
    print("UNDO_OK", page.evaluate("document.querySelector('#btn-redo').disabled === false"))
    print("ERRORS", errs[:20])
    b.close()
