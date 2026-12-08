import urllib.request, urllib.error

UA = "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0 Safari/537.36"
urls = [
    "https://mirrors.tuna.tsinghua.edu.cn/qt/",
    "https://mirrors.tuna.tsinghua.edu.cn/qt/archive/qt/5.14/5.14.2/submodules/qtbase-everywhere-src-5.14.2.tar.xz",
    "https://mirrors.bfsu.edu.cn/qt/archive/qt/5.14/5.14.2/submodules/qtbase-everywhere-src-5.14.2.tar.xz",
    "https://mirrors.nju.edu.cn/qt/archive/qt/5.14/5.14.2/submodules/qtbase-everywhere-src-5.14.2.tar.xz",
    "https://mirrors.sjtug.sjtu.edu.cn/qt/archive/qt/5.14/5.14.2/submodules/qtbase-everywhere-src-5.14.2.tar.xz",
    "https://mirrors.ustc.edu.cn/qtproject/archive/qt/5.14/5.14.2/submodules/qtbase-everywhere-src-5.14.2.tar.xz",
    "https://mirrors.cloud.tencent.com/qt/archive/qt/5.14/5.14.2/submodules/qtbase-everywhere-src-5.14.2.tar.xz",
    "https://codeload.github.com/qt/qtbase/tar.gz/refs/tags/v5.14.2",
    "https://cdn.jsdelivr.net/gh/qt/qtbase@v5.14.2/README.md",
    "https://master.qt.io/archive/qt/5.14/5.14.2/submodules/qtbase-everywhere-src-5.14.2.tar.xz",
]
for u in urls:
    try:
        req = urllib.request.Request(u, headers={"User-Agent": UA, "Accept": "*/*"})
        r = urllib.request.urlopen(req, timeout=30)
        print("OK", r.status, r.headers.get("Content-Length"), u)
        r.close()
    except Exception as e:
        print("ERR", type(e).__name__, e, u)
