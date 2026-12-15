// 描画の共通の窓口（Gfx.h）の D3D11 版。D3D11 の呼び出しは、ここに集める
#ifndef GFX_GL   // D3D11 版の構成だけ（GL 版は Gfx_GL.cpp）
#include "Gfx.h"
#include "Gfx_D3D11.h"     // D3D11 版だけにある出入り口（Direct2D の文字・ImGui・録画用）
#include "ShaderCache.h"   // シェーダーは一度だけ作って使い回す
#include "PerfStats.h"
#include <d3d11.h>
#include <dxgi.h>
#include <wrl/client.h>
#include <SDL3/SDL.h>      // 窓から Windows の窓の番号（HWND）を受け取る
#include <cstring>
#include <map>
#include <string>
#include <vector>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d3dcompiler.lib")

using Microsoft::WRL::ComPtr;

namespace Gfx
{
    struct Buffer
    {
        ComPtr<ID3D11Buffer> buffer;
        bool dynamic = false;
    };

    struct Texture
    {
        ComPtr<ID3D11Texture2D> tex;
        ComPtr<ID3D11ShaderResourceView> srv;   // 絵として読むとき
        ComPtr<ID3D11RenderTargetView> rtv;     // 描くとき（描き先にもできる絵だけ）
        ComPtr<ID3D11DepthStencilView> dsv;     // 奥行き（TexFormat::Depth だけ。srv でも読める＝落ち影）
        int w = 0, h = 0;
        DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
    };

    struct Program
    {
        ComPtr<ID3D11VertexShader> vs;
        ComPtr<ID3D11PixelShader> ps;
        ComPtr<ID3D11InputLayout> layout;
    };

    void BufferDeleter::operator()(Buffer* b) const { delete b; }
    void TextureDeleter::operator()(Texture* t) const { delete t; }

    namespace
    {
        ID3D11Device* s_device = nullptr;
        ID3D11DeviceContext* s_context = nullptr;
        IDXGISwapChain* s_swapChain = nullptr;           // 画面（窓に出す絵の束）
        ID3D11RenderTargetView* s_screenRTV = nullptr;   // 画面（バックバッファ）の描き先
        std::map<std::wstring, std::unique_ptr<Program>> s_programs;   // "頂点|ピクセル" のパス → 組
        ComPtr<ID3D11BlendState> s_blend[(int)Blend::Count];
        ComPtr<ID3D11DepthStencilState> s_depth[(int)Depth::Count];
        ComPtr<ID3D11RasterizerState> s_cull[(int)Cull::Count];
        ComPtr<ID3D11SamplerState> s_sampler[(int)Sampler::Count];

        struct SavedTarget { ComPtr<ID3D11RenderTargetView> rtv; ComPtr<ID3D11DepthStencilView> dsv; D3D11_VIEWPORT vp = {}; UINT vpCount = 1; };
        std::vector<SavedTarget> s_targetStack;   // PushRenderTarget で覚えた描き先

        DXGI_FORMAT ToDxgi(Format f)
        {
            switch (f)
            {
            case Format::Float1: return DXGI_FORMAT_R32_FLOAT;
            case Format::Float2: return DXGI_FORMAT_R32G32_FLOAT;
            case Format::Float3: return DXGI_FORMAT_R32G32B32_FLOAT;
            default:             return DXGI_FORMAT_R32G32B32A32_FLOAT;
            }
        }

        DXGI_FORMAT ToDxgi(TexFormat f)
        {
            switch (f)
            {
            case TexFormat::R8:    return DXGI_FORMAT_R8_UNORM;
            case TexFormat::BGRA8: return DXGI_FORMAT_B8G8R8A8_UNORM;
            case TexFormat::R11G11B10F: return DXGI_FORMAT_R11G11B10_FLOAT;
            case TexFormat::Depth: return DXGI_FORMAT_D32_FLOAT;
            default:               return DXGI_FORMAT_R8G8B8A8_UNORM;
            }
        }

