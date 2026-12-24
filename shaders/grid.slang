// A flat grid through the origin of the star system, so that speed and distance can be seen. Lines every 100 m and 1 km, and in the command
// view (strength 2) every 10 km as well.
import common;

[[vk::push_constant]] ConstantBuffer<ViewConstants> view : register(b0);

[shader("vertex")]
FullScreen vs_main(uint i : SV_VertexID) { return full_screen(view, i); }

float lines(float2 p, float2 width)
{
    float2 away = abs(frac(p - 0.5) - 0.5) / max(width, 1e-6);
    float2 line_ = saturate(1.2 - away) * saturate(0.35 / max(width, 1e-6));  // fades out where lines would blur together
    return max(line_.x, line_.y);
}

struct Out { float4 colour : SV_Target; float depth : SV_Depth; };

[shader("fragment")]
Out ps_main(FullScreen p)
{
    Out o;
    float t = -view.grid.y / p.ray.y;  // in depths, since the ray's forward part is 1
    float2 at = view.grid.xz + p.ray.xz * t;
    float2 width = fwidth(at);
    bool wide = view.grid.w > 1;
    if (t <= view.forward.w || t > (wide ? 400000 : 60000)) discard;
    float far = length(p.ray) * t;
    float light = lines(at / 100, width / 100) * 0.35 * exp(-far / 2500) + lines(at / 1000, width / 1000) * exp(-far / (wide ? 40000 : 14000)) + (wide ? lines(at / 10000, width / 10000) * exp(-far / 160000) : 0);
    float near_plane = saturate(abs(view.grid.y) / 6);
    o.colour = float4(float3(0.05, 0.16, 0.30) * light * light * (wide ? 0.32 : view.grid.w) * near_plane, 0);
    o.depth = view.forward.w / t;
    return o;
}
