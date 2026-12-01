#include "TitleLogo.h"
#include "SpriteRenderer.h"
#include "TextureManager.h"
#include "HandMotion.h"
#include "ScreenShake.h"
#include "Se.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace
{
    // 登場の時刻（秒）
    const float SLIDE_START = 0.35f, SLIDE = 0.30f;      // 左右から滑ってくる
    const float CLASH = SLIDE_START + SLIDE;             // ぶつかる
    const float SWORD_START = CLASH + 0.75f, SWORD = 0.17f;   // 1つになった題字を見せてから、剣が落ちる
    const float CUT = SWORD_START + SWORD;               // 断ち切る
    const float SOUND = CUT - 0.145f;                    // 剣の音（当たりは0.145秒）を、断ち切る瞬間に合わせる
    const float CUT_STOP = 0.09f;                        // その瞬間の間
    const float END = CUT + 0.85f;                       // 落ち着く
    // 位置と大きさ（画像は2倍の大きさで作ってある）
    const float Y = 104.0f, SCALE = 0.5f;
    const float THINK_X = -155.0f, SINK_X = 137.0f;      // くっついている時の、真ん中からのずれ
    const float GAP = 66.0f;                             // 断ち切られて離れる量（片側）
    float Rnd(float a, float b) { return a + (b - a) * (float)rand() / (float)RAND_MAX; }
    float Smooth(float a, float b, float v) { v = (std::max)(0.0f, (std::min)(1.0f, (v - a) / (b - a))); return v * v * (3 - 2 * v); }
}

void TitleLogo::Play()
{
    m_t = 0.0f; m_leave = -1.0f; m_stop = 0.0f; m_clashed = m_cut = false;
    m_gap = m_gapVel = m_squash = m_squashVel = m_tilt = m_tiltVel = m_wob = m_wobVel = 0.0f;
    m_sparks.clear();
}
void TitleLogo::Skip()
{
    Play();
    m_t = END + 0.01f;
    m_clashed = m_cut = true;
    m_gap = GAP;
}
void TitleLogo::Leave() { if (m_leave < 0.0f) m_leave = 0.0f; }
bool TitleLogo::Done() const { return m_leave < 0.0f && m_t > END; }

void TitleLogo::Burst(float x, float y, int n, float speed, float up, bool dust)
{
    for (int i = 0; i < n; i++)
    {
        float a = Rnd(0.0f, 6.2832f), v = sqrtf(Rnd(0.0f, 1.0f)) * speed;
        m_sparks.push_back({ x, y, cosf(a) * v, sinf(a) * v * 0.7f - up, Rnd(2.5f, dust ? 8.0f : 5.0f), Rnd(0.3f, 0.75f), dust });
    }
}

void TitleLogo::Update(float dt)
{
    dt = (std::min)(dt, 0.03f);
    for (auto& s : m_sparks) { s.x += s.vx * dt; s.y += s.vy * dt; s.vy += (s.dust ? 300.0f : 900.0f) * dt; s.vx *= 1.0f - 1.5f * dt; s.life -= dt; }
    m_sparks.erase(std::remove_if(m_sparks.begin(), m_sparks.end(), [](const Spark& s) { return s.life <= 0.0f; }), m_sparks.end());
    if (m_stop > 0.0f) { m_stop -= dt; return; }
    m_t += dt;
    if (m_leave >= 0.0f) m_leave += dt;

    if (!m_clashed && m_t >= CLASH)   // ぶつかる：つぶれて戻る
    {
        m_clashed = true; m_squashVel = 5.5f;
        Burst(m_w / 2.0f, Y, 22, 300.0f, 40.0f, false);
        ScreenShake::Add(0.35f);
        Se::Play("hit.mp3", 0.0f, 0.5f);
    }
    if (m_t >= SOUND && m_t - dt < SOUND) Se::Play(Se::TitleSword);
    if (!m_cut && m_t >= CUT)         // 断ち切る：一瞬止まり、左右へ弾き飛ばす
    {
        m_cut = true; m_stop = CUT_STOP;
        m_gapVel = 900.0f; m_tiltVel = 2.6f; m_wobVel = 3.2f;
        Burst(m_w / 2.0f, Y + 30.0f, 46, 620.0f, 110.0f, false);
        Burst(m_w / 2.0f, Y + 96.0f, 26, 380.0f, 60.0f, true);
        ScreenShake::Add(0.9f);
    }
    HandMotion::Spring(m_squash, m_squashVel, 0.0f, 17.0f, 0.30f, dt);
    HandMotion::Spring(m_gap, m_gapVel, m_cut ? GAP : 0.0f, 11.0f, 0.40f, dt);
    HandMotion::Spring(m_tilt, m_tiltVel, 0.0f, 10.0f, 0.28f, dt);
    HandMotion::Spring(m_wob, m_wobVel, 0.0f, 32.0f, 0.10f, dt);
}

