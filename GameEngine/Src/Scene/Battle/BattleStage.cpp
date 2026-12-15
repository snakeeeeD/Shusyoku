#include "BattleStage.h"
#include "Renderer3D.h"
#include "TextureManager.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

BattleTheme BattleStage::LayerTheme(int layer)
{
    if (layer <= 1)
        return { "ground_grass",  { "deco_tree","deco_bush","deco_rock" },              { 3.2f,2.5f,3.3f }, { 3.8f,1.8f,2.1f },
                 "cell_stone", 4, { 0.80f, 0.76f, 0.66f, 0.92f } };
    if (layer == 2)
        return { "ground_cave",   { "deco_stalagmite","deco_crystal","deco_caverock" }, { 1.9f,2.4f,3.1f }, { 3.8f,3.4f,2.1f },
                 "cell_stone", 4, { 0.60f, 0.66f, 0.78f, 0.92f }, 0.85f };   // 洞窟は少し暗く
    return     { "ground_future", { "deco_pillar","deco_terminal","deco_techblock" },   { 1.2f,2.6f,3.2f }, { 3.8f,3.0f,2.2f },
                 "cell_panel", 1, { 0.62f, 0.70f, 0.78f, 0.92f }, 0.85f };   // 近未来も少し暗く
}

// 飾り（盤面の外側・後方と左右だけに少数。手前には置かずグリッドに被らせない）
void BattleStage::PlaceDecos(int cols, int rows)
{
    m_decos.clear();
    unsigned s = 20240820u;
    auto rnd = [&s]() { s = s * 1103515245u + 12345u; return (int)((s >> 16) & 0x7fff); };
    float gw = cols * 1.1f * 0.5f;                   // 盤面の半分の幅
    float gh = rows * 1.1f * 0.5f;                   // 盤面の半分の奥行き
    int placed = 0;
    for (int i = 0; i < 200 && placed < 14; i++)     // 最大14個まで（新しい絵は細かく目立つので控えめに）
    {
        float ang = ((rnd() % 1000) / 1000.0f) * 6.2832f;
        float m = 2.0f + ((rnd() % 1000) / 1000.0f) * 4.0f;   // フチから 2..6 外側
        float x = cosf(ang) * (gw + m);
        float z = sinf(ang) * (gh + m);
        if (z > gh - 0.5f) continue;                 // 手前(カメラ側)には置かない＝グリッドに被らない
        Deco d; d.x = x; d.z = z;
        int r = rnd() % 100;
        d.type = (r < 45) ? 0 : (r < 75) ? 1 : 2;
        d.scale = 0.8f + (rnd() % 100) / 100.0f * 0.6f;
        m_decos.push_back(d); placed++;
    }
    SetDecos(std::move(m_decos));
}

void BattleStage::SetDecos(std::vector<Deco> decos)
{
    m_decos = std::move(decos);
    // 描く順：奥（z が小さい＝画面の上）から手前へ
    std::sort(m_decos.begin(), m_decos.end(), [](const Deco& a, const Deco& b) { return a.z < b.z; });
}

void BattleStage::DrawShadowCasters(Renderer3D* r, const BattleTheme& th) const
{
    for (auto& dc : m_decos)
        r->DrawShadowCaster(TextureManager::Get(th.tex[dc.type]), dc.x, -0.10f, dc.z,
            th.w[dc.type] * dc.scale, th.h[dc.type] * dc.scale);
}

// 光る飾り：名前に glowDeco を含む物（空・null なら無し）
static bool IsGlowDeco(const char* tex, const char* glowDeco) { return glowDeco && *glowDeco && strstr(tex, glowDeco); }

