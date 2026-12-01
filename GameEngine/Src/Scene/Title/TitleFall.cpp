#include "TitleFall.h"
#include "SpriteRenderer.h"
#include "TextRenderer.h"
#include "TextureManager.h"
#include "CardDataBase.h"
#include "AnimTune.h"
#include "Cursor.h"
#include "Se.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace
{
    const int   MAX_CARDS = 6;
    const float INTERVAL = 0.85f, FLY = 0.34f, EDGE = 150.0f;   // EDGE＝画面端から、この幅の中に降る
    const float FADE_FROM = 0.46f, FADE_TO = 0.62f;            // カードの真ん中が、画面の縦のこの割合の間で消えていく
    float Rnd(float a, float b) { return a + (b - a) * (float)rand() / (float)RAND_MAX; }
}

void TitleFall::Init(float screenW, float screenH)
{
    m_w = screenW; m_h = screenH;
    std::vector<const CardData*> atk, mov, trap, skl, pow;
    for (auto& kv : CardDataBase::GetAll())
    {
        const CardData& d = kv.second;
        if (d.generated || d.unplayable || kv.first.find('+') != std::string::npos || kv.first.find(':') != std::string::npos) continue;
        if (d.type == CardType::Attack && d.mainEffect.type == CardEffectType::Damage && !d.scaleByTrapCount) atk.push_back(&d);
        else if (d.type == CardType::Move && d.id != "MOV_stumble") mov.push_back(&d);
        else if (d.type == CardType::Skill && d.mainEffect.type == CardEffectType::PlaceTrap) trap.push_back(&d);
        else if (d.type == CardType::Skill && d.mainEffect.type == CardEffectType::Block) skl.push_back(&d);
        else if (d.type == CardType::Power) pow.push_back(&d);
    }
    auto add = [&](std::vector<const CardData*>& v, int n) { for (int i = 0; i < n && !v.empty(); i++) m_pool.push_back(v[rand() % v.size()]); };
    add(atk, 60); add(mov, 30); add(trap, 18); add(skl, 10); add(pow, 6);
}

void TitleFall::Spawn()
{
    if (m_pool.empty()) return;
    Fall f; f.d = m_pool[rand() % m_pool.size()];
    m_side ^= 1;
    f.x = m_side ? Rnd(10.0f, EDGE - 100.0f) : Rnd(m_w - EDGE, m_w - 110.0f);
    f.y = -190.0f; f.vy = Rnd(75.0f, 100.0f); f.phase = Rnd(0.0f, 6.28f);
    f.a.currentX = f.x; f.a.currentY = f.y; f.a.currentScale = 1.0f; f.a.currentRot = Rnd(-0.3f, 0.3f);
    m_cards.push_back(f);
}

float TitleFall::Alpha(const Fall& f) const
{
    if (f.fly) return 1.0f;
    float k = ((f.a.currentY + CardVisual::CARD_H / 2) / m_h - FADE_FROM) / (FADE_TO - FADE_FROM);
    return (1.0f - (std::max)(0.0f, (std::min)(1.0f, k))) * m_onAlpha;
}

void TitleFall::Launch(int i)
{
    Fall& f = m_cards[i];
    f.fly = true; f.t = 0.0f; f.from = { f.a.currentX, f.a.currentY };
    Audio::PlaySE("Assets/Sound/se/card.mp3");
}
bool TitleFall::UseHovered() { if (m_hover < 0) return false; Launch(m_hover); m_hover = -1; return true; }
bool TitleFall::UseAny()
{
    for (int k = 0; k < 8 && !m_cards.empty(); k++)
    {
        int i = rand() % (int)m_cards.size();
        if (!m_cards[i].fly && m_cards[i].y > 20.0f && Alpha(m_cards[i]) > 0.8f) { Launch(i); return true; }
    }
    return false;
}