        TexturePtr MakeTexture(int w, int h, DXGI_FORMAT format, const void* pixels, int rowBytes, bool renderTarget)
        {
            D3D11_TEXTURE2D_DESC td = {};
            td.Width = (UINT)w; td.Height = (UINT)h;
            td.MipLevels = 1; td.ArraySize = 1;
            td.Format = format;
            td.SampleDesc.Count = 1;
            td.Usage = D3D11_USAGE_DEFAULT;   // 書き換えは UpdateTexture（UpdateSubresource）で、変わった行だけ送る
            td.BindFlags = D3D11_BIND_SHADER_RESOURCE | (renderTarget ? D3D11_BIND_RENDER_TARGET : 0);
            D3D11_SUBRESOURCE_DATA sd = {};
            sd.pSysMem = pixels;
            sd.SysMemPitch = (UINT)rowBytes;

            TexturePtr t(new Texture());
            if (format == DXGI_FORMAT_D32_FLOAT)   // 奥行き：描き先の奥行き。絵としても読めるよう、中身は「型を決めない 32bit」で持つ
            {
                td.Format = DXGI_FORMAT_R32_TYPELESS;
                td.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
                D3D11_DEPTH_STENCIL_VIEW_DESC dd = {};   // 描く時は奥行きとして
                dd.Format = DXGI_FORMAT_D32_FLOAT;
                dd.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
                D3D11_SHADER_RESOURCE_VIEW_DESC sd2 = {};   // 読む時は 32bit の小数1つとして（落ち影で比べて読む）
                sd2.Format = DXGI_FORMAT_R32_FLOAT;
                sd2.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
                sd2.Texture2D.MipLevels = 1;
                if (FAILED(s_device->CreateTexture2D(&td, nullptr, t->tex.GetAddressOf())) ||
                    FAILED(s_device->CreateDepthStencilView(t->tex.Get(), &dd, t->dsv.GetAddressOf())) ||
                    FAILED(s_device->CreateShaderResourceView(t->tex.Get(), &sd2, t->srv.GetAddressOf())))
                    return nullptr;
                t->w = w; t->h = h; t->format = format;
                return t;
            }
            if (FAILED(s_device->CreateTexture2D(&td, pixels ? &sd : nullptr, t->tex.GetAddressOf())) ||
                FAILED(s_device->CreateShaderResourceView(t->tex.Get(), nullptr, t->srv.GetAddressOf())))
                return nullptr;
            if (renderTarget && FAILED(s_device->CreateRenderTargetView(t->tex.Get(), nullptr, t->rtv.GetAddressOf())))
                return nullptr;
            t->w = w; t->h = h; t->format = format;
            return t;
        }

        ID3D11RenderTargetView* TargetView(TextureRef target) { return target ? target->rtv.Get() : s_screenRTV; }

