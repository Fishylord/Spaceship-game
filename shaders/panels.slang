// Developer panels.
struct Screen { float2 scale; float2 shift; };
[[vk::push_constant]] ConstantBuffer<Screen> screen : register(b0);
Texture2D picture : register(t0);
SamplerState smooth : register(s0);

struct Vertex
{
    float2 position : POSITION;
    float2 uv : TEXCOORD0;
    float4 colour : COLOR0;
};
struct Pixel
{
    float4 position : SV_Position;
    float4 colour : COLOR0;
    float2 uv : TEXCOORD0;
};

[shader("vertex")]
Pixel vs_main(Vertex v)
{
    Pixel o;
    o.position = float4(v.position * screen.scale + screen.shift, 0, 1);
    o.colour = v.colour;
    o.uv = v.uv;
    return o;
}

[shader("fragment")]
float4 ps_main(Pixel p) : SV_Target
{
    return p.colour * picture.Sample(smooth, p.uv);
}
