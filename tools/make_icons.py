"""Draws the LiveArea pictures (icon, background, start button) for the Vita.
The Vita wants 8-bit palette PNGs, so every picture is converted at the end.
Run:  python3 tools/make_icons.py   (needs Pillow)"""
from PIL import Image, ImageDraw, ImageFont
import math, os

OUT = os.path.join(os.path.dirname(__file__), "..", "sce_sys")

def sky(w, h, top, bottom):
    img = Image.new("RGB", (w, h))
    d = ImageDraw.Draw(img)
    for y in range(h):
        t = y / (h - 1)
        d.line([(0, y), (w, y)], fill=tuple(int(a + (b - a) * t) for a, b in zip(top, bottom)))
    return img

def hills(d, w, h, base, amp, col, seed):
    pts = [(0, h)]
    for x in range(0, w + 8, 8):
        y = base - amp * (0.5 + 0.3 * math.sin(x / w * 7 + seed) + 0.2 * math.sin(x / w * 17 + seed * 3))
        pts.append((x, y))
    pts.append((w, h))
    d.polygon(pts, fill=col)

def plane(d, cx, cy, s, body=(245, 245, 250), stripe=(40, 120, 220)):
    # simple side view of an airliner, facing right
    L = 60 * s
    d.polygon([(cx - L * 0.5, cy - 3 * s), (cx + L * 0.38, cy - 4 * s), (cx + L * 0.5, cy), (cx + L * 0.38, cy + 4 * s),
               (cx - L * 0.42, cy + 3 * s)], fill=body)
    d.polygon([(cx - L * 0.5, cy - 3 * s), (cx - L * 0.44, cy - 16 * s), (cx - L * 0.36, cy - 16 * s), (cx - L * 0.28, cy - 3 * s)], fill=stripe)
    d.polygon([(cx - L * 0.05, cy + 1 * s), (cx + L * 0.12, cy + 1 * s), (cx - L * 0.12, cy + 6 * s), (cx - L * 0.2, cy + 6 * s)], fill=(200, 205, 215))
    d.rectangle([cx - L * 0.4, cy - 0.6 * s, cx + L * 0.4, cy + 0.6 * s], fill=stripe)
    for i in range(10):
        x = cx - L * 0.3 + i * L * 0.06
        d.ellipse([x - 0.9 * s, cy - 2.4 * s, x + 0.9 * s, cy - 0.9 * s], fill=(60, 80, 110))
    d.polygon([(cx + L * 0.4, cy - 3.2 * s), (cx + L * 0.46, cy - 2 * s), (cx + L * 0.4, cy - 1.6 * s)], fill=(60, 80, 110))

def font(size):
    for f in ["/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", "/usr/share/fonts/dejavu/DejaVuSans-Bold.ttf"]:
        if os.path.exists(f):
            return ImageFont.truetype(f, size)
    return ImageFont.load_default()

def save(img, path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    img.convert("RGB").quantize(colors=255, method=Image.Quantize.MEDIANCUT).save(path, optimize=True)

# icon 128x128
ic = sky(128, 128, (40, 110, 200), (255, 190, 120))
d = ImageDraw.Draw(ic)
d.ellipse([84, 60, 112, 88], fill=(255, 235, 170))
hills(d, 128, 128, 118, 30, (60, 120, 80), 1.0)
d.rectangle([0, 116, 128, 128], fill=(40, 90, 150))
plane(d, 62, 52, 1.6)
d.text((64, 104), "FS2D", font=font(24), fill=(255, 255, 255), anchor="mm", stroke_width=2, stroke_fill=(20, 40, 70))
save(ic, os.path.join(OUT, "icon0.png"))

# LiveArea background 840x500
bg = sky(840, 500, (25, 80, 170), (250, 175, 120))
d = ImageDraw.Draw(bg)
d.ellipse([600, 250, 700, 350], fill=(255, 230, 170))
for (x, y, r) in [(120, 120, 40), (180, 110, 50), (240, 125, 35), (520, 80, 30), (570, 70, 40)]:
    d.ellipse([x - r * 1.6, y - r, x + r * 1.6, y + r], fill=(250, 250, 255))
hills(d, 840, 500, 420, 120, (110, 130, 160), 2.0)
hills(d, 840, 500, 455, 80, (60, 120, 80), 4.0)
d.rectangle([0, 470, 840, 500], fill=(40, 90, 150))
plane(d, 360, 220, 5.0)
d.text((420, 60), "FS2D  OPEN SKIES", font=font(48), fill=(255, 255, 255), anchor="mm", stroke_width=3, stroke_fill=(20, 40, 70))
save(bg, os.path.join(OUT, "livearea/contents/bg.png"))

# start button 280x158
st = sky(280, 158, (30, 90, 180), (255, 185, 120))
d = ImageDraw.Draw(st)
hills(d, 280, 158, 145, 30, (60, 120, 80), 3.0)
plane(d, 140, 60, 2.6)
d.text((140, 128), "FLY", font=font(30), fill=(255, 255, 255), anchor="mm", stroke_width=2, stroke_fill=(20, 40, 70))
save(st, os.path.join(OUT, "livearea/contents/startup.png"))
print("done")
