#include "ScreenBreakFx.h"
#include "SpriteRenderer.h"
#include "Renderer3D.h"
#include "EffectDataBase.h"    // 溶ける見た目の材質（fx_dissolve。廃棄・敵を倒したときと同じ）
#include "TextureManager.h"
#include "PileFx.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
using namespace DirectX;

namespace
{
    // 切り裂く
    const float ANG = -0.30f;                                            // 切り口の傾き（右上がり。ラジアン）
    const float S_LINE = 0.14f, S_STOP = 0.16f, S_FALL = 0.85f;          // 光が走る・切れたのに動かない・離れて落ちる（秒）
    // 乱れ切り
    const int   CUTS = 9;
    const float CUT_STEP = 0.055f, CUT_RUN = 0.085f;                     // 次の線までの間・1本が端から端まで走る秒数
    const float CUT_END = CUT_STEP * (CUTS - 1) + CUT_RUN;               // 最後の線が走り終わる
    const float CUT_STOP = 0.20f, CUT_FALL = 0.80f;                      // 切れたのに動かない・散らばって落ちる（秒）
    const float W = 1280.0f, H = 720.0f;                                 // 論理座標の画面
    // 丸く閉じる
    const float I_CLOSE = 1.0f, I_HOLD = 0.15f;
    const float IRIS_HOLE = 0.46f;                                       // fx_iris の絵で、穴の半径が絵の幅の何割か
    // 燃える
    const float B_BURN = 1.9f, B_HOLD = 0.2f;
    // なぎ払う
    const float D_CROSS = 0.46f, D_HOLD = 0.15f;

    float Clamp01(float v) { return (std::max)(0.0f, (std::min)(1.0f, v)); }
    float Smooth(float v) { v = Clamp01(v); return v * v * (3.0f - 2.0f * v); }
    float Rnd(float a, float b) { return a + (b - a) * (float)rand() / (float)RAND_MAX; }
    float Duration(ScreenBreakFx::Kind k)
    {
        switch (k)
        {
        case ScreenBreakFx::Kind::Slash: return S_LINE + S_STOP + S_FALL;
        case ScreenBreakFx::Kind::Flurry: return CUT_END + CUT_STOP + CUT_FALL;
        case ScreenBreakFx::Kind::Iris:  return I_CLOSE + I_HOLD;
        case ScreenBreakFx::Kind::Burn:  return B_BURN + B_HOLD;
        case ScreenBreakFx::Kind::Dash:  return D_CROSS + D_HOLD;
        default: return 0.0f;
        }
    }
    void Black(SpriteRenderer* sr, float sw, float sh, float a = 1.0f) { sr->DrawSprite(TextureManager::Get("white"), 0, 0, sw, sh, 0.0f, XMFLOAT4(0, 0, 0, a)); }
}

void ScreenBreakFx::Start(Kind k, XMFLOAT2 center)
{
    m_kind = k; m_center = center; m_t = 0.0f; m_captured = m_split = false; m_sparks.clear();
    if (k == Kind::Flurry) MakeCuts();
}

bool ScreenBreakFx::Done() const { return m_kind != Kind::None && m_t >= Duration(m_kind); }

void ScreenBreakFx::Update(float dt)
{
    if (m_kind == Kind::None) return;
    if (m_kind == Kind::Iris || m_kind == Kind::Flurry || m_captured) m_t += (std::min)(dt, 0.04f);   // 写すものは、写してから進める
    for (auto& s : m_sparks) { s.x += s.vx * dt; s.y += s.vy * dt; s.vy += 500.0f * dt; s.life -= dt; }
    m_sparks.erase(std::remove_if(m_sparks.begin(), m_sparks.end(), [](const Spark& s) { return s.life <= 0.0f; }), m_sparks.end());
}

