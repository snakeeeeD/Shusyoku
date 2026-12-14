#pragma once
#include <d3d11.h>
#include <DirectXMath.h>
#include <wrl/client.h>
#include <vector>
#include "GlyphAtlas.h"
#include "TextLayout.h"

// SDF の文字をまとめて描く（D3D11 の部分）
//   ・Begin〜End の間に足した文字を、Flush で1回の描画呼び出しで描く
//   ・形はシェーダーで決める：ふちからの距離で、本体・縁取り・太さ補正を1回で塗る
//     （今の DirectWrite は縁取りのために同じ文字を9回描いている）
//   ・並べ方（折り返し・禁則・揃え）は TextLayout。測る（Measure）・クリックの判定（HitTest）も同じ並べ方を使う
//   ・描き先はふだんは画面（Direct2D と同じ。オフスクリーンに描いている途中で呼ばれても画面に描く）。
//     カードを1枚の絵にまとめる時だけ、その絵を描き先に渡す
class SdfText
{
public:
    // 文の一部だけ色を変える範囲（何文字目から何文字）
    struct Span { uint32_t start = 0, length = 0; DirectX::XMFLOAT4 color = { 1, 1, 1, 1 }; };

    struct Style
    {
        DirectX::XMFLOAT4 fill    = { 1, 1, 1, 1 };
        DirectX::XMFLOAT4 outline = { 0, 0, 0, 0 };
        float outlineWidth = 0.0f;          // 縁取りの太さ（論理px）。0 なら付けない
        FontRole role = FontRole::Body;
        float boxWidth = 500.0f;            // 枠の幅。これを超えたら折り返す（DrawOutlinedText は 500）
        float boxHeight = 0.0f;             // 枠の高さ（縦の中央揃えに使う）
        bool centerH = false;               // 各行を枠の横の中央に
        bool centerV = false;               // 文全体を枠の縦の中央に
        const std::vector<Span>* spans = nullptr;               // この範囲だけ本体の色を変える
        float alphaTop = 1.0f, alphaBot = 1.0f;                 // 上下のグラデーション（gradY0 → gradY1 で濃さが変わる）
        float gradY0 = 0.0f, gradY1 = 0.0f;                     //   gradY1 > gradY0 の時だけ
        float rotation = 0.0f, pivotX = 0.0f, pivotY = 0.0f;    // 手札の傾き（ラジアン、回す中心）
        DirectX::XMFLOAT4 stretch = { 0, 0, 1, 1 };             // 伸び縮み（中心x, 中心y, 横, 縦）
    };

    bool Init(ID3D11Device* device, ID3D11DeviceContext* context);
    void AddText(const wchar_t* text, float x, float y, float size, const Style& style);   // 並べてためる（まだ描かない）
    void Flush(ID3D11RenderTargetView* target = nullptr);   // ためた文字を描く（nullptr なら画面へ）

    // 描いた時の大きさ（幅は行末の空白も含む。DirectWrite の Measure と同じ）
    DirectX::XMFLOAT2 Measure(const wchar_t* text, float size, FontRole role, float maxWidth);
    // 左揃えで幅 width に並べた時、(mx, my)（文の左上から）にある字が文の何文字目か。無ければ -1
    int HitTest(const wchar_t* text, float size, FontRole role, float width, float mx, float my);

private:
    struct Vertex
    {
        DirectX::XMFLOAT2 pos;       // 論理座標
        DirectX::XMFLOAT2 uv;        // アトラスの位置
        DirectX::XMFLOAT4 fill;
        DirectX::XMFLOAT4 outline;
        float outlinePx;             // 縁取りの太さ（基準px）
    };
    static constexpr int MAX_QUADS = 8192;   // 1回で描ける字の数（超えたら分けて描く）

    void PushQuad(const Glyph& g, float penX, float baseline, float k, const Style& s,
        const DirectX::XMFLOAT4& fill, float outlinePx);
    void UploadAtlas();
    void Draw(ID3D11RenderTargetView* target);

    ID3D11Device* m_device = nullptr;
    ID3D11DeviceContext* m_context = nullptr;
    GlyphAtlas m_atlas;
    TextLayout m_layout;                     // 並べ方（使い回して、毎回の確保を減らす）
    std::vector<Vertex> m_verts;
    bool m_ready = false;

    Microsoft::WRL::ComPtr<ID3D11VertexShader> m_vs;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_ps;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_layoutIA;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_vb, m_ib, m_cb;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_atlasTex;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_atlasSrv;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> m_sampler;
    Microsoft::WRL::ComPtr<ID3D11BlendState> m_blend;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_depth;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_raster;
};
