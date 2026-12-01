#pragma once
// 画面の終わらせ方：今の画面を1枚の絵に写して、切る・乱れ切り・燃やす・なぎ払う（丸く閉じるのは写さず、上に重ねる）。
// どれも最後は真っ黒になる。場面の切り替えは、Done になってから呼ぶ側がする
#include <d3d11.h>
#include <DirectXMath.h>
#include <wrl/client.h>
#include <vector>

class SpriteRenderer;
class Renderer3D;

class ScreenBreakFx
{
public:
    enum class Kind { None, Slash, Flurry, Iris, Burn, Dash };   // 一閃で2つに切る・乱れ切り・丸く閉じる・燃える・なぎ払う

    void Init(ID3D11Device* device, ID3D11DeviceContext* context) { m_device = device; m_context = context; }
    void Start(Kind k, DirectX::XMFLOAT2 center);               // center＝丸く閉じる所・燃え始める所（論理座標）
    void SetCenter(DirectX::XMFLOAT2 c) { m_center = c; }       // 丸く閉じる所を動かす（歩く主人公を追う）
    void Clear() { m_kind = Kind::None; }

    bool Active() const { return m_kind != Kind::None; }
    bool Done() const;                                          // 真っ黒になった
    bool HidesScene() const { return m_captured; }              // 写した絵だけで画面ができる（元の場面は描かなくてよい）

    void Update(float dt);
    void Draw(SpriteRenderer* sr, Renderer3D* r3d, float sw, float sh);   // 場面を全部描いた後に呼ぶ

private:
    struct Spark { float x, y, vx, vy, r, life; };
    struct Cut { DirectX::XMFLOAT2 a, b; };                     // 切る線（画面の端から端まで）
    struct Piece { std::vector<DirectX::XMFLOAT2> pts; DirectX::XMFLOAT2 c, v; float spin, delay; };   // 破片：形・真ん中・飛ぶ速さ・回る速さ・離れ始める遅れ
    bool Capture(SpriteRenderer* sr, float sw, float sh);       // 今の画面を写す
    void DrawSlash(SpriteRenderer* sr, float sw, float sh);
    void DrawHalf(SpriteRenderer* sr, float sw, float sh, int side, float u);
    void DrawFlurry(SpriteRenderer* sr, float sw, float sh);
    void MakeCuts();                                            // 切る線を決め、画面を破片に分けておく
    void DrawCuts(SpriteRenderer* sr, float t);                 // 走った切り口（黒い線と剣の光）
    void DrawIris(SpriteRenderer* sr, float sw, float sh);
    void DrawBurn(SpriteRenderer* sr, Renderer3D* r3d, float sw, float sh);
    void DrawDash(SpriteRenderer* sr, float sw, float sh);
    void DrawSparks(SpriteRenderer* sr);

    ID3D11Device* m_device = nullptr;
    ID3D11DeviceContext* m_context = nullptr;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_tex;              // 写した画面
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_srv;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_rtv;
    Microsoft::WRL::ComPtr<ID3D11BlendState> m_alphaOnly;       // 透明度だけ書く（写した絵を不透明にする）

    Kind m_kind = Kind::None;
    DirectX::XMFLOAT2 m_center{ 640.0f, 360.0f };
    float m_t = 0.0f;
    bool  m_captured = false, m_split = false;
    std::vector<Spark> m_sparks;
    std::vector<Cut> m_cuts;
    std::vector<Piece> m_pieces;
};
