#include "ForgeFx.h"
#include "CardVisual.h"
#include "SpriteRenderer.h"
#include "TextureManager.h"
#include <cmath>
using namespace DirectX;

namespace ForgeFx
{
    namespace
    {
        const float AMP[3] = { 0.42f, -0.26f, 0.12f };     // 叩かれた時の傾き（大 → 逆へ中 → 小。ラジアン）
        const XMFLOAT2 POS[3] = { { 0.22f, -0.24f }, { -0.28f, 0.02f }, { 0.24f, 0.26f } };   // 叩かれる所（カードの中心から、幅・高さの割合）
        const float SNAP = 0.05f;                           // カクッと傾くまでの秒

        int Last(float el) { int k = -1; for (int i = 0; i < 3; i++) if (el >= HITS[i]) k = i; return k; }
        float Hold(int k, float d) { return AMP[k] * (0.45f + 0.55f * expf(-d / 0.25f)); }   // 傾いたまま、少しずつ戻りかける
        float Rand(int a, int b) { float s = sinf(a * 12.9898f + b * 78.233f) * 43758.5453f; return s - floorf(s); }   // いつも同じ散らばり
    }

    float Tilt(float el)
    {
        int k = Last(el);
        if (k < 0) return 0.0f;
        float prev = (k == 0) ? 0.0f : Hold(k - 1, HITS[k] - HITS[k - 1] - SNAP);
        float dt = el - HITS[k];
        if (dt < SNAP) { float u = 1.0f - powf(1.0f - dt / SNAP, 3.0f); return prev + (AMP[k] - prev) * u; }   // カクッと
        float d = dt - SNAP;
        if (k < 2) return Hold(k, d);
        return AMP[2] * expf(-d / 0.16f) * cosf(XM_2PI * 2.2f * d);   // 最後：ゆれながら、まっすぐに
    }

    float Punch(float el)
    {
        float s = 1.0f;
        for (float h : HITS) if (el >= h) s -= 0.07f * expf(-(el - h) / 0.07f);
        return s;
    }

    float Jolt(float el)
    {
        float y = 0.0f;
        for (float h : HITS) if (el >= h) y += 9.0f * expf(-(el - h) / 0.09f);
        return y;
    }

    float Fade(float el)
    {
        float left = DURATION - el;
        return left >= 0.2f ? 1.0f : (left <= 0.0f ? 0.0f : left / 0.2f);
    }

    void DrawLight(SpriteRenderer* sr, float w, float h, float el)
    {
        float a = 0.0f;
        for (float t : HITS) if (el >= t) a += 0.22f * expf(-(el - t) / 0.05f);
        if (a > 0.01f) sr->DrawSprite(TextureManager::Get("white"), 0, 0, w, h, 0.0f, XMFLOAT4(1.0f, 0.96f, 0.88f, a < 0.3f ? a : 0.3f));
    }

    void DrawSparks(SpriteRenderer* sr, float cx, float cy, float scale, float el)
    {
        auto burst = TextureManager::Get("fx_burst");
        auto streak = TextureManager::Get("fx_streak");
        for (int k = 0; k < 3; k++)
        {
            float dt = el - HITS[k];
            if (dt < 0.0f || dt >= 0.75f) continue;
            float rot = Tilt(HITS[k] + SNAP), cs = cosf(rot), sn = sinf(rot);                // 叩かれた所（傾いたカードの上）
            float lx = POS[k].x * CardVisual::CARD_W * scale, ly = POS[k].y * CardVisual::CARD_H * scale;
            float px = cx + lx * cs - ly * sn, py = cy + lx * sn + ly * cs;
            if (dt < 0.14f && burst)                                                          // 星形の光
            {
                float s = 110.0f * scale * (1.0f - 0.35f * dt / 0.14f);
                sr->DrawSprite(burst, px - s / 2.0f, py - s / 2.0f, s, s, 0.0f, XMFLOAT4(1.0f, 0.93f, 0.75f, 1.0f - dt / 0.14f));
            }
            for (int i = 0; i < 16; i++)                                                      // 飛び散って落ちる火の粉
            {
                float life = 0.30f + 0.35f * Rand(k * 31 + i, 1);
                if (dt > life || !streak) continue;
                float ang = XM_2PI * Rand(k * 31 + i, 2), sp = 220.0f + 420.0f * Rand(k * 31 + i, 3);
                float vx = cosf(ang) * sp, vy0 = sinf(ang) * sp - 60.0f, vy = vy0 + 820.0f * dt;
                float x = px + vx * dt, y = py + vy0 * dt + 410.0f * dt * dt, f = dt / life;
                float len = sqrtf(vx * vx + vy * vy) * 0.030f;
                if (len < 8.0f) len = 8.0f;
                float w = 6.0f * (1.0f - 0.4f * f);
                sr->DrawSprite(streak, x - w / 2.0f, y - len / 2.0f, w, len, atan2f(vy, vx) + XM_PIDIV2,
                    XMFLOAT4(1.0f, 1.0f - 0.55f * f, 0.85f - 0.80f * f, powf(1.0f - f, 0.8f)));
            }
        }
    }
}
