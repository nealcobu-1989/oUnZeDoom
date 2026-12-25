# Unified oUnZe homebrew icons (256x256 JPEG) in the style of the UZDoom and Raze icons:
# dark ember background, glowing orange geometric emblem, name below in Cinzel ExtraBold.
import math, sys
from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageChops
S = 4; W = 256 * S
FONT = sys.argv[1]
OUT = sys.argv[2]

def background():
    bg = Image.new('RGB', (W, W), (10, 5, 4))
    d = ImageDraw.Draw(bg)
    cx, cy = W // 2, int(W * 0.40)
    for r in range(int(W * 0.75), 0, -4 * S):
        t = r / (W * 0.75)
        c = (int(10 + 30 * (1 - t) ** 1.6), int(5 + 12 * (1 - t) ** 1.6), int(4 + 6 * (1 - t) ** 1.6))
        d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=c)
    return bg

def poly(cx, cy, r, n, rot=0.0):
    return [(cx + r * math.cos(rot + 2 * math.pi * i / n), cy + r * math.sin(rot + 2 * math.pi * i / n)) for i in range(n)]

def emblem(kind):
    m = Image.new('L', (W, W), 0)
    d = ImageDraw.Draw(m)
    cx, cy, R = W // 2, int(W * 0.40), int(W * 0.27)
    if kind == 'quake':      # downward triangle with a triangular cut and a bar
        d.polygon(poly(cx, cy, R, 3, math.pi / 2), fill=255)
        d.polygon(poly(cx, cy - R * 0.08, R * 0.48, 3, math.pi / 2), fill=0)
        d.rectangle([cx - R * 0.07, cy - R * 0.95, cx + R * 0.07, cy - R * 0.55], fill=255)
    elif kind == 'quake2':   # two stacked chevrons
        for k, off in enumerate((-0.42, 0.18)):
            y = cy + R * off; w = R * 0.95; h = R * 0.55; t = R * 0.26
            d.polygon([(cx - w, y), (cx, y + h), (cx + w, y), (cx + w, y + t), (cx, y + h + t), (cx - w, y + t)], fill=255)
    elif kind == 'hexen2':   # hexagon ring with a hexagon core
        d.polygon(poly(cx, cy, R, 6, math.pi / 6), fill=255)
        d.polygon(poly(cx, cy, R * 0.74, 6, math.pi / 6), fill=0)
        d.polygon(poly(cx, cy, R * 0.40, 6, math.pi / 6), fill=255)
    elif kind == 'rtcw':     # heater shield with an inner outline and a bar
        def shield(s):
            pts = []
            w, top, mid, bot = R * 0.85 * s, cy - R * 0.95 * s, cy + R * 0.05 * s, cy + R * 1.0 * s
            pts += [(cx - w, top), (cx + w, top), (cx + w, mid)]
            for i in range(1, 16):
                a = i / 16 * math.pi / 2
                pts.append((cx + w * math.cos(a), mid + (bot - mid) * math.sin(a)))
            for i in range(15, 0, -1):
                a = i / 16 * math.pi / 2
                pts.append((cx - w * math.cos(a), mid + (bot - mid) * math.sin(a)))
            pts.append((cx - w, mid))
            return pts
        d.polygon(shield(1.0), fill=255)
        d.polygon(shield(0.76), fill=0)
        d.rectangle([cx - R * 0.09, cy - R * 0.55, cx + R * 0.09, cy + R * 0.55], fill=255)
    elif kind == 'halflife': # ring with a gap and a core
        d.ellipse([cx - R, cy - R, cx + R, cy + R], fill=255)
        d.ellipse([cx - R * 0.76, cy - R * 0.76, cx + R * 0.76, cy + R * 0.76], fill=0)
        d.pieslice([cx - R * 1.1, cy - R * 1.1, cx + R * 1.1, cy + R * 1.1], -70, -20, fill=0)
        d.ellipse([cx - R * 0.36, cy - R * 0.36, cx + R * 0.36, cy + R * 0.36], fill=255)
    return m

def render(kind, label, sub=None, subcol=(250, 176, 90)):
    img = background()
    m = emblem(kind)
    glow = m.filter(ImageFilter.GaussianBlur(14 * S))
    glowc = Image.new('RGB', (W, W), (255, 90, 20))
    img = Image.composite(glowc, img, glow.point(lambda v: int(v * 0.85)))
    # vertical gradient fill for the emblem: light amber on top, deep orange at the bottom
    grad = Image.new('RGB', (W, W))
    gd = ImageDraw.Draw(grad)
    for y in range(W):
        t = min(1, max(0, (y - W * 0.12) / (W * 0.58)))
        gd.line([(0, y), (W, y)], fill=(int(255 - 25 * t), int(196 - 120 * t), int(92 - 70 * t)))
    img = Image.composite(grad, img, m)
    d = ImageDraw.Draw(img)
    size = 46 * S if len(label) <= 6 else (40 * S if len(label) <= 8 else 34 * S)
    f = ImageFont.truetype(FONT, size)
    tw = d.textlength(label, font=f)
    y = int(W * 0.74) if not sub else int(W * 0.70)
    d.text(((W - tw) / 2 + 2 * S, y + 3 * S), label, font=f, fill=(0, 0, 0))
    d.text(((W - tw) / 2, y), label, font=f, fill=(243, 222, 196))
    if sub:
        fs = ImageFont.truetype(FONT, 20 * S)
        sw = d.textlength(sub, font=fs)
        d.text(((W - sw) / 2, int(W * 0.87)), sub, font=fs, fill=subcol)
    return img.resize((256, 256), Image.LANCZOS)

icons = {
    'quake': ('quake', 'QUAKE', None),
    'quake2': ('quake2', 'QUAKE II', 'VULKAN'),
    'quake2-gl': ('quake2', 'QUAKE II', 'OPENGL'),
    'hexen2': ('hexen2', 'HEXEN II', None),
    'rtcw': ('rtcw', 'RTCW', None),
    'halflife': ('halflife', 'HALF-LIFE', None),
}
import os
os.makedirs(OUT, exist_ok=True)
for name, (kind, label, sub) in icons.items():
    render(kind, label, sub).save(os.path.join(OUT, name + '.jpg'), quality=92)
