# 魔法使いの攻撃（16コマ）。コマの並びは剣士と同じ（0〜6 構え・6で止まる／7〜8 ため／9 放つ（ヒットストップ中に見える）／10〜12 余韻／13〜15 戻る）
#   体はスパイン風に曲げる（mage_rig）。杖と杖を持つ腕は「1つの固い部品」：回す・ずらすだけで、大きさは変えない
#   正面・背面：構えの絵（杖を掲げる）→ ためて少し下げる → 突き上げて宝石が光る → 外へ回しながら下ろして立ち姿へ
#   横：戦闘姿勢のまま、杖を肩から引いて構える → 前へ突き出して宝石が光る → 戻る
# 使い方: python -I make_attack_mage.py [出力フォルダ] [--mask] [--dump]   （出力の既定は work_mage/preview。--mask は切り出しの確認、--dump は 6・9・13 コマ目を1枚ずつ）
import sys, os, math
import numpy as np
from PIL import Image, ImageDraw

T = os.path.dirname(os.path.abspath(__file__))
_args = [a for a in sys.argv[1:] if not a.startswith("--")]
OUT = _args[0] if _args else os.path.join(T, "work_mage", "preview")
os.makedirs(OUT, exist_ok=True)
sys.path.insert(0, T)
from mage_rig import Rig
import make_sprites as M

S = 0.5
CW = int(1536 * S)
N = 16
DUR = [0.030, 0.035, 0.040, 0.045, 0.050, 0.060, 0.070, 0.025, 0.020, 0.020, 0.025, 0.040, 0.060, 0.050, 0.045, 0.060]   # Player.cpp の ATK_DUR

# 待機の設定（骨の位置・杖の切り出し）をそのまま使う
src = open(os.path.join(T, "make_idle_mage.py"), encoding="utf-8").read().split('if "--mask" in sys.argv:')[0]
idle_ns = {"__file__": os.path.join(T, "make_idle_mage.py")}
_argv = sys.argv; sys.argv = [sys.argv[0]]
exec(src, idle_ns)
sys.argv = _argv
CFG, build = idle_ns["CFG"], idle_ns["build"]

# 構えの絵の「杖＋腕」の形（1536 の作業枠）。shoulder＝回す軸、hole_y＝これより下で腕が体に重なる（穴を埋める）
READY = {
    "front": dict(img="front_ready", shoulder=(670, 700), hole_y=600, gem=(760, 205),
                  staff=((480, 718), (752, 252)),
                  head=[(688, 190), (700, 140), (760, 116), (832, 138), (852, 200), (842, 262), (790, 272), (745, 262), (705, 282)],
                  arm=[(598, 392), (700, 384), (697, 470), (694, 560), (705, 640), (712, 700), (680, 722), (630, 700), (605, 610), (598, 500)]),
    "back": dict(img="back_ready", shoulder=(895, 690), hole_y=620, gem=(840, 205),
                 staff=((852, 250), (1082, 788)),
                 head=[(745, 150), (790, 105), (870, 92), (945, 150), (935, 250), (914, 335), (880, 335), (850, 272), (790, 268), (748, 240)],
                 arm=[(905, 405), (968, 398), (992, 430), (982, 500), (962, 560), (948, 620), (928, 690), (880, 712), (862, 650), (868, 560), (882, 480)]),
}


def rot_pt(p, c, a):
    """PIL と同じ向き（a>0 で見た目の反時計回り）に回した点"""
    t = math.radians(a); dx, dy = p[0] - c[0], p[1] - c[1]
    return (c[0] + dx * math.cos(t) + dy * math.sin(t), c[1] - dx * math.sin(t) + dy * math.cos(t))


