#include <d3d11.h>
#include "PerfStats.h"
#include <d3dcompiler.h>
#include <DirectXMath.h>
#include <algorithm>
#include "Renderer3D.h"
#include "RenderConfig.h"   // 論理座標の大きさ（DrawDissolveScreen）

#pragma comment(lib, "d3dcompiler.lib")

using namespace DirectX;

Renderer3D::Renderer3D()
    : m_device(nullptr), m_context(nullptr)
    , m_screenWidth(0), m_screenHeight(0)
{
}

Renderer3D::~Renderer3D() {}

namespace {
    struct BlurCB { XMFLOAT2 texel; float radius; float pad; };
    struct BlurVtx { XMFLOAT2 pos; XMFLOAT2 uv; };
}

bool Renderer3D::Init(ID3D11Device* device, ID3D11DeviceContext* context,
    int screenWidth, int screenHeight)
{
    m_device = device;
    m_context = context;
    m_screenWidth = screenWidth;
    m_screenHeight = screenHeight;

    // デフォルトカメラ（斜め上から見下ろす）
    SetCamera(
        XMFLOAT3(-0.6f, 13.0f, 5.0f),   // カメラ位置
        XMFLOAT3(-0.6f, -2.0f, 0.0f),   // 注視点
        XMFLOAT3(0.0f, 1.0f, 0.0f)    // 上方向
    );

    // 透視投影行列
    m_projectionMatrix = XMMatrixPerspectiveFovLH(
        XMConvertToRadians(45.0f),
        (float)screenWidth / (float)screenHeight,
        0.1f, 100.0f
    );

    if (!CreateShaders()) return false;
    if (!CreateBuffers()) return false;

    // サンプラー
    D3D11_SAMPLER_DESC sampDesc = {};
    sampDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sampDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;
    sampDesc.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(m_device->CreateSamplerState(&sampDesc, m_samplerState.GetAddressOf())))
        return false;

    // ブレンドステート
    D3D11_BLEND_DESC blendDesc = {};
    blendDesc.RenderTarget[0].BlendEnable = TRUE;
    blendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    blendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
    blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(m_device->CreateBlendState(&blendDesc, m_blendState.GetAddressOf())))
        return false;
    // 加算合成：下の色に光を足す（重ねても下を隠さない）
    blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
    if (FAILED(m_device->CreateBlendState(&blendDesc, m_blendAdd.GetAddressOf())))
        return false;

    // ラスタライザー
    D3D11_RASTERIZER_DESC rasterDesc = {};
    rasterDesc.FillMode = D3D11_FILL_SOLID;
    rasterDesc.CullMode = D3D11_CULL_NONE;
    rasterDesc.DepthClipEnable = TRUE;
    if (FAILED(m_device->CreateRasterizerState(&rasterDesc, m_rasterState.GetAddressOf())))
        return false;

    // 深度ステンシル
    D3D11_TEXTURE2D_DESC depthDesc = {};
    depthDesc.Width = g_renderWidth;
    depthDesc.Height = g_renderHeight;
    depthDesc.MipLevels = 1;
    depthDesc.ArraySize = 1;
    depthDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    depthDesc.SampleDesc.Count = 1;
    depthDesc.Usage = D3D11_USAGE_DEFAULT;
    depthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;

    ComPtr<ID3D11Texture2D> depthTexture;
    if (FAILED(m_device->CreateTexture2D(&depthDesc, nullptr, depthTexture.GetAddressOf())))
        return false;
    if (FAILED(m_device->CreateDepthStencilView(depthTexture.Get(), nullptr, m_depthStencilView.GetAddressOf())))
        return false;
    D3D11_DEPTH_STENCIL_DESC dsDesc = {};
    dsDesc.DepthEnable = TRUE;
    dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    dsDesc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    if (FAILED(m_device->CreateDepthStencilState(&dsDesc, m_depthStencilState.GetAddressOf())))
        return false;

    D3D11_DEPTH_STENCIL_DESC dsNoWrite = {};
    dsNoWrite.DepthEnable = TRUE;
    dsNoWrite.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    dsNoWrite.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    if (FAILED(m_device->CreateDepthStencilState(&dsNoWrite, m_depthNoWriteState.GetAddressOf())))
        return false;

    D3D11_DEPTH_STENCIL_DESC dsDisabled = {};
    dsDisabled.DepthEnable = FALSE;
    dsDisabled.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    if (FAILED(m_device->CreateDepthStencilState(&dsDisabled, m_depthDisabledState.GetAddressOf())))
        return false;

    if (!InitFx()) return false;
    return true;
}

void Renderer3D::SetCamera(XMFLOAT3 pos, XMFLOAT3 target, XMFLOAT3 up)
{
    m_cameraPos = pos;
    m_viewMatrix = XMMatrixLookAtLH(
        XMLoadFloat3(&pos),
        XMLoadFloat3(&target),
        XMLoadFloat3(&up)
    );

    // カメラのX軸回転角を自動計算
    float dx = pos.x - target.x;
    float dy = pos.y - target.y;
    float dz = pos.z - target.z;
    float horizontalDist = sqrtf(dx * dx + dz * dz);
    m_cameraPitchAngle = atan2f(dy, horizontalDist); // ラジアン
}

bool Renderer3D::CreateShaders()
{
    HRESULT hr;
    ID3DBlob* pVSBlob = nullptr;
    ID3DBlob* pPSBlob = nullptr;
    ID3DBlob* pErrorBlob = nullptr;

    hr = D3DCompileFromFile(L"Shaders/3D_VS.hlsl", nullptr, nullptr,
        "main", "vs_5_0", 0, 0, &pVSBlob, &pErrorBlob);
    if (FAILED(hr))
    {
        if (pErrorBlob) {
            OutputDebugStringA((char*)pErrorBlob->GetBufferPointer());
            pErrorBlob->Release();
        }
        return false;
    }

    hr = m_device->CreateVertexShader(pVSBlob->GetBufferPointer(), pVSBlob->GetBufferSize(),
        nullptr, m_vertexShader.GetAddressOf());
    if (FAILED(hr)) {
        pVSBlob->Release();
        return false;
    }

    D3D11_INPUT_ELEMENT_DESC layout[] =
    {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0,  D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,    0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };
    hr = m_device->CreateInputLayout(layout, 2, pVSBlob->GetBufferPointer(),
        pVSBlob->GetBufferSize(), m_inputLayout.GetAddressOf());
    pVSBlob->Release();
    if (FAILED(hr)) return false;

    hr = D3DCompileFromFile(L"Shaders/3D_PS.hlsl", nullptr, nullptr,
        "main", "ps_5_0", 0, 0, &pPSBlob, &pErrorBlob);
    if (FAILED(hr))
    {
        if (pErrorBlob) {
            OutputDebugStringA((char*)pErrorBlob->GetBufferPointer());
            pErrorBlob->Release();
        }
        return false;
    }

    hr = m_device->CreatePixelShader(pPSBlob->GetBufferPointer(), pPSBlob->GetBufferSize(),
        nullptr, m_pixelShader.GetAddressOf());
    pPSBlob->Release();
    if (FAILED(hr)) return false;

    return true;
}

bool Renderer3D::CreateBuffers()
{
    // 床タイル用頂点（XZ平面）
    Vertex3D vertices[] =
    {
        { XMFLOAT3(-0.5f, 0.0f,  0.5f), XMFLOAT2(0.0f, 0.0f) },
        { XMFLOAT3(0.5f, 0.0f,  0.5f), XMFLOAT2(1.0f, 0.0f) },
        { XMFLOAT3(-0.5f, 0.0f, -0.5f), XMFLOAT2(0.0f, 1.0f) },
        { XMFLOAT3(0.5f, 0.0f, -0.5f), XMFLOAT2(1.0f, 1.0f) },
    };

    D3D11_BUFFER_DESC bd = {};
    bd.Usage = D3D11_USAGE_DEFAULT;
    bd.ByteWidth = sizeof(vertices);
    bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA initData = {};
    initData.pSysMem = vertices;
    if (FAILED(m_device->CreateBuffer(&bd, &initData, m_vertexBuffer.GetAddressOf())))
        return false;

    WORD indices[] = { 0, 1, 2, 2, 1, 3 };
    bd.ByteWidth = sizeof(indices);
    bd.BindFlags = D3D11_BIND_INDEX_BUFFER;
    initData.pSysMem = indices;
    if (FAILED(m_device->CreateBuffer(&bd, &initData, m_indexBuffer.GetAddressOf())))
        return false;

    bd.ByteWidth = sizeof(ConstantBuffer3D);
    bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    if (FAILED(m_device->CreateBuffer(&bd, nullptr, m_constantBuffer.GetAddressOf())))
        return false;


    // ビルボード用頂点（XY平面）
    Vertex3D billboardVertices[] =
    {
        { XMFLOAT3(-0.5f,  1.0f, 0.0f), XMFLOAT2(0.0f, 0.0f) },
        { XMFLOAT3(0.5f,  1.0f, 0.0f), XMFLOAT2(1.0f, 0.0f) },
        { XMFLOAT3(-0.5f,  0.0f, 0.0f), XMFLOAT2(0.0f, 1.0f) },
        { XMFLOAT3(0.5f,  0.0f, 0.0f), XMFLOAT2(1.0f, 1.0f) },
    };

    bd.ByteWidth = sizeof(billboardVertices);
    bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    initData.pSysMem = billboardVertices;
    if (FAILED(m_device->CreateBuffer(&bd, &initData, m_billboardVertexBuffer.GetAddressOf())))
        return false;

    // 四隅を自由に決める板用（DrawQuad が描くたびに書き換える）
    bd.Usage = D3D11_USAGE_DYNAMIC;
    bd.ByteWidth = sizeof(Vertex3D) * 4;
    bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(m_device->CreateBuffer(&bd, nullptr, m_quadVertexBuffer.GetAddressOf())))
        return false;
    return true;
}

