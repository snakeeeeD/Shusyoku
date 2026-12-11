// 落ち影 その3：影を受ける地面のピクセルシェーダー
// 授業の PS_Shadow と同じく、光から見た深さを絵と比べる（授業は step で 0/1、ここは比べてから混ぜる）。違う所：
//   ・真っ黒ではなく、地面の色を暗くする（影の濃さ ShadowParams.x）
//   ・周り 2×2 を比べて平均し、影のふちをぼかす（ソフトシャドウ）
Texture2D txDiffuse : register(t0);     // 地面の絵
Texture2D shadowTex : register(t1);     // 光から見た深さ
SamplerState samLinear : register(s0);
SamplerComparisonState samShadow : register(s1);  // 比べてから混ぜる。絵の外は 1.0（影なし）

cbuffer ConstantBuffer : register(b0)
{
    matrix World;
    matrix View;
    matrix Projection;
    float4 Color;
    float4 UvRect;
    float4 Extra;
};

cbuffer ShadowBuffer : register(b1)
{
    matrix LightView;
    matrix LightProj;
    float4 ShadowParams;
};

struct PS_INPUT
{
    float4 Pos : SV_POSITION;
    float2 Tex : TEXCOORD;
    float4 Color : COLOR;
    float4 LightPos : POSITION1;
    float3 WorldPos : TEXCOORD1;
};

// 光が届いている割合（1＝日なた、0＝影）
float LitAmount(float4 lightPos)
{
    // 光のカメラの画面の位置 → 深さの絵の uv（授業の PS_Shadow と同じ）
    float2 uv = lightPos.xy / lightPos.w;
    uv = uv * 0.5f + 0.5f;
    uv.y = 1.0f - uv.y;
    // この点の光からの深さ。少し手前で比べる（ずれ止め：同じ深さどうしで影がちらつかないように）
    float depth = lightPos.z / lightPos.w - ShadowParams.y;

    float lit = 0.0f;
    // 半ピクセルずらして 2×2 回だけ読む。1回ごとに GPU が隣り合う4点をなめらかに混ぜるので、3×3 回読んだ時とほぼ同じぼけ方で、半分以下の重さ
    [unroll] for (int y = 0; y < 2; y++)
        [unroll] for (int x = 0; x < 2; x++)
            lit += shadowTex.SampleCmpLevelZero(samShadow, uv + (float2(x, y) - 0.5f) * ShadowParams.z, depth);
    return lit / 4.0f;
}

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
    c.rgb = lerp(c.rgb, float3(1, 1, 1), Extra.x);   // 3D_PS と同じ「白を混ぜる」
    c.rgb *= lerp(1.0f - ShadowParams.x, 1.0f, LitAmount(input.LightPos));
    c.rgb *= Lighting(input.WorldPos, Extra.y, Extra.z);   // 3D_PS と同じ点光源
    return c;
}
