// What rays see of the port: its finishes without their grain, in the light that the lamps throw at night. A ray cannot read the
// light field (PortNight.hlsli), so custom.z holds what falls on the five sides of a part and how warm it is (PortNight::around).
#include "quench/Surface.hlsli"
#include "BayLamps.hlsli"

#if defined(QUENCH_STAGE_FRAGMENT)
QuenchSurface portHit(QuenchSurfaceInput i) {
    QuenchSurface s = quenchStandardSurface(i);
    const float kind = quenchMaterial.params[0].x, gain = quenchMaterial.params[0].z;
    // The field lies where others have roughness and metal.
    if (gain < 0.) {
        s.roughness = quenchMaterial.surface.x;
        s.metallic = quenchMaterial.surface.y;
    }
    // A scan that is still loading, or that found no room among the pictures of the hits, is as dark as most of the others (estimate).
    if (!quenchHasTexture(0) && all(quenchMaterial.baseColor.rgb > .95)) s.albedo *= .3;
    if (i.custom.x < .5) return s;
    if (kind == 7.) s.emissive = 11. * i.color.rgb; // a lens, as in port.hlsl
    if (gain == 0.) return s;
    const float2 turn = quenchMaterial.params[1].xy;
    const float3 n = float3(dot(s.normal.xz, float2(turn.x, -turn.y)), s.normal.y, dot(s.normal.xz, turn.yx)); // in the frame of the plan
    const uint code = uint(i.custom.z);
    const uint3 side = uint3(code >> (n.x > 0. ? 20u : 16u), n.y > 0. ? code >> 12u : 0u, code >> (n.z > 0. ? 8u : 4u)) & 15u;
    const float3 share = float3(side) / 15.;
    const float3 colour = lerp(float3(.827, 1.031, 1.199), float3(1.792, .842, .233), float(code & 15u) / 15.); // as in PortNight.hlsli
    s.emissive = s.albedo * colour * (dot(n * n, share * share * share) * 400. * abs(gain) * bayDusk() / 3.14159265);
    return s;
}
#endif

#define QUENCH_SURFACE portHit
