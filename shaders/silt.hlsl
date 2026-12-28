// Sand that the anchor and her chain stir up, for a lens in the water: src/sections/SandCloud.h. What strikes the bed
// drives the grains aside, and they run out over it as a low, heavy current with a raised, lobed head. It mixes with
// the water, frays and settles. One volume from the place where it began (a) to where it still rises (b).
//
// The instance: model = the box around it. Its material, besides that of SeaLight.hlsli: params[0] = a.xz, b.xz,
// params[1] = s since the sand rose at a and at b, load, size, params[2] = height of the bed at a, its slopes, seed,
// params[3].w = m of the box over the bed.
#include "quench/Surface.hlsli"

struct SiltVaryings {
    float4 position : SV_Position;
    float3 world : TEXCOORD0;
    nointerpolation float3 low : TEXCOORD1;
    nointerpolation float3 high : TEXCOORD2;
};

#if defined(QUENCH_ENTRY_surface_vs)
StructuredBuffer<InstanceData> quenchInstances : QUENCH_STORAGE(0);
cbuffer QuenchDrawBlock : QUENCH_UNIFORM(1) {
    DrawUniforms quenchDraw;
};

// The box shows its far sides, so it covers its pixels once, also around the lens. They are drawn at the near plane:
// the march itself ends at the scene.
SiltVaryings surface_vs(QuenchVertexIn v, uint instance : SV_InstanceID) {
    const InstanceData inst = quenchInstances[uint(quenchDraw.info.x) + instance];
    SiltVaryings o;
    o.world = mul(inst.model, float4(v.position.xyz, 1.0)).xyz;
    o.low = mul(inst.model, float4(-0.5, -0.5, -0.5, 1.0)).xyz;
    o.high = mul(inst.model, float4(0.5, 0.5, 0.5, 1.0)).xyz;
    o.position = mul(quenchFrame.viewProj, float4(o.world, 1.0));
    o.position.z = 0.9999 * o.position.w;
    return o;
}
#endif

#if defined(QUENCH_STAGE_FRAGMENT)
#include "SeaLight.hlsli"

static const int kLooks = 22; // at most
static const float kDense = 21.0;                      // 1/m where it has just risen (estimate)
static const float3 kGrain = float3(0.50, 0.45, 0.35); // coral sand, wet

struct Silt {
    float3 near; // from the place on its line below, m: along x and z, and over the bed
    float2 root; // that place
    float age, reach, high;
};

// SandCloud::reach and SandCloud::high.
float siltReach(float age, float size) { return size * (0.05 + 0.43 * sqrt(age) / (1.0 + 0.04 * age)); }
float siltHigh(float age, float size) { return size * (0.02 + 0.25 * sqrt(age) / (1.0 + 0.17 * age)); }

Silt siltAt(float3 p) {
    const float4 ends = quenchMaterial.params[0], how = quenchMaterial.params[1], bed = quenchMaterial.params[2];
    const float2 way = ends.zw - ends.xy, off = p.xz - ends.xy;
    const float on = saturate(dot(off, way) / max(dot(way, way), 1e-4));
    Silt o;
    o.root = way * on;
    o.age = lerp(how.x, how.y, on);
    o.near = float3(off.x - o.root.x, p.y - bed.x - dot(off, bed.yz), off.y - o.root.y);
    o.reach = siltReach(o.age, how.w);
    o.high = siltHigh(o.age, how.w);
    return o;
}

