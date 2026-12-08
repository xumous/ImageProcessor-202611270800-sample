import urllib.request, time

UA = {'User-Agent': 'Mozilla/5.0', 'Range': 'bytes=0-5242879'}
urls = [
    "https://codeload.github.com/qt/qtbase/tar.gz/refs/tags/v5.14.2",
    "https://mirror.ghproxy.com/https://github.com/qt/qtbase/archive/refs/tags/v5.14.2.tar.gz",
    "https://ghproxy.net/https://github.com/qt/qtbase/archive/refs/tags/v5.14.2.tar.gz",
    "https://registry.npmjs.org/typescript",
    "https://nodejs.org/dist/v20.11.1/node-v20.11.1-win-x64.zip",
    "https://api.adoptium.net/v3/binary/latest/11/ga/windows/x64/jdk/hotspot/normal/eclipse",
    "https://mirrors.aliyun.com/ubuntu/dists/jammy/Release",
    "https://mirrors.huaweicloud.com/ubuntu/dists/jammy/Release",
    "https://mirrors.ustc.edu.cn/ubuntu/dists/jammy/Release",
]
for u in urls:
    try:
        t = time.time();
        r = urllib.request.urlopen(urllib.request.Request(u, headers=UA), timeout=40);
        d = r.read();
        dt = time.time() - t
        print(f"{len(d)}B {dt:5.1f}s {len(d) / 1048576 / max(.01, dt):7.2f}MiB/s {u}")
    except Exception as e:
        print('ERR', e, u)
