Texture2D gScene : register(t0);
SamplerState gLinear : register(s0);

struct VSOutput
{
    float4 Position : SV_Position;
    float2 TexCoord : TEXCOORD;
};

VSOutput VSMain(uint id : SV_VertexID)
{
    VSOutput output;

    float2 uv = float2((id << 1) & 2, id & 2);
    output.TexCoord = uv;

    output.Position = float4(uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f, 0.0f, 1.0f);
    return output;
}

float4 PSMain(VSOutput input) : SV_Target
{
    float3 color = gScene.Sample(gLinear, input.TexCoord).rgb;

    if (input.TexCoord.x > 0.5f)
    {
        float gray = dot(color, float3(0.2126f, 0.7152f, 0.0722f));
        color = gray;
    }

    if (abs(input.TexCoord.x - 0.5f) < 0.0008f)
    {
        color = float3(1.0f, 0.6f, 0.1f);
    }

    return float4(color, 1.0f);
}
