#!/usr/bin/env python3
"""用法: diff.py baseline.png out.png [容差百分比，默认 0]
裁掉上下 HUD 带后逐像素比较；不一致时打印 bbox。"""
import sys
import numpy as np
from PIL import Image

a = Image.open(sys.argv[1]).convert("RGB")
b = Image.open(sys.argv[2]).convert("RGB")
tol = float(sys.argv[3]) if len(sys.argv) > 3 else 0.0

if a.size != b.size:
    print(f"SIZE MISMATCH {a.size} vs {b.size}")
    sys.exit(2)

W, H = a.size
S = H / 720.0
box = (0, int(66 * S), W, H - int(60 * S))
A = np.asarray(a.crop(box), dtype=np.int16)
B = np.asarray(b.crop(box), dtype=np.int16)

mask = np.abs(A - B).max(axis=2) > 0
# 右上角状态栏（时间/电量/WiFi 及其阴影）是动态内容，不参与判定
S2 = A.shape[0] / 768.0
mask[0:int(100 * S2), int(700 * A.shape[1] / 1024.0):] = False
frac = mask.mean() * 100.0
if frac > tol:
    ys, xs = np.nonzero(mask)
    print(f"DIFF {sys.argv[2]}: {frac:.4f}% px, bbox=({xs.min()},{ys.min()})-({xs.max()},{ys.max()})")
    sys.exit(1)
print("OK" if frac == 0 else f"OK ({frac:.4f}% px)")
