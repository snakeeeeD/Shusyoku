#include "DynamicTexture.h"

bool DynamicTexture::Create(int w, int h, Format format)
{
    Release();
    m_tex = Gfx::CreateTexture(w, h, format);
    return m_tex != nullptr;
}

void DynamicTexture::Upload(const void* pixels, int rowBytes, int y0, int y1)
{
    Gfx::UpdateTexture(m_tex.get(), pixels, rowBytes, y0, y1);   // 送るのは変わった行だけ（範囲の切りそろえも Gfx で）
}

void DynamicTexture::Release()
{
    m_tex.reset();
}
