#include <DirectXMath.h>
#include <algorithm>
#include <iterator>
#include "Renderer3D.h"
#include "Gfx.h"          // 描画の共通の窓口
#include "RenderConfig.h"   // 論理座標の大きさ（DrawDissolveScreen）

using namespace DirectX;

Renderer3D::Renderer3D()
    : m_screenWidth(0), m_screenHeight(0)
{
}

Renderer3D::~Renderer3D() {}

namespace {
    struct BlurCB { XMFLOAT2 texel; float radius; float pad; };
    struct BlurVtx { XMFLOAT2 pos; XMFLOAT2 uv; };

    // 3D の板の頂点の並び（位置 xyz・テクスチャ座標 uv）。3D の板のシェーダーは全部これ
    const Gfx::VertexAttr LAYOUT_3D[] =
    {
        { "POSITION", 0, Gfx::Format::Float3, 0 },
        { "TEXCOORD", 0, Gfx::Format::Float2, 12 },
    };
    const Gfx::Program* Program3D(const wchar_t* vs, const wchar_t* ps)
    {
        return Gfx::GetProgram(vs, ps, LAYOUT_3D, (int)std::size(LAYOUT_3D));
    }

    // 後処理の頂点の並び（画面の位置 xy・uv）。頂点シェーダーは全部 Blur_VS
    const Gfx::VertexAttr LAYOUT_POST[] =
    {
        { "POSITION", 0, Gfx::Format::Float2, 0 },
        { "TEXCOORD", 0, Gfx::Format::Float2, 8 },
    };
    const Gfx::Program* ProgramPost(const wchar_t* ps)
    {
        return Gfx::GetProgram(L"Shaders/Blur_VS.hlsl", ps, LAYOUT_POST, (int)std::size(LAYOUT_POST));
    }

    XMFLOAT2 SizeOf(TextureRef t)   // 絵の大きさ（ピクセル）
    {
        int w = 0, h = 0;
        Gfx::TextureSize(t, w, h);
        return XMFLOAT2((float)w, (float)h);
    }
}

bool Renderer3D::Init(const Gpu&,
    int screenWidth, int screenHeight)
{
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

    // 読み方・重ね方・裏返し・奥行きの設定は、Begin で Gfx に名前で頼む（作るのは Gfx）

    // 深度（奥行き）
    m_depth = Gfx::CreateTexture(g_renderWidth, g_renderHeight, Gfx::TexFormat::Depth);
    if (!m_depth) return false;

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
    m_prog = Program3D(L"Shaders/3D_VS.hlsl", L"Shaders/3D_PS.hlsl");
    return m_prog != nullptr;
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
    m_vertexBuffer = Gfx::CreateBuffer(Gfx::BufferKind::Vertex, sizeof(vertices), vertices);

    const uint16_t indices[] = { 0, 1, 2, 2, 1, 3 };
    m_indexBuffer = Gfx::CreateBuffer(Gfx::BufferKind::Index16, sizeof(indices), indices);

    m_constantBuffer = Gfx::CreateBuffer(Gfx::BufferKind::Uniform, sizeof(ConstantBuffer3D));

    // ビルボード用頂点（XY平面）
    Vertex3D billboardVertices[] =
    {
        { XMFLOAT3(-0.5f,  1.0f, 0.0f), XMFLOAT2(0.0f, 0.0f) },
        { XMFLOAT3(0.5f,  1.0f, 0.0f), XMFLOAT2(1.0f, 0.0f) },
        { XMFLOAT3(-0.5f,  0.0f, 0.0f), XMFLOAT2(0.0f, 1.0f) },
        { XMFLOAT3(0.5f,  0.0f, 0.0f), XMFLOAT2(1.0f, 1.0f) },
    };
    m_billboardVertexBuffer = Gfx::CreateBuffer(Gfx::BufferKind::Vertex, sizeof(billboardVertices), billboardVertices);

    // 四隅を自由に決める板用（DrawQuad が描くたびに書き換える）
    m_quadVertexBuffer = Gfx::CreateBuffer(Gfx::BufferKind::Vertex, sizeof(Vertex3D) * 4, nullptr, true);

    return m_vertexBuffer && m_indexBuffer && m_constantBuffer && m_billboardVertexBuffer && m_quadVertexBuffer;
}

