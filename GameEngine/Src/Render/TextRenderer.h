#pragma once
#include <d3d11.h>
#include <d2d1.h>
#include <dwrite.h>
#include <dwrite_3.h>
#include <wrl/client.h>
#include <memory>
#include <vector>
#include "FontRole.h"   // 本文＝M PLUS 1p、見出し＝Noto Serif JP（文字のアトラスと共通）
#include "SdfText.h"
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")

using Microsoft::WRL::ComPtr;

// 文の一部だけ色を変える範囲（用語のハイライトなど）
struct TextSpan { UINT32 start = 0, length = 0; D2D1_COLOR_F color; };

class TextRenderer
{
public:
    // この範囲だけフォントの種類を変える（カード名など）
    struct RoleScope
    {
        TextRenderer& tr; FontRole prev;
        RoleScope(TextRenderer& t, FontRole r) : tr(t), prev(t.m_role) { t.m_role = r; }
        ~RoleScope() { tr.m_role = prev; }
    };

    TextRenderer();
    ~TextRenderer();

    bool Init(ID3D11Device* device, ID3D11DeviceContext* context,
        IDXGISwapChain* swapChain);
    void Shutdown();

    // テキスト描画
    void DrawText(const wchar_t* text,
        float x, float y,
        float size = 24.0f,
        D2D1_COLOR_F color = D2D1::ColorF(D2D1::ColorF::White),
        float rotation = 0.0f, float pivotX = 0.0f, float pivotY = 0.0f);

    // 縦方向グラデーション（上端α aTop → 下端α aBot）
    void DrawTextGradientV(const wchar_t* text, float x, float y, float size,
        D2D1_COLOR_F color, float aTop, float aBot);

    void DrawOutlinedText(const wchar_t* text,
        float x, float y, float size,
        D2D1_COLOR_F color,
        D2D1_COLOR_F outline = D2D1::ColorF(D2D1::ColorF::Black),
        float thickness = 2.0f,
        float rotation = 0.0f, float pivotX = 0.0f, float pivotY = 0.0f,   // 手札の傾き用
        const std::vector<TextSpan>* spans = nullptr);                      // この範囲だけ色を変える（カードの上がった数字など）

    // 縁取り＋各行を横の中央に（カードの説明文）。centerX を中心に幅 width の枠で。手札の傾き（回転）と色の範囲も使える
    void DrawOutlinedTextCenterH(const wchar_t* text, float centerX, float y, float width, float size,
        D2D1_COLOR_F color, D2D1_COLOR_F outline, float thickness,
        float rotation, float pivotX, float pivotY, const std::vector<TextSpan>* spans = nullptr);

    // 中央揃え：centerX を中心に幅 width の枠で描く（はみ出す行は折り返し、各行が中央に揃う）
    // height > 0 なら、y~y+height の縦の中央にも揃える
    void DrawTextCentered(const wchar_t* text, float centerX, float y, float width,
        float size = 24.0f, D2D1_COLOR_F color = D2D1::ColorF(D2D1::ColorF::White), float height = 0.0f);

    // 縁取り＋中央揃え（バナーの文字など）
    void DrawOutlinedTextCentered(const wchar_t* text, float centerX, float y, float width, float height,
        float size, D2D1_COLOR_F color,
        D2D1_COLOR_F outline = D2D1::ColorF(D2D1::ColorF::Black), float thickness = 2.0f);

    // 四角（ボタン・バナー・窓）の真ん中に置く。UiWindow::Button などに渡したのと同じ x, y, w, h を渡せばよい
    void DrawTextInRect(const wchar_t* text, float x, float y, float w, float h,
        float size = 24.0f, D2D1_COLOR_F color = D2D1::ColorF(D2D1::ColorF::White))
    {
        DrawTextCentered(text, x + w / 2.0f, y, w, size, color, h);
    }
    void DrawOutlinedTextInRect(const wchar_t* text, float x, float y, float w, float h,
        float size, D2D1_COLOR_F color,
        D2D1_COLOR_F outline = D2D1::ColorF(D2D1::ColorF::Black), float thickness = 2.0f)
    {
        DrawOutlinedTextCentered(text, x + w / 2.0f, y, w, h, size, color, outline, thickness);
    }

    // 描いた時の大きさ（論理座標）。位置を手で合わせず、これで中央に置く
    D2D1_SIZE_F Measure(const wchar_t* text, float size, FontRole role = FontRole::Body, float maxWidth = 4000.0f);

    // 左揃えで折り返し、spans の範囲だけ色を変えて描く（用語のハイライト）
    void DrawTextSpans(const wchar_t* text, float x, float y, float width, float size,
        D2D1_COLOR_F color, const std::vector<TextSpan>& spans);
    // DrawTextSpans と同じ置き方で、(mx, my) にある範囲の番号を返す（無ければ -1）
    int HitTestSpans(const wchar_t* text, float x, float y, float width, float size,
        const std::vector<TextSpan>& spans, float mx, float my);

    // 左揃えで幅 width に折り返して描く（説明文など）
    void DrawTextBox(const wchar_t* text, float x, float y, float width, float size,
        D2D1_COLOR_F color = D2D1::ColorF(D2D1::ColorF::White));

