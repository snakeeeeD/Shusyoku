#pragma once
#include <cstdint>
#include <vector>
#include "GlyphAtlas.h"

// 文字の並べ方（どの字を、どの行の、どこに置くか）
//   ・折り返し：幅を超えたら、切ってよい所（禁則を守る所）まで戻って次の行へ
//   ・描く（SdfText）・大きさを測る（Measure）・クリックの判定（HitTest）が全部これを使う → 位置がずれない
//   ・D3D を使わない（ブラウザ版でもそのまま使う）
struct LaidGlyph
{
    const Glyph* glyph;   // 形（空白などは形なし）
    float x;              // 行の左端から（論理px）
    float advance;        // 次の字までの送り（論理px。カーニング込み）
    uint32_t index;       // 文の何文字目か（色の範囲・クリックの判定に使う）
};

struct LaidLine
{
    uint32_t first = 0, count = 0;   // glyphs の何番目から何字
    uint32_t textStart = 0;          // 文の何文字目から始まる行か（空の行でも分かるように）
    float width = 0.0f;              // 行末の空白を除いた幅（揃えに使う）
};

class TextLayout
{
public:
    // maxWidth を超えたら折り返す。'\n' は必ず改行
    void Build(GlyphAtlas& atlas, const wchar_t* text, float size, FontRole role, float maxWidth);

    const std::vector<LaidGlyph>& Glyphs() const { return m_glyphs; }
    const std::vector<LaidLine>& Lines() const { return m_lines; }
    float LineHeight() const { return m_lineHeight; }
    float Ascent() const { return m_ascent; }      // 行の上から文字の足元（ベースライン）まで
    float Width() const { return m_width; }        // 一番長い行（行末の空白も含む）
    float Height() const { return m_lineHeight * (m_lines.empty() ? 1 : (float)m_lines.size()); }

    // 枠の中で揃えた時の、その行の左端（中央揃えなら真ん中に寄せる）
    float LineLeft(const LaidLine& line, float boxWidth, bool centerH) const
    {
        return centerH ? (boxWidth - line.width) * 0.5f : 0.0f;
    }

    static bool CanBreakBefore(wchar_t prev, wchar_t next);   // prev と next の間で改行してよいか（禁則）

private:
    struct Item { const Glyph* glyph; float advance; uint32_t index; wchar_t ch; };
    void LayoutParagraph(float maxWidth);
    void EmitLine(size_t from, size_t to);

    std::vector<Item> m_items;   // 今の段落（改行までの1かたまり）
    std::vector<LaidGlyph> m_glyphs;
    std::vector<LaidLine> m_lines;
    uint32_t m_paraStart = 0;    // 今の段落が文の何文字目から始まるか
    float m_lineHeight = 0.0f, m_ascent = 0.0f, m_width = 0.0f;
};