// 板を1枚描く：数字（b0）と絵（t0）を渡して、vb の四角を描く。vb がいつもの床の板でなければ、描いた後に戻す
void Renderer3D::DrawWith(const Gfx::Buffer* vb, const ConstantBuffer3D& cb, TextureRef texture)
{
    Gfx::UpdateBuffer(m_constantBuffer.get(), &cb, sizeof(cb));
    Gfx::SetUniform(Gfx::VS | Gfx::PS, 0, m_constantBuffer.get());
    Gfx::SetTexture(0, texture);
    const bool other = (vb != m_vertexBuffer.get());
    if (other) Gfx::SetVertexBuffer(vb, sizeof(Vertex3D));
    Gfx::DrawIndexed(6);
    if (other) Gfx::SetVertexBuffer(m_vertexBuffer.get(), sizeof(Vertex3D));   // いつもの床の板に戻す
}

// DrawQuad 用の板の四隅（v[0]～v[3]）を書き換える
void Renderer3D::WriteQuad(const Vertex3D* v)
{
    Gfx::UpdateBuffer(m_quadVertexBuffer.get(), v, sizeof(Vertex3D) * 4);
}

void Renderer3D::Begin()
{
    // 奥行きの絵は、描く解像度と同じ大きさ（ブラウザでは、窓の大きさが変わると描く解像度も変わる）
    const XMFLOAT2 ds = SizeOf(m_depth.get());
    if ((int)ds.x != g_renderWidth || (int)ds.y != g_renderHeight)
        if (auto d = Gfx::CreateTexture(g_renderWidth, g_renderHeight, Gfx::TexFormat::Depth)) m_depth = std::move(d);

    // 深度バッファをクリアして、今の描き先に付ける
    Gfx::ClearDepth(m_depth.get());
    Gfx::SetDepthTarget(m_depth.get());

    Gfx::SetProgram(m_prog);
    Gfx::SetVertexBuffer(m_vertexBuffer.get(), sizeof(Vertex3D));
    Gfx::SetIndexBuffer(m_indexBuffer.get());
    Gfx::SetSampler(0, Gfx::Sampler::LinearClamp);
    Gfx::SetBlend(Gfx::Blend::AlphaSrcA);
    Gfx::SetCull(Gfx::Cull::None);
    Gfx::SetDepth(Gfx::Depth::Write);
}

void Renderer3D::End()
{
    Gfx::SetDepthTarget(nullptr);   // 深度バッファを外す
}

void Renderer3D::SetDepthWrite(bool enabled)
{
    Gfx::SetDepth(enabled ? Gfx::Depth::Write : Gfx::Depth::ReadOnly);
}

void Renderer3D::SetAdditive(bool on)
{
    Gfx::SetBlend(on ? Gfx::Blend::Additive : Gfx::Blend::AlphaSrcA);
}

void Renderer3D::SetDepthEnabled(bool enabled)
{
    Gfx::SetDepth(enabled ? Gfx::Depth::Write : Gfx::Depth::Off);
}

void Renderer3D::DrawTile(TextureRef texture,
    float x, float z, float size, const XMFLOAT4& color, float y)
{
    XMMATRIX world = XMMatrixScaling(size, 1.0f, size) *
        XMMatrixTranslation(x, y, z);

    ConstantBuffer3D cb;
    cb.World = XMMatrixTranspose(world);
    cb.View = XMMatrixTranspose(m_viewMatrix);
    cb.Projection = XMMatrixTranspose(m_projectionMatrix);
    SetColor(cb, color);

    DrawWith(m_vertexBuffer.get(), cb, texture);
}

void Renderer3D::DrawTileEx(TextureRef texture,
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

    DrawWith(m_vertexBuffer.get(), cb, texture);
}

void Renderer3D::DrawBillboard(TextureRef texture,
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

    DrawWith(m_billboardVertexBuffer.get(), cb, texture);
}

void Renderer3D::DrawShadow(TextureRef texture,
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

    DrawWith(m_billboardVertexBuffer.get(), cb, texture);
}

void Renderer3D::DrawStreak(TextureRef texture, const XMFLOAT3& head, const XMFLOAT3& dir,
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

    DrawWith(m_billboardVertexBuffer.get(), cb, texture);
}

void Renderer3D::DrawQuad(TextureRef texture,
    const XMFLOAT3& tl, const XMFLOAT3& tr, const XMFLOAT3& bl, const XMFLOAT3& br,
    const XMFLOAT4& uv, const XMFLOAT4& color)
{
    Vertex3D v[4];   // 並びは床・板と同じ（左上・右上・左下・右下）
    v[0] = { tl, XMFLOAT2(uv.x, uv.y) };
    v[1] = { tr, XMFLOAT2(uv.z, uv.y) };
    v[2] = { bl, XMFLOAT2(uv.x, uv.w) };
    v[3] = { br, XMFLOAT2(uv.z, uv.w) };
    WriteQuad(v);

    ConstantBuffer3D cb;
    cb.World = XMMatrixIdentity();   // 頂点がもうワールドの位置なので、動かさない
    cb.View = XMMatrixTranspose(m_viewMatrix);
    cb.Projection = XMMatrixTranspose(m_projectionMatrix);
    SetColor(cb, color);

    DrawWith(m_quadVertexBuffer.get(), cb, texture);
}