        void MakeStates()
        {
            {   // Blend::Alpha
                D3D11_BLEND_DESC d = {};
                auto& rt = d.RenderTarget[0];
                rt.BlendEnable = TRUE;
                rt.SrcBlend = D3D11_BLEND_SRC_ALPHA;
                rt.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
                rt.BlendOp = D3D11_BLEND_OP_ADD;
                rt.SrcBlendAlpha = D3D11_BLEND_ONE;
                rt.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;   // 透明度も重ねる（透明な別の絵に描いたとき、半透明の絵で穴があかないように）
                rt.BlendOpAlpha = D3D11_BLEND_OP_ADD;
                rt.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
                s_device->CreateBlendState(&d, s_blend[(int)Blend::Alpha].GetAddressOf());
            }
            {   // Blend::AlphaOnly（重ねずに、透明度だけ書く）
                D3D11_BLEND_DESC d = {};
                d.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALPHA;
                s_device->CreateBlendState(&d, s_blend[(int)Blend::AlphaOnly].GetAddressOf());
            }
            {   // Blend::AlphaSrcA と Blend::Additive（色の重ね方だけ違う）
                D3D11_BLEND_DESC d = {};
                auto& rt = d.RenderTarget[0];
                rt.BlendEnable = TRUE;
                rt.SrcBlend = D3D11_BLEND_SRC_ALPHA;
                rt.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
                rt.BlendOp = D3D11_BLEND_OP_ADD;
                rt.SrcBlendAlpha = D3D11_BLEND_ONE;
                rt.DestBlendAlpha = D3D11_BLEND_ZERO;
                rt.BlendOpAlpha = D3D11_BLEND_OP_ADD;
                rt.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
                s_device->CreateBlendState(&d, s_blend[(int)Blend::AlphaSrcA].GetAddressOf());
                rt.DestBlend = D3D11_BLEND_ONE;   // 下の色に光を足す
                s_device->CreateBlendState(&d, s_blend[(int)Blend::Additive].GetAddressOf());
            }
            // Blend::Opaque は作らない（nullptr を渡すと、D3D11 は「重ねずに上書き」になる）
            {   // Depth::Off
                D3D11_DEPTH_STENCIL_DESC d = {};
                d.DepthEnable = FALSE;
                d.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
                s_device->CreateDepthStencilState(&d, s_depth[(int)Depth::Off].GetAddressOf());
            }
            {   // Depth::Write と Depth::ReadOnly（奥行きを書くかだけ違う）
                D3D11_DEPTH_STENCIL_DESC d = {};
                d.DepthEnable = TRUE;
                d.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
                d.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
                s_device->CreateDepthStencilState(&d, s_depth[(int)Depth::Write].GetAddressOf());
                d.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
                s_device->CreateDepthStencilState(&d, s_depth[(int)Depth::ReadOnly].GetAddressOf());
            }
            {   // Cull::None
                D3D11_RASTERIZER_DESC d = {};
                d.FillMode = D3D11_FILL_SOLID;
                d.CullMode = D3D11_CULL_NONE;
                d.DepthClipEnable = TRUE;
                s_device->CreateRasterizerState(&d, s_cull[(int)Cull::None].GetAddressOf());
            }
            {   // Sampler::LinearClamp
                D3D11_SAMPLER_DESC d = {};
                d.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
                d.AddressU = d.AddressV = d.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
                d.MaxAnisotropy = 1;
                d.ComparisonFunc = D3D11_COMPARISON_NEVER;
                d.MinLOD = 0;
                d.MaxLOD = D3D11_FLOAT32_MAX;
                s_device->CreateSamplerState(&d, s_sampler[(int)Sampler::LinearClamp].GetAddressOf());
                d.AddressU = d.AddressV = d.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;   // ノイズを流すため、端でくり返す
                s_device->CreateSamplerState(&d, s_sampler[(int)Sampler::LinearWrap].GetAddressOf());
            }
            {   // Sampler::ShadowCompare（深さそのものを混ぜると境目がおかしくなるので、比べた 0/1 を混ぜる）
                D3D11_SAMPLER_DESC d = {};
                d.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
                d.AddressU = d.AddressV = d.AddressW = D3D11_TEXTURE_ADDRESS_BORDER;
                d.BorderColor[0] = d.BorderColor[1] = d.BorderColor[2] = d.BorderColor[3] = 1.0f;   // 絵の外は一番奥＝影なし
                d.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;   // この点の深さ <= 絵の深さ なら日なた
                d.MaxLOD = D3D11_FLOAT32_MAX;
                s_device->CreateSamplerState(&d, s_sampler[(int)Sampler::ShadowCompare].GetAddressOf());
            }
        }
    }

    std::uint64_t PrepareWindow() { return 0; }   // D3D11 は、ふつうの窓に描ける
    void BeginOverlay() {}                         // D3D11 は、今の描き先（画面）にそのまま描く