class Piece:
    """1枚の絵を「体（スパイン風に曲げる）」と「杖＋腕（固い部品）」に分ける"""
    def __init__(self, img, unit_mask_fn, shoulder, gem, hole_y=None, hole_x=None, arm=None, grow=2):
        """arm＝(腕の形の関数, 肩, 手)。あると、袖は肩→手で曲がってついていき、固い部品は手を軸に回る（横向き用）"""
        a = np.asarray(img.resize((CW, CW), Image.LANCZOS)).copy()
        self.rig0 = Rig(img, S)
        unit = unit_mask_fn(self.rig0) & (a[..., 3] > 0)
        unit = M.dil(unit, grow) & (a[..., 3] > 0)                        # ふちの薄い画素まで取る（元の場所に輪郭が残らない）
        Yg, Xg = self.rig0.Y, self.rig0.X
        hole = np.zeros_like(unit)
        if hole_y is not None: hole |= unit & (Yg >= hole_y * S)
        if hole_x is not None: hole |= unit & (Xg <= hole_x * S)
        body = a.copy(); body[unit & ~hole] = 0
        body = M.inpaint(body, hole, n=60)
        self.UNIT = Image.fromarray(np.where(unit[..., None], a, 0).astype(np.uint8), "RGBA")
        self.body = Rig(Image.fromarray(body, "RGBA").resize((1536, 1536), Image.LANCZOS), S)
        self.body.A[self.body.A[..., 3] < 10] = 0                              # 拡大縮小で出るごく薄い画素を消す
        self.SH = (shoulder[0] * S, shoulder[1] * S); self.GEM = (gem[0] * S, gem[1] * S)
        self.unit_mask = unit
        self.arm = None
        if arm is not None:
            fn, ash, hand = arm
            b = self.body
            x0, y0 = ash[0] * S, ash[1] * S; x1, y1 = hand[0] * S, hand[1] * S
            L2 = (x1 - x0) ** 2 + (y1 - y0) ** 2
            t = np.clip(((b.X - x0) * (x1 - x0) + (b.Y - y0) * (y1 - y0)) / L2, 0, 1)
            w = b.blur(fn(b).astype(np.float32), 6) * (t * t * (3 - 2 * t))      # 肩0 → 手1 へなめらかに
            self.arm = w
            self.SH = (x1, y1)                                                    # 固い部品は手を軸に回る

    def frame(self, parts=(), squash=1.0, ua=0.0, ux=0.0, uy=0.0, sh_follow=None, ghost=None, flash=0.0, burst=0.0):
        """parts＝体の動き（rig の骨）。ua/ux/uy＝杖＋腕の回転とずれ。sh_follow＝肩が体と一緒に動いた量"""
        b = self.body
        plist = [(w(b) if callable(w) else w, m(b)) for w, m in parts]
        if self.arm is not None:
            plist.append((self.arm, b.move(ux, uy)))                              # 袖：手と同じだけ（肩に近いほど少なく）動く
        f = b.render(plist, squash=squash, squash_w=None if self.arm is None else 1 - self.arm)
        F, C = 1227 * S, 768 * S
        shx = C + (self.SH[0] - C) / squash; shy = F + (self.SH[1] - F) * squash
        if self.arm is not None: shx, shy = self.SH                                # 袖の先（手）は伸び縮みしないので、部品もそのまま
        if sh_follow: shx += sh_follow[0] * S; shy += sh_follow[1] * S
        ox, oy = shx - self.SH[0] + ux * S, shy - self.SH[1] + uy * S
        if ghost is not None:
            for k, tt in enumerate((0.25, 0.5, 0.75)):
                ga, gx, gy = (ghost[0] + (ua - ghost[0]) * tt, ghost[1] + (ux - ghost[1]) * tt, ghost[2] + (uy - ghost[2]) * tt)
                g = self.UNIT.rotate(ga, resample=Image.BICUBIC, center=self.SH)
                a2 = np.asarray(g).copy(); a2[..., 3] = (a2[..., 3] * (0.14 + 0.08 * k)).astype(np.uint8)
                f.alpha_composite(Image.fromarray(a2, "RGBA"), (int(round(shx - self.SH[0] + gx * S)), int(round(shy - self.SH[1] + gy * S))))
        u = self.UNIT.rotate(ua, resample=Image.BICUBIC, center=self.SH)
        f.alpha_composite(u, (int(round(ox)), int(round(oy))))
        g = rot_pt(self.GEM, self.SH, ua)
        return gem_light(f, (g[0] + ox, g[1] + oy), flash, burst)


