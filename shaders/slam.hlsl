// The water that a hull throws aside when it lands on the sea, for a lens in the air: src/sections/SlamBurst.h.
// Every drop of a burst leaves the struck line at one moment, so each place in the air belongs to the one speed that
// brings water there by now. The density is a pattern over those speeds. The sheet, its fingers and its holes then
// climb, stretch and fall back by themselves, as thrown water does.
//
// The instance: model = the box around it. Its material: params[0] = the struck line's middle where the air has carried
// it by now, seed, params[1] = the way out (xz), half the line's length, kind (0: the sheet, 1: the dust), params[2] =
// s of its first speed that the water has flown, m that it has fallen, the fastest speed (m/s), age (s), params[3] =
// m² that its drops hide, the sea's absorption here (1/m), baseColor = the hull (slamOutboard). Texture 0 is WashPlume::noise.
#include "quench/Surface.hlsli"

struct SlamVaryings {
    float4 position : SV_Position;
    float3 world : TEXCOORD0;
    nointerpolation float3 middle : TEXCOORD1;
    nointerpolation float3 size : TEXCOORD2; // half of the box: out, up, along
};

#if defined(QUENCH_ENTRY_surface_vs)
StructuredBuffer<InstanceData> quenchInstances : QUENCH_STORAGE(0);
cbuffer QuenchDrawBlock : QUENCH_UNIFORM(1) {
    DrawUniforms quenchDraw;
};

// The far sides of the box, so that it covers its pixels once, also around the lens. At the near plane: the march
// itself ends at the scene.
SlamVaryings surface_vs(QuenchVertexIn v, uint instance : SV_InstanceID) {
    const InstanceData inst = quenchInstances[uint(quenchDraw.info.x) + instance];
    SlamVaryings o;
    o.world = mul(inst.model, float4(v.position.xyz, 1.0)).xyz;
    o.middle = mul(inst.model, float4(0.0, 0.0, 0.0, 1.0)).xyz;
    o.size = 0.5 * float3(length(mul(inst.model, float4(1.0, 0.0, 0.0, 0.0)).xyz),
                          length(mul(inst.model, float4(0.0, 1.0, 0.0, 0.0)).xyz),
                          length(mul(inst.model, float4(0.0, 0.0, 1.0, 0.0)).xyz));
    o.position = mul(quenchFrame.viewProj, float4(o.world, 1.0));
    o.position.z = 0.9999 * o.position.w;
    return o;
}
#endif

#if defined(QUENCH_STAGE_FRAGMENT)
#include "SeaLight.hlsli"

static const int kLooks = 40; // at most
static const float kFan = 0.22; // SlamBurst.h: how much of the speed the ends of the line go apart with

// The sheet, 1/m. at: m from the struck line: out, up, along. fine: 0..1: how much of the single strands a pixel shows,
// below zero: the broad shape alone, for the shade.
float slamSheet(float3 at, float fine) {
    const float half_ = quenchMaterial.params[1].z, seed = quenchMaterial.params[0].w;
    const float flown = quenchMaterial.params[2].x, fallen = quenchMaterial.params[2].y;
    const float top = quenchMaterial.params[2].z, age = quenchMaterial.params[2].w;
    const float2 v = float2(at.x, at.y + fallen) / flown;
    const float speed = length(v), u = speed / top;
    const float widened = half_ + kFan * speed * flown, s = at.z / widened;
    [branch] if (u > 1.25 || abs(s) > 1.15 || v.y < 0.0) return 0.0;
    const float climb = atan2(v.y, v.x);
    // The sheet leans and waves along the hull, and some parts of it go much higher than others.
    const float line_ = s * half_;
    const float2 broad = plumeNoise(float3(0.15 * line_ + seed, 0.37 + seed, 0.13 * u + 0.71 * seed));
    const float2 lobes = plumeNoise(float3(0.40 * line_ + 0.3 * seed, 0.35 * climb + 0.11, 0.22 * u + seed));
    const float high = (1.0 - 0.55 * s * s) * clamp(0.60 + 1.0 * (lobes.x - 0.45) + 1.2 * broad.y, 0.22, 1.0);
    const float middle = 0.78 + 0.6 * broad.y + 0.12 * u, wide = 0.42 - 0.12 * u;
    const float off = (climb - middle) / wide;
    // Torn from the lip down as it thins.
    const float torn = smoothstep(0.05, 0.80, age);
    const float lip = u / high;
    float g = 1.0 - off * off - 0.55 * lip * lip - smoothstep(0.65, 1.1, abs(s)) - torn * (0.40 + 0.70 * lip) - smoothstep(1.0, 1.25, u);
    [branch] if (g < -1.0) return 0.0;
    [branch] if (fine >= 0.0) {
        // Clots and drops keep their size while the sheet grows: go over from one octave of the pattern to the next.
        // They fly apart in fans that lean one way here and another way there.
        const float reach = max(top * flown, 0.05), zoom = log2(reach), whole = floor(zoom);
        const float f = smoothstep(0.2, 0.8, zoom - whole), even = rsqrt(1.0 - 2.0 * f * (1.0 - f));
        const float3 q = float3(line_ / reach + kFan * s * u + 0.5 * broad.y * u, climb * (0.35 + u), 0.6 * u) + seed;
        const float3 a = q * exp2(whole), b = 2.0 * a;
        const float coarse = 0.5 + (lerp(plumeNoise(0.42 * a).x, plumeNoise(0.42 * b).x, f) - 0.5) * even;
        float rough = 1.7 * (coarse - 0.5);
        [branch] if (fine > 0.0) {
            const float grain = 0.5 + (lerp(plumeNoise(1.3 * a).x, plumeNoise(1.3 * b).x, f) - 0.5) * even;
            rough += 1.5 * fine * (grain - 0.5);
        }
        // White and whole at the foot, in rags at the lip.
        g += rough * (0.35 + 0.65 * smoothstep(0.02, 0.35, age)) * (0.55 + 0.95 * lip + 0.35 * torn);
    }
    [branch] if (g <= 0.0) return 0.0;
    const float body = smoothstep(0.0, 0.36, g);
    // As much water at a slow speed as at a fast one, spread over the room that this speed has by now.
    const float room = max(u, 0.16) * top * top * flown * flown * 1.1 * wide * 2.0 * widened;
    return min(quenchMaterial.params[3].x * 1.5 * body / max(room, 0.02), 40.0);
}