    bool Init(SDL_Window* window, int width, int height)
    {
        // D3D11 は Windows の窓の番号（HWND）に描く。SDL3 の窓から受け取る
        HWND hWnd = (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
        if (!hWnd) return false;

        DXGI_SWAP_CHAIN_DESC sd = {};
        sd.BufferCount = 1;
        sd.BufferDesc.Width = (UINT)width;
        sd.BufferDesc.Height = (UINT)height;
        sd.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        sd.BufferDesc.RefreshRate.Numerator = 60;
        sd.BufferDesc.RefreshRate.Denominator = 1;
        sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.OutputWindow = hWnd;
        sd.SampleDesc.Count = 1;
        sd.SampleDesc.Quality = 0;
        sd.Windowed = TRUE;

        D3D_FEATURE_LEVEL featureLevels[] = { D3D_FEATURE_LEVEL_11_0 };
        D3D_FEATURE_LEVEL featureLevel;
        if (FAILED(D3D11CreateDeviceAndSwapChain(
            nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
            D3D11_CREATE_DEVICE_BGRA_SUPPORT,   // Direct2D の文字も描けるように
            featureLevels, 1, D3D11_SDK_VERSION, &sd,
            &s_swapChain, &s_device, &featureLevel, &s_context)))
            return false;

        // 画面（バックバッファ）の描き先
        ID3D11Texture2D* backBuffer = nullptr;
        if (FAILED(s_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&backBuffer)))
            return false;
        const HRESULT hr = s_device->CreateRenderTargetView(backBuffer, nullptr, &s_screenRTV);
        backBuffer->Release();
        if (FAILED(hr))
            return false;
        s_context->OMSetRenderTargets(1, &s_screenRTV, nullptr);
        SetViewport(0.0f, 0.0f, (float)width, (float)height);

        // 自前の表示モード（窓／ボーダーレス）と競合する、DXGI の Alt+Enter フルスクリーンを止める
        ComPtr<IDXGIDevice> dxgiDev;
        ComPtr<IDXGIAdapter> adapter;
        ComPtr<IDXGIFactory> factory;
        if (SUCCEEDED(s_device->QueryInterface(IID_PPV_ARGS(dxgiDev.GetAddressOf()))) &&
            SUCCEEDED(dxgiDev->GetAdapter(adapter.GetAddressOf())) &&
            SUCCEEDED(adapter->GetParent(IID_PPV_ARGS(factory.GetAddressOf()))))
            factory->MakeWindowAssociation(hWnd, DXGI_MWA_NO_ALT_ENTER);

        MakeStates();
        return true;
    }

    void Shutdown()
    {
        s_programs.clear();
        s_targetStack.clear();
        for (auto& s : s_blend) s.Reset();
        for (auto& s : s_depth) s.Reset();
        for (auto& s : s_cull) s.Reset();
        for (auto& s : s_sampler) s.Reset();
        ShaderCache::Clear();   // 使い回していたシェーダーを手放す（デバイスより先に）
        if (s_context) s_context->ClearState();
        if (s_screenRTV) { s_screenRTV->Release(); s_screenRTV = nullptr; }
        if (s_swapChain) { s_swapChain->Release(); s_swapChain = nullptr; }
        if (s_context) { s_context->Release(); s_context = nullptr; }
        if (s_device) { s_device->Release(); s_device = nullptr; }
    }

    void Present()
    {
        s_swapChain->Present(0, 0);   // 垂直同期は待たない（コマの間隔は FramePacer がそろえる）
    }

    ID3D11Device* NativeDevice() { return s_device; }
    ID3D11DeviceContext* NativeContext() { return s_context; }
    IDXGISwapChain* NativeSwapChain() { return s_swapChain; }

