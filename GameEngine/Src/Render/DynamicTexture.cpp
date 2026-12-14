#include "DynamicTexture.h"
#include <cstdint>

bool DynamicTexture::Create(ID3D11Device* device, int w, int h, Format format)
{
    Release();
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = w; td.Height = h;
    td.MipLevels = 1; td.ArraySize = 1;
    td.Format = (format == Format::R8) ? DXGI_FORMAT_R8_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;   // 書き換えは Upload（UpdateSubresource）で、変わった行だけ送る
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(device->CreateTexture2D(&td, nullptr, m_tex.GetAddressOf())) ||
        FAILED(device->CreateShaderResourceView(m_tex.Get(), nullptr, m_srv.GetAddressOf())))
    {
        Release();
        return false;
    }
    m_w = w; m_h = h;
    return true;
}

void DynamicTexture::Upload(ID3D11DeviceContext* context, const void* pixels, int rowBytes, int y0, int y1)
{
    if (!m_tex) return;
    if (y1 < 0 || y1 > m_h) y1 = m_h;
    if (y0 < 0) y0 = 0;
    if (y0 >= y1) return;
    const D3D11_BOX box = { 0, (UINT)y0, 0, (UINT)m_w, (UINT)y1, 1 };
    context->UpdateSubresource(m_tex.Get(), 0, &box,
        static_cast<const uint8_t*>(pixels) + (size_t)y0 * rowBytes, (UINT)rowBytes, 0);
}

void DynamicTexture::Release()
{
    m_tex.Reset(); m_srv.Reset();
    m_w = m_h = 0;
}
