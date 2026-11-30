#include "RemoveFx.h"
#include "CardBurn.h"
#include "PileFx.h"
#include "CardDataBase.h"
#include "CardVisual.h"
#include "SpriteRenderer.h"
#include "TextRenderer.h"
#include "TextureManager.h"
#include "Se.h"
#include <cmath>
using namespace DirectX;

namespace
{
    CardBurn s_capture;                          // カード（絵・文字）を1枚の絵にまとめる
    std::string s_id;
    XMFLOAT2 s_from;
    float s_scale = 1.0f, s_t = -1.0f;           // s_t：始めてからの秒（マイナス＝なし）
    bool  s_sounded = false;
    const float SCALE = 1.6f;                    // 真ん中で見せる大きさ
    const float ANG = -0.56f;                    // 切り口の傾き（右上がり。ラジアン）
    const float SLASH_LEN = 400.0f;              // 斬撃の長さ（px）
    const float SE_PEAK = 0.07f;                 // sword_4.mp3 の山（秒）。音を替えたらここを直す

    float Clamp01(float u) { return u < 0.0f ? 0.0f : (u > 1.0f ? 1.0f : u); }
    float Smooth(float u) { u = Clamp01(u); return u * u * (3.0f - 2.0f * u); }
    float Rand(int a, int b) { float s = sinf(a * 12.9898f + b * 78.233f) * 43758.5453f; return s - floorf(s); }   // いつも同じ散らばり
    void DrawCard(SpriteRenderer* sr, TextRenderer* tr, const CardData* d, float cx, float cy, float s, float time)
    {
        float bx = cx - CardVisual::CARD_W / 2.0f, by = cy - CardVisual::CARD_H / 2.0f;
        sr->Begin();
        CardVisual::DrawBase(sr, TextureManager::Get("white"), bx, by, s, 0.0f, CardVisual::GetCardColor(d->type), d, time);
        sr->End();
        tr->Begin();
        CardVisual::DrawTexts(tr, d, nullptr, bx, by, s, 0.0f, 1.0f);
        tr->End();
    }

    // 斬撃：右上から左下へ走る、先の尖った光（k＝頭の進み。1 を超えると尾が追いついて消える）
    void DrawSlash(SpriteRenderer* sr, ID3D11ShaderResourceView* tex, float cx, float cy, float ux, float uy, float k)
    {
        const int N = 24;
        float head = Clamp01(k), tail = Clamp01(k - 0.55f);
        if (head - tail < 0.002f) return;
        auto at = [&](float u) { return XMFLOAT2(cx + ux * SLASH_LEN * (0.5f - u), cy + uy * SLASH_LEN * (0.5f - u)); };
        for (int j = 0; j < N; j++)
        {
            float m = (j + 0.5f) / N, w = 13.0f * sinf(XM_PI * (0.12f + 0.8f * m));
            XMFLOAT2 a = at(tail + (head - tail) * j / N), b = at(tail + (head - tail) * (j + 1) / N);
            PileFx::DrawSeg(sr, tex, a, b, w * 3.2f, XMFLOAT4(1.0f, 0.55f, 0.55f, 0.55f));
            PileFx::DrawSeg(sr, tex, a, b, w, XMFLOAT4(1, 1, 1, 1));
        }
    }

    // 切れた片方（side：-1＝上側、+1＝下側）。まとめた絵を細い縦の帯に分け、切り口で切って、ずらして回す
    void DrawHalf(SpriteRenderer* sr, float mx, float my, float w, float h, float sw, float sh, int side, XMFLOAT2 pos, float rot, float alpha, float glow)
    {
        const float STEP = 1.0f, tanA = tanf(ANG), cs = cosf(rot), sn = sinf(rot);
        auto place = [&](float lx, float ly) { return XMFLOAT2(pos.x + lx * cs - ly * sn, pos.y + lx * sn + ly * cs); };
        for (float lx = -w / 2.0f; lx < w / 2.0f; lx += STEP)
        {
            float cut = (lx + STEP / 2.0f) * tanA;
            cut = cut < -h / 2.0f ? -h / 2.0f : (cut > h / 2.0f ? h / 2.0f : cut);
            float y0 = (side < 0) ? -h / 2.0f : cut, y1 = (side < 0) ? cut : h / 2.0f;
            if (y1 - y0 < 0.1f) continue;
            XMFLOAT2 c = place(lx + STEP / 2.0f, (y0 + y1) / 2.0f);
            sr->DrawSprite(s_capture.Captured(), c.x - STEP / 2.0f, c.y - (y1 - y0) / 2.0f, STEP, y1 - y0, rot, XMFLOAT4(1, 1, 1, alpha),
                XMFLOAT4((mx + lx) / sw, (my + y0) / sh, STEP / sw, (y1 - y0) / sh));   // まとめた絵は画面と同じ大きさ
        }
        if (glow > 0.0f)
            if (auto tex = TextureManager::Get("fx_trail"))   // 切り口の光
                PileFx::DrawSeg(sr, tex, place(-w / 2.0f, -w / 2.0f * tanA), place(w / 2.0f, w / 2.0f * tanA), 4.0f, XMFLOAT4(1, 1, 1, glow));
    }
}

