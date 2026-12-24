// Ships drawn as light: where a commander would put them. Bright at the edges, with thin lines running down them.
import common;
import hull;

[shader("vertex")]
Pixel vs_main(Vertex v) { return hull_vertex(v); }

[shader("fragment")]
float4 ps_main(Pixel p) : SV_Target
{
    float3 n = normalize(p.normal), eye = normalize(-p.place);
    float edge = pow(1 - abs(dot(n, eye)), 2.2);
    float shape = 0.05 + 0.15 * saturate(dot(n, normalize(float3(0.4, 0.8, 0.3))) * 0.5 + 0.5);
    // Lines a few pixels apart, whatever the size of the ship.
    float lines = 0.72 + 0.28 * smoothstep(0.25, 0.75, abs(frac(p.position.y / 5) * 2 - 1));
    return float4(p.look.rgb * (shape + edge * 1.25) * lines * 1.5, 0);
}
