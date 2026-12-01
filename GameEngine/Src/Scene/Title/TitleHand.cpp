#include "TitleHand.h"
#include "SpriteRenderer.h"
#include "TextRenderer.h"
#include "TextureManager.h"
#include "AnimTune.h"
#include "Cursor.h"
#include "Se.h"
#include <algorithm>
#include <cmath>

namespace
{
    const float CARD_SCALE = 1.3f;       // 戦闘の手札より大きく
    const float RAISE = 48.0f;           // 説明が見えるよう、ふだんの位置を上げる
    const float SPACING = 124.0f * CARD_SCALE;   // カードの間隔（題名が隠れないよう、戦闘の手札より広い）
    const float BACK = 0.12f;            // 表に返る秒数
    const float DEAL_INTERVAL = 0.11f;   // 1枚ずつ配る・戻す間隔
}

void TitleHand::Init(ID3D11Device* device, ID3D11DeviceContext* context, float screenW, float screenH, bool hasSave)
{
    m_burn.Init(device, context);
    m_w = screenW; m_h = screenH;
    m_items = {
        { TitleMenu::NewGame,  CardType::Attack, "intent_attack",  L"はじめから", L"新しい旅に\n出る" },
        { TitleMenu::Continue, CardType::Move,   "intent_move",    L"つづきから", L"前の続きから\n再開する" },
        { TitleMenu::Quick,    CardType::Power,  "intent_energy",  L"クイック",   L"5分で遊べる\n短い旅" },
        { TitleMenu::Settings, CardType::Skill,  "intent_upgrade", L"設定",       L"音や画面を\n変える" },
        { TitleMenu::Quit,     CardType::Status, "intent_curse",   L"終了",       L"ゲームを\nやめる" },
    };
    if (!hasSave)
        m_items.erase(std::remove_if(m_items.begin(), m_items.end(),
            [](const Item& it) { return it.menu == TitleMenu::Continue; }), m_items.end());
    for (auto& it : m_items) { it.anim.currentX = -160.0f; it.anim.currentY = m_h; it.anim.currentRot = -0.6f; }
    m_out = m_goalOut = 0; m_dealTimer = 0.0f; m_hover = -1;
}

HandMotion::Pose TitleHand::Goal(int i) const
{
    HandMotion::Pose goal = HandMotion::Slot(i, (int)m_items.size(), m_hover, -1, m_w, m_h, SPACING);
    goal.scale *= CARD_SCALE;
    if (i != m_hover) goal.y -= RAISE;
    return goal;
}

void TitleHand::DealNow()
{
    m_out = m_goalOut = (int)m_items.size();
    m_hover = -1;
    for (int i = 0; i < m_out; i++)
    {
        const HandMotion::Pose g = Goal(i);
        CardAnimState& a = m_items[i].anim;
        a.currentX = g.x; a.currentY = g.y; a.currentScale = g.scale; a.currentRot = g.rot;
        HandMotion::Rest(a);
    }
}

void TitleHand::Pick(TitleMenu menu, PickEnd end)
{
    for (int i = 0; i < (int)m_items.size(); i++)
        if (m_items[i].menu == menu) { m_pick = i; m_pickFrom = { m_items[i].anim.currentX, m_items[i].anim.currentY }; }
    m_pickT = 0.0f; m_pickEnd = end; m_hover = -1;
}

void TitleHand::Unpick()
{
    if (m_pick >= 0) HandMotion::Rest(m_items[m_pick].anim);
    m_back = (m_pickEnd == PickEnd::Flip) ? m_pick : -1;
    m_backT = 0.0f;
    m_pick = -1;
}

URect TitleHand::PickRect() const
{
    URect r{};
    if (m_pick >= 0) { const CardAnimState& a = m_items[m_pick].anim; CardVisual::GetRect(a.currentX, a.currentY, a.currentScale, r.x, r.y, r.w, r.h); }
    return r;
}

