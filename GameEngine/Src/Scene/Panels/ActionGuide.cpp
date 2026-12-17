#include "ActionGuide.h"
#include "UiContext.h"
#include "UiWindow.h"
#include "TextureManager.h"
#include "Audio.h"
#include "Se.h"
#include <algorithm>
#include <cmath>
using namespace DirectX;

namespace
{
    constexpr float OK_TIME = 0.9f;         // OK を出す秒（その後に次の手順）
    constexpr float BOX_W = 760.0f, BOX_H = 84.0f, BOX_H_NOTE = 110.0f;   // 指示の窓（右の敵の窓にかからない幅。目的の一文がある時は高く）
    constexpr float BOX_TOP = 52.0f, BOX_BOTTOM_GAP = 12.0f;               // 上の帯のすぐ下／画面の下から
    constexpr float DEMO_LOOP = 1.6f;       // 手本の手の動き1回の秒
    const XMFLOAT4 GOLD(1.0f, 0.85f, 0.3f, 1.0f);

    float Clamp01(float u) { return u < 0.0f ? 0.0f : (u > 1.0f ? 1.0f : u); }
    float Smooth(float u) { u = Clamp01(u); return u * u * (3.0f - 2.0f * u); }

    // 画面を暗くする（spots の所だけ抜く）。横の帯に分けて、帯ごとに spots の無い所を塗る
    void DimExcept(SpriteRenderer* sr, TextureRef white, float sw, float sh,
        const std::vector<URect>& spots, const XMFLOAT4& c)
    {
        std::vector<float> ys = { 0.0f, sh };
        for (auto& s : spots) { ys.push_back(s.y); ys.push_back(s.y + s.h); }
        std::sort(ys.begin(), ys.end());
        for (size_t i = 0; i + 1 < ys.size(); i++)
        {
            const float y0 = (std::max)(0.0f, ys[i]), y1 = (std::min)(sh, ys[i + 1]);
            if (y1 <= y0) continue;
            std::vector<std::pair<float, float>> holes;   // この帯で抜く横の範囲
            for (auto& s : spots) if (s.y < y1 && s.y + s.h > y0) holes.push_back({ s.x, s.x + s.w });
            std::sort(holes.begin(), holes.end());
            float x = 0.0f;
            for (auto& [a, b] : holes)
            {
                if (a > x) sr->DrawSprite(white, x, y0, a - x, y1 - y0, 0.0f, c);
                x = (std::max)(x, b);
            }
            if (x < sw) sr->DrawSprite(white, x, y0, sw - x, y1 - y0, 0.0f, c);
        }
    }

    // 手本の手（矢印のカーソル）。黒いふち → 白
    void DrawPointer(SpriteRenderer* sr, TextureRef white, float x, float y, bool press)
    {
        const float s = press ? 0.85f : 1.0f;
        auto shape = [&](float scale, const XMFLOAT4& c) {
            std::vector<XMFLOAT2> head = { { x, y }, { x + 17 * s, y + 16 * s }, { x, y + 23 * s } };                                    // 頭（時計回り）
            std::vector<XMFLOAT2> tail = { { x + 4 * s, y + 16 * s }, { x + 9 * s, y + 14 * s }, { x + 14 * s, y + 26 * s }, { x + 9 * s, y + 28 * s } };   // 柄
            const XMFLOAT2 pivot(x + 7 * s, y + 14 * s);
            sr->DrawPolygon(white, head, pivot, XMFLOAT2(0, 0), 0.0f, scale, c);
            sr->DrawPolygon(white, tail, pivot, XMFLOAT2(0, 0), 0.0f, scale, c);
        };
        shape(1.2f, XMFLOAT4(0.05f, 0.05f, 0.1f, 1.0f));
        shape(1.0f, XMFLOAT4(1, 1, 1, 1));
    }
}

void ActionGuide::Start(int stepCount)
{
    m_count = stepCount;
    m_step = stepCount > 0 ? 0 : -1;
    m_okTimer = 0.0f;
    m_finished = false;
}

void ActionGuide::Pass()
{
    if (!Active() || m_okTimer > 0.0f) return;
    m_okTimer = OK_TIME;
    Se::Play(Se::TurnPlayer);   // できた：プレイヤーターンと同じ音
}

bool ActionGuide::ConsumeFinished()
{
    const bool f = m_finished;
    m_finished = false;
    return f;
}

void ActionGuide::Finish()
{
    m_step = -1;
    m_okTimer = 0.0f;
    m_finished = true;
}

void ActionGuide::Update(float dt)
{
    if (!Active()) return;
    m_time += dt;
    if (m_okTimer > 0.0f && (m_okTimer -= dt) <= 0.0f)   // OK を見せ終わった → 次の手順
    {
        m_okTimer = 0.0f;
        if (++m_step >= m_count) Finish();
    }
}

URect ActionGuide::SkipRect() const
{
    return { m_box.x + m_box.w - 118.0f, m_box.y + m_box.h - 30.0f, 106.0f, 24.0f };
}

bool ActionGuide::SkipClicked(Point p, float screenW)
{
    (void)screenW;   // 窓の場所は Draw で決めた m_box
    if (!Active() || m_box.w <= 0.0f || !SkipRect().has(p)) return false;
    Audio::PlaySE("Assets/Sound/se/click.mp3");
    Finish();
    return true;
}

bool ActionGuide::InSpots(Point p, const std::vector<URect>& spots) const
{
    for (auto& s : spots) if (s.has(p)) return true;
    return false;
}

