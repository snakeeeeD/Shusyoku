# カードから狙いへの矢印の絵（白＋黒いふち。ゲームで色を掛ける）を作る
#   aim_chevron.png：矢印の胴の1こま（右向きの「>」）  aim_head.png：矢印の先（右向き）
#   使い方：python aim_arrow_png.py 出力フォルダ（GameEngine/Assets/UI）
import os, sys
from PIL import Image, ImageDraw

OUT = sys.argv[1]
S = 4            # 4倍で描いて縮める（ふちを滑らかに）
N = 64           # できあがりの大きさ
EDGE = 4 * S     # 黒いふちの太さ


def make(points, name):
    big = Image.new('RGBA', (N * S, N * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(big)
    pts = [(x * S, y * S) for x, y in points]
    d.polygon(pts, fill=(0, 0, 0, 255))
    d.line(pts + [pts[0]], fill=(0, 0, 0, 255), width=EDGE * 2, joint='curve')   # 外側へふちを広げる
    d.polygon(pts, fill=(255, 255, 255, 255))
    big.resize((N, N), Image.LANCZOS).save(os.path.join(OUT, name))


# 胴の1こま：右向きの「>」（真ん中に切れ込み）
make([(14, 6), (50, 32), (14, 58), (26, 32)], 'aim_chevron.png')
# 先：右向きの矢じり（後ろに切れ込み）
make([(6, 8), (58, 32), (6, 56), (20, 32)], 'aim_head.png')
print('ok')