    // ---------------- バッファ
    BufferPtr CreateBuffer(BufferKind kind, size_t bytes, const void* init, bool dynamic)
    {
        D3D11_BUFFER_DESC bd = {};
        bd.ByteWidth = (UINT)bytes;
        bd.BindFlags = kind == BufferKind::Vertex ? D3D11_BIND_VERTEX_BUFFER
                     : kind == BufferKind::Index16 ? D3D11_BIND_INDEX_BUFFER : D3D11_BIND_CONSTANT_BUFFER;
        bd.Usage = dynamic ? D3D11_USAGE_DYNAMIC : D3D11_USAGE_DEFAULT;
        bd.CPUAccessFlags = dynamic ? D3D11_CPU_ACCESS_WRITE : 0;
        D3D11_SUBRESOURCE_DATA sd = {};
        sd.pSysMem = init;

        BufferPtr b(new Buffer());
        b->dynamic = dynamic;
        if (FAILED(s_device->CreateBuffer(&bd, init ? &sd : nullptr, b->buffer.GetAddressOf())))
            return nullptr;
        return b;
    }

    void UpdateBuffer(Buffer* buffer, const void* data, size_t bytes)
    {
        if (!buffer) return;
        if (buffer->dynamic)   // 前の中身は捨てて、書き直す（GPU がまだ使っていても待たない）
        {
            D3D11_MAPPED_SUBRESOURCE ms;
            if (FAILED(s_context->Map(buffer->buffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &ms))) return;
            memcpy(ms.pData, data, bytes);
            s_context->Unmap(buffer->buffer.Get(), 0);
        }
        else
            s_context->UpdateSubresource(buffer->buffer.Get(), 0, nullptr, data, 0, 0);
    }

    // ---------------- 画像
    TexturePtr CreateTexture(int w, int h, TexFormat format, const void* pixels, bool renderTarget)
    {
        const int bytesPerPixel = (format == TexFormat::R8) ? 1 : 4;
        return MakeTexture(w, h, ToDxgi(format), pixels, w * bytesPerPixel, renderTarget);
    }

    void UpdateTexture(Texture* texture, const void* pixels, int rowBytes, int y0, int y1)
    {
        if (!texture) return;
        if (y1 < 0 || y1 > texture->h) y1 = texture->h;
        if (y0 < 0) y0 = 0;
        if (y0 >= y1) return;
        const D3D11_BOX box = { 0, (UINT)y0, 0, (UINT)texture->w, (UINT)y1, 1 };
        s_context->UpdateSubresource(texture->tex.Get(), 0, &box,
            static_cast<const uint8_t*>(pixels) + (size_t)y0 * rowBytes, (UINT)rowBytes, 0);
    }

    bool TextureSize(TextureRef texture, int& w, int& h)
    {
        w = h = 0;
        if (!texture) return false;
        w = texture->w; h = texture->h;
        return true;
    }

    std::uintptr_t NativeHandle(TextureRef texture)
    {
        return reinterpret_cast<std::uintptr_t>(texture ? texture->srv.Get() : nullptr);   // ImGui の D3D11 版は SRV を受け取る
    }

    ID3D11Texture2D* NativeTexture(TextureRef texture)
    {
        return texture ? texture->tex.Get() : nullptr;
    }

    // ---------------- 描き先
    void SetRenderTarget(TextureRef target)
    {
        ID3D11RenderTargetView* rtv = TargetView(target);
        s_context->OMSetRenderTargets(1, &rtv, nullptr);
    }

    void PushRenderTarget(TextureRef target, TextureRef depth)
    {
        SavedTarget s;
        s_context->OMGetRenderTargets(1, s.rtv.GetAddressOf(), s.dsv.GetAddressOf());
        s_context->RSGetViewports(&s.vpCount, &s.vp);
        s_targetStack.push_back(std::move(s));
        ID3D11RenderTargetView* rtv = TargetView(target);
        s_context->OMSetRenderTargets(1, &rtv, depth ? depth->dsv.Get() : nullptr);   // ビューポートは変えない（変える時は SetViewport）
    }

    void PushDepthTarget(TextureRef depth)
    {
        SavedTarget s;
        s_context->OMGetRenderTargets(1, s.rtv.GetAddressOf(), s.dsv.GetAddressOf());
        s_context->RSGetViewports(&s.vpCount, &s.vp);
        s_targetStack.push_back(std::move(s));
        s_context->OMSetRenderTargets(0, nullptr, depth ? depth->dsv.Get() : nullptr);   // 色の描き先は無し
    }

