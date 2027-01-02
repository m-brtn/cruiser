// The Port of Great Bay: quay walls, paving, sheds, cranes and their lights. Kinds in Port::finish.
#include "quench/Surface.hlsli"

// Red or green: a lamp that is there to be seen.
bool portSignal(float3 colour) { return colour.r > 4. * colour.g || colour.g > 2. * max(colour.r, colour.b); }

#if defined(QUENCH_STAGE_VERTEX)
#include "ShoreLight.hlsli"
// The model port-glow (custom.w = 2) holds a card for every lens of the port. Its normal is the way the lens looks: a
// floodlight has no glare for an eye behind it, a signal light has it all round.
void portGlare(inout QuenchVertexIn v, InstanceData instance) {
    if (instance.custom.w < 1.5) return;
    const float3 way = v.normal;
    const float away = distance(quenchFrame.cameraPos.xyz, mul(instance.model, float4(v.position - float3(.125 * v.uv, 0.), 1.)).xyz);
    shoreLight(v, instance); // leaves the way to the eye in the normal
    // The glare of a lamp comes in where its pool of light ends. A flashing mark (custom.z) lights nothing, and a boat steers by
    // it from close by too.
    if (instance.custom.z > .5) v.color.a = max(v.color.a, .8 * smoothstep(18., 80., away) * (1. - smoothstep(500., 900., away)));
    if (!portSignal(v.color.rgb)) v.color.a *= smoothstep(-.42, .12, dot(way, v.normal));
}
#endif

#if defined(QUENCH_STAGE_FRAGMENT)
#include "SurfaceRelief.hlsli"
#include "PortFinish.hlsli"
#include "PortGround.hlsli"
#include "PortSteel.hlsli"
#include "BayLamps.hlsli"
#include "PortNight.hlsli"

QuenchSurface portFinish(QuenchSurfaceInput i) {
    const float kind = quenchMaterial.params[0].x;
    const float night = i.custom.x;
    [branch] if (kind == 9.) {
        // The core of a source and its softer skirt, as at the yard (yard.hlsl).
        QuenchSurface s = quenchStandardSurface(i);
        const float d2 = dot(i.uv, i.uv);
        s.opacity = i.custom.x * i.color.a * (.21 * exp2(-37. * d2) + .023 * exp2(-6. * d2));
        s.albedo = 0.;
        s.emissive = i.color.rgb * 9.5;
        return s;
    }
    QuenchSurface s = portStock(i, kind > 0. && kind < 6., kind == 3.);
    [branch] if (kind > 0. && kind < 6.) {
        [branch] if (i.normal.y > .8) s = portPaving(s, i, kind);
    } else if (kind == 7.) {
        // The lens glows evenly behind its glass, in its own colour. One that flashes (Site::Mark) goes dark between.
        float lit = night;
        [branch] if (i.custom.w < -9999. && portSignal(i.color.rgb)) lit *= 1. - (portPlan(i.world).x < -i.custom.w - 20000. ? i.custom.y : i.custom.z);
        s.emissive += lit * i.color.rgb * 11.;
    } else if (kind == 8.) {
        return portWindow(s, i, night);
    } else if (kind == 13. || kind == 14.) {
        return portPane(s, i, i.custom.w < -9999. ? 1. : max(i.custom.y, .1), kind == 14.);
    } else if (kind == 10.) {
        // Concrete cast in place. The scan repeats every five metres and a quay is four hundred long.
        const float2 p = portPlan(i.world);
        const float2 face = float2(p.x + .83 * p.y, i.world.y);
        const float bay = valueNoise(float2(face.x * .043, face.y * .09) + 3.1) - .5;
        const float pour = valueNoise(float2(face.x * .19, face.y * .33) + 2. * bay) - .5;
        const float run = valueNoise(float2(face.x * 1.7, face.y * .21) + pour) - .5;
        s.albedo *= 1. + .26 * bay + .18 * pour + .16 * run * smoothstep(.9, .5, abs(i.normal.y));
        s.roughness = clamp(s.roughness - .08 * run, .4, 1.);
    } else if (kind == 11.) {
        // Road paint: rubbed away in the wheel tracks and along the pores of the ground.
        const float2 p = portPlan(i.world);
        const float wide = max(length(ddx(p)), length(ddy(p)));
        const float slow = valueNoise(p * .23) - .5;
        const float grain = (1. - smoothstep(.02, .12, wide)) * (valueNoise(p * 31.) - .5) + (1. - smoothstep(.1, .5, wide)) * (valueNoise(p * 6.7) - .5);
        const float gone = smoothstep(.18, .52, .9 * slow + .62 * grain);
        s.albedo = lerp(s.albedo * (.86 + .1 * slow), float3(.115, .112, .105), .85 * gone);
        s.roughness = lerp(s.roughness, .9, gone);
    } else if (kind == 12.) {
        // Trapezoidal sheet too far away for its scan: the ribs follow the wall itself, whichever way it is turned.
        const float3 along = normalize(cross(i.normal, float3(0, 1, 0)) + float3(1e-5, 0, 0));
        const float q = dot(i.world - float3(quenchMaterial.params[1].z, 0, quenchMaterial.params[1].w), along) / .207; // m from rib to rib, as in Saltwind's port_materials.py
        const float shown = 1. - smoothstep(.16, .5, fwidth(q));
        const float a = frac(q);
        const float fold = smoothstep(.30, .42, a) * (1. - smoothstep(.58, .70, a));
        const float lip = smoothstep(.30, .36, a) * (1. - smoothstep(.36, .42, a)) - smoothstep(.58, .64, a) * (1. - smoothstep(.64, .70, a));
        s.normal = normalize(s.normal + along * lip * shown * .55);
        s.albedo *= 1. - .10 * shown * (1. - fold);
    }
    [branch] if (kind >= 15. && kind < 20.) s = portSteel(s, i, kind);
    [branch] if (i.world.y < 1.75) s = portWaterline(s, i);
    return s;
}

// The rain first, for what is wet is darker and mirrors the lamps.
QuenchSurface portSurface(QuenchSurfaceInput i) {
    QuenchSurface s = portFinish(i);
    quenchApplyRain(s, i);
#if !defined(QUENCH_ENTRY_surface_gbuffer_fs)
    portNight(s, i);
#endif
    return s;
}
#endif
#define QUENCH_SURFACE_NO_RAIN
#define QUENCH_SURFACE_VERTEX portGlare
#define QUENCH_SURFACE portSurface
#include "quench/SurfaceEntries.hlsli"