void TitleFall::Update(float dt, POINT mouse, bool live, DirectX::XMFLOAT2 hero)
{
    dt = (std::min)(dt, 0.03f); m_time += dt;
    m_timer -= dt;
    m_onAlpha += ((m_on ? 1.0f : 0.0f) - m_onAlpha) * (std::min)(1.0f, 5.0f * dt);
    if (m_on && m_timer <= 0.0f && (int)m_cards.size() < MAX_CARDS) { m_timer = INTERVAL; Spawn(); }

    int hover = -1;
    if (live)
        for (int i = (int)m_cards.size() - 1; i >= 0 && hover < 0; i--)
        {
            if (m_cards[i].fly || Alpha(m_cards[i]) < 0.45f) continue;   // 消えかけは選べない
            float x, y, w, h; CardVisual::GetRect(m_cards[i].a.currentX, m_cards[i].a.currentY, m_cards[i].a.currentScale, x, y, w, h);
            if (mouse.x >= x && mouse.x <= x + w && mouse.y >= y && mouse.y <= y + h) hover = i;
        }
    if (hover >= 0 && hover != m_hover) { Audio::PlaySE("Assets/Sound/se/hover.mp3"); HandMotion::Kick(m_cards[hover].a, g_animTune.titleSpring); }
    m_hover = hover;

    for (int i = 0; i < (int)m_cards.size(); i++)
    {
        Fall& f = m_cards[i];
        if (f.fly)   // 主人公へ（曲線）
        {
            f.t += dt / FLY;
            float u = (std::min)(1.0f, f.t), e = u * u * (3 - 2 * u);
            float tx = hero.x - CardVisual::CARD_W / 2, ty = hero.y - CardVisual::CARD_H / 2;
            float mx = (f.from.x + tx) / 2, my = (std::min)(f.from.y, ty) - 120.0f;
            f.a.currentX = (1 - e) * (1 - e) * f.from.x + 2 * (1 - e) * e * mx + e * e * tx;
            f.a.currentY = (1 - e) * (1 - e) * f.from.y + 2 * (1 - e) * e * my + e * e * ty;
            f.a.currentScale = 1.3f - 1.05f * e; f.a.currentRot = (f.from.x < hero.x ? 1.0f : -1.0f) * 0.5f * sinf(e * 3.14f);
            continue;
        }
        HandMotion::Pose goal;
        if (i == m_hover)   // 止まって大きくなる
        {
            goal = { (std::max)(26.0f, (std::min)(m_w - 126.0f, f.x)), (std::max)(40.0f, (std::min)(m_h * 0.46f - 70.0f, f.y)), 1.5f, 0.0f };
        }
        else
        {
            f.y += f.vy * dt;
            goal = { f.x + 16.0f * sinf(m_time * 0.9f + f.phase), f.y, 1.0f, 0.22f * sinf(m_time * 1.1f + f.phase * 2.0f) };
        }
        HandMotion::Follow(f.a, goal, HandMotion::SPEED, dt, g_animTune.titleSpring);
    }
    for (size_t i = 0; i < m_cards.size();)
    {
        bool done = m_cards[i].fly && m_cards[i].t >= 1.0f;
        if (done && onUse) onUse(m_cards[i].d);
        if (done || (!m_cards[i].fly && m_cards[i].y > 0.0f && Alpha(m_cards[i]) < 0.02f))
        {
            if (m_hover == (int)i) m_hover = -1; else if (m_hover > (int)i) m_hover--;
            m_cards.erase(m_cards.begin() + i);
        }
        else i++;
    }
}

void TitleFall::Draw(SpriteRenderer* sr, TextRenderer* tr, float time) const
{
    auto one = [&](int i) {
        const Fall& f = m_cards[i]; const CardAnimState& a = f.a; const float al = Alpha(f);
        float rot = (fabsf(a.currentRot) < 0.001f) ? 0.001f : a.currentRot;
        sr->Begin();
        if (i == m_hover || f.fly)
        {
            float x, y, w, h; CardVisual::GetRect(a.currentX, a.currentY, a.currentScale, x, y, w, h);
            for (int k = 2; k >= 0; k--) { float pad = 3.0f + k * 4.0f; sr->DrawSprite(TextureManager::Get("white"), x - pad, y - pad, w + pad * 2, h + pad * 2, rot, XMFLOAT4(1.0f, 0.8f, 0.2f, 0.6f * al * (1.0f - k * 0.28f))); }
        }
        XMFLOAT4 col = CardVisual::GetCardColor(f.d->type); col.w = al;
        CardVisual::DrawBase(sr, TextureManager::Get("white"), a.currentX, a.currentY, a.currentScale, rot, col, f.d, time);
        sr->End();
        tr->Begin();
        CardVisual::DrawTexts(tr, f.d, nullptr, a.currentX, a.currentY, a.currentScale, rot, al);
        tr->End();
    };
    for (int i = 0; i < (int)m_cards.size(); i++) if (i != m_hover) one(i);
    if (m_hover >= 0) { one(m_hover); Cursor::Request(CursorKind::Hover); }
}
