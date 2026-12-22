// Specks around the camera that stream past, stretched by speed. They show motion where there is nothing else to see.
import common;

[[vk::push_constant]] ConstantBuffer<ViewConstants> view : register(b0);

struct Pixel
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    float light : TEXCOORD1;
};

[shader("vertex")]
Pixel vs_main(uint i : SV_VertexID, uint n : SV_InstanceID)
{
    float box = view.dust.w;
    float3 p = (frac(hash33(float3(n, n * 3 + 1, 7)) - view.dust.xyz / box) - 0.5) * box;
    float4 a = project(view, p), b = project(view, p + view.streak.xyz);
    Pixel o;
    o.uv = float2(i & 1, i >> 1) * 2 - 1;
    o.light = saturate(1 - length(p) / (box * 0.5)) * saturate(length(p) / 6 - 0.4);
    o.position = float4(0, 0, 0, -1);
    if (a.w < 0.5 || b.w < 0.5) return o;
    float2 sa = a.xy / a.w * view.size_px * 0.5, sb = b.xy / b.w * view.size_px * 0.5;
    float2 along = sb - sa;
    float stretch = length(along);
    along = stretch > 0.01 ? along / stretch : float2(1, 0);
    float width = max(0.7, 0.012 / view.up.w * view.size_px.y * 0.5 / a.w);
    o.light *= 1 / (1 + stretch / 30);
    float2 s = lerp(sa, sb, o.uv.x * 0.5 + 0.5) + along * o.uv.x * width + float2(-along.y, along.x) * o.uv.y * width;
    o.position = float4(s / (view.size_px * 0.5) * a.w, a.z, a.w);
    return o;
}

[shader("fragment")]
float4 ps_main(Pixel p) : SV_Target
{
    float soft = saturate(1 - abs(p.uv.y)) * saturate((1 - abs(p.uv.x)) * 8);
    return float4(float3(0.30, 0.38, 0.48) * soft * p.light * p.light, 0);
}
