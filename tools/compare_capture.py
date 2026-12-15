# D3D11 版と GL 版の画面の絵（ゲーム中に F7 で書き出した BMP）を見比べる（段階4f）
#   引数なし：GameEngine/capture の一番新しい d3d11_*.bmp と gl_*.bmp を比べる
#   引数2つ：その2枚を比べる（1枚目を D3D11 版として扱う）
#   出す物：
#     違いの数字（画素ごとの RGB の差の大きい方。0〜255）：平均・最大・違う画素の割合
#     capture/diff_<時刻>.png  … D3D11 版を暗くして、違う所を赤で重ねた絵（どこが違うか）
#     capture/zoom_<時刻>.png  … 一番違う 64x64 の所を、D3D11 版｜GL 版｜違い の順に 6 倍で並べた絵（どう違うか）
#   動いている物（キャラ・粒・雲）は、書き出した瞬間が違うので必ず差が出る。止まっている UI・文字・盤面を見る
import glob, os, sys
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
CAPTURE = os.path.normpath(os.path.join(HERE, '..', 'GameEngine', 'capture'))
BLOCK = 64     # 場所ごとの違いを調べる四角の大きさ
ZOOM = 6

def newest(pattern):
    files = sorted(glob.glob(os.path.join(CAPTURE, pattern)), key=os.path.getmtime)
    return files[-1] if files else None

def main():
    if len(sys.argv) == 3:
        pa, pb = sys.argv[1], sys.argv[2]
    else:
        pa, pb = newest('d3d11_*.bmp'), newest('gl_*.bmp')
        if not pa or not pb:
            sys.exit('capture に d3d11_*.bmp と gl_*.bmp が1枚ずつ要ります（ゲーム中に F7。Debug と DebugGL で1回ずつ）')
    print('D3D11:', os.path.basename(pa))
    print('GL   :', os.path.basename(pb))
    a = np.asarray(Image.open(pa).convert('RGB')).astype(np.int16)
    b = np.asarray(Image.open(pb).convert('RGB')).astype(np.int16)
    if a.shape != b.shape:
        sys.exit('大きさが違います：%s と %s（描く解像度をそろえてから書き出してください）' % (a.shape[1::-1], b.shape[1::-1]))

    d = np.abs(a - b).max(axis=2)   # 画素ごとの違い（RGB のうち一番大きい差）
    total = d.size
    print('\n画素の違い（0〜255）：平均 %.2f / 最大 %d' % (d.mean(), d.max()))
    for t in (2, 8, 32):
        print('  差が %2d より大きい画素：%6.2f %%' % (t, 100.0 * (d > t).sum() / total))

    # 場所ごとの違い：BLOCK 四方ずつの平均。一番違う所を並べる
    h, w = d.shape
    bh, bw = h // BLOCK, w // BLOCK
    blocks = d[:bh * BLOCK, :bw * BLOCK].reshape(bh, BLOCK, bw, BLOCK).mean(axis=(1, 3))
    order = np.argsort(blocks.ravel())[::-1][:5]
    print('\n違いの大きい所（左上の座標・%dx%d の平均）' % (BLOCK, BLOCK))
    for i in order:
        by, bx = divmod(int(i), bw)
        print('  (%4d, %4d)  %.1f' % (bx * BLOCK, by * BLOCK, blocks[by, bx]))

    stamp = os.path.splitext(os.path.basename(pb))[0][3:]
    # どこが違うか：D3D11 版を暗くして、違う所を赤で重ねる（差を 8 倍に強める）
    heat = np.clip(d * 8, 0, 255)
    over = (a * 0.35).astype(np.int16)
    over[..., 0] = np.maximum(over[..., 0], heat)
    Image.fromarray(over.astype(np.uint8)).save(os.path.join(CAPTURE, 'diff_%s.png' % stamp))

    # どう違うか：一番違う所を D3D11 版｜GL 版｜違い で並べて拡大
    by, bx = divmod(int(order[0]), bw)
    ys, xs = slice(by * BLOCK, (by + 1) * BLOCK), slice(bx * BLOCK, (bx + 1) * BLOCK)
    diff_rgb = np.repeat(np.clip(d[ys, xs] * 8, 0, 255)[..., None], 3, axis=2)
    gap = np.full((BLOCK, 2, 3), 128, np.int16)
    strip = np.concatenate([a[ys, xs], gap, b[ys, xs], gap, diff_rgb], axis=1).astype(np.uint8)
    Image.fromarray(strip).resize((strip.shape[1] * ZOOM, strip.shape[0] * ZOOM), Image.NEAREST).save(
        os.path.join(CAPTURE, 'zoom_%s.png' % stamp))
    print('\n書き出した絵：capture/diff_%s.png（どこが違うか）・capture/zoom_%s.png（どう違うか）' % (stamp, stamp))

if __name__ == '__main__':
    main()
