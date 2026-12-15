#include "TextRenderer.h"
#include "PerfStats.h"
#include "DWriteText.h"   // 前の描き方（DirectWrite。D3D11 版だけ）

TextRenderer::TextRenderer() {}

// SDF の描き手（アトラス・シェーダー）は1つだけ作り、全部の TextRenderer で使い回す
//   TextRenderer は場面ごとに作り直されるので、各自で持つと、場面が変わるたびに
//   フォントの読み込み・シェーダーのコンパイル・字の形づくりをやり直してしまう
static std::shared_ptr<SdfText> SharedSdf()
{
    static std::weak_ptr<SdfText> s_shared;   // 誰も使わなくなったら消える（終了時に D3D より先に片付く）
    if (auto p = s_shared.lock()) return p;
    auto p = std::make_shared<SdfText>();
    if (!p->Init()) return nullptr;
    s_shared = p;
    return p;
}
TextRenderer::~TextRenderer() { Shutdown(); }

bool TextRenderer::Init(const Gpu&)
{
    if (DWriteText::Supported())   // D3D11 版だけ
    {
        m_dw = std::make_unique<DWriteText>();
        if (!m_dw->Init()) return false;   // 前と同じ：DirectWrite が作れなければ失敗
    }
    m_sdf = SharedSdf();   // 失敗しても DirectWrite で描ける（GL 版は DirectWrite が無いので、文字が出ない）
    m_sdfReady = (m_sdf != nullptr);
    if (!m_dw && s_sdfMode == 0) s_sdfMode = 1;   // DirectWrite が無ければ SDF で
    return m_sdfReady || m_dw != nullptr;
}

void TextRenderer::Shutdown()
{
    m_dw.reset();
}

void TextRenderer::Begin()
{
    PerfStats::TextBegin();
    if (m_dw) m_dw->Begin();
}

void TextRenderer::End()
{
    if (m_dw) m_dw->End();
    if (m_sdf) m_sdf->Flush(m_sdfTarget);   // ためた SDF の文字を1回で描く
    PerfStats::TextEnd();
}

void TextRenderer::SetTarget(TextureRef target)
{
    if (m_dw) m_dw->SetTarget(target);      // 描いている途中で切り替えたら、前の描き先を閉じる
    if (m_sdf) m_sdf->Flush(m_sdfTarget);   // ためた SDF の字も、前の描き先へ
    m_sdfTarget = target;
}

void TextRenderer::ToggleSdf()
{
    if (!m_sdfReady) { s_sdfMode = 0; return; }
    s_sdfMode = (s_sdfMode + 1) % 3;
    if (s_sdfMode == 0 && !m_dw) s_sdfMode = 1;   // DirectWrite が無い（GL 版）：飛ばす
}

void TextRenderer::SetStretch(float cx, float cy, float sx, float sy)
{
    m_sdfStretch = { cx, cy, sx, sy };
    if (m_dw) m_dw->SetStretch(cx, cy, sx, sy);
}

void TextRenderer::ClearStretch()
{
    m_sdfStretch = { 0, 0, 1, 1 };
    if (m_dw) m_dw->ClearStretch();
}

// 描いた時の大きさ（論理座標）
TextSize TextRenderer::Measure(const wchar_t* text, float size, FontRole role, float maxWidth)
{
    if (UsingSdf())   // SDF で描いている時は SDF の並べ方で測る（描いた位置と合うように）
    {
        const DirectX::XMFLOAT2 m = m_sdf->Measure(text, size, role, maxWidth);
        return TextSize{ m.x, m.y };
    }
    return m_dw ? m_dw->Measure(text, size, role, maxWidth) : TextSize{};
}

// 真っ白は少し温かい白に（金縁の UI になじませる）
Rgba TextRenderer::Warm(Rgba c)
{
    if (c.r >= 0.999f && c.g >= 0.999f && c.b >= 0.999f) { c.r = 0.95f; c.g = 0.9f; c.b = 0.8f; }
    return c;
}

