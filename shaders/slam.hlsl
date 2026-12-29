// The water that a hull throws aside when it lands on the sea, for a lens in the air: src/sections/SlamBurst.h.
// Every drop of a burst leaves the struck line at one moment, so each place in the air belongs to the one speed that
// brings water there by now. The density is a pattern over those speeds. The sheet, its fingers and its holes then
// climb, stretch and fall back by themselves, as thrown water does.
//
// The instance: model = the box around it. Its material: params[0] = the struck line's middle where the air has carried
// it by now, seed, params[1] = the way out (xz), half the line's length, looks (above 0: the sheet, below: the dust),
// params[2] = the fastest speed (z, m/s), age (w, s) and for the sheet s that the blow takes from
// the bow to the end of the line and what is left of the speed there, for the dust s of its first speed that it has flown
// and m that it has fallen. params[3].x = m² that its drops hide, params[3].yzw and baseColor = the hull (slamOutboard),
// emissive = the sea's absorption (1/m). Texture 0 is WashPlume::noise.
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

static const float kFan = 0.22; // SlamBurst.h: how much of the speed the ends of the line go apart with

// Is this the dust?
bool slamIsDust() { return quenchMaterial.params[1].w < 0.0; }

static const float kDrag = 0.42; // SlamBurst.h: 1/s
// s of its first speed that water has flown at an age, and m that it has fallen.
float2 slamFlight(float age) {
    const float gone = (1.0 - exp(-kDrag * age)) / kDrag;
    return float2(gone, 9.81 / kDrag * (age - gone));
}
// 0 at her bow, 1 at the end of the struck line. s: -1 to 1 along it.
float slamAft(float s) { return saturate(0.5 - 0.5 * s * quenchMaterial.params[3].w); }

// The sheet, 1/m. at: m from the struck line: out, up, along. fine: 0..1: how much of the single clots a pixel shows,
// below zero: the broad shape alone, for the shade. gap: how far outside the shape this is, in its own measure.
float slamSheet(float3 at, float fine, out float gap) {
    const float half_ = quenchMaterial.params[1].z, seed = quenchMaterial.params[0].w;
    gap = 1.0;
    // The blow comes to this station later than to the bow, and with less.
    const float fastest = quenchMaterial.params[2].z, whole = slamFlight(quenchMaterial.params[2].w).x;
    const float aft = slamAft(at.z / (half_ + 0.5 * kFan * fastest * whole));
    const float age = quenchMaterial.params[2].w - quenchMaterial.params[2].x * aft;
    [branch] if (age <= 0.004) return 0.0;
    const float2 way = slamFlight(age);
    const float flown = way.x, fallen = way.y;
    // It rises from the stem to its height within the first fifth of the line, and falls off aft of that.
    const float top = fastest * lerp(1.0, quenchMaterial.params[2].y, aft * (1.6 - 0.6 * aft)) * lerp(0.42, 1.0, smoothstep(-0.02, 0.24, aft));
    const float2 v = float2(at.x, at.y + fallen) / flown;
    const float speed = length(v), u = speed / top;
    const float widened = half_ + kFan * speed * flown, s = at.z / widened;
    const float climb = atan2(v.y, max(v.x, 1e-4));
    // No water anywhere near, whatever the pattern says: most of the way through the box costs no look at it.
    [branch] if (u > 1.25 || abs(s) > 1.1 || abs(climb - 0.86) > 0.68) return 0.0;
    // The sheet leans and waves along the hull, and some parts of it go much higher than others.
    const float line_ = s * half_;
    const float2 lobes = plumeNoise(float3(0.33 * line_ + 0.3 * seed, 0.30 * climb + 0.11, 0.20 * u + seed));
    const float high = clamp(0.60 + 0.9 * (lobes.x - 0.45) + 1.3 * lobes.y, 0.22, 1.0);
    const float middle = 0.78 + 0.6 * lobes.y + 0.12 * u, wide = 0.42 - 0.12 * u;
    const float off = (climb - middle) / wide;
    // Torn from the lip down as it thins.
    const float torn = smoothstep(0.05, 0.80, age);
    const float lip = u / high;
    float g = 1.0 - off * off - 0.55 * lip * lip - smoothstep(0.45, 1.05, abs(s) + 0.5 * lobes.y) - torn * (0.40 + 0.70 * lip) -
              smoothstep(1.0, 1.25, u);
    gap = -g;
    [branch] if (g < -0.9) return 0.0;
    [branch] if (fine >= 0.0) {
        // Clots and drops leave each other as the sheet grows, in fans that lean one way here and another way there.
        const float reach = top * flown;
        const float3 q = float3(1.05 * line_ + 0.8 * s * u + 1.2 * lobes.y * u, 3.0 * climb * (0.35 + u), 1.9 * u) + seed;
        const float shown = smoothstep(0.15, 1.2, reach); // before that they are finer than anything drawn
        float rough = 1.9 * (plumeNoise(0.62 * q).x - 0.5);
        const float clots = 1.6 * fine * (1.0 - smoothstep(0.1, 0.7, torn)); // the veil that is left has none
        [branch] if (clots > 0.0) rough += clots * (plumeNoise(1.9 * q + 0.37).x - 0.5);
        // White and whole at the foot, in rags at the lip.
        g += rough * shown * (0.35 + 0.65 * smoothstep(0.02, 0.35, age)) * (0.55 + 0.95 * lip + 0.35 * torn);
    }
    // The rest of it is a veil without edges: its single drops are particles.
    const float edge = -0.35 * torn;
    [branch] if (g <= edge) return 0.0;
    const float body = smoothstep(edge, 0.36 + 0.55 * torn, g);
    // As much water at a slow speed as at a fast one, spread over the room that this speed has by now.
    const float room = max(u, 0.16) * top * top * flown * flown * 1.1 * wide * 2.0 * widened;
    return min(quenchMaterial.params[3].x * lerp(1.95, 0.75, aft) * body / max(room, 0.02), 40.0);
}

