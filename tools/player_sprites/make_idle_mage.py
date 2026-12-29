# 魔法使いの待機（16コマ）をスパイン風に作る：呼吸・すその揺れ・杖が少し揺れる・宝石がゆっくり光る
# 入力: work_mage/{front,back,side}.png（prep_mage.py が作る）
# 出力: <out>/idle_{dir}.gif と、3方向を並べた idle_all.gif
# 使い方: python -I make_idle_mage.py [出力フォルダ] [--mask]   （出力の既定は work_mage/preview。--mask は杖の切り出しを確かめる絵だけ）
import sys, os, math
import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mage_rig import Rig

HERE = os.path.dirname(os.path.abspath(__file__))
args = [a for a in sys.argv[1:] if not a.startswith("--")]
OUT = args[0] if args else os.path.join(HERE, "work_mage", "preview")
os.makedirs(OUT, exist_ok=True)
N = 16


def rot_pt(p, c, deg):
    t = math.radians(deg); dx, dy = p[0] - c[0], p[1] - c[1]
    return (c[0] + dx * math.cos(t) - dy * math.sin(t), c[1] + dx * math.sin(t) + dy * math.cos(t))


# 骨の位置（1536 の作業枠）。絵から読んだ値
CFG = {
    "front": dict(waist=(773, 867), hem=1067, neck=(763, 753), head=(773, 620),
                  hand=(587, 847), staff=((507, 540), (630, 1225)), gem=(530, 610),
                  staff_poly=[(470, 470), (602, 470), (604, 690), (645, 740), (660, 1240), (580, 1240), (555, 700), (470, 670)], keep_purple=False,
                  free=((853, 780), (893, 960)), sym=True),
    "back":  dict(waist=(773, 873), hem=1087, neck=(773, 700), head=(760, 567),
                  hand=(967, 827), staff=((1003, 505), (918, 1225)), gem=(1000, 575),
                  staff_poly=[(946, 460), (1075, 460), (1070, 665), (1005, 700), (995, 1240), (900, 1240), (935, 760), (946, 690)], keep_purple=False,
                  free=((653, 793), (607, 940)), sym=True),
    "side":  dict(waist=(787, 967), hem=1140, neck=(813, 833), head=(867, 727),
                  hand=(1093, 767), staff=((1060, 785), (1390, 640)), gem=(1335, 668),
                  staff_poly=[(935, 790), (1000, 735), (1290, 590), (1450, 590), (1450, 730), (1300, 705), (1110, 840), (965, 870)], keep_purple=True,
                  shoulder=(947, 820), free=((760, 860), (640, 893)), sym=False),
}


def build(name, c):
    rig = Rig(Image.open(os.path.join(HERE, "work_mage", name + ".png")).convert("RGBA"), 0.5)
    staff = rig.poly(c["staff_poly"]) & rig.opaque               # 杖と杖を持つ手（横は腕ごと）：杖のまわりを囲む形で切る
    if not c["keep_purple"]:
        robe_edge = rig.blur(rig.purple.astype(np.float32), 9) > 0.08      # 紫から少し広げる＝金の縁取りと輪郭まで（杖の金の輪は離れているので入らない）
        staff &= ~(robe_edge & (rig.Y > (c["hand"][1] - 80) * rig.S))   # 正面・背面：袖とその輪郭は体の側に残す（手のあたりから下だけ。上の杖の頭はフードに近くても杖のまま）
    staff_w = rig.blur(rig.blur(staff.astype(np.float32), 5) > 0.05, 3)   # 杖の重み：少し広げてからぼかす（杖そのものは重み1＝曲がらない）
    robe = rig.blur(((rig.purple | rig.gold) & ~staff).astype(np.float32), 8) * rig.smooth(c["waist"][1] - 10, c["hem"], rig.Y) ** 1.2
    upper = rig.smooth(c["waist"][1] + 30, c["waist"][1] - 80, rig.Y) * (1 - staff_w)
    head = rig.blur((np.hypot(rig.X - c["head"][0] * rig.S, rig.Y - c["head"][1] * rig.S) < 175 * rig.S).astype(np.float32), 20) \
        * rig.smooth(c["neck"][1] + 30, c["neck"][1] - 40, rig.Y) * (1 - staff_w)
    fs, fh = c["free"]                                           # 空いている手（肩→手）
    free = rig.blur(rig.band(fs, fh, 55).astype(np.float32), 10) * (1 - staff_w) * rig.smooth(fs[1] - 10, fh[1], rig.Y)
    hand_up = float(rig.smooth(c["waist"][1] + 30, c["waist"][1] - 80, np.array(c["hand"][1] * rig.S)))   # 杖は手の高さの重みで、曲げずに動かす
    return rig, dict(staff=staff_w, robe=robe, upper=upper, head=head, free=free, hand_up=hand_up)


