# 痛い顔の絵（他のAIが描いた物）から、顔のまわりだけを今の絵（work_mage/{front,side}.png）に貼る
#   1) 背景を抜いて1人を取り出す
#   2) 大きさと位置を、頭（フード・髪）の所が一番重なるように探す（顔の真ん中は描き替えてあるので数えない）
#   3) 顔のまわり（目・眉・口）だけを、ふちをぼかして貼る → work_mage/{front,side}_pain.png
# 使い方: python -I prep_pain.py [--search]   （prep_mage.py のあとに。src_mage/{front,side}_pain.webp を読み、work_mage/ に出す。--search は位置を探し直す＝約9分）
import sys, os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

T = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(T, "src_mage")
OUT = os.path.join(T, "work_mage")
src = open(os.path.join(T, "prep_mage.py"), encoding="utf-8").read().split("front = figures(")[0]
ns = {"__file__": os.path.join(T, "prep_mage.py")}
argv = sys.argv; sys.argv = [sys.argv[0], OUT]; exec(src, ns); sys.argv = argv
remove_bg, figures, biggest = ns["remove_bg"], ns["figures"], ns["biggest"]
sys.path.insert(0, T)
import make_sprites as M

# 合わせる所（頭のまわり）と、貼る所（顔）。1536 の作業枠
CONF = {
    "front": dict(match=(620, 430, 930, 760), face=(676, 582, 874, 702), eye_hole=(700, 600, 850, 695), fit=(0.717, 485.2, 436.9)),
    "side":  dict(match=(740, 560, 1010, 860), face=(822, 690, 975, 848),
                  poly=[(848, 700), (950, 690), (940, 760), (932, 812), (900, 842), (858, 822), (846, 775)], eye_hole=(840, 712, 930, 810), fit=(0.6886, 522.3, 546.2),
                  face_fit=(0.7161, 506.0, 543.6)),                          # 顔だけは あごの線で合わせ直した値（描いた顔が少し小さい）
}


def gray(a):
    return a[..., :3].astype(np.float32).mean(2) * (a[..., 3] > 0) + 255 * (a[..., 3] == 0)


def place(fig, s, ox, oy):
    h, w = fig.shape[:2]
    im = Image.fromarray(fig).resize((max(1, int(round(w * s))), max(1, int(round(h * s)))), Image.LANCZOS)
    can = Image.new("RGBA", (1536, 1536), (0, 0, 0, 0)); can.paste(im, (int(round(ox)), int(round(oy))), im)
    return np.asarray(can)


def align(name, fig, tgt):
    c = CONF[name]
    if "fit" in c and "--search" not in sys.argv:                   # 一度探した値（探し直すときは --search）
        return place(fig, *c["fit"])
    x0, y0, x1, y1 = c["match"]; hx0, hy0, hx1, hy1 = c["eye_hole"]
    tg = gray(tgt)
    wmask = np.zeros((1536, 1536), bool); wmask[y0:y1, x0:x1] = True; wmask[hy0:hy1, hx0:hx1] = False
    ta = tgt[..., 3] > 0
    # 最初の見当：足元と身長
    fh = fig.shape[0]; ys = np.where(ta.any(1))[0]
    s0 = (ys[-1] - ys[0]) / fh
    best = None
    for s in np.arange(s0 * 0.94, s0 * 1.06, s0 * 0.01):
        h, w = fig.shape[:2]
        cols = np.where(fig[..., 3].any(0))[0]
        # 足元を合わせ、左右は頭の所の真ん中で見当
        oy_base = ys[-1] - h * s
        tx = np.where(ta[y0:y1, x0:x1].any(0))[0]
        for dy in range(-40, 41, 8):
            for dx in range(-60, 61, 8):
                ox = (x0 + (tx[0] + tx[-1]) / 2) - w * s / 2 + dx
                pg = gray(place(fig, s, ox, oy_base + dy))
                e = np.abs(pg - tg)[wmask].mean()
                if best is None or e < best[0]: best = (e, s, ox, oy_base + dy)
    e, s, ox, oy = best
    for step in (4, 2, 1):                                           # 細かく詰める
        improved = True
        while improved:
            improved = False
            for ddx, ddy in ((step, 0), (-step, 0), (0, step), (0, -step)):
                pg = gray(place(fig, s, ox + ddx, oy + ddy))
                e2 = np.abs(pg - tg)[wmask].mean()
                if e2 < e: e, ox, oy, improved = e2, ox + ddx, oy + ddy, True
    print(name, "scale", round(s, 4), "offset", round(ox, 1), round(oy, 1), "err", round(e, 2))
    return place(fig, s, ox, oy)


for name in ["front", "side"]:
    tgt = np.asarray(Image.open(os.path.join(T, "work_mage", name + ".png")).convert("RGBA"))
    fig = ns["fill_small_holes"](biggest(figures(remove_bg(os.path.join(SRC, name + "_pain.webp"), lo=225))))
    al = align(name, fig, tgt)
    if "face_fit" in CONF[name]: al = place(fig, *CONF[name]["face_fit"])
    x0, y0, x1, y1 = CONF[name]["face"]
    m = Image.new("L", (1536, 1536), 0)
    if "poly" in CONF[name]: ImageDraw.Draw(m).polygon(CONF[name]["poly"], fill=255)   # 横：耳と首は元の絵のまま
    else: ImageDraw.Draw(m).ellipse((x0, y0, x1, y1), fill=255)
    # 背景抜きで消えた顔の中の白っぽい画素（肌・目の光）を、まわりの色で埋める
    inside = (np.asarray(m) > 0) & (tgt[..., 3] > 0) & (al[..., 3] < 250)
    al = M.inpaint(al.copy(), inside, n=40); al[inside, 3] = 255
    m = np.asarray(m.filter(ImageFilter.GaussianBlur(8))).astype(np.float32)[..., None] / 255.0
    m = m * (al[..., 3:4] > 0)
    out = tgt.astype(np.float32) * (1 - m) + al.astype(np.float32) * m
    out[..., 3] = np.maximum(tgt[..., 3], al[..., 3] * m[..., 0])            # 元の絵の目の白の小さな穴も、貼った所はふさぐ
    Image.fromarray(np.clip(out, 0, 255).astype(np.uint8), "RGBA").save(os.path.join(OUT, name + "_pain.png"))
    # 確認用：元・合わせた絵・貼った後の顔のアップ
    box = (x0 - 60, y0 - 70, x1 + 60, y1 + 50)
    tiles = [Image.fromarray(tgt), Image.fromarray(al), Image.fromarray(np.clip(out, 0, 255).astype(np.uint8))]
    W = (box[2] - box[0]) * 2; H = (box[3] - box[1]) * 2
    can = Image.new("RGB", (W * 3, H), (255, 255, 255))
    for k, t in enumerate(tiles):
        bg = Image.new("RGBA", t.size, (255, 255, 255, 255)); bg.alpha_composite(t.convert("RGBA"))
        can.paste(bg.crop(box).resize((W, H), Image.LANCZOS).convert("RGB"), (k * W, 0))
    can.save(os.path.join(OUT, name + "_pain_check.png"))
print("saved")
