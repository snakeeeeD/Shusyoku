// 後処理（PostBright / PostBlur / PostFinal で共通）。Renderer3D::PostParams と同じ並び
Texture2D src : register(t0);
Texture2D srcB : register(t1);
Texture2D srcC : register(t2);
SamplerState samp : register(s0);
cbuffer PostCB : register(b0)
{
    float4 bloom;     // x=しきい値 y=やわらかさ z=ブルームの強さ w=広いブルームの強さ
    float4 grade;     // rgb=色の掛け算 a=彩度
    float4 tone;      // x=露出 y=コントラスト z=肩（これより明るい所をやわらかく1へ）
    float4 vig;       // x=強さ y=暗くし始める距離 z=一番暗くなる距離
    float4 texel;     // xy=読む絵の1ピクセル zw=ぼかす向き
    float4 band;      // 画面の上下の帯のぼかし x=上の帯の下端 y=下の帯の上端（画面の高さ 0..1） z=ぼけ始めの幅 w=強さ
};
struct PSIn { float4 pos : SV_Position; float2 uv : TEXCOORD0; };
static const float3 LUM = float3(0.2126, 0.7152, 0.0722);

// 後処理 その2：一方向のガウスぼかし（横・縦を交互にかける）
static const float W[5] = { 0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216 };
float4 main(PSIn i) : SV_Target
{
    float2 d = texel.zw * 1.5;
    float3 c = src.Sample(samp, i.uv).rgb * W[0];
    [unroll] for (int k = 1; k < 5; k++)
        c += (src.Sample(samp, i.uv + d * k).rgb + src.Sample(samp, i.uv - d * k).rgb) * W[k];
    return float4(c, 1);
}
