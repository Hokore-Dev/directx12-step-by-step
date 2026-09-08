cbuffer ObjectConstants : register(b0)
{
    float4x4 gWorld;
    float4x4 gWorldViewProj;
    float4   gTexTransform;
    float    gSamplerIndex;
    float    gShininess;
    float    gSpecularStrength;
    float    gPad;
};

cbuffer PassConstants : register(b1)
{
    float3   gLightDirection;
    float    gPassPad0;
    float3   gLightColor;
    float    gPassPad1;
    float3   gAmbient;
    float    gPassPad2;
    float3   gEyePosition;
    float    gPassPad3;
    float4x4 gShadowTransform;
    float4x4 gLightViewProj;
};

Texture2D gDiffuse   : register(t0);
Texture2D gShadowMap : register(t1);

SamplerState gWrap   : register(s0);
SamplerState gMirror : register(s1);
SamplerState gClamp  : register(s2);
SamplerState gBorder : register(s3);

SamplerComparisonState gShadowSampler : register(s4);

struct VSInput
{
    float3 Position : POSITION;
    float3 Normal   : NORMAL;
    float2 TexCoord : TEXCOORD;
    float4 Color    : COLOR;
};

struct VSOutput
{
    float4 Position  : SV_Position;
    float3 PositionW : POSITION;
    float3 NormalW   : NORMAL;
    float2 TexCoord  : TEXCOORD;
    float4 Color     : COLOR;
};

VSOutput VSMain(VSInput input)
{
    VSOutput output;
    float4 world = mul(float4(input.Position, 1.0f), gWorld);

    output.PositionW = world.xyz;
    output.Position = mul(float4(input.Position, 1.0f), gWorldViewProj);
    output.NormalW = mul(input.Normal, (float3x3)gWorld);
    output.TexCoord = input.TexCoord * gTexTransform.xy + gTexTransform.zw;
    output.Color = input.Color;
    return output;
}

float ShadowFactor(float3 positionW, float3 n, float3 l)
{
    float slope = 1.0f - saturate(dot(n, l));
    float3 offset = positionW + n * (0.02f + 0.15f * slope);

    float4 lightSpace = mul(float4(offset, 1.0f), gShadowTransform);

    lightSpace.xyz /= lightSpace.w;

    if (lightSpace.z > 1.0f)
    {
        return 1.0f;
    }

    return gShadowMap.SampleCmpLevelZero(gShadowSampler, lightSpace.xy, lightSpace.z);
}

float4 PSMain(VSOutput input) : SV_Target
{
    float4 texColor;
    if (gSamplerIndex < 0.5f)      { texColor = gDiffuse.Sample(gWrap, input.TexCoord); }
    else if (gSamplerIndex < 1.5f) { texColor = gDiffuse.Sample(gMirror, input.TexCoord); }
    else if (gSamplerIndex < 2.5f) { texColor = gDiffuse.Sample(gClamp, input.TexCoord); }
    else                           { texColor = gDiffuse.Sample(gBorder, input.TexCoord); }

    float3 n = normalize(input.NormalW);
    float3 l = normalize(-gLightDirection);
    float3 v = normalize(gEyePosition - input.PositionW);

    float lambert = max(dot(n, l), 0.0f);

    float3 h = normalize(l + v);
    float specular = pow(max(dot(n, h), 0.0f), gShininess);
    specular *= (lambert > 0.0f) ? 1.0f : 0.0f;

    float shadow = ShadowFactor(input.PositionW, n, l);

    float3 diffuse = gLightColor * lambert * shadow;
    float3 spec = gLightColor * specular * gSpecularStrength * shadow;

    float3 color = texColor.rgb * (gAmbient + diffuse) + spec;
    return float4(color, texColor.a);
}