void Renderer3D::Begin()
{
    // 深度バッファクリア
    m_context->ClearDepthStencilView(m_depthStencilView.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);

    // 深度バッファをセット
    ID3D11RenderTargetView* rtv = nullptr;
    m_context->OMGetRenderTargets(1, &rtv, nullptr);
    m_context->OMSetRenderTargets(1, &rtv, m_depthStencilView.Get());
    if (rtv) rtv->Release();

    m_context->IASetInputLayout(m_inputLayout.Get());
    m_context->VSSetShader(m_vertexShader.Get(), nullptr, 0);
    m_context->PSSetShader(m_pixelShader.Get(), nullptr, 0);

    UINT stride = sizeof(Vertex3D);
    UINT offset = 0;
    m_context->IASetVertexBuffers(0, 1, m_vertexBuffer.GetAddressOf(), &stride, &offset);
    m_context->IASetIndexBuffer(m_indexBuffer.Get(), DXGI_FORMAT_R16_UINT, 0);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    m_context->PSSetSamplers(0, 1, m_samplerState.GetAddressOf());

    float blendFactor[4] = {};
    m_context->OMSetBlendState(m_blendState.Get(), blendFactor, 0xffffffff);

    m_context->RSSetState(m_rasterState.Get());
    m_context->OMSetDepthStencilState(m_depthStencilState.Get(), 0);
}

void Renderer3D::End()
{
    // 深度バッファを外す
    ID3D11RenderTargetView* rtv = nullptr;
    m_context->OMGetRenderTargets(1, &rtv, nullptr);
    m_context->OMSetRenderTargets(1, &rtv, nullptr);
    if (rtv) rtv->Release();
}

void Renderer3D::SetDepthWrite(bool enabled)
{
    if (enabled)
        m_context->OMSetDepthStencilState(m_depthStencilState.Get(), 0);
    else
        m_context->OMSetDepthStencilState(m_depthNoWriteState.Get(), 0);
}

void Renderer3D::SetAdditive(bool on)
{
    float bf[4] = {};
    m_context->OMSetBlendState(on ? m_blendAdd.Get() : m_blendState.Get(), bf, 0xffffffff);
}

void Renderer3D::SetDepthEnabled(bool enabled)
{
    if (enabled)
        m_context->OMSetDepthStencilState(m_depthStencilState.Get(), 0);
    else
        m_context->OMSetDepthStencilState(m_depthDisabledState.Get(), 0);
}

void Renderer3D::DrawTile(ID3D11ShaderResourceView* texture,
    float x, float z, float size, const XMFLOAT4& color, float y)
{
    XMMATRIX world = XMMatrixScaling(size, 1.0f, size) *
        XMMatrixTranslation(x, y, z);

    ConstantBuffer3D cb;
    cb.World = XMMatrixTranspose(world);
    cb.View = XMMatrixTranspose(m_viewMatrix);
    cb.Projection = XMMatrixTranspose(m_projectionMatrix);
    SetColor(cb, color);

    m_context->UpdateSubresource(m_constantBuffer.Get(), 0, nullptr, &cb, 0, 0);
    m_context->VSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());
    m_context->PSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());
    m_context->PSSetShaderResources(0, 1, &texture);
    m_context->DrawIndexed(6, 0, 0);
    PerfStats::CountDraw();
}

void Renderer3D::DrawTileEx(ID3D11ShaderResourceView* texture,
    float x, float z, float width, float depth,
    float rotationY, const XMFLOAT4& color ,float y)
{
    XMMATRIX world = XMMatrixScaling(width, 1.0f, depth) *
        XMMatrixRotationY(rotationY) *
        XMMatrixTranslation(x, y, z);

    ConstantBuffer3D cb;
    cb.World = XMMatrixTranspose(world);
    cb.View = XMMatrixTranspose(m_viewMatrix);
    cb.Projection = XMMatrixTranspose(m_projectionMatrix);
    SetColor(cb, color);
    cb.Extra.x = m_whiteMix;

    m_context->UpdateSubresource(m_constantBuffer.Get(), 0, nullptr, &cb, 0, 0);
    m_context->VSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());
    m_context->PSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());
    m_context->PSSetShaderResources(0, 1, &texture);
    m_context->DrawIndexed(6, 0, 0);
    PerfStats::CountDraw();
}

void Renderer3D::DrawBillboard(ID3D11ShaderResourceView* texture,
    float x, float y, float z,
    float width, float height,
    float rotation,
    const XMFLOAT4& color,
    const XMFLOAT4& uvRect)
{
    XMMATRIX scale = XMMatrixScaling(width, height, 1.0f);
    XMMATRIX rotY = XMMatrixRotationY(rotation);
    XMMATRIX rotX = XMMatrixRotationX(XMConvertToRadians(s_billboardPitch));  // 角度をカメラのほうに
    XMMATRIX trans = XMMatrixTranslation(x, y, z);
    XMMATRIX world = scale * rotX * rotY * trans;

    ConstantBuffer3D cb;
    cb.World = XMMatrixTranspose(world);
    cb.View = XMMatrixTranspose(m_viewMatrix);
    cb.Projection = XMMatrixTranspose(m_projectionMatrix);
    SetColor(cb, color);
    cb.UvRect = uvRect;

    m_context->UpdateSubresource(m_constantBuffer.Get(), 0, nullptr, &cb, 0, 0);
    m_context->VSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());
    m_context->PSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());
    m_context->PSSetShaderResources(0, 1, &texture);

    UINT stride = sizeof(Vertex3D);
    UINT offset = 0;
    m_context->IASetVertexBuffers(0, 1, m_billboardVertexBuffer.GetAddressOf(), &stride, &offset);
    m_context->DrawIndexed(6, 0, 0);
    PerfStats::CountDraw();
    m_context->IASetVertexBuffers(0, 1, m_vertexBuffer.GetAddressOf(), &stride, &offset);
}

void Renderer3D::DrawShadow(ID3D11ShaderResourceView* texture,
    float baseX, float baseZ, float width, float lenX, float lenZ,
    const XMFLOAT4& color)
{
    // 影の伸び方向(lenX,lenZ)。幅はその垂直方向へ
    float pl = sqrtf(lenX * lenX + lenZ * lenZ);
    float perpX = (pl > 1e-4f) ? -lenZ / pl : 1.0f;
    float perpZ = (pl > 1e-4f) ? lenX / pl : 0.0f;

    // 立てquad(ローカルy:-0.5=足元, +0.5=頭)を地面へシアー投影
    // 底辺はワールドX固定(斜め補正なし)、上端(頭)だけ(lenX,lenZ)へ倒す
    XMMATRIX world(
        width, 0.0f, 0.0f, 0.0f,     // ローカルx → 幅(ワールドX固定＝底は補正なし)
        lenX, 0.0f, lenZ, 0.0f,     // ローカルy(0=足元..1=頭) → 影の伸び(斜め)
        0.0f, 1.0f, 0.0f, 0.0f,     // ローカルz(未使用)
        baseX, -0.04f, baseZ, 1.0f);  // 足元(ローカルy=0)を基点

    ConstantBuffer3D cb;
    cb.World = XMMatrixTranspose(world);
    cb.View = XMMatrixTranspose(m_viewMatrix);
    cb.Projection = XMMatrixTranspose(m_projectionMatrix);
    SetColor(cb, color);

    m_context->UpdateSubresource(m_constantBuffer.Get(), 0, nullptr, &cb, 0, 0);
    m_context->VSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());
    m_context->PSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());
    m_context->PSSetShaderResources(0, 1, &texture);

    UINT stride = sizeof(Vertex3D);
    UINT offset = 0;
    m_context->IASetVertexBuffers(0, 1, m_billboardVertexBuffer.GetAddressOf(), &stride, &offset);
    m_context->DrawIndexed(6, 0, 0);
    PerfStats::CountDraw();
    m_context->IASetVertexBuffers(0, 1, m_vertexBuffer.GetAddressOf(), &stride, &offset);
}