    // 縁取りの自動付与（既定ON）。付けたくない画面だけ一時的にOFFにする
    void SetAutoOutline(bool on) { m_autoOutline = on; }

    // ここから ClearStretch まで、(cx, cy) を中心に縦横別に伸び縮みさせて描く（SpriteRenderer と同じ）
    void SetStretch(float cx, float cy, float sx, float sy) { m_stretch = D2D1::Matrix3x2F::Scale(sx, sy, D2D1::Point2F(cx, cy)); m_sdfStretch = { cx, cy, sx, sy }; }
    void ClearStretch() { m_stretch = D2D1::Matrix3x2F::Identity(); m_sdfStretch = { 0, 0, 1, 1 }; }

    // F4：文字の描き方を切り替える（DirectWrite → SDF → SDF に色を付けて目印 → …。新旧の見比べ用）
    //   切り替えは全部の TextRenderer で共通（場面ごとに別の TextRenderer があるため）
    void ToggleSdf() { s_sdfMode = m_sdfReady ? (s_sdfMode + 1) % 3 : 0; }
    bool UsingSdf() const { return m_sdfReady && s_sdfMode != 0; }
    const wchar_t* SdfModeName() const { return !UsingSdf() ? L"DirectWrite" : (s_sdfMode == 1 ? L"SDF" : L"SDF（水色＝SDF で描いた字）"); }

    void Begin();
    void End();

    // 別の絵（テクスチャ）に文字を描くための描き先を作る（カードを1枚の絵にまとめるときなど）
    ComPtr<ID2D1RenderTarget> CreateTextureTarget(ID3D11Texture2D* texture);
    // 描き先を切り替える（nullptr で画面に戻す）。ブラシは描き先ごとに作り直す
    //   rtv：同じ絵の D3D の描き先。渡せば SDF の字もその絵に描く（渡さなければ DirectWrite で描く）
    void SetTarget(ID2D1RenderTarget* target, ID3D11RenderTargetView* rtv = nullptr);

private:
    ComPtr<IDWriteTextFormat> MakeFormat(float size, bool centerH, bool centerV, FontRole role);
    bool LoadFonts();                               // Assets/Font のフォントを登録（無ければ Arial のまま）
    static D2D1_COLOR_F Warm(D2D1_COLOR_F c);       // 真っ白は少し温かい白に
    void AutoOutline(const D2D1_COLOR_F& color, float size, D2D1_COLOR_F& outline, float& thickness) const;
    void DrawLayout(const wchar_t* text, IDWriteTextFormat* format, const D2D1_RECT_F& rect,
        ID2D1Brush* fill, ID2D1Brush* outline, float thickness,
        float rotation, float pivotX, float pivotY, const std::vector<TextSpan>* spans = nullptr);
    bool ToSdf() const { return UsingSdf() && (m_d2dRenderTarget == m_screenTarget || m_sdfTarget); }   // SDF で描けるか（絵に描く時は D3D の描き先があれば）
    void AddSdf(const wchar_t* text, float x, float y, float size, D2D1_COLOR_F color,
        D2D1_COLOR_F outline, float thickness, SdfText::Style s, const std::vector<TextSpan>* spans, bool warm = true);
    void BeginD2D();                                // Direct2D で描く最初の1回だけ BeginDraw する

    ComPtr<ID2D1Factory>        m_d2dFactory;
    ComPtr<ID2D1RenderTarget>   m_d2dRenderTarget;   // 今の描き先
    ComPtr<ID2D1RenderTarget>   m_screenTarget;      // 画面（SetTarget(nullptr) で戻る先）
    ComPtr<IDWriteFactory>      m_dwriteFactory;
    ComPtr<IDWriteTextFormat>   m_textFormat;
    ComPtr<ID2D1SolidColorBrush> m_brush;
    ComPtr<ID2D1SolidColorBrush> m_outlineBrush;   // 縁取り用
    bool m_autoOutline = true;
    D2D1::Matrix3x2F m_stretch = D2D1::Matrix3x2F::Identity();   // 伸び縮み
    ComPtr<IDWriteFontCollection1> m_fonts;          // 同梱フォント（読めなければ空）
    FontRole m_role = FontRole::Body;

    std::shared_ptr<SdfText> m_sdf;                  // 新しい描き方（SDF）。全部の TextRenderer で1つを使い回す
    bool m_sdfReady = false;                         // 準備できたか（失敗したら DirectWrite のまま）
    static inline int s_sdfMode = 1;                 // 0=DirectWrite / 1=SDF / 2=SDF＋目印の色（F4。全部で共通。最初から SDF）
    ComPtr<ID3D11RenderTargetView> m_sdfTarget;      // SDF の描き先（nullptr＝画面）
    DirectX::XMFLOAT4 m_sdfStretch = { 0, 0, 1, 1 }; // 伸び縮み（SDF 用。中心x, 中心y, 横, 縦）
    std::vector<SdfText::Span> m_sdfSpans;           // 色の範囲（SDF 用に作り直す。使い回す）
    bool m_d2dBegun = false;                         // この Begin～End で Direct2D の BeginDraw をしたか
};