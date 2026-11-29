#include "TransformFx.h"
#include "SpriteRenderer.h"
#include "TextureManager.h"
#include <DirectXMath.h>
#include <cmath>
using namespace DirectX;

namespace TransformFx
{
    namespace
    {
        const float HOLD = 0.16f, WHITE = 0.30f;       // 元の姿のまま止まる／真っ白になる時刻（秒）
        struct Key { float t, x, y; };
        const Key POP[] = { { 0.00f, 0.76f, 1.24f }, { 0.07f, 0.80f, 1.18f }, { 0.17f, 1.07f, 0.94f }, { 0.27f, 0.985f, 1.012f }, { 0.36f, 1.0f, 1.0f } };   // 飛び出してからの縦横
        const XMFLOAT3 COL = { 0.72f, 0.62f, 1.0f };   // 変化の色（うすい紫）

        float Clamp01(float u) { return u < 0.0f ? 0.0f : (u > 1.0f ? 1.0f : u); }
        float Smooth(float a, float b, float x) { float u = Clamp01((x - a) / (b - a)); return u * u * (3.0f - 2.0f * u); }
        float Rand(int a, int b) { float s = sinf(a * 12.9898f + b * 78.233f) * 43758.5453f; return s - floorf(s); }   // いつも同じ散らばり
        void Center(SpriteRenderer* sr, const char* tex, float cx, float cy, float w, float h, float rot, XMFLOAT4 col)
        {
            if (auto t = TextureManager::Get(tex)) sr->DrawSprite(t, cx - w / 2.0f, cy - h / 2.0f, w, h, rot, col);
        }
    }

    XMFLOAT2 Stretch(float el)
    {
        if (el < SWITCH)
        {
            float e = 1.0f - powf(1.0f - Clamp01((el - WHITE + 0.04f) / (SWITCH - WHITE - 0.04f)), 2.2f);   // だんだん平たく、最後は止まる（ためる）
            return { 1.0f + 0.16f * e, 1.0f - 0.17f * e };
        }
        float d = el - SWITCH;
        for (int i = 0; i + 1 < (int)(sizeof(POP) / sizeof(POP[0])); i++)
            if (d < POP[i + 1].t)
            {
                float s = Smooth(POP[i].t, POP[i + 1].t, d);
                return { POP[i].x + (POP[i + 1].x - POP[i].x) * s, POP[i].y + (POP[i + 1].y - POP[i].y) * s };
            }
        return { 1.0f, 1.0f };
    }

    float Rot(float el)
    {
        if (el < WHITE || el >= SWITCH) return 0.0f;
        return 0.045f * (el - WHITE) / (SWITCH - WHITE) * sinf(el * 95.0f);   // だんだん強くふるえる
    }

    float White(float el)
    {
        if (el < SWITCH) return Smooth(HOLD, WHITE, el);
        return Clamp01(1.0f - (el - SWITCH) / 0.06f);
    }

    void DrawBack(SpriteRenderer* sr, float cx, float cy, float size, float el)
    {
        if (el < HOLD || el >= SWITCH) return;
        float u = (el - HOLD) / (SWITCH - HOLD), a = Clamp01(u * 2.5f);
        const char* TEX[3] = { "fx_twirl_a", "fx_twirl_b", "fx_twirl_a" };
        for (int k = 0; k < 3; k++)   // 渦：縮みながら速く回る
        {
            float s = size * (1.53f - 0.14f * k) * (1.08f - 0.16f * u);
            Center(sr, TEX[k], cx, cy, s, s, XM_2PI * ((el - HOLD) * (0.8f + 1.6f * u) + k / 3.0f), XMFLOAT4(COL.x, COL.y, COL.z, a * 0.9f));
        }
    }

    void DrawFront(SpriteRenderer* sr, float cx, float cy, float size, float width, float el)
    {
        if (el < HOLD) return;
        const float px = size / 327.0f;   // 粒の大きさの基準
        if (el < SWITCH)
        {
            for (int i = 0; i < 40; i++)   // まわりから、渦を巻いて吸い込まれる粒
            {
                float f = (el - HOLD - Rand(i, 1) * (SWITCH - HOLD - 0.24f)) / (0.24f + 0.12f * Rand(i, 2));
                if (f < 0.0f || f > 1.0f) continue;
                float rr = size * (0.21f + (0.43f + 0.34f * Rand(i, 4)) * (1.0f - f * f)), an = XM_2PI * Rand(i, 3) + 1.5f * f * f;
                Center(sr, "fx_streak", cx + cosf(an) * rr, cy + sinf(an) * rr, 8.0f * px + 1.0f, (14.0f + 28.0f * f) * px + 2.0f,
                    an + XM_PIDIV2 - 0.44f, XMFLOAT4(COL.x, COL.y, COL.z, Clamp01(f * 3.0f) * Clamp01((1.0f - f) * 5.0f) * 0.95f));
            }
            return;
        }
        float d = el - SWITCH;
        if (d < 0.16f)   // はじける光
        {
            float s = size * (1.08f + 0.72f * d / 0.16f);
            Center(sr, "fx_burst", cx, cy, s, s, 0.0f, XMFLOAT4(0.96f, 0.92f, 1.0f, 0.8f * (1.0f - d / 0.16f)));
        }
        if (d < 0.42f)   // 広がる輪
        {
            float f = d / 0.42f, s = size * (0.67f + 1.32f * (1.0f - powf(1.0f - f, 3.0f)));
            Center(sr, "fx_ring", cx, cy, s, s, 0.0f, XMFLOAT4(COL.x, COL.y, COL.z, 1.0f - f));
        }
        for (int i = 0; i < 34; i++)   // 飛び散る粒
        {
            float life = 0.3f + 0.3f * Rand(i, 5);
            if (d > life) continue;
            float f = d / life, an = XM_2PI * Rand(i, 6);
            float dist = size * (0.34f + (0.92f + 1.04f * Rand(i, 7)) * d * (1.0f - 0.45f * f));
            Center(sr, "fx_streak", cx + cosf(an) * dist, cy + sinf(an) * dist, 8.0f * px * (1.0f - 0.5f * f) + 1.0f, 30.0f * px * (1.0f - f) + 3.0f,
                an + XM_PIDIV2, XMFLOAT4(0.80f + 0.2f * (1.0f - f), 0.72f, 1.0f, 1.0f - f));
        }
        float k = (d - 0.42f) / 0.30f;   // 右上の角のキラッ
        if (k >= 0.0f && k < 1.0f)
        {
            float kx = cx + width * 0.44f, ky = cy - size * 0.46f;
            if (k < 0.8f) { float s = size * 0.26f * sinf(XM_PI * k * 1.25f); Center(sr, "fx_burst", kx, ky, s, s, 0.0f, XMFLOAT4(1, 1, 1, 1)); }
            float s = size * (0.07f + 0.15f * k);
            Center(sr, "fx_ring", kx, ky, s, s, 0.0f, XMFLOAT4(1, 1, 1, 1.0f - k));
        }
    }

    void DrawGloss(SpriteRenderer* sr, float x, float y, float w, float h, float el)
    {
        float f = (el - SWITCH - 0.17f) / 0.33f;
        if (f < 0.0f || f >= 1.0f) return;
        if (auto t = TextureManager::Get("fx_gloss"))   // 絵の読む位置を横にずらす（絵の左右の端は透明なので、カードの外には出ない）
            sr->DrawSprite(t, x, y, w, h, 0.0f, XMFLOAT4(1, 1, 1, 0.9f), XMFLOAT4(0.9f - 1.8f * f, 0.0f, 1.0f, 1.0f));
    }
}
