// What the passes that draw hulls share: their vertices, and which part of a broken ship is still there.
import common;

[[vk::push_constant]] ConstantBuffer<ViewConstants> view : register(b0);
struct PartBox { float4 low, high, colour; };       // colour.w: how much it covers the paint
StructuredBuffer<PartBox> parts : register(t1);     // the ship viewer's parts: engines and guns, zones, turrets
StructuredBuffer<PartBox> zones : register(t3);     // the zones of ships that have lost some

struct Vertex
{
    float3 position : POSITION;
    float4 normal : NORMAL;
    float4 colour : COLOR0;       // w: how much sky this corner sees
    float4 surface : COLOR1;      // roughness, metalness, glow, size of the fine plates (1 is 8 m)
    float4 row0 : TEXCOORD0;      // from here on per ship or turret: its axes and place, seen from the camera
    float4 row1 : TEXCOORD1;
    float4 row2 : TEXCOORD2;
    uint4 state : STATE;          // of a ship that has lost zones: 1 + first row in `zones`, their number, and a bit for each one that is gone
    float4 look : TEXCOORD3;      // brightness of the paint, brightness of its lamps, reach of corner shading in metres, how to colour it (see add_ships)
};
struct Pixel
{
    precise float4 position : SV_Position;  // the depth pass must land on the very same depths
    centroid float3 place : TEXCOORD0;
    centroid float3 local : TEXCOORD1;
    nointerpolation float4 look : TEXCOORD2;
    float3 normal : NORMAL;
    float3 local_normal : TEXCOORD3;
    float4 colour : COLOR0;
    float4 surface : COLOR1;
    nointerpolation int zone : TEXCOORD4;
    float zone_mix : TEXCOORD5;   // the same as zone if all three corners are in one zone
    centroid float3 from_eye : TEXCOORD6;  // in the ship's own frame
    nointerpolation uint4 state : STATE;
    nointerpolation float3 right : TEXCOORD7;  // two axes of the ship, or of the turret
    nointerpolation float3 up : TEXCOORD8;
};

Pixel hull_vertex(Vertex v)
{
    float4 p = float4(v.position, 1);
    if (v.look.w == 3)  // solid shapes: every body belongs to a zone, and moves with it when the ship is pulled apart
    {
        int row = int(view.parts.x) + int(round(v.normal.w * 127));
        float3 middle = (parts[row].low.xyz + parts[row].high.xyz) * 0.5;
        p.xyz += middle * float3(1, 1.6, 1) * view.streak.w;
        v.look.w = 10 + row;
    }
    Pixel o;
    o.place = float3(dot(v.row0, p), dot(v.row1, p), dot(v.row2, p));
    o.normal = float3(dot(v.row0.xyz, v.normal.xyz), dot(v.row1.xyz, v.normal.xyz), dot(v.row2.xyz, v.normal.xyz));
    o.position = project(view, o.place);
    o.local = v.position;
    o.local_normal = v.normal.xyz;
    o.colour = float4(pow(v.colour.rgb, 2.2), v.colour.a);
    o.surface = v.surface;
    o.look = v.look;
    o.zone = int(round(v.normal.w * 127));
    o.zone_mix = v.normal.w * 127;
    float3 t = float3(v.row0.w, v.row1.w, v.row2.w);
    o.from_eye = v.position + float3(dot(float3(v.row0.x, v.row1.x, v.row2.x), t), dot(float3(v.row0.y, v.row1.y, v.row2.y), t), dot(float3(v.row0.z, v.row1.z, v.row2.z), t));
    o.state = v.state;
    o.right = float3(v.row0.x, v.row1.x, v.row2.x);
    o.up = float3(v.row0.y, v.row1.y, v.row2.y);
    return o;
}

float hash21(float2 p) { p = frac(p * float2(123.34, 456.21)); p += dot(p, p + 45.32); return frac(p.x * p.y); }

float noise(float3 p)
{
    float3 i = floor(p), f = frac(p);
    f = f * f * (3 - 2 * f);
    float n[8];
    for (int k = 0; k < 8; ++k) n[k] = hash33(i + float3(k & 1, (k >> 1) & 1, k >> 2)).x;
    return lerp(lerp(lerp(n[0], n[1], f.x), lerp(n[2], n[3], f.x), f.y), lerp(lerp(n[4], n[5], f.x), lerp(n[6], n[7], f.x), f.y), f.z);
}

// How far a point is from a box; negative inside, counted from the nearest side.
float to_box(PartBox b, float3 at)
{
    float3 d = max(b.low.xyz - at, at - b.high.xyz);
    return max(d.x, max(d.y, d.z)) > 0 ? length(max(d, 0)) : max(d.x, max(d.y, d.z));
}

// Whether this spot has broken off with its zone. The border between two zones is torn, not cut, and the same for both pieces.
bool broken_off(Pixel p)
{
    if (p.state.x == 0) return false;
    float rough = p.look.z * 0.16;
    float3 at = p.local + (float3(noise(p.local / rough), noise(p.local / rough + 31), noise(p.local / rough + 67)) - 0.5) * rough * 2.4 + (hash33(floor(p.local / rough * 5)) - 0.5) * rough * 0.5;
    int first = int(p.state.x) - 1, count = int(p.state.y), mine = min(p.zone, count - 1);
    bool whole = abs(p.zone_mix - p.zone) < 0.01;
    float own = to_box(zones[first + mine], at);
    if (!(whole && (own <= 0 || to_box(zones[first + mine], p.local) > rough * 2)))
        for (int i = 0; i < count; ++i)
        {
            float far = to_box(zones[first + i], at);
            if (far < own - rough * 0.02) { own = far; mine = i; }
        }
    return ((mine < 32 ? p.state.z >> mine : p.state.w >> (mine - 32)) & 1) != 0;
}
