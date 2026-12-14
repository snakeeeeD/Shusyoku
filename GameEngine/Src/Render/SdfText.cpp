#include "SdfText.h"
#include "PerfStats.h"
#include "RenderConfig.h"
#include <d3dcompiler.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>

using namespace DirectX;
using Microsoft::WRL::ComPtr;

extern ID3D11RenderTargetView* g_pRenderTargetView;   // 画面（バックバッファ）。main.cpp

namespace
{
    ComPtr<ID3DBlob> Compile(const wchar_t* file, const char* target)
    {
        ComPtr<ID3DBlob> blob, err;
        if (FAILED(D3DCompileFromFile(file, nullptr, nullptr, "main", target, 0, 0, blob.GetAddressOf(), err.GetAddressOf())))
        {
            if (err) OutputDebugStringA((const char*)err->GetBufferPointer());
            return nullptr;
        }
        return blob;
    }

    // 他の描き方が使っている設定を覚えておき、描き終わったら戻す（文字を描いても周りの描画を壊さない）
    struct StateBackup
    {
        ID3D11DeviceContext* c;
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

        explicit StateBackup(ID3D11DeviceContext* ctx) : c(ctx)
        {
            c->IAGetInputLayout(layout.GetAddressOf());
            c->IAGetPrimitiveTopology(&topo);
            c->IAGetVertexBuffers(0, 1, vb.GetAddressOf(), &stride, &offset);
            c->IAGetIndexBuffer(ib.GetAddressOf(), &ibFormat, &ibOffset);
            c->VSGetShader(vs.GetAddressOf(), nullptr, nullptr);
            c->PSGetShader(ps.GetAddressOf(), nullptr, nullptr);
            c->VSGetConstantBuffers(0, 1, vcb.GetAddressOf());
            c->PSGetConstantBuffers(0, 1, pcb.GetAddressOf());
            c->PSGetShaderResources(0, 1, srv.GetAddressOf());
            c->PSGetSamplers(0, 1, sampler.GetAddressOf());
            c->OMGetBlendState(blend.GetAddressOf(), blendFactor, &sampleMask);
            c->OMGetDepthStencilState(depth.GetAddressOf(), &stencilRef);
            c->RSGetState(raster.GetAddressOf());
            c->OMGetRenderTargets(1, rtv.GetAddressOf(), dsv.GetAddressOf());
            c->RSGetViewports(&viewportCount, &viewport);
        }
        ~StateBackup()
        {
            c->IASetInputLayout(layout.Get());
            c->IASetPrimitiveTopology(topo);
            c->IASetVertexBuffers(0, 1, vb.GetAddressOf(), &stride, &offset);
            c->IASetIndexBuffer(ib.Get(), ibFormat, ibOffset);
            c->VSSetShader(vs.Get(), nullptr, 0);
            c->PSSetShader(ps.Get(), nullptr, 0);
            c->VSSetConstantBuffers(0, 1, vcb.GetAddressOf());
            c->PSSetConstantBuffers(0, 1, pcb.GetAddressOf());
            c->PSSetShaderResources(0, 1, srv.GetAddressOf());
            c->PSSetSamplers(0, 1, sampler.GetAddressOf());
            c->OMSetBlendState(blend.Get(), blendFactor, sampleMask);
            c->OMSetDepthStencilState(depth.Get(), stencilRef);
            c->RSSetState(raster.Get());
            c->OMSetRenderTargets(1, rtv.GetAddressOf(), dsv.Get());
            if (viewportCount) c->RSSetViewports(viewportCount, &viewport);
        }
    };
}

