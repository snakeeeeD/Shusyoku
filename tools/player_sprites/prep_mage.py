# 魔法使いの下ごしらえ（prep.py の魔法使い版）：背景を抜き、アニメ作業用の 1536 四方の枠に置く。
# 規格は剣士と同じ：足元 y=1227, 中心 x=768, 立ち姿の身長 ≈797px
#   正面：三面図の左の1人 / 背面：背面の立ち姿 / 横：横の戦闘姿勢
#   大きさ：正面を身長 797 に。背面は正面と同じ身長に。横は「頭の大きさ（フードの上〜あご）」を正面にそろえる
#   中心：杖を除いた体（紫のローブ）の左右の真ん中
# 使い方: python -I prep_mage.py            （出力は work_mage/。src_mage/ の絵を読む）
import sys, os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "work_mage")
os.makedirs(OUT, exist_ok=True)
ns = {"__file__": os.path.join(HERE, "prep.py")}
exec(open(os.path.join(HERE, "prep.py"), encoding="utf-8").read().split("a1 = remove_bg")[0], ns)
remove_bg, figures = ns["remove_bg"], ns["figures"]
CW, FEET, CX, TALL = ns["CW"], ns["FEET"], ns["CX"], ns["TALL"]
SRC = os.path.join(HERE, "src_mage")

def biggest(figs): return max(figs, key=lambda f: f.shape[0] * f.shape[1])

def masks(f):
    a = f.astype(int); r, g, b, al = a[..., 0], a[..., 1], a[..., 2], a[..., 3] > 0
    purple = al & (b > g + 25) & (r > g) & (b < 190)
    skin = al & (r > 232) & (g > 205) & (g < 248) & (b > 190) & (b < 238) & (r > b + 12) & (r < b + 45)   # 肌（白に近い薄いはだ色）
    return purple, skin

def head_h(f):
    """フードの上（絵の上の端）から、あご（上半分にある肌の一番下）までの高さ"""
    purple, skin = masks(f)
    al = f[..., 3] > 0
    top = np.where(al.any(1))[0][0]
    H = f.shape[0]
    upper = skin.copy(); upper[int(H * 0.5):] = False
    hood_cols = np.where(purple[top:top + int(H * 0.15)].any(0))[0] # 頭（紫のフード）の左右の範囲だけ見る（手・杖を数えない）
    upper[:, :hood_cols.min()] = False; upper[:, hood_cols.max() + 1:] = False
    rows = np.where(upper.sum(1) > 6)[0]
    return rows[-1] - top

def body_cx(f):
    purple, _ = masks(f)
    cols = np.where(purple.sum(0) > 30)[0]
    return (cols.min() + cols.max()) / 2

def fill_small_holes(f, r=7):
    """背景抜きで中に開いた小さな穴（目の白など、白に近い色を背景と間違えた所）をふさぐ。
    外とつながっていない透明のうち、細い・小さい物だけ（杖と体のすき間のような広い所は残す）"""
    m = Image.fromarray(np.pad(np.where(f[..., 3] > 0, 255, 0).astype(np.uint8), 1), "L").copy()
    ImageDraw.floodfill(m, (0, 0), 128)                                    # 外の背景
    holes = np.array(m)[1:-1, 1:-1] == 0
    hm = Image.fromarray((holes * 255).astype(np.uint8), "L")
    big = np.asarray(hm.filter(ImageFilter.MinFilter(r)).filter(ImageFilter.MaxFilter(r + 4))) > 0
    out = f.copy(); out[holes & ~big, 3] = 255                             # 色は元の絵のまま残っている
    return out

def place(fig, scale, cx):
    fig = fill_small_holes(fig)
    h, w = fig.shape[:2]
    im = Image.fromarray(fig).resize((int(round(w * scale)), int(round(h * scale))), Image.LANCZOS)
    can = Image.new("RGBA", (CW, CW), (0, 0, 0, 0))
    can.paste(im, (int(round(CX - cx * scale)), FEET - im.size[1]), im)
    return can

front = figures(remove_bg(os.path.join(SRC, "three_views.webp"), lo=225))[0]
back = biggest(figures(remove_bg(os.path.join(SRC, "back_stand.webp"), lo=225)))
side = biggest(figures(remove_bg(os.path.join(SRC, "side_stance.webp"), lo=225)))

sf = TALL / front.shape[0]
sb = TALL / back.shape[0]
hf, hs = head_h(front), head_h(side)
ss = sf * hf / hs
print("scale front", round(sf, 3), "back", round(sb, 3), "side", round(ss, 3), "head front/side", hf, hs)

place(front, sf, body_cx(front)).save(os.path.join(OUT, "front.png"))
place(back, sb, body_cx(back)).save(os.path.join(OUT, "back.png"))
place(side, ss, body_cx(side)).save(os.path.join(OUT, "side.png"))

prev = Image.new("RGBA", (CW * 3, CW), (60, 60, 70, 255))
for i, n in enumerate(["front", "back", "side"]):
    prev.alpha_composite(Image.open(os.path.join(OUT, n + ".png")), (i * CW, 0))
d = ImageDraw.Draw(prev)
for i in range(3):
    d.line([(i * CW + 256, FEET), (i * CW + 1280, FEET)], fill=(255, 80, 80, 255), width=3)          # 足元
    d.line([(i * CW + CX, 200), (i * CW + CX, FEET + 40)], fill=(120, 255, 160, 255), width=2)       # 中心
    d.rectangle([i * CW + 256, 256, i * CW + 1280, 1280], outline=(120, 200, 255, 255), width=3)     # 立ち絵（1024）の範囲
prev.resize((CW, CW // 3)).save(os.path.join(OUT, "work_preview.png"))
print("saved")

# 構えの絵（攻撃用）：正面は頭の大きさ、背面は「フードの上〜足元」を立ち姿にそろえる（杖が頭より上にあるので、フードの紫から測る）
def hood_to_feet(f):
    purple, _ = masks(f)
    return f.shape[0] - np.where(purple.sum(1) > 6)[0][0]

def head_h2(f):
    purple, skin = masks(f)
    top = np.where(purple.sum(1) > 6)[0][0]
    cols = np.where(purple[top:top + 120].any(0))[0]
    sk = skin.copy(); sk[:top] = False; sk[top + 400:] = False; sk[:, :cols.min()] = False; sk[:, cols.max() + 1:] = False
    return np.where(sk.sum(1) > 6)[0][-1] - top

fr = biggest(figures(remove_bg(os.path.join(SRC, "front_ready.webp"), lo=225)))
br = biggest(figures(remove_bg(os.path.join(SRC, "back_ready.webp"), lo=225)))
place(fr, sf * head_h2(front) / head_h2(fr), body_cx(fr)).save(os.path.join(OUT, "front_ready.png"))
place(br, sb * hood_to_feet(back) / hood_to_feet(br), body_cx(br)).save(os.path.join(OUT, "back_ready.png"))
print("saved ready")