// a→b の帯1枚（カメラの方を向く。太さは a 側 wa、b 側 wb）。つなぐ物・らせんで共通
void Renderer3D::DrawBand(TextureRef tex, const XMFLOAT3& a, const XMFLOAT3& b, float wa, float wb,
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
    m_ppTex = Gfx::CreateTexture(m_screenWidth, m_screenHeight, Gfx::TexFormat::RGBA8, nullptr, true);
    if (!m_ppTex) return false;

    m_blurProg = ProgramPost(L"Shaders/Blur_PS.hlsl");
    if (!m_blurProg) return false;

    // 画面いっぱいの三角形2枚（後処理で共通。読み方はなめらか・端は伸ばす＝Gfx::Sampler::LinearClamp）
    BlurVtx verts[6] = {
        {{-1.f,-1.f},{0.f,1.f}}, {{-1.f, 1.f},{0.f,0.f}}, {{ 1.f, 1.f},{1.f,0.f}},
        {{-1.f,-1.f},{0.f,1.f}}, {{ 1.f, 1.f},{1.f,0.f}}, {{ 1.f,-1.f},{1.f,1.f}},
    };
    m_blurVB = Gfx::CreateBuffer(Gfx::BufferKind::Vertex, sizeof(verts), verts);
    if (!m_blurVB) return false;

    m_blurCB = Gfx::CreateBuffer(Gfx::BufferKind::Uniform, sizeof(BlurCB));   // 最後に作る（これがあれば、後処理の準備が全部済んでいる）
    return m_blurCB != nullptr;
}

void Renderer3D::BeginOffscreen()
{
    if (!m_blurCB) return;
    Gfx::PushRenderTarget(m_ppTex.get());   // 今の描き先・ビューポートは Gfx が覚える
    Gfx::SetViewport(0.0f, 0.0f, (float)m_screenWidth, (float)m_screenHeight);   // オフスクリーンに合わせる
    Gfx::ClearColor(0, 0, 0, 1);
    m_offscreenActive = true;
}

void Renderer3D::EndOffscreenBlur(float radius)
{
    if (!m_blurCB || !m_offscreenActive) return;
    m_offscreenActive = false;
    Gfx::PopRenderTarget();   // バックバッファとビューポートへ戻す

    BlurCB cb; cb.texel = XMFLOAT2(1.0f / m_screenWidth, 1.0f / m_screenHeight); cb.radius = radius; cb.pad = 0;
    Gfx::UpdateBuffer(m_blurCB.get(), &cb, sizeof(cb));

    Gfx::SetDepth(Gfx::Depth::Off);
    Gfx::SetProgram(m_blurProg);
    Gfx::SetVertexBuffer(m_blurVB.get(), sizeof(BlurVtx));
    Gfx::SetUniform(Gfx::PS, 0, m_blurCB.get());
    Gfx::SetTexture(0, m_ppTex.get());
    Gfx::SetSampler(0, Gfx::Sampler::LinearClamp);
    Gfx::SetBlend(Gfx::Blend::Opaque);
    Gfx::Draw(6);

    Gfx::SetTexture(0, nullptr);   // 入力を外す
}

// ======================================================================
// 落ち影（シャドウマップ）
// 1) BeginShadowPass～EndShadowPass：影を落とす物を光のカメラから描いて、「光から見た深さ」を影用の絵に書く
// 2) SetShadowReceive(true) の間に地面を描く：地面の各点の「光から見た深さ」を絵と比べ、奥なら暗くする
// ======================================================================

bool Renderer3D::InitShadowMap(int size)
{
    m_shadowSize = size;
    // 光から見た深さを書く絵（奥行きの絵。32bit の小数なので細かく残る。色の絵は使わない）
    m_shadowDepth = Gfx::CreateTexture(size, size, Gfx::TexFormat::Depth);
    // 深さを読む時は「比べてから」混ぜる（Gfx::Sampler::ShadowCompare）
    m_shadowWriteProg = Program3D(L"Shaders/3D_VS.hlsl", L"Shaders/Shadow_WriteDepth_PS.hlsl");
    m_shadowRecvProg  = Program3D(L"Shaders/Shadow_Receive_VS.hlsl", L"Shaders/Shadow_Receive_PS.hlsl");
    m_shadowCB = Gfx::CreateBuffer(Gfx::BufferKind::Uniform, sizeof(ShadowCB));
    if (!m_shadowDepth || !m_shadowWriteProg || !m_shadowRecvProg || !m_shadowCB)
    {
        m_shadowDepth.reset();   // 1つでも作れなければ、落ち影は使わない（HasShadowMap が false）
        return false;
    }
    m_shadowParams.z = 1.0f / size;
    return true;
}