void TitleHand::Update(float dt, POINT mouse, bool live, XMFLOAT2 hero)
{
    const int n = (int)m_items.size();
    dt = (std::min)(dt, 0.03f);

    // 1枚ずつ配る・戻す
    m_dealTimer -= dt;
    if (m_out != m_goalOut && m_dealTimer <= 0.0f)
    {
        m_dealTimer = DEAL_INTERVAL;
        m_out += (m_out < m_goalOut) ? 1 : -1;
        Se::Play(Se::CardFly, 0.05f, 0.6f);
    }

    // ホバー：上に描かれている（右の）カードから調べる。配っている途中は反応しない
    int hover = -1;
    if (m_pick >= 0) m_pickT += dt;
    if (m_back >= 0 && (m_backT += dt) >= BACK) m_back = -1;
    if (live && AllOut() && m_pick < 0 && m_back < 0)
        for (int i = n - 1; i >= 0 && hover < 0; i--)
        {
            float x, y, w, h;
            CardVisual::GetRect(m_items[i].anim.currentX, m_items[i].anim.currentY, m_items[i].anim.currentScale, x, y, w, h);
            if (mouse.x >= x && mouse.x <= x + w && mouse.y >= (std::min)(y, m_h - CardVisual::CARD_HIDE_Y_OFFSET - 20.0f - RAISE)) hover = i;
        }
    if (hover != m_hover && hover >= 0)
    {
        Audio::PlaySE("Assets/Sound/se/hover.mp3");
        HandMotion::Kick(m_items[hover].anim, g_animTune.titleSpring);
    }
    m_hover = hover;

    for (int i = 0; i < n; i++)
    {
        HandMotion::Pose goal = Goal(i);
        if (i == m_pick)   // 選んだ1枚：曲線で真ん中へ → 主人公へ吸い込まれる
        {
            CardAnimState& a = m_items[i].anim;
            float u = (std::min)(1.0f, m_pickT / PICK_COME); u = u * u * (3.0f - 2.0f * u);
            const float cx = m_w / 2.0f - CardVisual::CARD_W / 2.0f, cy = m_h * 0.53f - CardVisual::CARD_H / 2.0f;
            const float mx = (m_pickFrom.x + cx) / 2.0f, my = cy - 120.0f;
            a.currentX = (1 - u) * (1 - u) * m_pickFrom.x + 2 * (1 - u) * u * mx + u * u * cx;
            a.currentY = (1 - u) * (1 - u) * m_pickFrom.y + 2 * (1 - u) * u * my + u * u * cy;
            a.currentScale = 1.82f + 0.2f * u; a.currentRot = 0.0f;
            float k = (std::max)(0.0f, (std::min)(1.0f, (m_pickT - PICK_COME) / PICK_END));
            if (m_pickEnd == PickEnd::ToHero && k > 0.0f)
            {
                k *= k;
                a.currentX += (hero.x - CardVisual::CARD_W / 2.0f - a.currentX) * k;
                a.currentY += (hero.y - CardVisual::CARD_H / 2.0f - a.currentY) * k;
                a.currentScale *= 1.0f - 0.9f * k;
            }
            continue;
        }
        if (m_pick >= 0) { goal.y = m_h + 120.0f; goal.scale = CARD_SCALE; }   // 残りは下へ去る
        if (i >= m_out) goal = { -160.0f, m_h, 0.8f, -0.6f };   // まだ配っていない：左下の画面の外（山札の方）
        HandMotion::Follow(m_items[i].anim, goal, HandMotion::SPEED, dt, g_animTune.titleSpring);
    }
}

void TitleHand::Draw(SpriteRenderer* sr, TextRenderer* tr, Renderer3D* r3d, float time)
{
    for (int i = 0; i < (int)m_items.size(); i++)
        if (i != m_hover && i != m_pick && i != m_back) DrawOne(sr, tr, m_items[i], time);
    if (m_back >= 0) DrawFlipped(sr, tr, m_items[m_back], time, sinf(m_backT / BACK * 1.5708f));
    if (m_pick >= 0)
    {
        const Item& it = m_items[m_pick];
        const float t = m_pickT - PICK_COME, k = (std::max)(0.0f, t / PICK_END);
        if (m_pickEnd == PickEnd::Burn && t > 0.0f)   // 終了：廃棄と同じ焼け方
        {
            if (t < PICK_BURN && m_burn.BeginCapture(tr))
            {
                DrawOne(sr, tr, it, time, false);
                m_burn.EndCapture(tr);
                float x, y, w, h; CardVisual::GetRect(it.anim.currentX, it.anim.currentY, it.anim.currentScale, x, y, w, h);
                m_burn.Draw(r3d, x - 4.0f, y - 4.0f, w + 8.0f, h + 8.0f, t / PICK_BURN, 1.7f);
            }
        }
        else if (k < 1.0f)
        {
            DrawFlipped(sr, tr, it, time, (m_pickEnd == PickEnd::Flip) ? cosf(k * 1.5708f) : 1.0f);   // 設定：裏返る
        }
    }
    if (m_hover >= 0)
    {
        DrawOne(sr, tr, m_items[m_hover], time);   // ホバー中のカードは一番上
        Cursor::Request(CursorKind::Hover);
    }
}

