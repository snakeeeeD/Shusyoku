# 魔法使いの被弾（16コマ）：一瞬で後ろへのけぞり、左右に揺れながら戻る（剣士と同じ HURT_DUR）
#   正面・横は最初の数コマだけ痛い顔（＞＜）。顔は他のAIに描いてもらった絵を prep_pain で貼った物（work_mage/{front,side}_pain.png）
#   杖は回す・ずらすだけ（大きさは変えない）。体と一緒にはね上がって、少し傾く
# 使い方: python -I make_hurt_mage.py [出力フォルダ] [--dump] [--pain=痛い顔のフォルダ]   （出力の既定は work_mage/preview。痛い顔の既定は work_mage）
import sys, os, math
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

T = os.path.dirname(os.path.abspath(__file__))
_args = [a for a in sys.argv[1:] if not a.startswith("--")]
OUT = _args[0] if _args else os.path.join(T, "work_mage", "preview")
os.makedirs(OUT, exist_ok=True)
sys.path.insert(0, T)
PAIN_DIR = next((a.split("=", 1)[1] for a in sys.argv if a.startswith("--pain=")), os.path.join(T, "work_mage"))


def borrow(fname, stop):
    src = open(os.path.join(T, fname), encoding="utf-8").read().split(stop)[0]
    ns = {"__file__": os.path.join(T, fname)}
    argv = sys.argv; sys.argv = [sys.argv[0]]
    exec(src, ns); sys.argv = argv
    return ns
idle = borrow("make_idle_mage.py", 'if "--mask" in sys.argv:')
CFG, build = idle["CFG"], idle["build"]
atk = borrow("make_attack_mage.py", "def poly_mask(")
Piece = atk["Piece"]
S = 0.5
N = 16
DUR = [0.025, 0.030, 0.035, 0.040, 0.040, 0.040, 0.035, 0.035, 0.035, 0.035, 0.035, 0.035, 0.035, 0.040, 0.050, 0.080]   # Player.cpp の HURT_DUR
P = [1.0, 0.92, 0.78, 0.62, 0.48, 0.36, 0.26, 0.18, 0.12, 0.08, 0.05, 0.03, 0.015, 0.0, 0.0, 0.0]   # 当たった強さ（すぐ弱まる）
WOB = [math.cos(i * 1.9) for i in range(N)]                                                          # 左右の揺れ
SQ = [0.92, 0.95, 0.98, 1.0, 1.01, 1.01, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0]
PAIN = 6                                                                                             # 痛い顔のコマ数

def rot_vec(p, c, deg):
    """見た目の時計回り deg（rig.rot と同じ向き）に回した点"""
    t = math.radians(deg); dx, dy = p[0] - c[0], p[1] - c[1]
    return (c[0] + dx * math.cos(t) - dy * math.sin(t), c[1] + dx * math.sin(t) + dy * math.cos(t))


def make_pieces(name, c, img):
    """横：手から先（手と杖）を別の部品にする。袖は肩→手で曲げる（攻撃と同じ作り）"""
    tip = [(1290, 690), (1350, 690), (1365, 750), (1300, 745)]
    cuff = 1062
    unit = lambda r: (r.poly(c["staff_poly"]) | r.poly(tip)) & (r.X >= cuff * S)
    sleeve = lambda r: (r.blur(r.poly(c["staff_poly"]).astype(np.float32), 8) > 0.02) & (r.X < cuff * S)   # 袖の輪郭まで少し広く（はね上げた時に輪郭が残らない）
    return Piece(img, unit, c["shoulder"], c["gem"], arm=(sleeve, c["shoulder"], c["hand"]), grow=6)