// 今の描き先（画面）を、同じ大きさの絵に写す
bool ScreenBreakFx::Capture(SpriteRenderer* sr, float sw, float sh)
{
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> rtv; Microsoft::WRL::ComPtr<ID3D11DepthStencilView> dsv;
    m_context->OMGetRenderTargets(1, rtv.GetAddressOf(), dsv.GetAddressOf());
    if (!rtv) return false;
    Microsoft::WRL::ComPtr<ID3D11Resource> res; rtv->GetResource(res.GetAddressOf());
    Microsoft::WRL::ComPtr<ID3D11Texture2D> screen; if (FAILED(res.As(&screen))) return false;

    D3D11_TEXTURE2D_DESC td; screen->GetDesc(&td);
    D3D11_TEXTURE2D_DESC have{}; if (m_tex) m_tex->GetDesc(&have);
    if (!m_tex || have.Width != td.Width || have.Height != td.Height)   // まだ無い・画面の大きさが変わった
    {
        td.Usage = D3D11_USAGE_DEFAULT; td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE; td.CPUAccessFlags = 0; td.MiscFlags = 0;
        m_tex.Reset(); m_srv.Reset(); m_rtv.Reset();
        if (FAILED(m_device->CreateTexture2D(&td, nullptr, m_tex.GetAddressOf()))) return false;
        if (FAILED(m_device->CreateShaderResourceView(m_tex.Get(), nullptr, m_srv.GetAddressOf()))) return false;
        if (FAILED(m_device->CreateRenderTargetView(m_tex.Get(), nullptr, m_rtv.GetAddressOf()))) return false;
    }
    if (!m_alphaOnly)
    {
        D3D11_BLEND_DESC bd = {};
        bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALPHA;
        if (FAILED(m_device->CreateBlendState(&bd, m_alphaOnly.GetAddressOf()))) return false;
    }
    m_context->CopyResource(m_tex.Get(), screen.Get());

    // 画面の透明度はまちまちなので、写した絵は全部不透明にする（色はそのまま）
    m_context->OMSetRenderTargets(1, m_rtv.GetAddressOf(), nullptr);
    sr->Begin();
    float bf[4] = {}; m_context->OMSetBlendState(m_alphaOnly.Get(), bf, 0xffffffff);
    sr->DrawSprite(TextureManager::Get("white"), 0, 0, sw, sh);
    sr->End();
    ID3D11RenderTargetView* back = rtv.Get(); m_context->OMSetRenderTargets(1, &back, dsv.Get());
    m_captured = true;
    return true;
}

void ScreenBreakFx::Draw(SpriteRenderer* sr, Renderer3D* r3d, float sw, float sh)
{
    if (m_kind == Kind::None) return;
    const bool needsCapture = (m_kind == Kind::Flurry) ? m_t >= CUT_END + CUT_STOP : m_kind != Kind::Iris;   // 乱れ切りは、散らばる瞬間に写す（それまでは主人公が動いている）
    if (needsCapture && !m_captured && !Capture(sr, sw, sh)) { m_captured = true; m_t = 99.0f; }   // 写せなければ、すぐ黒へ
    if (Done()) { sr->Begin(); Black(sr, sw, sh); sr->End(); return; }
    switch (m_kind)
    {
    case Kind::Slash: DrawSlash(sr, sw, sh); break;
    case Kind::Flurry: DrawFlurry(sr, sw, sh); break;
    case Kind::Iris:  DrawIris(sr, sw, sh); break;
    case Kind::Burn:  DrawBurn(sr, r3d, sw, sh); break;
    case Kind::Dash:  DrawDash(sr, sw, sh); break;
    default: break;
    }
}