// 自動の縁取り：文字色のαに合わせた黒。暗い文字（明るい紙の上のインク文字など）には付けない
void TextRenderer::AutoOutline(const Rgba& color, float size, Rgba& outline, float& thickness) const
{
    outline = Rgba(0.0f, 0.0f, 0.0f, color.a * 0.85f);
    float luma = color.r * 0.299f + color.g * 0.587f + color.b * 0.114f;
    if (!m_autoOutline || luma < 0.35f) { thickness = 0.0f; return; }
    thickness = (size * 0.06f > 1.0f) ? size * 0.06f : 1.0f;   // 大きい文字ほど太く
}

static DirectX::XMFLOAT4 ToF4(const Rgba& c) { return { c.r, c.g, c.b, c.a }; }

// SDF で描く時の共通部分：色・縁取り・伸び縮みを入れて並べる。s には置き方（枠・揃え・回転・種類）を入れて渡す
void TextRenderer::AddSdf(const wchar_t* text, float x, float y, float size, Rgba color,
    Rgba outline, float thickness, SdfText::Style s, const std::vector<TextSpan>* spans, bool warm)
{
    s.fill = ToF4(warm ? Warm(color) : color);
    s.outline = ToF4(outline);
    s.outlineWidth = thickness;
    s.stretch = m_sdfStretch;
    if (s_sdfMode == 2)   // 目印：SDF で描いた字は水色（範囲の色も付けない）
        s.fill = { 0.3f, 0.95f, 1.0f, s.fill.w };
    else if (spans && !spans->empty())
    {
        m_sdfSpans.clear();
        for (const TextSpan& sp : *spans) m_sdfSpans.push_back({ sp.start, sp.length, ToF4(Warm(sp.color)) });
        s.spans = &m_sdfSpans;
    }
    m_sdf->AddText(text, x, y, size, s);
}

void TextRenderer::DrawString(const wchar_t* text,
    float x, float y, float size, Rgba color,
    float rotation, float pivotX, float pivotY)
{
    Rgba ol; float t;
    AutoOutline(color, size, ol, t);
    DrawOutlinedText(text, x, y, size, color, ol, t, rotation, pivotX, pivotY);
}

void TextRenderer::DrawOutlinedText(const wchar_t* text,
    float x, float y, float size,
    Rgba color, Rgba outline, float thickness,
    float rotation, float pivotX, float pivotY, const std::vector<TextSpan>* spans)
{
    if (UsingSdf())
    {
        SdfText::Style s;
        s.role = m_role;   // 枠の幅は 500（下の DirectWrite と同じ）
        s.rotation = rotation; s.pivotX = pivotX; s.pivotY = pivotY;
        AddSdf(text, x, y, size, color, outline, thickness, s, spans);
        return;
    }
    if (m_dw) m_dw->Draw(text, { x, y, x + 500.0f, y + 200.0f, false, false, m_role }, size,
        Warm(color), outline, thickness, rotation, pivotX, pivotY, spans);
}

void TextRenderer::DrawTextSpans(const wchar_t* text, float x, float y, float width, float size,
    Rgba color, const std::vector<TextSpan>& spans)
{
    Rgba ol; float th;
    AutoOutline(color, size, ol, th);
    if (UsingSdf())
    {
        SdfText::Style s;
        s.role = m_role; s.boxWidth = width;
        AddSdf(text, x, y, size, color, ol, th, s, &spans);
        return;
    }
    if (m_dw) m_dw->Draw(text, { x, y, x + width, y + 4000.0f, false, false, m_role }, size,
        Warm(color), ol, th, 0.0f, 0.0f, 0.0f, &spans);
}