void Renderer3D::BeginShadowPass(const XMFLOAT3& lightDir, const XMFLOAT3& center, float viewSize)
{
    if (!m_shadowDepth) return;
    // 光のカメラ：太陽＝平行光源なので平行投影。center を真ん中に、viewSize 四方を写す
    XMVECTOR dir = XMVector3Normalize(XMLoadFloat3(&lightDir));
    XMStoreFloat3(&m_lightDir, dir);
    XMVECTOR at = XMLoadFloat3(&center);
    XMVECTOR eye = XMVectorSubtract(at, XMVectorScale(dir, 40.0f));   // 光の来る方へ下がった所から見る
    m_lightView = XMMatrixLookAtLH(eye, at, XMVectorSet(0, 1, 0, 0));
    m_lightProj = XMMatrixOrthographicLH(viewSize, viewSize, 0.1f, 100.0f);

    // 元に戻すために覚えておく（描き先・奥行き・ビューポートは Gfx が覚える）
    m_shadowSavedView = m_viewMatrix; m_shadowSavedProj = m_projectionMatrix;

    // 影用の奥行きの絵へ（色は描かない）。影にならない所は一番奥（1.0）で消しておく
    Gfx::SetTexture(1, nullptr);   // 読む側から外す（書く絵と同じなので）
    Gfx::PushDepthTarget(m_shadowDepth.get());
    Gfx::ClearDepth(m_shadowDepth.get());
    Gfx::SetViewport(0.0f, 0.0f, (float)m_shadowSize, (float)m_shadowSize);

    // 以降の描画は光のカメラ＋深さを書くシェーダー。混ぜずに上書き、近い物が残る
    m_viewMatrix = m_lightView; m_projectionMatrix = m_lightProj;
    Gfx::SetProgram(m_shadowWriteProg);
    Gfx::SetBlend(Gfx::Blend::Opaque);
    Gfx::SetDepth(Gfx::Depth::Write);
}

void Renderer3D::EndShadowPass()
{
    if (!m_shadowDepth) return;
    Gfx::PopRenderTarget();   // 元の描き先・奥行き・ビューポートへ
    m_viewMatrix = m_shadowSavedView; m_projectionMatrix = m_shadowSavedProj;
    Gfx::SetProgram(m_prog);
    Gfx::SetBlend(Gfx::Blend::AlphaSrcA);
}

// 影を落とす板。ふだんの板はカメラの方へ寝かせてあるが、影を描く時は地面にまっすぐ立てる
// （寝かせたままだと、光から見て細く潰れて影も潰れる）。向きは正面のままなので、影の足元は横にまっすぐ・頭だけ光の向きへ倒れる
// 足元（y）が基準なのは DrawBillboard と同じ
void Renderer3D::DrawShadowCaster(TextureRef texture, float x, float y, float z,
    float width, float height, const XMFLOAT4& uvRect)
{
    XMMATRIX world = XMMatrixScaling(width, height, 1.0f) * XMMatrixTranslation(x, y, z);

    ConstantBuffer3D cb;
    cb.World = XMMatrixTranspose(world);
    cb.View = XMMatrixTranspose(m_viewMatrix);
    cb.Projection = XMMatrixTranspose(m_projectionMatrix);
    cb.Color = XMFLOAT4(1, 1, 1, 1);
    cb.UvRect = uvRect;
    DrawWith(m_billboardVertexBuffer.get(), cb, texture);
}

void Renderer3D::SetShadowReceive(bool on)
{
    if (!m_shadowDepth) return;
    if (on)
    {
        ShadowCB cb;
        cb.LightView = XMMatrixTranspose(m_lightView);
        cb.LightProj = XMMatrixTranspose(m_lightProj);
        cb.Params = m_shadowParams;
        Gfx::UpdateBuffer(m_shadowCB.get(), &cb, sizeof(cb));
        Gfx::SetUniform(Gfx::VS | Gfx::PS, 1, m_shadowCB.get());
        Gfx::SetTexture(1, m_shadowDepth.get());            // t1＝光から見た深さ（奥行きの絵）
        Gfx::SetSampler(1, Gfx::Sampler::ShadowCompare);   // s1
        Gfx::SetProgram(m_shadowRecvProg);
    }
    else
    {
        Gfx::SetTexture(1, nullptr);
        Gfx::SetProgram(m_prog);
    }
}

