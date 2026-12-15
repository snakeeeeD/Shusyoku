// 前の文字の描き方（Direct2D ＋ DirectWrite）。D3D11 版だけ。GL 版は下の「何もしない」方
#include "DWriteText.h"
#include "TextRenderer.h"   // TextSpan・TextSize・Warm

#ifndef GFX_GL
#include "RenderConfig.h"
#include "PerfStats.h"
#include "Gfx_D3D11.h"      // 画面（スワップチェーン）・絵の中身。Direct2D の描き先を作る
#include <Windows.h>
#include <d3d11.h>
#include <d2d1.h>
#include <dwrite.h>
#include <dwrite_3.h>
#include <wrl/client.h>
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")

using Microsoft::WRL::ComPtr;

namespace
{
    // 自前の色 → Direct2D の色
    D2D1_COLOR_F D2(const Rgba& c) { return D2D1::ColorF(c.r, c.g, c.b, c.a); }

    // 画面の描き先と同じ設定
    D2D1_RENDER_TARGET_PROPERTIES TargetProps()
    {
        return D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    }
}

struct DWriteText::Impl
{
    ComPtr<ID2D1Factory>        factory;
    ComPtr<ID2D1RenderTarget>   target;         // 今の描き先
    ComPtr<ID2D1RenderTarget>   screen;         // 画面（SetTarget(nullptr) で戻る先）
    ComPtr<ID2D1RenderTarget>   texTarget;      // 絵の描き先（最後に使った絵の分だけ持つ）
    ID3D11Texture2D*            texNative = nullptr;   // texTarget を作った絵（texTarget が掴んでいるので、別の絵が同じ番地になることはない）
    ComPtr<IDWriteFactory>      dwrite;
    ComPtr<ID2D1SolidColorBrush> brush;
    ComPtr<ID2D1SolidColorBrush> outlineBrush;   // 縁取り用
    ComPtr<IDWriteFontCollection1> fonts;        // 同梱フォント（読めなければ空）
    D2D1::Matrix3x2F stretch = D2D1::Matrix3x2F::Identity();   // 伸び縮み
    bool begun = false;                          // この Begin から End までで BeginDraw をしたか

    // 描き先でブラシを作り直す（ブラシは描き先ごと）
    void MakeBrushes()
    {
        brush.Reset(); outlineBrush.Reset();
        target->CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::White), brush.GetAddressOf());
        target->CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::Black), outlineBrush.GetAddressOf());
    }

    // Direct2D で描く最初の1回だけ BeginDraw。1つも描かなければ、End で EndDraw（送り出して待つ）ごと省ける
    void BeginD2D()
    {
        if (begun) return;
        target->BeginDraw();
        begun = true;
    }

    // 同梱フォントを登録する（Windows 10 以降の FontSet）。失敗したら Arial のまま
    bool LoadFonts()
    {
        ComPtr<IDWriteFactory5> f5;
        if (FAILED(dwrite.As(&f5))) return false;
        ComPtr<IDWriteFontSetBuilder1> builder;
        if (FAILED(f5->CreateFontSetBuilder(builder.GetAddressOf()))) return false;
        const wchar_t* files[] = { L"Assets/Font/NotoSerifJP-Bold.ttf", L"Assets/Font/MPLUS1p-Bold.ttf" };
        for (auto f : files)
        {
            wchar_t full[MAX_PATH];
            if (!GetFullPathNameW(f, MAX_PATH, full, nullptr)) return false;
            ComPtr<IDWriteFontFile> file;
            if (FAILED(f5->CreateFontFileReference(full, nullptr, file.GetAddressOf()))) return false;
            if (FAILED(builder->AddFontFile(file.Get()))) return false;
        }
        ComPtr<IDWriteFontSet> set;
        if (FAILED(builder->CreateFontSet(set.GetAddressOf()))) return false;
        ComPtr<IDWriteFontCollection1> col;
        if (FAILED(f5->CreateFontCollectionFromFontSet(set.Get(), col.GetAddressOf()))) return false;
        UINT32 idx; BOOL found = FALSE;
        col->FindFamilyName(L"M PLUS 1p", &idx, &found);   // 名前が合わなければ使わない（別フォントに化けるのを防ぐ）
        if (!found) return false;
        fonts = col;
        return true;
    }

    // 書式（フォント・大きさ・揃え）を作る
    ComPtr<IDWriteTextFormat> MakeFormat(float size, bool centerH, bool centerV, FontRole role)
    {
        ComPtr<IDWriteTextFormat> format;
        const wchar_t* family = !fonts ? L"Arial"
            : (role == FontRole::Heading ? L"Noto Serif JP" : L"M PLUS 1p");
        dwrite->CreateTextFormat(family, fonts.Get(),
            fonts ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
            size, L"ja-JP", format.GetAddressOf());
        if (format)
        {
            if (centerH) format->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);              // 各行を枠の横中央に
            if (centerV) format->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);    // 枠の縦中央に
        }
        return format;
    }

    // 共通の描画：レイアウトを1回だけ作り、縁取り（8方向）→本体の順に描く
    void DrawLayout(const wchar_t* text, IDWriteTextFormat* format, const D2D1_RECT_F& rect,
        ID2D1Brush* fill, ID2D1Brush* outline, float thickness,
        float rotation, float pivotX, float pivotY, const std::vector<TextSpan>* spans)
    {
        if (!text || !format) return;
        BeginD2D();
        ComPtr<IDWriteTextLayout> layout;
        if (FAILED(dwrite->CreateTextLayout(text, (UINT32)wcslen(text), format,
            rect.right - rect.left, rect.bottom - rect.top, layout.GetAddressOf()))) return;

        float sx = (float)g_renderWidth / (float)LOGICAL_WIDTH;
        float sy = (float)g_renderHeight / (float)LOGICAL_HEIGHT;
        D2D1::Matrix3x2F xf = stretch * D2D1::Matrix3x2F::Scale(sx, sy);   // 論理座標 → 実解像度
        if (rotation != 0.0f)
            xf = D2D1::Matrix3x2F::Rotation(rotation * 180.0f / 3.14159f, D2D1::Point2F(pivotX, pivotY)) * xf;   // 論理で回転→拡大
        target->SetTransform(xf);

        if (outline && thickness > 0.0f)
            for (int dx = -1; dx <= 1; dx++)
                for (int dy = -1; dy <= 1; dy++)
                    if (dx || dy)
                        target->DrawTextLayout(
                            D2D1::Point2F(rect.left + dx * thickness, rect.top + dy * thickness), layout.Get(), outline);

        // 縁取りを描いた後で範囲の色を付ける（先に付けると縁取りまで色が付く）
        std::vector<ComPtr<ID2D1SolidColorBrush>> spanBrushes;
        if (spans)
            for (auto& s : *spans)
            {
                ComPtr<ID2D1SolidColorBrush> b;
                target->CreateSolidColorBrush(D2(TextRenderer::Warm(s.color)), b.GetAddressOf());
                if (!b) continue;
                layout->SetDrawingEffect(b.Get(), DWRITE_TEXT_RANGE{ s.start, s.length });
                spanBrushes.push_back(b);
            }
        target->DrawTextLayout(D2D1::Point2F(rect.left, rect.top), layout.Get(), fill);

        target->SetTransform(D2D1::Matrix3x2F::Identity());
    }
};