void Renderer3D::DrawStreak(ID3D11ShaderResourceView* texture, const XMFLOAT3& head, const XMFLOAT3& dir,
    float length, float width, const XMFLOAT4& color)
{
    XMMATRIX invView = XMMatrixInverse(nullptr, m_viewMatrix);
    XMVECTOR fwd = invView.r[2];                                         // カメラの前
    XMVECTOR d = XMLoadFloat3(&dir);
    if (XMVectorGetX(XMVector3LengthSq(d)) < 1e-8f) d = invView.r[1];    // 止まっている時は画面の上向き
    d = XMVector3Normalize(d);
    XMVECTOR side = XMVector3Cross(d, fwd);                              // 伸ばす向きとカメラの前の両方に直角＝幅の向き
    if (XMVectorGetX(XMVector3LengthSq(side)) < 1e-6f) side = invView.r[0];   // まっすぐカメラへ飛ぶ時はカメラの右
    side = XMVector3Normalize(side);

    XMMATRIX world;
    world.r[0] = XMVectorScale(side, width);                             // ローカルx（-0.5..0.5）→ 幅
    world.r[1] = XMVectorScale(d, length);                               // ローカルy（0=尾..1=頭）→ 長さ
    world.r[2] = fwd;                                                    // ローカルz（使わない）
    world.r[3] = XMVectorSetW(XMVectorSubtract(XMLoadFloat3(&head), world.r[1]), 1.0f);   // 尾を基点に

    ConstantBuffer3D cb;
    cb.World = XMMatrixTranspose(world);
    cb.View = XMMatrixTranspose(m_viewMatrix);
    cb.Projection = XMMatrixTranspose(m_projectionMatrix);
    SetColor(cb, color);

    m_context->UpdateSubresource(m_constantBuffer.Get(), 0, nullptr, &cb, 0, 0);
    m_context->VSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());
    m_context->PSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());
    m_context->PSSetShaderResources(0, 1, &texture);

    UINT stride = sizeof(Vertex3D);
    UINT offset = 0;
    m_context->IASetVertexBuffers(0, 1, m_billboardVertexBuffer.GetAddressOf(), &stride, &offset);
    m_context->DrawIndexed(6, 0, 0);
    PerfStats::CountDraw();
    m_context->IASetVertexBuffers(0, 1, m_vertexBuffer.GetAddressOf(), &stride, &offset);
}

void Renderer3D::DrawQuad(ID3D11ShaderResourceView* texture,
    const XMFLOAT3& tl, const XMFLOAT3& tr, const XMFLOAT3& bl, const XMFLOAT3& br,
    const XMFLOAT4& uv, const XMFLOAT4& color)
{
    D3D11_MAPPED_SUBRESOURCE ms;
    if (FAILED(m_context->Map(m_quadVertexBuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &ms))) return;
    Vertex3D* v = (Vertex3D*)ms.pData;   // 並びは床・板と同じ（左上・右上・左下・右下）
    v[0] = { tl, XMFLOAT2(uv.x, uv.y) };
    v[1] = { tr, XMFLOAT2(uv.z, uv.y) };
    v[2] = { bl, XMFLOAT2(uv.x, uv.w) };
    v[3] = { br, XMFLOAT2(uv.z, uv.w) };
    m_context->Unmap(m_quadVertexBuffer.Get(), 0);

    ConstantBuffer3D cb;
    cb.World = XMMatrixIdentity();   // 頂点がもうワールドの位置なので、動かさない
    cb.View = XMMatrixTranspose(m_viewMatrix);
    cb.Projection = XMMatrixTranspose(m_projectionMatrix);
    SetColor(cb, color);

    m_context->UpdateSubresource(m_constantBuffer.Get(), 0, nullptr, &cb, 0, 0);
    m_context->VSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());
    m_context->PSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());
    m_context->PSSetShaderResources(0, 1, &texture);

    UINT stride = sizeof(Vertex3D);
    UINT offset = 0;
    m_context->IASetVertexBuffers(0, 1, m_quadVertexBuffer.GetAddressOf(), &stride, &offset);
    m_context->DrawIndexed(6, 0, 0);
    PerfStats::CountDraw();
    m_context->IASetVertexBuffers(0, 1, m_vertexBuffer.GetAddressOf(), &stride, &offset);
}

// a→b の帯1枚（カメラの方を向く。太さは a 側 wa、b 側 wb）。つなぐ物・らせんで共通
void Renderer3D::DrawBand(ID3D11ShaderResourceView* tex, const XMFLOAT3& a, const XMFLOAT3& b, float wa, float wb,
    const XMFLOAT3& camFwd, const XMFLOAT4& color)
{
    XMVECTOR d = XMVectorSubtract(XMLoadFloat3(&b), XMLoadFloat3(&a));
    XMFLOAT3 s; XMStoreFloat3(&s, XMVector3Normalize(XMVector3Cross(d, XMLoadFloat3(&camFwd))));
    wa *= 0.5f; wb *= 0.5f;
    XMFLOAT3 tl(b.x - s.x * wb, b.y - s.y * wb, b.z - s.z * wb), tr(b.x + s.x * wb, b.y + s.y * wb, b.z + s.z * wb);
    XMFLOAT3 bl(a.x - s.x * wa, a.y - s.y * wa, a.z - s.z * wa), br(a.x + s.x * wa, a.y + s.y * wa, a.z + s.z * wa);
    DrawQuad(tex, tl, tr, bl, br, XMFLOAT4(0, 0, 1, 1), color);
}

