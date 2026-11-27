# -*- coding: utf-8 -*-
# screenshot.py —— 用 Playwright 驱动本机 Edge，打开真实页面并截图（作者：徐某）
# 用法: python screenshot.py <url> <输出 png>
import sys
from playwright.sync_api import sync_playwright

url = sys.argv[1] if len(sys.argv) > 1 else "http://127.0.0.1:18080/XuVisionStudio/?demo=1"
out = sys.argv[2] if len(sys.argv) > 2 else "docs/assets/main.png"
edge = r"C:\Program Files (x86)\Microsoft\EdgeCore\157.0.4341.60\msedge.exe"

with sync_playwright() as p:  # 徐某用真实 Chromium 内核，保证截图就是用户看到的界面
    browser = p.chromium.launch(headless=True, executable_path=edge)  # 无头 Edge
    page = browser.new_page(viewport={"width": 1600, "height": 1000}, device_scale_factor=1)  # 桌面视口
    errors = []  # 收集页面错误
    page.on("pageerror", lambda e: errors.append("PAGEERROR: " + str(e)))  # JS 异常
    page.on("console", lambda m: errors.append("CONSOLE " + m.type + ": " + m.text) if m.type in (
        "error", "warning") else None)  # 控制台
    page.goto(url, wait_until="networkidle", timeout=60000)  # 等网络空闲
    page.wait_for_timeout(4000)  # 等演示图解码与首次渲染
    print("THUMBS:", page.evaluate("document.querySelectorAll('.thumb').length"))  # 胶片条数量
    for e in errors[:30]:  # 打印前 30 条
        print(e)
    try:
        page.wait_for_selector(".thumb", timeout=20000)  # 等缩略图
    except Exception as ex:  # 失败也截一张
        print("WAIT_FAIL:", ex)
        page.screenshot(path=out)
        print("SHOT_EMPTY", out)
        browser.close()
        sys.exit(1)
    page.wait_for_timeout(2500)  # 等预览完成
    page.click('#tabs button[data-tab="film"]')  # 切到胶片页演示参数
    page.wait_for_timeout(600)  # 等面板重绘
    try:
        page.click('.stock-card[data-key="filmStock"][data-id="kodak_portra_400"]')  # 选柯达 Portra 400
        page.wait_for_timeout(4500)  # 等服务端重新渲染
    except Exception as ex:  # 卡片缺失也继续截图
        print("FILM_CLICK_FAIL:", ex)
    page.screenshot(path=out)  # 保存
    print("SHOT_OK", out)
    browser.close()  # 关闭
