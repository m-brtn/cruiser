// A parcel of aerated water. Its unit sphere is stretched along the propeller axis.
// custom = swirl angle, age in seconds, length/radius, entrained air.
// Negative age marks a pressure jet: distance, -1-flight time,
// length/radius, optical density (negative on the air side).
#define QUENCH_SURFACE_NO_RAIN
#define QUENCH_SURFACE_NO_SNOW
#include "quench/Surface.hlsli"

void washFrame(inout QuenchVertexIn v, InstanceData instance) {
    if (instance.custom.z < 0.0) return;
    v.color = float4(v.position, 1);
    v.normal = float3(0, 0, 1);
    v.tangent = float4(1, 0, 0, 1);
}

#if defined(QUENCH_STAGE_FRAGMENT)
// Interpolate adjacent lattice slices so grazing views cannot collapse the
// fine bubbles into lines. Only the high-frequency grain needs both slices.
float bubbleGrain(float3 p) {
    float z = floor(p.z);
    float f = frac(p.z);
    float2 shift = float2(37.0, 17.0);
    return lerp(valueNoise(p.xy + z * shift), valueNoise(p.xy + (z + 1.0) * shift), f * f * (3.0 - 2.0 * f));
}

// Project two oblique slices through the eddy. The advected coordinates stay attached
// to the water when the boat steers or the camera orbits.
float airDensity(float3 p, float age, float phase) {
    float a = phase + 1.25 * p.z;
    float2 spoke = float2(cos(a), sin(a));
    float2 q = float2(dot(p.xy, spoke), dot(p.xy, float2(-spoke.y, spoke.x)));
    q.x -= 0.21;
    float2 uv = q + p.z * float2(0.39, -0.54);
    float2 curl = float2(valueNoise(uv * 2.4 + age), valueNoise((q.yx - p.z * 0.41) * 3.2 - age)) - 0.5;
    float2 streak = (uv + 0.42 * curl) * float2(7.5, 10.0);
    float fine = valueNoise(streak) + 0.55 * valueNoise(streak * 2.9 + curl);
    float3 offset = float3(q + curl * 0.6, p.z);
    float density = 1.0 - dot(offset, offset) * 1.65 + 1.16 * (fine - 0.80);
    return saturate(density) * (0.32 + 0.85 * fine);
}

QuenchSurface propWash(QuenchSurfaceInput i) {
    QuenchSurface s = quenchStandardSurface(i);
    // A negative length marks surface foam. Sample the water's advected
    // coordinates so neighbouring parcels agree on the shape of the froth.
    if (i.custom.z < 0.0) {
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
    const float3 axis = i.normal;
    const float3 right = i.tangent.xyz;
    const float3 view = normalize(float3(dot(i.view, right), dot(i.view, cross(axis, right)),
                                        dot(i.view, axis) / i.custom.z));
    // Integrate three samples across the chord inside the ellipsoid.
    float3 mid = i.color.xyz - view * dot(i.color.xyz, view);
    float path = saturate(1.0 - dot(mid, mid));
    [branch] if (i.custom.y < 0.) {
        // Stretch the fine breakup along the flow. Neighbouring volumes
        // share the pump clock and the same transverse coordinates.
        float travel = i.custom.x;
        float flight = -1. - i.custom.y;
        float clock = quenchFrame.cameraPos.w - flight;
        float2 swirl = float2(sin(clock*11.+travel),cos(clock*9.-travel));
        float2 q = mid.xy + .12*swirl;
        float lane = valueNoise(q*5.2 + .75*swirl);
        float spray = bubbleGrain(float3(14.*q, clock*22.+mid.z*.6));
        float core = saturate(1. - dot(q,q)*1.8);
        float envelope = path * (1.-.53*abs(mid.z)) * abs(i.custom.w);
        float air = i.custom.w < 0. ? 1. : 0.;
        float3 incident = quenchFrame.skyAmbient.rgb + quenchFrame.sunColor.rgb *
            (saturate(quenchFrame.sunDir.y) * quenchFrame.sunDir.w / QUENCH_PI);
        float3 scattering = lerp(float3(.21,.56,.63),float3(.82,.94,.96),.48*air+.52*spray);
        s.normal = i.view;
        s.roughness = 1.;
        s.albedo = scattering * .26;
        s.emissive = scattering * incident * (.23 + .20*lane + .19*spray);
        s.opacity = saturate(envelope * (.34*core + .62*lane + .75*spray*spray));
        return s;
    }
    float3 stepRay = view * (sqrt(path) * 0.47);
    float density = airDensity(mid, i.custom.y, i.custom.x) * 0.46
                  + airDensity(mid + stepRay, i.custom.y, i.custom.x) * 0.27
                  + airDensity(mid - stepRay, i.custom.y, i.custom.x) * 0.27;
    float grain = bubbleGrain(mid * 62.0);
    float air = density * path * i.custom.w * (0.06 + grain * 1.36);
    float3 incident = quenchFrame.skyAmbient.rgb + quenchFrame.sunColor.rgb *
        (saturate(quenchFrame.sunDir.y) * quenchFrame.sunDir.w / QUENCH_PI);
    float3 scatter = lerp(float3(0.09, 0.35, 0.47), float3(0.59, 0.89, 0.94), saturate(air + 0.27 * grain));
    s.normal = i.view;
    s.albedo = scatter * 0.18;
    s.emissive = scatter * incident * (0.26 + 0.47 * grain);
    s.roughness = 1;
    s.opacity = saturate(air);
    return s;
}
#endif
#define QUENCH_SURFACE propWash
#define QUENCH_SURFACE_VERTEX washFrame
#include "quench/SurfaceEntries.hlsli"