bool Renderer3D::InitPostProcess()
{
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = m_screenWidth; td.Height = m_screenHeight;
    td.MipLevels = 1; td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(m_device->CreateTexture2D(&td, nullptr, m_ppTex.GetAddressOf()))) return false;
    if (FAILED(m_device->CreateRenderTargetView(m_ppTex.Get(), nullptr, m_ppRTV.GetAddressOf()))) return false;
    if (FAILED(m_device->CreateShaderResourceView(m_ppTex.Get(), nullptr, m_ppSRV.GetAddressOf()))) return false;

    ComPtr<ID3DBlob> vs, ps, err;
    if (FAILED(D3DCompileFromFile(L"Shaders/Blur_VS.hlsl", nullptr, nullptr, "main", "vs_5_0", 0, 0, vs.GetAddressOf(), err.GetAddressOf()))) return false;
    m_device->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, m_blurVS.GetAddressOf());
    if (FAILED(D3DCompileFromFile(L"Shaders/Blur_PS.hlsl", nullptr, nullptr, "main", "ps_5_0", 0, 0, ps.GetAddressOf(), err.GetAddressOf()))) return false;
    m_device->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, m_blurPS.GetAddressOf());

    D3D11_BUFFER_DESC bd = {};
    bd.ByteWidth = sizeof(BlurCB); bd.Usage = D3D11_USAGE_DEFAULT;
    bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    if (FAILED(m_device->CreateBuffer(&bd, nullptr, m_blurCB.GetAddressOf()))) return false;

    D3D11_SAMPLER_DESC sd = {};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    m_device->CreateSamplerState(&sd, m_ppSampler.GetAddressOf());

    D3D11_INPUT_ELEMENT_DESC il[] = {
    { "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 8, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };
    if (FAILED(m_device->CreateInputLayout(il, 2, vs->GetBufferPointer(), vs->GetBufferSize(),
        m_blurLayout.GetAddressOf()))) return false;

    BlurVtx verts[6] = {
        {{-1.f,-1.f},{0.f,1.f}}, {{-1.f, 1.f},{0.f,0.f}}, {{ 1.f, 1.f},{1.f,0.f}},
        {{-1.f,-1.f},{0.f,1.f}}, {{ 1.f, 1.f},{1.f,0.f}}, {{ 1.f,-1.f},{1.f,1.f}},
    };
    D3D11_BUFFER_DESC vbd = {};
    vbd.ByteWidth = sizeof(verts); vbd.Usage = D3D11_USAGE_DEFAULT;
    vbd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA vsd = {}; vsd.pSysMem = verts;
    if (FAILED(m_device->CreateBuffer(&vbd, &vsd, m_blurVB.GetAddressOf()))) return false;

    return true;
}

void Renderer3D::BeginOffscreen()
{
    if (!m_blurCB) return;
    m_context->OMGetRenderTargets(1, &m_savedRTV, nullptr);
    UINT vpn = 1; m_context->RSGetViewports(&vpn, &m_savedVP);              // 現在のVPを保存
    D3D11_VIEWPORT vp = { 0.0f, 0.0f, (float)m_screenWidth, (float)m_screenHeight, 0.0f, 1.0f };
    m_context->RSSetViewports(1, &vp);                                     // オフスクリーンに合わせる
    float clr[4] = { 0, 0, 0, 1 };
    m_context->ClearRenderTargetView(m_ppRTV.Get(), clr);
    m_context->OMSetRenderTargets(1, m_ppRTV.GetAddressOf(), nullptr);
}

void Renderer3D::EndOffscreenBlur(float radius)
{
    if (!m_blurCB) return;
    m_context->RSSetViewports(1, &m_savedVP);
    m_context->OMSetRenderTargets(1, &m_savedRTV, nullptr);   // バックバッファへ戻す

    BlurCB cb; cb.texel = XMFLOAT2(1.0f / m_screenWidth, 1.0f / m_screenHeight); cb.radius = radius; cb.pad = 0;
    m_context->UpdateSubresource(m_blurCB.Get(), 0, nullptr, &cb, 0, 0);

    m_context->OMSetDepthStencilState(m_depthDisabledState.Get(), 0);
    m_context->IASetInputLayout(nullptr);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_context->VSSetShader(m_blurVS.Get(), nullptr, 0);
    m_context->PSSetShader(m_blurPS.Get(), nullptr, 0);
    m_context->PSSetConstantBuffers(0, 1, m_blurCB.GetAddressOf());
    m_context->PSSetShaderResources(0, 1, m_ppSRV.GetAddressOf());
    m_context->PSSetSamplers(0, 1, m_ppSampler.GetAddressOf());
    m_context->OMSetDepthStencilState(m_depthDisabledState.Get(), 0);
    m_context->IASetInputLayout(m_blurLayout.Get());
    UINT stride = sizeof(BlurVtx), offset = 0;
    m_context->IASetVertexBuffers(0, 1, m_blurVB.GetAddressOf(), &stride, &offset);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_context->VSSetShader(m_blurVS.Get(), nullptr, 0);
    m_context->PSSetShader(m_blurPS.Get(), nullptr, 0);
    m_context->PSSetConstantBuffers(0, 1, m_blurCB.GetAddressOf());
    m_context->PSSetShaderResources(0, 1, m_ppSRV.GetAddressOf());
    m_context->PSSetSamplers(0, 1, m_ppSampler.GetAddressOf());
    float bf[4] = {};
    m_context->OMSetBlendState(nullptr, bf, 0xffffffff);
    m_context->Draw(6, 0);
    PerfStats::CountDraw();

    ID3D11ShaderResourceView* nullSRV = nullptr;   // 入力を外す
    m_context->PSSetShaderResources(0, 1, &nullSRV);
    if (m_savedRTV) { m_savedRTV->Release(); m_savedRTV = nullptr; }
}

// ======================================================================
// 落ち影（シャドウマップ）
// 1) BeginShadowPass～EndShadowPass：影を落とす物を光のカメラから描いて、「光から見た深さ」を影用の絵に書く
// 2) SetShadowReceive(true) の間に地面を描く：地面の各点の「光から見た深さ」を絵と比べ、奥なら暗くする
// ======================================================================
static ComPtr<ID3DBlob> CompileShaderFile(const wchar_t* path, const char* target)
{
    ComPtr<ID3DBlob> blob, err;
    if (FAILED(D3DCompileFromFile(path, nullptr, nullptr, "main", target, 0, 0, blob.GetAddressOf(), err.GetAddressOf())))
    {
        if (err) OutputDebugStringA((char*)err->GetBufferPointer());
        return nullptr;
    }
    return blob;
}

bool Renderer3D::InitShadowMap(int size)
{
    m_shadowSize = size;
    // 光から見た深さを書く絵（細かく残すため、8bit×4 ではなく 32bit の R だけ）
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = size; td.Height = size; td.MipLevels = 1; td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R32_FLOAT;
    td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(m_device->CreateTexture2D(&td, nullptr, m_shadowTex.GetAddressOf()))) return false;
    if (FAILED(m_device->CreateRenderTargetView(m_shadowTex.Get(), nullptr, m_shadowRTV.GetAddressOf()))) return false;
    if (FAILED(m_device->CreateShaderResourceView(m_shadowTex.Get(), nullptr, m_shadowSRV.GetAddressOf()))) return false;

    // 影のパスの深度
    td.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    td.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    if (FAILED(m_device->CreateTexture2D(&td, nullptr, m_shadowDepthTex.GetAddressOf()))) return false;
    if (FAILED(m_device->CreateDepthStencilView(m_shadowDepthTex.Get(), nullptr, m_shadowDSV.GetAddressOf()))) return false;

    // 深さを「比べてから」混ぜる（深さそのものを混ぜると境目がおかしくなるので、比べた 0/1 を混ぜる）。絵の外は 1.0＝一番奥＝影なし
    D3D11_SAMPLER_DESC sd = {};
    sd.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_BORDER;
    sd.BorderColor[0] = sd.BorderColor[1] = sd.BorderColor[2] = sd.BorderColor[3] = 1.0f;
    sd.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;   // この点の深さ <= 絵の深さ なら日なた
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(m_device->CreateSamplerState(&sd, m_shadowSampler.GetAddressOf()))) return false;

    auto ps1 = CompileShaderFile(L"Shaders/Shadow_WriteDepth_PS.hlsl", "ps_5_0");
    auto vs  = CompileShaderFile(L"Shaders/Shadow_Receive_VS.hlsl", "vs_5_0");
    auto ps2 = CompileShaderFile(L"Shaders/Shadow_Receive_PS.hlsl", "ps_5_0");
    if (!ps1 || !vs || !ps2) return false;
    m_device->CreatePixelShader(ps1->GetBufferPointer(), ps1->GetBufferSize(), nullptr, m_shadowWritePS.GetAddressOf());
    m_device->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, m_shadowRecvVS.GetAddressOf());
    m_device->CreatePixelShader(ps2->GetBufferPointer(), ps2->GetBufferSize(), nullptr, m_shadowRecvPS.GetAddressOf());

    D3D11_BUFFER_DESC bd = {};
    bd.ByteWidth = sizeof(ShadowCB); bd.Usage = D3D11_USAGE_DEFAULT; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    if (FAILED(m_device->CreateBuffer(&bd, nullptr, m_shadowCB.GetAddressOf()))) return false;
    m_shadowParams.z = 1.0f / size;
    return true;
}

void Renderer3D::BeginShadowPass(const XMFLOAT3& lightDir, const XMFLOAT3& center, float viewSize)
{
    if (!m_shadowRTV) return;
    // 光のカメラ：太陽＝平行光源なので平行投影。center を真ん中に、viewSize 四方を写す
    XMVECTOR dir = XMVector3Normalize(XMLoadFloat3(&lightDir));
    XMStoreFloat3(&m_lightDir, dir);
    XMVECTOR at = XMLoadFloat3(&center);
    XMVECTOR eye = XMVectorSubtract(at, XMVectorScale(dir, 40.0f));   // 光の来る方へ下がった所から見る
    m_lightView = XMMatrixLookAtLH(eye, at, XMVectorSet(0, 1, 0, 0));
    m_lightProj = XMMatrixOrthographicLH(viewSize, viewSize, 0.1f, 100.0f);

    // 元に戻すために覚えておく
    m_context->OMGetRenderTargets(1, &m_shadowSavedRTV, &m_shadowSavedDSV);
    UINT n = 1; m_context->RSGetViewports(&n, &m_shadowSavedVP);
    m_shadowSavedView = m_viewMatrix; m_shadowSavedProj = m_projectionMatrix;

    // 影用の絵へ。影にならない所は一番奥（1.0）で消しておく
    ID3D11ShaderResourceView* nullSRV = nullptr;
    m_context->PSSetShaderResources(1, 1, &nullSRV);   // 読む側から外す（書く絵と同じなので）
    float clr[4] = { 1, 1, 1, 1 };
    m_context->ClearRenderTargetView(m_shadowRTV.Get(), clr);
    m_context->ClearDepthStencilView(m_shadowDSV.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);
    m_context->OMSetRenderTargets(1, m_shadowRTV.GetAddressOf(), m_shadowDSV.Get());
    D3D11_VIEWPORT vp = { 0.0f, 0.0f, (float)m_shadowSize, (float)m_shadowSize, 0.0f, 1.0f };
    m_context->RSSetViewports(1, &vp);

    // 以降の描画は光のカメラ＋深さを書くシェーダー。混ぜずに上書き、近い物が残る
    m_viewMatrix = m_lightView; m_projectionMatrix = m_lightProj;
    m_context->PSSetShader(m_shadowWritePS.Get(), nullptr, 0);
    float bf[4] = {};
    m_context->OMSetBlendState(nullptr, bf, 0xffffffff);
    m_context->OMSetDepthStencilState(m_depthStencilState.Get(), 0);
}

