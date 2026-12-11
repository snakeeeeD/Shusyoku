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

// 後処理 その1：明るい所だけ抜き出す（4点を平均して 1/4 に縮める）
float4 main(PSIn i) : SV_Target
{
    float2 t = texel.xy;
    float3 c = (src.Sample(samp, i.uv + t * float2(-1, -1)).rgb + src.Sample(samp, i.uv + t * float2(1, -1)).rgb
              + src.Sample(samp, i.uv + t * float2(-1, 1)).rgb + src.Sample(samp, i.uv + t * float2(1, 1)).rgb) * 0.25;
    float k = saturate((dot(c, LUM) - bloom.x) / max(bloom.y, 1e-4));   // しきい値から、やわらかさの幅で 0→1
    return float4(c * k * k, 1);
}
