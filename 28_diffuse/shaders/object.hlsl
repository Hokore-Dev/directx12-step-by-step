cbuffer ObjectConstants : register(b0)
{
    float4x4 gWorld;
    float4x4 gWorldViewProj;
    float4   gTexTransform;
    float    gSamplerIndex;
    float3   gPad;
};

cbuffer PassConstants : register(b1)
{
    float3 gLightDirection;
    float  gPassPad0;
    float3 gLightColor;
    float  gPassPad1;
    float3 gAmbient;
    float  gPassPad2;
};

Texture2D gDiffuse : register(t0);
SamplerState gWrap   : register(s0);
SamplerState gMirror : register(s1);
SamplerState gClamp  : register(s2);
SamplerState gBorder : register(s3);

struct VSInput
{
    float3 Position : POSITION;
    float3 Normal   : NORMAL;
    float2 TexCoord : TEXCOORD;
    float4 Color    : COLOR;
};

struct VSOutput
{
    float4 Position : SV_Position;
    float3 NormalW  : NORMAL;
    float2 TexCoord : TEXCOORD;
    float4 Color    : COLOR;
};

VSOutput VSMain(VSInput input)
{
    VSOutput output;
    output.Position = mul(float4(input.Position, 1.0f), gWorldViewProj);
    output.NormalW = mul(input.Normal, (float3x3)gWorld);
    output.TexCoord = input.TexCoord * gTexTransform.xy + gTexTransform.zw;
    output.Color = input.Color;
    return output;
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

    float lambert = max(dot(n, l), 0.0f);

    float3 lighting = gAmbient + gLightColor * lambert;

    return float4(texColor.rgb * lighting, texColor.a);
}
