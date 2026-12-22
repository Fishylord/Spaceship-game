// Plain coloured boxes with one sun. Thrown away in M2.
import common;

struct ShipConstants
{
    float4 row0, row1, row2;    // ship axes to camera-relative system axes
    float4 to_clip_x, to_clip_y, to_clip_z;
    float near;
    float3 tint;
};
[[vk::push_constant]] ConstantBuffer<ShipConstants> ship : register(b0);

struct Vertex
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    float4 colour : COLOR0;
};
struct Pixel
{
    float4 position : SV_Position;
    float3 normal : NORMAL;
    float3 colour : COLOR0;
    float3 place : TEXCOORD0;
};

[shader("vertex")]
Pixel vs_main(Vertex v)
{
    float4 p = float4(v.position, 1);
    Pixel o;
    o.place = float3(dot(ship.row0, p), dot(ship.row1, p), dot(ship.row2, p));
    o.normal = float3(dot(ship.row0.xyz, v.normal), dot(ship.row1.xyz, v.normal), dot(ship.row2.xyz, v.normal));
    o.position = float4(dot(ship.to_clip_x.xyz, o.place), dot(ship.to_clip_y.xyz, o.place), ship.near, dot(ship.to_clip_z.xyz, o.place));
    o.colour = v.colour.rgb * v.colour.rgb * ship.tint;  // close enough to linear light
    return o;
}

[shader("fragment")]
float4 ps_main(Pixel p) : SV_Target
{
    float3 n = normalize(p.normal), to_eye = normalize(-p.place);
    float sun = saturate(dot(n, sun_direction));
    float3 light = sun_colour * sun + float3(0.05, 0.065, 0.09) * (0.7 + 0.3 * n.y) + float3(0.02, 0.02, 0.03) * saturate(dot(n, to_eye));
    float shine = pow(saturate(dot(n, normalize(sun_direction + to_eye))), 40) * 0.25 * sun;
    return float4(to_srgb(p.colour * light + shine), 1);
}
