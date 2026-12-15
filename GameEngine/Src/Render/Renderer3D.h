#pragma once
#include "Gpu.h"   // GPU の窓口
#include<DirectXMath.h>
#include "GpuTypes.h"   // TextureRef（画像の持ち手）
#include "Gfx.h"        // 描画の共通の窓口

using namespace DirectX;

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

	bool Init(const Gpu& gpu,
		int screenWidth, int screenHeight);

    void Begin();
    void End();

    // 床タイル描画
    void DrawTile(TextureRef texture,
        float x, float z, float size,
        const XMFLOAT4& color = XMFLOAT4(1, 1, 1, 1), float y = 0.0f);

    void DrawTileEx(TextureRef texture,
        float x, float z, float width, float depth,
        float rotationY,
        const XMFLOAT4& color = XMFLOAT4(1, 1, 1, 1),
        float y = 0.03f);

    // カメラ設定
    void SetCamera(XMFLOAT3 pos, XMFLOAT3 target, XMFLOAT3 up);

    XMMATRIX GetViewMatrix() const { return m_viewMatrix; }
    XMMATRIX GetProjectionMatrix() const { return m_projectionMatrix; }

    void DrawBillboard(TextureRef texture,
        float x, float y, float z,
        float width, float height,
        float rotation,
        const XMFLOAT4& color = XMFLOAT4(1, 1, 1, 1),
        const XMFLOAT4& uvRect = XMFLOAT4(0, 0, 1, 1));

    void DrawShadow(TextureRef texture,
        float baseX, float baseZ, float width, float lenX, float lenZ,
        const XMFLOAT4& color = XMFLOAT4(0.0f, 0.0f, 0.0f, 0.3f));

    // 速さの向きに伸ばした板（火花・しずく）。head＝頭（粒の位置）、尾は dir の逆へ length。板の面はカメラに向ける
    void DrawStreak(TextureRef texture, const XMFLOAT3& head, const XMFLOAT3& dir,
        float length, float width, const XMFLOAT4& color);

    // 四隅を自由に決めた板（台形など）。tl/tr/bl/br＝左上・右上・左下・右下（ワールド）、uv＝(左のu, 上のv, 右のu, 下のv)
    void DrawQuad(TextureRef texture,
        const XMFLOAT3& tl, const XMFLOAT3& tr, const XMFLOAT3& bl, const XMFLOAT3& br,
        const XMFLOAT4& uv, const XMFLOAT4& color);
    // a→b の帯1枚（カメラの方を向く。太さは a 側 wa、b 側 wb）。つなぐ物・らせんで共通
    void DrawBand(TextureRef tex, const XMFLOAT3& a, const XMFLOAT3& b, float wa, float wb,
        const XMFLOAT3& camFwd, const XMFLOAT4& color);

    // エフェクト用シェーダーで板を描く（t0=形 t1=ノイズ t2=色の帯）。位置の基準と傾きは DrawBillboard と同じ
    void DrawFxBillboard(TextureRef shape, TextureRef noise, TextureRef ramp,
        const FxParams& fx, float x, float y, float z, float size, const XMFLOAT4& color);
    // 溶けるシェーダーで板を描く（t0=溶かす絵 t1=ノイズ t2=色の帯）。位置・大きさ・uv は DrawBillboard と同じ
    void DrawDissolveBillboard(TextureRef texture, TextureRef noise, TextureRef ramp,
        const DissolveParams& dp, float x, float y, float z, float width, float height, float rotation,
        const XMFLOAT4& color, const XMFLOAT4& uvRect = XMFLOAT4(0, 0, 1, 1));
    // 溶けるシェーダーで、画面の (x, y, w, h)（論理座標）に描く。texture は画面と同じ大きさの絵で、同じ範囲を読む。
    // UI を描いている途中でも呼べるように、必要な設定はこの中で全部する
    void DrawDissolveScreen(TextureRef texture, TextureRef noise, TextureRef ramp,
        const DissolveParams& dp, float x, float y, float w, float h, const XMFLOAT4& color);
    // 動きのブラーで板を描く。位置・大きさ・uv は DrawBillboard と同じ。(blurX, blurZ)＝後ろへ伸ばすワールドの向きと長さ
    void DrawMotionBlurBillboard(TextureRef texture, float x, float y, float z, float width, float height,
        float rotation, const XMFLOAT4& color, const XMFLOAT4& uvRect, float blurX, float blurZ, float strength);
    // エフェクト用シェーダーで、画面いっぱいに1枚描く（Begin～End の間で呼ぶ。奥行きは見ない）
    void DrawFxScreen(TextureRef shape, TextureRef noise, TextureRef ramp,
        const FxParams& fx, const XMFLOAT4& color);
    // 画面に絵を1枚貼る（x0,y0～x1,y1＝画面の割合。左上が0,0、右下が1,1。はみ出してもよい）。いつものシェーダーで描く。奥行きの設定は変えない
    void DrawScreenImage(TextureRef texture, float x0, float y0, float x1, float y1, const XMFLOAT4& color);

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
    void DrawShadowCaster(TextureRef texture, float x, float y, float z,
        float width, float height, const XMFLOAT4& uvRect = XMFLOAT4(0, 0, 1, 1));   // 影を落とす板（光の方へ立てて描く）
    void SetShadowReceive(bool on);        // on の間の DrawTile / DrawTileEx は影を受ける
    void SetShadowStrength(float s) { m_shadowParams.x = s; }
    bool HasShadowMap() const { return m_shadowTex != nullptr; }