    void PopRenderTarget()
    {
        if (s_targetStack.empty()) return;
        SavedTarget& s = s_targetStack.back();
        ID3D11RenderTargetView* rtv = s.rtv.Get();
        s_context->OMSetRenderTargets(1, &rtv, s.dsv.Get());
        if (s.vpCount) s_context->RSSetViewports(s.vpCount, &s.vp);
        s_targetStack.pop_back();
    }

    void SetDepthTarget(TextureRef depth)
    {
        ComPtr<ID3D11RenderTargetView> rtv;
        s_context->OMGetRenderTargets(1, rtv.GetAddressOf(), nullptr);
        ID3D11RenderTargetView* r = rtv.Get();
        s_context->OMSetRenderTargets(1, &r, depth ? depth->dsv.Get() : nullptr);
    }

    void ClearDepth(TextureRef depth)
    {
        if (depth && depth->dsv) s_context->ClearDepthStencilView(depth->dsv.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);
    }

    void ClearColor(float r, float g, float b, float a)
    {
        ComPtr<ID3D11RenderTargetView> rtv;
        s_context->OMGetRenderTargets(1, rtv.GetAddressOf(), nullptr);
        if (!rtv) return;
        const float c[4] = { r, g, b, a };
        s_context->ClearRenderTargetView(rtv.Get(), c);
    }

    bool CopyCurrentTarget(TexturePtr& dst, bool* remade)
    {
        if (remade) *remade = false;
        ComPtr<ID3D11RenderTargetView> rtv;
        s_context->OMGetRenderTargets(1, rtv.GetAddressOf(), nullptr);
        if (!rtv) return false;
        ComPtr<ID3D11Resource> res; rtv->GetResource(res.GetAddressOf());
        ComPtr<ID3D11Texture2D> src; if (FAILED(res.As(&src))) return false;

        D3D11_TEXTURE2D_DESC td; src->GetDesc(&td);
        if (!dst || dst->w != (int)td.Width || dst->h != (int)td.Height || dst->format != td.Format)   // 写すには、大きさも並びも同じでないといけない
        {
            dst = MakeTexture((int)td.Width, (int)td.Height, td.Format, nullptr, 0, true);
            if (!dst) return false;
            if (remade) *remade = true;
        }
        s_context->CopyResource(dst->tex.Get(), src.Get());
        return true;
    }

