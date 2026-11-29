#include "CardGainFx.h"
#include "PileFx.h"
#include "CardDataBase.h"
#include "CardVisual.h"
#include "SpriteRenderer.h"
#include "TextRenderer.h"
#include "TextureManager.h"
#include "Se.h"
#include <algorithm>
#include <cmath>
#include <vector>
using namespace DirectX;

namespace
{
    struct Fly
    {
        std::string id; XMFLOAT2 from; float scale; bool add; float hold;
        float t = 0.0f; bool flew = false, arrived = false;
    };
    std::vector<Fly> s_flies;
    XMFLOAT2 s_deck = { 1110.0f, 20.0f };
    float s_bounce = -1.0f;                      // 着いてからの秒（マイナス＝なし）

    const float POP = 0.12f;                     // 見せる時に、ふわっと出る秒
    const float TAIL = 0.15f;                    // 光の帯の尾が遅れる秒
    const float SINK = 16.0f;                    // ためる時に沈む量（px）
    const float ARC = 70.0f;                     // 弧の高さ
    const float END_SCALE = 0.22f;               // 着いた時のカードの大きさ
    const float BOUNCE_DUR = 0.25f, BOUNCE_AMP = 0.28f, RING_DUR = 0.32f, SPARK_DUR = 0.45f;
    const int   SEG = 18;

    float Clamp01(float u) { return u < 0.0f ? 0.0f : (u > 1.0f ? 1.0f : u); }
    float Rand(int a, int b) { float s = sinf(a * 12.9898f + b * 78.233f) * 43758.5453f; return s - floorf(s); }   // いつも同じ散らばり
    XMFLOAT2 PathAt(const Fly& f, float u)       // デッキへの道：弧を描いて、だんだん速く
    {
        float e = u * u * (0.35f + 0.65f * u), y0 = f.from.y + SINK;
        return { f.from.x + (s_deck.x - f.from.x) * e, y0 + (s_deck.y - y0) * e - sinf(u * XM_PI) * ARC };
    }
    void DrawCard(SpriteRenderer* sr, TextRenderer* tr, const CardData* d, float cx, float cy, float s, float rot, float time)
    {
        float bx = cx - CardVisual::CARD_W / 2.0f, by = cy - CardVisual::CARD_H / 2.0f;
        sr->Begin();
        CardVisual::DrawBase(sr, TextureManager::Get("white"), bx, by, s, rot, CardVisual::GetCardColor(d->type), d, time);
        sr->End();
        tr->Begin();
        CardVisual::DrawTexts(tr, d, nullptr, bx, by, s, rot, 1.0f);
        tr->End();
    }
}

void CardGainFx::SetDeckPos(float x, float y) { s_deck = { x, y }; }

void CardGainFx::Start(const std::string& id, float cx, float cy, float scale, bool add, float hold)
{
    if (!CardDataBase::Get(id)) return;
    s_flies.push_back({ id, { cx, cy }, scale, add, hold });
}

void CardGainFx::Update(float dt)
{
    if (s_bounce >= 0.0f && (s_bounce += dt) > SPARK_DUR) s_bounce = -1.0f;
    for (auto& f : s_flies)
    {
        f.t += dt;
        float d = f.t - f.hold;
        if (!f.flew && d >= LIFT) { f.flew = true; Se::Play(Se::CardFly, 0.06f, 0.7f); }
        if (!f.arrived && d >= ARRIVE) { f.arrived = true; s_bounce = 0.0f; Se::Play(Se::CardIn, 0.06f, 0.5f); }
    }
    s_flies.erase(std::remove_if(s_flies.begin(), s_flies.end(),
        [](const Fly& f) { return f.t - f.hold >= ARRIVE + TAIL; }), s_flies.end());   // 尾が追いつくまで描く
}

int CardGainFx::Pending()
{
    int n = 0;
    for (auto& f : s_flies) if (f.add && !f.arrived) n++;
    return n;
}

float CardGainFx::DeckScale()
{
    if (s_bounce < 0.0f || s_bounce > BOUNCE_DUR) return 1.0f;
    return 1.0f + BOUNCE_AMP * sinf(s_bounce / BOUNCE_DUR * XM_PI);
}

