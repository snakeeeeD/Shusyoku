#pragma once
#include "Gpu.h"   // GPU の窓口
#include <memory>
#include <vector>
#include <cstdint>
#include "FontRole.h"   // 本文＝M PLUS 1p、見出し＝Noto Serif JP（文字のアトラスと共通）
#include "SdfText.h"
#include "Rgba.h"       // 文字の色（自前の型）

class DWriteText;   // 前の描き方（DirectWrite。D3D11 版だけ。F4 で見比べる用）

// 文の一部だけ色を変える範囲（用語のハイライトなど）
struct TextSpan { uint32_t start = 0, length = 0; Rgba color; };
struct TextSize { float width = 0.0f, height = 0.0f; };   // 文字の大きさ（Measure の結果）

// 文字を描く。ふだんは SDF（SdfText）。D3D11 版だけ、F4 で前の描き方（DirectWrite）にも切り替えられる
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

    bool Init(const Gpu& gpu);
    void Shutdown();

    // テキスト描画（名前を DrawText にすると、Windows の決まり事で DrawTextW に置き換わってしまうので DrawString）
    void DrawString(const wchar_t* text,
        float x, float y,
        float size = 24.0f,
        Rgba color = Rgba(Rgba::White),
        float rotation = 0.0f, float pivotX = 0.0f, float pivotY = 0.0f);

    // 縦方向グラデーション（上端α aTop → 下端α aBot）
    void DrawTextGradientV(const wchar_t* text, float x, float y, float size,
        Rgba color, float aTop, float aBot);

    void DrawOutlinedText(const wchar_t* text,
        float x, float y, float size,
        Rgba color,
        Rgba outline = Rgba(Rgba::Black),
        float thickness = 2.0f,
        float rotation = 0.0f, float pivotX = 0.0f, float pivotY = 0.0f,   // 手札の傾き用
        const std::vector<TextSpan>* spans = nullptr);                      // この範囲だけ色を変える（カードの上がった数字など）

    // 縁取り＋各行を横の中央に（カードの説明文）。centerX を中心に幅 width の枠で。手札の傾き（回転）と色の範囲も使える
    void DrawOutlinedTextCenterH(const wchar_t* text, float centerX, float y, float width, float size,
        Rgba color, Rgba outline, float thickness,
        float rotation, float pivotX, float pivotY, const std::vector<TextSpan>* spans = nullptr);

    // 中央揃え：centerX を中心に幅 width の枠で描く（はみ出す行は折り返し、各行が中央に揃う）
    // height > 0 なら、y~y+height の縦の中央にも揃える
    void DrawTextCentered(const wchar_t* text, float centerX, float y, float width,
        float size = 24.0f, Rgba color = Rgba(Rgba::White), float height = 0.0f);

    // 縁取り＋中央揃え（バナーの文字など）
    void DrawOutlinedTextCentered(const wchar_t* text, float centerX, float y, float width, float height,
        float size, Rgba color,
        Rgba outline = Rgba(Rgba::Black), float thickness = 2.0f);

    // 四角（ボタン・バナー・窓）の真ん中に置く。UiWindow::Button などに渡したのと同じ x, y, w, h を渡せばよい
    void DrawTextInRect(const wchar_t* text, float x, float y, float w, float h,
        float size = 24.0f, Rgba color = Rgba(Rgba::White))
    {
        DrawTextCentered(text, x + w / 2.0f, y, w, size, color, h);
    }
    void DrawOutlinedTextInRect(const wchar_t* text, float x, float y, float w, float h,
        float size, Rgba color,
        Rgba outline = Rgba(Rgba::Black), float thickness = 2.0f)
    {
        DrawOutlinedTextCentered(text, x + w / 2.0f, y, w, h, size, color, outline, thickness);
    }

    // 描いた時の大きさ（論理座標）。位置を手で合わせず、これで中央に置く
    TextSize Measure(const wchar_t* text, float size, FontRole role = FontRole::Body, float maxWidth = 4000.0f);

    // 左揃えで折り返し、spans の範囲だけ色を変えて描く（用語のハイライト）
    void DrawTextSpans(const wchar_t* text, float x, float y, float width, float size,
        Rgba color, const std::vector<TextSpan>& spans);
    // DrawTextSpans と同じ置き方で、(mx, my) にある範囲の番号を返す（無ければ -1）
    int HitTestSpans(const wchar_t* text, float x, float y, float width, float size,
        const std::vector<TextSpan>& spans, float mx, float my);

    // 左揃えで幅 width に折り返して描く（説明文など）
    void DrawTextBox(const wchar_t* text, float x, float y, float width, float size,
        Rgba color = Rgba(Rgba::White));

    // 縁取りの自動付与（既定ON）。付けたくない画面だけ一時的にOFFにする
    void SetAutoOutline(bool on) { m_autoOutline = on; }

    // ここから ClearStretch まで、(cx, cy) を中心に縦横別に伸び縮みさせて描く（SpriteRenderer と同じ）
    void SetStretch(float cx, float cy, float sx, float sy);
    void ClearStretch();

    // F4：文字の描き方を切り替える（DirectWrite → SDF → SDF に色を付けて目印 → …。新旧の見比べ用）
    //   切り替えは全部の TextRenderer で共通（場面ごとに別の TextRenderer があるため）
    //   DirectWrite が無い時（GL 版）は SDF と目印の2つだけ
    void ToggleSdf();
    bool UsingSdf() const { return m_sdfReady && s_sdfMode != 0; }
    const wchar_t* SdfModeName() const { return !UsingSdf() ? L"DirectWrite" : (s_sdfMode == 1 ? L"SDF" : L"SDF（水色＝SDF で描いた字）"); }

    void Begin();
    void End();

    // 描き先を切り替える（描き先にできる絵。nullptr で画面に戻す）。カードを1枚の絵にまとめる時など
    void SetTarget(TextureRef target);

    static Rgba Warm(Rgba c);       // 真っ白は少し温かい白に（DirectWrite の方でも使う）

private:
    void AutoOutline(const Rgba& color, float size, Rgba& outline, float& thickness) const;
    void AddSdf(const wchar_t* text, float x, float y, float size, Rgba color,
        Rgba outline, float thickness, SdfText::Style s, const std::vector<TextSpan>* spans, bool warm = true);

    bool m_autoOutline = true;
    FontRole m_role = FontRole::Body;

    std::unique_ptr<DWriteText> m_dw;                // 前の描き方（DirectWrite）。GL 版・作れなかった時は空
    std::shared_ptr<SdfText> m_sdf;                  // 新しい描き方（SDF）。全部の TextRenderer で1つを使い回す
    bool m_sdfReady = false;                         // 準備できたか（失敗したら DirectWrite のまま）
    static inline int s_sdfMode = 1;                 // 0=DirectWrite / 1=SDF / 2=SDF＋目印の色（F4。全部で共通。最初から SDF）
    TextureRef m_sdfTarget = nullptr;                // SDF の描き先（nullptr＝画面）
    DirectX::XMFLOAT4 m_sdfStretch = { 0, 0, 1, 1 }; // 伸び縮み（SDF 用。中心x, 中心y, 横, 縦）
    std::vector<SdfText::Span> m_sdfSpans;           // 色の範囲（SDF 用に作り直す。使い回す）
};