// m by which her side stands farther in here than where she is widest.
float slamInset(float along) {
    const float3 body = quenchMaterial.params[3].yzw;
    const float bow = saturate(((along - quenchMaterial.baseColor.y) * body.z / quenchMaterial.baseColor.z - 0.3) / 0.7);
    return 0.92 * body.x * bow * bow;
}

// The dust, 1/m.
float slamDust(float3 at, float fine, out float gap) {
    const float half_ = quenchMaterial.params[1].z, seed = quenchMaterial.params[0].w;
    const float flown = quenchMaterial.params[2].x, top = quenchMaterial.params[2].z, age = quenchMaterial.params[2].w;
    const float reach = max(top * flown, 0.1);
    const float3 q = float3(at.x / reach, (at.y + quenchMaterial.params[2].y) / reach, at.z / (half_ + 0.45 * reach));
    // Most of it stands over the bow.
    const float low = lerp(1.0, 0.55, slamAft(q.z));
    const float3 d = (q - float3(0.42 * low, 0.45 * low, 0.0)) / float3(0.62 * low, 0.62 * low, 1.0);
    float g = 1.0 - dot(d, d);
    gap = -g;
    [branch] if (g < -0.55) return 0.0;
    [branch] if (fine >= 0.0) {
        // Eddies turn it over while it drifts.
        const float3 p = float3(0.42 * q.xy * reach, 0.42 * at.z) / (1.0 + 0.25 * reach) + seed + float3(0.0, -0.05 * age, 0.04 * age);
        const float2 broad = plumeNoise(p);
        g += 1.0 * (broad.x - 0.5) + 0.9 * broad.y;
        [branch] if (g > -0.3) g += 0.6 * (plumeNoise(2.7 * p + 0.2 * broad.y + 0.05 * age).x - 0.5);
    }
    const float room = 4.19 * 0.38 * reach * reach * (half_ + 0.45 * reach);
    return min(quenchMaterial.params[3].x * 1.4 * smoothstep(0.0, 0.95, g) / max(room, 0.1), 6.0);
}