    bool ReadScreen(std::vector<std::uint8_t>& rgba, int& w, int& h)
    {
        ComPtr<ID3D11Texture2D> back;
        if (FAILED(s_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)back.GetAddressOf()))) return false;
        D3D11_TEXTURE2D_DESC td;
        back->GetDesc(&td);
        td.Usage = D3D11_USAGE_STAGING;   // CPU から読める写しを作って、そこへ写す
        td.BindFlags = 0;
        td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        td.MiscFlags = 0;
        ComPtr<ID3D11Texture2D> staging;
        if (FAILED(s_device->CreateTexture2D(&td, nullptr, staging.GetAddressOf()))) return false;
        s_context->CopyResource(staging.Get(), back.Get());
        D3D11_MAPPED_SUBRESOURCE ms;
        if (FAILED(s_context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &ms))) return false;
        w = (int)td.Width; h = (int)td.Height;
        rgba.resize((size_t)w * h * 4);
        for (int y = 0; y < h; y++)
        {
            const std::uint8_t* src = static_cast<const std::uint8_t*>(ms.pData) + (size_t)y * ms.RowPitch;
            std::uint8_t* dst = &rgba[(size_t)y * w * 4];
            for (int x = 0; x < w; x++, src += 4, dst += 4)
            {
                dst[0] = src[2]; dst[1] = src[1]; dst[2] = src[0]; dst[3] = src[3];   // 画面は B, G, R, A の並び
            }
        }
        s_context->Unmap(staging.Get(), 0);
        return true;
    }

    void SetViewport(float x, float y, float w, float h)
    {
        const D3D11_VIEWPORT vp = { x, y, w, h, 0.0f, 1.0f };
        s_context->RSSetViewports(1, &vp);
    }

    // ---------------- 設定を覚えて戻す
    struct StateGuard::Saved
    {
        ComPtr<ID3D11InputLayout> layout;
        D3D11_PRIMITIVE_TOPOLOGY topo = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
        ComPtr<ID3D11Buffer> vb, ib, vcb, pcb;
        UINT stride = 0, offset = 0, ibOffset = 0;
        DXGI_FORMAT ibFormat = DXGI_FORMAT_UNKNOWN;
        ComPtr<ID3D11VertexShader> vs;
        ComPtr<ID3D11PixelShader> ps;
        ComPtr<ID3D11ShaderResourceView> srv;
        ComPtr<ID3D11SamplerState> sampler;
        ComPtr<ID3D11BlendState> blend;
        float blendFactor[4] = {};
        UINT sampleMask = 0;
        ComPtr<ID3D11DepthStencilState> depth;
        UINT stencilRef = 0;
        ComPtr<ID3D11RasterizerState> raster;
        ComPtr<ID3D11RenderTargetView> rtv;
        ComPtr<ID3D11DepthStencilView> dsv;
        D3D11_VIEWPORT viewport = {};
        UINT viewportCount = 1;
    };

    StateGuard::StateGuard() : m_saved(std::make_unique<Saved>())
    {
        ID3D11DeviceContext* c = s_context;
        Saved& s = *m_saved;
        c->IAGetInputLayout(s.layout.GetAddressOf());
        c->IAGetPrimitiveTopology(&s.topo);
        c->IAGetVertexBuffers(0, 1, s.vb.GetAddressOf(), &s.stride, &s.offset);
        c->IAGetIndexBuffer(s.ib.GetAddressOf(), &s.ibFormat, &s.ibOffset);
        c->VSGetShader(s.vs.GetAddressOf(), nullptr, nullptr);
        c->PSGetShader(s.ps.GetAddressOf(), nullptr, nullptr);
        c->VSGetConstantBuffers(0, 1, s.vcb.GetAddressOf());
        c->PSGetConstantBuffers(0, 1, s.pcb.GetAddressOf());
        c->PSGetShaderResources(0, 1, s.srv.GetAddressOf());
        c->PSGetSamplers(0, 1, s.sampler.GetAddressOf());
        c->OMGetBlendState(s.blend.GetAddressOf(), s.blendFactor, &s.sampleMask);
        c->OMGetDepthStencilState(s.depth.GetAddressOf(), &s.stencilRef);
        c->RSGetState(s.raster.GetAddressOf());
        c->OMGetRenderTargets(1, s.rtv.GetAddressOf(), s.dsv.GetAddressOf());
        c->RSGetViewports(&s.viewportCount, &s.viewport);
    }

    StateGuard::~StateGuard()
    {
        ID3D11DeviceContext* c = s_context;
        Saved& s = *m_saved;
        c->IASetInputLayout(s.layout.Get());
        c->IASetPrimitiveTopology(s.topo);
        c->IASetVertexBuffers(0, 1, s.vb.GetAddressOf(), &s.stride, &s.offset);
        c->IASetIndexBuffer(s.ib.Get(), s.ibFormat, s.ibOffset);
        c->VSSetShader(s.vs.Get(), nullptr, 0);
        c->PSSetShader(s.ps.Get(), nullptr, 0);
        c->VSSetConstantBuffers(0, 1, s.vcb.GetAddressOf());
        c->PSSetConstantBuffers(0, 1, s.pcb.GetAddressOf());
        c->PSSetShaderResources(0, 1, s.srv.GetAddressOf());
        c->PSSetSamplers(0, 1, s.sampler.GetAddressOf());
        c->OMSetBlendState(s.blend.Get(), s.blendFactor, s.sampleMask);
        c->OMSetDepthStencilState(s.depth.Get(), s.stencilRef);
        c->RSSetState(s.raster.Get());
        c->OMSetRenderTargets(1, s.rtv.GetAddressOf(), s.dsv.Get());
        if (s.viewportCount) c->RSSetViewports(s.viewportCount, &s.viewport);
    }

    // ---------------- シェーダー
    const Program* GetProgram(const wchar_t* vsPath, const wchar_t* psPath, const VertexAttr* attrs, int attrCount)
    {
        const std::wstring key = std::wstring(vsPath) + L"|" + psPath;
        if (auto it = s_programs.find(key); it != s_programs.end()) return it->second.get();

        std::vector<D3D11_INPUT_ELEMENT_DESC> desc;
        for (int i = 0; i < attrCount; i++)
            desc.push_back({ attrs[i].semantic, (UINT)attrs[i].semanticIndex, ToDxgi(attrs[i].format), 0,
                             (UINT)attrs[i].offset, D3D11_INPUT_PER_VERTEX_DATA, 0 });

        auto p = std::make_unique<Program>();
        p->vs = ShaderCache::VS(s_device, vsPath);
        p->ps = ShaderCache::PS(s_device, psPath);
        p->layout = ShaderCache::Layout(s_device, vsPath, desc.data(), (UINT)desc.size());
        if (!p->vs || !p->ps || !p->layout) return nullptr;   // 失敗は覚えない（直したらもう一度作れるように）
        return (s_programs[key] = std::move(p)).get();
    }

    // ---------------- 描く
    void SetProgram(const Program* program)
    {
        s_context->IASetInputLayout(program->layout.Get());
        s_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        s_context->VSSetShader(program->vs.Get(), nullptr, 0);
        s_context->PSSetShader(program->ps.Get(), nullptr, 0);
    }

    void SetVertexBuffer(const Buffer* buffer, int stride)
    {
        const UINT s = (UINT)stride, offset = 0;
        s_context->IASetVertexBuffers(0, 1, buffer->buffer.GetAddressOf(), &s, &offset);
    }

    void SetIndexBuffer(const Buffer* buffer)
    {
        s_context->IASetIndexBuffer(buffer->buffer.Get(), DXGI_FORMAT_R16_UINT, 0);
    }

    void SetUniform(int stages, int slot, const Buffer* buffer)
    {
        if (stages & VS) s_context->VSSetConstantBuffers((UINT)slot, 1, buffer->buffer.GetAddressOf());
        if (stages & PS) s_context->PSSetConstantBuffers((UINT)slot, 1, buffer->buffer.GetAddressOf());
    }

    void SetTexture(int slot, TextureRef texture)
    {
        ID3D11ShaderResourceView* srv = texture ? texture->srv.Get() : nullptr;
        s_context->PSSetShaderResources((UINT)slot, 1, &srv);
    }

    void SetSampler(int slot, Sampler sampler)
    {
        s_context->PSSetSamplers((UINT)slot, 1, s_sampler[(int)sampler].GetAddressOf());
    }

    void SetBlend(Blend blend)
    {
        const float factor[4] = {};
        s_context->OMSetBlendState(s_blend[(int)blend].Get(), factor, 0xffffffff);
    }

    void SetDepth(Depth depth)
    {
        s_context->OMSetDepthStencilState(s_depth[(int)depth].Get(), 0);
    }

    void SetCull(Cull cull)
    {
        s_context->RSSetState(s_cull[(int)cull].Get());
    }

    void Draw(int vertexCount, int firstVertex)
    {
        s_context->Draw((UINT)vertexCount, (UINT)firstVertex);
        PerfStats::CountDraw();
    }

    void DrawIndexed(int indexCount, int firstIndex, int baseVertex)
    {
        s_context->DrawIndexed((UINT)indexCount, (UINT)firstIndex, baseVertex);
        PerfStats::CountDraw();
    }
}
#endif
