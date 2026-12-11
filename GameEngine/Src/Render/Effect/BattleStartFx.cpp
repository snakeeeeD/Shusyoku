#include "BattleStartFx.h"
#include "SpriteRenderer.h"
#include "TextureManager.h"
#include "ScreenShake.h"
#include "Se.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>
using namespace DirectX;

namespace
{
    // 時間（秒）
    constexpr float FLY = 0.30f;                  // 飛んでくる時間
    constexpr float CLASH = BattleStartFx::CLASH_AT;   // ぶつかる瞬間
    constexpr float FLY_START = CLASH - FLY;      // 飛び始め
    constexpr float RECOIL_TIME = 0.22f;          // 跳ね返って戻るまで
    constexpr float FADE = 0.30f;                 // 最後に消える時間
    // 形（剣の絵 battle_sword は切っ先が下）
    constexpr float SCALE = 0.33f;                // 剣の絵の倍率
    constexpr float CROSS_DEG = 38.0f;            // 交差した時の、真上からの傾き
    constexpr float SPINS = 1.25f;                // 飛んでくる間に回る回数
    constexpr float FROM = 760.0f;                // どれだけ外から飛んでくるか
    constexpr float HIT_ALONG = 110.0f;           // 絵の真ん中から、ぶつかる所までの刃の長さ（絵の上で）
    constexpr float RECOIL = 18.0f;               // ぶつかって跳ね返る量
    constexpr float RECOIL_DEG = 6.0f;            // 跳ね返る時に外へ傾く角度
    // 文字
    constexpr float TEXT_POP = 0.6f;              // ぶつかった瞬間の文字の大きさ（＋60%）
    constexpr float TEXT_SHRINK = 0.16f;          // 元の大きさに縮むまで
    // 光・火花・揺れ
    constexpr float FLASH_TIME = 0.18f;
    constexpr int   SPARKS = 16;
    constexpr float SHAKE = 0.35f;

    struct Spark { float x, y, vx, vy, life, maxLife, r; };   // 位置はぶつかる所から
    float s_t = -1.0f;                // 始めてからの秒（-1＝出していない）
    std::vector<Spark> s_sparks;

    float Clamp01(float u) { return u < 0.0f ? 0.0f : (u > 1.0f ? 1.0f : u); }
    float Out3(float u) { float v = 1.0f - Clamp01(u); return 1.0f - v * v * v; }   // だんだんゆっくり
    float Rnd(float a, float b) { return a + (b - a) * (rand() / (float)RAND_MAX); }
    float Fade() { return Clamp01((BattleStartFx::DURATION - s_t) / FADE); }

    // 片方の剣の、今の位置（絵の真ん中）と回転。side＝-1 左から／+1 右から。t＝始めてからの秒
    void SwordPose(int side, float t, float cx, float cy, float& x, float& y, float& rot)
    {
        const float c = XMConvertToRadians(CROSS_DEG);
        const float dx = -side * sinf(c), dy = -cosf(c);              // 切っ先の向き（左の剣は右上、右の剣は左上）
        const float endRot = XM_PI - side * c;                        // 切っ先が下の絵を、その向きへ
        x = cx - dx * HIT_ALONG * SCALE;                              // 刃の HIT_ALONG の所が (cx, cy) に来る
        y = cy - dy * HIT_ALONG * SCALE;
        const float e = Out3((t - FLY_START) / FLY);
        x += side * FROM * (1.0f - e);
        rot = endRot + side * (1.0f - e) * SPINS * XM_2PI;            // 転がるように回りながら来る
        const float k = (t - CLASH) / RECOIL_TIME;                    // ぶつかった後：外へ跳ねて戻る
        if (k > 0.0f && k < 1.0f)
        {
            const float b = sinf(k * XM_PI) * (1.0f - k);
            x += side * RECOIL * b;
            rot += side * XMConvertToRadians(RECOIL_DEG) * b;
        }
    }
}

void BattleStartFx::Start()
{
    s_t = 0.0f;
    s_sparks.clear();
}

bool BattleStartFx::Active() { return s_t >= 0.0f; }

