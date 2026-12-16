# 指の操作の絵（カメラのチュートリアル用）：なぞる / ピンチ / 戻すボタン。マウスの絵（make_mouse_icons.py）と同じ色と太さ
# usage: python -I tools/cursors/make_touch_icons.py GameEngine/Assets/UI/Cursor
import sys, os, math
from PIL import Image, ImageDraw, ImageFilter

OUT = sys.argv[1]
os.makedirs(OUT, exist_ok=True)
S = 512
FILL = (250, 240, 215, 255)
OUTL = (40, 22, 14, 255)
GOLD = (245, 195, 60, 255)


def layer(shape_fn, ow=12):
    """shape_fn(draw, color) で形を描き、こげ茶のふちをつけたクリーム色の絵にする"""
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    mask = Image.new("L", (S, S), 0)
    shape_fn(ImageDraw.Draw(mask), 255)
    img.paste(Image.new("RGBA", (S, S), OUTL), (0, 0), mask.filter(ImageFilter.MaxFilter(ow * 2 + 1)))
    img.paste(Image.new("RGBA", (S, S), FILL), (0, 0), mask)
    return img


def capsule(d, x0, y0, x1, y1, r, c):
    """(x0,y0)→(x1,y1) の太さ 2r の棒（両端が丸い）"""
    ang = math.atan2(y1 - y0, x1 - x0)
    px, py = -math.sin(ang) * r, math.cos(ang) * r
    d.polygon([(x0 + px, y0 + py), (x1 + px, y1 + py), (x1 - px, y1 - py), (x0 - px, y0 - py)], fill=c)
    d.ellipse((x0 - r, y0 - r, x0 + r, y0 + r), fill=c)
    d.ellipse((x1 - r, y1 - r, x1 + r, y1 + r), fill=c)


def arrow(d, x, y, dx, dy, s=50, col=GOLD):
    """(x,y) を根元に (dx,dy) の向きへ三角の矢印"""
    l = math.hypot(dx, dy); ux, uy = dx / l, dy / l; px, py = -uy, ux
    pts = [(x + ux * s, y + uy * s), (x + px * s, y + py * s), (x - px * s, y - py * s)]
    d.polygon(pts, fill=col, outline=OUTL, width=8)


def pointing_hand(d, c):          # 人さし指を立てた手（ゲームのカーソルと同じ形を2倍に）
    d.rounded_rectangle((140, 40, 224, 340), radius=42, fill=c)     # 人さし指
    d.rounded_rectangle((120, 252, 400, 488), radius=68, fill=c)    # 手のひら＋曲げた指
    d.rounded_rectangle((44, 280, 168, 372), radius=44, fill=c)     # 親指


def hand_lines(d):
    for x in (210, 280, 340):
        d.line([(x + 20, 280), (x + 20, 372)], fill=OUTL, width=12)


def pan():
    img = layer(pointing_hand)
    d = ImageDraw.Draw(img)
    hand_lines(d)
    d.ellipse((160, 52, 204, 96), fill=GOLD, outline=OUTL, width=8)   # 指先（触れている所）
    cx, cy = 400, 130                                                   # 右上に4方向の矢印
    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        arrow(d, cx + dx * 52, cy + dy * 52, dx, dy, 46)
    return img


def pinch():
    def shape(d, c):
        capsule(d, 250, 330, 330, 120, 40, c)       # 人さし指（右上へ）
        capsule(d, 220, 340, 120, 180, 40, c)       # 親指（左上へ）
        d.rounded_rectangle((150, 290, 400, 490), radius=70, fill=c)   # 手のひら
    img = layer(shape)
    d = ImageDraw.Draw(img)
    for (x, y) in ((330, 120), (120, 180)):          # 指先
        d.ellipse((x - 22, y - 22, x + 22, y + 22), fill=GOLD, outline=OUTL, width=8)
    arrow(d, 392, 66, 1, -1, 62)                     # 広げる向き
    arrow(d, 66, 124, -1, -1, 62)
    return img


def home():
    def shape(d, c):
        d.rounded_rectangle((96, 96, 416, 416), radius=48, fill=c)
    img = layer(shape)
    d = ImageDraw.Draw(img)
    c, a, L, w = 256, 112, 48, 22                    # 四隅のかぎ＋人（戻すボタンと同じ絵）
    for sx, sy in ((1, 1), (-1, 1), (1, -1), (-1, -1)):
        x, y = c + sx * a, c + sy * a
        d.line((x, y, x - sx * L, y), fill=OUTL, width=w)
        d.line((x, y, x, y - sy * L), fill=OUTL, width=w)
    d.ellipse((c - 28, c - 88, c + 28, c - 32), fill=OUTL)
    d.pieslice((c - 56, c - 22, c + 56, c + 90), 180, 360, fill=OUTL)
    d.rectangle((c - 56, c + 34, c + 56, c + 72), fill=OUTL)
    for k, (ax, ay) in enumerate(((-1, -1), (0, -1.3), (1, -1))):     # 押した光（マウスのホイールクリックと同じ）
        x0, y0 = c + ax * 150, 70 + ay * 20
        d.line([(x0, y0), (x0 + ax * 40, y0 + ay * 40)], fill=GOLD, width=22)
    return img


prev = Image.new("RGBA", (3 * 140 + 20, 160), (34, 24, 44, 255))
for i, (name, fn) in enumerate((("touch_pan", pan), ("touch_pinch", pinch), ("touch_home", home))):
    im = fn().resize((128, 128), Image.LANCZOS)
    im.save(os.path.join(OUT, name + ".png"))
    prev.alpha_composite(im, (20 + i * 140, 16))
prev.save(os.path.join(os.path.dirname(os.path.abspath(__file__)), "preview_touch.png"))
print("ok")