// ---- 切り裂く：光が走る → 一瞬の間 → 2つに離れて落ちる
void ScreenBreakFx::DrawHalf(SpriteRenderer* sr, float sw, float sh, int side, float u)
{
    const float e = u * u * (1.1f + 0.9f * u), rot = side * 0.09f * e;
    const float ux = cosf(ANG), uy = sinf(ANG), tanA = tanf(ANG);
    const float cs = cosf(rot), sn = sinf(rot);
    const XMFLOAT2 pos(sw / 2.0f + (-uy * 470.0f + ux * 120.0f) * side * e, sh / 2.0f + (ux * 470.0f + uy * 120.0f) * side * e);
    auto place = [&](float lx, float ly) { return XMFLOAT2(pos.x + lx * cs - ly * sn, pos.y + lx * sn + ly * cs); };
    const float STEP = 4.0f;
    for (float lx = -sw / 2.0f; lx < sw / 2.0f; lx += STEP)   // 縦の細い帯に分け、切り口で切る
    {
        float cut = (std::max)(-sh / 2.0f, (std::min)(sh / 2.0f, (lx + STEP / 2.0f) * tanA));
        float y0 = (side < 0) ? -sh / 2.0f : cut, y1 = (side < 0) ? cut : sh / 2.0f;
        if (y1 - y0 < 0.5f) continue;
        XMFLOAT2 c = place(lx + STEP / 2.0f, (y0 + y1) / 2.0f);
        const float w = STEP + 0.6f;                          // 少し重ねて、帯のすき間を消す
        sr->DrawSprite(m_srv.Get(), c.x - w / 2.0f, c.y - (y1 - y0) / 2.0f, w, y1 - y0, rot, XMFLOAT4(1, 1, 1, 1),
            XMFLOAT4((sw / 2.0f + lx - 0.3f) / sw, (sh / 2.0f + y0) / sh, w / sw, (y1 - y0) / sh));
    }
    if (auto tex = TextureManager::Get("fx_trail"))           // 切り口の光
    {
        const float a = Clamp01(1.0f - u * 1.4f), L = sw * 0.6f;
        PileFx::DrawSeg(sr, tex, place(-L, -L * tanA), place(L, L * tanA), 26.0f, XMFLOAT4(0.4f, 0.85f, 1.0f, 0.6f * a));
        PileFx::DrawSeg(sr, tex, place(-L, -L * tanA), place(L, L * tanA), 7.0f, XMFLOAT4(1, 1, 1, a));
    }
}

void ScreenBreakFx::DrawSlash(SpriteRenderer* sr, float sw, float sh)
{
    const float ux = cosf(ANG), uy = sinf(ANG), c = m_t - S_LINE - S_STOP;
    if (c >= 0.0f && !m_split)   // 離れる瞬間：切り口から光が散る
    {
        m_split = true;
        for (int i = 0; i < 110; i++)
        {
            float k = Rnd(-720.0f, 720.0f), a = Rnd(0.0f, 6.28f), v = Rnd(60.0f, 420.0f);
            m_sparks.push_back({ sw / 2 + ux * k, sh / 2 + uy * k, cosf(a) * v, sinf(a) * v - 60.0f, Rnd(1.5f, 4.5f), Rnd(0.3f, 0.8f) });
        }
    }
    sr->Begin();
    if (c < 0.0f) sr->DrawSprite(m_srv.Get(), 0, 0, sw, sh);
    else { Black(sr, sw, sh); DrawHalf(sr, sw, sh, -1, c / S_FALL); DrawHalf(sr, sw, sh, 1, c / S_FALL); }

    // 剣の光：左下から右上へ走る、先の尖った光
    if (auto tex = TextureManager::Get("fx_trail"))
    {
        const float LEN = 1700.0f, k = m_t / S_LINE;
        const float head = Clamp01(k), tail = Clamp01((k - 1.6f) * 0.5f), fade = 1.0f - Clamp01((m_t - 0.22f) / 0.2f);
        const int N = 32;
        if (head - tail > 0.002f && fade > 0.0f)
            for (int j = 0; j < N; j++)
            {
                auto at = [&](float u) { return XMFLOAT2(sw / 2 + ux * LEN * (u - 0.5f), sh / 2 + uy * LEN * (u - 0.5f)); };
                float m = (j + 0.5f) / N, w = 34.0f * sinf(XM_PI * (0.05f + 0.9f * m));
                XMFLOAT2 a = at(tail + (head - tail) * j / N), b = at(tail + (head - tail) * (j + 1) / N);
                PileFx::DrawSeg(sr, tex, a, b, w * 3.2f, XMFLOAT4(0.25f, 0.7f, 1.0f, 0.5f * fade));
                PileFx::DrawSeg(sr, tex, a, b, w, XMFLOAT4(1, 1, 1, fade));
            }
    }
    float f = 0.55f * expf(-(std::max)(0.0f, m_t - S_LINE * 0.6f) / 0.05f);   // 一瞬の白い光
    if (m_t > S_LINE * 0.6f && f > 0.01f) sr->DrawSprite(TextureManager::Get("white"), 0, 0, sw, sh, 0.0f, XMFLOAT4(1, 1, 1, f));
    DrawSparks(sr);
    sr->End();
}

