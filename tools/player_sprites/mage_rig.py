# スパイン風の曲げる仕組み（骨と重み）。1枚絵を、骨ごとの重みでなめらかに曲げてコマを作る
#   ・骨＝回す軸（pivot）と、回す角度・ずらす量（コマの時間 t で決める）
#   ・重み＝その骨にどれだけついていくか（0〜1 の絵。ぼかしてあるので、つなぎ目なく曲がる）
#   ・固い物（杖）は1本の骨にだけつける（曲がらない）＝スパインの「1本の骨につけた部品」と同じ
#   出力の点 p は、元の点 p - D(p) から色を拾う（動きが小さいので引き算で十分近い）
import math
import numpy as np
from PIL import Image, ImageDraw, ImageFilter


class Rig:
    def __init__(self, img, scale=0.5):
        self.S = scale
        im = img.resize((int(img.size[0] * scale), int(img.size[1] * scale)), Image.LANCZOS)
        self.A = np.asarray(im).astype(np.float32)
        self.H, self.W = self.A.shape[:2]
        self.Y, self.X = np.mgrid[0:self.H, 0:self.W].astype(np.float32)
        a = self.A
        r, g, b, al = a[..., 0], a[..., 1], a[..., 2], a[..., 3]
        self.opaque = al > 0
        self.purple = self.opaque & (b > g + 25) & (r > g) & (b < 190)
        self.gold = self.opaque & (r > 150) & (g > 115) & (b < 150) & (r > b + 30)
        self.gem = self.opaque & (b > 170) & (g > 120) & (r < 140) & (b > r + 60)

    # ---- 座標・重みの道具（座標は 1536 の作業枠で書き、中で縮める） ----
    def P(self, x, y): return (x * self.S, y * self.S)

    def blur(self, m, rad):
        im = Image.fromarray((np.clip(m, 0, 1) * 255).astype(np.uint8), "L").filter(ImageFilter.GaussianBlur(rad * self.S))
        return np.asarray(im).astype(np.float32) / 255.0

    def poly(self, pts):
        m = Image.new("L", (self.W, self.H), 0)
        ImageDraw.Draw(m).polygon([self.P(*p) for p in pts], fill=255)
        return np.asarray(m) > 0

    def band(self, p0, p1, width):
        """p0→p1 の線に沿った帯（杖など。色ではなく形で切る）"""
        x0, y0 = self.P(*p0); x1, y1 = self.P(*p1)
        L = math.hypot(x1 - x0, y1 - y0); ux, uy = (x1 - x0) / L, (y1 - y0) / L
        along = (self.X - x0) * ux + (self.Y - y0) * uy
        perp = np.abs((self.X - x0) * uy - (self.Y - y0) * ux)
        return (along >= -width * self.S) & (along <= L + width * self.S) & (perp <= width * self.S)

    def smooth(self, e0, e1, v):
        t = np.clip((v - e0 * self.S) / ((e1 - e0) * self.S), 0, 1)
        return t * t * (3 - 2 * t)

    # ---- 骨の動き（その骨だけで動いた時の、各点の動き dx, dy） ----
    def rot(self, c, deg):
        cx, cy = self.P(*c); t = math.radians(deg)
        dx, dy = self.X - cx, self.Y - cy
        return (cx + dx * math.cos(t) - dy * math.sin(t)) - self.X, (cy + dx * math.sin(t) + dy * math.cos(t)) - self.Y

    def move(self, dx, dy):
        return np.full_like(self.X, dx * self.S), np.full_like(self.Y, dy * self.S)

    def chain(self, c, top_y, deg_fn):
        """すそ：c を軸に、下ほど遅れて振れる（deg_fn(深さ 0〜) が角度を返す）"""
        cx, cy = self.P(*c)
        depth = np.clip((self.Y - top_y * self.S) / (400 * self.S), 0, None)
        t = np.radians(deg_fn(depth))
        dx, dy = self.X - cx, self.Y - cy
        return (cx + dx * np.cos(t) - dy * np.sin(t)) - self.X, (cy + dx * np.sin(t) + dy * np.cos(t)) - self.Y

    # ---- 1コマ作る ----
    def sample(self, arr, sx, sy):
        sx = np.clip(sx, 0, self.W - 1.001); sy = np.clip(sy, 0, self.H - 1.001)
        x0 = np.floor(sx).astype(int); y0 = np.floor(sy).astype(int)
        fx = (sx - x0)[..., None]; fy = (sy - y0)[..., None]
        a = arr[y0, x0] * (1 - fx) + arr[y0, x0 + 1] * fx
        c = arr[y0 + 1, x0] * (1 - fx) + arr[y0 + 1, x0 + 1] * fx
        return a * (1 - fy) + c * fy

    def render(self, parts, squash=1.0, feet=1227, cx=768, glow=None, squash_w=None, rigid=None):
        """parts = [(重み, (dx, dy)), ...]。squash＝足元を軸に縦の伸び縮み（横は体積をたもつ）
        squash_w＝伸び縮みをかける重み（杖など固い物は 0 にして、大きさを変えない）
        rigid＝固い物の重み。固い物から拾った色が、固い物の外へはみ出さないようにする（杖の頭が伸びて写るのを防ぐ）"""
        dx = np.zeros_like(self.X); dy = np.zeros_like(self.Y)
        for w, (fx, fy) in parts:
            dx += w * fx; dy += w * fy
        F, C = feet * self.S, cx * self.S
        sw = np.ones_like(self.X) if squash_w is None else squash_w
        ix = self.X + sw * ((C + (self.X - C) * squash) - self.X)             # 出力 → 伸び縮み前（重みの分だけ）
        iy = self.Y + sw * ((F + (self.Y - F) / squash) - self.Y)
        out = self.sample(self.A, ix - dx, iy - dy)
        if rigid is not None:
            rs = self.sample(rigid[..., None], ix - dx, iy - dy)[..., 0]
            out[..., 3] *= 1.0 - np.clip((rs - rigid) * 3.0, 0, 1)
        if glow is not None:                                                   # 宝石の光（足し算でふわっと）
            gx, gy, k = glow
            gx, gy = gx * self.S, gy * self.S
            r = np.hypot(self.X - gx, self.Y - gy) / (26 * self.S)
            add = np.exp(-r * r * 2.2) * k
            col = np.array([90, 210, 255], np.float32)
            a = out[..., 3:4] / 255.0
            out[..., :3] = out[..., :3] + add[..., None] * col * 0.8
            out[..., 3] = np.maximum(out[..., 3], add * 120)
        return Image.fromarray(np.clip(out, 0, 255).astype(np.uint8), "RGBA")


def save_sheet(frames, path, fc=384):
    """16コマを 4×4 のシート（1コマ fc 四方、左上から右へ）にする。剣士のシート・Player.cpp と同じ並び"""
    sh = Image.new("RGBA", (fc * 4, fc * 4), (0, 0, 0, 0))
    for i, f in enumerate(frames):
        sh.alpha_composite(f.resize((fc, fc), Image.LANCZOS), (fc * (i % 4), fc * (i // 4)))
    sh.save(path)