bool SdfText::Init(ID3D11Device* device, ID3D11DeviceContext* context)
{
    m_device = device;
    m_context = context;
    if (!m_atlas.Init()) return false;
    m_atlas.Prewarm(FontRole::Body, "Assets");   // json に出てくる字（約1000字、0.1秒ほど）を先に作る → 初めて出る字で引っかからない

    // シェーダー
    ComPtr<ID3DBlob> vsb = Compile(L"Shaders/SdfText_VS.hlsl", "vs_5_0");
    ComPtr<ID3DBlob> psb = Compile(L"Shaders/SdfText_PS.hlsl", "ps_5_0");
    if (!vsb || !psb) return false;
    if (FAILED(device->CreateVertexShader(vsb->GetBufferPointer(), vsb->GetBufferSize(), nullptr, m_vs.GetAddressOf()))) return false;
    if (FAILED(device->CreatePixelShader(psb->GetBufferPointer(), psb->GetBufferSize(), nullptr, m_ps.GetAddressOf()))) return false;
    const D3D11_INPUT_ELEMENT_DESC layout[] =
    {
        { "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT,       0, offsetof(Vertex, pos),       D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, offsetof(Vertex, uv),        D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(Vertex, fill),      D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR",    1, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(Vertex, outline),   D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 1, DXGI_FORMAT_R32_FLOAT,          0, offsetof(Vertex, outlinePx), D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };
    if (FAILED(device->CreateInputLayout(layout, _countof(layout), vsb->GetBufferPointer(), vsb->GetBufferSize(), m_layoutIA.GetAddressOf()))) return false;

    // 頂点（毎回書き換える）と、並び順（四角1つ＝三角形2つ。字の数ぶん先に作っておく）
    D3D11_BUFFER_DESC bd = {};
    bd.ByteWidth = sizeof(Vertex) * 4 * MAX_QUADS;
    bd.Usage = D3D11_USAGE_DYNAMIC;
    bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(device->CreateBuffer(&bd, nullptr, m_vb.GetAddressOf()))) return false;

    std::vector<uint16_t> idx((size_t)MAX_QUADS * 6);
    for (int q = 0; q < MAX_QUADS; ++q)
    {
        const uint16_t b = (uint16_t)(q * 4);
        const uint16_t quad[6] = { b, (uint16_t)(b + 1), (uint16_t)(b + 2), (uint16_t)(b + 2), (uint16_t)(b + 1), (uint16_t)(b + 3) };
        memcpy(&idx[(size_t)q * 6], quad, sizeof(quad));
    }
    bd = {};
    bd.ByteWidth = (UINT)(idx.size() * sizeof(uint16_t));
    bd.Usage = D3D11_USAGE_IMMUTABLE;
    bd.BindFlags = D3D11_BIND_INDEX_BUFFER;
    D3D11_SUBRESOURCE_DATA init = { idx.data(), 0, 0 };
    if (FAILED(device->CreateBuffer(&bd, &init, m_ib.GetAddressOf()))) return false;

    // 論理座標（1280x720）→ 画面。ビューポートを実解像度にしておけば、GPU が引き伸ばす（SpriteRenderer と同じ）
    XMMATRIX proj = XMMatrixTranspose(XMMatrixOrthographicOffCenterLH(0.0f, (float)LOGICAL_WIDTH, (float)LOGICAL_HEIGHT, 0.0f, 0.0f, 1.0f));
    bd = {};
    bd.ByteWidth = sizeof(XMMATRIX);
    bd.Usage = D3D11_USAGE_IMMUTABLE;
    bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    init = { &proj, 0, 0 };
    if (FAILED(device->CreateBuffer(&bd, &init, m_cb.GetAddressOf()))) return false;

    // アトラス（1byte の白黒画像。値＝ふちからの距離）
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = td.Height = GlyphAtlas::SIZE;
    td.MipLevels = td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(device->CreateTexture2D(&td, nullptr, m_atlasTex.GetAddressOf()))) return false;
    if (FAILED(device->CreateShaderResourceView(m_atlasTex.Get(), nullptr, m_atlasSrv.GetAddressOf()))) return false;

    D3D11_SAMPLER_DESC sd = {};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;   // 距離はなめらかに補間できる（SDF が拡大に強い理由）
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(device->CreateSamplerState(&sd, m_sampler.GetAddressOf()))) return false;

    D3D11_BLEND_DESC blend = {};   // SpriteRenderer と同じ半透明の重ね方
    auto& rt = blend.RenderTarget[0];
    rt.BlendEnable = TRUE;
    rt.SrcBlend = D3D11_BLEND_SRC_ALPHA;  rt.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;  rt.BlendOp = D3D11_BLEND_OP_ADD;
    rt.SrcBlendAlpha = D3D11_BLEND_ONE;   rt.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA; rt.BlendOpAlpha = D3D11_BLEND_OP_ADD;
    rt.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(device->CreateBlendState(&blend, m_blend.GetAddressOf()))) return false;

    D3D11_DEPTH_STENCIL_DESC dd = {};   // 奥行きは見ない
    dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    if (FAILED(device->CreateDepthStencilState(&dd, m_depth.GetAddressOf()))) return false;

    D3D11_RASTERIZER_DESC rd = {};      // 裏返し（伸び縮みで反転）でも消えないように
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;
    rd.DepthClipEnable = TRUE;
    if (FAILED(device->CreateRasterizerState(&rd, m_raster.GetAddressOf()))) return false;

    m_verts.reserve((size_t)MAX_QUADS * 4);
    m_ready = true;
    return true;
}

