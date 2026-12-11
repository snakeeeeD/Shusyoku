#pragma once
#include<d3d11.h>
#include<DirectXMath.h>
#include<wrl/client.h>

using namespace DirectX;
using Microsoft::WRL::ComPtr;

struct Vertex3D
{
	XMFLOAT3 Pos;
	XMFLOAT2 Tex;
};

struct ConstantBuffer3D

{
	XMMATRIX World;
	XMMATRIX View;
	XMMATRIX Projection;
	XMFLOAT4 Color;
    XMFLOAT4 UvRect = { 0, 0, 1, 1 };
    XMFLOAT4 Extra = { 0, 0, 0, 0 };   // x=白を混ぜる量（0～1） y=周りの暗さを受ける度合い z=近くの光を受ける度合い（SetColor が入れる）
};

// エフェクト用シェーダー（Fx_PS.hlsl）に渡す数字。シェーダーの FxParams と同じ並び（16バイト単位）
struct FxParams
{
    float life = 0.0f;           // 寿命の進み具合（0→1）
    float erodeStart = 0.5f;     // この進み具合から消え始める
    float erodeEnd = 1.0f;       // ここで消えきる
    float glow = 1.0f;           // 色を何倍に光らせるか
    XMFLOAT2 scroll = { 0, 0 };  // ノイズを流す向きと速さ
    float noiseScale = 1.0f;     // ノイズの細かさ
    float time = 0.0f;           // 経過時間（秒）
    float seed = 0.0f;           // 粒ごとの乱数
    float appear = 0.0f;         // 出てくるのにかかる寿命の割合。0なら最初から全部出ている。0より大きいと、形の画像の G が小さい所から順に出てくる
    float pad[2] = {};
};

// 溶けるシェーダー（Dissolve_PS.hlsl）に渡す数字。シェーダーの DissolveParams と同じ並び（48バイト）
struct DissolveParams
{
    float progress = 0.0f;       // 溶けた割合（0→1）
    float edge = 0.07f;          // 光る境目の幅
    float noiseScale = 1.6f;     // ノイズの細かさ
    float glow = 1.0f;           // 境目の明るさ
    float bias = 0.22f;          // 上から溶ける強さ（0＝ノイズだけ）
    float seed = 0.0f;           // 模様をずらす乱数
    float white = 0.0f;          // 白を混ぜる量（とどめの一瞬）
    float premultiplied = 0.0f;  // 1＝絵の色に透明度がもう掛かっている（オフスクリーンにまとめた絵）
    XMFLOAT4 radial = { 0, 0, 0, 1 };   // x＝中心から外へ溶ける強さ（0＝使わない） yz＝中心（0～1） w＝横縦の比
};

// 動きのブラー（MotionBlur_PS.hlsl）に渡す数字。シェーダーの MotionBlurParams と同じ並び（32バイト）
struct MotionBlurParams
{
    XMFLOAT2 blurUv = { 0, 0 };  // 後ろへ伸ばす向きと長さ（絵の uv で）
    float strength = 1.0f;       // ブラーの濃さ
    float pad0 = 0.0f;
    XMFLOAT4 rect = { 0, 0, 1, 1 };   // 本来の絵の uv の範囲（xy＝小さい方、zw＝大きい方）
};

// 落ち影の定数バッファ（b1）。影を受けるシェーダー（Shadow_Receive_VS / PS）で使う
struct ShadowCB
{
    XMMATRIX LightView;
    XMMATRIX LightProj;
    XMFLOAT4 Params;   // x=影の濃さ（0～1） y=ずれ止め（bias） z=1/影の絵の大きさ（ぼかす時に使う） w=未使用
};

class Renderer3D
{
public:
	Renderer3D();
	~Renderer3D();

	bool Init(ID3D11Device* device, ID3D11DeviceContext* context,
		int screenWidth, int screenHeight);

    void Begin();
    void End();

