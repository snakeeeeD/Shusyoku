#pragma once
// 描画の共通の窓口（段階4）。描画の部品（SpriteRenderer・SdfText・Renderer3D）は、ここだけを通して GPU に頼む
//   中身は D3D11 版（Gfx_D3D11.cpp）と GL 版（Gfx_GL.cpp）。構成で切り替える（Debug・Release ／ DebugGL・ReleaseGL）
//   ここには D3D の型も GL の型も出さない（部品の側は、どちらで動いているかを知らない）
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>
#include "GpuTypes.h"   // TextureRef（画像の持ち手）

struct SDL_Window;   // 窓（SDL3）。D3D11 版も GL 版も、この窓に描く

namespace Gfx
{
    // GPU と画面を用意する（main。窓を作った後、ゲームより先に）。width, height＝描く解像度
    bool Init(SDL_Window* window, int width, int height);
    void Shutdown();   // main（終わる時。ゲームを消した後）
    void Present();    // 描き終わった画面を窓に出す（main。1コマに1回）
    // 画面の上に、窓の大きさで直接描く（ImGui。main で Present の前に）。GL 版は、ここで画面を窓に写して、窓を描き先にする
    void BeginOverlay();
    // 画面（描く解像度の絵）の大きさを変える（GL 版だけ。ブラウザで窓の大きさが変わった時に main から。1コマの始めに）
    bool ResizeScreen(int width, int height);
    // 窓を作る前に（main）。窓に付ける印を返す（GL 版は SDL_WINDOW_OPENGL。作業机の種類も SDL に伝える。D3D11 版は 0）
    std::uint64_t PrepareWindow();

    // ---- バッファ（GPU に置く数字の並び） ----
    enum class BufferKind
    {
        Vertex,    // 頂点
        Index16,   // 頂点を使う順番（16bit）
        Uniform,   // シェーダーに渡す数字（D3D の定数バッファ／GL の uniform buffer）
    };
    struct Buffer;   // 中身は Gfx_D3D11.cpp / Gfx_GL.cpp だけが知っている
    struct BufferDeleter { void operator()(Buffer* b) const; };
    using BufferPtr = std::unique_ptr<Buffer, BufferDeleter>;   // 持ち主が消えると GPU からも消える

    // dynamic＝毎フレームのように何度も書き換える（作った後に変えないなら false）。init＝最初の中身（無ければ nullptr）
    BufferPtr CreateBuffer(BufferKind kind, size_t bytes, const void* init = nullptr, bool dynamic = false);
    void UpdateBuffer(Buffer* buffer, const void* data, size_t bytes);   // 中身を書き換える（bytes は作った大きさ以下）

    // ---- 画像（GPU に置いた絵。持ち手の TextureRef は GpuTypes.h） ----
    enum class TexFormat
    {
        RGBA8,   // 1画素 4byte（色＋透明度）。ふつうの画像.
        R8,      // 1画素 1byte（白黒）。字の一覧表
        BGRA8,   // 画面と同じ並び（Direct2D の文字も描ける）。描き先にする絵
        R11G11B10F, // 明るさ1以上も持てる色（透明度なし。HDR の後処理）
        Depth,   // 奥行き（32bit の小数）。描き先の奥行き。落ち影では、絵として「比べて読む」（Sampler::ShadowCompare）
    };
    struct TextureDeleter { void operator()(Texture* t) const; };
    using TexturePtr = std::unique_ptr<Texture, TextureDeleter>;   // 持ち主が消えると GPU からも消える

    // pixels＝最初の中身（0行目の先頭から、すき間なく並んだ画素。無ければ nullptr）。renderTarget＝描き先にもできる絵
    TexturePtr CreateTexture(int w, int h, TexFormat format, const void* pixels = nullptr, bool renderTarget = false);
    // pixels（0行目の先頭）のうち、y0 行目から y1 行目の手前までを送る。rowBytes＝1行の byte 数。y1 < 0 なら最後の行まで
    void UpdateTexture(Texture* texture, const void* pixels, int rowBytes, int y0 = 0, int y1 = -1);
    bool TextureSize(TextureRef texture, int& w, int& h);   // 大きさ（ピクセル）。texture が空なら false（w, h は 0）
    std::uintptr_t NativeHandle(TextureRef texture);        // ImGui に渡す値（D3D は SRV、GL は絵の番号）。Debug の編集ツール用

