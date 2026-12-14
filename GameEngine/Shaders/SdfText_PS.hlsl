// SDF の文字（ピクセル）
//   アトラスの値 ＝ 文字のふちからの距離（128 がふち、内側ほど大きい、基準1px ＝ 16）
//   画面の1px が基準の何px にあたるかを求め、境目を ±0.5px でなめらかにする（どの大きさでもくっきり）
Texture2D    Atlas : register(t0);
SamplerState Samp  : register(s0);

static const float ATLAS_SIZE = 2048.0;
static const float ONEDGE     = 128.0 / 255.0;
static const float PX_DIST    = 16.0 / 255.0;   // 基準1px あたりの値
static const float BOLD       = 0.35;           // 太さ補正（画面px）。SDF は小さく描くと細く見えるので、少し外へ

struct PS_IN
{
    float4 pos       : SV_POSITION;
    float2 uv        : TEXCOORD0;
    float4 fill      : COLOR0;
    float4 outline   : COLOR1;
    float  outlinePx : TEXCOORD1;   // 縁取りの太さ（基準px）
};

float4 main(PS_IN i) : SV_Target
{
    float d  = (Atlas.Sample(Samp, i.uv).r - ONEDGE) / PX_DIST;          // ふちからの距離（基準px、内側が正）
    float aa = max(length(fwidth(i.uv * ATLAS_SIZE)) * 0.70710678, 1e-4); // 画面1px ぶんが基準で何pxか
    d += BOLD * aa;

    float fa = saturate(d / aa + 0.5) * i.fill.a;                        // 本体
    float oa = saturate((d + i.outlinePx) / aa + 0.5) * i.outline.a;     // 縁取り（本体より outlinePx 外まで）
    float a  = fa + oa * (1.0 - fa);                                     // 本体を縁取りの上に重ねる
    if (a <= 0.001) discard;
    float3 rgb = (i.fill.rgb * fa + i.outline.rgb * oa * (1.0 - fa)) / a;
    return float4(rgb, a);
}