    // 床タイル描画
    void DrawTile(ID3D11ShaderResourceView* texture,
        float x, float z, float size,
        const XMFLOAT4& color = XMFLOAT4(1, 1, 1, 1), float y = 0.0f);

    void DrawTileEx(ID3D11ShaderResourceView* texture,
        float x, float z, float width, float depth,
        float rotationY,
        const XMFLOAT4& color = XMFLOAT4(1, 1, 1, 1),
        float y = 0.03f);

    // カメラ設定
    void SetCamera(XMFLOAT3 pos, XMFLOAT3 target, XMFLOAT3 up);

    XMMATRIX GetViewMatrix() const { return m_viewMatrix; }
    XMMATRIX GetProjectionMatrix() const { return m_projectionMatrix; }

    void DrawBillboard(ID3D11ShaderResourceView* texture,
        float x, float y, float z,
        float width, float height,
        float rotation,
        const XMFLOAT4& color = XMFLOAT4(1, 1, 1, 1),
        const XMFLOAT4& uvRect = XMFLOAT4(0, 0, 1, 1));

    void DrawShadow(ID3D11ShaderResourceView* texture,
        float baseX, float baseZ, float width, float lenX, float lenZ,
        const XMFLOAT4& color = XMFLOAT4(0.0f, 0.0f, 0.0f, 0.3f));

    // 速さの向きに伸ばした板（火花・しずく）。head＝頭（粒の位置）、尾は dir の逆へ length。板の面はカメラに向ける
    void DrawStreak(ID3D11ShaderResourceView* texture, const XMFLOAT3& head, const XMFLOAT3& dir,
        float length, float width, const XMFLOAT4& color);

    // 四隅を自由に決めた板（台形など）。tl/tr/bl/br＝左上・右上・左下・右下（ワールド）、uv＝(左のu, 上のv, 右のu, 下のv)
    void DrawQuad(ID3D11ShaderResourceView* texture,
        const XMFLOAT3& tl, const XMFLOAT3& tr, const XMFLOAT3& bl, const XMFLOAT3& br,
        const XMFLOAT4& uv, const XMFLOAT4& color);
    // a→b の帯1枚（カメラの方を向く。太さは a 側 wa、b 側 wb）。つなぐ物・らせんで共通
    void DrawBand(ID3D11ShaderResourceView* tex, const XMFLOAT3& a, const XMFLOAT3& b, float wa, float wb,
        const XMFLOAT3& camFwd, const XMFLOAT4& color);

    // エフェクト用シェーダーで板を描く（t0=形 t1=ノイズ t2=色の帯）。位置の基準と傾きは DrawBillboard と同じ
    void DrawFxBillboard(ID3D11ShaderResourceView* shape, ID3D11ShaderResourceView* noise, ID3D11ShaderResourceView* ramp,
        const FxParams& fx, float x, float y, float z, float size, const XMFLOAT4& color);
    // 溶けるシェーダーで板を描く（t0=溶かす絵 t1=ノイズ t2=色の帯）。位置・大きさ・uv は DrawBillboard と同じ
    void DrawDissolveBillboard(ID3D11ShaderResourceView* texture, ID3D11ShaderResourceView* noise, ID3D11ShaderResourceView* ramp,
        const DissolveParams& dp, float x, float y, float z, float width, float height, float rotation,
        const XMFLOAT4& color, const XMFLOAT4& uvRect = XMFLOAT4(0, 0, 1, 1));
    // 溶けるシェーダーで、画面の (x, y, w, h)（論理座標）に描く。texture は画面と同じ大きさの絵で、同じ範囲を読む。
    // UI を描いている途中でも呼べるように、必要な設定はこの中で全部する
    void DrawDissolveScreen(ID3D11ShaderResourceView* texture, ID3D11ShaderResourceView* noise, ID3D11ShaderResourceView* ramp,
        const DissolveParams& dp, float x, float y, float w, float h, const XMFLOAT4& color);
    // 動きのブラーで板を描く。位置・大きさ・uv は DrawBillboard と同じ。(blurX, blurZ)＝後ろへ伸ばすワールドの向きと長さ
    void DrawMotionBlurBillboard(ID3D11ShaderResourceView* texture, float x, float y, float z, float width, float height,
        float rotation, const XMFLOAT4& color, const XMFLOAT4& uvRect, float blurX, float blurZ, float strength);
    // エフェクト用シェーダーで、画面いっぱいに1枚描く（Begin～End の間で呼ぶ。奥行きは見ない）
    void DrawFxScreen(ID3D11ShaderResourceView* shape, ID3D11ShaderResourceView* noise, ID3D11ShaderResourceView* ramp,
        const FxParams& fx, const XMFLOAT4& color);
    // 画面に絵を1枚貼る（x0,y0～x1,y1＝画面の割合。左上が0,0、右下が1,1。はみ出してもよい）。いつものシェーダーで描く。奥行きの設定は変えない
    void DrawScreenImage(ID3D11ShaderResourceView* texture, float x0, float y0, float x1, float y1, const XMFLOAT4& color);