void BattleStartFx::Update(float dt)
{
    if (s_t < 0.0f) return;
    const float prev = s_t;
    s_t += dt;
    if (prev < CLASH && s_t >= CLASH)   // ぶつかった：火花・揺れ・音
    {
        for (int i = 0; i < SPARKS; i++)
        {
            const float a = Rnd(0.0f, XM_2PI), sp = Rnd(300.0f, 650.0f), life = Rnd(0.35f, 0.55f);
            s_sparks.push_back({ 0.0f, 0.0f, cosf(a) * sp, sinf(a) * sp - 120.0f, life, life, Rnd(3.0f, 6.0f) });
        }
        ScreenShake::Add(SHAKE);
        Se::Play(Se::BattleStart);
    }
    for (auto& s : s_sparks)
    {
        s.x += s.vx * dt; s.y += s.vy * dt;
        s.vy += 900.0f * dt;   // 落ちる
        s.vx *= 0.97f;
        s.life -= dt;
    }
    s_sparks.erase(std::remove_if(s_sparks.begin(), s_sparks.end(), [](const Spark& s) { return s.life <= 0.0f; }), s_sparks.end());
    if (s_t >= DURATION) { s_t = -1.0f; s_sparks.clear(); }
}

void BattleStartFx::DrawSprites(SpriteRenderer* sr, float cx, float cy)
{
    if (s_t < FLY_START) return;
    auto tex = TextureManager::Get("battle_sword");
    if (!tex) return;
    static float texW = 0.0f, texH = 0.0f;
    if (texW <= 0.0f)
    {
        ID3D11Resource* res = nullptr; tex->GetResource(&res);
        D3D11_TEXTURE2D_DESC td{}; static_cast<ID3D11Texture2D*>(res)->GetDesc(&td); res->Release();
        texW = (float)td.Width; texH = (float)td.Height;
    }
    const float w = texW * SCALE, h = texH * SCALE, fade = Fade();

    // 剣（飛んでいる間は、少し前の位置に薄い残像）
    for (int side = -1; side <= 1; side += 2)
    {
        const bool flying = s_t < CLASH;
        for (int g = flying ? 3 : 0; g >= 0; g--)
        {
            float x, y, rot;
            SwordPose(side, s_t - g * 0.035f, cx, cy, x, y, rot);
            const float a = (g == 0 ? 1.0f : 0.28f / g) * fade;
            sr->DrawSprite(tex, x - w / 2.0f, y - h / 2.0f, w, h, rot, XMFLOAT4(1, 1, 1, a));
        }
    }

    // ぶつかった所の光
    const float f = (s_t - CLASH) / FLASH_TIME;
    if (f >= 0.0f && f < 1.0f)
    {
        auto dot = TextureManager::Get("fx_softdot");
        const float r = 60.0f + 200.0f * Out3(f), a = 1.0f - f;
        sr->DrawSprite(dot, cx - r, cy - r, r * 2.0f, r * 2.0f, 0.0f, XMFLOAT4(1.0f, 0.95f, 0.75f, a));
        const float r2 = 34.0f * (1.0f - f);
        sr->DrawSprite(dot, cx - r2, cy - r2, r2 * 2.0f, r2 * 2.0f, 0.0f, XMFLOAT4(1, 1, 1, a));
    }

    // 火花
    auto particle = TextureManager::Get("particle");
    for (auto& s : s_sparks)
    {
        const float r = s.r * Clamp01(s.life / s.maxLife * 2.0f);
        sr->DrawSprite(particle, cx + s.x - r, cy + s.y - r, r * 2.0f, r * 2.0f, 0.0f, XMFLOAT4(1.0f, 0.95f, 0.7f, fade));
    }
}

void BattleStartFx::TextLook(float& scale, float& alpha)
{
    const float k = (s_t - CLASH) / TEXT_SHRINK;
    if (s_t < 0.0f || k < 0.0f) { scale = 1.0f; alpha = 0.0f; return; }
    scale = 1.0f + TEXT_POP * (1.0f - Out3(k));
    alpha = Clamp01((s_t - CLASH) / 0.06f) * Fade();
}
