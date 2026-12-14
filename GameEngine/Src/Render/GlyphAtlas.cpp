#include "GlyphAtlas.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>

// stb_truetype の中身はここで1回だけコンパイルする（外のライブラリなので警告は出さない）
#pragma warning(push, 0)
#pragma warning(disable: 4819)   // 説明文に Shift-JIS で表せない記号がある（中身には関係ない）
#define STB_TRUETYPE_IMPLEMENTATION
#include "External/stb/stb_truetype.h"
#pragma warning(pop)

namespace
{
    // FontRole の順（本文・見出し）
    const char* FONT_FILES[2] = { "Assets/Font/MPLUS1p-Bold.ttf", "Assets/Font/NotoSerifJP-Bold.ttf" };

    bool ReadFile(const std::filesystem::path& path, std::vector<uint8_t>& out)   // path のまま開く（日本語の名前でも開ける）
    {
        std::ifstream f(path, std::ios::binary);
        if (!f) return false;
        out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
        return !out.empty();
    }

    constexpr float INF = 1e20f;

    // 1列の距離変換（Felzenszwalb & Huttenlocher の方法）
    //   f[i]：0 なら「ここが目的地」、INF なら「ちがう」（0〜1 の小数はふちの近さ）
    //   d[i]：一番近い目的地までの距離の2乗。「下から包む放物線」を1回なめるだけなので、マスの数に比例する時間で済む
    void Edt1D(const float* f, float* d, int n, int* v, float* z)
    {
        int k = 0;
        v[0] = 0; z[0] = -INF; z[1] = INF;
        for (int q = 1; q < n; ++q)
        {
            float s = ((f[q] + (float)q * q) - (f[v[k]] + (float)v[k] * v[k])) / (2.0f * q - 2.0f * v[k]);
            while (s <= z[k])
            {
                --k;
                s = ((f[q] + (float)q * q) - (f[v[k]] + (float)v[k] * v[k])) / (2.0f * q - 2.0f * v[k]);
            }
            ++k; v[k] = q; z[k] = s; z[k + 1] = INF;
        }
        k = 0;
        for (int q = 0; q < n; ++q)
        {
            while (z[k + 1] < q) ++k;
            d[q] = (float)(q - v[k]) * (q - v[k]) + f[v[k]];
        }
    }

    // 2次元の距離変換：縦の列ごと → 横の行ごと、の2回で済む
    void Edt2D(float* g, int w, int h, float* f, float* d, int* v, float* z)
    {
        for (int x = 0; x < w; ++x)
        {
            for (int y = 0; y < h; ++y) f[y] = g[y * w + x];
            Edt1D(f, d, h, v, z);
            for (int y = 0; y < h; ++y) g[y * w + x] = d[y];
        }
        for (int y = 0; y < h; ++y)
        {
            Edt1D(&g[y * w], d, w, v, z);
            memcpy(&g[y * w], d, sizeof(float) * w);
        }
    }

    // UTF-8 の文から、出てくる字（BMP の範囲）を集める
    void CollectUtf8(const std::vector<uint8_t>& s, std::set<uint32_t>& out)
    {
        for (size_t i = 0; i < s.size();)
        {
            const uint8_t c = s[i];
            uint32_t cp = 0; int len = 1;
            if (c < 0x80)              { cp = c; }
            else if ((c >> 5) == 0x6)  { cp = c & 0x1F; len = 2; }
            else if ((c >> 4) == 0xE)  { cp = c & 0x0F; len = 3; }
            else                       { i += ((c >> 3) == 0x1E) ? 4 : 1; continue; }   // 4byte（絵文字など）と壊れた byte は飛ばす
            if (i + len > s.size()) break;
            for (int k = 1; k < len; ++k) cp = (cp << 6) | (s[i + k] & 0x3F);
            if (cp > 0x20 && cp != 0xFEFF) out.insert(cp);
            i += len;
        }
    }
}

