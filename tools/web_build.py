# ブラウザ版（WebAssembly＋WebGL2）を作る
#   道具は Emscripten（emsdk。場所は環境変数 EMSDK、無ければ C:\emsdk）。Windows 版のビルドには要らない
#   作る物：x64/Web/index.html・index.js・index.wasm・index.data（git の外）
#
#   中身の流れ
#     1. GameEngine.vcxproj から、コンパイルするファイルの一覧と include の場所を読む
#        （VS でファイルを足せば、ここは直さなくてよい。ブラウザで使わない物だけ EXCLUDE に書く）
#     2. 変わったファイルだけ、並べてコンパイルする（.cpp → .o。どのヘッダーを読んだかは .d に残して見比べる）
#     3. 全部を1つにまとめる（リンク）。素材（Assets と GL のシェーダー）も詰める
#        Assets は x64/Web/stage に写してから詰める。その時に BGM・動画を軽くし（CONVERT）、大きすぎる絵を縮め（RESIZE）、
#        フォントを使う字だけにし（FONT_SUBSET）、使っていない物は入れない（SKIP）。元の Assets は変えない
#
#   使い方：python web_build.py          変わった所だけ作り直す
#           python web_build.py --clean  全部作り直す
import fnmatch, glob, hashlib, json, os, re, shutil, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..'))
PROJ = os.path.join(ROOT, 'GameEngine')
OUT = os.path.join(ROOT, 'x64', 'Web')
OBJ = os.path.join(OUT, 'obj')
STAGE = os.path.join(OUT, 'stage', 'Assets')   # ブラウザ版に詰める Assets（写し＋軽くした物）

# ブラウザでは使わないファイル（vcxproj にはある物）
EXCLUDE = {
    r'External\imgui\backends\imgui_impl_dx11.cpp',   # ImGui の D3D11 版（Windows だけ）
}

# 追加の include（ブラウザ版だけ）
EXTRA_INCLUDES = [
    os.path.join(PROJ, 'External', 'DirectXMath'),    # 計算のライブラリ（Windows 版は Windows SDK の同じ物を使う）
    os.path.join(PROJ, 'Web', 'include'),             # Windows にしか無いヘッダーの代わり（sal.h）
]

DEFINES = [
    'GFX_GL',              # 描画は GL 版（WebGL2 ＝ GLES 3.0）
    'NDEBUG',              # Release と同じ（エディタ・ImGui は入れない）
    '_XM_NO_INTRINSICS_',  # DirectXMath を、CPU 専用の命令を使わない形で（まずは確実に動く方）
]

COMPILE_FLAGS = ['-std=c++17', '-O2', '--use-port=sdl3']

LINK_FLAGS = [
    '-O2', '--use-port=sdl3',
    '-sMIN_WEBGL_VERSION=2', '-sMAX_WEBGL_VERSION=2',   # WebGL2 だけ（GLES 3.0 と同じ）
    '-sGL_ENABLE_GET_PROC_ADDRESS=1',                   # GlApi が GL の関数を名前で探す（SDL_GL_GetProcAddress）
    '-sALLOW_MEMORY_GROWTH=1',                          # メモリが足りなくなったら広げる
    '-sSTACK_SIZE=1048576',                             # 関数の中の変数の置き場（既定の 64KB では足りないことがある）
    '--shell-file', os.path.join(PROJ, 'Web', 'shell.html'),   # ページ（16:9 で窓に合わせる・読み込み中の％）
    '-lidbfs.js', '--pre-js', os.path.join(PROJ, 'Web', 'save_fs.js'),   # セーブ・設定を IndexedDB に残す（SaveStore）
]

# 素材に入れない物（開発中の自分のセーブ・設定。ブラウザ版は /save に、初めは無しから作る）
PRELOAD_EXCLUDE = ['*playerdata.json', '*playerdata.json.*', '*settings.json']

# ブラウザ版だけ軽くする素材（Assets からの場所, ffmpeg に渡す設定）。ほかの物はそのまま写す
#   設定を変えたら、次のビルドで全部作り直す
CONVERT = [
    ('Sound/bgm/*.mp3', ['-b:a', '128k']),                                       # BGM：256k → 128k（聞き比べて差がわからなかった）
    ('Video/*.mpg', ['-c:v', 'mpeg1video', '-q:v', '6', '-c:a', 'copy']),       # 用語集の動画：画質を少し下げる
]