int TextRenderer::HitTestSpans(const wchar_t* text, float x, float y, float width, float size,
    const std::vector<TextSpan>& spans, float mx, float my)
{
    if (!text || spans.empty()) return -1;
    int pos = -1;
    if (UsingSdf())   // SDF で描いている時は SDF の並べ方で判定（描いた位置と合うように）
        pos = m_sdf->HitTest(text, size, m_role, width, mx - x, my - y);
    else if (m_dw)
        pos = m_dw->HitTest(text, size, m_role, width, mx - x, my - y);
    if (pos < 0) return -1;
    for (int i = 0; i < (int)spans.size(); i++)
        if ((uint32_t)pos >= spans[i].start && (uint32_t)pos < spans[i].start + spans[i].length) return i;
    return -1;
}

void TextRenderer::DrawTextBox(const wchar_t* text, float x, float y, float width, float size, Rgba color)
{
    Rgba ol; float th;
    AutoOutline(color, size, ol, th);
    if (UsingSdf())
    {
        SdfText::Style s;
        s.role = m_role; s.boxWidth = width;
        AddSdf(text, x, y, size, color, ol, th, s, nullptr);
        return;
    }
    if (m_dw) m_dw->Draw(text, { x, y, x + width, y + 4000.0f, false, false, m_role }, size,
        Warm(color), ol, th, 0.0f, 0.0f, 0.0f, nullptr);
}

void TextRenderer::DrawTextCentered(const wchar_t* text, float centerX, float y, float width,
    float size, Rgba color, float height)
{
    Rgba ol; float t;
    AutoOutline(color, size, ol, t);
    DrawOutlinedTextCentered(text, centerX, y, width, height, size, color, ol, t);
}

void TextRenderer::DrawOutlinedTextCenterH(const wchar_t* text, float centerX, float y, float width, float size,
    Rgba color, Rgba outline, float thickness,
    float rotation, float pivotX, float pivotY, const std::vector<TextSpan>* spans)
{
    if (UsingSdf())
    {
        SdfText::Style s;
        s.role = m_role; s.boxWidth = width; s.centerH = true;
        s.rotation = rotation; s.pivotX = pivotX; s.pivotY = pivotY;
        AddSdf(text, centerX - width / 2.0f, y, size, color, outline, thickness, s, spans);
        return;
    }
    if (m_dw) m_dw->Draw(text, { centerX - width / 2.0f, y, centerX + width / 2.0f, y + 200.0f, true, false, m_role }, size,
        Warm(color), outline, thickness, rotation, pivotX, pivotY, spans);
}

void TextRenderer::DrawOutlinedTextCentered(const wchar_t* text, float centerX, float y, float width, float height,
    float size, Rgba color, Rgba outline, float thickness)
{
    // 枠の中央に置く文字（ボタン・バナー・タイトル）は見出しのフォント
    const FontRole role = height > 0.0f ? FontRole::Heading : m_role;
    if (UsingSdf())
    {
        SdfText::Style s;
        s.role = role;
        s.boxWidth = width; s.centerH = true;
        s.centerV = height > 0.0f; s.boxHeight = height;
        AddSdf(text, centerX - width / 2.0f, y, size, color, outline, thickness, s, nullptr);
        return;
    }
    const float bottom = (height > 0.0f) ? y + height : y + 400.0f;
    if (m_dw) m_dw->Draw(text, { centerX - width / 2.0f, y, centerX + width / 2.0f, bottom, true, height > 0.0f, role }, size,
        Warm(color), outline, thickness, 0.0f, 0.0f, 0.0f, nullptr);
}

void TextRenderer::DrawTextGradientV(const wchar_t* text, float x, float y, float size,
    Rgba color, float aTop, float aBot)
{
    // 本体と縁取りで同じ上下グラデーション（縁取りも一緒に消えていく）
    Rgba ol; float t;
    AutoOutline(color, size, ol, t);
    if (UsingSdf())
    {
        SdfText::Style s;
        s.role = m_role;
        s.alphaTop = aTop; s.alphaBot = aBot; s.gradY0 = y; s.gradY1 = y + size;
        AddSdf(text, x, y, size, color, ol, t, s, nullptr, false);   // ここは今も温かい白にしていない（下と同じ）
        return;
    }
    if (m_dw) m_dw->DrawGradientV(text, x, y, size, m_role, color, ol, t, aTop, aBot);
}
