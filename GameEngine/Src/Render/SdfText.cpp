#include "SdfText.h"
#include "PerfStats.h"
#include "RenderConfig.h"
#include "ShaderCache.h"   // シェーダーは一度だけ作って使い回す
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <iterator>

using namespace DirectX;

bool SdfText::Init()
{
    if (!m_atlas.Init()) return false;
    m_atlas.Prewarm(FontRole::Body, "Assets");   // json に出てくる字（約1000字、0.1秒ほど）を先に作る → 初めて出る字で引っかからない

    // シェーダー（頂点の並び：位置・アトラスの位置・本体の色・縁取りの色・縁取りの太さ）
    const Gfx::VertexAttr layout[] =
    {
        { "POSITION", 0, Gfx::Format::Float2, (int)offsetof(Vertex, pos) },
        { "TEXCOORD", 0, Gfx::Format::Float2, (int)offsetof(Vertex, uv) },
        { "COLOR",    0, Gfx::Format::Float4, (int)offsetof(Vertex, fill) },
        { "COLOR",    1, Gfx::Format::Float4, (int)offsetof(Vertex, outline) },
        { "TEXCOORD", 1, Gfx::Format::Float1, (int)offsetof(Vertex, outlinePx) },
    };
    m_program = Gfx::GetProgram(L"Shaders/SdfText_VS.hlsl", L"Shaders/SdfText_PS.hlsl", layout, (int)std::size(layout));
    if (!m_program) return false;

    // 頂点（毎回書き換える）と、並び順（四角1つ＝三角形2つ。字の数ぶん先に作っておく）
    m_vb = Gfx::CreateBuffer(Gfx::BufferKind::Vertex, sizeof(Vertex) * 4 * MAX_QUADS, nullptr, true);

    std::vector<uint16_t> idx((size_t)MAX_QUADS * 6);
    for (int q = 0; q < MAX_QUADS; ++q)
    {
        const uint16_t b = (uint16_t)(q * 4);
        const uint16_t quad[6] = { b, (uint16_t)(b + 1), (uint16_t)(b + 2), (uint16_t)(b + 2), (uint16_t)(b + 1), (uint16_t)(b + 3) };
        memcpy(&idx[(size_t)q * 6], quad, sizeof(quad));
    }
    m_ib = Gfx::CreateBuffer(Gfx::BufferKind::Index16, idx.size() * sizeof(uint16_t), idx.data());

    // 論理座標（1280x720）→ 画面。ビューポートを実解像度にしておけば、GPU が引き伸ばす（SpriteRenderer と同じ）
    XMMATRIX proj = XMMatrixTranspose(XMMatrixOrthographicOffCenterLH(0.0f, (float)LOGICAL_WIDTH, (float)LOGICAL_HEIGHT, 0.0f, 0.0f, 1.0f));
    m_cb = Gfx::CreateBuffer(Gfx::BufferKind::Uniform, sizeof(XMMATRIX), &proj);
    if (!m_vb || !m_ib || !m_cb) return false;

    // アトラス（1byte の白黒画像。値＝ふちからの距離）
    if (!m_atlasTex.Create(GlyphAtlas::SIZE, GlyphAtlas::SIZE, DynamicTexture::Format::R8)) return false;

    // 読み方・重ね方・奥行き・裏返しは、Draw で Gfx に名前で頼む
    //   読み方はなめらかに（距離はなめらかに補間できる＝SDF が拡大に強い理由）、重ね方は SpriteRenderer と同じ半透明、
    //   奥行きは見ない、裏返し（伸び縮みで反転）でも消えないように

    m_verts.reserve((size_t)MAX_QUADS * 4);
    m_ready = true;
    return true;
}

void SdfText::AddText(const wchar_t* text, float x, float y, float size, const Style& s)
{
    if (!m_ready || !text || size <= 0.0f) return;
    const float k = size / GlyphAtlas::BASE_PX;                   // 基準px → 論理px
    const float outlinePx = (s.outlineWidth > 0.0f && s.outline.w > 0.0f) ? s.outlineWidth / k : 0.0f;
    m_layout.Build(m_atlas, text, size, s.role, s.boxWidth);

    float top = y;
    if (s.centerV) top += (s.boxHeight - m_layout.Height()) * 0.5f;   // はみ出す時は上下に同じだけ（DirectWrite と同じ）
    float baseline = top + m_layout.Ascent();                         // 1行目の文字の足元
    const auto& glyphs = m_layout.Glyphs();
    for (const LaidLine& line : m_layout.Lines())
    {
        const float left = x + m_layout.LineLeft(line, s.boxWidth, s.centerH);
        for (uint32_t i = line.first; i < line.first + line.count; ++i)
        {
            const LaidGlyph& lg = glyphs[i];
            if (!lg.glyph || !lg.glyph->HasShape()) continue;
            XMFLOAT4 fill = s.fill;
            if (s.spans)   // 範囲の色（重なったら後の範囲が勝つ。DirectWrite と同じ）
                for (const Span& sp : *s.spans)
                    if (lg.index >= sp.start && lg.index < sp.start + sp.length) fill = sp.color;
            PushQuad(*lg.glyph, left + lg.x, baseline, k, s, fill, outlinePx);
        }
        baseline += m_layout.LineHeight();
    }
}

