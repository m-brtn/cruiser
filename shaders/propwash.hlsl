// Rafts of foam that drift off a wake in the strategy view: flat quads on the water.
// custom = the water's drift (m, x and z), -1 - age in lifetimes, opacity.
#define QUENCH_SURFACE_NO_RAIN
#define QUENCH_SURFACE_NO_SNOW
#include "quench/Surface.hlsli"

#if defined(QUENCH_STAGE_FRAGMENT)
QuenchSurface propWash(QuenchSurfaceInput i) {
    QuenchSurface s = quenchStandardSurface(i);
    // Sample the water's advected coordinates so neighbouring rafts agree on the shape of the froth.
    const float2 q = 2.0*i.uv - 1.0;
    const float life = saturate(-1.0 - i.custom.z);
    const float2 p = i.world.xz - i.custom.xy;
    // Deform the same water-space pattern across overlapping parcels.
    // Old bubbles survive in streaks between the expanding clear patches.
    const float2 eddy = float2(valueNoise(p*0.32 + 0.63*life),
                               valueNoise(p.yx*0.27 - 0.74*life + 19.0)) - 0.5;
    const float2 st = p + eddy * (0.25 + 2.8*life);
    const float coarse = valueNoise(st*0.88);
    const float grain = valueNoise(st*3.1 + coarse) + 0.48*valueNoise(st*8.6);
    const float clumps = valueNoise(st*0.49) + 0.30*(coarse-0.5);
    // Open gaps early on fast runs, leaving a few denser rafts
    // visible long after the float or hull has moved on.
    const float erosion = life*(2.0-life);
    const float holes = smoothstep(-0.12,0.13,clumps - (0.86*erosion - 0.02));
    const float flecks = smoothstep(0.35,1.26,grain + 0.45*(coarse-0.5));
    const float chine = smoothstep(0.13,0.52,abs(q.x));
    const float2 curl = q + eddy * (0.8*erosion);
    const float edge = dot(curl,curl) + (0.5-coarse)*(0.32 + 0.48*erosion);
    const float fringe = (1.0 - smoothstep(0.16,1.0,edge)) * holes *
                         (1.0 - smoothstep(0.58,1.0,dot(q,q)));
    const float3 light = quenchFrame.skyAmbient.rgb + quenchFrame.sunColor.rgb *
        (saturate(quenchFrame.sunDir.y) * quenchFrame.sunDir.w / QUENCH_PI);
    s.albedo = float3(0.31,0.52,0.56);
    s.emissive = light * float3(0.38,0.43,0.44) * (0.56+0.65*flecks);
    s.roughness = 1.0;
    s.opacity = i.custom.w * fringe * (0.12 + 0.55*flecks) *
                (0.64+0.58*chine) * smoothstep(0.05,0.32,i.view.y);
    return s;
}
#endif
#define QUENCH_SURFACE propWash
#include "quench/SurfaceEntries.hlsli"