def frame(name, pc, w, c, i, rig=None, A=None):
    p, wb = P[i], WOB[i]
    pp, wp = P[max(0, i - 1)], WOB[max(0, i - 1)]                          # 1コマ遅れ（頭・すそ）
    if c["sym"]:
        # 正面・背面：杖と杖を持つ手は止めたまま（待機と同じ作り）。体だけがはね飛んで揺れる
        rig.A = A
        up = -22 * p if name == "front" else 20 * p                       # 正面は後ろ（上）へ、背面は前（下）へはね飛ぶ
        lean = 7.0 * p * wb
        dep = np.clip((rig.Y - c["waist"][1] * S) / ((c["hem"] - c["waist"][1]) * S), 0, 1)
        side = np.sign(rig.X - c["waist"][0] * S)
        parts = [
            (w["upper"], rig.rot(c["waist"], lean)),
            (w["upper"], rig.move(0, up)),
            (w["head"], rig.rot(c["neck"], 4.0 * pp * wp)),
            (w["free"], rig.rot(c["free"][0], (9 if name == "front" else -9) * p)),   # 空いた手が外へ投げ出される
            (w["robe"], (side * dep * 14 * pp * S, -dep * 10 * pp * S)),             # すそが遅れて広がる
        ]
        return rig.render(parts, squash=SQ[i], squash_w=1 - w["staff"], rigid=w["staff"])
    p, wb = P[i], WOB[i]
    back = -22 * p                                                          # 後ろへ押される（全体）
    lean = -10.0 * p * (0.7 + 0.3 * wb)                                     # 上半身がのけぞる
    arm = -6 * p * (0.7 + 0.3 * wb)                                         # 杖を持つ腕がはね上がる（肩から）
    upper = lambda b: b.smooth(c["waist"][1] + 30, c["waist"][1] - 80, b.Y)   # 腕も含めた上半身（待機の upper は横では腕を外しているので使わない）
    parts = [
        (upper, lambda b: b.rot(c["waist"], lean)),
        (w["head"], lambda b: b.rot(c["neck"], -5.0 * pp)),
        (w["free"], lambda b: b.rot(c["free"][0], 10 * p)),
        (w["robe"], lambda b: b.chain(c["waist"], c["waist"][1], lambda d: 10 * pp * np.clip(d * 2, 0, 1))),
    ]
    sh = rot_vec(c["shoulder"], c["waist"], lean)
    hand0 = rot_vec(c["hand"], c["waist"], lean)
    hand = rot_vec((c["hand"][0] + sh[0] - c["shoulder"][0], c["hand"][1] + sh[1] - c["shoulder"][1]), sh, arm)
    # 部品の手の位置：袖は (ux, uy) だけ動く。体の傾きの分は sh_follow で足される
    ux, uy = hand[0] - hand0[0], hand[1] - hand0[1]
    follow = (hand0[0] - c["hand"][0], hand0[1] - c["hand"][1])
    f = pc.frame(parts=parts, squash=SQ[i], ua=-(arm + lean), ux=ux, uy=uy, sh_follow=follow)
    o = Image.new("RGBA", f.size, (0, 0, 0, 0)); o.alpha_composite(f, (int(round(back * S)), 0)) if back >= 0 else o.paste(f.crop((int(round(-back * S)), 0, f.width, f.height)), (0, 0))
    return o                                                                # 押される分は、できた絵ごと横へずらす（袖と手が離れない）


res = {}
for name in ["front", "back", "side"]:
    c = CFG[name]
    rig, w = build(name, c)
    base = Image.open(os.path.join(T, "work_mage", name + ".png")).convert("RGBA")
    pain = base
    pp_path = os.path.join(PAIN_DIR, name + "_pain.png")                    # 痛い顔の絵（prep_pain で作る）。無ければ顔は変えない
    if os.path.exists(pp_path): pain = Image.open(pp_path).convert("RGBA")
    if c["sym"]:
        A_norm = rig.A.copy()
        A_pain = np.asarray(pain.resize((rig.W, rig.H), Image.LANCZOS)).astype(np.float32)
        res[name] = [frame(name, None, w, c, i, rig, A_pain if i < PAIN else A_norm) for i in range(N)]
    else:
        pc_pain, pc_norm = make_pieces(name, c, pain), make_pieces(name, c, base)
        res[name] = [frame(name, pc_pain if i < PAIN else pc_norm, w, c, i) for i in range(N)]
    print(name, "done")

CW = int(1536 * S)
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
frames[0].save(os.path.join(OUT, "hurt_all.gif"), save_all=True, append_images=frames[1:], duration=slow, loop=0)
strip = Image.new("RGB", (gw // 2 * 8, gh // 2 * 6), (52, 56, 66))
for i in range(N):
    for j, n in enumerate(["front", "back", "side"]):
        t = res[n][i].crop(crop).resize((gw // 2, gh // 2), Image.LANCZOS)
        bg = Image.new("RGBA", t.size, (52, 56, 66, 255)); bg.alpha_composite(t)
        strip.paste(bg.convert("RGB"), ((i % 8) * (gw // 2), (j * 2 + i // 8) * (gh // 2)))
strip.save(os.path.join(OUT, "hurt_frames.png"))
if "--dump" in sys.argv:
    for n in res:
        for i in (0, 1, 3): res[n][i].save(os.path.join(OUT, f"hurt_{n}_{i:02d}.png"))
print("saved")

if "--sheet" in sys.argv:                                        # ゲームのシート → work_mage/sheets/player_mage_{向き}_hurt.png
    from mage_rig import save_sheet
    sd = os.path.join(T, "work_mage", "sheets"); os.makedirs(sd, exist_ok=True)
    for n in res: save_sheet(res[n], os.path.join(sd, f"player_mage_{n}_hurt.png"))