    // ---- 描き先（ふだんは画面。描き先にできる絵へ付け替えられる） ----
    void SetRenderTarget(TextureRef target);       // target＝描き先にできる絵（nullptr なら画面）。奥行きは使わない
    // 今の描き先・奥行き・ビューポートを覚えてから、target（奥行きは depth。nullptr なら使わない）にする
    void PushRenderTarget(TextureRef target, TextureRef depth = nullptr);
    // 今の描き先・奥行き・ビューポートを覚えてから、色は描かずに奥行き（depth）だけに描く（落ち影：光から見た深さ）
    void PushDepthTarget(TextureRef depth);
    void PopRenderTarget();                        // 覚えておいた描き先・奥行き・ビューポートに戻す
    void SetDepthTarget(TextureRef depth);         // 今の描き先はそのまま、奥行きだけ付け替える（nullptr なら外す）
    void ClearColor(float r, float g, float b, float a);   // 今の描き先を、この色で塗りつぶす
    void ClearDepth(TextureRef depth);             // 奥行きを一番奥（1.0）で消す
    // 今の描き先を dst に写す。dst が無い・大きさや並びが違えば、今の描き先に合わせて作り直す（remade に true）
    bool CopyCurrentTarget(TexturePtr& dst, bool* remade = nullptr);
    // 画面の絵（描く解像度。窓に出す前）を読み出す。rgba＝1画素 4byte（R, G, B, A）、0行目＝上。Debug の見比べ用（遅い）
    bool ReadScreen(std::vector<std::uint8_t>& rgba, int& w, int& h);
    void SetViewport(float x, float y, float w, float h);

    // 作った時の設定（描き先・シェーダー・バッファ・画像・描き方）を覚えておき、消える時に戻す
    //   ほかの描き方の途中で呼ばれても、周りの描画を壊さないように（SdfText）
    class StateGuard
    {
    public:
        StateGuard();
        ~StateGuard();
        StateGuard(const StateGuard&) = delete;
        StateGuard& operator=(const StateGuard&) = delete;
    private:
        struct Saved;
        std::unique_ptr<Saved> m_saved;
    };

    // ---- シェーダー（頂点シェーダーとピクセルシェーダーの組） ----
    enum class Format { Float1, Float2, Float3, Float4 };
    struct VertexAttr      // 頂点の中の1項目
    {
        const char* semantic;   // HLSL の意味の名前（"POSITION" など）。GL では並び順（location）が同じ番号になる
        int semanticIndex;
        Format format;
        int offset;             // 頂点の先頭から何 byte 目か
    };
    struct Program;
    // 一度だけ作って、Shutdown まで持ち続ける（同じ組をもう一度頼むと、作ったものを返す）。失敗したら nullptr
    const Program* GetProgram(const wchar_t* vsPath, const wchar_t* psPath, const VertexAttr* attrs, int attrCount);

    // ---- 描き方の設定（よく使う組み合わせに名前を付けて、ここで作っておく） ----
    enum class Blend
    {
        Alpha,       // 透明度で重ねる（色：src×a + dst×(1-a)、透明度：src + dst×(1-a)）
        AlphaOnly,   // 透明度だけを書く（色はそのまま。写した画面を不透明にする ScreenBreakFx）
        AlphaSrcA,   // 色は Alpha と同じ。透明度は描く物の透明度で上書き（3D の盤面・板）
        Additive,    // 光を足す（色：src×a + dst。下の模様を隠さない）。透明度は AlphaSrcA と同じ
        Opaque,      // 重ねずに上書き（光から見た深さを書く）
        Count
    };
    enum class Depth
    {
        Off,        // 奥行きを見ない・書かない
        Write,      // 手前の物だけ描き、奥行きも書く（同じ深さなら後から描いた物）
        ReadOnly,   // 手前の物だけ描くが、奥行きは書かない（半透明の物）
        Count
    };
    enum class Cull
    {
        None,    // 裏返し（伸び縮みで反転）でも消さない
        Count
    };
    enum class Sampler
    {
        LinearClamp,     // なめらかに読む・端は伸ばす
        LinearWrap,      // なめらかに読む・端でくり返す（ノイズを流す）
        ShadowCompare,   // 光から見た深さと比べてから混ぜる。絵の外は 1.0（＝影なし）。GL 版では落ち影のシェーダーと一緒に考える
        Count
    };
    enum Stage { VS = 1, PS = 2 };   // 数字をどちらのシェーダーに渡すか（GL では区別しない）

    // ---- 描く ----
    void SetProgram(const Program* program);                 // シェーダーと頂点の並び（三角形のリストとして描く）
    void SetVertexBuffer(const Buffer* buffer, int stride);  // stride＝頂点1つの byte 数
    void SetIndexBuffer(const Buffer* buffer);
    void SetUniform(int stages, int slot, const Buffer* buffer);   // stages＝VS|PS、slot＝HLSL の b番号
    void SetTexture(int slot, TextureRef texture);           // ピクセルシェーダーの t番号（nullptr なら外す）
    void SetSampler(int slot, Sampler sampler);              // ピクセルシェーダーの s番号
    void SetBlend(Blend blend);
    void SetDepth(Depth depth);
    void SetCull(Cull cull);
    void Draw(int vertexCount, int firstVertex = 0);         // 描く回数は PerfStats に数える（ここ1か所で）
    void DrawIndexed(int indexCount, int firstIndex = 0, int baseVertex = 0);
}
