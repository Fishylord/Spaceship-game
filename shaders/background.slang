// Placeholder sky for M0: a few stars and a faint glow. M1 replaces it.
import common;

[[vk::push_constant]] ConstantBuffer<ViewConstants> view : register(b0);

struct Pixel
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};

[shader("vertex")]
Pixel vs_main(uint i : SV_VertexID)
{
    Pixel o;
    o.uv = float2((i << 1) & 2, i & 2);
    o.position = float4(o.uv * float2(2, -2) + float2(-1, 1), 0, 1);
    return o;
}

float stars(float2 p, float cells, float share)
{
    float2 cell = floor(p * cells), inside = frac(p * cells) - 0.5;
    float pick = hash21(cell);
    if (pick > share) return 0;
    float2 shift = (float2(hash21(cell + 7.1), hash21(cell + 3.7)) - 0.5) * 0.7;
    float size = 0.03 + 0.05 * hash21(cell + 1.3);
    return smoothstep(size, 0, length(inside - shift)) * (0.3 + 0.7 * hash21(cell + 9.2));
}

[shader("fragment")]
float4 ps_main(Pixel p) : SV_Target
{
    float2 q = float2(p.uv.x * view.aspect, p.uv.y);
    float3 colour = lerp(float3(0.0015, 0.003, 0.008), float3(0.006, 0.009, 0.02), p.uv.y);
    colour += float3(0.012, 0.007, 0.02) * exp(-6 * pow(abs(q.y - 0.35 - 0.18 * q.x), 2) * 8);
    colour += stars(q, 40, 0.10) * float3(1.0, 0.95, 0.85);
    colour += stars(q + 3.3, 95, 0.10) * float3(0.55, 0.65, 0.9) * 0.6;
    return float4(to_srgb(colour), 1);
}
