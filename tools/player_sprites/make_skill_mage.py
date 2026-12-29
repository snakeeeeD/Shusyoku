# 魔法使いのスキル（16コマ）：杖は立てたまま動かさない。魔力を集めて、下からの風ですそとフードがふわっと持ち上がり、
# 体のまわりに水色の光（魔力の色）、光の粒が立ちのぼり、宝石が光る。8〜11 が一番強い（10 で一拍止まる＝SKL_DUR）
# 使い方: python -I make_skill_mage.py [出力フォルダ] [--dump]   （出力の既定は work_mage/preview。--dump は 0・10 コマ目を1枚ずつ）
import sys, os, math
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

T = os.path.dirname(os.path.abspath(__file__))
_args = [a for a in sys.argv[1:] if not a.startswith("--")]
OUT = _args[0] if _args else os.path.join(T, "work_mage", "preview")
os.makedirs(OUT, exist_ok=True)
sys.path.insert(0, T)

# 待機の設定と、攻撃の宝石の光を借りる
def borrow(fname, stop):
    src = open(os.path.join(T, fname), encoding="utf-8").read().split(stop)[0]
    ns = {"__file__": os.path.join(T, fname)}
    argv = sys.argv; sys.argv = [sys.argv[0]]
    exec(src, ns); sys.argv = argv
    return ns
idle = borrow("make_idle_mage.py", 'if "--mask" in sys.argv:')
atk = borrow("make_attack_mage.py", "def poly_mask(")
CFG, build, gem_light, S, CW = idle["CFG"], idle["build"], atk["gem_light"], atk["S"], atk["CW"]

N = 16
DUR = [0.035, 0.040, 0.045, 0.035, 0.030, 0.030, 0.035, 0.040, 0.050, 0.060, 0.070, 0.060, 0.045, 0.040, 0.035, 0.050]   # Player.cpp の SKL_DUR
K = [0.0, 0.10, 0.20, 0.40, 0.55, 0.70, 0.82, 0.92, 1.0, 1.0, 1.0, 0.95, 0.70, 0.45, 0.20, 0.0]     # 魔力の強さ
SQ = [1.0, 0.985, 0.972, 0.995, 1.012, 1.020, 1.025, 1.028, 1.030, 1.030, 1.030, 1.028, 1.018, 1.008, 1.000, 1.0]   # 縮んでためて→胸を張る
AURA = (120, 225, 255)


def aura(f, k):
    """体のまわりの水色の光（剣士の金の光と同じ作り）"""
    if k <= 0.01: return f
    al = f.getchannel("A").filter(ImageFilter.GaussianBlur(15)).point(lambda v: int(min(255, v * 2.4 * k)))
    g = Image.new("RGBA", f.size, AURA + (0,)); g.putalpha(al)
    o = Image.new("RGBA", f.size, (0, 0, 0, 0)); o.alpha_composite(g); o.alpha_composite(f); return o


MOTES = [(-170, 120, 15, 7), (150, 60, 19, 6), (-120, -40, 13, 5), (180, 170, 22, 8), (-190, 200, 17, 6),
         (120, -20, 20, 7), (-90, 260, 16, 5), (200, -80, 14, 6), (-210, 40, 23, 8), (95, 230, 18, 6), (30, 300, 21, 5)]


def motes(f, i, k, center):
    """立ちのぼる光の粒（丸い粒。剣士のきらめきの十字と見分ける）"""
    if k <= 0.01: return f
    lay = Image.new("RGBA", f.size, (0, 0, 0, 0)); d = ImageDraw.Draw(lay)
    for j, (ox, oy, spd, sz) in enumerate(MOTES):
        x = center[0] + ox * S + 6 * S * math.sin(i * 0.9 + j); y = center[1] + oy * S - spd * S * i
        r = sz * 1.8 * S * (0.6 + 0.4 * k); a = int(255 * min(1.0, k * 1.3))
        d.ellipse([x - r, y - r, x + r, y + r], fill=(200, 245, 255, a))
    o = f.copy(); o.alpha_composite(lay.filter(ImageFilter.GaussianBlur(4))); o.alpha_composite(lay); return o


