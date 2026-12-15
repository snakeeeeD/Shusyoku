#include "RenderTarget.h"

bool RenderTarget::Ensure(int w, int h)
{
    int tw = 0, th = 0;
    if (m_tex && !m_copied && Gfx::TextureSize(m_tex.get(), tw, th) && tw == w && th == h) return true;
    m_tex = Gfx::CreateTexture(w, h, Gfx::TexFormat::BGRA8, nullptr, true);
    m_copied = false;
    if (!m_tex) return false;
    m_generation++;
    return true;
}

bool RenderTarget::CopyFromCurrent()
{
    bool remade = false;
    if (!Gfx::CopyCurrentTarget(m_tex, &remade)) return false;   // 写すには、大きさも並びも同じでないといけない（違えば Gfx が作り直す）
    if (remade) { m_copied = true; m_generation++; }
    return true;
}

void RenderTarget::Begin(bool clear)
{
    Gfx::PushRenderTarget(m_tex.get());   // ビューポートは画面と同じ大きさなので、そのまま
    if (clear) Gfx::ClearColor(0, 0, 0, 0);
}

void RenderTarget::End()
{
    Gfx::PopRenderTarget();
}