void ActionGuide::Draw(UiContext& ui, const wchar_t* text, const std::vector<URect>& spots, bool dim, const Demo& demo,
    const char* icon, const wchar_t* note, bool topOnly) const
{
    if (!Active()) return;
    TextureRef white = TextureManager::Get("white");
    const float sw = (float)ui.screenW, sh = (float)ui.screenH;
    const float pulse = 0.5f + 0.5f * sinf(m_time * 5.0f);

    // 照らす場所（少し広げる）。OK を出している間は暗幕も枠も出さない
    std::vector<URect> holes;
    for (auto& s : spots) holes.push_back({ s.x - 6.0f, s.y - 6.0f, s.w + 12.0f, s.h + 12.0f });
    ui.sprite->Begin();
    if (m_okTimer <= 0.0f)
    {
        if (dim) DimExcept(ui.sprite, white, sw, sh, holes, XMFLOAT4(0, 0, 0, 0.55f));
        for (auto& h : holes)
            UiWindow::Frame(ui.sprite, white, h.x, h.y, h.w, h.h, XMFLOAT4(GOLD.x, GOLD.y, GOLD.z, 0.55f + 0.45f * pulse));
    }
    // 指示の窓：上の帯のすぐ下。照らす場所に重なるなら画面の下へ（合成の上の枠などを隠さないように）。topOnly なら上のまま（戦闘：手札を隠さない）
    const float bh = note ? BOX_H_NOTE : BOX_H;
    const URect top = { sw / 2.0f - BOX_W / 2.0f, BOX_TOP + UiContext::TopPush(), BOX_W, bh };   // 指の時は帯が太い分だけ下げる
    auto overlaps = [&](const URect& r) {
        for (auto& h : holes) if (h.x < r.x + r.w && r.x < h.x + h.w && h.y < r.y + r.h && r.y < h.y + h.h) return true;
        return false;
    };
    m_box = (!topOnly && overlaps(top)) ? URect{ top.x, sh - bh - BOX_BOTTOM_GAP, BOX_W, bh } : top;
    const URect b = m_box;
    UiWindow::Draw(ui.sprite, white, b.x - 6.0f, b.y - 6.0f, b.w + 12.0f, b.h + 12.0f);
    UiWindow::Frame(ui.sprite, white, b.x - 6.0f, b.y - 6.0f, b.w + 12.0f, b.h + 12.0f, XMFLOAT4(GOLD.x, GOLD.y, GOLD.z, 0.8f), 2.0f);
    const float iconW = icon ? 64.0f : 0.0f;   // 窓の左に操作の絵（その分、文字を右へ）
    if (icon)
        if (auto tex = TextureManager::Get(icon)) ui.sprite->DrawSprite(tex, b.x + 14.0f, b.y + 10.0f, 56.0f, 56.0f, 0.0f, XMFLOAT4(1, 1, 1, 1));

    // 手本：手が動いて押す（くり返し）。ghost なら掴んだカードの影も一緒に動く
    if (demo.on && m_okTimer <= 0.0f)
    {
        const float k = fmodf(m_time, DEMO_LOOP) / DEMO_LOOP;
        const float mv = Smooth((k - 0.2f) / 0.55f);
        const float x = demo.from.x + (demo.to.x - demo.from.x) * mv, y = demo.from.y + (demo.to.y - demo.from.y) * mv;
        const bool press = demo.ghost ? (k > 0.15f && k < 0.8f) : (k > 0.75f && k < 0.9f);   // ドラッグは運ぶ間、クリックは着いてから押す
        if (press && demo.ghost) ui.sprite->DrawSprite(white, x - 35.0f, y - 49.0f, 70.0f, 98.0f, 0.0f, XMFLOAT4(1, 1, 1, 0.28f));
        DrawPointer(ui.sprite, white, x, y, press);
    }
    ui.sprite->End();

    ui.text->Begin();
    ui.text->DrawTextCentered(text, sw / 2.0f + iconW / 2.0f, b.y + 10.0f, b.w - 40.0f - iconW, 24.0f, Rgba(1, 1, 1));   // 窓の幅で中央に
    if (note) ui.text->DrawTextCentered(note, sw / 2.0f + iconW / 2.0f, b.y + 44.0f, b.w - 40.0f - iconW, 17.0f, Rgba(1.0f, 0.88f, 0.55f));   // 目的の一文
    wchar_t sub[64]; std::swprintf(sub, std::size(sub), L"手順 %d / %d　言われた操作をすると次へ進みます", m_step + 1, m_count);
    ui.text->DrawString(sub, b.x + 18.0f + iconW, b.y + b.h - 28.0f, 15.0f, Rgba(0.75f, 0.78f, 0.85f));
    const URect sk = SkipRect();
    const bool hov = sk.has(ui.input->GetMousePos());
    ui.text->DrawString(L"スキップ ▶", sk.x + 8.0f, sk.y + 2.0f, 16.0f,
        hov ? Rgba(1.0f, 0.9f, 0.5f) : Rgba(0.8f, 0.8f, 0.8f));

    // OK：できた瞬間に大きく出て縮み、最後に消える
    if (m_okTimer > 0.0f)
    {
        const float e = OK_TIME - m_okTimer;
        const float scale = 1.0f + 0.6f * (1.0f - Smooth(e / 0.15f));
        const float a = Clamp01(m_okTimer / 0.25f);
        const float size = 72.0f * scale;
        TextRenderer::RoleScope heading(*ui.text, FontRole::Heading);
        const TextSize os = ui.text->Measure(L"OK", size, FontRole::Heading);
        ui.text->DrawOutlinedText(L"OK", sw / 2.0f - os.width / 2.0f, sh * 0.47f - os.height / 2.0f, size,
            Rgba(GOLD.x, GOLD.y, GOLD.z, a), Rgba(0, 0, 0, a), 3.0f);
    }
    ui.text->End();
}