// 1: beside the hull, 0: in the room that she takes up by now, her wheelhouse and its lens included.
float slamOutboard(float3 at) {
    // m to her middle line out and to her middle along, half her length, how her middle line turns out along her
    const float4 hull = quenchMaterial.baseColor;
    // half her beam, how she leans out with the height, 1 or -1: her bow lies along or against `along`
    const float3 body = quenchMaterial.params[3].yzw;
    const float along = at.z - hull.y, bow = saturate((along * body.z / hull.z - 0.3) / 0.7);
    const float side = hull.x + hull.w * along + body.y * at.y + body.x * (1.0 - bow * bow);
    // The veil that is left when the sheet has torn ends softly beside her.
    const float soft = lerp(0.22, 1.1, smoothstep(0.08, 0.5, quenchMaterial.params[2].w));
    return saturate(max((at.x - side) / soft, (abs(along) - hull.z) / (1.6 * soft)));
}

float slamDense(float3 at, float fine, out float gap) {
    const float free = slamOutboard(at);
    gap = 0.0;
    [branch] if (free <= 0.0) return 0.0;
    // The struck line follows her side in to the stem.
    at.x += slamInset(at.z);
    [branch] if (slamIsDust()) return free * slamDust(at, fine, gap);
    return free * slamSheet(at, fine, gap);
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
    float near = max(max(first.x, max(first.y, first.z)), quenchFrame.cameraFwd.w / ahead);
    float far = min(min(last.x, min(last.y, last.z)), scene);
    [branch] if (far <= near) return 0.0;

    const bool dust = slamIsDust();
    const float2 way_ = dust ? quenchMaterial.params[2].xy : slamFlight(quenchMaterial.params[2].w);
    const float3 root = quenchMaterial.params[0].xyz;
    const float3 rooted = lens - root, start = float3(dot(rooted.xz, way), rooted.y, dot(rooted.xz, float2(way.y, -way.x)));
    // Only the way through the ellipsoid of the dust, or through the round that the fastest of the sheet has reached.
    const float reach = max(quenchMaterial.params[2].z * way_.x, 0.1);
    const float3 sunk = start + float3(0.0, way_.y, 0.0);
    const float3 size = dust ? float3(0.62 * reach, 0.62 * reach, quenchMaterial.params[1].z + 0.45 * reach) * 1.22
                             : float3(1.12 * reach + quenchMaterial.params[3].y, 1.12 * reach, 1e6);
    const float3 a = (dust ? sunk - float3(0.42 * reach, 0.45 * reach, 0.0) : float3(sunk.xy, 0.0)) / size, b = by / size;
    const float bb = max(dot(b, b), 1e-9), ab = dot(a, b), under = ab * ab - bb * (dot(a, a) - 1.0);
    [branch] if (under <= 0.0) return 0.0;
    near = max(near, (-ab - sqrt(under)) / bb);
    far = min(far, (-ab + sqrt(under)) / bb);
    [branch] if (far <= near) return 0.0;
    const PlumeLight light = plumeLight(lens + view * (0.5 * (near + far)));
    const float3 L = quenchFrame.sunDir.xyz;
    const float3 sunward = float3(dot(L.xz, way), L.y, dot(L.xz, float2(way.y, -way.x)));
    // Drops throw most of the light on: a burst against the sun glows at its thin edges.
    const float forward = min(0.55 + 0.45 * phaseHG(dot(view, L), 0.72), 4.0);
    const float hop = 0.10 + 0.07 * v.size.y;
    // The burst while it is thick: long strides through clear air, short ones in the water, enough of them to reach the
    // end if all of it is water. What has thinned to a veil, and the dust: even strides, so that the four rays of a quad
    // stay a quarter of a stride apart all the way and their mean has four times as many looks.
    const bool veil = dust || quenchMaterial.params[2].w > 0.22;
    const int looks = min(int(abs(quenchMaterial.params[1].w)), veil ? 16 : 32);
    const float stride = veil ? (far - near) / float(looks)
                              : max((far - near) / (0.7 * float(looks - 2)), 0.04 + 0.02 * v.size.y);
    // The four pixels of a quad start a quarter of a stride apart. slamSmooth takes their mean.
    const uint2 pixel = uint2(v.position.xy), corner = pixel & 1u;
    const float quarter = float(corner.x + 2u * corner.y == 3u ? 1u : corner.x * 3u + corner.y * 2u);
    float step = stride * 0.25 * (quarter + plumeDither(float2(pixel >> 1u))), s = near + step, last_ = 0.0;
    float through = 1.0, weight = 0.0, where = 0.0;
    float3 sum = 0.0;
    bool ends = false;
    for (int k = 0; k < looks && through > 0.05 && !ends; ++k) {
        // The last look stands at what the ray meets, so that the end of the way counts in full.
        [branch] if (s >= far && !veil) {
            step -= s - far;
            s = far;
            ends = true;
        }
        const float3 at = start + by * s;
        // A pixel shows no strand finer than itself.
        const float fine = saturate((0.16 * quenchFrame.screen.y / max(s, 0.1) - 3.0) / 9.0);
        // No dust in the lens, nor in a cabin around it.
        float gap;
        const float dense = slamDense(at, fine, gap) * smoothstep(0.25, dust ? 2.4 : 0.9, s);
        // Between two uneven looks the water is as thick as in their mean.
        const float w = through * (1.0 - exp(-(veil ? dense * stride : 0.5 * (dense + last_) * step))), seen_ = s;
        last_ = dense;
        step = stride * (veil ? 1.0 : dense > 0.0 ? 0.7 : gap > 0.9 ? 1.5 : 1.0);
        s += step;
        [branch] if (w <= 0.0004) continue;
        // A veil this thin throws no shade on itself: as good as its own density, and two looks less.
        float beside = dense, over = dense;
        [branch] if (dense > 0.3) {
            beside = slamDense(at + sunward * hop, dust ? -1.0 : 0.0, gap);
            over = slamDense(at + float3(0.0, 1.3 * hop, 0.0), -1.0, gap);
        }
        // Deep in the thick of it as much light comes from all around as is lost ahead, so the shade has an end.
        const float shade = 3.0 * (1.0 - exp(-hop * (0.5 * dense + 1.6 * beside) / 3.0));
        const float roof = 3.0 * (1.0 - exp(-hop * (0.35 * dense + 1.4 * over) / 3.0));
        // The light goes on from drop to drop, so thick water stays white in its own shade.
        const float sun = 0.62 * exp(-shade) + 0.38 * exp(-0.10 * shade);
        const float sky = 0.40 * exp(-0.8 * roof) + 0.60 * exp(-0.08 * roof);
        // At the foot it is still one mass with the sea's colour in it: the farther the light goes through it, the
        // less red comes back. Single drops are white.
        const float2 thrown = float2(at.x, at.y + way_.y) / way_.x;
        const float solid = dust ? 0.0 : saturate(dense / 22.0) * (1.0 - smoothstep(0.15, 0.75, length(thrown) / quenchMaterial.params[2].z));
        const float3 water = exp(-quenchMaterial.emissive.rgb * (solid * (1.2 + 1.5 * shade)));
        const float3 lit = float3(0.88, 0.91, 0.92) * water *
                           (light.sun * (sun * lerp(1.0, forward, exp(-1.3 * shade))) + light.sky * sky);
        sum += w * lit;
        where += w * seen_;
        weight += w;
        through -= w;
    }
    [branch] if (weight < 0.002) return 0.0;
    const float covered = saturate(weight / 0.95), far2 = where / weight;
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

// Thin veils as the mean of a quad, which has looked at four times as many places. Thick water keeps its own pixels.
float4 slamSmooth(SlamVaryings v) {
    float4 own = slamSeen(v);
    own.rgb *= own.a;
    const float2 other = 1.0 - 2.0 * float2(uint2(v.position.xy) & 1u);
    float4 mean = own + 0.5 * other.x * ddx_fine(own);
    mean += 0.5 * other.y * ddy_fine(mean);
    const float4 o = lerp(mean, own, smoothstep(0.75, 1.0, mean.a));
    return float4(o.rgb / max(o.a, 1e-4), o.a);
}

#if defined(QUENCH_ENTRY_surface_fs)
float4 surface_fs(SlamVaryings v) : SV_Target0 { return slamSmooth(v); }
#elif defined(QUENCH_ENTRY_surface_basic_fs)
float4 surface_basic_fs(SlamVaryings v) : SV_Target0 { return slamSmooth(v); }
#elif defined(QUENCH_ENTRY_surface_local_shadows_fs)
float4 surface_local_shadows_fs(SlamVaryings v) : SV_Target0 { return slamSmooth(v); }
#endif
#endif