    // HPバー用
    static constexpr float DEFAULT_BILLBOARD_PITCH = -60.0f;   // ビルボードの傾き角度（戦闘のカメラが真上寄りの時）
    static float GetBillboardPitch() { return s_billboardPitch; }
    static void  SetBillboardPitch(float deg) { s_billboardPitch = deg; }   // カメラの角度に合わせて、板をカメラの方へ向ける（BattleCamera）

    void SetDepthWrite(bool enabled);
    void SetDepthEnabled(bool enabled);
    void SetAdditive(bool on);   // 加算合成（下の模様を隠さず、上から光らせる描画用）
    void SetWhiteMix(float v) { m_whiteMix = v; }   // DrawTileEx に効く（使ったら0に戻す）

    // 光る物：SetEmissive(k) の間に描く物は、色を k 倍に（HDR の間だけ。1 より明るい所がブルームでにじむ）
    void SetEmissive(float k) { m_emissive = k; }
    // 点光源：SetLights で光を渡すと、SetLit の間に描く物だけ照らす（ClearLights で止める）
    static constexpr int MAX_LIGHTS = 24;   // シェーダーの LightBuffer と同じ数
    void SetLights(const XMFLOAT3& ambient, int count, const XMFLOAT4* pos, const XMFLOAT4* col, float cap);
    void ClearLights() { m_lightsOn = false; }
    void SetLit(float ambient, float add) { m_litAmbient = ambient; m_litAdd = add; }   // ambient=周りの暗さを受ける度合い add=近くの光を受ける度合い（0,0 で受けない）
    bool InitPostProcess();
    // 後処理（HDR）：BeginHDR から EndHDR までに描いた物を、明るさの幅が広い絵（1 より明るい色も残る）に描き、
    // EndHDR でブルーム・明るさ・色・ビネットをかけて元の絵へ戻す。数値は PostLook（post_look.json）
    struct PostParams { XMFLOAT4 bloom, grade, tone, vig, texel, band; };   // シェーダーの PostCB と同じ並び
    bool BeginHDR();                     // 使えない時は false（その時は EndHDR を呼ばない）
    void EndHDR(const PostParams& p);
    void BeginOffscreen();               // 以降の描画をオフスクリーンへ
    void EndOffscreenBlur(float radius); // ぼかしてバックバッファへ合成

