// Ships: one sun with ray-traced soft shadows, shaded corners, and a pattern of fine plates that appears as you get closer.
import common;

[[vk::push_constant]] ConstantBuffer<ViewConstants> view : register(b0);
RaytracingAccelerationStructure world : register(t0);
struct PartBox { float4 low, high, colour; };       // colour.w: how much it covers the paint
StructuredBuffer<PartBox> parts : register(t1);     // the ship viewer's parts: engines and guns, zones, turrets

struct Vertex
{
    float3 position : POSITION;
    float4 normal : NORMAL;
    float4 colour : COLOR0;       // w: how much sky this corner sees
    float4 surface : COLOR1;      // roughness, metalness, glow, size of the fine plates (1 is 8 m)
    float4 row0 : TEXCOORD0;      // from here on per ship or turret: its axes and place, seen from the camera
    float4 row1 : TEXCOORD1;
    float4 row2 : TEXCOORD2;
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
};

[shader("vertex")]
Pixel vs_main(Vertex v)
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
    return o;
}

bool blocked(float3 from, float3 way, float reach)
{
    RayDesc r;
    r.Origin = from;
    r.Direction = way;
    r.TMin = 0;
    r.TMax = reach;
    RayQuery<RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH | RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(world, RAY_FLAG_NONE, 0xff, r);
    q.Proceed();
    return q.CommittedStatus() != COMMITTED_NOTHING;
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

// Rows of plates of uneven length in four sizes, each fading in once a plate covers a few pixels.
void plates(float3 at, float3 n, float unit, float pixel, inout float tone, inout float rough)
{
    float3 a = abs(n);
    float2 uv = a.x > a.y && a.x > a.z ? at.zy : a.y > a.z ? at.xz : at.xy;
    float cell = unit;
    for (int i = 0; i < 4; ++i, cell *= 0.29)
    {
        float seen = saturate(cell / pixel / 5 - 1);
        if (seen <= 0) break;
        float2 q = uv / cell + i * 7.31;
        float row = floor(q.y), wide = 0.45 + hash21(float2(row, i + 3.0)) * 0.9;
        q.x = q.x * wide + hash21(float2(row, i + 11.0)) * 5;
        float2 id = floor(q), f = frac(q);
        float edge = min(min(f.x, 1 - f.x) / wide, min(f.y, 1 - f.y)) * cell, gap = cell * 0.011, width = max(gap, pixel * 0.6);
        float seam = (1 - smoothstep(width * 0.5, width * 1.5, edge)) * (gap / width);
        float r = hash21(id + i * 17.0);
        tone *= 1 + ((r - 0.5) * 0.13 - seam * 0.55) * seen;
        rough += (hash21(id + 5.0) - 0.5) * 0.12 * seen;
        // Some plates carry a small vent or hatch.
        if (r > 0.9)
        {
            float2 c = abs(f - 0.5) * 2;
            float hatch = step(max(c.x, c.y), 0.55) * step(0.42, max(c.x, c.y)) + step(max(c.x, c.y), 0.42) * step(0.5, frac(f.y * 9)) * 0.7;
            tone *= 1 - hatch * 0.35 * saturate(seen * 2 - 1);
        }
    }
}

// How far a point is from a box; negative inside, counted from the nearest side.
float to_box(PartBox b, float3 at)
{
    float3 d = max(b.low.xyz - at, at - b.high.xyz);
    return max(d.x, max(d.y, d.z)) > 0 ? length(max(d, 0)) : max(d.x, max(d.y, d.z));
}

// The colour of the part a point belongs to: an engine or gun if it is inside its box, else the zone its triangle belongs to.
// A triangle that lies in several zones changes colour where their boxes meet.
float4 part_colour(float3 at, float pixel, int zone, bool whole, float3 n)
{
    int first = int(view.parts.x), end = int(view.parts.y);
    for (int i = 0; i < first; ++i)
        if (all(at >= parts[i].low.xyz) && all(at <= parts[i].high.xyz) && parts[i].colour.w > 0) return parts[i].colour;
    int mine = min(first + zone, end - 1);
    float best = to_box(parts[mine], at), second = 1e30;
    bool settled = whole || best <= 0;
    for (int k = first; k < end; ++k)
    {
        if (k == mine) continue;
        float far = to_box(parts[k], at);
        if (!settled && max(far, 0) < max(best, 0) - pixel * 0.1) { second = best; best = far; mine = k; } else second = min(second, far);
    }
    float4 colour = parts[mine].colour;
    float3 side = max(parts[mine].low.xyz - at, at - parts[mine].high.xyz) - step(0.8, abs(n)) * 1e6;  // a surface that lies along a side of its box is no border
    best = max(side.x, max(side.y, side.z));
    if (colour.w > 0.75 && best > -pixel * 1.5 && second < pixel * 1.5 && second > -pixel * 1.5) colour.rgb *= 0.25;  // a dark line along the border
    return colour;
}

[shader("fragment")]
float4 ps_main(Pixel p) : SV_Target
{
    float far = length(p.place);
    float3 to_eye = -p.place / far, n = dot(p.normal, p.normal) > 1e-8 ? normalize(p.normal) : to_eye;
    if (dot(n, to_eye) < 0) n = -n;
    float pixel = far * 2 * view.up.w / view.size_px.y / max(0.2, dot(n, to_eye));
    float tone = 1, rough = p.surface.x, metal = p.surface.y;
    if (p.surface.w > 0.01) plates(p.local, p.local_normal, p.surface.w * 8, pixel, tone, rough);
    float unit = max(p.surface.w * 8, 0.4);
    // Soot and wear: broad patches, streaks along the ship, and scuffs that show the metal under the paint.
    float dirt = noise(p.local / unit * 0.35) * 0.6 + noise(p.local / unit * float3(1.3, 0.5, 0.4)) * 0.4;
    float streaks = noise(p.local / unit * float3(5, 5, 0.6) + 40);
    tone *= 0.62 + 0.42 * dirt + 0.14 * streaks;
    float scuff = smoothstep(0.80, 0.90, noise(p.local / unit * 3.1 + 9) * 0.6 + noise(p.local / unit * 9 + 3) * 0.4) * saturate(unit / pixel / 30 - 0.3) * (p.surface.w > 0.01 ? 1 : 0);
    tone *= 1 - 0.45 * scuff;
    rough = clamp(rough + (dirt - 0.5) * 0.15, 0.05, 1);
    float3 paint = p.colour.rgb * tone * p.look.x;
    float plain = 0;
    if (p.look.w > 0)
    {
        float4 c = p.look.w >= 10 ? parts[int(p.look.w) - 10].colour : part_colour(p.local, pixel, p.zone, abs(p.zone_mix - p.zone) < 0.01, p.local_normal);
        plain = c.w;
        paint = lerp(paint, c.rgb * c.rgb * lerp(0.55, 1.1, saturate(dot(paint, 0.7))), c.w);
        metal *= 1 - c.w;
    }

    // Random but fixed for each pixel, so that a still picture stays still.
    float turn = frac(52.9829189 * frac(dot(floor(p.position.xy), float2(0.06711056, 0.00583715)))) * 6.2831853;
    float3 from = p.place + n * (p.look.z * 0.002 + far * 0.0004);
    float facing = dot(n, sun_direction), sun = 0;
    if (facing > 0)
    {
        float3 s = normalize(cross(sun_direction, float3(0.3, 0.1, 0.9))), t = cross(sun_direction, s);
        for (int i = 0; i < 4; ++i)
        {
            float a = turn + i * 2.399963, r = sqrt((i + 0.5) / 4) * 0.0047;  // the sun is half a degree wide
            if (!blocked(from, normalize(sun_direction + (s * cos(a) + t * sin(a)) * r), 60000)) sun += 0.25;
        }
    }
    float open = 0;
    {
        float3 s = normalize(cross(n, abs(n.y) < 0.9 ? float3(0, 1, 0) : float3(1, 0, 0))), t = cross(n, s);
        for (int i = 0; i < 4; ++i)
        {
            float a = turn + i * 2.399963, r = sqrt((i + 0.5) / 4);
            if (!blocked(from, normalize((s * cos(a) + t * sin(a)) * r + n * sqrt(1 - r * r)), p.look.z)) open += 0.25;
        }
    }
    open *= p.colour.a;

    float3 dark = lerp(0.04, paint, metal), matt = paint * (1 - metal);
    float3 half_ = normalize(sun_direction + to_eye);
    float nh = saturate(dot(n, half_)), nv = clamp(dot(n, to_eye), 0.05, 1), nl = saturate(facing), a2 = pow(max(0.08, rough), 4);
    float spread = a2 / (3.14159 * pow(nh * nh * (a2 - 1) + 1, 2)), k = pow(rough + 1, 2) / 8;
    float3 shine = spread * (dark + (1 - dark) * pow(1 - saturate(dot(half_, to_eye)), 5)) / (4 * (nl * (1 - k) + k) * (nv * (1 - k) + k));
    float3 light = (matt + min(shine, 12)) * nl * sun * sun_colour * 1.75;
    // What little light space gives: the sky, light thrown back by the hull itself, and a weak rim so that shapes stay readable.
    float3 rest = float3(0.065, 0.078, 0.108) * (0.8 + 0.2 * n.y) + sun_colour * 0.08 * saturate(0.4 - 0.6 * facing);
    light += (matt + dark * 0.6) * rest * open;
    light += paint * plain * 0.35 * (0.35 + 0.65 * open) * (0.75 + 0.25 * dot(n, to_eye));  // coloured parts stay readable in the shade
    light += dark * pow(1 - nv, 4) * 0.05 * open;
    light += p.colour.rgb * p.surface.z * 9 * p.look.y * saturate(p.look.z * 0.035 / pixel);  // lamps far smaller than a pixel would only sparkle
    return float4(all(isfinite(light)) ? clamp(light, 0, 40) : 0, 1);
}