// The dust, 1/m.
float slamDust(float3 at, float fine) {
    const float half_ = quenchMaterial.params[1].z, seed = quenchMaterial.params[0].w;
    const float flown = quenchMaterial.params[2].x, top = quenchMaterial.params[2].z, age = quenchMaterial.params[2].w;
    const float reach = max(top * flown, 0.1);
    const float3 q = float3(at.x / reach, (at.y + quenchMaterial.params[2].y) / reach, at.z / (half_ + 0.45 * reach));
    const float3 d = (q - float3(0.42, 0.45, 0.0)) / float3(0.62, 0.62, 1.0);
    const float mean = 1.0 - dot(d, d);
    [branch] if (mean < -0.55) return 0.0;
    // Eddies turn it over while it drifts.
    const float3 p = float3(0.42 * q.xy * reach, 0.42 * at.z) / (1.0 + 0.25 * reach) + seed + float3(0.0, -0.05 * age, 0.04 * age);
    const float2 broad = plumeNoise(p);
    float g = mean + 1.0 * (broad.x - 0.5) + 0.9 * broad.y;
    [branch] if (fine >= 0.0) {
        const float mid = plumeNoise(2.3 * p + 0.2 * broad.y + 0.05 * age).x;
        g += 0.55 * (mid - 0.5);
        [branch] if (fine > 0.0) g += 0.30 * fine * (plumeNoise(5.7 * p + 0.15 * mid).x - 0.5);
    }
    const float room = 4.19 * 0.38 * reach * reach * (half_ + 0.45 * reach);
    return min(quenchMaterial.params[3].x * 1.4 * smoothstep(0.0, 0.95, g) / max(room, 0.1), 6.0);
}

// 1: beside the hull, 0: in the room that she takes up by now.
float slamOutboard(float3 at) {
    const float4 hull = quenchMaterial.baseColor; // m out to her side, m along to her middle, half her length, her turn
    const float along = at.z - hull.y, bow = saturate((abs(along) / hull.z - 0.45) / 0.55);
    const float side = hull.x + hull.w * along;
    return saturate(max((at.x - side) / 0.30 + 1.0 + 3.0 * bow * bow, (abs(along) - hull.z) / 0.4));
}

float slamDense(float3 at, float fine) {
    const float free = slamOutboard(at);
    [branch] if (free <= 0.0) return 0.0;
    return free * (quenchMaterial.params[1].w > 0.5 ? slamDust(at, fine) : slamSheet(at, fine));
}