void Renderer3D::EndShadowPass()
{
    if (!m_shadowRTV) return;
    m_context->OMSetRenderTargets(1, &m_shadowSavedRTV, m_shadowSavedDSV);
    m_context->RSSetViewports(1, &m_shadowSavedVP);
    if (m_shadowSavedRTV) { m_shadowSavedRTV->Release(); m_shadowSavedRTV = nullptr; }
    if (m_shadowSavedDSV) { m_shadowSavedDSV->Release(); m_shadowSavedDSV = nullptr; }
    m_viewMatrix = m_shadowSavedView; m_projectionMatrix = m_shadowSavedProj;
    m_context->PSSetShader(m_pixelShader.Get(), nullptr, 0);
    float bf[4] = {};
    m_context->OMSetBlendState(m_blendState.Get(), bf, 0xffffffff);
}

// 影を落とす板。ふだんの板はカメラの方へ寝かせてあるが、影を描く時は地面にまっすぐ立てる
// （寝かせたままだと、光から見て細く潰れて影も潰れる）。向きは正面のままなので、影の足元は横にまっすぐ・頭だけ光の向きへ倒れる
// 足元（y）が基準なのは DrawBillboard と同じ
void Renderer3D::DrawShadowCaster(ID3D11ShaderResourceView* texture, float x, float y, float z,
    float width, float height, const XMFLOAT4& uvRect)
{
    XMMATRIX world = XMMatrixScaling(width, height, 1.0f) * XMMatrixTranslation(x, y, z);

    ConstantBuffer3D cb;
    cb.World = XMMatrixTranspose(world);
    cb.View = XMMatrixTranspose(m_viewMatrix);
    cb.Projection = XMMatrixTranspose(m_projectionMatrix);
    cb.Color = XMFLOAT4(1, 1, 1, 1);
    cb.UvRect = uvRect;
    m_context->UpdateSubresource(m_constantBuffer.Get(), 0, nullptr, &cb, 0, 0);
    m_context->VSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());
    m_context->PSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());
    m_context->PSSetShaderResources(0, 1, &texture);

    UINT stride = sizeof(Vertex3D), offset = 0;
    m_context->IASetVertexBuffers(0, 1, m_billboardVertexBuffer.GetAddressOf(), &stride, &offset);
    m_context->DrawIndexed(6, 0, 0);
    PerfStats::CountDraw();
    m_context->IASetVertexBuffers(0, 1, m_vertexBuffer.GetAddressOf(), &stride, &offset);
}

void Renderer3D::SetShadowReceive(bool on)
{
    if (!m_shadowSRV) return;
    if (on)
    {
        ShadowCB cb;
        cb.LightView = XMMatrixTranspose(m_lightView);
        cb.LightProj = XMMatrixTranspose(m_lightProj);
        cb.Params = m_shadowParams;
        m_context->UpdateSubresource(m_shadowCB.Get(), 0, nullptr, &cb, 0, 0);
        m_context->VSSetConstantBuffers(1, 1, m_shadowCB.GetAddressOf());
        m_context->PSSetConstantBuffers(1, 1, m_shadowCB.GetAddressOf());
        m_context->PSSetShaderResources(1, 1, m_shadowSRV.GetAddressOf());   // t1＝光から見た深さ
        m_context->PSSetSamplers(1, 1, m_shadowSampler.GetAddressOf());      // s1
        m_context->VSSetShader(m_shadowRecvVS.Get(), nullptr, 0);
        m_context->PSSetShader(m_shadowRecvPS.Get(), nullptr, 0);
    }
    else
    {
        ID3D11ShaderResourceView* nullSRV = nullptr;
        m_context->PSSetShaderResources(1, 1, &nullSRV);
        m_context->VSSetShader(m_vertexShader.Get(), nullptr, 0);
        m_context->PSSetShader(m_pixelShader.Get(), nullptr, 0);
    }
}

// エフェクト用シェーダー・その定数バッファ・くり返しのサンプラーを作る
bool Renderer3D::InitFx()
{
    ComPtr<ID3DBlob> ps, err;
    if (FAILED(D3DCompileFromFile(L"Shaders/Fx_PS.hlsl", nullptr, nullptr, "main", "ps_5_0", 0, 0, ps.GetAddressOf(), err.GetAddressOf())))
    {
        if (err) OutputDebugStringA((char*)err->GetBufferPointer());
        return false;
    }
    if (FAILED(m_device->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, m_fxPS.GetAddressOf()))) return false;

    D3D11_BUFFER_DESC bd = {};
    bd.ByteWidth = sizeof(FxParams); bd.Usage = D3D11_USAGE_DEFAULT; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    if (FAILED(m_device->CreateBuffer(&bd, nullptr, m_fxCB.GetAddressOf()))) return false;

    // 溶けるシェーダー（サンプラーと t1・t2 の使い方はエフェクト用シェーダーと同じ）
    ComPtr<ID3DBlob> dps;
    if (FAILED(D3DCompileFromFile(L"Shaders/Dissolve_PS.hlsl", nullptr, nullptr, "main", "ps_5_0", 0, 0, dps.GetAddressOf(), err.ReleaseAndGetAddressOf())))
    {
        if (err) OutputDebugStringA((char*)err->GetBufferPointer());
        return false;
    }
    if (FAILED(m_device->CreatePixelShader(dps->GetBufferPointer(), dps->GetBufferSize(), nullptr, m_dissolvePS.GetAddressOf()))) return false;
    bd.ByteWidth = sizeof(DissolveParams);
    if (FAILED(m_device->CreateBuffer(&bd, nullptr, m_dissolveCB.GetAddressOf()))) return false;

    // 動きのブラー（t0 の絵だけを使う）
    ComPtr<ID3DBlob> mps;
    if (FAILED(D3DCompileFromFile(L"Shaders/MotionBlur_PS.hlsl", nullptr, nullptr, "main", "ps_5_0", 0, 0, mps.GetAddressOf(), err.ReleaseAndGetAddressOf())))
    {
        if (err) OutputDebugStringA((char*)err->GetBufferPointer());
        return false;
    }
    if (FAILED(m_device->CreatePixelShader(mps->GetBufferPointer(), mps->GetBufferSize(), nullptr, m_motionBlurPS.GetAddressOf()))) return false;
    bd.ByteWidth = sizeof(MotionBlurParams);
    if (FAILED(m_device->CreateBuffer(&bd, nullptr, m_motionBlurCB.GetAddressOf()))) return false;

    D3D11_SAMPLER_DESC sd = {};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;   // ノイズを流すため、端でくり返す
    sd.ComparisonFunc = D3D11_COMPARISON_NEVER; sd.MaxLOD = D3D11_FLOAT32_MAX;
    return SUCCEEDED(m_device->CreateSamplerState(&sd, m_samplerWrap.GetAddressOf()));
}

void Renderer3D::DrawFxBillboard(ID3D11ShaderResourceView* shape, ID3D11ShaderResourceView* noise, ID3D11ShaderResourceView* ramp,
    const FxParams& fx, float x, float y, float z, float size, const XMFLOAT4& color)
{
    m_context->UpdateSubresource(m_fxCB.Get(), 0, nullptr, &fx, 0, 0);
    m_context->PSSetConstantBuffers(1, 1, m_fxCB.GetAddressOf());
    ID3D11ShaderResourceView* extra[2] = { noise, ramp };
    m_context->PSSetShaderResources(1, 2, extra);
    m_context->PSSetSamplers(1, 1, m_samplerWrap.GetAddressOf());
    m_context->PSSetShader(m_fxPS.Get(), nullptr, 0);
    DrawBillboard(shape, x, y, z, size, size, 0.0f, color);    // 板・行列・形の画像（t0）はいつもの板と同じ
    m_context->PSSetShader(m_pixelShader.Get(), nullptr, 0);   // いつものシェーダーに戻す
}