// エフェクト用シェーダー・その定数バッファ・くり返しのサンプラーを作る
bool Renderer3D::InitFx()
{
    // エフェクト用・溶ける・動きのブラー：頂点シェーダーはいつもの板と同じで、ピクセルシェーダーだけ違う組
    m_fxProg = Program3D(L"Shaders/3D_VS.hlsl", L"Shaders/Fx_PS.hlsl");
    m_dissolveProg = Program3D(L"Shaders/3D_VS.hlsl", L"Shaders/Dissolve_PS.hlsl");       // サンプラーと t1・t2 の使い方はエフェクト用と同じ
    m_motionBlurProg = Program3D(L"Shaders/3D_VS.hlsl", L"Shaders/MotionBlur_PS.hlsl");   // t0 の絵だけを使う
    m_fxCB = Gfx::CreateBuffer(Gfx::BufferKind::Uniform, sizeof(FxParams));
    m_dissolveCB = Gfx::CreateBuffer(Gfx::BufferKind::Uniform, sizeof(DissolveParams));
    m_motionBlurCB = Gfx::CreateBuffer(Gfx::BufferKind::Uniform, sizeof(MotionBlurParams));
    // 端でくり返す読み方（ノイズを流す）は Gfx::Sampler::LinearWrap
    return m_fxProg && m_dissolveProg && m_motionBlurProg && m_fxCB && m_dissolveCB && m_motionBlurCB;
}

void Renderer3D::DrawFxBillboard(TextureRef shape, TextureRef noise, TextureRef ramp,
    const FxParams& fx, float x, float y, float z, float size, const XMFLOAT4& color)
{
    Gfx::UpdateBuffer(m_fxCB.get(), &fx, sizeof(fx));
    Gfx::SetUniform(Gfx::PS, 1, m_fxCB.get());
    Gfx::SetTexture(1, noise);
    Gfx::SetTexture(2, ramp);
    Gfx::SetSampler(1, Gfx::Sampler::LinearWrap);
    Gfx::SetProgram(m_fxProg);
    DrawBillboard(shape, x, y, z, size, size, 0.0f, color);    // 板・行列・形の画像（t0）はいつもの板と同じ
    Gfx::SetProgram(m_prog);   // いつものシェーダーに戻す
}

void Renderer3D::DrawDissolveBillboard(TextureRef texture, TextureRef noise, TextureRef ramp,
    const DissolveParams& dp, float x, float y, float z, float width, float height, float rotation,
    const XMFLOAT4& color, const XMFLOAT4& uvRect)
{
    Gfx::UpdateBuffer(m_dissolveCB.get(), &dp, sizeof(dp));
    Gfx::SetUniform(Gfx::PS, 1, m_dissolveCB.get());
    Gfx::SetTexture(1, noise);
    Gfx::SetTexture(2, ramp);
    Gfx::SetSampler(1, Gfx::Sampler::LinearWrap);
    Gfx::SetProgram(m_dissolveProg);
    DrawBillboard(texture, x, y, z, width, height, rotation, color, uvRect);   // 板・行列・溶かす絵（t0）はいつもの板と同じ
    Gfx::SetProgram(m_prog);   // いつものシェーダーに戻す
}

// 動きのブラー：本来の絵と、後ろへ伸ばした先までを全部覆う大きい板を描く。uv も絵の外まで広げ、外はシェーダーで透明にする
void Renderer3D::DrawMotionBlurBillboard(TextureRef texture, float x, float y, float z, float width, float height,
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
    Gfx::UpdateBuffer(m_motionBlurCB.get(), &mp, sizeof(mp));
    Gfx::SetUniform(Gfx::PS, 1, m_motionBlurCB.get());
    Gfx::SetProgram(m_motionBlurProg);
    // 板の置き場所：真ん中を右へ (x0+x1)/2、足もとを上へ y0 だけずらす
    float cx = (x0 + x1) * 0.5f;
    DrawBillboard(texture, x + ax.x * cx + ay.x * y0, y + ax.y * cx + ay.y * y0, z + ax.z * cx + ay.z * y0,
        x1 - x0, y1 - y0, rotation, color, uvBig);
    Gfx::SetProgram(m_prog);   // いつものシェーダーに戻す
}

