// Turns light into the picture on the screen: adds the glow, then fits the range of light to the monitor as film does.
import common;

struct Constants { float2 pixel; float glow; float exposure; };
[[vk::push_constant]] ConstantBuffer<Constants> c : register(b0);
Texture2D<float4> scene : register(t0);
Texture2D<float4> glow1 : register(t1);
Texture2D<float4> glow2 : register(t2);
Texture2D<float4> glow3 : register(t3);
Texture2D<float4> glow4 : register(t4);
Texture2D<float4> glow5 : register(t5);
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

float3 soft(Texture2D<float4> t, float2 uv, float size)
{
    float2 d = c.pixel * size * 0.75;
    return (t.SampleLevel(smooth_, uv + d * float2(-1, -1), 0).rgb + t.SampleLevel(smooth_, uv + d * float2(1, -1), 0).rgb + t.SampleLevel(smooth_, uv + d * float2(-1, 1), 0).rgb + t.SampleLevel(smooth_, uv + d, 0).rgb) * 0.25;
}

[shader("fragment")]
float4 ps_main(Pixel p) : SV_Target
{
    float3 light = scene.Load(int3(p.position.xy, 0)).rgb;
    float3 glow = soft(glow1, p.uv, 2) * 0.30 + soft(glow2, p.uv, 4) * 0.25 + soft(glow3, p.uv, 8) * 0.20 + soft(glow4, p.uv, 16) * 0.15 + soft(glow5, p.uv, 32) * 0.10;
    light = lerp(light, glow, c.glow) * c.exposure;
    light = max(lerp(dot(light, float3(0.2126, 0.7152, 0.0722)), light, 0.86), 0);  // the film curve below makes colours stronger
    float3 film = light * (2.51 * light + 0.03) / (light * (2.43 * light + 0.59) + 0.14);
    float grain = (frac(52.9829189 * frac(dot(p.position.xy, float2(0.06711056, 0.00583715)))) - 0.5) / 255;  // hides steps in dark gradients
    return float4(to_srgb(film) + grain, 1);
}
