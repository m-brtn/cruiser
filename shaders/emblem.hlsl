// The studio sign uses Saltwind's upright print surface. Keep the emblem in
// its texture, including the edge normal, roughness and signed distance.
#define QUENCH_SURFACE_LOCAL
#include "quench/Surface.hlsli"

#if defined(QUENCH_STAGE_FRAGMENT)
QuenchSurface sails(QuenchSurfaceInput i) {
    // The exported yard-flag has its origin at the foot of the print.
    const float2 uv = float2(.5 + i.local.x / 3.6, 1 - i.local.y / 2.1);
    const float4 front = quenchTexture0.Sample(quenchSampler0, uv);
    const float distance = (front.a - .5) * 6;
    // Cast through the relief along the view ray. Its return is narrower
    // than the gap between the two sails for the whole camera move.
    const float3 view = mul(i.axes, i.view);
    const float2 back = uv + 2.6 * float2(-view.x, view.y) / (max(view.z, .6) * float2(48, 31));
    // Sample the length of the edge as well as both ends, including the pointed tip.
    float coverage = front.a;
    [unroll] for (int slice = 1; slice <= 6; ++slice)
        coverage = max(coverage, quenchTexture0.Sample(quenchSampler0, lerp(uv, back, slice / 6.)).a);
    const float2 edge = front.rg * 2 - 1;
    const float bevel = 1 - smoothstep(0, .42, distance);
    const float3 n = normalize(float3(edge * bevel, 1 - bevel));
    const float face = smoothstep(-.02, .34, distance);
    QuenchSurface s = (QuenchSurface)0;
    s.normal = mul(n, i.axes);
    s.opacity = coverage;
    s.roughness = front.b;
    s.metallic = .42;
    s.albedo = lerp(float3(.035,.22,.19), float3(.24,.96,.69), face);
    s.emissive = s.albedo * .12;
    s.occlusion = 1;
    s.anisotropyDirection = i.axes[0];
    return s;
}
#endif

#define QUENCH_SURFACE sails
#include "quench/SurfaceEntries.hlsli"
