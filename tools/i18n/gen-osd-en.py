#!/usr/bin/env python3
"""Generate English KMS-fallback OSD PNGs for z4run (Batch 2B-OSD).
Style matches the existing Chinese assets in frontend/assets/:
  - toast 420x84: radius 20, bg (28,34,49,238), text (234,238,245) 30px centered
  - volume 300x72: radius 14, label 20px, value 15px muted, bar (18..282, y48..55)
Output: frontend/assets/osd-en/{save_ok,load_ok,no_state,save_fail,load_fail,vol_XX}.png
(26 files).  Run from repo root or any cwd; font auto-detected.
"""
import os, sys
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, "frontend", "assets", "osd-en")
FONT_CANDS = ["/data/fonts/ui.ttc", "/data/fonts/ui.ttf",
              os.path.join(ROOT, "frontend", "assets", "fonts", "SourceHanSansLite.ttf"),
              "/usr/share/fonts/dejavu/DejaVuSans.ttf"]
BG = (28, 34, 49, 238); TXT = (234, 238, 245, 255); MUTED = (138, 148, 166, 255)
TRACK = (37, 43, 61, 255); FILL = (196, 92, 240, 255)
TOASTS = {"save_ok": "State saved", "load_ok": "State loaded", "no_state": "No save state",
          "save_fail": "Save failed", "load_fail": "Load failed"}

def font(size):
    for p in FONT_CANDS:
        if os.path.exists(p):
            try: return ImageFont.truetype(p, size)
            except Exception: pass
    raise SystemExit("no usable font found")

def toast(name, text):
    S = 4; W, H = 420, 84
    im = Image.new("RGBA", (W*S, H*S), (0,0,0,0)); d = ImageDraw.Draw(im)
    d.rounded_rectangle([0,0,W*S-1,H*S-1], radius=20*S, fill=BG)
    f = font(30*S)
    d.text((W*S//2, H*S//2), text, font=f, fill=TXT, anchor="mm")
    im.resize((W,H), Image.LANCZOS).save(os.path.join(OUT, name + ".png"), optimize=True)

def volume(v):
    S = 4; W, H = 300, 72
    im = Image.new("RGBA", (W*S, H*S), (0,0,0,0)); d = ImageDraw.Draw(im)
    d.rounded_rectangle([0,0,W*S-1,H*S-1], radius=14*S, fill=BG)
    f1 = font(20*S); f2 = font(15*S)
    d.text((20*S, 11*S), "Volume", font=f1, fill=TXT)
    d.text((280*S, 18*S), "%d%%" % v, font=f2, fill=MUTED, anchor="ra")
    d.rounded_rectangle([18*S, 48*S, 282*S, 56*S], radius=4*S, fill=TRACK)
    if v > 0:
        # same 264px track span as the Chinese assets; keep a min visible width at 5%
        end = 18*S + max(1, int(264*S*v/100.0))
        d.rounded_rectangle([18*S, 48*S, end, 56*S], radius=4*S, fill=FILL)
    im.resize((W,H), Image.LANCZOS).save(os.path.join(OUT, "vol_%02d.png" % v), optimize=True)

def main():
    os.makedirs(OUT, exist_ok=True)
    for n, t in TOASTS.items(): toast(n, t)
    for v in range(0, 101, 5): volume(v)
    print("generated", len(TOASTS) + 21, "English OSD PNGs ->", OUT)

if __name__ == "__main__":
    main()