void CardGainFx::Clear() { s_flies.clear(); s_bounce = -1.0f; }

void CardGainFx::Draw(SpriteRenderer* sr, TextRenderer* tr, float time)
{
    for (auto& f : s_flies)
    {
        const CardData* c = CardDataBase::Get(f.id);
        if (!c) continue;
        float d = f.t - f.hold;
        if (d < 0.0f)                                   // 見せる：ふわっと出て、止まる
        {
            DrawCard(sr, tr, c, f.from.x, f.from.y, f.scale * (0.8f + 0.2f * Clamp01(f.t / POP)), 0.0f, time);
            continue;
        }
        if (d < LIFT)                                   // ためる：少しふくらみ、沈んで、逆に傾く
        {
            float u = d / LIFT, v = sinf(u * XM_PIDIV2);
            DrawCard(sr, tr, c, f.from.x, f.from.y + SINK * v, f.scale * (1.0f + 0.05f * sinf(u * XM_PI) - 0.05f * v), -0.10f * v, time);
            continue;
        }
        float head = Clamp01((d - LIFT) / FLY), tail = Clamp01((d - LIFT - TAIL) / FLY);
        if (auto tex = TextureManager::Get("fx_trail"); tex && head - tail > 0.002f)   // 光の帯（カードの種類の色＋白い芯）
        {
            XMFLOAT4 col = CardVisual::GetCardColor(c->type);
            sr->Begin();
            XMFLOAT2 a = PathAt(f, tail);
            for (int i = 1; i <= SEG; i++)
            {
                float k = (float)i / SEG, w = 12.0f * (0.2f + 0.8f * k);   // 頭ほど太く
                XMFLOAT2 b = PathAt(f, tail + (head - tail) * k);
                PileFx::DrawSeg(sr, tex, a, b, w * 3.0f, XMFLOAT4(0.4f + 0.6f * col.x, 0.4f + 0.6f * col.y, 0.4f + 0.6f * col.z, k * 0.8f));
                PileFx::DrawSeg(sr, tex, a, b, w, XMFLOAT4(1.0f, 1.0f, 0.95f, k * k));
                a = b;
            }
            sr->End();
        }
        if (head < 1.0f)                                // 縮みながら回って飛ぶカード
        {
            XMFLOAT2 p = PathAt(f, head);
            float s0 = f.scale * 0.95f;
            DrawCard(sr, tr, c, p.x, p.y, s0 + (END_SCALE - s0) * powf(head, 1.3f), -0.10f + 0.95f * head, time);
        }
    }
    if (s_bounce < 0.0f) return;
    sr->Begin();                                        // 着いた所の輪と粒
    if (auto ring = TextureManager::Get("fx_ring"); ring && s_bounce < RING_DUR)
    {
        float u = s_bounce / RING_DUR, w = 50.0f + 90.0f * u, h = w * 0.8f;
        sr->DrawSprite(ring, s_deck.x - w / 2.0f, s_deck.y - h / 2.0f, w, h, 0.0f, XMFLOAT4(1.0f, 0.95f, 0.85f, 1.0f - u));
    }
    if (auto st = TextureManager::Get("fx_streak"))
        for (int i = 0; i < 12; i++)
        {
            float life = 0.25f + 0.20f * Rand(i, 1);
            if (s_bounce > life) continue;
            float k = s_bounce / life, an = 0.15f + 2.84f * Rand(i, 2), sp = 120.0f + 140.0f * Rand(i, 3);   // 帯の下側へ散る
            float x = s_deck.x + cosf(an) * (14.0f + sp * s_bounce), y = s_deck.y + sinf(an) * (8.0f + sp * s_bounce), len = 6.0f + 14.0f * (1.0f - k);
            sr->DrawSprite(st, x - 2.5f, y - len / 2.0f, 5.0f, len, an + XM_PIDIV2, XMFLOAT4(1.0f, 0.9f, 0.7f, 1.0f - k));
        }
    sr->End();
}