// 横に縮めて描く（裏返る途中。sx＝横の割合）
void TitleHand::DrawFlipped(SpriteRenderer* sr, TextRenderer* tr, const Item& it, float time, float sx) const
{
    float x, y, w, h; CardVisual::GetRect(it.anim.currentX, it.anim.currentY, it.anim.currentScale, x, y, w, h);
    sr->SetStretch(x + w / 2.0f, y + h / 2.0f, sx, 1.0f); tr->SetStretch(x + w / 2.0f, y + h / 2.0f, sx, 1.0f);
    DrawOne(sr, tr, it, time);
    sr->ClearStretch(); tr->ClearStretch();
}

// 1枚：黄色い光 → カードの枠 → アイコン → 文字。傾きはカードの中心まわり（CardVisual と同じ位置決め）
void TitleHand::DrawOne(SpriteRenderer* sr, TextRenderer* tr, const Item& it, float time, bool glow) const
{
    const CardAnimState& a = it.anim;
    float x, y, w, h;
    CardVisual::GetRect(a.currentX, a.currentY, a.currentScale, x, y, w, h);
    const float s = a.currentScale, px = x + w / 2.0f, py = y + h / 2.0f;
    const float cs = cosf(a.currentRot), sn = sinf(a.currentRot);
    ID3D11ShaderResourceView* white = TextureManager::Get("white");
    auto put = [&](const char* key, float cx, float cy, float size) {   // カードの中の点を中心に、正方形の絵
        float rx = px + (cx - px) * cs - (cy - py) * sn, ry = py + (cx - px) * sn + (cy - py) * cs;
        if (auto tex = TextureManager::Get(key)) sr->DrawSprite(tex, rx - size / 2.0f, ry - size / 2.0f, size, size, a.currentRot, XMFLOAT4(1, 1, 1, 1));
    };

    sr->Begin();
    const float pulse = 0.5f + 0.5f * sinf(time * 3.0f);   // 使えるカードの光（戦闘の手札と同じ3枚重ね）
    for (int k = 2; k >= 0 && glow; k--)
    {
        float pad = 2.0f + k * 3.0f + 1.5f * pulse, al = (0.5f + 0.3f * pulse) * (1.0f - k * 0.28f);
        sr->DrawSprite(white, x - pad, y - pad, w + pad * 2, h + pad * 2, a.currentRot, XMFLOAT4(1.0f, 0.8f, 0.2f, al));
    }
    CardVisual::DrawBase(sr, white, a.currentX, a.currentY, s, a.currentRot, CardVisual::GetCardColor(it.type));
    const float orb = 30.0f * s, ox = x + 4.0f * s + orb / 2.0f, oy = y + 4.0f * s + orb / 2.0f;
    put("ui_cost", ox, oy, orb);
    put(it.icon, ox, oy, orb * 0.56f);
    put(it.icon, px, y + 56.0f * s, 34.0f * s);
    sr->End();

    tr->Begin();
    const D2D1_COLOR_F ol = D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.85f);
    {
        TextRenderer::RoleScope heading(*tr, FontRole::Heading);
        tr->DrawOutlinedText(it.name, x + 36.0f * s, y + 12.0f * s, 11.0f * s, D2D1::ColorF(1, 1, 1), ol, s, a.currentRot, px, py);
    }
    tr->DrawOutlinedText(it.desc, x + 14.0f * s, y + 86.0f * s, 11.0f * s, D2D1::ColorF(0.9f, 0.9f, 0.9f), ol, s, a.currentRot, px, py);
    tr->End();
}