void TitleLogo::DrawImage(SpriteRenderer* sr, const char* key, float cx, float cy, float scale, float rot, float alpha, float sx, float sy) const
{
    auto tex = TextureManager::Get(key);
    if (!tex || alpha <= 0.0f) return;
    ID3D11Resource* res = nullptr; tex->GetResource(&res);
    D3D11_TEXTURE2D_DESC td{}; static_cast<ID3D11Texture2D*>(res)->GetDesc(&td); res->Release();
    const float w = td.Width * scale * sx, h = td.Height * scale * sy;
    sr->DrawSprite(tex, cx - w / 2.0f, cy - h / 2.0f, w, h, rot, XMFLOAT4(1, 1, 1, alpha));
}

void TitleLogo::Draw(SpriteRenderer* sr) const
{
    const float cx = m_w / 2.0f;
    const float out = (m_leave < 0.0f) ? 0.0f : Smooth(0.25f, 0.75f, m_leave);   // 去る
    float u = (std::max)(0.0f, (std::min)(1.0f, (m_t - SLIDE_START) / SLIDE)); u = u * u;   // だんだん速く滑ってくる
    const float far_ = 760.0f * (1.0f - u) + 800.0f * out;
    const float sq = m_squash, sx = 1.0f - sq * 0.5f, sy = 1.0f + sq * 0.35f;

    sr->Begin();
    // 断ち切った時に飛び出すカード（題字の後ろ）
    const float fan = m_gap / GAP * (1.0f - out);
    if (m_cut)
        for (int k = 0; k < 2; k++)
        {
            const float sgn = k ? 1.0f : -1.0f;
            const float w = 96.0f, h = 134.0f, x = cx + sgn * 56.0f * fan, y = Y + 2.0f;
            sr->DrawSprite(TextureManager::Get("ui_card"), x - w / 2, y - h / 2, w, h, sgn * 0.26f * fan, k ? XMFLOAT4(0.16f, 0.33f, 0.9f, 1.0f - out) : XMFLOAT4(0.82f, 0.16f, 0.2f, 1.0f - out));
        }
    if (m_t > SLIDE_START)
    {
        DrawImage(sr, "logo_think", cx + THINK_X * sx - m_gap - far_, Y, SCALE, -m_tilt * 0.10f, 1.0f, sx, sy);
        DrawImage(sr, "logo_sink",  cx + SINK_X * sx + m_gap + far_, Y, SCALE, m_tilt * 0.10f, 1.0f, sx, sy);
    }
    // 断ち切る光（縦の線）
    const float f = m_t - CUT;
    if (m_cut && f < 0.22f)
    {
        float k = 1.0f - f / 0.22f;
        sr->DrawSprite(TextureManager::Get("white"), cx - 16.0f * k, -20.0f, 32.0f * k, 290.0f, 0.0f, XMFLOAT4(0.45f, 0.85f, 1.0f, 0.55f * k));
        sr->DrawSprite(TextureManager::Get("white"), cx - 6.0f * k, -20.0f, 12.0f * k, 290.0f, 0.0f, XMFLOAT4(1, 1, 1, k));
    }
    // 剣と or
    if (m_t > SWORD_START)
    {
        float v = (std::min)(1.0f, (m_t - SWORD_START) / SWORD); v *= v;
        const float y = -360.0f * (1.0f - v) - 420.0f * Smooth(0.0f, 0.3f, (std::max)(0.0f, m_leave));
        DrawImage(sr, "logo_sword", cx, Y - 6.0f + y, SCALE, m_wob * 0.06f, 1.0f);
        DrawImage(sr, "logo_or", cx, Y + 4.0f + y, SCALE * (1.0f + 0.9f * m_wob * m_wob), 0.0f, 1.0f);
    }
    for (auto& s : m_sparks)
    {
        float r = s.r * (std::min)(1.0f, s.life * 3.0f);
        sr->DrawSprite(TextureManager::Get("particle"), s.x - r, s.y - r, r * 2, r * 2, 0.0f,
            s.dust ? XMFLOAT4(0.87f, 0.82f, 0.68f, 0.8f) : XMFLOAT4(1.0f, 0.95f, 0.7f, 1.0f));
    }
    sr->End();
}