private:
    static inline float s_billboardPitch = DEFAULT_BILLBOARD_PITCH;   // 今の板の傾き
    bool CreateShaders();
    bool CreateBuffers();
    bool InitFx();   // エフェクト用シェーダー・定数バッファ・くり返しのサンプラー

    void DrawWith(const Gfx::Buffer* vb, const ConstantBuffer3D& cb, TextureRef texture);   // 板を1枚描く（数字 b0・絵 t0）
    void WriteQuad(const Vertex3D* v);   // DrawQuad 用の板の四隅（4つ）を書き換える

    const Gfx::Program* m_prog = nullptr;             // いつもの板（3D_VS + 3D_PS）
    const Gfx::Program* m_fxProg = nullptr;           // エフェクト用（Fx_PS.hlsl）
    const Gfx::Program* m_dissolveProg = nullptr;     // 溶ける（Dissolve_PS.hlsl）
    const Gfx::Program* m_motionBlurProg = nullptr;   // 動きのブラー（MotionBlur_PS.hlsl）
    Gfx::BufferPtr m_vertexBuffer;
    Gfx::BufferPtr m_indexBuffer;
    Gfx::BufferPtr m_constantBuffer;
    float m_whiteMix = 0.0f;               // 白を混ぜる量
    Gfx::BufferPtr m_fxCB;                 // エフェクト用の数字（FxParams）
    Gfx::BufferPtr m_dissolveCB;           // 溶けるシェーダーの数字（DissolveParams）
    Gfx::BufferPtr m_motionBlurCB;         // 動きのブラーの数字（MotionBlurParams）
    Gfx::TexturePtr m_depth;               // 深度（奥行き）

    Gfx::BufferPtr m_billboardVertexBuffer;
    Gfx::BufferPtr m_quadVertexBuffer;     // DrawQuad 用（描くたびに四隅を書き換える）

    // ポストプロセス（ブラー）
    Gfx::TexturePtr m_ppTex;                         // ぼかす前の場面
    const Gfx::Program* m_blurProg = nullptr;        // Blur_VS + Blur_PS
    Gfx::BufferPtr m_blurCB;
    Gfx::BufferPtr m_blurVB;                         // 画面いっぱいの三角形2枚（後処理で共通）
    bool m_offscreenActive = false;                  // BeginOffscreen から EndOffscreenBlur まで
    // 後処理（HDR）
    void SetColor(ConstantBuffer3D& cb, const XMFLOAT4& color) const;   // 色＋光る物の倍率＋点光源の受け方を cb に入れる（描く関数は全部これを通す）
    float m_emissive = 1.0f;                 // 光る物の倍率
    float m_litAmbient = 0.0f, m_litAdd = 0.0f;
    bool m_lightsOn = false;
    Gfx::BufferPtr m_lightCB;                // 点光源（b2）
    bool MakeRT(Gfx::TexturePtr& rt, int w, int h);   // 大きさが変わった時だけ作り直す
    void PostPass(const Gfx::Program* prog, TextureRef dst, TextureRef src, const PostParams& p);   // src を読んで dst へ1回描く（ブルームの各段）
    Gfx::TexturePtr m_hdr, m_bloomA, m_bloomB, m_bloomC, m_bloomD;   // 元の大きさ／ブルーム 1/4 ×2／広いブルーム 1/8 ×2
    Gfx::TexturePtr m_bandH, m_bandA, m_bandB;                       // 画面の上下の帯のぼかし：ぼかした場面（1/2 → 1/4 ×2）
    const Gfx::Program* m_postBrightProg = nullptr;   // 明るい所を抜き出す（PostBright_PS）
    const Gfx::Program* m_postBlurProg = nullptr;     // ぼかす（PostBlur_PS）
    const Gfx::Program* m_postFinalProg = nullptr;    // 仕上げ（PostFinal_PS）
    Gfx::BufferPtr m_postCB;
    bool m_postFailed = false;           // シェーダーが作れなかった（毎フレーム作り直さない）
    bool m_hdrActive = false;

    // 落ち影
    Gfx::TexturePtr m_shadowTex;                     // 光から見た深さ（R32F）
    Gfx::TexturePtr m_shadowDepth;                   // 影のパスの深度（板が重なったら光に近い方が残る）
    const Gfx::Program* m_shadowWriteProg = nullptr; // 深さを書く（3D_VS + Shadow_WriteDepth_PS）
    const Gfx::Program* m_shadowRecvProg = nullptr;  // 影を受ける（Shadow_Receive_VS + Shadow_Receive_PS）
    Gfx::BufferPtr m_shadowCB;
    int      m_shadowSize = 0;
    XMFLOAT4 m_shadowParams = { 0.45f, 0.001f, 0.0f, 0.0f };
    XMMATRIX m_lightView = XMMatrixIdentity(), m_lightProj = XMMatrixIdentity();
    XMFLOAT3 m_lightDir = { 0.0f, -1.0f, 0.0f };
    XMMATRIX m_shadowSavedView = XMMatrixIdentity(), m_shadowSavedProj = XMMatrixIdentity();   // 影のパスの間、元に戻すカメラ

    XMMATRIX m_viewMatrix;
    XMMATRIX m_projectionMatrix;

    // カメラ関係
    XMFLOAT3 m_cameraPos;
    float m_cameraPitchAngle; // カメラの仰角

    // スクリーン関係
    int m_screenWidth;
    int m_screenHeight;

};