void Renderer3D::DrawDissolveScreen(TextureRef texture, TextureRef noise, TextureRef ramp,
    const DissolveParams& dp, float x, float y, float w, float h, const XMFLOAT4& color)
{
    // 範囲の四隅を、画面の座標（左下 -1,-1 ～ 右上 1,1）にする
    float l = x / LOGICAL_WIDTH * 2.0f - 1.0f, r = (x + w) / LOGICAL_WIDTH * 2.0f - 1.0f;
    float t = 1.0f - y / LOGICAL_HEIGHT * 2.0f, b = 1.0f - (y + h) / LOGICAL_HEIGHT * 2.0f;
    Vertex3D v[4];   // 左上・右上・左下・右下
    v[0] = { XMFLOAT3(l, t, 0.0f), XMFLOAT2(0.0f, 0.0f) };
    v[1] = { XMFLOAT3(r, t, 0.0f), XMFLOAT2(1.0f, 0.0f) };
    v[2] = { XMFLOAT3(l, b, 0.0f), XMFLOAT2(0.0f, 1.0f) };
    v[3] = { XMFLOAT3(r, b, 0.0f), XMFLOAT2(1.0f, 1.0f) };
    WriteQuad(v);

    ConstantBuffer3D cb;
    cb.World = XMMatrixIdentity(); cb.View = XMMatrixIdentity(); cb.Projection = XMMatrixIdentity();
    SetColor(cb, color);
    cb.UvRect = XMFLOAT4(x / LOGICAL_WIDTH, y / LOGICAL_HEIGHT, w / LOGICAL_WIDTH, h / LOGICAL_HEIGHT);   // 同じ範囲を読む
    Gfx::UpdateBuffer(m_dissolveCB.get(), &dp, sizeof(dp));

    // UI を描いている途中でも描けるように、板を描く設定を全部ここでする
    Gfx::SetProgram(m_dissolveProg);
    Gfx::SetIndexBuffer(m_indexBuffer.get());
    Gfx::SetUniform(Gfx::PS, 1, m_dissolveCB.get());
    Gfx::SetTexture(1, noise);
    Gfx::SetTexture(2, ramp);
    Gfx::SetSampler(0, Gfx::Sampler::LinearClamp);
    Gfx::SetSampler(1, Gfx::Sampler::LinearWrap);
    Gfx::SetBlend(Gfx::Blend::AlphaSrcA);
    Gfx::SetDepth(Gfx::Depth::Off);
    DrawWith(m_quadVertexBuffer.get(), cb, texture);

    Gfx::SetTexture(0, nullptr);   // 読んだ絵を外す（次にまた描き先にするため）
    Gfx::SetProgram(m_prog);
}

void Renderer3D::DrawFxScreen(TextureRef shape, TextureRef noise, TextureRef ramp,
    const FxParams& fx, const XMFLOAT4& color)
{
    // 画面いっぱいの板：頂点を最初から画面の座標（左下 -1,-1 ～ 右上 1,1）に置いて、ビュー・射影は掛けない
    Vertex3D v[4];   // 並びは床・板と同じ（左上・右上・左下・右下）
    v[0] = { XMFLOAT3(-1.0f,  1.0f, 0.0f), XMFLOAT2(0.0f, 0.0f) };
    v[1] = { XMFLOAT3( 1.0f,  1.0f, 0.0f), XMFLOAT2(1.0f, 0.0f) };
    v[2] = { XMFLOAT3(-1.0f, -1.0f, 0.0f), XMFLOAT2(0.0f, 1.0f) };
    v[3] = { XMFLOAT3( 1.0f, -1.0f, 0.0f), XMFLOAT2(1.0f, 1.0f) };
    WriteQuad(v);

    ConstantBuffer3D cb;
    cb.World = XMMatrixIdentity();
    cb.View = XMMatrixIdentity();
    cb.Projection = XMMatrixIdentity();
    SetColor(cb, color);

    // エフェクト用シェーダーと、その数字・3枚の画像（DrawFxBillboard と同じ）
    Gfx::UpdateBuffer(m_fxCB.get(), &fx, sizeof(fx));
    Gfx::SetUniform(Gfx::PS, 1, m_fxCB.get());
    Gfx::SetTexture(1, noise);
    Gfx::SetTexture(2, ramp);
    Gfx::SetSampler(1, Gfx::Sampler::LinearWrap);
    Gfx::SetProgram(m_fxProg);

    SetDepthEnabled(false);   // 画面に貼るだけなので、奥行きは見ない
    DrawWith(m_quadVertexBuffer.get(), cb, shape);
    Gfx::SetProgram(m_prog);   // いつものシェーダーに戻す
    SetDepthEnabled(true);
}

