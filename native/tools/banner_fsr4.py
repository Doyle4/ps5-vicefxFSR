"""This fork's banner at the top of the README, docs/readme/fsr4/banner.png (1280 x 640), in the look of upstream's
social preview (native/tools/social_preview.py, which it follows line for line): the fork's name, what it adds, and the
real in-game menu of the FSR4 build (native/m3b3/menu_preview.py with -DG6_FSR4_F4=1: ON X3, Multiplier X3, FSR3,
UNLOCK FG 120HZ) over a plain dark frame - no game picture in it.
    python3 native/tools/banner_fsr4.py [out.png]      (WSL / Linux: g++, PIL, numpy, DejaVu fonts)"""
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

import os
import subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(REPO, 'docs', 'readme', 'fsr4', 'banner.png')
MENU_BG, MENU = '/tmp/banner-bg.png', '/tmp/banner-menu-sdr-crop.png'

VERSION = os.environ.get('MVFG_VERSION', 'V0.9')  # the menu's title line, without a TEST label

# 1. a plain dark 4K frame with a soft violet glow where the menu sits, and the main page drawn over it
fy, fx = np.mgrid[0:2160, 0:3840].astype(np.float32)
fg = np.exp(-(((fx - 3070) / 900) ** 2 + ((fy - 1080) / 700) ** 2))
frame = np.stack([8 + 10 * fg, 8 + 4 * fg, 18 + 22 * fg], -1).clip(0, 255).astype(np.uint8)
Image.fromarray(frame).save(MENU_BG)
# the main page of the FSR4 build as a base PS5 player runs it with x3: Mode 40→120 (the x3 layout's first slot),
# Frame gen ON X3, Multiplier X3, FSR3, FSR4-SOLIZ 1080p -> 1440p; row 2 selected. Values by IT_* name, read from the enum
# (as native/tools/readme_pictures.py), so a row added to the menu cannot shift them
import re
_MD = open(os.path.join(REPO, 'native', 'm3b3', 'menu_draw.h'), encoding='utf-8').read()
IT = re.findall(r'^\s*IT_([A-Z0-9_]+)\s*[,=]', _MD[_MD.index('\n    IT_PRESET,'):_MD.index('IT_COUNT')], re.M)
vals = ['0'] * len(IT)
for k, v in dict(MODE=0, F4FG=2, FGMULT=2, GEN=2, OVERLAY=1, BLUR=1, SKIPINTRO=1, WEATHER=1, FOV=2, UPSCALER=2,
                 RENDER=1, LODBIAS=1, ULKEEP=1).items():
    vals[IT.index(k)] = str(v)
subprocess.run(['python3', os.path.join(REPO, 'native', 'm3b3', 'menu_preview.py'), MENU_BG, '/tmp/banner-menu', '2',
                ''.join(vals), '0'], check=True, stdout=subprocess.DEVNULL,
               env=dict(os.environ, MD_DEFS='-DMD_VERSION="%s" -DG6_FSR4_F4=1' % VERSION, MD_F4FG_NOW='1',
                        MD_F5_X3='1', MD_F4FG_MULT='3'))
W, H = 1280, 640
FONTS = '/usr/share/fonts/truetype/dejavu/'
BOLD, REG = FONTS + 'DejaVuSans-Bold.ttf', FONTS + 'DejaVuSans.ttf'
# the FSR4 build's menu is in the Vice City look (menu_draw.h MD_VICE): its hot pink, its border's hot pink middle
# stop, its cyan (upstream's: (255, 47, 214), (150, 90, 255), (46, 230, 255))
MAG, VIO, CYAN = (255, 63, 164), (255, 46, 136), (95, 240, 255)
TITLE_END = (255, 194, 230)  # the menu title's gradient end (white -> pale pink)

# background: night navy with a hot pink glow top-left, cyan bottom-right, hot pink behind the menu
y, x = np.mgrid[0:H, 0:W].astype(np.float32)
bg = np.zeros((H, W, 3), np.float32)
bg[:] = (9, 9, 20)
for (cx, cy, sx, sy, col, k) in [(140, 60, 520, 300, MAG, 0.22), (1180, 640, 560, 330, CYAN, 0.16),
                                 (1010, 320, 330, 330, VIO, 0.20)]:
    g = np.exp(-(((x - cx) / sx) ** 2 + ((y - cy) / sy) ** 2))[..., None]
    bg += g * np.array(col, np.float32) * k
img = Image.fromarray(bg.clip(0, 255).astype(np.uint8)).convert('RGBA')

# the menu: menu_preview.py's crop is the 4K frame's (2440, 432)-(3704, 1744) (its RX/RY/RW/RH with 120 / 80 around);
# the menu's 1024 x 1152 region sits at (120, 80) in it and the panel MD_INSET (34) inside that, with a 46 px corner
# (menu_draw.h MD_W / MD_H / MD_INSET / MD_RAD). Outside the panel only the menu's glow is carried over (the crop minus
# the frame it was drawn on), so it lands on this background without a box around it.
CROP = (2440, 432, 3704, 1744)
SEL = (118, 78, 1146, 1234)  # the menu's region (panel and glow), within the crop
PANEL = (154, 114, 1110, 1198)
crop = np.asarray(Image.open(MENU).convert('RGB').crop(SEL), np.float32)
under = np.asarray(Image.open(MENU_BG).convert('RGB').resize((3840, 2160)).crop(CROP).crop(SEL), np.float32)
panel = Image.new('L', (SEL[2] - SEL[0], SEL[3] - SEL[1]), 0)
ImageDraw.Draw(panel).rounded_rectangle((PANEL[0] - SEL[0] + 1, PANEL[1] - SEL[1] + 1, PANEL[2] - SEL[0] - 1,
                                         PANEL[3] - SEL[1] - 1), 45, fill=255)
