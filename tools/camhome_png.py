# カメラを自分の位置に戻すボタンの絵（白＋黒いふち。四隅のかぎ＋人＝自分を枠に入れる）を作る
#   ui_camhome.png：64x64
#   使い方：python camhome_png.py 出力フォルダ（GameEngine/Assets/UI）
import os, sys
from PIL import Image, ImageDraw

OUT = sys.argv[1]
S = 4            # 4倍で描いて縮める（ふちを滑らかに）
N = 64           # できあがりの大きさ
c = N * S / 2


def person_frame(d, col, g):     # 四隅のかぎ（マスの枠と同じ形）＋人＝自分の所へ戻す
    w = 5 * S + g * 2; a = 25 * S; L = 10 * S
    for sx, sy in ((1, 1), (-1, 1), (1, -1), (-1, -1)):
        x, y = c + sx * a, c + sy * a
        d.line((x, y, x - sx * L, y), fill=col, width=w)
        d.line((x, y, x, y - sy * L), fill=col, width=w)
    hr = 6 * S + g
    d.ellipse((c - hr, c - 13 * S - hr, c + hr, c - 13 * S + hr), fill=col)
    bw = 12 * S + g; top = c - 4 * S - g
    d.pieslice((c - bw, top, c + bw, top + 2 * bw), 180, 360, fill=col)
    d.rectangle((c - bw, top + bw, c + bw, c + 15 * S + g), fill=col)


big = Image.new('RGBA', (N * S, N * S), (0, 0, 0, 0))
d = ImageDraw.Draw(big)
person_frame(d, (0, 0, 0, 255), 3 * S)       # 黒いふち（太めに描いて、上から白を重ねる）
person_frame(d, (255, 255, 255, 255), 0)
big.resize((N, N), Image.LANCZOS).save(os.path.join(OUT, 'ui_camhome.png'))
print('ok')