void Renderer3D::DrawScreenImage(TextureRef texture, float x0, float y0, float x1, float y1, const XMFLOAT4& color)
{
    // 画面の割合（左上0,0）を、画面の座標（左下 -1,-1 ～ 右上 1,1）に直して板を置く。ビュー・射影は掛けない（DrawFxScreen と同じ）
    float l = x0 * 2.0f - 1.0f, r = x1 * 2.0f - 1.0f;
    float t = 1.0f - y0 * 2.0f, b = 1.0f - y1 * 2.0f;
    Vertex3D v[4];   // 並びは床・板と同じ（左上・右上・左下・右下）
    v[0] = { XMFLOAT3(l, t, 0.0f), XMFLOAT2(0.0f, 0.0f) };
    v[1] = { XMFLOAT3(r, t, 0.0f), XMFLOAT2(1.0f, 0.0f) };
    v[2] = { XMFLOAT3(l, b, 0.0f), XMFLOAT2(0.0f, 1.0f) };
    v[3] = { XMFLOAT3(r, b, 0.0f), XMFLOAT2(1.0f, 1.0f) };
    WriteQuad(v);

    ConstantBuffer3D cb;
    cb.World = XMMatrixIdentity();
    cb.View = XMMatrixIdentity();
    cb.Projection = XMMatrixIdentity();
    SetColor(cb, color);
    DrawWith(m_quadVertexBuffer.get(), cb, texture);
}

// ======================================================================
// 後処理（HDR）
// 1) BeginHDR：これから描く物を、半精度の浮動小数の絵（m_hdr）へ。深度はそのまま使う
// 2) EndHDR：明るい所を 1/4 に抜き出してぼかす（ブルーム）＋さらに 1/8 で広くぼかす → 仕上げで元の絵に重ねて、
//    明るすぎる所をやわらかく1へ・色の調整・ビネット をかけて、元の絵（バックバッファ）に描く
// ======================================================================
bool Renderer3D::MakeRT(Gfx::TexturePtr& rt, int w, int h)
{
    int cw = 0, ch = 0;
    if (rt && Gfx::TextureSize(rt.get(), cw, ch) && cw == w && ch == h) return true;
    rt = Gfx::CreateTexture(w, h, Gfx::TexFormat::R11G11B10F, nullptr, true);   // 明るさ1以上も持てるHDRの絵。透明度は使わないので、半分の大きさの形式で（内蔵GPUで軽い）
    return rt != nullptr;
}

bool Renderer3D::BeginHDR()
{
    if (!m_blurCB || m_postFailed) return false;   // InitPostProcess が済んでいない／シェーダーが作れなかった
    if (!m_postFinalProg)
    {
        m_postBrightProg = ProgramPost(L"Shaders/PostBright_PS.hlsl");
        m_postBlurProg = ProgramPost(L"Shaders/PostBlur_PS.hlsl");
        m_postFinalProg = ProgramPost(L"Shaders/PostFinal_PS.hlsl");
        m_postCB = Gfx::CreateBuffer(Gfx::BufferKind::Uniform, sizeof(PostParams));
        if (!m_postBrightProg || !m_postBlurProg || !m_postFinalProg || !m_postCB)
        {
            m_postFinalProg = nullptr; m_postFailed = true;
            return false;
        }
    }
    const int w = g_renderWidth, h = g_renderHeight;   // 描く解像度（窓の大きさが変わると作り直す）
    if (!MakeRT(m_hdr, w, h) || !MakeRT(m_bloomA, w / 4, h / 4) || !MakeRT(m_bloomB, w / 4, h / 4)
        || !MakeRT(m_bloomC, w / 8, h / 8) || !MakeRT(m_bloomD, w / 8, h / 8)
        || !MakeRT(m_bandH, w / 2, h / 2) || !MakeRT(m_bandA, w / 4, h / 4) || !MakeRT(m_bandB, w / 4, h / 4)) return false;
    Gfx::PushRenderTarget(m_hdr.get());   // 今の描き先・ビューポートは Gfx が覚える（奥行きは、この後の Begin が付ける）
    Gfx::ClearColor(0, 0, 0, 1);
    m_hdrActive = true;
    return true;
}

void Renderer3D::PostPass(const Gfx::Program* prog, TextureRef dst, TextureRef src, const PostParams& p)
{
    for (int i = 0; i < 3; i++) Gfx::SetTexture(i, nullptr);   // 前の段で書いた絵を、読む側から外す
    Gfx::SetRenderTarget(dst);
    const XMFLOAT2 s = SizeOf(dst);
    Gfx::SetViewport(0.0f, 0.0f, s.x, s.y);
    Gfx::UpdateBuffer(m_postCB.get(), &p, sizeof(p));
    Gfx::SetProgram(prog);
    Gfx::SetTexture(0, src);
    Gfx::Draw(6);
}