def frame(rig, w, c, t, k=1.0):
    ph = 2 * math.pi * t
    b = math.sin(ph)
    bob = -3.0 * k * b                                           # 上半身が息で上下
    parts = [
        (w["upper"], rig.move(0, bob)),
        (w["head"], rig.move(0, -1.6 * k * math.sin(ph - 0.7))),  # 頭は少し遅れて
        (w["free"], rig.rot(c["free"][0], (1.8 if not c["sym"] else 1.2) * k * math.sin(ph + 1.6))),
    ]
    # 杖と杖を持つ手は動かさない（大きさも変えない）。腕は体と手の間で少ししなる
    if c["sym"]:                                                  # 正面・背面：すそが左右に振れて、少し広がる
        parts.append((w["robe"], rig.chain(c["waist"], c["waist"][1], lambda d: 1.6 * k * np.sin(ph - 2 * math.pi * d * 0.5))))
        flare = 5.0 * k * (0.5 + 0.5 * math.sin(ph - 1.0))
        sx = np.sign(rig.X - c["waist"][0] * rig.S) * np.clip((rig.Y - c["waist"][1] * rig.S) / ((c["hem"] - c["waist"][1]) * rig.S), 0, 1)
        parts.append((w["robe"], (sx * flare * rig.S, np.zeros_like(rig.Y))))
    else:                                                         # 横：腰からの鎖。下ほど遅れてしなる
        parts.append((w["robe"], rig.chain(c["waist"], c["waist"][1], lambda d: 2.4 * k * np.sin(ph - 2 * math.pi * d * 0.55))))
    gem = c["gem"]
    glow = (gem[0], gem[1], 0.15 + 0.30 * (0.5 + 0.5 * math.sin(ph * 2)))  # 呼吸の倍の速さで、ゆっくり光る
    return rig.render(parts, squash=1.0 + 0.010 * k * b, glow=glow, squash_w=1 - w["staff"], rigid=w["staff"])


if "--mask" in sys.argv:                                         # 杖の切り出しを確かめる絵だけ出す
    outs = []
    for name, c in CFG.items():
        rig, w = build(name, c)
        a = rig.A.copy(); m = w["staff"]
        a[..., 0] = a[..., 0] * (1 - m) + 255 * m; a[..., 1] *= (1 - 0.7 * m); a[..., 2] *= (1 - 0.7 * m)
        bg = Image.new("RGBA", (rig.W, rig.H), (255, 255, 255, 255)); bg.alpha_composite(Image.fromarray(a.clip(0, 255).astype(np.uint8)))
        outs.append(bg.crop((100, 150, 750, 650)))
    can = Image.new("RGB", (650 * 3, 500), "white")
    for i, o in enumerate(outs): can.paste(o.convert("RGB"), (i * 650, 0))
    can.save(os.path.join(OUT, "staff_mask.png")); sys.exit()

crop = (200, 300, 1500, 1300)
tiles = {}
fulls = {}                                                       # シート用（切り抜く前の 1536 のコマ）
for name, c in CFG.items():
    rig, w = build(name, c)
    fr = []
    for i in range(N):
        im = frame(rig, w, c, i / N)
        full = Image.new("RGBA", (1536, 1536)); full.alpha_composite(im.resize((1536, 1536), Image.LANCZOS))
        fr.append(full.crop(crop))
        fulls.setdefault(name, []).append(full)
    tiles[name] = fr
    print(name, "done")

gw, gh = 360, int(360 * (crop[3] - crop[1]) / (crop[2] - crop[0]))
frames = []
for i in range(N):
    can = Image.new("RGB", (gw * 3, gh), (52, 56, 66))
    for j, name in enumerate(["front", "back", "side"]):
        t = tiles[name][i].resize((gw, gh), Image.LANCZOS)
        bg = Image.new("RGBA", t.size, (52, 56, 66, 255)); bg.alpha_composite(t)
        can.paste(bg.convert("RGB"), (j * gw, 0))
    frames.append(can)
frames[0].save(os.path.join(OUT, "idle_all.gif"), save_all=True, append_images=frames[1:], duration=100, loop=0)
big = []
for i in range(N):                                               # 大きく見る用（正面だけ）
    t = tiles["front"][i]
    bg = Image.new("RGBA", t.size, (52, 56, 66, 255)); bg.alpha_composite(t)
    big.append(bg.convert("RGB").resize((650, 500), Image.LANCZOS))
big[0].save(os.path.join(OUT, "idle_front_big.gif"), save_all=True, append_images=big[1:], duration=100, loop=0)
print("saved")

if "--sheet" in sys.argv:                                        # ゲームのシート → work_mage/sheets/player_mage_{向き}_idle.png
    from mage_rig import save_sheet
    sd = os.path.join(HERE, "work_mage", "sheets"); os.makedirs(sd, exist_ok=True)
    for n in fulls: save_sheet(fulls[n], os.path.join(sd, f"player_mage_{n}_idle.png"))
    for n in CFG:                                                # 立ち絵（シートが無い時に使う）＝枠の中央 1024（剣士と同じ）
        Image.open(os.path.join(HERE, "work_mage", n + ".png")).crop((256, 256, 1280, 1280)).save(os.path.join(sd, f"player_mage_{n}.png"))
    f = Image.open(os.path.join(HERE, "work_mage", "front.png")); fig = f.crop(f.getbbox())   # 1枚絵（小さいアイコン・移動先の影）＝剣士の player.png と同じ収め方（1254 四方、下 1243 まで高さ 1233）
    s = 1233 / fig.height; fig = fig.resize((round(fig.width * s), 1233), Image.LANCZOS)
    can = Image.new("RGBA", (1254, 1254)); can.alpha_composite(fig, ((1254 - fig.width) // 2, 1243 - 1233)); can.save(os.path.join(sd, "player_mage.png"))
