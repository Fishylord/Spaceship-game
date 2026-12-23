// Shared by every shader.

// Values every view gets. Must match ViewConstants in engine/renderer.cpp. Everything is relative to the camera.
struct ViewConstants
{
    float4 right;       // w: tangent of half the width of the view
    float4 up;          // w: tangent of half its height
    float4 forward;     // w: near distance
    float4 grid;        // camera place within one grid tile: x, height, z; w: strength
    float4 dust;        // camera place within one dust box; w: size of the box
    float4 streak;      // how far things seem to move while the picture is taken
    float2 size_px;
    float2 parts;       // the ship viewer: first row of the zones in its table of parts, and first row after them
};

static const float3 sun_direction = normalize(float3(0.55, 0.62, 0.35));
static const float3 sun_colour = float3(1.0, 0.95, 0.88) * 1.15;

// Turns light amounts into the values a monitor expects.
float3 to_srgb(float3 c)
{
    c = saturate(c);
    return select(c <= 0.0031308, c * 12.92, 1.055 * pow(c, 1.0 / 2.4) - 0.055);
}

float hash11(float n) { return frac(sin(n * 127.1) * 43758.5453); }

float3 hash33(float3 p)
{
    p = frac(p * float3(0.1031, 0.1030, 0.0973));
    p += dot(p, p.yxz + 33.33);
    return frac((p.xxy + p.yxx) * p.zyx);
}

// The faint light of space from each direction, in broad strokes: the glow round the sun, the galaxy, and two clouds of gas far away.
// The sky draws it with its detail; hulls are lit by it and mirror it.
static const float3 galaxy_pole = normalize(float3(0.35, 0.8, -0.45)), cloud_blue = normalize(float3(-0.75, 0.05, -0.65)), cloud_red = normalize(float3(0.55, -0.35, -0.75));
float3 space_light(float3 d)
{
    float across = dot(d, galaxy_pole), s = saturate(dot(d, sun_direction));
    return float3(0.0030, 0.0042, 0.0075)
         + exp(-7 * across * across) * float3(0.016, 0.015, 0.020)
         + pow(saturate(dot(d, cloud_blue)), 5) * float3(0.007, 0.019, 0.040)
         + pow(saturate(dot(d, cloud_red)), 7) * float3(0.028, 0.013, 0.019)
         + sun_colour * (pow(s, 5) * 0.018 + pow(s, 40) * 0.05);
}

// From a place relative to the camera to the screen. Depth is 1 at the near distance and 0 infinitely far away.
float4 project(ViewConstants v, float3 p)
{
    float z = dot(p, v.forward.xyz);
    return float4(dot(p, v.right.xyz) / v.right.w, dot(p, v.up.xyz) / v.up.w, v.forward.w, z);
}

struct FullScreen
{
    float4 position : SV_Position;
    float3 ray : TEXCOORD0;
};
FullScreen full_screen(ViewConstants v, uint i)
{
    float2 uv = float2((i << 1) & 2, i & 2) * float2(2, -2) + float2(-1, 1);
    FullScreen o;
    o.position = float4(uv, 0, 1);
    o.ray = v.forward.xyz + v.right.xyz * uv.x * v.right.w + v.up.xyz * uv.y * v.up.w;
    return o;
}
