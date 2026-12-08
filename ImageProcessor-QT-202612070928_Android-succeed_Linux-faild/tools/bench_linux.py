import urllib.request, time

UA = {'User-Agent': 'Mozilla/5.0', 'Range': 'bytes=0-5242879'}
urls = [
    "https://more.musl.cc/11.2.1/x86_64-linux-musl/x86_64-linux-musl-cross.tgz",
    "https://toolchains.bootlin.com/downloads/releases/toolchains/x86-64/tarballs/x86-64--glibc--stable-2024.02-1.tar.xz",
    "https://cdimage.ubuntu.com/ubuntu-base/releases/22.04/release/ubuntu-base-22.04.5-base-amd64.tar.gz",
    "http://archive.ubuntu.com/ubuntu/pool/main/libx/libx11/libx11-dev_1.7.5-1build1_amd64.deb",
    "https://mirrors.ustc.edu.cn/ubuntu/pool/main/libx/libx11/libx11-dev_1.7.5-1build1_amd64.deb",
]
for u in urls:
    try:
        t = time.time()
        r = urllib.request.urlopen(urllib.request.Request(u, headers=UA), timeout=40)
        d = r.read()
        dt = time.time() - t
        print(f"{len(d)}B {dt:5.1f}s {len(d) / 1048576 / max(.01, dt):7.2f}MiB/s {u}")
    except Exception as e:
        print("ERR", e, u)