bool DWriteText::Supported() { return true; }

DWriteText::DWriteText() : m(std::make_unique<Impl>()) {}
DWriteText::~DWriteText() = default;

bool DWriteText::Init()
{
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, m->factory.GetAddressOf()))) return false;

    ComPtr<IDXGISurface> dxgiSurface;
    if (FAILED(Gfx::NativeSwapChain()->GetBuffer(0, IID_PPV_ARGS(dxgiSurface.GetAddressOf())))) return false;
    const D2D1_RENDER_TARGET_PROPERTIES props = TargetProps();
    if (FAILED(m->factory->CreateDxgiSurfaceRenderTarget(dxgiSurface.Get(), &props, m->target.GetAddressOf()))) return false;
    m->screen = m->target;

    // DirectWriteファクトリ作成
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
        reinterpret_cast<IUnknown**>(m->dwrite.GetAddressOf())))) return false;

    m->LoadFonts();
    m->MakeBrushes();
    return m->brush && m->outlineBrush;
}

void DWriteText::Begin()
{
    m->begun = false;   // BeginDraw は Direct2D で描く時まで待つ（BeginD2D）
}

void DWriteText::End()
{
    if (!m->begun) return;
    PerfStats::TextEndDrawBegin();
    m->target->EndDraw();
    PerfStats::TextEndDrawEnd();   // EndDraw（Direct2D が GPU へ送り出して待つ）だけの時間
    m->begun = false;
}

void DWriteText::SetTarget(TextureRef target)
{
    if (m->begun) { m->target->EndDraw(); m->begun = false; }   // 描いている途中で切り替えたら、前の描き先を閉じる
    if (!target)
        m->target = m->screen;
    else
    {
        ID3D11Texture2D* native = Gfx::NativeTexture(target);
        if (native != m->texNative)   // 別の絵（作り直された絵も）：描き先を作り直す
        {
            m->texTarget.Reset();
            m->texNative = nullptr;
            ComPtr<IDXGISurface> surface;
            const D2D1_RENDER_TARGET_PROPERTIES props = TargetProps();
            if (native && SUCCEEDED(native->QueryInterface(IID_PPV_ARGS(surface.GetAddressOf())))
                && SUCCEEDED(m->factory->CreateDxgiSurfaceRenderTarget(surface.Get(), &props, m->texTarget.GetAddressOf())))
                m->texNative = native;
        }
        m->target = m->texTarget ? m->texTarget : m->screen;   // 作れなければ画面に（めったに無い。DirectWrite で見比べる時だけ使う）
    }
    m->MakeBrushes();
}

