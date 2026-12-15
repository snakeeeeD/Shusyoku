#include "SpriteRenderer.h"
#include <cstdio>
#include <iterator>
#include <Windows.h>   // OutputDebugString（段階5で、出力の窓口にまとめる）



SpriteRenderer::SpriteRenderer()
    : m_screenWidth(0)
    , m_screenHeight(0)
{
}

SpriteRenderer::~SpriteRenderer()
{
    Shutdown();
}

bool SpriteRenderer::Init(const Gpu&, int screenWidth, int screenHeight)
{
    m_screenWidth = screenWidth;
    m_screenHeight = screenHeight;

    // 射影行列作成（2D用の正射影）
    m_projectionMatrix = XMMatrixOrthographicOffCenterLH(
        0.0f, (float)screenWidth,
        (float)screenHeight, 0.0f,
        0.0f, 1.0f
    );

    wchar_t buffer[256];
    swprintf_s(buffer, L"Screen: %d x %d\n", screenWidth, screenHeight);
    OutputDebugString(buffer);

    // シェーダー（頂点の並び：位置 xyz・テクスチャ座標 uv）
    const Gfx::VertexAttr layout[] =
    {
        { "POSITION", 0, Gfx::Format::Float3, 0 },
        { "TEXCOORD", 0, Gfx::Format::Float2, 12 },
    };
    m_program = Gfx::GetProgram(L"Shaders/Sprite2D_VS.hlsl", L"Shaders/Sprite2D_PS.hlsl", layout, (int)std::size(layout));
    if (!m_program)
        return false;

    if (!CreateBuffers())
        return false;

    return true;
}

void SpriteRenderer::Shutdown()
{
    // BufferPtr が自動的に解放
}

bool SpriteRenderer::CreateBuffers()
{
    // 頂点バッファ作成（四角形）
    SpriteVertex vertices[] =
    {
        { XMFLOAT3(-0.5f,  -0.5f, 0.0f), XMFLOAT2(0.0f, 0.0f) },
        { XMFLOAT3(0.5f,  -0.5f, 0.0f), XMFLOAT2(1.0f, 0.0f) },
        { XMFLOAT3(-0.5f, 0.5f, 0.0f), XMFLOAT2(0.0f, 1.0f) },
        { XMFLOAT3(0.5f, 0.5f, 0.0f), XMFLOAT2(1.0f, 1.0f) },
    };
    m_vertexBuffer = Gfx::CreateBuffer(Gfx::BufferKind::Vertex, sizeof(vertices), vertices);

    // インデックスバッファ作成
    const uint16_t indices[] = { 0, 1, 2, 2, 1, 3 };
    m_indexBuffer = Gfx::CreateBuffer(Gfx::BufferKind::Index16, sizeof(indices), indices);

    // 定数バッファ作成
    m_constantBuffer = Gfx::CreateBuffer(Gfx::BufferKind::Uniform, sizeof(ConstantBuffer));

    return m_vertexBuffer && m_indexBuffer && m_constantBuffer;
}

void SpriteRenderer::Begin()
{
    Gfx::SetProgram(m_program);                                        // シェーダー設定
    Gfx::SetVertexBuffer(m_vertexBuffer.get(), sizeof(SpriteVertex));  // バッファ設定
    Gfx::SetIndexBuffer(m_indexBuffer.get());
    Gfx::SetSampler(0, Gfx::Sampler::LinearClamp);                     // サンプラー設定
    Gfx::SetBlend(Gfx::Blend::Alpha);                                  // アルファブレンド
    Gfx::SetDepth(Gfx::Depth::Off);                                    // 深度テスト無効
}

void SpriteRenderer::End()
{
    // 必要に応じてステートをリセット
}

