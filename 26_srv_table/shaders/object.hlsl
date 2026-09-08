cbuffer ObjectConstants : register(b0)
{
    float4x4 gWorld;
    float4x4 gWorldViewProj;
};

Texture2D gDiffuse : register(t0);

SamplerState gSampler : register(s0);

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
    output.TexCoord = input.TexCoord;
    output.Color = input.Color;
    return output;
}

float4 PSMain(VSOutput input) : SV_Target
{
    float4 texColor = gDiffuse.Sample(gSampler, input.TexCoord);

    return texColor;
}
