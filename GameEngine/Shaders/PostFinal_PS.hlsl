// 後処理（PostBright / PostBlur / PostFinal で共通）。Renderer3D::PostParams と同じ並び
Texture2D src : register(t0);
Texture2D srcB : register(t1);
Texture2D srcC : register(t2);
Texture2D srcD : register(t3);   // ぼかした場面（画面の上下の帯のぼかし）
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

// 後処理 その3（仕上げ）：上下の帯をぼかす → ブルームを足す → 明るすぎる所をやわらかく1へ → 色の調整 → ビネット（盤面のある真ん中は暗くしない）
float4 main(PSIn i) : SV_Target
{
    float3 c = src.Sample(samp, i.uv).rgb;
    if (band.w > 0.0)   // 上の帯（盤面の奥のふちより上）と下の帯（手札の裏）だけぼかす。盤面はくっきりのまま
    {
        float k = (1.0 - smoothstep(band.x - band.z, band.x, i.uv.y)) + smoothstep(band.y, band.y + band.z, i.uv.y);
        c = lerp(c, srcD.Sample(samp, i.uv).rgb, saturate(k) * band.w);
    }
    c *= tone.x;
    c += srcB.Sample(samp, i.uv).rgb * bloom.z + srcC.Sample(samp, i.uv).rgb * bloom.w;
    float s = tone.z;                                // 肩：これより暗い所はそのまま
    float3 over = max(c - s, 0.0);
    c = min(c, s) + (1.0 - s) * (1.0 - exp(-over / max(1.0 - s, 1e-4)));
    float l = dot(c, LUM);
    c = lerp(float3(l, l, l), c, grade.a) * grade.rgb;
    c = (c - 0.5) * tone.y + 0.5;
    float r = length((i.uv - 0.5) * 2.0);            // 真ん中0、上下左右の端1、四隅1.41
    c *= 1.0 - vig.x * smoothstep(vig.y, vig.z, r);
    return float4(saturate(c), 1);
}
