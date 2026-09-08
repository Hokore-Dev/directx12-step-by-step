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

struct VSInput
{
    float3 Position : POSITION;
    float3 Normal   : NORMAL;
    float2 TexCoord : TEXCOORD;
    float4 Color    : COLOR;
};

float4 VSMain(VSInput input) : SV_Position
{
    float4 world = mul(float4(input.Position, 1.0f), gWorld);
    return mul(world, gLightViewProj);
}
