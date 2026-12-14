// SDF の文字（頂点）：論理座標の四角を画面へ。色と縁取りの太さはそのままピクセルへ渡す
cbuffer CB : register(b0)
{
    matrix Projection;   // 論理座標（1280x720）→ 画面
};

struct VS_IN
{
    float2 pos       : POSITION;
    float2 uv        : TEXCOORD0;
    float4 fill      : COLOR0;
    float4 outline   : COLOR1;
    float  outlinePx : TEXCOORD1;
};

struct PS_IN
{
    float4 pos       : SV_POSITION;
    float2 uv        : TEXCOORD0;
    float4 fill      : COLOR0;
    float4 outline   : COLOR1;
    float  outlinePx : TEXCOORD1;
};

PS_IN main(VS_IN v)
{
    PS_IN o;
    o.pos = mul(float4(v.pos, 0.0f, 1.0f), Projection);
    o.uv = v.uv;
    o.fill = v.fill;
    o.outline = v.outline;
    o.outlinePx = v.outlinePx;
    return o;
}