// ---- 乱れ切り：線が次々に走る → 一瞬の間 → 破片になって散る
void ScreenBreakFx::MakeCuts()
{
    m_cuts.clear(); m_pieces.clear();
    std::vector<std::vector<XMFLOAT2>> polys = { { { 0, 0 }, { W, 0 }, { W, H }, { 0, H } } };
    for (int i = 0; i < CUTS; i++)
    {
        // 向きは、前の線と大きく変える（同じ向きが続くと、切っている感じが出ない）
        const float ang = XM_PI * fmodf(i * 0.382f + Rnd(-0.05f, 0.05f), 1.0f);
        const XMFLOAT2 p(W / 2 + Rnd(-0.32f, 0.32f) * W, H / 2 + Rnd(-0.34f, 0.34f) * H), d(cosf(ang), sinf(ang));
        Cut c{ { p.x - d.x * 1600.0f, p.y - d.y * 1600.0f }, { p.x + d.x * 1600.0f, p.y + d.y * 1600.0f } };
        if (i % 2) std::swap(c.a, c.b);                          // 左右から交互に走る
        m_cuts.push_back(c);

        // この線で、今ある破片を全部2つに切る（線の右側・左側の点を分け、またぐ所に点を足す）
        std::vector<std::vector<XMFLOAT2>> next;
        for (auto& poly : polys)
        {
            std::vector<XMFLOAT2> l, r;
            for (size_t k = 0; k < poly.size(); k++)
            {
                const XMFLOAT2 A = poly[k], B = poly[(k + 1) % poly.size()];
                const float sa = (A.x - p.x) * d.y - (A.y - p.y) * d.x, sb = (B.x - p.x) * d.y - (B.y - p.y) * d.x;
                (sa >= 0 ? l : r).push_back(A);
                if ((sa >= 0) != (sb >= 0))
                {
                    const float u = sa / (sa - sb); const XMFLOAT2 m(A.x + (B.x - A.x) * u, A.y + (B.y - A.y) * u);
                    l.push_back(m); r.push_back(m);
                }
            }
            if (l.size() >= 3) next.push_back(l);
            if (r.size() >= 3) next.push_back(r);
        }
        polys.swap(next);
    }
    for (auto& poly : polys)
    {
        Piece q; q.pts = poly; q.c = { 0, 0 };
        for (auto& v : poly) { q.c.x += v.x / poly.size(); q.c.y += v.y / poly.size(); }
        const float dx = (q.c.x - W / 2) / (W / 2), dy = (q.c.y - H / 2) / (H / 2);
        q.v = { dx * Rnd(260.0f, 620.0f) + Rnd(-90.0f, 90.0f), dy * Rnd(160.0f, 420.0f) + Rnd(-160.0f, 60.0f) };   // 真ん中から外へ
        q.spin = Rnd(-2.2f, 2.2f);
        q.delay = Rnd(0.0f, 0.10f);
        m_pieces.push_back(q);
    }
}

void ScreenBreakFx::DrawCuts(SpriteRenderer* sr, float t)
{
    auto white = TextureManager::Get("white"); auto trail = TextureManager::Get("fx_trail");
    for (int i = 0; i < (int)m_cuts.size(); i++)
    {
        const float k = (t - i * CUT_STEP) / CUT_RUN;
        if (k <= 0.0f) continue;
        const float head = 0.12f + 0.76f * Clamp01(k);           // 画面の外の分は、すぐ通りすぎる
        const XMFLOAT2 a = m_cuts[i].a, b(a.x + (m_cuts[i].b.x - a.x) * head, a.y + (m_cuts[i].b.y - a.y) * head);
        PileFx::DrawSeg(sr, white, a, b, 5.0f, XMFLOAT4(0, 0, 0, 1));                       // 切り口（黒いすき間）
        const float glow = Clamp01(1.0f - (t - i * CUT_STEP - CUT_RUN) / 0.22f);            // 走った直後だけ光る
        if (trail && glow > 0.0f)
        {
            PileFx::DrawSeg(sr, trail, a, b, 46.0f * glow, XMFLOAT4(0.25f, 0.7f, 1.0f, 0.55f * glow));
            PileFx::DrawSeg(sr, trail, a, b, 13.0f * glow, XMFLOAT4(1, 1, 1, glow));
        }
    }
}

