// Halves a picture, for the glow round bright things.
import common;

struct Constants { float2 pixel; float first; float unused; };
[[vk::push_constant]] ConstantBuffer<Constants> c : register(b0);
Texture2D<float4> source : register(t0);
SamplerState smooth_ : register(s0);

struct Pixel { float4 position : SV_Position; float2 uv : TEXCOORD0; };
[shader("vertex")]
Pixel vs_main(uint i : SV_VertexID)
{
    Pixel o;
    o.uv = float2((i << 1) & 2, i & 2);
    o.position = float4(o.uv * float2(2, -2) + float2(-1, 1), 0, 1);
    return o;
}

float3 take(float2 uv)
{
    float3 v = max(source.SampleLevel(smooth_, uv, 0).rgb, 0);
    return c.first > 0.5 ? v / (1 + max(v.r, max(v.g, v.b))) : v;  // so that single bright pixels do not flicker
}

[shader("fragment")]
float4 ps_main(Pixel p) : SV_Target
{
    float3 sum = take(p.uv) * 4;
    for (int i = 0; i < 4; ++i)
    {
        float2 d = float2((i & 1) * 2 - 1, (i >> 1) * 2 - 1) * c.pixel;
        sum += take(p.uv + d) + take(p.uv + d * 2) * 0.5;
    }
    sum /= 10;
    if (c.first > 0.5) sum = sum / max(0.02, 1 - max(sum.r, max(sum.g, sum.b)));
    return float4(sum, 1);
}