// 1/m. `fine`: 0..1: how much of the finest curls a pixel shows, below zero: the broad billows alone, for the shade.
float siltDense(Silt c, float fine) {
    const float4 how = quenchMaterial.params[1];
    const float seed = quenchMaterial.params[2].w;
    const float r = length(c.near.xz) / c.reach, h = max(c.near.y, 0.0) / c.high;
    [branch] if (r > 1.5 || h > 1.8 || c.near.y < -0.10) return 0.0;
    // The head stands higher than the sheet behind it, and is blunt.
    const float r2 = r * r, head = 0.58 + 0.62 * smoothstep(0.35, 0.86, r);
    const float up = h / head;
    const float mean = 1.0 - sqrt(r2 * r2 * r2 + up * up);
    [branch] if (mean < -0.62) return 0.0;
    // The pattern grows with the current. It rolls over at the head and slows as the cloud comes to rest.
    const float turn = 0.21 * log(1.0 + 2.2 * c.age);
    const float3 at = 0.62 * float3(c.near.x / c.reach, 1.15 * up * c.high / c.reach + 0.55 * turn,
                                    c.near.z / c.reach) +
                      float3(c.root.x, 0.0, c.root.y) / how.w + float3(seed, 0.61 * seed, 0.37 * seed);
    const float2 broad = plumeNoise(at * 0.83 - float3(0.0, 0.23 * turn, 0.0));
    // Bend the finer curls by the broad ones, or they lie side by side like balls.
    const float3 bent = at + 0.16 * float3(broad.y, broad.x - 0.5, -broad.y) + 0.05 * (broad.x - 0.5);
    float mid = 0.5;
    [branch] if (fine >= 0.0) mid = plumeNoise(bent * 2.17 + 0.31).x;
    // Heavy water does not stand up in towers: the billows push outwards more than upwards.
    const float push = 1.0 - 0.45 * saturate(up - 0.4);
    float g = mean + push * (0.62 * (broad.x - 0.52) + 0.55 * broad.y) + 0.30 * (mid - 0.5);
    [branch] if (fine > 0.0 && g > -0.25 && g < 0.75) {
        const float small = plumeNoise(bent * 5.3 + 0.17 * mid).x, least = plumeNoise(bent * 12.1 + 0.11 * small).x;
        g += fine * (0.17 * (small - 0.5) + 0.09 * (least - 0.5));
    }
    const float old = saturate(c.age / 9.0);
    // An old cloud parts into wisps.
    const float whole = smoothstep(0.0, lerp(0.34, 0.95, old), g) *
                        lerp(1.0, smoothstep(0.22, 0.80, broad.x + 0.5 * (mid - 0.5)), 0.85 * old);
    // It thins as it takes in water and as the grains fall out, the coarse ones first. Most of them stay low.
    const float thin = pow(how.w / (how.w + 4.0 * c.reach), 1.25);
    const float left = (0.72 * exp(-c.age / 2.3) + 0.28 * exp(-c.age / 9.0)) *
                       smoothstep(0.0, max(0.62 - 0.45 * how.w, 0.05), c.age); // a chain stirs it up more slowly
    return kDense / how.w * how.z * thin * left * whole * lerp(1.25, 0.45, saturate(h));
}

// Keeps of the ray only what lies between two parallel planes. `at`: where it begins, `by`: how it goes per metre.
void siltSlab(float at, float by, float low, float high, inout float near, inout float far) {
    const float per = 1.0 / (abs(by) > 1e-5 ? by : 1e-5);
    const float a = (low - at) * per, b = (high - at) * per;
    near = max(near, min(a, b));
    far = min(far, max(a, b));
}