void RemoveFx::Init(ID3D11Device* device, ID3D11DeviceContext* context) { s_capture.Init(device, context); }
void RemoveFx::Start(const std::string& id, float cx, float cy, float scale)
{
    if (!CardDataBase::Get(id)) return;
    s_id = id; s_from = { cx, cy }; s_scale = scale; s_t = 0.0f; s_sounded = false;
}
bool RemoveFx::Active() { return s_t >= 0.0f; }
void RemoveFx::Clear() { s_t = -1.0f; }

void RemoveFx::Update(float dt)
{
    if (s_t < 0.0f) return;
    s_t += dt;
    if (!s_sounded && s_t >= COME + HOLD + SLASH * 0.6f - SE_PEAK) { s_sounded = true; Se::Play(Se::Remove); }   // 音の山を、斬撃が走る瞬間に
    if (s_t >= DUR) s_t = -1.0f;
}

void RemoveFx::Draw(SpriteRenderer* sr, TextRenderer* tr, float sw, float sh, float time)
{
    const CardData* card = (s_t >= 0.0f) ? CardDataBase::Get(s_id) : nullptr;
    if (!card) return;
    const float mx = sw / 2.0f, my = sh / 2.0f, ux = cosf(ANG), uy = sinf(ANG);
    const float d = s_t - COME - HOLD, c = d - SLASH - PAUSE;   // d＝斬撃からの秒、c＝切れてからの秒
    auto trail = TextureManager::Get("fx_trail");

    if (c < 0.0f)   // 真ん中へ来る → 斬撃 → 間（切れたのに、まだ動かない）
    {
        float u = Smooth(s_t / COME);
        DrawCard(sr, tr, card, s_from.x + (mx - s_from.x) * u, s_from.y + (my - s_from.y) * u, s_scale + (SCALE - s_scale) * u, time);
        if (d < 0.0f) return;
        sr->Begin();
        if (trail)
        {
            DrawSlash(sr, trail, mx, my, ux, uy, d < SLASH ? d / SLASH * 0.6f : 0.6f + (d - SLASH) / 0.10f);
            if (d > SLASH * 0.6f) PileFx::DrawSeg(sr, trail, XMFLOAT2(mx + ux * 92.0f, my + uy * 92.0f), XMFLOAT2(mx - ux * 92.0f, my - uy * 92.0f), 3.0f, XMFLOAT4(1, 1, 1, 0.9f));   // 細い切り口
        }
        if (d > SLASH * 0.4f)
        {
            float f = 0.40f * expf(-(d - SLASH * 0.4f) / 0.035f);   // 一瞬の白い光
            if (f > 0.01f) sr->DrawSprite(TextureManager::Get("white"), 0, 0, sw, sh, 0.0f, XMFLOAT4(1, 1, 1, f));
        }
        sr->End();
        return;
    }

    // 2つに切れて落ちる
    if (!s_capture.BeginCapture(tr)) return;
    DrawCard(sr, tr, card, mx, my, SCALE, time);
    s_capture.EndCapture(tr);
    const float w = CardVisual::CARD_W * SCALE, h = CardVisual::CARD_H * SCALE;
    const float e = 1.0f - expf(-c / 0.05f), a = 1.0f - Clamp01((c - 0.28f) / 0.34f), glow = Clamp01(1.0f - c / 0.25f);
    sr->Begin();
    for (int side = -1; side <= 1; side += 2)
    {
        float slide = side * (15.0f * e + 46.0f * c), off = 5.0f * e + 40.0f * c;   // 切り口に沿ってスッとずれる・離れる
        XMFLOAT2 p(mx - ux * slide - uy * side * off, my - uy * slide + ux * side * off + (side < 0 ? 30.0f : 330.0f) * c * c);   // 下側は落ちる
        float rot = -(0.052f * e + 0.42f * c) * (side < 0 ? 1.0f : -0.8f);
        DrawHalf(sr, mx, my, w, h, sw, sh, side, p, rot, a, glow);
    }
    if (auto st = TextureManager::Get("fx_streak"))   // 切り口から散る細かい光
        for (int i = 0; i < 22; i++)
        {
            float life = 0.18f + 0.24f * Rand(i, 1);
            if (c > life) continue;
            float k = c / life, u = 190.0f * (Rand(i, 2) - 0.5f), sd = Rand(i, 3) < 0.5f ? -1.0f : 1.0f, sp = 60.0f + 200.0f * Rand(i, 4);
            float an = atan2f(ux * sd, -uy * sd) + (Rand(i, 5) - 0.5f), len = 5.0f + 13.0f * (1.0f - k);
            float x = mx + ux * u + cosf(an) * sp * c, y = my + uy * u + sinf(an) * sp * c + 120.0f * c * c;
            sr->DrawSprite(st, x - 2.0f, y - len / 2.0f, 4.0f, len, an + XM_PIDIV2, XMFLOAT4(1.0f, 0.95f, 0.9f, 1.0f - k));
        }
    sr->End();
}