def gem_light(f, p, k, burst):
    """宝石の光：やわらかい光＋芯。burst＞0 で放った瞬間の十字の光と輪"""
    if k <= 0 and burst <= 0: return f
    a = np.asarray(f).astype(np.float32)
    Y, X = np.mgrid[0:CW, 0:CW].astype(np.float32)
    r = np.hypot(X - p[0], Y - p[1])
    halo = np.exp(-(r / (34 * S + 40 * S * k)) ** 2 * 2.0) * k
    core = np.exp(-(r / (14 * S)) ** 2 * 2.0) * min(1.0, k * 1.4)
    add = halo * 0.9 + core
    if burst > 0:
        ang = np.arctan2(Y - p[1], X - p[0])
        L = 210 * S * burst
        rays = (np.abs(np.cos(2 * ang)) ** 60) * np.clip(1 - r / L, 0, 1) * burst        # 十字
        ring_r = 120 * S * (1.0 - burst * 0.6)
        ring = np.exp(-((r - ring_r) / (7 * S)) ** 2) * burst * 0.7
        add = add + rays * 0.9 + ring
    col = np.array([110, 220, 255], np.float32)
    a[..., :3] = np.clip(a[..., :3] + add[..., None] * col * 1.1 + (core * 120)[..., None], 0, 255)
    a[..., 3] = np.clip(np.maximum(a[..., 3], add * 230), 0, 255)
    return Image.fromarray(a.astype(np.uint8), "RGBA")


def poly_mask(pts):
    def fn(rig): return rig.poly(pts)
    return fn


def ready_unit(R):
    def fn(rig):
        return rig.band(R["staff"][0], R["staff"][1], 26) | rig.poly(R["head"]) | rig.poly(R["arm"])
    return fn


def idle_piece(name):
    """待機の絵：杖と杖を持つ手は止めたまま、体だけ動かす（待機と同じ作り）"""
    rig, w = build(name, CFG[name])
    return rig, w


def idle_frame(rig, w, dy=0.0, squash=1.0, sdy=None, flash=0.0, gem=None):
    """待機の0コマ目に、沈み込み（体だけ縮む・杖は同じ量だけ下がる）をかける"""
    sdy = dy if sdy is None else sdy
    parts = [(1 - w["staff"], rig.move(0, dy)), (w["staff"], rig.move(0, sdy))]
    f = rig.render(parts, squash=squash, squash_w=1 - w["staff"], rigid=w["staff"])
    if gem is not None:
        f = gem_light(f, ((gem[0]) * S, (gem[1] + sdy) * S), flash, 0)
    return f


def side_rig():
    c = CFG["side"]
    img = Image.open(os.path.join(T, "work_mage", "side.png")).convert("RGBA")
    tip = [(1290, 690), (1350, 690), (1365, 750), (1300, 745)]                 # 杖の頭の下の先（待機の切り出しより少し広く）
    cuff = 1062                                                                # 袖口：これより右（手と杖）が固い部品、左（袖）は曲げる
    unit = lambda r: (r.poly(c["staff_poly"]) | r.poly(tip)) & (r.X >= cuff * S)
    sleeve = lambda r: r.poly(c["staff_poly"]) & (r.X < cuff * S)
    p = Piece(img, unit, c["shoulder"], c["gem"], arm=(sleeve, c["shoulder"], c["hand"]), grow=6)
    return p, c