    // ---- 落ち影（シャドウマップ）：光から見た深さを影用の絵に書き、地面を描く時に比べる ----
    bool InitShadowMap(int size = 2048);   // 影用の絵（R32_FLOAT）・その深度・シェーダーを作る。4096 は内蔵GPUで重かった（見た目は同じ）
    void BeginShadowPass(const XMFLOAT3& lightDir, const XMFLOAT3& center, float viewSize);   // 以降は光のカメラで深さを書く
    void EndShadowPass();                  // 元の画面・カメラへ戻す
    void DrawShadowCaster(ID3D11ShaderResourceView* texture, float x, float y, float z,
        float width, float height, const XMFLOAT4& uvRect = XMFLOAT4(0, 0, 1, 1));   // 影を落とす板（光の方へ立てて描く）
    void SetShadowReceive(bool on);        // on の間の DrawTile / DrawTileEx は影を受ける
    void SetShadowStrength(float s) { m_shadowParams.x = s; }
    bool HasShadowMap() const { return m_shadowSRV != nullptr; }

private:
    static inline float s_billboardPitch = DEFAULT_BILLBOARD_PITCH;   // 今の板の傾き
    bool CreateShaders();
    bool CreateBuffers();
    bool InitFx();   // エフェクト用シェーダー・定数バッファ・くり返しのサンプラー

    ID3D11Device* m_device;
    ID3D11DeviceContext* m_context;

    ComPtr<ID3D11VertexShader> m_vertexShader;
    ComPtr<ID3D11PixelShader> m_pixelShader;
    ComPtr<ID3D11InputLayout> m_inputLayout;
    ComPtr<ID3D11Buffer> m_vertexBuffer;
    ComPtr<ID3D11Buffer> m_indexBuffer;
    ComPtr<ID3D11Buffer> m_constantBuffer;
    ComPtr<ID3D11SamplerState> m_samplerState;
    ComPtr<ID3D11BlendState> m_blendState;
    ComPtr<ID3D11BlendState> m_blendAdd;   // 加算合成
    float m_whiteMix = 0.0f;               // 白を混ぜる量
    ComPtr<ID3D11PixelShader>  m_fxPS;     // エフェクト用のピクセルシェーダー（Fx_PS.hlsl）
    ComPtr<ID3D11Buffer>       m_fxCB;     // その数字（FxParams）
    ComPtr<ID3D11PixelShader>  m_dissolvePS;   // 溶けるシェーダー（Dissolve_PS.hlsl）
    ComPtr<ID3D11Buffer>       m_dissolveCB;   // その数字（DissolveParams）
    ComPtr<ID3D11PixelShader>  m_motionBlurPS; // 動きのブラー（MotionBlur_PS.hlsl）
    ComPtr<ID3D11Buffer>       m_motionBlurCB; // その数字（MotionBlurParams）
    ComPtr<ID3D11SamplerState> m_samplerWrap;   // 端でくり返す読み方（ノイズを流す用）
    ComPtr<ID3D11RasterizerState> m_rasterState;
    ComPtr<ID3D11DepthStencilState> m_depthStencilState;
    ComPtr<ID3D11DepthStencilView> m_depthStencilView;
    ComPtr<ID3D11DepthStencilState> m_depthNoWriteState;
    ComPtr<ID3D11DepthStencilState> m_depthDisabledState;

    ComPtr<ID3D11Buffer> m_billboardVertexBuffer;
    ComPtr<ID3D11Buffer> m_quadVertexBuffer;   // DrawQuad 用（描くたびに四隅を書き換える）

