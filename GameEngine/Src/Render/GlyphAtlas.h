#pragma once
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>
#include "FontRole.h"

struct stbtt_fontinfo;   // stb_truetype のフォント情報（中身は GlyphAtlas.cpp だけが知っていればよい）

// 1文字の形（グリフ）をアトラスのどこに置いたか
struct Glyph
{
    float u0 = 0, v0 = 0, u1 = 0, v1 = 0;   // アトラスの中の位置（0〜1）
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;   // ペン位置（ベースライン上）から見た四角（基準px。y は下が正）
    float advance = 0;                      // 次の字までの送り（基準px）
    int   index = 0;                        // フォントの中の番号（字の組み合わせの詰め＝カーニングに使う）
    bool  HasShape() const { return x1 > x0; }   // 空白など形の無い字は false（送りだけ）
};

// 文字の形を SDF にして、1枚の大きな画像（アトラス）に詰めていく
//   ・SDF：各点に「文字のふちまでの距離」を入れる。描く時にシェーダーが境目を決めるので、どの大きさでもくっきり
//   ・使った字だけその場で作る（日本語は種類が多いので、全部は作らない）
//   ・D3D を使わない（CPU の画像だけ持つ）。GPU へ送るのは描く側（SdfText）→ ブラウザ版でもそのまま使える
class GlyphAtlas
{
public:
    static constexpr int   SIZE    = 2048;    // アトラスの一辺（1byte × 2048 × 2048 = 4MB）
    static constexpr float BASE_PX = 32.0f;   // この大きさで SDF を作る（どの大きさで描く時もこれを伸び縮み）
    static constexpr int   SPREAD  = 8;       // ふちから何px先まで距離を入れるか（＝縁取りの太さの上限、基準px）
    static constexpr int   ONEDGE  = 128;     // ふちの値（0〜255。内側ほど大きい）
    static constexpr float PX_DIST = (float)ONEDGE / SPREAD;   // 基準1pxが値いくつか（16）

    GlyphAtlas();
    ~GlyphAtlas();
    bool Init();                                         // フォントを読む
    const Glyph* Get(FontRole role, uint32_t codepoint); // 無ければ作って詰める（満杯なら nullptr）
    int  Prewarm(FontRole role, const char* folder);     // folder の .json に出てくる字を先に作る（作った数を返す）
    void Reset();                                        // 全部空にする（満杯の時。返したポインタは使えなくなる）
    float Kern(FontRole role, int a, int b) const;       // 字の組み合わせの詰め（基準px）
    float Ascent(FontRole role) const     { return m_fonts[(int)role].ascent; }       // ベースラインから上（基準px）
    float LineHeight(FontRole role) const { return m_fonts[(int)role].lineHeight; }   // 1行の高さ（基準px）
    bool  Full() const { return m_full; }

    // 前回 GPU へ送ってから書き足した行（送り直す範囲）
    bool Dirty() const { return m_dirtyY1 > m_dirtyY0; }
    int  DirtyY0() const { return m_dirtyY0; }
    int  DirtyY1() const { return m_dirtyY1; }
    void ClearDirty() { m_dirtyY0 = SIZE; m_dirtyY1 = 0; }
    const uint8_t* Pixels() const { return m_pixels.data(); }

private:
    struct Font
    {
        std::vector<uint8_t> data;   // ttf の中身（stb_truetype はこれを読みながら使うので、持ち続ける）
        std::unique_ptr<stbtt_fontinfo> info;
        float scale = 1.0f;          // フォントの単位 → 基準px
        float ascent = 0.0f, lineHeight = 0.0f;
    };
    bool Place(int w, int h, int& x, int& y);   // 空いている所を探す（左から詰めて、行が埋まったら下の段へ）
    // 字の形を SDF にする（m_sdf に w×h。xoff/yoff はペン位置から見た左上）。形の無い字は false
    bool MakeSdf(const Font& f, int glyph, int& w, int& h, int& xoff, int& yoff);

    Font m_fonts[2];
    std::unordered_map<uint64_t, Glyph> m_glyphs;   // (種類, 文字) → 置いた場所。要素の場所は動かない（返したポインタが使える）
    std::vector<uint8_t> m_pixels;
    // MakeSdf の作業用（使い回して、字ごとの確保をしない）
    std::vector<uint8_t> m_bmp, m_sdf;
    std::vector<float> m_outer, m_inner, m_edtF, m_edtD, m_edtZ;
    std::vector<int> m_edtV;
    int  m_penX = 1, m_penY = 1, m_rowH = 0;
    int  m_dirtyY0 = SIZE, m_dirtyY1 = 0;
    bool m_ready = false, m_full = false;
};