def run_front_back(name):
    R = READY[name]
    rig, w = idle_piece(name)
    gem0 = CFG[name]["gem"]
    p = Piece(Image.open(os.path.join(T, "work_mage", R["img"] + ".png")).convert("RGBA"), ready_unit(R), R["shoulder"], R["gem"], hole_y=R["hole_y"])
    if "--mask" in sys.argv:
        return [mask_view(p)]
    up = lambda d: [(1.0, lambda b: b.move(0, d))]
    out = []
    out.append(idle_frame(rig, w))                                                       # 0 待機
    out.append(idle_frame(rig, w, dy=5, squash=0.975, sdy=5, flash=0.15, gem=gem0))     # 1 沈む
    out.append(idle_frame(rig, w, dy=9, squash=0.955, sdy=9, flash=0.25, gem=gem0))     # 2
    out.append(p.frame(squash=1.035, uy=-14, flash=0.30))                                # 3 掲げる（少し伸び上がる）
    out.append(p.frame(squash=1.010, uy=-4, flash=0.35))                                 # 4
    out.append(p.frame(squash=1.000, flash=0.40))                                        # 5
    out.append(p.frame(squash=1.000, flash=0.45))                                        # 6 構え（ここで止まる）
    s = 1 if name == "front" else -1                                                     # 外側へ回す向き（正面は左、背面は右）
    out.append(p.frame(squash=0.975, ua=4 * s, uy=10, flash=0.60))                       # 7 ためる（少し下げる）
    out.append(p.frame(squash=0.955, ua=7 * s, uy=18, flash=0.75))                       # 8
    out.append(p.frame(squash=1.045, ua=-3 * s, uy=-30, ghost=(7 * s, 0, 18), flash=1.0, burst=1.0))   # 9 突き上げて放つ
    out.append(p.frame(squash=1.030, ua=-3 * s, uy=-24, flash=0.9, burst=0.75))          # 10
    out.append(p.frame(squash=1.010, ua=-2 * s, uy=-14, flash=0.7, burst=0.45))          # 11
    out.append(p.frame(squash=1.000, ua=-1 * s, uy=-6, flash=0.5, burst=0.2))            # 12
    out.append(p.frame(squash=0.990, ua=38 * s, uy=10, ghost=(-1 * s, 0, -6), flash=0.3))   # 13 外へ回しながら下ろす
    out.append(idle_frame(rig, w, dy=6, squash=0.975, sdy=-10, flash=0.15, gem=gem0))   # 14 立ち姿へ（杖は上から下りてくる）
    out.append(idle_frame(rig, w, dy=2, squash=0.992, sdy=-2))                           # 15
    return out


