#include "TextLayout.h"
#include <algorithm>
#include <cwchar>

namespace
{
    // 行の頭に置かない字（句読点・閉じかっこ・小さい字・のばす音・引用符など）
    const wchar_t* NO_START = L"、。，．・：；？！ー）〕］｝〉》」』】〙〗〟’”“‘ゝゞヽヾ々"
                              L"ぁぃぅぇぉっゃゅょゎァィゥェォッャュョヮヵヶ～)]},.!?:;%/";
    // 閉じかっこ・句読点（この後ろに + が来ても切らない）
    const wchar_t* CLOSE = L"、。，．）〕］｝〉》」』】〙〗〟,.)]}";
    // 行の終わりに置かない字（開きかっこ・引用符）
    const wchar_t* NO_END = L"（〔［｛〈《「『【〘〖〝‘“’”([{";

    bool In(const wchar_t* set, wchar_t c) { return c && wcschr(set, c) != nullptr; }
    bool IsSpace(wchar_t c) { return c == L' ' || c == L'\u3000' || c == L'\t'; }
    bool IsAscii(wchar_t c) { return c > L' ' && c < 0x7F; }
    bool IsAlpha(wchar_t c) { return (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z'); }
    bool IsWord(wchar_t c) { return IsAscii(c) || c == L'×'; }   // 英数字・記号のつながり（10、HP、x2、×3 など）は切らない

    // 英数字のつながりの中でも、切ってよい所（DirectWrite と同じ：HP｜+6、/｜HP、-｜HP）
    bool WordBreakOk(wchar_t prev, wchar_t next)
    {
        if (next == L'+' && IsAlpha(prev)) return true;
        if ((prev == L'/' || prev == L'-') && IsAlpha(next)) return true;
        return false;
    }
}

bool TextLayout::CanBreakBefore(wchar_t prev, wchar_t next)
{
    if (IsSpace(next)) return false;                // 空白は前の行の終わりに残す（次の行の頭に来ないように）
    if (next == L'-') return IsSpace(prev);         // ハイフンの前は、空白の後ろだけ切ってよい（-40G）
    if (next == L'―') return prev != L'―';          // ダッシュは2つ続きを離さない（「た｜――」はよい）
    if (next == L'…' || next == L'‥')               // 三点リーダーは、句読点・空白の後ろだけ（「だ。｜……」）
        return IsSpace(prev) || In(CLOSE, prev);
    if (In(NO_START, next)) return false;           // 空白の後ろでも、句読点や閉じかっこの前では切らない
    if (IsSpace(prev)) return true;                 // 空白の後ろは切ってよい
    if (In(NO_END, prev)) return false;
    if (IsWord(prev) && In(NO_END, next)) return false;    // 英数字と開きかっこの間は切らない（+1｜（ はだめ）
    if (next == L'+' && In(CLOSE, prev)) return false;     // 句読点と + の間は切らない（、｜+1 はだめ）
    if (IsWord(prev) && IsWord(next)) return WordBreakOk(prev, next);
    return true;                                    // 日本語どうし・日本語と英数字の間は、どこで切ってもよい
}

void TextLayout::Build(GlyphAtlas& atlas, const wchar_t* text, float size, FontRole role, float maxWidth)
{
    m_glyphs.clear();
    m_lines.clear();
    m_width = 0.0f;
    const float k = size / GlyphAtlas::BASE_PX;   // 基準px → 論理px
    m_lineHeight = atlas.LineHeight(role) * k;
    m_ascent = atlas.Ascent(role) * k;
    if (!text) text = L"";

    const size_t n = wcslen(text);
    m_items.clear();
    m_paraStart = 0;
    for (size_t i = 0; i <= n; ++i)
    {
        if (i == n || text[i] == L'\n') { LayoutParagraph(maxWidth); m_items.clear(); m_paraStart = (uint32_t)i + 1; continue; }
        const Glyph* g = atlas.Get(role, (uint32_t)text[i]);
        // 前の字との詰め（カーニング）は前の字の送りに足す。英数字と日本語の境目は詰めない（DirectWrite と同じ）
        if (g && !m_items.empty() && m_items.back().glyph && (m_items.back().ch < 0x80) == (text[i] < 0x80))
            m_items.back().advance += atlas.Kern(role, m_items.back().glyph->index, g->index) * k;
        m_items.push_back({ g, g ? g->advance * k : 0.0f, (uint32_t)i, text[i] });
    }
}

// 1段落を、幅に収まるように行に分ける
void TextLayout::LayoutParagraph(float maxWidth)
{
    size_t start = 0;
    float w = 0.0f;
    for (size_t j = 0; j < m_items.size(); ++j)
    {
        const Item& it = m_items[j];
        // はみ出す（空白ははみ出してよい：行末にぶら下げる）
        if (j > start && !IsSpace(it.ch) && w + it.advance > maxWidth + 0.01f)
        {
            size_t brk = j;   // brk の前で切る
            while (brk > start && !CanBreakBefore(m_items[brk - 1].ch, m_items[brk].ch)) --brk;
            if (brk == start) brk = j;   // 切ってよい所が無い（長い英単語など）→ ここで切る
            EmitLine(start, brk);
            start = brk;
            w = 0.0f;
            for (size_t m = start; m < j; ++m) w += m_items[m].advance;
        }
        w += it.advance;
    }
    EmitLine(start, m_items.size());   // 残り（空の段落も1行）
}

void TextLayout::EmitLine(size_t from, size_t to)
{
    LaidLine line;
    line.first = (uint32_t)m_glyphs.size();
    line.textStart = (from < to) ? m_items[from].index : m_paraStart;
    float x = 0.0f, lastInk = 0.0f;
    for (size_t i = from; i < to; ++i)
    {
        const Item& it = m_items[i];
        m_glyphs.push_back({ it.glyph, x, it.advance, it.index });
        x += it.advance;
        if (!IsSpace(it.ch)) lastInk = x;
    }
    line.count = (uint32_t)(to - from);
    line.width = lastInk;
    m_width = (std::max)(m_width, x);
    m_lines.push_back(line);
}
