#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Z4OS 开机画面资源生成器

输入：字体 + 屏幕分辨率
输出：
  1) logo_<W>x<H>.ppm   —— 内核启动 logo（P6，<=224 色，全屏尺寸）
  2) splash_assets.h    —— 编译进 z4os-splash 的文字蒙版（4bit 覆盖度 + 1bit 颜色）
  3) splash_<W>x<H>.png —— 供人工预览

所有几何参数都是比例，换分辨率（16:9、1920x1080…）重新生成即可。
"""
import argparse
import os
import struct

from PIL import Image, ImageDraw, ImageFont

BLUE = (0, 120, 255)
WHITE = (255, 255, 255)


def pick_font(path, text, target_w, probe_w, probe_h):
    """二分字号，使 text 宽度约等于 target_w"""
    img = Image.new("L", (probe_w, probe_h))
    d = ImageDraw.Draw(img)
    lo, hi = 8, probe_h * 2
    best = None
    while lo <= hi:
        mid = (lo + hi) // 2
        f = ImageFont.truetype(path, mid)
        bb = d.textbbox((0, 0), text, font=f)
        w = bb[2] - bb[0]
        if w <= target_w:
            best = (mid, f, bb, w)
            lo = mid + 1
        else:
            hi = mid - 1
    return best


def render_masks(font_path, text, W, H, text_ratio, text_y_ratio):
    """返回 (white_cov, blue_cov, bbox)  —— 两张 L 图，非零区域即文字"""
    target_w = W * text_ratio
    size, font, bb_all, text_w = pick_font(font_path, text, target_w, W, H)
    text_h = bb_all[3] - bb_all[1]

    white = Image.new("L", (W, H), 0)
    blue = Image.new("L", (W, H), 0)
    dw, db = ImageDraw.Draw(white), ImageDraw.Draw(blue)

    origin_x = (W - text_w) / 2 - bb_all[0]
    origin_y = H * text_y_ratio - text_h / 2 - bb_all[1]

    for i, ch in enumerate(text):
        px = origin_x + dw.textlength(text[:i], font=font)
        dw.text((px, origin_y), ch, font=font, fill=255)
        if ch == "4":
            db.text((px, origin_y), ch, font=font, fill=255)

    # 计算并集 bbox（白 + 蓝）
    def bbox_of(img):
        return img.getbbox()

    bw, bb_ = bbox_of(white), bbox_of(blue)
    xs = [x for x in (bw[0] if bw else None, bb_[0] if bb_ else None) if x is not None]
    ys = [y for y in (bw[1] if bw else None, bb_[1] if bb_ else None) if y is not None]
    xe = [x for x in (bw[2] if bw else None, bb_[2] if bb_ else None) if x is not None]
    ye = [y for y in (bw[3] if bw else None, bb_[3] if bb_ else None) if y is not None]
    box = (min(xs), min(ys), max(xe), max(ye))

    white = white.crop(box)
    blue = blue.crop(box)
    extra = dict(font_size=size, text_w=text_w, text_h=text_h)
    return white, blue, box, extra


def build_composite(white, blue, box, W, H):
    """合成全屏 RGB（黑底 + 白字 + 蓝 4），对覆盖率做 alpha 混合"""
    img = Image.new("RGB", (W, H), (0, 0, 0))
    px = img.load()
    wpx, bpx = white.load(), blue.load()
    x0, y0 = box[0], box[1]
    for y in range(white.height):
        for x in range(white.width):
            cw = wpx[x, y]
            cb = bpx[x, y]
            if not cw and not cb:
                continue
            # 蓝色优先（4 与白色不重叠）
            col = BLUE if cb else WHITE
            a = (cb if cb else cw) / 255.0
            px[x0 + x, y0 + y] = tuple(int(c * a) for c in col)
    return img


def emit_header(h_path, W, H, box, white, blue):
    bw, bh = white.width, white.height
    wpx, bpx = white.load(), blue.load()
    cov = bytearray((bw * bh + 1) // 2)
    col = bytearray((bw * bh + 7) // 8)
    for y in range(bh):
        for x in range(bw):
            a = max(wpx[x, y], bpx[x, y]) >> 4  # 4bit
            i = y * bw + x
            if i & 1:
                cov[i >> 1] |= a
            else:
                cov[i >> 1] |= a << 4
            if bpx[x, y] >> 4:
                col[i >> 3] |= 1 << (i & 7)

    def arr(data, per_line=20):
        lines = []
        for i in range(0, len(data), per_line):
            lines.append(",".join(str(b) for b in data[i:i + per_line]))
        return ",\n".join(lines)

    with open(h_path, "w", encoding="utf-8") as f:
        f.write("/* 自动生成，勿手改：tools/gen-splash-assets.py */\n")
        f.write(f"/* 设计分辨率 {W}x{H}，文字 bbox {box} */\n")
        f.write("#ifndef SPLASH_ASSETS_H\n#define SPLASH_ASSETS_H\n\n")
        f.write(f"#define SA_W {W}\n#define SA_H {H}\n")
        f.write(f"#define SA_BW {bw}\n#define SA_BH {bh}\n")
        # 归一化几何（相对全屏），运行时按实际分辨率重算位置
        f.write(f"#define SA_NX {box[0] / W:.6f}f\n")
        f.write(f"#define SA_NY {box[1] / H:.6f}f\n")
        f.write(f"#define SA_NW {bw / W:.6f}f\n")
        f.write(f"#define SA_NH {bh / H:.6f}f\n\n")
        f.write(f"static const unsigned char sa_cov[{len(cov)}] = {{\n{arr(cov)}\n}};\n\n")
        f.write(f"static const unsigned char sa_col[{len(col)}] = {{\n{arr(col)}\n}};\n\n")
        f.write("#endif\n")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--font", required=True)
    ap.add_argument("--width", type=int, default=1024)
    ap.add_argument("--height", type=int, default=768)
    ap.add_argument("--text", default="Z4OS")
    ap.add_argument("--text-ratio", type=float, default=0.62)
    ap.add_argument("--text-y", type=float, default=0.44)
    ap.add_argument("--outdir", required=True)
    args = ap.parse_args()

    os.makedirs(args.outdir, exist_ok=True)
    W, H = args.width, args.height

    white, blue, box, extra = render_masks(
        args.font, args.text, W, H, args.text_ratio, args.text_y)

    # 1) 内核 logo：全屏合成图 → 224 色 PPM (P6)
    comp = build_composite(white, blue, box, W, H)
    ppm = comp.quantize(colors=224, method=Image.Quantize.MEDIANCUT).convert("RGB")
    # 内核的 scripts/pnmtologo 只认 ASCII PNM(P3)，二进制 P6 会直接报错
    ppm_path = os.path.join(args.outdir, f"logo_{W}x{H}.ppm")
    px = ppm.load()
    with open(ppm_path, "w", encoding="ascii") as f:
        f.write(f"P3\n{W} {H}\n255\n")
        row = []
        for y in range(H):
            for x in range(W):
                r, g, b = px[x, y]
                row.append(f"{r} {g} {b}")
            f.write(" ".join(row) + "\n")
            row.clear()

    # 2) 蒙版头文件
    h_path = os.path.join(args.outdir, "splash_assets.h")
    emit_header(h_path, W, H, box, white, blue)

    # 3) 预览 PNG
    png_path = os.path.join(args.outdir, f"splash_{W}x{H}.png")
    comp.save(png_path)

    print(f"[splash] {W}x{H}  font={extra['font_size']}  text={extra['text_w']:.0f}x{extra['text_h']:.0f}")
    print(f"[splash] logo  {ppm_path}  {os.path.getsize(ppm_path)} B")
    print(f"[splash] mask  {h_path}  {os.path.getsize(h_path)} B  bbox={box}")
    print(f"[splash] png   {png_path}")


if __name__ == "__main__":
    main()