void SdfText::AddText(const wchar_t* text, float x, float y, float size, const Style& s)
{
    if (!m_ready || !text || size <= 0.0f) return;
    const float k = size / GlyphAtlas::BASE_PX;                   // 基準px → 論理px
    const float outlinePx = (s.outlineWidth > 0.0f && s.outline.w > 0.0f) ? s.outlineWidth / k : 0.0f;
    m_layout.Build(m_atlas, text, size, s.role, s.boxWidth);

    float top = y;
    if (s.centerV) top += (s.boxHeight - m_layout.Height()) * 0.5f;   // はみ出す時は上下に同じだけ（DirectWrite と同じ）
    float baseline = top + m_layout.Ascent();                         // 1行目の文字の足元
    const auto& glyphs = m_layout.Glyphs();
    for (const LaidLine& line : m_layout.Lines())
    {
        const float left = x + m_layout.LineLeft(line, s.boxWidth, s.centerH);
        for (uint32_t i = line.first; i < line.first + line.count; ++i)
        {
            const LaidGlyph& lg = glyphs[i];
            if (!lg.glyph || !lg.glyph->HasShape()) continue;
            XMFLOAT4 fill = s.fill;
            if (s.spans)   // 範囲の色（重なったら後の範囲が勝つ。DirectWrite と同じ）
                for (const Span& sp : *s.spans)
                    if (lg.index >= sp.start && lg.index < sp.start + sp.length) fill = sp.color;
            PushQuad(*lg.glyph, left + lg.x, baseline, k, s, fill, outlinePx);
        }
        baseline += m_layout.LineHeight();
    }
}

DirectX::XMFLOAT2 SdfText::Measure(const wchar_t* text, float size, FontRole role, float maxWidth)
{
    if (!m_ready || !text) return XMFLOAT2(0.0f, 0.0f);
    m_layout.Build(m_atlas, text, size, role, maxWidth);
    return XMFLOAT2(m_layout.Width(), m_layout.Height());
}

int SdfText::HitTest(const wchar_t* text, float size, FontRole role, float width, float mx, float my)
{
    if (!m_ready || !text || mx < 0.0f || my < 0.0f) return -1;
    m_layout.Build(m_atlas, text, size, role, width);
    const auto& lines = m_layout.Lines();
    const size_t row = (size_t)(my / m_layout.LineHeight());
    if (row >= lines.size()) return -1;
    const LaidLine& line = lines[row];
    for (uint32_t i = line.first; i < line.first + line.count; ++i)
    {
        const LaidGlyph& lg = m_layout.Glyphs()[i];
        if (mx >= lg.x && mx < lg.x + lg.advance) return (int)lg.index;
    }
    return -1;   // 行の右の空き
}