# ブラウザ版だけ縮める絵（Assets からの場所, 長い辺の上限）。縦横の比は変えない。上から順に見て、最初に当たった物
#   ブラウザで描く大きさは最大でも 1920x1080 くらい（スマホも同じくらい）。戦闘の敵は 1マス幅で約 145 ピクセル（一番近いカメラ）
RESIZE = [
    ('Enemy/*', 768),     # 敵：大きい敵（幅 1.8）でも画面で約 260 ピクセル
    ('Player/*', 1024),   # 自分のアニメ：4x4 の1コマが 256（画面で約 145）
    ('Field/*', 1920),    # マップの背景（2560x1440）など：画面いっぱいでも 1920
]

# ブラウザ版に入れない物（どこからも使っていない）
SKIP = [
    'Player/old/*',       # 新キャラ（2026-11）にする前の絵
    '*/_*',               # 名前が _ で始まる下書き・見比べ用の絵
    'Enemy/*_orig.png',   # 加工する前の元の絵
]

# ブラウザ版だけ「ゲームで使う字だけ」にするフォント（Assets からの場所。fonttools で作る）
#   字は FONT_TEXT のファイルの中身（カード・イベントなどの json と、コードの中の文字）＋ FONT_BASE から集める
#   ビルドのたびに集め直すので、新しい字を足しても抜けない
FONT_SUBSET = ['Font/*.ttf']
FONT_TEXT = ['Assets/Data/*.json', 'Src/**/*.cpp', 'Src/**/*.h']   # GameEngine からの場所
FONT_BASE = [(0x20, 0x7E), (0x3000, 0x30FF), (0xFF01, 0xFF9F)]     # 英数字・記号、和文の記号・ひらがな・カタカナ、全角の英数字・記号

# 素材：ゲームが読む場所（作業フォルダからの相対）にそのまま置く。全部を最初に読む
PRELOAD = [
    (STAGE, 'Assets'),
    (os.path.join(PROJ, 'Shaders', 'GL'), 'Shaders/GL'),
]


def find_emsdk():
    base = os.environ.get('EMSDK') or r'C:\emsdk'
    empp = os.path.join(base, 'upstream', 'emscripten', 'em++.exe')
    if not os.path.exists(empp):
        sys.exit(f'Emscripten が見つかりません（{empp}）。emsdk を入れて activate するか、環境変数 EMSDK で場所を教えてください')
    env = dict(os.environ)
    env['EM_CONFIG'] = os.path.join(base, '.emscripten')
    # em++ が中で使う node と python（emsdk に入っている物）を先に見つかるように
    extra = [os.path.join(base, 'upstream', 'emscripten')]
    extra += sorted(glob.glob(os.path.join(base, 'node', '*', 'bin'))) + sorted(glob.glob(os.path.join(base, 'node', '*')))
    extra += sorted(glob.glob(os.path.join(base, 'python', '*')))
    env['PATH'] = os.pathsep.join(extra + [env.get('PATH', '')])
    return empp, env


def read_project():
    x = open(os.path.join(PROJ, 'GameEngine.vcxproj'), encoding='utf-8-sig').read()
    srcs = [s for s in re.findall(r'<ClCompile Include="([^"]+\.cpp)"', x) if s not in EXCLUDE]
    m = re.search(r"'\$\(BaseConfiguration\)\|\$\(Platform\)'=='Release\|x64'\">.*?<AdditionalIncludeDirectories>([^<]+)<", x, re.S)
    if not m: sys.exit('vcxproj に Release|x64 の include の場所が見つかりません')
    incs = [d.replace('$(ProjectDir)', PROJ + os.sep).rstrip('\\/') for d in m.group(1).split(';') if d and not d.startswith('%')]
    return srcs, incs + EXTRA_INCLUDES


def obj_path(src):
    return os.path.join(OBJ, re.sub(r'[\\/]', '_', src)[:-4] + '.o')


def deps_newer(o, d):
    # .d（Make の形）：「x.o: a.cpp b.h c.h …」。どれかが .o より新しければ作り直す
    if not (os.path.exists(o) and os.path.exists(d)): return True
    t = os.path.getmtime(o)
    text = open(d, encoding='utf-8', errors='replace').read().replace('\\\n', ' ')
    body = text.split(': ', 1)[-1]   # 「C:/…」の : と区別するため、後ろに空白の付いた : で分ける
    for p in re.split(r'(?<!\\) ', body):
        p = p.strip().replace('\\ ', ' ')
        if p and os.path.exists(p) and os.path.getmtime(p) > t: return True
    return False


def resize_image(src, dst, cap):
    # 長い辺が cap より大きければ縮めて書く（png は png、jpg は jpg のまま）。小さければそのまま写す
    from PIL import Image
    im = Image.open(src)
    if max(im.size) <= cap:
        shutil.copy2(src, dst)
        return
    if im.mode not in ('RGB', 'RGBA', 'L'): im = im.convert('RGBA')
    s = cap / max(im.size)
    im = im.resize((max(1, round(im.width * s)), max(1, round(im.height * s))), Image.LANCZOS)   # なめらかに縮める
    if dst.lower().endswith('.jpg'): im.convert('RGB').save(dst, 'JPEG', quality=92)
    else: im.save(dst, 'PNG', optimize=True)