mh = 560
mw = round(crop.shape[1] * mh / crop.shape[0])
mx, my = W - mw - 44, (H - mh) // 2


def small(a):
    return np.asarray(Image.fromarray(a.clip(0, 255).astype(np.uint8)).resize((mw, mh), Image.LANCZOS), np.float32)


glow = small(np.clip(crop - under, 0, 255))  # what the menu adds outside the panel (its glow only brightens)
body = small(crop)
pm = np.asarray(panel.resize((mw, mh), Image.LANCZOS), np.float32)[..., None] / 255.0
canvas = np.asarray(img.convert('RGB'), np.float32)
region = canvas[my:my + mh, mx:mx + mw]
canvas[my:my + mh, mx:mx + mw] = (region + glow) * (1 - pm) + body * pm
img = Image.fromarray(canvas.clip(0, 255).astype(np.uint8)).convert('RGBA')

d = ImageDraw.Draw(img)
L = 70


def gradient_text(pos, text, font, top, bottom):
    """text filled with a vertical gradient (the menu title's white -> pink), with a soft glow in MAG"""
    mask = Image.new('L', img.size, 0)
    ImageDraw.Draw(mask).text(pos, text, font=font, fill=255)
    glow = Image.new('RGBA', img.size, MAG + (0,))
    glow.putalpha(mask.filter(ImageFilter.GaussianBlur(14)).point(lambda v: v * 0.55))
    img.alpha_composite(glow)
    x0, y0, x1, y1 = mask.getbbox()
    grad = np.zeros((img.height, img.width, 3), np.float32)
    t = np.clip((np.arange(img.height) - y0) / max(1, y1 - y0), 0, 1)[:, None, None]
    grad[:] = np.array(top, np.float32) * (1 - t) + np.array(bottom, np.float32) * t
    fill = Image.fromarray(grad.astype(np.uint8)).convert('RGBA')
    fill.putalpha(mask)
    img.alpha_composite(fill)


# the name, as large as fits left of the menu
fs = 104
while ImageDraw.Draw(Image.new('L', (8, 8))).textlength('ps5-mvfg-fsr4', font=ImageFont.truetype(BOLD, fs)) > mx - L - 24:
    fs -= 2
gradient_text((L - 4, 58 + (104 - fs) // 2), 'ps5-mvfg-fsr4', ImageFont.truetype(BOLD, fs), (255, 255, 255), TITLE_END)
d.text((L, 196), 'FSR4 + frame generation, GTA VI on base PS5', font=ImageFont.truetype(REG, 28), fill=(226, 230, 242))

# the frame rates, as the menu's status chips
f_stat = ImageFont.truetype(BOLD, 35)
x = L
for i, (txt, col) in enumerate([('1080p → 1440p', CYAN), ('33 → 100 FPS', MAG)]):
    d.ellipse((x, 281, x + 15, 296), fill=col)
    d.text((x + 26, 266), txt, font=f_stat, fill=tuple(min(255, c + 60) for c in col))
    x += 26 + d.textlength(txt, font=f_stat) + 34

# feature pills, as the menu's value pills
f_pill = ImageFont.truetype(BOLD, 21)
pills = [['FSR4-SOLIZ LITE', 'FSR 4.1.2'], ['FSR3 X2 · X3 · X4', 'BASE PS5']]
py = 352
for row in pills:
    x = L
    for txt in row:
        tw = d.textlength(txt, font=f_pill) + 2 * (len(txt) - 1)
        w, h = tw + 52, 46
        glow = Image.new('RGBA', img.size, (0, 0, 0, 0))
        ImageDraw.Draw(glow).rounded_rectangle((x, py, x + w, py + h), h // 2, outline=CYAN + (200,), width=6)
        img.alpha_composite(glow.filter(ImageFilter.GaussianBlur(7)))
        d.rounded_rectangle((x, py, x + w, py + h), h // 2, fill=(18, 38, 58), outline=CYAN, width=2)
        cx = x + 26
        for ch in txt:  # letter spacing 2 px, as the menu's pills
            d.text((cx, py + 10), ch, font=f_pill, fill=(235, 252, 255))
            cx += d.textlength(ch, font=f_pill) + 2
        x += w + 18
    py += h + 18

d.line((L, 492, L + 560, 492), fill=VIO, width=2)
d.text((L, 512), 'github.com/windystrife/ps5-mvfg-fsr4', font=ImageFont.truetype(BOLD, 26), fill=(190, 196, 220))
d.text((L, 552), 'A fork of ps5-mvfg by Swordpdf · L1 + R1 + touchpad', font=ImageFont.truetype(REG, 21),
       fill=(125, 132, 163))

img.convert('RGB').save(OUT, optimize=True)
print('wrote', OUT, img.size)