void DWriteText::SetStretch(float cx, float cy, float sx, float sy) { m->stretch = D2D1::Matrix3x2F::Scale(sx, sy, D2D1::Point2F(cx, cy)); }
void DWriteText::ClearStretch() { m->stretch = D2D1::Matrix3x2F::Identity(); }

TextSize DWriteText::Measure(const wchar_t* text, float size, FontRole role, float maxWidth)
{
    auto format = m->MakeFormat(size, false, false, role);
    ComPtr<IDWriteTextLayout> layout;
    if (!text || !format || FAILED(m->dwrite->CreateTextLayout(text, (UINT32)wcslen(text), format.Get(),
        maxWidth, 4000.0f, layout.GetAddressOf()))) return TextSize{};
    DWRITE_TEXT_METRICS tm; layout->GetMetrics(&tm);
    return TextSize{ tm.widthIncludingTrailingWhitespace, tm.height };
}

int DWriteText::HitTest(const wchar_t* text, float size, FontRole role, float width, float px, float py)
{
    auto format = m->MakeFormat(size, false, false, role);
    ComPtr<IDWriteTextLayout> layout;
    if (!text || !format || FAILED(m->dwrite->CreateTextLayout(text, (UINT32)wcslen(text), format.Get(),
        width, 4000.0f, layout.GetAddressOf()))) return -1;
    BOOL trailing = FALSE, inside = FALSE;
    DWRITE_HIT_TEST_METRICS hm;
    layout->HitTestPoint(px, py, &trailing, &inside, &hm);
    return inside ? (int)hm.textPosition : -1;
}

void DWriteText::Draw(const wchar_t* text, const Box& box, float size, Rgba fill, Rgba outline, float thickness,
    float rotation, float pivotX, float pivotY, const std::vector<TextSpan>* spans)
{
    auto format = m->MakeFormat(size, box.centerH, box.centerV, box.role);
    m->brush->SetColor(D2(fill));
    m->outlineBrush->SetColor(D2(outline));
    m->DrawLayout(text, format.Get(), D2D1::RectF(box.left, box.top, box.right, box.bottom),
        m->brush.Get(), m->outlineBrush.Get(), thickness, rotation, pivotX, pivotY, spans);
}

void DWriteText::DrawGradientV(const wchar_t* text, float x, float y, float size, FontRole role,
    Rgba fill, Rgba outline, float thickness, float aTop, float aBot)
{
    auto makeGrad = [&](Rgba c, ComPtr<ID2D1LinearGradientBrush>& out) -> bool {
        D2D1_GRADIENT_STOP stops[2] = {
            { 0.0f, D2D1::ColorF(c.r, c.g, c.b, c.a * aTop) },
            { 1.0f, D2D1::ColorF(c.r, c.g, c.b, c.a * aBot) } };
        ComPtr<ID2D1GradientStopCollection> coll;
        if (FAILED(m->target->CreateGradientStopCollection(stops, 2, coll.GetAddressOf()))) return false;
        D2D1_LINEAR_GRADIENT_BRUSH_PROPERTIES gp = { D2D1::Point2F(x, y), D2D1::Point2F(x, y + size) };
        return SUCCEEDED(m->target->CreateLinearGradientBrush(gp, coll.Get(), out.GetAddressOf()));
        };
    ComPtr<ID2D1LinearGradientBrush> fillBrush, edge;
    if (!makeGrad(fill, fillBrush)) return;
    if (thickness > 0.0f && !makeGrad(outline, edge)) thickness = 0.0f;
    m->DrawLayout(text, m->MakeFormat(size, false, false, role).Get(), D2D1::RectF(x, y, x + 500.0f, y + 200.0f),
        fillBrush.Get(), edge.Get(), thickness, 0.0f, 0.0f, 0.0f, nullptr);
}

#else   // ---------------- GL 版：DirectWrite は無い（何もしない）

struct DWriteText::Impl {};
bool DWriteText::Supported() { return false; }
DWriteText::DWriteText() {}
DWriteText::~DWriteText() = default;
bool DWriteText::Init() { return false; }
void DWriteText::Begin() {}
void DWriteText::End() {}
void DWriteText::SetTarget(TextureRef) {}
void DWriteText::SetStretch(float, float, float, float) {}
void DWriteText::ClearStretch() {}
TextSize DWriteText::Measure(const wchar_t*, float, FontRole, float) { return TextSize{}; }
int DWriteText::HitTest(const wchar_t*, float, FontRole, float, float, float) { return -1; }
void DWriteText::Draw(const wchar_t*, const Box&, float, Rgba, Rgba, float, float, float, float, const std::vector<TextSpan>*) {}
void DWriteText::DrawGradientV(const wchar_t*, float, float, float, FontRole, Rgba, Rgba, float, float, float) {}

#endif