    // ポストプロセス（ブラー）
    ComPtr<ID3D11Texture2D>          m_ppTex;
    ComPtr<ID3D11RenderTargetView>   m_ppRTV;
    ComPtr<ID3D11ShaderResourceView> m_ppSRV;
    ComPtr<ID3D11VertexShader>       m_blurVS;
    ComPtr<ID3D11PixelShader>        m_blurPS;
    ComPtr<ID3D11Buffer>             m_blurCB;
    ComPtr<ID3D11SamplerState>       m_ppSampler;
    ID3D11RenderTargetView* m_savedRTV = nullptr;
    ComPtr<ID3D11Buffer>       m_blurVB;
    ComPtr<ID3D11InputLayout>  m_blurLayout;
    D3D11_VIEWPORT m_savedVP = {};
    // 後処理（HDR）
    struct RT { ComPtr<ID3D11Texture2D> tex; ComPtr<ID3D11RenderTargetView> rtv; ComPtr<ID3D11ShaderResourceView> srv; int w = 0, h = 0; };
    void SetColor(ConstantBuffer3D& cb, const XMFLOAT4& color) const;   // 色＋光る物の倍率＋点光源の受け方を cb に入れる（描く関数は全部これを通す）
    float m_emissive = 1.0f;                 // 光る物の倍率
    float m_litAmbient = 0.0f, m_litAdd = 0.0f;
    bool m_lightsOn = false;
    ComPtr<ID3D11Buffer> m_lightCB;          // 点光源（b2）
    bool MakeRT(RT& rt, int w, int h);   // 大きさが変わった時だけ作り直す
    void PostPass(ID3D11PixelShader* ps, RT& dst, ID3D11ShaderResourceView* src, const PostParams& p);
    RT m_hdr, m_bloomA, m_bloomB, m_bloomC, m_bloomD;   // 元の大きさ／ブルーム 1/4 ×2／広いブルーム 1/8 ×2
    RT m_bandH, m_bandA, m_bandB;                       // 画面の上下の帯のぼかし：ぼかした場面（1/2 → 1/4 ×2）
    ComPtr<ID3D11PixelShader> m_postBrightPS, m_postBlurPS, m_postFinalPS;
    ComPtr<ID3D11Buffer> m_postCB;
    bool m_postFailed = false;           // シェーダーが作れなかった（毎フレーム作り直さない）
    bool m_hdrActive = false;
    ID3D11RenderTargetView* m_hdrSavedRTV = nullptr;
    ID3D11DepthStencilView* m_hdrSavedDSV = nullptr;
    D3D11_VIEWPORT m_hdrSavedVP = {};

    // 落ち影
    ComPtr<ID3D11Texture2D>          m_shadowTex;       // 光から見た深さ（R32_FLOAT）
    ComPtr<ID3D11RenderTargetView>   m_shadowRTV;
    ComPtr<ID3D11ShaderResourceView> m_shadowSRV;
    ComPtr<ID3D11Texture2D>          m_shadowDepthTex;  // 影のパスの深度（板が重なったら光に近い方が残る）
    ComPtr<ID3D11DepthStencilView>   m_shadowDSV;
    ComPtr<ID3D11SamplerState>       m_shadowSampler;   // 点で読む・絵の外は 1.0（＝影なし）
    ComPtr<ID3D11PixelShader>        m_shadowWritePS;   // Shaders/Shadow_WriteDepth_PS.hlsl
    ComPtr<ID3D11VertexShader>       m_shadowRecvVS;    // Shaders/Shadow_Receive_VS.hlsl
    ComPtr<ID3D11PixelShader>        m_shadowRecvPS;    // Shaders/Shadow_Receive_PS.hlsl
    ComPtr<ID3D11Buffer>             m_shadowCB;
    int      m_shadowSize = 0;
    XMFLOAT4 m_shadowParams = { 0.45f, 0.001f, 0.0f, 0.0f };
    XMMATRIX m_lightView = XMMatrixIdentity(), m_lightProj = XMMatrixIdentity();
    XMFLOAT3 m_lightDir = { 0.0f, -1.0f, 0.0f };
    ID3D11RenderTargetView* m_shadowSavedRTV = nullptr;   // 影のパスの間、元に戻すために覚えておく
    ID3D11DepthStencilView* m_shadowSavedDSV = nullptr;
    D3D11_VIEWPORT m_shadowSavedVP = {};
    XMMATRIX m_shadowSavedView = XMMatrixIdentity(), m_shadowSavedProj = XMMatrixIdentity();

    XMMATRIX m_viewMatrix;
    XMMATRIX m_projectionMatrix;

    // カメラ関係
    XMFLOAT3 m_cameraPos;
    float m_cameraPitchAngle; // カメラの仰角

    // スクリーン関係
    int m_screenWidth;
    int m_screenHeight;

};

