cbuffer ObjectConstants : register(b0)
{
    float4x4 gWorld;
    float4x4 gWorldViewProj;
};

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
    float3 n = normalize(input.NormalW);

    float3 color = n * 0.5f + 0.5f;
    return float4(color, 1.0f);
}
