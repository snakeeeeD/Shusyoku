#include "CardBurn.h"
#include "TextRenderer.h"
#include "Renderer3D.h"
#include "RenderConfig.h"      // 実際の解像度（g_renderWidth / g_renderHeight）
#include "EffectDataBase.h"    // 溶ける見た目の材質（fx_dissolve。敵を倒したときと同じ）
#include "TextureManager.h"

bool CardBurn::EnsureTarget()
{
    return m_target.Ensure(g_renderWidth, g_renderHeight);
}

bool CardBurn::BeginCapture(TextRenderer* text)
{
    if (!EnsureTarget()) return false;
    m_target.Begin(true);   // 透明で塗りつぶして、描き先にする
    text->SetTarget(m_target.Texture());   // 文字も同じ絵に描く
    m_capturing = true;
    return true;
}

void CardBurn::EndCapture(TextRenderer* text)
{
    if (!m_capturing) return;
    text->SetTarget(nullptr);
    m_target.End();
    m_capturing = false;
}

void CardBurn::Draw(Renderer3D* r, float x, float y, float w, float h, float progress, float seed)
{
    const FxMaterial* mat = EffectDataBase::GetMaterial("fx_dissolve");
    if (!mat || !m_target.Ready()) return;
    DissolveParams dp;
    dp.progress = progress;
    dp.noiseScale = mat->noiseScale; dp.glow = mat->glow;
    dp.seed = seed;
    dp.premultiplied = 1.0f;   // まとめた絵は、色に透明度が掛かった形で入っている
    r->DrawDissolveScreen(m_target.Texture(), TextureManager::Get(mat->noise), TextureManager::Get(mat->ramp), dp,
        x, y, w, h, XMFLOAT4(1, 1, 1, 1));
}
