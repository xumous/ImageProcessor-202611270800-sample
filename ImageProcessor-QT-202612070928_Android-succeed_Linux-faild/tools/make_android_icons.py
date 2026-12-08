import sys
from PIL import Image

src = r"c:\Users\Happy\Pictures\watermark\ImageProcessor-202611302156-kuapingtai1\app.ico"
dst_root = r"c:\Users\Happy\Pictures\watermark\ImageProcessor-202611302156-kuapingtai1\XuVisionStudio\android\res"
sizes = {"mipmap-hdpi": 72, "mipmap-xhdpi": 96, "mipmap-xxhdpi": 144, "mipmap-xxxhdpi": 192}
img = Image.open(src)
img = img.convert("RGBA")
# 选取最大的一帧作为母图
best = None
try:
    n = getattr(img, "n_frames", 1)
    for i in range(n):
        img.seek(i)
        if best is None or img.size[0] * img.size[1] > best.size[0] * best.size[1]:
            best = img.copy()
except Exception:
    best = img
if best is None:
    best = img
import os

for folder, size in sizes.items():
    d = os.path.join(dst_root, folder)
    os.makedirs(d, exist_ok=True)
    best.resize((size, size), Image.LANCZOS).save(os.path.join(d, "ic_launcher.png"))
    print(folder, size, "ok")