void Renderer3D::EndHDR(const PostParams& base)
{
    if (!m_hdrActive) return;
    m_hdrActive = false;
    Gfx::SetBlend(Gfx::Blend::Opaque);
    Gfx::SetDepth(Gfx::Depth::Off);
    Gfx::SetVertexBuffer(m_blurVB.get(), sizeof(BlurVtx));
    Gfx::SetUniform(Gfx::PS, 0, m_postCB.get());
    Gfx::SetSampler(0, Gfx::Sampler::LinearClamp);

    const XMFLOAT2 hdr = SizeOf(m_hdr.get()), a = SizeOf(m_bloomA.get()), c = SizeOf(m_bloomC.get());
    PostParams p = base;
    p.texel = XMFLOAT4(1.0f / hdr.x, 1.0f / hdr.y, 0, 0);
    PostPass(m_postBrightProg, m_bloomA.get(), m_hdr.get(), p);                                                       // 明るい所（1/4）
    p.texel = XMFLOAT4(0, 0, 1.0f / a.x, 0); PostPass(m_postBlurProg, m_bloomB.get(), m_bloomA.get(), p);            // 横
    p.texel = XMFLOAT4(0, 0, 0, 1.0f / a.y); PostPass(m_postBlurProg, m_bloomA.get(), m_bloomB.get(), p);            // 縦
    p.texel = XMFLOAT4(0, 0, 1.0f / a.x, 0); PostPass(m_postBlurProg, m_bloomC.get(), m_bloomA.get(), p);            // 広いブルーム（1/8）
    p.texel = XMFLOAT4(0, 0, 0, 1.0f / c.y); PostPass(m_postBlurProg, m_bloomD.get(), m_bloomC.get(), p);
    p.texel = XMFLOAT4(0, 0, 2.0f / c.x, 0); PostPass(m_postBlurProg, m_bloomC.get(), m_bloomD.get(), p);            // 2倍の幅でもう1回
    p.texel = XMFLOAT4(0, 0, 0, 2.0f / c.y); PostPass(m_postBlurProg, m_bloomD.get(), m_bloomC.get(), p);

    // 画面の上下の帯のぼかし：場面をぼかした絵を作る（1/2 で横 → 1/4 で縦 → 横 → 縦）。読む間隔が半ピクセルの所に来るように縮めるので、細かい模様がちらつかない
    if (base.band.w > 0.0f)
    {
        const float k = 1.0f / 1.5f;   // PostBlur は texel.zw の 1.5 倍ずつ読む
        p.texel = XMFLOAT4(0, 0, 2.0f / hdr.x * k, 0); PostPass(m_postBlurProg, m_bandH.get(), m_hdr.get(), p);
        p.texel = XMFLOAT4(0, 0, 0, 4.0f / hdr.y * k); PostPass(m_postBlurProg, m_bandA.get(), m_bandH.get(), p);
        p.texel = XMFLOAT4(0, 0, 4.0f / hdr.x * k, 0); PostPass(m_postBlurProg, m_bandB.get(), m_bandA.get(), p);
        p.texel = XMFLOAT4(0, 0, 0, 4.0f / hdr.y * k); PostPass(m_postBlurProg, m_bandA.get(), m_bandB.get(), p);
    }

    // 仕上げ：元の絵（バックバッファ）へ
    for (int i = 0; i < 4; i++) Gfx::SetTexture(i, nullptr);
    Gfx::PopRenderTarget();   // 元の描き先・奥行き・ビューポートに戻す（この後 UI を描く）
    p = base; p.texel = XMFLOAT4(1.0f / hdr.x, 1.0f / hdr.y, 0, 0);
    Gfx::UpdateBuffer(m_postCB.get(), &p, sizeof(p));
    Gfx::SetProgram(m_postFinalProg);
    Gfx::SetTexture(0, m_hdr.get());
    Gfx::SetTexture(1, m_bloomA.get());
    Gfx::SetTexture(2, m_bloomD.get());
    Gfx::SetTexture(3, m_bandA.get());
    Gfx::Draw(6);
    for (int i = 0; i < 4; i++) Gfx::SetTexture(i, nullptr);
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
        m_lightCB = Gfx::CreateBuffer(Gfx::BufferKind::Uniform, sizeof(LightCBData));
        if (!m_lightCB) return;
    }
    LightCBData d = {};
    const int n = (count < MAX_LIGHTS) ? count : MAX_LIGHTS;
    d.ambient = XMFLOAT4(ambient.x, ambient.y, ambient.z, 1.0f);
    d.info = XMFLOAT4((float)n, cap, 0.0f, 0.0f);
    for (int i = 0; i < n; i++) { d.pos[i] = pos[i]; d.col[i] = col[i]; }
    Gfx::UpdateBuffer(m_lightCB.get(), &d, sizeof(d));
    Gfx::SetUniform(Gfx::PS, 2, m_lightCB.get());
    m_lightsOn = true;
}
