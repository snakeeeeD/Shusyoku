#include "IconGainFx.h"
#include "PileFx.h"
#include "SpriteRenderer.h"
#include "TextureManager.h"
#include "Se.h"
#include <algorithm>
#include <cmath>
#include <vector>
using namespace DirectX;

namespace
{
    struct Icon
    {
        std::string tex; XMFLOAT4 color; XMFLOAT2 base, from, to; float size; IconGainFx::To dest; int gold; std::string relic;
        float delay, t = 0.0f; bool flew = false, arrived = false;
    };
    std::vector<Icon> s_icons;
    XMFLOAT2 s_pos[3] = {};
    float s_bounce[3] = { -1.0f, -1.0f, -1.0f };
    const float SPREAD = 0.08f;                  // 散らばる（ふくらむ）秒
    const float FLY = 0.42f, TAIL = 0.13f, ARC = 60.0f, GAP = 0.035f;
    const float BOUNCE_DUR = 0.25f, RING_DUR = 0.30f;
    const int   SEG = 12;
    float Clamp01(float u) { return u < 0.0f ? 0.0f : (u > 1.0f ? 1.0f : u); }
    float Rand(int a, int b) { float s = sinf(a * 12.9898f + b * 78.233f) * 43758.5453f; return s - floorf(s); }
}

void IconGainFx::SetPos(To to, float x, float y) { s_pos[(int)to] = { x, y }; }

void IconGainFx::Start(const std::string& tex, const XMFLOAT4& color, float x, float y, float size, To to,
    int n, int gold, const std::string& relic, float delay)
{
    for (int k = 0; k < n; k++)
    {
        float ox = n > 1 ? (Rand(k, 1) - 0.5f) * 52.0f : 0.0f, oy = n > 1 ? (Rand(k, 2) - 0.5f) * 36.0f : 0.0f;
        int g = gold * (k + 1) / n - gold * k / n;   // 合計がぴったり gold になるように分ける
        s_icons.push_back({ tex, color, { x, y }, { x + ox, y + oy }, s_pos[(int)to], size, to, g, relic, delay + SPREAD + GAP * k });
    }
}

void IconGainFx::Update(float dt)
{
    for (auto& b : s_bounce) if (b >= 0.0f && (b += dt) > RING_DUR) b = -1.0f;
    for (auto& i : s_icons)
    {
        i.t += dt;
        float d = i.t - i.delay;
        if (!i.flew && d >= 0.0f) { i.flew = true; if (i.dest != To::Gold) Se::Play(Se::CardFly, 0.06f, 0.35f); }   // ゴールドは受け取った時にコインの音が鳴る
        if (!i.arrived && d >= FLY) { i.arrived = true; s_bounce[(int)i.dest] = 0.0f; if (i.dest != To::Gold) Se::Play(Se::CardIn, 0.06f, 0.35f); }
    }
    s_icons.erase(std::remove_if(s_icons.begin(), s_icons.end(),
        [](const Icon& i) { return i.t - i.delay >= FLY + TAIL; }), s_icons.end());
}

int IconGainFx::PendingGold() { int g = 0; for (auto& i : s_icons) if (!i.arrived) g += i.gold; return g; }
bool IconGainFx::FlyingRelic(const std::string& id)
{
    for (auto& i : s_icons) if (!i.arrived && i.relic == id) return true;
    return false;
}
float IconGainFx::Scale(To to)
{
    float b = s_bounce[(int)to];
    return (b < 0.0f || b > BOUNCE_DUR) ? 1.0f : 1.0f + 0.25f * sinf(b / BOUNCE_DUR * XM_PI);
}
void IconGainFx::Clear() { s_icons.clear(); for (auto& b : s_bounce) b = -1.0f; }

void IconGainFx::Draw(SpriteRenderer* sr)
{
    if (s_icons.empty() && s_bounce[0] < 0.0f && s_bounce[1] < 0.0f && s_bounce[2] < 0.0f) return;
    sr->Begin();
    auto trail = TextureManager::Get("fx_trail");
    for (auto& i : s_icons)
    {
        float d = i.t - i.delay, head = Clamp01(d / FLY), tail = Clamp01((d - TAIL) / FLY);
        if (trail && head - tail > 0.002f)
        {
            float w0 = i.size * 0.3f;
            XMFLOAT2 a = PileFx::PathAt(i.from, i.to, ARC, tail);
            for (int k = 1; k <= SEG; k++)
            {
                float f = (float)k / SEG, w = w0 * (0.2f + 0.8f * f);
                XMFLOAT2 b = PileFx::PathAt(i.from, i.to, ARC, tail + (head - tail) * f);
                PileFx::DrawSeg(sr, trail, a, b, w * 3.0f, XMFLOAT4(i.color.x, i.color.y, i.color.z, f * 0.7f));
                PileFx::DrawSeg(sr, trail, a, b, w, XMFLOAT4(1.0f, 1.0f, 0.95f, f * f));
                a = b;
            }
        }
        if (head >= 1.0f) continue;
        float sp = Clamp01((i.t - (i.delay - SPREAD)) / SPREAD);   // 受け取った所から散らばって → 飛ぶ
        XMFLOAT2 p = head > 0.0f ? PileFx::PathAt(i.from, i.to, ARC, head)
            : XMFLOAT2(i.base.x + (i.from.x - i.base.x) * sp, i.base.y + (i.from.y - i.base.y) * sp);
        const float end = (std::min)(i.size * 0.75f, 26.0f);   // 着いた時の大きさ（帯のアイコンくらい）
        float s = (i.size + (end - i.size) * head) * (1.0f + 0.25f * sinf(sp * XM_PI));
        if (auto tex = TextureManager::Get(i.tex))
        {
            sr->DrawSprite(tex, p.x - s / 2.0f + 1.5f, p.y - s / 2.0f + 1.5f, s, s, 0.0f, XMFLOAT4(0, 0, 0, 0.6f));   // 影
            sr->DrawSprite(tex, p.x - s / 2.0f, p.y - s / 2.0f, s, s, 0.0f, i.color);
        }
    }
    if (auto ring = TextureManager::Get("fx_ring"))
        for (int k = 0; k < 3; k++)
            if (s_bounce[k] >= 0.0f)
            {
                float u = s_bounce[k] / RING_DUR, w = 40.0f + 70.0f * u, h = w * 0.8f;
                sr->DrawSprite(ring, s_pos[k].x - w / 2.0f, s_pos[k].y - h / 2.0f, w, h, 0.0f, XMFLOAT4(1.0f, 0.95f, 0.85f, 1.0f - u));
            }
    sr->End();
}