void Renderer3D::DrawDissolveBillboard(ID3D11ShaderResourceView* texture, ID3D11ShaderResourceView* noise, ID3D11ShaderResourceView* ramp,
    const DissolveParams& dp, float x, float y, float z, float width, float height, float rotation,
    const XMFLOAT4& color, const XMFLOAT4& uvRect)
{
    m_context->UpdateSubresource(m_dissolveCB.Get(), 0, nullptr, &dp, 0, 0);
    m_context->PSSetConstantBuffers(1, 1, m_dissolveCB.GetAddressOf());
    ID3D11ShaderResourceView* extra[2] = { noise, ramp };
    m_context->PSSetShaderResources(1, 2, extra);
    m_context->PSSetSamplers(1, 1, m_samplerWrap.GetAddressOf());
    m_context->PSSetShader(m_dissolvePS.Get(), nullptr, 0);
    DrawBillboard(texture, x, y, z, width, height, rotation, color, uvRect);   // 板・行列・溶かす絵（t0）はいつもの板と同じ
    m_context->PSSetShader(m_pixelShader.Get(), nullptr, 0);   // いつものシェーダーに戻す
}

// 動きのブラー：本来の絵と、後ろへ伸ばした先までを全部覆う大きい板を描く。uv も絵の外まで広げ、外はシェーダーで透明にする
void Renderer3D::DrawMotionBlurBillboard(ID3D11ShaderResourceView* texture, float x, float y, float z, float width, float height,
    float rotation, const XMFLOAT4& color, const XMFLOAT4& uvRect, float blurX, float blurZ, float strength)
{
    // 板の右（ax）と上（ay）の向き（DrawBillboard と同じ回し方）
    XMMATRIX rot = XMMatrixRotationX(XMConvertToRadians(s_billboardPitch)) * XMMatrixRotationY(rotation);
    XMFLOAT3 ax, ay;
    XMStoreFloat3(&ax, XMVector3TransformNormal(XMVectorSet(1, 0, 0, 0), rot));
    XMStoreFloat3(&ay, XMVector3TransformNormal(XMVectorSet(0, 1, 0, 0), rot));
    // ワールドのブラーを、板の上の長さにする（右へ bx、上へ by）
    float bx = blurX * ax.x + blurZ * ax.z;
    float by = blurX * ay.x + blurZ * ay.z;
    // 本来の絵（右：-w/2 から w/2、上：0 から h）と、ブラーの先までを全部覆う範囲
    float x0 = (std::min)(-width * 0.5f, -width * 0.5f + bx), x1 = (std::max)(width * 0.5f, width * 0.5f + bx);
    float y0 = (std::min)(0.0f, by), y1 = (std::max)(height, height + by);
    // その範囲の uv（本来の絵が 0 から 1。上が v=0）
    float u0 = (x0 + width * 0.5f) / width, u1 = (x1 + width * 0.5f) / width;
    float v0 = 1.0f - y1 / height, v1 = 1.0f - y0 / height;
    XMFLOAT4 uvBig(uvRect.x + uvRect.z * u0, uvRect.y + uvRect.w * v0, uvRect.z * (u1 - u0), uvRect.w * (v1 - v0));

    MotionBlurParams mp;
    mp.blurUv = XMFLOAT2(bx / width * uvRect.z, -by / height * uvRect.w);   // 左右反転の絵でも合うように uvRect を掛ける
    mp.strength = strength;
    mp.rect = XMFLOAT4((std::min)(uvRect.x, uvRect.x + uvRect.z), (std::min)(uvRect.y, uvRect.y + uvRect.w),
                       (std::max)(uvRect.x, uvRect.x + uvRect.z), (std::max)(uvRect.y, uvRect.y + uvRect.w));
    m_context->UpdateSubresource(m_motionBlurCB.Get(), 0, nullptr, &mp, 0, 0);
    m_context->PSSetConstantBuffers(1, 1, m_motionBlurCB.GetAddressOf());
    m_context->PSSetShader(m_motionBlurPS.Get(), nullptr, 0);
    // 板の置き場所：真ん中を右へ (x0+x1)/2、足もとを上へ y0 だけずらす
    float cx = (x0 + x1) * 0.5f;
    DrawBillboard(texture, x + ax.x * cx + ay.x * y0, y + ax.y * cx + ay.y * y0, z + ax.z * cx + ay.z * y0,
        x1 - x0, y1 - y0, rotation, color, uvBig);
    m_context->PSSetShader(m_pixelShader.Get(), nullptr, 0);   // いつものシェーダーに戻す
}

void Renderer3D::DrawDissolveScreen(ID3D11ShaderResourceView* texture, ID3D11ShaderResourceView* noise, ID3D11ShaderResourceView* ramp,
    const DissolveParams& dp, float x, float y, float w, float h, const XMFLOAT4& color)
{
    // 範囲の四隅を、画面の座標（左下 -1,-1 ～ 右上 1,1）にする
    float l = x / LOGICAL_WIDTH * 2.0f - 1.0f, r = (x + w) / LOGICAL_WIDTH * 2.0f - 1.0f;
    float t = 1.0f - y / LOGICAL_HEIGHT * 2.0f, b = 1.0f - (y + h) / LOGICAL_HEIGHT * 2.0f;
    D3D11_MAPPED_SUBRESOURCE ms;
    if (FAILED(m_context->Map(m_quadVertexBuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &ms))) return;
    Vertex3D* v = (Vertex3D*)ms.pData;   // 左上・右上・左下・右下
    v[0] = { XMFLOAT3(l, t, 0.0f), XMFLOAT2(0.0f, 0.0f) };
    v[1] = { XMFLOAT3(r, t, 0.0f), XMFLOAT2(1.0f, 0.0f) };
    v[2] = { XMFLOAT3(l, b, 0.0f), XMFLOAT2(0.0f, 1.0f) };
    v[3] = { XMFLOAT3(r, b, 0.0f), XMFLOAT2(1.0f, 1.0f) };
    m_context->Unmap(m_quadVertexBuffer.Get(), 0);

    ConstantBuffer3D cb;
    cb.World = XMMatrixIdentity(); cb.View = XMMatrixIdentity(); cb.Projection = XMMatrixIdentity();
    SetColor(cb, color);
    cb.UvRect = XMFLOAT4(x / LOGICAL_WIDTH, y / LOGICAL_HEIGHT, w / LOGICAL_WIDTH, h / LOGICAL_HEIGHT);   // 同じ範囲を読む
    m_context->UpdateSubresource(m_constantBuffer.Get(), 0, nullptr, &cb, 0, 0);
    m_context->UpdateSubresource(m_dissolveCB.Get(), 0, nullptr, &dp, 0, 0);

    // UI を描いている途中でも描けるように、板を描く設定を全部ここでする
    UINT stride = sizeof(Vertex3D), offset = 0;
    m_context->IASetInputLayout(m_inputLayout.Get());
    m_context->IASetVertexBuffers(0, 1, m_quadVertexBuffer.GetAddressOf(), &stride, &offset);
    m_context->IASetIndexBuffer(m_indexBuffer.Get(), DXGI_FORMAT_R16_UINT, 0);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_context->VSSetShader(m_vertexShader.Get(), nullptr, 0);
    m_context->VSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());
    m_context->PSSetShader(m_dissolvePS.Get(), nullptr, 0);
    ID3D11Buffer* cbs[2] = { m_constantBuffer.Get(), m_dissolveCB.Get() };
    m_context->PSSetConstantBuffers(0, 2, cbs);
    ID3D11ShaderResourceView* tex[3] = { texture, noise, ramp };
    m_context->PSSetShaderResources(0, 3, tex);
    ID3D11SamplerState* samp[2] = { m_samplerState.Get(), m_samplerWrap.Get() };
    m_context->PSSetSamplers(0, 2, samp);
    float bf[4] = {};
    m_context->OMSetBlendState(m_blendState.Get(), bf, 0xffffffff);
    m_context->OMSetDepthStencilState(m_depthDisabledState.Get(), 0);
    m_context->DrawIndexed(6, 0, 0);
    PerfStats::CountDraw();

    ID3D11ShaderResourceView* none[1] = { nullptr };   // 読んだ絵を外す（次にまた描き先にするため）
    m_context->PSSetShaderResources(0, 1, none);
    m_context->IASetVertexBuffers(0, 1, m_vertexBuffer.GetAddressOf(), &stride, &offset);
    m_context->PSSetShader(m_pixelShader.Get(), nullptr, 0);
}