def frame(name, rig, w, c, i):
    k, sq = K[i], SQ[i]
    ph = i * 0.85
    parts = []
    lift = 1.0 - 0.5 * math.cos(math.pi * min(1.0, k * 1.2))                    # 上へ持ち上がる量（0〜1）
    if c["sym"]:
        # すそ：外へ広がって、下ほど上へ持ち上がる。はためき（波）つき
        dep = np.clip((rig.Y - c["waist"][1] * rig.S) / ((c["hem"] - c["waist"][1]) * rig.S), 0, 1)
        side = np.sign(rig.X - c["waist"][0] * rig.S)
        flap = 0.75 + 0.25 * np.sin(ph - dep * 3.0 + side * 0.8)
        fx = side * dep * 24 * k * flap * rig.S
        fy = -dep * dep * 34 * k * lift * flap * rig.S
        parts.append((w["robe"], (fx, fy)))
        parts.append((w["free"], rig.rot(c["free"][0], (6 if name == "front" else -6) * k)))   # 空いた手が少し外へ開く
    else:
        parts.append((w["robe"], rig.chain(c["waist"], c["waist"][1], lambda d: -14 * k * (0.8 + 0.2 * np.sin(ph - 2 * math.pi * d * 0.6)) * np.clip(d * 2, 0, 1))))
        parts.append((w["free"], rig.rot(c["free"][0], 8 * k)))
    parts.append((w["head"], rig.move(0, -3 * k)))                               # 顔を少し上げる
    f = rig.render(parts, squash=sq, squash_w=1 - w["staff"], rigid=w["staff"])
    f = aura(f, k * 0.9)
    gx, gy = c["gem"]
    f = gem_light(f, (gx * S, gy * S), 0.15 + 0.45 * k, 0.45 if i == 8 else (0.25 if i == 9 else 0.0))   # 攻撃より控えめ（杖の頭が光に埋もれない）
    return motes(f, i, k, (c["waist"][0] * S, c["waist"][1] * S))


res = {}
for name in ["front", "back", "side"]:
    c = CFG[name]
    rig, w = build(name, c)
    res[name] = [frame(name, rig, w, c, i) for i in range(N)]
    print(name, "done")

crop = (int(150 * S), int(80 * S), int(1500 * S), int(1300 * S))
gw = 340; gh = int(gw * (crop[3] - crop[1]) / (crop[2] - crop[0]))
frames = []
for i in range(N):
    can = Image.new("RGB", (gw * 3, gh), (52, 56, 66))
    for j, n in enumerate(["front", "back", "side"]):
        t = res[n][i].crop(crop).resize((gw, gh), Image.LANCZOS)
        bg = Image.new("RGBA", t.size, (52, 56, 66, 255)); bg.alpha_composite(t)
        can.paste(bg.convert("RGB"), (j * gw, 0))
    frames.append(can)
slow = [int(d * 1000 * 3) for d in DUR]
frames[0].save(os.path.join(OUT, "skill_all.gif"), save_all=True, append_images=frames[1:], duration=slow, loop=0)
strip = Image.new("RGB", (gw // 2 * 8, gh // 2 * 6), (52, 56, 66))
for i in range(N):
    for j, n in enumerate(["front", "back", "side"]):
        t = res[n][i].crop(crop).resize((gw // 2, gh // 2), Image.LANCZOS)
        bg = Image.new("RGBA", t.size, (52, 56, 66, 255)); bg.alpha_composite(t)
        strip.paste(bg.convert("RGB"), ((i % 8) * (gw // 2), (j * 2 + i // 8) * (gh // 2)))
strip.save(os.path.join(OUT, "skill_frames.png"))
if "--dump" in sys.argv:
    for n in res:
        for i in (0, 10): res[n][i].save(os.path.join(OUT, f"skill_{n}_{i:02d}.png"))
print("saved")

if "--sheet" in sys.argv:                                        # ゲームのシート → work_mage/sheets/player_mage_{向き}_skill.png
    from mage_rig import save_sheet
    sd = os.path.join(T, "work_mage", "sheets"); os.makedirs(sd, exist_ok=True)
    for n in res: save_sheet(res[n], os.path.join(sd, f"player_mage_{n}_skill.png"))