void SpriteRenderer::SetConstants(const XMMATRIX& world, const XMFLOAT4& color, const XMFLOAT4& uvRect)
{
    ConstantBuffer cb;
    cb.World = XMMatrixTranspose(world);
    cb.Projection = XMMatrixTranspose(m_projectionMatrix);
    cb.Color = color;
    cb.UVRect = uvRect;
    cb.Fade = m_fade;
    Gfx::UpdateBuffer(m_constantBuffer.get(), &cb, sizeof(cb));
    Gfx::SetUniform(Gfx::VS | Gfx::PS, 0, m_constantBuffer.get());
}

void SpriteRenderer::DrawSprite(TextureRef texture,
    float x, float y, float width, float height,
    float rotation, const XMFLOAT4& color, const XMFLOAT4& uvRect)
{
    if (!texture)
    {
        OutputDebugString(L"texture is null\n");
        return;
    }

    // ワールド行列作成
    XMMATRIX scale = XMMatrixScaling(width, height, 1.0f);
    XMMATRIX rotationMat = XMMatrixRotationZ(rotation);
    XMMATRIX translation = XMMatrixTranslation(x + width / 2, y + height / 2, 0.0f);
    XMMATRIX world = scale * rotationMat * translation
        * XMMatrixTranslation(-m_stretch.x, -m_stretch.y, 0.0f) * XMMatrixScaling(m_stretch.z, m_stretch.w, 1.0f)
        * XMMatrixTranslation(m_stretch.x, m_stretch.y, 0.0f);   // 伸び縮み（SetStretch）

    SetConstants(world, color, uvRect);
    Gfx::SetTexture(0, texture);   // テクスチャ設定
    Gfx::DrawIndexed(6);           // 描画
}

void SpriteRenderer::DrawPolygon(TextureRef texture, const std::vector<XMFLOAT2>& pts, const XMFLOAT2& pivot,
    const XMFLOAT2& move, float rot, float scale, const XMFLOAT4& color)
{
    const int MAX_VERTS = 96;   // 三角形32枚まで
    const int n = ((int)pts.size() - 2) * 3;
    if (!texture || n <= 0 || n > MAX_VERTS) return;
    if (!m_polyBuffer)
    {
        m_polyBuffer = Gfx::CreateBuffer(Gfx::BufferKind::Vertex, sizeof(SpriteVertex) * MAX_VERTS, nullptr, true);
        if (!m_polyBuffer) return;
    }
    SpriteVertex verts[MAX_VERTS];
    SpriteVertex* v = verts;
    auto put = [&](const XMFLOAT2& p) { *v++ = { XMFLOAT3(p.x, p.y, 0.0f), XMFLOAT2(p.x / m_screenWidth, p.y / m_screenHeight) }; };
    for (size_t i = 1; i + 1 < pts.size(); i++) { put(pts[0]); put(pts[i]); put(pts[i + 1]); }   // 扇形に三角形へ分ける
    Gfx::UpdateBuffer(m_polyBuffer.get(), verts, sizeof(SpriteVertex) * n);

    SetConstants(XMMatrixTranslation(-pivot.x, -pivot.y, 0.0f) * XMMatrixScaling(scale, scale, 1.0f)
        * XMMatrixRotationZ(rot) * XMMatrixTranslation(pivot.x + move.x, pivot.y + move.y, 0.0f), color, XMFLOAT4(0, 0, 1, 1));
    Gfx::SetTexture(0, texture);

    Gfx::SetVertexBuffer(m_polyBuffer.get(), sizeof(SpriteVertex));
    Gfx::Draw(n);
    Gfx::SetVertexBuffer(m_vertexBuffer.get(), sizeof(SpriteVertex));   // いつもの四角に戻す
}

void SpriteRenderer::SetCardFade(float topY, float bottomY, float progress, float feather)
{
    if (feather < 1.0f) feather = 1.0f;
    // 透明化する境界線Yを下端から上端へ動かす（progress 0→1）
    float lineY = bottomY + feather - progress * ((bottomY - topY) + feather);
    m_fade = XMFLOAT4(lineY, feather, 1.0f, 0.0f);
}
void SpriteRenderer::ClearCardFade() { m_fade = XMFLOAT4(0, 0, 0, 0); }