void ScreenBreakFx::DrawFlurry(SpriteRenderer* sr, float sw, float sh)
{
    const float c = m_t - CUT_END - CUT_STOP;
    sr->Begin();
    if (c < 0.0f)                                                 // 元の画面の上に、線だけ
    {
        Black(sr, sw, sh, 0.30f * Smooth(m_t / CUT_END));         // 切られるほど少し暗く
        DrawCuts(sr, m_t);
        const float f = 0.35f * expf(-fabsf(m_t - CUT_END) / 0.035f);   // 最後の一閃の白い光
        if (f > 0.01f) sr->DrawSprite(TextureManager::Get("white"), 0, 0, sw, sh, 0.0f, XMFLOAT4(1, 1, 1, f));
        sr->End();
        return;
    }
    if (!m_split)   // 散らばる瞬間：切り口から光が散る
    {
        m_split = true;
        for (auto& q : m_cuts)
            for (int i = 0; i < 14; i++)
            {
                float k = Rnd(0.3f, 0.7f), a = Rnd(0.0f, 6.28f), v = Rnd(60.0f, 420.0f);
                m_sparks.push_back({ q.a.x + (q.b.x - q.a.x) * k, q.a.y + (q.b.y - q.a.y) * k, cosf(a) * v, sinf(a) * v - 60.0f, Rnd(1.5f, 4.0f), Rnd(0.25f, 0.7f) });
            }
    }
    Black(sr, sw, sh);
    for (auto& q : m_pieces)
    {
        const float u = (std::max)(0.0f, c - q.delay), e = u / CUT_FALL;
        const float dark = 0.70f * (1.0f - Clamp01(e * 0.9f));    // 落ちながら暗く
        const XMFLOAT2 move(q.v.x * u * (1.0f + 1.2f * u), q.v.y * u + 1500.0f * u * u);
        sr->DrawPolygon(m_srv.Get(), q.pts, q.c, move, q.spin * u * u, (0.985f - 0.25f * Clamp01(e)), XMFLOAT4(dark, dark, dark, 1));
    }
    DrawSparks(sr);
    sr->End();
}

// ---- 丸く閉じる：真ん中だけ穴のあいた黒い絵を縮める。絵の外は黒い板で埋める
void ScreenBreakFx::DrawIris(SpriteRenderer* sr, float sw, float sh)
{
    const float u = Clamp01(m_t / I_CLOSE);
    const float R = 1250.0f * powf(1.0f - u, 1.5f);
    sr->Begin();
    if (R < 4.0f) { Black(sr, sw, sh); sr->End(); return; }
    const float s = R / IRIS_HOLE, x = m_center.x - s / 2.0f, y = m_center.y - s / 2.0f;
    auto white = TextureManager::Get("white"); const XMFLOAT4 k(0, 0, 0, 1);
    sr->DrawSprite(TextureManager::Get("fx_iris"), x, y, s, s);
    if (y > 0)      sr->DrawSprite(white, 0, 0, sw, y + 1.0f, 0.0f, k);
    if (y + s < sh) sr->DrawSprite(white, 0, y + s - 1.0f, sw, sh - y - s + 1.0f, 0.0f, k);
    if (x > 0)      sr->DrawSprite(white, 0, 0, x + 1.0f, sh, 0.0f, k);
    if (x + s < sw) sr->DrawSprite(white, x + s - 1.0f, 0, sw - x - s + 1.0f, sh, 0.0f, k);
    sr->End();
}