void BattleStage::DrawGround(Renderer3D* r, const BattleTheme& th, bool shadowMap, const char* glowDeco, float decoGlow) const
{
    // 見下ろしの地面をタイル状に敷く（落ち影を受ける）
    r->SetLit(1.0f, 1.0f);   // 地面は背景：周りの暗さも近くの光も受ける
    r->SetShadowReceive(shadowMap);
    const float TILE = 6.0f;   // 1枚のワールドサイズ（テクスチャ1回分）
    const int   N = 6;         // 中心から±N枚
    for (int gz = -N; gz <= N; gz++)
        for (int gx = -N; gx <= N; gx++)
            r->DrawTile(TextureManager::Get(th.ground),
                gx * TILE, gz * TILE, TILE * 1.02f, XMFLOAT4(th.bright, th.bright, th.bright, 1), -0.06f);
    r->SetShadowReceive(false);

    r->SetDepthWrite(false);   // 透明な板が深度を書いて四角く抜けるのを防ぐ
    // 落ち影を使わない時のにせ影。先に全部描く（奥の飾りの本体に手前の影が乗るため）
    if (!(shadowMap && r->HasShadowMap()))
        for (auto& dc : m_decos)
        {
            float w = th.w[dc.type] * dc.scale, h = th.h[dc.type] * dc.scale;
            float lenX = -h * 0.45f, lenZ = -h * 0.7f;   // 斜めの向き×長さ
            float dl = sqrtf(lenX * lenX + lenZ * lenZ);
            float tuck = -0.1f;                           // 食い込み量（全種共通）
            r->DrawShadow(TextureManager::Get(th.tex[dc.type]),
                dc.x, dc.z - (lenZ / dl) * tuck, w, lenX, lenZ, XMFLOAT4(0.0f, 0.0f, 0.0f, 0.30f));
        }
    for (auto& dc : m_decos)
    {
        const bool glow = IsGlowDeco(th.tex[dc.type], glowDeco);
        r->SetLit(glow ? 0.0f : 1.0f, glow ? 0.0f : 1.0f);   // 光る飾りは自分が光源なので照らさない
        r->SetEmissive(glow ? decoGlow : 1.0f);
        r->DrawBillboard(TextureManager::Get(th.tex[dc.type]), dc.x, -0.10f, dc.z,
            th.w[dc.type] * dc.scale, th.h[dc.type] * dc.scale, 0.0f, XMFLOAT4(th.bright, th.bright, th.bright, 1));
    }
    r->SetEmissive(1.0f);
    r->SetLit(0.0f, 0.0f);
}

void BattleStage::DrawCell(Renderer3D* r, const BattleTheme& th, int col, int row,
    float x, float z, float lift, const XMFLOAT4& color)
{
    const float size = 1.0f + 0.02f * (lift / 0.10f);
    const char* tex = th.cellTex;   // 石板は数種をマスごとに使い分け（模様の繰り返しを消す）
    char name[24];
    if (th.cellVariants > 1) { std::snprintf(name, std::size(name), "%s_%d", th.cellTex, (col * 7 + row * 3) % th.cellVariants); tex = name; }
    if (lift > 0.01f)               // 浮いたマス：元の位置に暗い台を残して、厚みに見せる
        r->DrawTile(TextureManager::Get("white"), x, z, size,
            XMFLOAT4(color.x * 0.4f, color.y * 0.4f, color.z * 0.4f, 1.0f), 0.005f);
    r->DrawTile(TextureManager::Get(tex), x, z, size, color, lift);
}

int BattleStage::GlowLights(const BattleTheme& th, const char* glowDeco, const XMFLOAT4& colorRadius, XMFLOAT4* pos, XMFLOAT4* col, int max) const
{
    int n = 0;
    for (auto& dc : m_decos)
    {
        if (n >= max) break;
        if (!IsGlowDeco(th.tex[dc.type], glowDeco)) continue;
        pos[n] = XMFLOAT4(dc.x, 0.8f, dc.z, colorRadius.w * dc.scale);   // 大きい飾りほど遠くまで
        col[n] = XMFLOAT4(colorRadius.x, colorRadius.y, colorRadius.z, 0.0f);
        n++;
    }
    return n;
}