def game_chars():
    # ゲームに出てくる字を集める（コメントの字も入るが、少し多めになるだけ）
    chars = set(chr(c) for a, b in FONT_BASE for c in range(a, b + 1))
    for pat in FONT_TEXT:
        for p in glob.glob(os.path.join(PROJ, pat), recursive=True):
            chars |= set(open(p, encoding='utf-8-sig', errors='ignore').read())
    return ''.join(sorted(c for c in chars if ord(c) >= 0x20))


def subset_font(src, dst, chars):
    from fontTools import subset
    from fontTools.ttLib import TTFont
    opt = subset.Options()
    opt.layout_features = ['kern']   # 字の間の詰め（GlyphAtlas が stbtt_GetGlyphKernAdvance で読む）だけ残す
    opt.hinting = False              # 小さい字をドットに合わせる指示（SDF で描くので要らない）
    opt.name_IDs = ['*']             # フォントの名前・ライセンスの文は残す
    opt.notdef_outline = True        # フォントに無い字の時の「□」も残す
    font = TTFont(src)
    s = subset.Subsetter(opt)
    s.populate(unicodes=[ord(c) for c in chars])
    s.subset(font)
    font.save(dst)


def stage_assets():
    # Assets を STAGE に写す（変わった物だけ）。CONVERT は ffmpeg で軽くし、RESIZE は縮めて置く。SKIP は入れない
    src_root = os.path.join(PROJ, 'Assets')
    ffmpeg = shutil.which('ffmpeg')
    if not ffmpeg: print('ffmpeg が見つからないので、BGM・動画は軽くせずにそのまま写します')
    try:
        import PIL
        pil = True
    except ImportError:
        pil = False
        print('Pillow（pip install pillow）が無いので、絵は縮めずにそのまま写します')
    try:
        import fontTools
        fonttools = True
    except ImportError:
        fonttools = False
        print('fonttools（pip install fonttools）が無いので、フォントはそのまま写します')
    stamp = os.path.join(STAGE, '..', 'convert.txt')
    key = json.dumps([CONVERT, RESIZE, SKIP]) + str(bool(ffmpeg)) + str(pil)
    redo = not os.path.exists(stamp) or open(stamp, encoding='utf-8').read() != key   # 設定が変わった：軽くする物は全部作り直す
    chars = game_chars() if fonttools else ''
    fstamp = os.path.join(STAGE, '..', 'font.txt')
    fkey = hashlib.sha1(chars.encode('utf-8')).hexdigest()
    fredo = not os.path.exists(fstamp) or open(fstamp, encoding='utf-8').read() != fkey   # 字が増えた・減った：フォントを作り直す

    copy, conv, want = [], [], set()
    for dirpath, _, files in os.walk(src_root):
        for f in files:
            src = os.path.join(dirpath, f)
            rel = os.path.relpath(src, src_root).replace(os.sep, '/')
            if any(fnmatch.fnmatch(rel, pat) for pat in SKIP): continue
            dst = os.path.join(STAGE, rel)
            want.add(os.path.normcase(dst))
            args = next((a for pat, a in CONVERT if fnmatch.fnmatch(rel, pat)), None) if ffmpeg else None
            if args is None and pil and rel.lower().endswith(('.png', '.jpg')):
                args = next((c for pat, c in RESIZE if fnmatch.fnmatch(rel, pat)), None)   # 数＝長い辺の上限
            if args is None and fonttools and any(fnmatch.fnmatch(rel, pat) for pat in FONT_SUBSET):
                args = 'font'
            fresh = os.path.exists(dst) and os.path.getmtime(dst) >= os.path.getmtime(src)
            if args is not None:
                if (fredo if args == 'font' else redo) or not fresh: conv.append((src, dst, args))
            elif not (fresh and os.path.getsize(dst) == os.path.getsize(src)):
                copy.append((src, dst))

    # Assets から消えた物は、STAGE からも消す
    removed = 0
    for dirpath, _, files in os.walk(STAGE):
        for f in files:
            p = os.path.join(dirpath, f)
            if os.path.normcase(p) not in want: os.remove(p); removed += 1

    for src, dst in copy:
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copy2(src, dst)

    def convert_one(job):
        src, dst, args = job
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        tmp = dst + '.tmp' + os.path.splitext(dst)[1]   # 途中で止まっても、壊れた物が残らないように
        if args == 'font':   # FONT_SUBSET
            try:
                subset_font(src, tmp, chars)
                os.replace(tmp, dst)
                return None
            except Exception as e:
                if os.path.exists(tmp): os.remove(tmp)
                shutil.copy2(src, dst)
                return f'{os.path.relpath(src, src_root)}：字を減らせなかったので元のまま（{e}）'
        if isinstance(args, int):   # RESIZE
            try:
                resize_image(src, tmp, args)
                os.replace(tmp, dst)
                return None
            except Exception as e:
                if os.path.exists(tmp): os.remove(tmp)
                shutil.copy2(src, dst)
                return f'{os.path.relpath(src, src_root)}：縮められなかったので元のまま（{e}）'
        r = subprocess.run([ffmpeg, '-v', 'error', '-y', '-i', src] + args + [tmp], capture_output=True, text=True, encoding='utf-8', errors='replace')
        if r.returncode:
            if os.path.exists(tmp): os.remove(tmp)
            shutil.copy2(src, dst)   # 失敗したら元のまま使う
            return f'{os.path.relpath(src, src_root)}：軽くできなかったので元のまま（{r.stderr.strip()[:200]}）'
        os.replace(tmp, dst)
        return None
    with ThreadPoolExecutor(os.cpu_count() or 4) as ex:
        for msg in ex.map(convert_one, conv):
            if msg: print(msg)
    os.makedirs(STAGE, exist_ok=True)
    open(stamp, 'w', encoding='utf-8').write(key)
    open(fstamp, 'w', encoding='utf-8').write(fkey)

    size = sum(os.path.getsize(os.path.join(d, f)) for d, _, fs in os.walk(STAGE) for f in fs)
    print(f'素材：写した {len(copy)}・軽くした {len(conv)}・消した {removed}（全部で {size / 1e6:.1f} MB。フォントの字 {len(chars)}）')


