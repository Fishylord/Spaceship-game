// The depth of ships that have lost zones: as in the first pass over whole ones, but without what is gone.
import common;
import hull;

[shader("vertex")]
Pixel vs_main(Vertex v) { return hull_vertex(v); }

[shader("fragment")]
float4 ps_main(Pixel p) : SV_Target { if (broken_off(p)) discard; return 0; }
