#include "RenderTarget.h"

bool RenderTarget::Ensure(int w, int h)
{
    return Make(w, h, DXGI_FORMAT_B8G8R8A8_UNORM);
}

bool RenderTarget::Make(int w, int h, DXGI_FORMAT format)
{
    if (m_srv && m_w == w && m_h == h && m_format == format) return true;
    m_tex.Reset(); m_rtv.Reset(); m_srv.Reset();
    m_w = m_h = 0;

    D3D11_TEXTURE2D_DESC td = {};
    td.Width = w; td.Height = h;
    td.MipLevels = 1; td.ArraySize = 1;
    td.Format = format;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(m_device->CreateTexture2D(&td, nullptr, m_tex.GetAddressOf())) ||
        FAILED(m_device->CreateRenderTargetView(m_tex.Get(), nullptr, m_rtv.GetAddressOf())) ||
        FAILED(m_device->CreateShaderResourceView(m_tex.Get(), nullptr, m_srv.GetAddressOf())))
    {
        m_tex.Reset(); m_rtv.Reset(); m_srv.Reset();
        return false;
    }
    m_w = w; m_h = h; m_format = format;
    m_generation++;
    return true;
}

bool RenderTarget::CopyFromCurrent()
{
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> rtv;
    m_context->OMGetRenderTargets(1, rtv.GetAddressOf(), nullptr);
    if (!rtv) return false;
    Microsoft::WRL::ComPtr<ID3D11Resource> res; rtv->GetResource(res.GetAddressOf());
    Microsoft::WRL::ComPtr<ID3D11Texture2D> screen; if (FAILED(res.As(&screen))) return false;

    D3D11_TEXTURE2D_DESC td; screen->GetDesc(&td);
    if (!Make((int)td.Width, (int)td.Height, td.Format)) return false;   // 写すには、大きさも並びも同じでないといけない
    m_context->CopyResource(m_tex.Get(), screen.Get());
    return true;
}

void RenderTarget::Begin(bool clear)
{
    m_context->OMGetRenderTargets(1, m_savedRTV.ReleaseAndGetAddressOf(), m_savedDSV.ReleaseAndGetAddressOf());
    if (clear)
    {
        float c[4] = { 0, 0, 0, 0 };
        m_context->ClearRenderTargetView(m_rtv.Get(), c);
    }
    m_context->OMSetRenderTargets(1, m_rtv.GetAddressOf(), nullptr);   // ビューポートは画面と同じ大きさなので、そのまま
}

void RenderTarget::End()
{
    ID3D11RenderTargetView* rtv = m_savedRTV.Get();
    m_context->OMSetRenderTargets(1, &rtv, m_savedDSV.Get());
    m_savedRTV.Reset(); m_savedDSV.Reset();
}

bool RenderTarget::SetAlphaOnlyBlend()
{
    if (!m_alphaOnly)
    {
        D3D11_BLEND_DESC bd = {};
        bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALPHA;
        if (FAILED(m_device->CreateBlendState(&bd, m_alphaOnly.GetAddressOf()))) return false;
    }
    float bf[4] = {};
    m_context->OMSetBlendState(m_alphaOnly.Get(), bf, 0xffffffff);
    return true;
}