GlyphAtlas::GlyphAtlas() = default;
GlyphAtlas::~GlyphAtlas() = default;   // stbtt_fontinfo の中身が分かるここで消す

bool GlyphAtlas::Init()
{
    m_pixels.assign((size_t)SIZE * SIZE, 0);
    for (int i = 0; i < 2; ++i)
    {
        Font& f = m_fonts[i];
        if (!ReadFile(FONT_FILES[i], f.data)) return false;
        f.info = std::make_unique<stbtt_fontinfo>();
        if (!stbtt_InitFont(f.info.get(), f.data.data(), stbtt_GetFontOffsetForIndex(f.data.data(), 0))) return false;
        f.scale = stbtt_ScaleForMappingEmToPixels(f.info.get(), BASE_PX);   // DirectWrite と同じく「文字の大きさ＝em」
        int asc = 0, desc = 0, gap = 0;
        stbtt_GetFontVMetrics(f.info.get(), &asc, &desc, &gap);
        f.ascent = asc * f.scale;
        f.lineHeight = (asc - desc + gap) * f.scale;
    }
    m_ready = true;
    return true;
}

const Glyph* GlyphAtlas::Get(FontRole role, uint32_t codepoint)
{
    if (!m_ready) return nullptr;
    const uint64_t key = ((uint64_t)role << 32) | codepoint;
    auto it = m_glyphs.find(key);
    if (it != m_glyphs.end()) return &it->second;
    if (m_full) return nullptr;

    Font& f = m_fonts[(int)role];
    Glyph g;
    g.index = stbtt_FindGlyphIndex(f.info.get(), (int)codepoint);
    int adv = 0, lsb = 0;
    stbtt_GetGlyphHMetrics(f.info.get(), g.index, &adv, &lsb);
    g.advance = adv * f.scale;

    int w = 0, h = 0, xoff = 0, yoff = 0;
    if (MakeSdf(f, g.index, w, h, xoff, yoff))   // 空白など形の無い字は作らない（送りだけ持つ）
    {
        int px = 0, py = 0;
        if (!Place(w, h, px, py)) return nullptr;   // 満杯（描き終わった後に SdfText が Reset する）
        for (int row = 0; row < h; ++row)
            memcpy(&m_pixels[(size_t)(py + row) * SIZE + px], &m_sdf[(size_t)row * w], (size_t)w);

        g.u0 = (float)px / SIZE;        g.v0 = (float)py / SIZE;
        g.u1 = (float)(px + w) / SIZE;  g.v1 = (float)(py + h) / SIZE;
        g.x0 = (float)xoff;             g.y0 = (float)yoff;
        g.x1 = (float)(xoff + w);       g.y1 = (float)(yoff + h);
        m_dirtyY0 = (std::min)(m_dirtyY0, py);
        m_dirtyY1 = (std::max)(m_dirtyY1, py + h);
    }
    return &m_glyphs.emplace(key, g).first->second;
}

