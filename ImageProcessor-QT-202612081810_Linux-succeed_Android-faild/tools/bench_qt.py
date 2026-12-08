import urllib.request, time

UA = {'User-Agent': 'Mozilla/5.0', 'Range': 'bytes=0-5242879'}
urls = [
    "https://master.qt.io/archive/qt/5.14/5.14.2/submodules/qtbase-everywhere-src-5.14.2.tar.xz",
    "https://mirrors.kernel.org/qtproject/archive/qt/5.14/5.14.2/submodules/qtbase-everywhere-src-5.14.2.tar.xz",
    "https://qt.mirror.constant.com/archive/qt/5.14/5.14.2/submodules/qtbase-everywhere-src-5.14.2.tar.xz",
    "https://mirrors.ocf.berkeley.edu/qt/archive/qt/5.14/5.14.2/submodules/qtbase-everywhere-src-5.14.2.tar.xz",
    "https://ftp.riken.jp/Linux/Qt/archive/qt/5.14/5.14.2/submodules/qtbase-everywhere-src-5.14.2.tar.xz",
    "https://codeload.github.com/qt/qtbase/tar.gz/refs/tags/v5.14.2",
    "https://mirrors.sjtug.sjtu.edu.cn/qt/archive/qt/5.14/5.14.2/submodules/qtbase-everywhere-src-5.14.2.tar.xz",
]
for u in urls:
    try:
        t = time.time()
        r = urllib.request.urlopen(urllib.request.Request(u, headers=UA), timeout=40)
        d = r.read()
        dt = time.time() - t
        print(f"{len(d) / 1048576:6.2f}MiB {dt:5.1f}s {len(d) / 1048576 / max(.01, dt):7.2f}MiB/s {u}")
    except Exception as e:
        print("ERR", e, u)
