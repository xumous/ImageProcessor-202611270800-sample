# -*- coding: utf-8 -*-
import glob, os

root = r"c:\Users\Happy\Pictures\watermark\ImageProcessor-202611232146-rewrite\versions\v09_kotlin\src\xuvision"
for f in sorted(glob.glob(os.path.join(root, "*.kt"))):
    miss = []
    for i, line in enumerate(open(f, encoding="utf-8"), 1):
        s = line.strip()
        if not s:
            continue
        if s.startswith(("//", "/*", "*", "*/", "package ", "import ")):
            continue
        if "//" in s:
            continue
        miss.append((i, s))
    print(os.path.basename(f), "lines_without_comment=", len(miss))
    for i, s in miss[:15]:
        print("   ", i, s)