def run_side():
    p, c = side_rig()
    if "--mask" in sys.argv:
        return [mask_view(p)]
    waist = c["waist"]
    lean = lambda deg: [(lambda b: b.smooth(waist[1] + 40, waist[1] - 120, b.Y), lambda b: b.rot(waist, deg))]
    def sh_lean(deg):   # 手が体の傾きと一緒に動く量（1536 の座標）
        t = math.radians(deg); sx, sy = c["hand"]; dx, dy = sx - waist[0], sy - waist[1]
        return (dx * math.cos(t) - dy * math.sin(t) - dx, dx * math.sin(t) + dy * math.cos(t) - dy)
    def F(deg=0.0, squash=1.0, ua=0.0, ux=0.0, uy=0.0, **k):
        return p.frame(parts=lean(deg), squash=squash, ua=ua, ux=ux, uy=uy, sh_follow=sh_lean(deg), **k)
    out = [
        F(),                                                     # 0 待機（戦闘姿勢）
        F(deg=-1.5, squash=0.98, ua=4, ux=-6, flash=0.15),       # 1 少し引く
        F(deg=-3.0, squash=0.965, ua=9, ux=-14, flash=0.25),     # 2
        F(deg=-5.0, squash=0.975, ua=18, ux=-30, uy=-6, flash=0.30),   # 3 杖を肩から引いて構える
        F(deg=-6.0, squash=0.980, ua=21, ux=-36, uy=-8, flash=0.35),
        F(deg=-6.0, squash=0.980, ua=22, ux=-38, uy=-8, flash=0.40),
        F(deg=-6.0, squash=0.980, ua=22, ux=-38, uy=-8, flash=0.45),   # 6 構え（ここで止まる）
        F(deg=-7.5, squash=0.965, ua=25, ux=-46, uy=-8, flash=0.60),   # 7 ためる
        F(deg=-8.5, squash=0.955, ua=27, ux=-52, uy=-8, flash=0.75),   # 8
        F(deg=5.0, squash=1.02, ua=-4, ux=46, uy=4, ghost=(27, -52, -8), flash=1.0, burst=1.0),   # 9 前へ突き出して放つ
        F(deg=4.0, squash=1.01, ua=-3, ux=40, uy=3, flash=0.9, burst=0.75),    # 10
        F(deg=3.0, squash=1.0, ua=-2, ux=30, uy=2, flash=0.7, burst=0.45),     # 11
        F(deg=2.0, squash=1.0, ua=-1, ux=20, uy=1, flash=0.5, burst=0.2),      # 12
        F(deg=1.0, squash=0.99, ua=0, ux=10, flash=0.3),                       # 13 戻る
        F(deg=0.5, squash=0.995, ux=4, flash=0.15),                            # 14
        F(),                                                                   # 15
    ]
    return out


def mask_view(p):
    a = np.asarray(p.body.render([])).astype(np.float32)
    u = np.asarray(p.UNIT).astype(np.float32)
    bg = Image.new("RGBA", (CW, CW), (255, 255, 255, 255))
    bg.alpha_composite(Image.fromarray(a.astype(np.uint8), "RGBA"))
    tint = u.copy(); tint[..., 0] = 255; tint[..., 1] *= 0.3; tint[..., 2] *= 0.3; tint[..., 3] *= 0.75
    bg.alpha_composite(Image.fromarray(tint.astype(np.uint8), "RGBA"))
    return bg


res = {"front": run_front_back("front"), "back": run_front_back("back"), "side": run_side()}
if "--dump" in sys.argv:
    for n in res:
        for i in (6, 9, 13): res[n][i].save(os.path.join(OUT, f"{n}_{i:02d}.png"))

if "--mask" in sys.argv:
    can = Image.new("RGB", (CW * 3, CW), "white")
    for i, n in enumerate(["front", "back", "side"]): can.paste(res[n][0].convert("RGB"), (i * CW, 0))
    can.crop((0, 0, CW * 3, CW)).save(os.path.join(OUT, "attack_mask.png")); sys.exit()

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
slow = [int(d * 1000 * 3) for d in DUR]; slow[6] = 500
frames[0].save(os.path.join(OUT, "attack_all.gif"), save_all=True, append_images=frames[1:], duration=slow, loop=0)
strip = Image.new("RGB", (gw // 2 * 8, gh // 2 * 6), (52, 56, 66))
for i in range(N):                                    # コマ一覧（3方向 × 16）
    for j, n in enumerate(["front", "back", "side"]):
        t = res[n][i].crop(crop).resize((gw // 2, gh // 2), Image.LANCZOS)
        bg = Image.new("RGBA", t.size, (52, 56, 66, 255)); bg.alpha_composite(t)
        strip.paste(bg.convert("RGB"), ((i % 8) * (gw // 2), (j * 2 + i // 8) * (gh // 2)))
strip.save(os.path.join(OUT, "attack_frames.png"))
print("saved")

if "--sheet" in sys.argv:                                        # ゲームのシート → work_mage/sheets/player_mage_{向き}_attack.png
    from mage_rig import save_sheet
    sd = os.path.join(T, "work_mage", "sheets"); os.makedirs(sd, exist_ok=True)
    for n in res: save_sheet(res[n], os.path.join(sd, f"player_mage_{n}_attack.png"))