void Renderer3D::DrawFxScreen(ID3D11ShaderResourceView* shape, ID3D11ShaderResourceView* noise, ID3D11ShaderResourceView* ramp,
    const FxParams& fx, const XMFLOAT4& color)
{
    // 画面いっぱいの板：頂点を最初から画面の座標（左下 -1,-1 ～ 右上 1,1）に置いて、ビュー・射影は掛けない
    D3D11_MAPPED_SUBRESOURCE ms;
    if (FAILED(m_context->Map(m_quadVertexBuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &ms))) return;
    Vertex3D* v = (Vertex3D*)ms.pData;   // 並びは床・板と同じ（左上・右上・左下・右下）
    v[0] = { XMFLOAT3(-1.0f,  1.0f, 0.0f), XMFLOAT2(0.0f, 0.0f) };
    v[1] = { XMFLOAT3( 1.0f,  1.0f, 0.0f), XMFLOAT2(1.0f, 0.0f) };
    v[2] = { XMFLOAT3(-1.0f, -1.0f, 0.0f), XMFLOAT2(0.0f, 1.0f) };
    v[3] = { XMFLOAT3( 1.0f, -1.0f, 0.0f), XMFLOAT2(1.0f, 1.0f) };
    m_context->Unmap(m_quadVertexBuffer.Get(), 0);

    ConstantBuffer3D cb;
    cb.World = XMMatrixIdentity();
    cb.View = XMMatrixIdentity();
    cb.Projection = XMMatrixIdentity();
    SetColor(cb, color);
    m_context->UpdateSubresource(m_constantBuffer.Get(), 0, nullptr, &cb, 0, 0);
    m_context->VSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());
    m_context->PSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());

    // エフェクト用シェーダーと、その数字・3枚の画像（DrawFxBillboard と同じ）
    m_context->UpdateSubresource(m_fxCB.Get(), 0, nullptr, &fx, 0, 0);
    m_context->PSSetConstantBuffers(1, 1, m_fxCB.GetAddressOf());
    ID3D11ShaderResourceView* tex[3] = { shape, noise, ramp };
    m_context->PSSetShaderResources(0, 3, tex);
    m_context->PSSetSamplers(1, 1, m_samplerWrap.GetAddressOf());
    m_context->PSSetShader(m_fxPS.Get(), nullptr, 0);

    SetDepthEnabled(false);   // 画面に貼るだけなので、奥行きは見ない
    UINT stride = sizeof(Vertex3D);
    UINT offset = 0;
    m_context->IASetVertexBuffers(0, 1, m_quadVertexBuffer.GetAddressOf(), &stride, &offset);
    m_context->DrawIndexed(6, 0, 0);
    PerfStats::CountDraw();
    m_context->IASetVertexBuffers(0, 1, m_vertexBuffer.GetAddressOf(), &stride, &offset);
    m_context->PSSetShader(m_pixelShader.Get(), nullptr, 0);   // いつものシェーダーに戻す
    SetDepthEnabled(true);
}

void Renderer3D::DrawScreenImage(ID3D11ShaderResourceView* texture, float x0, float y0, float x1, float y1, const XMFLOAT4& color)
{
    // 画面の割合（左上0,0）を、画面の座標（左下 -1,-1 ～ 右上 1,1）に直して板を置く。ビュー・射影は掛けない（DrawFxScreen と同じ）
    float l = x0 * 2.0f - 1.0f, r = x1 * 2.0f - 1.0f;
    float t = 1.0f - y0 * 2.0f, b = 1.0f - y1 * 2.0f;
    D3D11_MAPPED_SUBRESOURCE ms;
    if (FAILED(m_context->Map(m_quadVertexBuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &ms))) return;
    Vertex3D* v = (Vertex3D*)ms.pData;   // 並びは床・板と同じ（左上・右上・左下・右下）
    v[0] = { XMFLOAT3(l, t, 0.0f), XMFLOAT2(0.0f, 0.0f) };
    v[1] = { XMFLOAT3(r, t, 0.0f), XMFLOAT2(1.0f, 0.0f) };
    v[2] = { XMFLOAT3(l, b, 0.0f), XMFLOAT2(0.0f, 1.0f) };
    v[3] = { XMFLOAT3(r, b, 0.0f), XMFLOAT2(1.0f, 1.0f) };
    m_context->Unmap(m_quadVertexBuffer.Get(), 0);

    ConstantBuffer3D cb;
    cb.World = XMMatrixIdentity();
    cb.View = XMMatrixIdentity();
    cb.Projection = XMMatrixIdentity();
    SetColor(cb, color);
    m_context->UpdateSubresource(m_constantBuffer.Get(), 0, nullptr, &cb, 0, 0);
    m_context->VSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());
    m_context->PSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());
    m_context->PSSetShaderResources(0, 1, &texture);

    UINT stride = sizeof(Vertex3D);
    UINT offset = 0;
    m_context->IASetVertexBuffers(0, 1, m_quadVertexBuffer.GetAddressOf(), &stride, &offset);
    m_context->DrawIndexed(6, 0, 0);
    PerfStats::CountDraw();
    m_context->IASetVertexBuffers(0, 1, m_vertexBuffer.GetAddressOf(), &stride, &offset);
}

// ======================================================================
// 後処理（HDR）
// 1) BeginHDR：これから描く物を、半精度の浮動小数の絵（m_hdr）へ。深度はそのまま使う
// 2) EndHDR：明るい所を 1/4 に抜き出してぼかす（ブルーム）＋さらに 1/8 で広くぼかす → 仕上げで元の絵に重ねて、
//    明るすぎる所をやわらかく1へ・色の調整・ビネット をかけて、元の絵（バックバッファ）に描く
// ======================================================================
bool Renderer3D::MakeRT(RT& rt, int w, int h)
{
    if (rt.tex && rt.w == w && rt.h == h) return true;
    rt = RT{};
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = w; td.Height = h; td.MipLevels = 1; td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R11G11B10_FLOAT;   // 明るさ1以上も持てるHDRの絵。透明度は使わないので、半分の大きさの形式で（内蔵GPUで軽い）
    td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(m_device->CreateTexture2D(&td, nullptr, rt.tex.GetAddressOf()))) return false;
    if (FAILED(m_device->CreateRenderTargetView(rt.tex.Get(), nullptr, rt.rtv.GetAddressOf()))) return false;
    if (FAILED(m_device->CreateShaderResourceView(rt.tex.Get(), nullptr, rt.srv.GetAddressOf()))) return false;
    rt.w = w; rt.h = h;
    return true;
}

bool Renderer3D::BeginHDR()
{
    if (!m_blurCB || m_postFailed) return false;   // InitPostProcess が済んでいない／シェーダーが作れなかった
    if (!m_postFinalPS)
    {
        auto ps = [&](const wchar_t* path, ComPtr<ID3D11PixelShader>& out) {
            ComPtr<ID3DBlob> b = CompileShaderFile(path, "ps_5_0");
            return b && SUCCEEDED(m_device->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, out.GetAddressOf()));
        };
        D3D11_BUFFER_DESC bd = {};
        bd.ByteWidth = sizeof(PostParams); bd.Usage = D3D11_USAGE_DEFAULT; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        if (!ps(L"Shaders/PostBright_PS.hlsl", m_postBrightPS) || !ps(L"Shaders/PostBlur_PS.hlsl", m_postBlurPS)
            || !ps(L"Shaders/PostFinal_PS.hlsl", m_postFinalPS)
            || FAILED(m_device->CreateBuffer(&bd, nullptr, m_postCB.GetAddressOf())))
        {
            m_postFinalPS.Reset(); m_postFailed = true;
            return false;
        }
    }
    const int w = g_renderWidth, h = g_renderHeight;   // 描く解像度（窓の大きさが変わると作り直す）
    if (!MakeRT(m_hdr, w, h) || !MakeRT(m_bloomA, w / 4, h / 4) || !MakeRT(m_bloomB, w / 4, h / 4)
        || !MakeRT(m_bloomC, w / 8, h / 8) || !MakeRT(m_bloomD, w / 8, h / 8)
        || !MakeRT(m_bandH, w / 2, h / 2) || !MakeRT(m_bandA, w / 4, h / 4) || !MakeRT(m_bandB, w / 4, h / 4)) return false;
    m_context->OMGetRenderTargets(1, &m_hdrSavedRTV, &m_hdrSavedDSV);
    UINT n = 1; m_context->RSGetViewports(&n, &m_hdrSavedVP);
    const float clear[4] = { 0, 0, 0, 1 };
    m_context->ClearRenderTargetView(m_hdr.rtv.Get(), clear);
    m_context->OMSetRenderTargets(1, m_hdr.rtv.GetAddressOf(), m_hdrSavedDSV);
    m_hdrActive = true;
    return true;
}

