#pragma once
#include <d3d11.h>
#include <DirectXMath.h>
#include <string>
#include <vector>
#include <wrl/client.h>
#include "GpuTypes.h"   // TextureRef（画像の持ち手）

using namespace DirectX;
using Microsoft::WRL::ComPtr;

// 頂点構造体
struct SpriteVertex
{
    XMFLOAT3 Pos;   // 位置
    XMFLOAT2 Tex;   // テクスチャ座標
};

// スプライト描画クラス
class SpriteRenderer
{
public:
    SpriteRenderer();
    ~SpriteRenderer();

    bool Init(ID3D11Device* device, ID3D11DeviceContext* context, int screenWidth, int screenHeight);
    void Shutdown();

    // テクスチャ読み込み
    bool LoadTexture(const wchar_t* filename, TextureRef* texture);

    // スプライト描画
    void DrawSprite(TextureRef texture,
        float x, float y, float width, float height,
        float rotation = 0.0f,
        const XMFLOAT4& color = XMFLOAT4(1, 1, 1, 1),
        const XMFLOAT4& uvRect = XMFLOAT4(0, 0, 1, 1));

    // 多角形（画面を切り分けた破片など）。pts＝画面の座標で時計回り。絵は画面と同じ範囲（pts / 画面の大きさ）を読む。
    // pivot を中心に rot 回して scale 倍し、move だけ動かす
    void DrawPolygon(TextureRef texture, const std::vector<XMFLOAT2>& pts, const XMFLOAT2& pivot,
        const XMFLOAT2& move, float rot, float scale, const XMFLOAT4& color);

    void SetCardFade(float topY, float bottomY, float progress, float feather);
    void ClearCardFade();

    // ここから ClearStretch まで、(cx, cy) を中心に縦横別に伸び縮みさせて描く（カードがつぶれる・伸びる演出）
    void SetStretch(float cx, float cy, float sx, float sy) { m_stretch = XMFLOAT4(cx, cy, sx, sy); }
    void ClearStretch() { m_stretch = XMFLOAT4(0, 0, 1, 1); }

    void Begin();
    void End();

private:
    bool CreateShaders();
    bool CreateBuffers();
    void UpdateConstantBuffer(const XMMATRIX& world);

    ID3D11Device* m_device;
    ID3D11DeviceContext* m_context;

    ComPtr<ID3D11VertexShader> m_vertexShader;
    ComPtr<ID3D11PixelShader> m_pixelShader;
    ComPtr<ID3D11InputLayout> m_inputLayout;
    ComPtr<ID3D11Buffer> m_vertexBuffer;
    ComPtr<ID3D11Buffer> m_indexBuffer;
    ComPtr<ID3D11Buffer> m_polyBuffer;   // DrawPolygon 用（描くたびに書き換える）
    ComPtr<ID3D11Buffer> m_constantBuffer;
    ComPtr<ID3D11SamplerState> m_samplerState;
    ComPtr<ID3D11BlendState> m_blendState;

    XMMATRIX m_projectionMatrix;
    int m_screenWidth;
    int m_screenHeight;

    ComPtr<ID3D11DepthStencilState> m_depthStencilState;

    XMFLOAT4 m_fade = XMFLOAT4(0, 0, 0, 0);
    XMFLOAT4 m_stretch = XMFLOAT4(0, 0, 1, 1);   // 伸び縮み（中心x, 中心y, 横, 縦）
};

// 定数バッファ
struct ConstantBuffer
{
    XMMATRIX World;
    XMMATRIX Projection;
    XMFLOAT4 Color;
    XMFLOAT4 UVRect;
    XMFLOAT4 Fade;  // x=境界Y, y=ぼかし幅(px), z=有効(1/0), w=未使用

};