// ---- 燃える：写した画面を、廃棄と同じ溶けるシェーダーで、center から外へ
void ScreenBreakFx::DrawBurn(SpriteRenderer* sr, Renderer3D* r3d, float sw, float sh)
{
    sr->Begin(); Black(sr, sw, sh); sr->End();
    const FxMaterial* mat = EffectDataBase::GetMaterial("fx_dissolve");
    if (mat)
    {
        DissolveParams dp;
        dp.progress = 0.09f + 0.79f * Smooth(m_t / B_BURN);   // カードが焼けた所から、すぐ穴があく。端まで消えきるのが、ちょうど B_BURN
        dp.edge = 0.10f; dp.bias = 0.0f; dp.seed = 3.0f;
        dp.noiseScale = mat->noiseScale * 1.6f; dp.glow = mat->glow;
        dp.radial = XMFLOAT4(0.62f, m_center.x / sw, m_center.y / sh, sw / sh);
        r3d->DrawDissolveScreen(m_srv.Get(), TextureManager::Get(mat->noise), TextureManager::Get(mat->ramp), dp, 0, 0, sw, sh, XMFLOAT4(1, 1, 1, 1));
    }
    if (m_t < B_BURN && Rnd(0, 1) < 0.75f)   // 火の粉：燃えている輪のあたりから上へ
        for (int i = 0; i < 3; i++)
        {
            float a = Rnd(0.0f, 6.28f), d = Rnd(0.1f, 1.0f) * 760.0f * Smooth(m_t / B_BURN);
            m_sparks.push_back({ m_center.x + cosf(a) * d, m_center.y + sinf(a) * d * 0.7f, Rnd(-40, 40), Rnd(-330, -160), Rnd(1.5f, 4.0f), Rnd(0.5f, 1.1f) });
        }
    sr->Begin(); DrawSparks(sr); sr->End();
}

// ---- なぎ払う：主人公が大きく横切り、通った後が黒くなる
void ScreenBreakFx::DrawDash(SpriteRenderer* sr, float sw, float sh)
{
    const float u = Clamp01(m_t / D_CROSS), X = -320.0f + (sw + 1000.0f) * u * u * (1.6f - 0.6f * u);
    auto white = TextureManager::Get("white");
    sr->Begin();
    sr->DrawSprite(m_srv.Get(), 0, 0, sw, sh);
    const float TILT = 0.16f, ch = cosf(TILT), sn = sinf(TILT);   // 境目の傾き
    auto wall = [&](float left, float right, const XMFLOAT4& c) {   // 右の縁の真ん中が (right, 画面の真ん中) を通る板
        const float w = right - left, h = sh + 2200.0f;
        sr->DrawSprite(white, right - w / 2 * ch - w / 2, sh / 2 - w / 2 * sn - h / 2, w, h, TILT, c);
    };
    wall(X - 3000.0f, X, XMFLOAT4(0, 0, 0, 1));
    for (int k = 0; k < 10; k++) wall(X - 34.0f * (k + 1), X - 34.0f * k, XMFLOAT4(0.78f, 0.55f, 1.0f, 0.75f * (1.0f - k / 10.0f)));   // 境目の光
    wall(X - 7.0f, X + 4.0f, XMFLOAT4(1, 1, 1, 1));
    if (auto tex = TextureManager::Get("player_side_attack"))
    {
        const float S = 640.0f; const XMFLOAT4 uv(2 * 0.25f, 2 * 0.25f, 0.25f, 0.25f);   // 振り切ったコマ
        for (int n = 6; n >= 0; n--)
            sr->DrawSprite(tex, X - S * 0.62f - n * 52.0f, sh / 2 - S * 0.46f, S, S, 0.0f, XMFLOAT4(1, 1, 1, n ? 0.09f * (7 - n) : 1.0f), uv);
    }
    sr->End();
}

void ScreenBreakFx::DrawSparks(SpriteRenderer* sr)
{
    auto tex = TextureManager::Get("particle");
    const XMFLOAT4 col = (m_kind == Kind::Burn) ? XMFLOAT4(1.0f, 0.6f, 0.2f, 1.0f) : XMFLOAT4(0.85f, 0.97f, 1.0f, 1.0f);
    for (auto& s : m_sparks) { float r = s.r * (std::min)(1.0f, s.life * 3.0f); sr->DrawSprite(tex, s.x - r, s.y - r, r * 2, r * 2, 0.0f, col); }
}