void SdfText::PushQuad(const Glyph& g, float penX, float baseline, float k, const Style& s,
    const XMFLOAT4& fill, float outlinePx)
{
    // 回転（手札の傾き）→ 伸び縮み、の順に動かす（DirectWrite で描いていた時と同じ順）
    const float c = cosf(s.rotation), sn = sinf(s.rotation);
    auto place = [&](float px, float py)
    {
        if (s.rotation != 0.0f)
        {
            const float dx = px - s.pivotX, dy = py - s.pivotY;
            px = s.pivotX + dx * c - dy * sn;
            py = s.pivotY + dx * sn + dy * c;
        }
        px = s.stretch.x + (px - s.stretch.x) * s.stretch.z;
        py = s.stretch.y + (py - s.stretch.y) * s.stretch.w;
        return XMFLOAT2(px, py);
    };
    // 上下のグラデーション：頂点ごとに濃さを決める（四角の中は GPU がなめらかにつなぐ）
    auto vert = [&](float px, float py, float u, float v)
    {
        XMFLOAT4 f = fill, o = s.outline;
        if (s.gradY1 > s.gradY0)
        {
            const float t = (std::min)(1.0f, (std::max)(0.0f, (py - s.gradY0) / (s.gradY1 - s.gradY0)));
            const float a = s.alphaTop + (s.alphaBot - s.alphaTop) * t;
            f.w *= a; o.w *= a;
        }
        m_verts.push_back({ place(px, py), XMFLOAT2(u, v), f, o, outlinePx });
    };
    const float l = penX + g.x0 * k, r = penX + g.x1 * k;
    const float t = baseline + g.y0 * k, b = baseline + g.y1 * k;
    vert(l, t, g.u0, g.v0);   // 左上
    vert(r, t, g.u1, g.v0);   // 右上
    vert(l, b, g.u0, g.v1);   // 左下
    vert(r, b, g.u1, g.v1);   // 右下
}

// 新しく作った字の行だけ GPU へ送る（毎回 4MB 全部は送らない）
void SdfText::UploadAtlas()
{
    if (!m_atlas.Dirty()) return;
    const int y0 = m_atlas.DirtyY0(), y1 = m_atlas.DirtyY1();
    const D3D11_BOX box = { 0, (UINT)y0, 0, (UINT)GlyphAtlas::SIZE, (UINT)y1, 1 };
    m_context->UpdateSubresource(m_atlasTex.Get(), 0, &box,
        m_atlas.Pixels() + (size_t)y0 * GlyphAtlas::SIZE, GlyphAtlas::SIZE, 0);
    m_atlas.ClearDirty();
}

void SdfText::Flush(ID3D11RenderTargetView* target)
{
    if (!m_ready) return;
    if (!m_verts.empty()) Draw(target ? target : g_pRenderTargetView);
    // 満杯になっていたら、描き終わった今のうちに空にする（次のコマから、使う字だけ作り直す）
    if (m_atlas.Full()) m_atlas.Reset();
}

void SdfText::Draw(ID3D11RenderTargetView* target)
{
    StateBackup backup(m_context);   // ここを抜ける時に元の設定へ戻る
    UploadAtlas();

    const UINT stride = sizeof(Vertex), offset = 0;
    m_context->IASetInputLayout(m_layoutIA.Get());
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_context->IASetVertexBuffers(0, 1, m_vb.GetAddressOf(), &stride, &offset);
    m_context->IASetIndexBuffer(m_ib.Get(), DXGI_FORMAT_R16_UINT, 0);
    m_context->VSSetShader(m_vs.Get(), nullptr, 0);
    m_context->PSSetShader(m_ps.Get(), nullptr, 0);
    m_context->VSSetConstantBuffers(0, 1, m_cb.GetAddressOf());
    m_context->PSSetShaderResources(0, 1, m_atlasSrv.GetAddressOf());
    m_context->PSSetSamplers(0, 1, m_sampler.GetAddressOf());
    const float factor[4] = {};
    m_context->OMSetBlendState(m_blend.Get(), factor, 0xffffffff);
    m_context->OMSetDepthStencilState(m_depth.Get(), 0);
    m_context->RSSetState(m_raster.Get());
    m_context->OMSetRenderTargets(1, &target, nullptr);   // ふだんは画面（カードを絵にまとめる時はその絵）
    D3D11_VIEWPORT vp = { 0.0f, 0.0f, (float)g_renderWidth, (float)g_renderHeight, 0.0f, 1.0f };
    m_context->RSSetViewports(1, &vp);

    const size_t quads = m_verts.size() / 4;
    for (size_t first = 0; first < quads; first += MAX_QUADS)   // 多すぎる時だけ分ける（ふだんは1回）
    {
        const size_t n = (std::min)(quads - first, (size_t)MAX_QUADS);
        D3D11_MAPPED_SUBRESOURCE mapped;
        if (FAILED(m_context->Map(m_vb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) break;
        memcpy(mapped.pData, &m_verts[first * 4], n * 4 * sizeof(Vertex));
        m_context->Unmap(m_vb.Get(), 0);
        m_context->DrawIndexed((UINT)(n * 6), 0, 0);
        PerfStats::CountDraw();
    }
    m_verts.clear();
}