float4 slamSeen(SlamVaryings v) {
    const float2 way = quenchMaterial.params[1].xy;
    const float3 lens = quenchFrame.cameraPos.xyz, view = quenchViewRay(v.position.xy * quenchFrame.screen.zw);
    // In the frame of the burst: out, up, along.
    const float3 off = lens - v.middle, from = float3(dot(off.xz, way), off.y, dot(off.xz, float2(way.y, -way.x)));
    const float3 by = float3(dot(view.xz, way), view.y, dot(view.xz, float2(way.y, -way.x)));
    const float3 to = 1.0 / float3(abs(by.x) > 1e-5 ? by.x : 1e-5, abs(by.y) > 1e-5 ? by.y : 1e-5,
                                   abs(by.z) > 1e-5 ? by.z : 1e-5);
    const float3 one = (-v.size - from) * to, two = (v.size - from) * to;
    const float3 first = min(one, two), last = max(one, two);
    const float ahead = dot(view, quenchFrame.cameraFwd.xyz);
    const float z = quenchRayIndirect.Load(int3(int2(v.position.xy), 0)).r;
    const float scene = z > 0.0 ? quenchFrame.cameraFwd.w / (z * ahead) : 1e9;
    const float near = max(max(first.x, max(first.y, first.z)), quenchFrame.cameraFwd.w / ahead);
    const float far = min(min(last.x, min(last.y, last.z)), scene);
    [branch] if (far <= near) return 0.0;

    const bool dust = quenchMaterial.params[1].w > 0.5;
    const float3 root = quenchMaterial.params[0].xyz;
    const float3 rooted = lens - root, start = float3(dot(rooted.xz, way), rooted.y, dot(rooted.xz, float2(way.y, -way.x)));
    const PlumeLight light = plumeLight(lens + view * (0.5 * (near + far)));
    const float3 L = quenchFrame.sunDir.xyz;
    const float3 sunward = float3(dot(L.xz, way), L.y, dot(L.xz, float2(way.y, -way.x)));
    // Drops throw most of the light on: a burst against the sun glows at its thin edges.
    const float forward = min(0.55 + 0.45 * phaseHG(dot(view, L), 0.72), 4.0);
    const float hop = 0.10 + 0.07 * v.size.y;
    const int looks = int(clamp((far - near) / (0.05 + 0.035 * v.size.y), 8.0, dust ? 22.0 : float(kLooks)));
    const float step = (far - near) / float(looks);
    float s = near + step * (0.1 + 0.8 * plumeDither(v.position.xy));
    float through = 1.0, weight = 0.0, where = 0.0;
    float3 sum = 0.0;
    for (int k = 0; k < looks && through > 0.03; ++k, s += step) {
        const float3 at = start + by * s;
        // A pixel shows no strand finer than itself.
        const float fine = saturate((0.16 * quenchFrame.screen.y / max(s, 0.1) - 3.0) / 9.0);
        // No dust in the lens, nor in a cabin around it.
        const float dense = slamDense(at, fine) * smoothstep(0.25, dust ? 2.4 : 0.9, s);
        const float w = through * (1.0 - exp(-dense * step));
        [branch] if (w <= 0.0012) continue;
        const float beside = slamDense(at + sunward * hop, 0.0);
        const float over = slamDense(at + float3(0.0, 1.3 * hop, 0.0), -1.0);
        // Deep in the thick of it as much light comes from all around as is lost ahead, so the shade has an end.
        const float shade = 3.0 * (1.0 - exp(-hop * (0.5 * dense + 1.6 * beside) / 3.0));
        const float roof = 3.0 * (1.0 - exp(-hop * (0.35 * dense + 1.4 * over) / 3.0));
        // The light goes on from drop to drop, so thick water stays white in its own shade.
        const float sun = 0.62 * exp(-shade) + 0.38 * exp(-0.10 * shade);
        const float sky = 0.40 * exp(-0.8 * roof) + 0.60 * exp(-0.08 * roof);
        // At the foot it is still one mass with the sea's colour in it: the farther the light goes through it, the
        // less red comes back. Single drops are white.
        const float2 thrown = float2(at.x, at.y + quenchMaterial.params[2].y) / quenchMaterial.params[2].x;
        const float solid = dust ? 0.0 : saturate(dense / 22.0) * (1.0 - smoothstep(0.15, 0.75, length(thrown) / quenchMaterial.params[2].z));
        const float3 water = exp(-quenchMaterial.params[3].yzw * (solid * (1.2 + 1.5 * shade)));
        const float3 lit = float3(0.88, 0.91, 0.92) * water *
                           (light.sun * (sun * lerp(1.0, forward, exp(-1.3 * shade))) + light.sky * sky);
        sum += w * lit;
        where += w * s;
        weight += w;
        through -= w;
    }
    [branch] if (weight < 0.002) return 0.0;
    const float covered = saturate(weight / 0.97), far2 = where / weight;
    const float3 world = lens + view * far2;
    const float4 fog = fogAt(world, lens);
    float seen = 1.0;
    [branch] if ((uint(quenchFrame.options.w) & 1024u) != 0u) {
        const float3 clouds = quenchRayLocalShadows
                                  .SampleLevel(quenchRayLocalShadowsSampler, v.position.xy * quenchFrame.screen.zw, 0.0)
                                  .rgb;
        seen -= quenchCloudsTaken(clouds, far2);
    }
    return float4(lerp(sum / weight, fog.rgb, fog.a), covered * seen);
}

#if defined(QUENCH_ENTRY_surface_fs)
float4 surface_fs(SlamVaryings v) : SV_Target0 { return slamSeen(v); }
#elif defined(QUENCH_ENTRY_surface_basic_fs)
float4 surface_basic_fs(SlamVaryings v) : SV_Target0 { return slamSeen(v); }
#elif defined(QUENCH_ENTRY_surface_local_shadows_fs)
float4 surface_local_shadows_fs(SlamVaryings v) : SV_Target0 { return slamSeen(v); }
#endif
#endif
