#include "CardBurn.h"
#include "TextRenderer.h"
#include "Renderer3D.h"
#include "RenderConfig.h"      // ŽÀÛ‚Ì‰ð‘œ“xig_renderWidth / g_renderHeightj
#include "EffectDataBase.h"    // —n‚¯‚éŒ©‚½–Ú‚ÌÞŽ¿ifx_dissolveB“G‚ð“|‚µ‚½‚Æ‚«‚Æ“¯‚¶j
#include "TextureManager.h"
#include "Gfx_D3D11.h"       // ŠG‚Ì’†giDirect2D ‚Ì•¶Žš‚Ì•`‚«æ‚ðì‚éBD3D11 ”Å‚¾‚¯j

bool CardBurn::EnsureTarget(TextRenderer* text)
{
    if (!m_target.Ensure(g_renderWidth, g_renderHeight)) return false;
    if (m_textGen != m_target.Generation())   // ŠG‚ªì‚è’¼‚³‚ê‚½F•¶Žš‚Ì•`‚«æ‚àì‚è’¼‚·
    {
        m_textTarget = text->CreateTextureTarget(Gfx::NativeTexture(m_target.Texture()));
        m_textGen = m_target.Generation();
    }
    return m_textTarget != nullptr;
}

bool CardBurn::BeginCapture(TextRenderer* text)
{
    if (!EnsureTarget(text)) return false;
    m_target.Begin(true);   // “§–¾‚Å“h‚è‚Â‚Ô‚µ‚ÄA•`‚«æ‚É‚·‚é
    text->SetTarget(m_textTarget.Get(), m_target.Texture());   // SDF ‚ÌŽš‚à“¯‚¶ŠG‚É•`‚­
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
    dp.premultiplied = 1.0f;   // ‚Ü‚Æ‚ß‚½ŠG‚ÍAF‚É“§–¾“x‚ªŠ|‚©‚Á‚½Œ`‚Å“ü‚Á‚Ä‚¢‚é
    r->DrawDissolveScreen(m_target.Texture(), TextureManager::Get(mat->noise), TextureManager::Get(mat->ramp), dp,
        x, y, w, h, XMFLOAT4(1, 1, 1, 1));
}