DirectX::XMFLOAT2 SdfText::Measure(const wchar_t* text, float size, FontRole role, float maxWidth)
{
    if (!m_ready || !text) return XMFLOAT2(0.0f, 0.0f);
    m_layout.Build(m_atlas, text, size, role, maxWidth);
    return XMFLOAT2(m_layout.Width(), m_layout.Height());
}

int SdfText::HitTest(const wchar_t* text, float size, FontRole role, float width, float mx, float my)
{
    if (!m_ready || !text || mx < 0.0f || my < 0.0f) return -1;
    m_layout.Build(m_atlas, text, size, role, width);
    const auto& lines = m_layout.Lines();
    const size_t row = (size_t)(my / m_layout.LineHeight());
    if (row >= lines.size()) return -1;
    const LaidLine& line = lines[row];
    for (uint32_t i = line.first; i < line.first + line.count; ++i)
    {
        const LaidGlyph& lg = m_layout.Glyphs()[i];
        if (mx >= lg.x && mx < lg.x + lg.advance) return (int)lg.index;
    }
    return -1;   // 行の右の空き
}

void SdfText::PushQuad(const Glyph& g, float penX, float baseline, float k, const Style& s,
    const XMFLOAT4& fill, float outlinePx)
{
    // 回転（手札の傾き）→ 伸び縮み、の順に動かす（DirectWrite で描いていた時と同じ順）
    const float c = cosf(s.rotation), sn = sinf(s.rotation);
    auto place = [&](float px, float py)
    {
        if (s.rotation != 0.0f)
        {
            const float dx = px - s.pivotX, dy = py - s.pivotY;
            px = s.pivotX + dx * c - dy * sn;
            py = s.pivotY + dx * sn + dy * c;
        }
        px = s.stretch.x + (px - s.stretch.x) * s.stretch.z;
        py = s.stretch.y + (py - s.stretch.y) * s.stretch.w;
        return XMFLOAT2(px, py);
    };
    // 上下のグラデーション：頂点ごとに濃さを決める（四角の中は GPU がなめらかにつなぐ）
    auto vert = [&](float px, float py, float u, float v)
    {
        XMFLOAT4 f = fill, o = s.outline;
        if (s.gradY1 > s.gradY0)
        {
            const float t = (std::min)(1.0f, (std::max)(0.0f, (py - s.gradY0) / (s.gradY1 - s.gradY0)));
            const float a = s.alphaTop + (s.alphaBot - s.alphaTop) * t;
            f.w *= a; o.w *= a;
        }
        m_verts.push_back({ place(px, py), XMFLOAT2(u, v), f, o, outlinePx });
    };
    const float l = penX + g.x0 * k, r = penX + g.x1 * k;
    const float t = baseline + g.y0 * k, b = baseline + g.y1 * k;
    vert(l, t, g.u0, g.v0);   // 左上
    vert(r, t, g.u1, g.v0);   // 右上
    vert(l, b, g.u0, g.v1);   // 左下
    vert(r, b, g.u1, g.v1);   // 右下
}

// 新しく作った字の行だけ GPU へ送る（毎回 4MB 全部は送らない）
void SdfText::UploadAtlas()
{
    if (!m_atlas.Dirty()) return;
    m_atlasTex.Upload(m_atlas.Pixels(), GlyphAtlas::SIZE, m_atlas.DirtyY0(), m_atlas.DirtyY1());
    m_atlas.ClearDirty();
}

void SdfText::Flush(TextureRef target)
{
    if (!m_ready) return;
    if (!m_verts.empty()) Draw(target);
    // 満杯になっていたら、描き終わった今のうちに空にする（次のコマから、使う字だけ作り直す）
    if (m_atlas.Full()) m_atlas.Reset();
}

void SdfText::Draw(TextureRef target)
{
    Gfx::StateGuard guard;   // ここを抜ける時に元の設定へ戻る（文字を描いても周りの描画を壊さない）
    UploadAtlas();

    Gfx::SetProgram(m_program);
    Gfx::SetVertexBuffer(m_vb.get(), sizeof(Vertex));
    Gfx::SetIndexBuffer(m_ib.get());
    Gfx::SetUniform(Gfx::VS, 0, m_cb.get());
    Gfx::SetTexture(0, m_atlasTex.Texture());
    Gfx::SetSampler(0, Gfx::Sampler::LinearClamp);
    Gfx::SetBlend(Gfx::Blend::Alpha);
    Gfx::SetDepth(Gfx::Depth::Off);
    Gfx::SetCull(Gfx::Cull::None);
    Gfx::SetRenderTarget(target);   // ふだんは画面（カードを絵にまとめる時はその絵）
    Gfx::SetViewport(0.0f, 0.0f, (float)g_renderWidth, (float)g_renderHeight);

    const size_t quads = m_verts.size() / 4;
    for (size_t first = 0; first < quads; first += MAX_QUADS)   // 多すぎる時だけ分ける（ふだんは1回）
    {
        const size_t n = (std::min)(quads - first, (size_t)MAX_QUADS);
        Gfx::UpdateBuffer(m_vb.get(), &m_verts[first * 4], n * 4 * sizeof(Vertex));
        Gfx::DrawIndexed((int)(n * 6));
    }
    m_verts.clear();
}
