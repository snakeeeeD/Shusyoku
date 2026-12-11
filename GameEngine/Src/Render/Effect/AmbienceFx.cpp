#include "AmbienceFx.h"
#include "Renderer3D.h"
#include "TextureManager.h"
#include <cmath>

namespace
{
    // 粒を置く範囲（ワールド。盤面とその少し外）
    constexpr float MOTE_X0 = -7.5f, MOTE_X1 = 7.5f, MOTE_Z0 = -5.5f, MOTE_Z1 = 4.5f, MOTE_Y0 = 0.3f, MOTE_Y1 = 2.3f;
    constexpr float CLOUD_TILE = 24.0f;   // 雲の絵1枚の大きさ（ワールド）。つなぎ目のない絵なので、並べてずらし続ける
}

// 粒の置き方は毎回同じ（決まった種の乱数）。数が変わった時だけ作り直す
void AmbienceFx::MakeMotes(int count)
{
    m_motes.clear();
    unsigned s = 12345u;
    auto rnd = [&s]() { s = s * 1103515245u + 12345u; return ((s >> 16) & 0x7fff) / 32767.0f; };
    for (int i = 0; i < count; i++)
    {
        Mote m;
        m.x = MOTE_X0 + (MOTE_X1 - MOTE_X0) * rnd();
        m.y = MOTE_Y0 + (MOTE_Y1 - MOTE_Y0) * rnd();
        m.z = MOTE_Z0 + (MOTE_Z1 - MOTE_Z0) * rnd();
        m.phase = 6.2832f * rnd();
        m.speed = 0.5f + 0.8f * rnd();
        m.sizeT = rnd();
        m_motes.push_back(m);
    }
}

void AmbienceFx::DrawClouds(Renderer3D* r, const PostLook::Ambience& a) const
{
    if (!a.clouds) return;
    const float offX = fmodf(m_time * a.cloudSpeed, CLOUD_TILE), offZ = fmodf(m_time * a.cloudSpeed * 0.35f, CLOUD_TILE);
    r->SetDepthEnabled(false);
    for (int i = -2; i <= 1; i++)
        for (int j = -1; j <= 1; j++)
            r->DrawTileEx(TextureManager::Get("fx_cloud"), i * CLOUD_TILE + offX, j * CLOUD_TILE + offZ, CLOUD_TILE, CLOUD_TILE, 0.0f,
                XMFLOAT4(0.0f, 0.0f, 0.0f, a.cloudAlpha), 0.02f);
    r->SetDepthWrite(false);   // 深度は見るが書かない（ほかの板と同じ）に戻す
}

void AmbienceFx::DrawMotes(Renderer3D* r, const PostLook::Ambience& a)
{
    if (a.moteCount <= 0) return;
    if ((int)m_motes.size() != a.moteCount) MakeMotes(a.moteCount);
    const float t = m_time;
    r->SetDepthEnabled(false);      // 空中に浮かぶ物：キャラの前後を気にせず重ねる
    r->SetEmissive(a.moteGlow);     // 少し光らせて、ブルームでにじませる
    for (const Mote& m : m_motes)
    {
        // ゆっくり漂う（向きごとに違う速さの sin）＋またたき
        const float x = m.x + sinf(t * 0.21f * m.speed + m.phase) * 0.6f;
        const float y = m.y + sinf(t * 0.37f * m.speed + m.phase * 1.7f) * 0.25f;
        const float z = m.z + cosf(t * 0.17f * m.speed + m.phase) * 0.5f;
        const float twinkle = 0.35f + 0.65f * (0.5f + 0.5f * sinf(t * 1.3f * m.speed + m.phase * 3.0f));
        const float size = a.moteSizeMin + (a.moteSizeMax - a.moteSizeMin) * m.sizeT;
        r->DrawBillboard(TextureManager::Get("fx_softdot"), x, y, z, size, size, 0.0f,
            XMFLOAT4(a.moteColor.x, a.moteColor.y, a.moteColor.z, a.moteAlpha * twinkle));
    }
    r->SetEmissive(1.0f);
    r->SetDepthWrite(false);
}

void AmbienceFx::DrawShafts(Renderer3D* r, const PostLook::Ambience& a) const
{
    if (!a.shafts) return;
    const float t = m_time;
    // 2枚の光の筋を、違う速さで明るさと横の位置をゆっくり揺らす。揺れの幅も濃さに比例（弱でうすくした時に揺れだけ残らないように）
    const float a1 = a.shaftAlpha * (1.0f + 0.375f * sinf(t * 0.35f)), a2 = a.shaftAlpha * (0.8f + 0.375f * sinf(t * 0.27f + 2.0f));
    const float d1 = 0.015f * sinf(t * 0.11f), d2 = 0.02f * sinf(t * 0.08f + 1.0f);
    const XMFLOAT3& c = a.shaftColor;
    r->SetDepthEnabled(false);
    r->DrawScreenImage(TextureManager::Get("fx_shafts_a"), d1, 0.0f, 1.0f + d1, 1.0f, XMFLOAT4(c.x, c.y, c.z, a1));
    r->DrawScreenImage(TextureManager::Get("fx_shafts_b"), d2, 0.0f, 1.0f + d2, 1.0f, XMFLOAT4(c.x, c.y, c.z, a2));
    r->SetDepthWrite(false);
}
