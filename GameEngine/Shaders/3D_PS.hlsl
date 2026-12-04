Texture2D txDiffuse : register(t0);
SamplerState samLinear : register(s0);

struct PS_INPUT
{
    float4 Pos : SV_POSITION;
    float2 Tex : TEXCOORD;
    float4 Color : COLOR;
    float3 WorldPos : TEXCOORD1;
};

cbuffer ConstantBuffer : register(b0)
{
    matrix World;
    matrix View;
    matrix Projection;
    float4 Color;
    float4 UvRect;
    float4 Extra;   // x: white mix (0-1)  y: 周りの暗さを受ける度合い  z: 近くの光を受ける度合い
};

// 点光源（b2）：Extra.y = 周りの暗さを受ける度合い、Extra.z = 近くの光を受ける度合い（どちらも 0 なら今まで通り）
cbuffer LightBuffer : register(b2)
{
    float4 Ambient;        // rgb = 周りの明るさ
    float4 LightInfo;      // x = 光の数  y = 足し合わせた光の上限（大量の爆発でも白く飛ばさない）
    float4 LightPos[24];   // xyz = 位置  w = 届く距離（Renderer3D::MAX_LIGHTS と同じ数）
    float4 LightCol[24];   // rgb = 色 × 強さ
};
float3 Lighting(float3 wp, float amb, float add)
{
    float3 sum = 0;
    if (add > 0.0f)
    {
        int n = (int)LightInfo.x;
        [loop] for (int i = 0; i < n; i++)
        {
            float a = saturate(1.0f - length(wp - LightPos[i].xyz) / LightPos[i].w);
            sum += LightCol[i].rgb * (a * a);     // 近いほど明るく、ふちはなめらかに 0 へ
        }
        sum = min(sum, LightInfo.yyy);
    }
    return lerp(float3(1, 1, 1), Ambient.rgb, amb) + sum * add;   // amb も add も 0 なら 1（今まで通り）
}

float4 main(PS_INPUT input) : SV_Target
{
    float4 c = txDiffuse.Sample(samLinear, input.Tex) * input.Color;
    c.rgb = lerp(c.rgb, float3(1, 1, 1), Extra.x);
    c.rgb *= Lighting(input.WorldPos, Extra.y, Extra.z);
    return c;
}