def main():
    if '--clean' in sys.argv and os.path.isdir(OUT):
        shutil.rmtree(OUT)
    os.makedirs(OBJ, exist_ok=True)
    empp, env = find_emsdk()
    srcs, incs = read_project()
    base = COMPILE_FLAGS + ['-D' + d for d in DEFINES] + ['-I' + i for i in incs]

    # 作り方（フラグ）が変わったら全部作り直す
    stamp = os.path.join(OBJ, 'flags.txt')
    key = hashlib.sha1(json.dumps(base).encode()).hexdigest()
    if not os.path.exists(stamp) or open(stamp).read() != key:
        for f in glob.glob(os.path.join(OBJ, '*.o')): os.remove(f)
        open(stamp, 'w').write(key)

    todo = [s for s in srcs if deps_newer(obj_path(s), obj_path(s)[:-2] + '.d')]
    print(f'コンパイル：{len(todo)} / {len(srcs)} ファイル')
    t0 = time.time()

    def compile_one(s):
        o = obj_path(s)
        r = subprocess.run([empp] + base + ['-c', os.path.join(PROJ, s), '-o', o, '-MMD', '-MF', o[:-2] + '.d'],
                           capture_output=True, text=True, encoding='utf-8', errors='replace', env=env)
        return s, r.returncode, r.stderr

    failed, warned = [], 0
    with ThreadPoolExecutor(os.cpu_count() or 4) as ex:
        for s, rc, err in ex.map(compile_one, todo):
            if err.strip():
                print(f'--- {s}\n{err.rstrip()}')
                warned += err.count(' warning: ')
            if rc: failed.append(s)
    print(f'コンパイル終わり：{time.time() - t0:.1f} 秒、失敗 {len(failed)}、警告 {warned}')
    if failed: sys.exit(1)

    stage_assets()
    out = os.path.join(OUT, 'index.html')
    cmd = [empp] + [obj_path(s) for s in srcs] + ['-o', out] + LINK_FLAGS
    for src, dst in PRELOAD: cmd += ['--preload-file', f'{src}@{dst}']
    for pat in PRELOAD_EXCLUDE: cmd += ['--exclude-file', pat]
    t0 = time.time()
    r = subprocess.run(cmd, capture_output=True, text=True, encoding='utf-8', errors='replace', env=env)
    if r.stderr.strip(): print(r.stderr.rstrip())
    if r.returncode: sys.exit('リンクに失敗')
    print(f'リンク終わり：{time.time() - t0:.1f} 秒')
    for f in ('index.html', 'index.js', 'index.wasm', 'index.data'):
        p = os.path.join(OUT, f)
        if os.path.exists(p): print(f'  {f:12s} {os.path.getsize(p) / 1e6:8.2f} MB')


if __name__ == '__main__':
    main()
