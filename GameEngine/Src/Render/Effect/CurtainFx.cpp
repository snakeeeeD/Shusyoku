#include "CurtainFx.h"
#include "SpriteRenderer.h"
#include "TextureManager.h"
#include <cmath>
using namespace DirectX;

namespace
{
    float Clamp01(float u) { return u < 0.0f ? 0.0f : (u > 1.0f ? 1.0f : u); }
    float Out(float u) { float v = 1.0f - Clamp01(u); return 1.0f - v * v * v; }   // だんだんゆっくり
    float Rand(int a, int b) { float s = sinf(a * 12.9898f + b * 78.233f) * 43758.5453f; return s - floorf(s); }   // いつも同じ散らばり
}

void CurtainFx::Draw(SpriteRenderer* sr, float cx, float top, float bottom, float halfW, const XMFLOAT4& color,
    bool up, float t, float strength, int seed)
{
    auto tex = TextureManager::Get("fx_curtain");   // 上がくっきり、下へ薄くなる縦の線
    if (!tex || t < 0.0f || t > DURATION) return;
    const float h = bottom - top;
    auto line = [&](float x, float y, float w, float len, XMFLOAT4 c) { sr->DrawSprite(tex, x - w / 2.0f, y - len / 2.0f, w, len, 0.0f, c); };

    float g = Clamp01(t / 0.10f) * Clamp01((0.75f - t) / 0.45f) * strength;   // 後ろの薄い光・影
    if (g > 0.0f)
    {
        float w = halfW * 2.6f, len = h * 1.05f, y = (top + bottom) / 2.0f + (up ? -0.14f : 0.12f) * h * Out(t / 0.6f);
        sr->DrawSprite(tex, cx - w / 2.0f, y - len / 2.0f, w, len, 0.0f, XMFLOAT4(color.x, color.y, color.z, g * (up ? 0.30f : 0.65f)),
            up ? XMFLOAT4(0, 1, 1, -1) : XMFLOAT4(0, 0, 1, 1));   // バフは足元が濃い（上下を逆に）
    }
    const int n = (int)(20 * strength);
    for (int i = 0; i < n; i++)
    {
        float k = (i + 0.5f) / n * 2.0f - 1.0f, x = cx + halfW * (k + (Rand(seed + i, 1) - 0.5f) * 0.11f);
        float len = h * (0.41f + 0.45f * Rand(seed + i, 2)), w = halfW * (0.07f + 0.11f * Rand(seed + i, 3));
        float u = (t - 0.10f * Rand(seed + i, 4)) / 0.66f;
        if (u < 0.0f || u > 1.0f) continue;
        float a = Clamp01(u / 0.10f) * Clamp01((1.0f - u) / 0.40f) * (1.0f - 0.45f * k * k);
        if (up)   // 足元から上へ：色の線＋白い芯
        {
            float y = bottom - len / 2.0f + h * 0.09f - Out(u) * h * 1.09f;
            line(x, y, w * 2.0f, len, XMFLOAT4(color.x, color.y, color.z, a * 0.9f));
            line(x, y - len * 0.07f, w * 0.55f, len * 0.85f, XMFLOAT4(1.0f, 0.97f, 0.88f, a));
        }
        else      // 頭の上から垂れる：色の線＋黒い線（漫画の縦線）
        {
            float y = top + len / 2.0f - h * 0.36f + Out(u) * h * 0.5f;
            line(x, y, w * 1.7f, len, XMFLOAT4(color.x, color.y, color.z, a));
            line(x + halfW * 0.05f, y - len * 0.02f, w * 0.7f, len * 0.9f, XMFLOAT4(0.05f, 0.02f, 0.09f, a));
        }
    }
}
