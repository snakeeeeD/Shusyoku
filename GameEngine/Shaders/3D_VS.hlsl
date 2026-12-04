cbuffer ConstantBuffer : register(b0)
{
    matrix World;
    matrix View;
    matrix Projection;
    float4 Color;
    float4 UvRect; // xy=原点, zw=サイズ（全面は 0,0,1,1）
    float4 Extra;  // x=白を混ぜる量（0～1）
};

struct VS_INPUT
{
    float3 Pos : POSITION;
    float2 Tex : TEXCOORD;
};

struct PS_INPUT
{
    float4 Pos : SV_POSITION;
    float2 Tex : TEXCOORD;
    float4 Color : COLOR;
    float3 WorldPos : TEXCOORD1;   // 点光源用：世界の位置
};

PS_INPUT main(VS_INPUT input)
{
    PS_INPUT output;
    float4 pos = float4(input.Pos, 1.0f);
    pos = mul(pos, World);
    output.WorldPos = pos.xyz;
    pos = mul(pos, View);
    pos = mul(pos, Projection);
    output.Pos = pos;
    output.Tex = input.Tex * UvRect.zw + UvRect.xy;
    output.Color = Color;
    return output;
}