// src を読んで dst へ1回描く（ブルームの各段）
void Renderer3D::PostPass(ID3D11PixelShader* ps, RT& dst, ID3D11ShaderResourceView* src, const PostParams& p)
{
    ID3D11ShaderResourceView* nulls[3] = {};
    m_context->PSSetShaderResources(0, 3, nulls);   // 前の段で書いた絵を、読む側から外す
    m_context->OMSetRenderTargets(1, dst.rtv.GetAddressOf(), nullptr);
    const D3D11_VIEWPORT vp = { 0.0f, 0.0f, (float)dst.w, (float)dst.h, 0.0f, 1.0f };
    m_context->RSSetViewports(1, &vp);
    m_context->UpdateSubresource(m_postCB.Get(), 0, nullptr, &p, 0, 0);
    m_context->PSSetShader(ps, nullptr, 0);
    m_context->PSSetShaderResources(0, 1, &src);
    m_context->Draw(6, 0);
    PerfStats::CountDraw();
}

void Renderer3D::EndHDR(const PostParams& base)
{
    if (!m_hdrActive) return;
    m_hdrActive = false;
    const float bf[4] = {};
    m_context->OMSetBlendState(nullptr, bf, 0xffffffff);
    m_context->OMSetDepthStencilState(m_depthDisabledState.Get(), 0);
    m_context->IASetInputLayout(m_blurLayout.Get());
    UINT stride = sizeof(BlurVtx), offset = 0;
    m_context->IASetVertexBuffers(0, 1, m_blurVB.GetAddressOf(), &stride, &offset);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_context->VSSetShader(m_blurVS.Get(), nullptr, 0);
    m_context->PSSetConstantBuffers(0, 1, m_postCB.GetAddressOf());
    m_context->PSSetSamplers(0, 1, m_ppSampler.GetAddressOf());

    PostParams p = base;
    p.texel = XMFLOAT4(1.0f / m_hdr.w, 1.0f / m_hdr.h, 0, 0);
    PostPass(m_postBrightPS.Get(), m_bloomA, m_hdr.srv.Get(), p);                                                          // 明るい所（1/4）
    p.texel = XMFLOAT4(0, 0, 1.0f / m_bloomA.w, 0); PostPass(m_postBlurPS.Get(), m_bloomB, m_bloomA.srv.Get(), p);         // 横
    p.texel = XMFLOAT4(0, 0, 0, 1.0f / m_bloomA.h); PostPass(m_postBlurPS.Get(), m_bloomA, m_bloomB.srv.Get(), p);         // 縦
    p.texel = XMFLOAT4(0, 0, 1.0f / m_bloomA.w, 0); PostPass(m_postBlurPS.Get(), m_bloomC, m_bloomA.srv.Get(), p);         // 広いブルーム（1/8）
    p.texel = XMFLOAT4(0, 0, 0, 1.0f / m_bloomC.h); PostPass(m_postBlurPS.Get(), m_bloomD, m_bloomC.srv.Get(), p);
    p.texel = XMFLOAT4(0, 0, 2.0f / m_bloomC.w, 0); PostPass(m_postBlurPS.Get(), m_bloomC, m_bloomD.srv.Get(), p);         // 2倍の幅でもう1回
    p.texel = XMFLOAT4(0, 0, 0, 2.0f / m_bloomC.h); PostPass(m_postBlurPS.Get(), m_bloomD, m_bloomC.srv.Get(), p);

    // 画面の上下の帯のぼかし：場面をぼかした絵を作る（1/2 で横 → 1/4 で縦 → 横 → 縦）。読む間隔が半ピクセルの所に来るように縮めるので、細かい模様がちらつかない
    if (base.band.w > 0.0f)
    {
        const float k = 1.0f / 1.5f;   // PostBlur は texel.zw の 1.5 倍ずつ読む
        p.texel = XMFLOAT4(0, 0, 2.0f / m_hdr.w * k, 0); PostPass(m_postBlurPS.Get(), m_bandH, m_hdr.srv.Get(), p);
        p.texel = XMFLOAT4(0, 0, 0, 4.0f / m_hdr.h * k); PostPass(m_postBlurPS.Get(), m_bandA, m_bandH.srv.Get(), p);
        p.texel = XMFLOAT4(0, 0, 4.0f / m_hdr.w * k, 0); PostPass(m_postBlurPS.Get(), m_bandB, m_bandA.srv.Get(), p);
        p.texel = XMFLOAT4(0, 0, 0, 4.0f / m_hdr.h * k); PostPass(m_postBlurPS.Get(), m_bandA, m_bandB.srv.Get(), p);
    }

    // 仕上げ：元の絵（バックバッファ）へ
    ID3D11ShaderResourceView* nulls[4] = {};
    m_context->PSSetShaderResources(0, 4, nulls);
    m_context->OMSetRenderTargets(1, &m_hdrSavedRTV, nullptr);
    m_context->RSSetViewports(1, &m_hdrSavedVP);
    p = base; p.texel = XMFLOAT4(1.0f / m_hdr.w, 1.0f / m_hdr.h, 0, 0);
    m_context->UpdateSubresource(m_postCB.Get(), 0, nullptr, &p, 0, 0);
    ID3D11ShaderResourceView* srvs[4] = { m_hdr.srv.Get(), m_bloomA.srv.Get(), m_bloomD.srv.Get(), m_bandA.srv.Get() };
    m_context->PSSetShader(m_postFinalPS.Get(), nullptr, 0);
    m_context->PSSetShaderResources(0, 4, srvs);
    m_context->Draw(6, 0);
    PerfStats::CountDraw();
    m_context->PSSetShaderResources(0, 4, nulls);
    m_context->OMSetRenderTargets(1, &m_hdrSavedRTV, m_hdrSavedDSV);   // 元の絵と深度に戻す（この後 UI を描く）
    if (m_hdrSavedRTV) { m_hdrSavedRTV->Release(); m_hdrSavedRTV = nullptr; }
    if (m_hdrSavedDSV) { m_hdrSavedDSV->Release(); m_hdrSavedDSV = nullptr; }
}

// ======================================================================
// 光る物と点光源
// ======================================================================
void Renderer3D::SetColor(ConstantBuffer3D& cb, const XMFLOAT4& color) const
{
    const float k = (m_hdrActive && m_emissive != 1.0f) ? m_emissive : 1.0f;   // 光る物：HDR の間だけ明るく
    cb.Color = XMFLOAT4(color.x * k, color.y * k, color.z * k, color.w);
    cb.Extra.y = m_lightsOn ? m_litAmbient : 0.0f;
    cb.Extra.z = m_lightsOn ? m_litAdd : 0.0f;
}

// 点光源を b2 に入れる。並びはシェーダーの LightBuffer と同じ
struct LightCBData { XMFLOAT4 ambient, info, pos[Renderer3D::MAX_LIGHTS], col[Renderer3D::MAX_LIGHTS]; };
void Renderer3D::SetLights(const XMFLOAT3& ambient, int count, const XMFLOAT4* pos, const XMFLOAT4* col, float cap)
{
    if (!m_lightCB)
    {
        D3D11_BUFFER_DESC bd = {};
        bd.ByteWidth = sizeof(LightCBData); bd.Usage = D3D11_USAGE_DEFAULT; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        if (FAILED(m_device->CreateBuffer(&bd, nullptr, m_lightCB.GetAddressOf()))) return;
    }
    LightCBData d = {};
    const int n = (count < MAX_LIGHTS) ? count : MAX_LIGHTS;
    d.ambient = XMFLOAT4(ambient.x, ambient.y, ambient.z, 1.0f);
    d.info = XMFLOAT4((float)n, cap, 0.0f, 0.0f);
    for (int i = 0; i < n; i++) { d.pos[i] = pos[i]; d.col[i] = col[i]; }
    m_context->UpdateSubresource(m_lightCB.Get(), 0, nullptr, &d, 0, 0);
    m_context->PSSetConstantBuffers(2, 1, m_lightCB.GetAddressOf());
    m_lightsOn = true;
}
