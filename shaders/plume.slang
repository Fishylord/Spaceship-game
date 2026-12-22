// Engine flames and thruster puffs: one stretched glow along the exhaust and one round glow at the nozzle.
import common;

[[vk::push_constant]] ConstantBuffer<ViewConstants> view : register(b0);

struct Pixel
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    nointerpolation float3 colour : COLOR0;
    nointerpolation float round : TEXCOORD1;
};

[shader("vertex")]
Pixel vs_main(uint i : SV_VertexID, float4 place : POSITION, float4 along : TEXCOORD, float4 colour : COLOR)  // place.w: radius, along.w: 1 for the round one
{
    float2 uv = float2(i & 1, i >> 1);
    float3 to_eye = normalize(-place.xyz);
    float3 p;
    if (along.w > 0.5)
    {
        p = place.xyz + (view.right.xyz * (uv.x * 2 - 1) + view.up.xyz * (uv.y * 2 - 1)) * place.w + to_eye * place.w * 0.4;
    }
    else
    {
        float3 side = cross(along.xyz, to_eye);
        side = length(side) > 1e-4 ? normalize(side) : view.right.xyz;
        p = place.xyz + along.xyz * uv.x + side * (uv.y * 2 - 1) * place.w;
    }
    Pixel o;
    o.position = project(view, p);
    o.uv = uv;
    o.colour = colour.rgb;
    o.round = along.w;
    return o;
}

[shader("fragment")]
float4 ps_main(Pixel p) : SV_Target
{
    float light;
    if (p.round > 0.5) light = pow(saturate(1 - length(p.uv * 2 - 1)), 2);
    else
    {
        float across = abs(p.uv.y * 2 - 1), width = lerp(1.0, 0.25, p.uv.x);
        light = pow(saturate(1 - across / width), 1.5) * pow(1 - p.uv.x, 1.3);
    }
    return float4(p.colour * light, 0);
}