float4 siltSeen(SiltVaryings v) {
    const float3 lens = quenchFrame.cameraPos.xyz, view = quenchViewRay(v.position.xy * quenchFrame.screen.zw);
    const float under = -plumeLens(view);
    [branch] if (under <= 0.0) return 0.0;
    // The ray through the box, up to what stands in it.
    // One by one: the compiler for Direct3D 12 takes no vector as the condition of ?:.
    const float3 to = 1.0 / float3(abs(view.x) > 1e-5 ? view.x : 1e-5, abs(view.y) > 1e-5 ? view.y : 1e-5,
                                   abs(view.z) > 1e-5 ? view.z : 1e-5);
    const float3 one = (v.low - lens) * to, two = (v.high - lens) * to;
    const float3 first = min(one, two), last = max(one, two);
    const float ahead = dot(view, quenchFrame.cameraFwd.xyz);
    const float z = quenchRayIndirect.Load(int3(int2(v.position.xy), 0)).r;
    const float scene = z > 0.0 ? quenchFrame.cameraFwd.w / (z * ahead) : 1e9;
    float near = max(max(first.x, max(first.y, first.z)), quenchFrame.cameraFwd.w / ahead);
    float far = min(min(last.x, min(last.y, last.z)), scene);
    // A long cloud fills little of its box: only between the bed and its top, and beside its line.
    const float4 ends = quenchMaterial.params[0], bed = quenchMaterial.params[2];
    const float2 line_ = ends.zw - ends.xy, off = lens.xz - ends.xy;
    const float length_ = length(line_), top = quenchMaterial.params[3].w;
    siltSlab(lens.y - bed.x - dot(off, bed.yz), view.y - dot(view.xz, bed.yz), -0.06, top, near, far);
    [branch] if (length_ > 0.2) {
        const float2 side = float2(-line_.y, line_.x) / length_;
        const float wide = 1.45 * siltReach(max(quenchMaterial.params[1].x, quenchMaterial.params[1].y),
                                            quenchMaterial.params[1].w);
        siltSlab(dot(off, side), dot(view.xz, side), -wide, wide, near, far);
    }
    [branch] if (far <= near) return 0.0;

    PlumeLight light = plumeLight(lens + view * (0.5 * (near + far)));
    // The bed beside it shows no shade of the hull over it, so neither does the cloud.
    light.sun = light.around;
    const float level = lens.y + under; // of the sea over the cloud
    const float high = saturate(quenchFrame.sunDir.y);
    const float forward = 1.0 + 0.45 * phaseHG(dot(view, light.bent), 0.6);
    // No more looks than the cloud is thick, in shares of its height.
    const float tall = siltHigh(min(quenchMaterial.params[1].x, 5.9), quenchMaterial.params[1].w);
    const int looks = int(clamp((far - near) / (0.14 * tall), 5.0, float(kLooks)));
    const float step = (far - near) / float(looks);
    float s = near + step * (0.15 + 0.7 * plumeDither(v.position.xy));
    float through = 1.0, weight = 0.0, where = 0.0;
    float3 sum = 0.0;
    for (int k = 0; k < looks && through > 0.04; ++k, s += step) {
        const float3 p = lens + view * s;
        const Silt c = siltAt(p);
        const float fine = saturate((c.reach * quenchFrame.screen.y / max(s, 0.05) - 60.0) / 160.0);
        const float dense = siltDense(c, fine);
        const float w = through * (1.0 - exp(-dense * step));
        [branch] if (w <= 0.0015) continue;
        // How much of the cloud lies between here and the light: one look towards the sun, one up.
        const float hop = 0.34 * c.high;
        const float beside = siltDense(siltAt(p + light.bent * hop), -1.0);
        const float over = max(1.05 * c.high - c.near.y, 0.0);
        const float shade = 2.1 * (0.5 * (dense + beside) * hop + beside * 0.45 * max(over - hop, 0.0));
        const float sun = 0.70 * exp(-shade) + 0.30 * exp(-0.20 * shade);
        const float sky = 0.45 * exp(-0.8 * shade) + 0.55 * exp(-0.18 * shade);
        const float deep = max(level - p.y, 0.0);
        const float3 sunAt = light.sun * exp(-light.extinction * (light.slant * deep));
        const float3 skyAt = light.sky * exp(-light.extinction * deep);
        // The bed under it and the water round it give some of the light back.
        const float3 lit = kGrain * (sunAt * (high * forward * sun) + skyAt * sky) +
                           light.body * (sunAt * high + skyAt) * (0.9 - 0.4 * sky);
        sum += w * lit;
        where += w * s;
        weight += w;
        through -= w;
    }
    [branch] if (weight < 0.002) return 0.0;
    const float covered = saturate(weight / 0.96), way = where / weight;
    const float3 colour = sum / weight * exp(-light.extinction * way) + plumeVeil(light, view, under, way);
    return float4(colour, covered);
}

#if defined(QUENCH_ENTRY_surface_fs)
float4 surface_fs(SiltVaryings v) : SV_Target0 { return siltSeen(v); }
#elif defined(QUENCH_ENTRY_surface_basic_fs)
float4 surface_basic_fs(SiltVaryings v) : SV_Target0 { return siltSeen(v); }
#elif defined(QUENCH_ENTRY_surface_local_shadows_fs)
float4 surface_local_shadows_fs(SiltVaryings v) : SV_Target0 { return siltSeen(v); }
#endif
#endif
