// The first thing this engine ever drew. Change a colour and save: the running game shows it at once.
import common;

[[vk::push_constant]] ConstantBuffer<ViewConstants> view : register(b0);

struct Pixel
{
    float4 position : SV_Position;
    float3 colour : COLOR0;
};

[shader("vertex")]
Pixel vs_main(uint i : SV_VertexID)
{
    static const float2 corner[3] = { float2(0, 0.62), float2(0.54, -0.34), float2(-0.54, -0.34) };
    static const float3 colour[3] = { float3(1.0, 0.25, 0.05), float3(0.05, 0.45, 1.0), float3(0.1, 0.9, 0.35) };
    Pixel o;
    o.position = float4(corner[i].x / view.aspect, corner[i].y, 0, 1);
    o.colour = colour[i];
    return o;
}

[shader("fragment")]
float4 ps_main(Pixel p) : SV_Target
{
    return float4(to_srgb(p.colour), 1);
}
