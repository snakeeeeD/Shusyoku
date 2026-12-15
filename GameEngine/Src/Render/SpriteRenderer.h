#pragma once
#include "Gpu.h"   // GPU の窓口
#include <DirectXMath.h>
#include <string>
#include <vector>
#include "GpuTypes.h"   // TextureRef（画像の持ち手）
#include "Gfx.h"        // 描画の共通の窓口（GPU への頼み方は全部ここを通す）

using namespace DirectX;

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

    bool Init(const Gpu& gpu, int screenWidth, int screenHeight);
    void Shutdown();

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
    bool CreateBuffers();
    void SetConstants(const XMMATRIX& world, const XMFLOAT4& color, const XMFLOAT4& uvRect);   // 定数を送って、両方のシェーダーに渡す

    const Gfx::Program* m_program = nullptr;
    Gfx::BufferPtr m_vertexBuffer;
    Gfx::BufferPtr m_indexBuffer;
    Gfx::BufferPtr m_polyBuffer;   // DrawPolygon 用（描くたびに書き換える）
    Gfx::BufferPtr m_constantBuffer;

    XMMATRIX m_projectionMatrix;
    int m_screenWidth;
    int m_screenHeight;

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