// 字の形を SDF にする
//   stbtt_GetGlyphSDF は1マスごとに字のふちの線を全部調べるので、漢字だと1字 1〜2ms かかる
//   ここでは ①ふつうに塗る（速い）→ ②塗った絵から距離変換 にして 1字 0.08ms ほど
//   ふちのマスは「どれだけ塗られているか」から、ふちまでの1マス未満の距離を見積もる（細かく塗り直さなくても精度が出る）
bool GlyphAtlas::MakeSdf(const Font& f, int glyph, int& w, int& h, int& xoff, int& yoff)
{
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    stbtt_GetGlyphBitmapBox(f.info.get(), glyph, f.scale, f.scale, &x0, &y0, &x1, &y1);
    if (x1 <= x0 || y1 <= y0) return false;
    w = (x1 - x0) + SPREAD * 2;   // まわりに距離を入れる分の余白
    h = (y1 - y0) + SPREAD * 2;
    xoff = x0 - SPREAD;
    yoff = y0 - SPREAD;
    const size_t n = (size_t)w * h;

    // ① 塗る（余白の内側に）
    m_bmp.assign(n, 0);
    stbtt_MakeGlyphBitmap(f.info.get(), &m_bmp[(size_t)SPREAD * w + SPREAD], x1 - x0, y1 - y0, w, f.scale, f.scale, glyph);

    // ② 外側の点は「一番近い内側まで」、内側の点は「一番近い外側まで」の距離を測る
    m_outer.resize(n); m_inner.resize(n);
    for (size_t i = 0; i < n; ++i)
    {
        const float a = m_bmp[i] / 255.0f;   // どれだけ塗られているか
        if (a >= 1.0f)      { m_outer[i] = 0.0f; m_inner[i] = INF; }
        else if (a <= 0.0f) { m_outer[i] = INF;  m_inner[i] = 0.0f; }
        else
        {
            const float d = 0.5f - a;        // ふちのマス：半分塗られていれば、ちょうどふち
            m_outer[i] = d > 0.0f ? d * d : 0.0f;
            m_inner[i] = d < 0.0f ? d * d : 0.0f;
        }
    }
    const int m = (std::max)(w, h);
    m_edtF.resize(m); m_edtD.resize(m); m_edtZ.resize((size_t)m + 1); m_edtV.resize(m);
    Edt2D(m_outer.data(), w, h, m_edtF.data(), m_edtD.data(), m_edtV.data(), m_edtZ.data());
    Edt2D(m_inner.data(), w, h, m_edtF.data(), m_edtD.data(), m_edtV.data(), m_edtZ.data());

    // ③ 0〜255 に（内側ほど大きい。ふち＝ONEDGE。1px＝PX_DIST）
    m_sdf.resize(n);
    for (size_t i = 0; i < n; ++i)
    {
        const float dist = sqrtf(m_inner[i]) - sqrtf(m_outer[i]);
        const float v = ONEDGE + dist * PX_DIST + 0.5f;
        m_sdf[i] = (uint8_t)(v < 0.0f ? 0.0f : (v > 255.0f ? 255.0f : v));
    }
    return true;
}

int GlyphAtlas::Prewarm(FontRole role, const char* folder)
{
    if (!m_ready) return 0;
    std::set<uint32_t> chars;
    std::error_code ec;
    for (auto& e : std::filesystem::recursive_directory_iterator(folder, ec))
    {
        if (e.path().extension() != ".json") continue;
        std::vector<uint8_t> bytes;
        if (ReadFile(e.path(), bytes)) CollectUtf8(bytes, chars);
    }
    int made = 0;
    for (uint32_t cp : chars)
        if (Get(role, cp)) ++made;
    return made;
}

void GlyphAtlas::Reset()
{
    m_glyphs.clear();
    std::fill(m_pixels.begin(), m_pixels.end(), (uint8_t)0);
    m_penX = 1; m_penY = 1; m_rowH = 0;
    m_full = false;
    m_dirtyY0 = 0; m_dirtyY1 = SIZE;   // 全部送り直す
}

float GlyphAtlas::Kern(FontRole role, int a, int b) const
{
    const Font& f = m_fonts[(int)role];
    return stbtt_GetGlyphKernAdvance(f.info.get(), a, b) * f.scale;
}

bool GlyphAtlas::Place(int w, int h, int& x, int& y)
{
    if (m_penX + w + 1 > SIZE) { m_penX = 1; m_penY += m_rowH + 1; m_rowH = 0; }   // この段は埋まった → 下の段へ
    if (m_penY + h + 1 > SIZE) { m_full = true; return false; }
    x = m_penX; y = m_penY;
    m_penX += w + 1;                     // 隣の字とにじまないよう 1px あける
    m_rowH = (std::max)(m_rowH, h);
    return true;
}
