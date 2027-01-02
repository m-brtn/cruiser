// The ground of the port: asphalt, concrete and gravel under lorries. Kinds 1 to 5 of Port::finish. Include it after PortFinish.hlsli.

// Three copies of one scan on a lattice of triangles. Each keeps its bearing and its scale, so brushed concrete stays
// brushed one way, and no square of the scan shows from the air or from the top of a crane.
struct PortPatch {
    float2 uv0, uv1, uv2, dx, dy;
    float3 weight;
};
PortPatch portPatch(float2 uv) {
    PortPatch p;
    p.dx = ddx(uv);
    p.dy = ddy(uv);
    const float2 grid = float2(uv.x - .57735027 * uv.y, 1.15470054 * uv.y) * 1.62;
    float2 cell = floor(grid), f = grid - cell;
    const float other = f.x + f.y > 1. ? -1. : 1.;
    if (other < 0.) {
        cell += 1.;
        f = 1. - f;
    }
    p.weight = max(0., float3(1. - f.x - f.y, f));
    p.weight *= p.weight * p.weight;
    p.weight /= dot(p.weight, float3(1, 1, 1));
    p.uv0 = uv + portHash(cell);
    p.uv1 = uv + portHash(cell + float2(other, 0));
    p.uv2 = uv + portHash(cell + float2(0, other));
    return p;
}
float4 portSample(Texture2D<float4> map, SamplerState mapSampler, PortPatch p) {
    return p.weight.x * map.SampleGrad(mapSampler, p.uv0, p.dx, p.dy) + p.weight.y * map.SampleGrad(mapSampler, p.uv1, p.dx, p.dy) +
           p.weight.z * map.SampleGrad(mapSampler, p.uv2, p.dx, p.dy);
}

// Patched asphalt repeats its patches every twelve metres. Each sheet is turned and mirrored by itself, only some of them
// show what they carry, and those fade out ahead of the seams.
struct PortSheet {
    float2 uv, dx, dy;
    float shown;
    float2 u, v; // where the axes of the scan went
};
PortSheet portSheet(float2 uv) {
    PortSheet t;
    const float2 node = floor(uv), f = uv - node - .5, h = portHash(node + 5.), k = portHash(node + 43.);
    t.u = h.x < .5 ? float2(1, 0) : float2(0, 1);
    t.v = t.u.yx;
    if (h.y < .5) t.u = -t.u;
    if (k.x < .5) t.v = -t.v;
    t.uv = float2(dot(f, t.u), dot(f, t.v)) + .5;
    const float2 dx = ddx(uv), dy = ddy(uv);
    t.dx = float2(dot(dx, t.u), dot(dx, t.v));
    t.dy = float2(dot(dy, t.u), dot(dy, t.v));
    const float2 edge = .5 - abs(f);
    const float ragged = .09 * (valueNoise(uv * 5.1 + 3.) - .5);
    t.shown = step(k.y, .46) * smoothstep(.03, .11, min(edge.x, edge.y) + ragged) *
              smoothstep(.30, .46, valueNoise(uv * 1.3 + 31.7) + ragged);
    return t;
}

QuenchSurface portStock(QuenchSurfaceInput i, bool scattered, bool sheets) {
    QuenchSurface s;
    [branch] if (sheets && quenchHasTexture(0)) {
        PortSheet t = portSheet(i.uv);
        const float2 p = portPlan(i.world);
        const float wide = max(length(ddx(p)), length(ddy(p)));
        // Between the patches: chips of a centimetre in bitumen, no two places alike.
        const float chips = (1. - smoothstep(.003, .014, wide)) * (valueNoise(p * 83.) - .5) +
                            .8 * (1. - smoothstep(.012, .05, wide)) * (valueNoise(p * 27. + 4.) - .5) +
                            .5 * (1. - smoothstep(.05, .22, wide)) * (valueNoise(p * 7.3 + 9.) - .5);
        const float3 mean = quenchTexture0.SampleLevel(quenchSampler0, float2(.5, .5), 16.).rgb;
        const float3 scan = quenchTexture0.SampleGrad(quenchSampler0, t.uv, t.dx, t.dy).rgb;
        // Only the patches and the cracks: the grain of the scan stood around them like islands.
        const float even = dot(mean, float3(.21, .72, .07)), coarse = max(.012, wide / 12.);
        const float3 soft = quenchTexture0.SampleGrad(quenchSampler0, t.uv, float2(coarse, 0), float2(0, coarse)).rgb;
        t.shown *= max(smoothstep(.06, .15, 1. - dot(soft, float3(.21, .72, .07)) / even),
                       smoothstep(.34, .60, 1. - dot(scan, float3(.21, .72, .07)) / even));
        s = (QuenchSurface)0;
        s.albedo = lerp(mean * (1. + .55 * chips), scan, t.shown) * quenchMaterial.baseColor.rgb * i.color.rgb;
        s.opacity = 1.;
        float2 rough = 1.;
        [branch] if (quenchHasTexture(1)) rough = quenchTexture1.SampleGrad(quenchSampler1, t.uv, t.dx, t.dy).gb;
        s.roughness = quenchMaterial.surface.x * lerp(.93, rough.x, t.shown);
        s.metallic = 0.;
        s.normal = i.normal;
        [branch] if (quenchHasTexture(2)) {
            float3 n = quenchTexture2.SampleGrad(quenchSampler2, t.uv, t.dx, t.dy).rgb * 2. - 1.;
            n.xy = (n.x * t.u + n.y * t.v) * t.shown;
            s.normal = quenchNormalFromMap(i, n * .5 + .5);
        }
        s.occlusion = 1.;
        s.anisotropyDirection = i.tangent.xyz;
        s.backlightTint = 1.;
        s = relief(s, i.world, .0016 * chips * (1. - t.shown));
    } else [branch] if (scattered && quenchHasTexture(0)) {
        const PortPatch p = portPatch(i.uv);
        s = (QuenchSurface)0;
        s.albedo = portSample(quenchTexture0, quenchSampler0, p).rgb * quenchMaterial.baseColor.rgb * i.color.rgb;
        s.opacity = 1.;
        float2 rough = 1.;
        [branch] if (quenchHasTexture(1)) rough = portSample(quenchTexture1, quenchSampler1, p).gb;
        s.roughness = quenchMaterial.surface.x * rough.x;
        s.metallic = quenchMaterial.surface.y * rough.y;
        s.normal = i.normal;
        [branch] if (quenchHasTexture(2)) s.normal = quenchNormalFromMap(i, portSample(quenchTexture2, quenchSampler2, p).rgb);
        s.occlusion = 1.;
        s.anisotropyDirection = i.tangent.xyz;
        s.backlightTint = 1.;
    } else {
        s = portPlain(i);
    }
    // The cooker drops the scale of the normal map.
    const float3 detail = s.normal - i.normal * dot(s.normal, i.normal);
    s.normal = normalize(s.normal + (quenchMaterial.params[0].y - 1.) * detail);
    return s;
}

// One pair of tyres, 0..1: `across` is the distance from the middle of the vehicle.
float portWheels(float across, float half, float width, float blur) {
    return 1. - smoothstep(width - blur, width + blur, abs(abs(across) - half));
}

// Concrete, asphalt and gravel under lorries. kind 1 broomed concrete, 2 asphalt, 3 patched asphalt, 4 gravel, 5 slabs
// with sawn joints.
QuenchSurface portPaving(QuenchSurface s, QuenchSurfaceInput i, float kind) {
    const float2 p = portPlan(i.world);
    const float across = pixelAcross(p), wide = max(length(ddx(p)), length(ddy(p)));
    const float close = 1. - smoothstep(.02, .14, across);
    const bool concrete = kind == 1. || kind == 5.;
    const float broad = valueNoise(p * .021 + 7.3) - .5;
    const float patch = valueNoise(p * .083 + 1.9 * broad) - .5;
    const float cloud = valueNoise(p * .37 + 2.3 * patch) - .5;
    const float fine = lerp(0., valueNoise(p * 2.9 + 1.7 * cloud) - .5, 1. - smoothstep(.10, .34, wide));
    float tone = 1. + .20 * broad + .17 * patch + .10 * cloud + .05 * fine;
    float rough = .05 * patch + .05 * cloud;
    float dirt = 0.;

    [branch] if (kind == 4.) {
        // Lorries press the coral into pale ruts and leave dark fines where the rain has stood.
        const float drift = 2.4 * (valueNoise(float2(p.x * .031, 3.1)) - .5) + 1.1 * patch;
        const float lane = p.y - 14. * floor(p.y / 14.) - 7. - 3. * drift;
        const float ruts = portWheels(lane, 1.05, .30, .22 + .5 * across) * smoothstep(.35, .62, valueNoise(p * float2(.019, .07) + 5.)) * (1. - smoothstep(.6, 3., across));
        const float fines = smoothstep(.10, .34, .7 * patch + .5 * cloud - .3 * ruts);
        tone += .10 * ruts - .26 * fines + .16 * broad;
    }
    [branch] if (kind != 4.) {
        // Lorries keep to lanes for a while, drift and turn off. Each lane of eleven metres has a wander of its own and
        // stretches without any mark.
        float marks = 0.;
        const float lane = floor(p.y / 11.);
        const float2 own = portHash(float2(lane, 17.));
        const float along = p.x + 380. * own.x;
        const float drift = 2.6 * (valueNoise(float2(along * .017, lane * 7.1)) - .5) + 1.3 * (valueNoise(float2(along * .051, lane * 3.7)) - .5);
        const float middle = p.y - 11. * (lane + .5) - 2.2 * (own.y - .5) - drift;
        const float used = smoothstep(.46, .70, valueNoise(float2(along * .013, lane * 5.3 + 11.)));
        const float blur = .10 + .5 * across;
        marks += used * portWheels(middle, 1.02, .27, blur) * (.65 + .5 * cloud);
        marks += .6 * used * portWheels(middle + .34 + .5 * drift, 1.02, .24, blur) * smoothstep(.40, .66, valueNoise(float2(along * .021, lane + 40.)));
        // Where they turn, they scrub: two arcs that begin and end somewhere, no two alike.
        const float2 field = p / 27.;
        const float2 cell = floor(field);
        const float2 h = portHash(cell + 3.), k = portHash(cell + 71.);
        const float2 centre = (cell + .5) * 27. + float2(h.x < .5 ? -1. : 1., h.y < .5 ? -1. : 1.) * (4. + 7. * k);
        const float2 off = p - centre;
        const float round = length(off);
        const float2 inside = abs(field - cell - .5);
        const float shown = step(.45, frac(3.7 * (h.x + k.y))) * smoothstep(.49, .36, max(inside.x, inside.y));
        const float turn = atan2(off.y, off.x);
        const float swept = smoothstep(.1, .5, cos(turn - 6.283 * k.x));
        marks += .85 * shown * swept * portWheels(round - (8. + 5. * h.y), 1.05, .20, blur) * smoothstep(.22, .55, .5 + cloud + .4 * patch);
        marks = saturate(marks) * (1. - smoothstep(.5, 2.5, across));

        // Oil and hydraulic fluid drip where something has stood, and spread thin.
        const float2 drops = p / 6.3;
        const float2 spot = floor(drops), q = portHash(spot + 131.);
        const float2 at = (drops - spot - .5 - .5 * (q - .5)) * 6.3;
        const float size = lerp(.10, .62, q.x * q.x);
        const float shape = length(at * float2(1., 1. + .7 * q.y)) + .22 * size * (4. * fine + 2. * cloud);
        const float leaked = step(.66, frac(7.3 * (q.x + q.y))) * (1. - smoothstep(.45 * size, size + .5 * across, shape));

        const float black = concrete ? .30 : .20;
        dirt = marks * black + leaked * (concrete ? .42 : .34);
        rough -= .11 * marks + .22 * leaked;
        // Dust settles beside the wheel tracks and against whatever stands still.
        tone += .05 * smoothstep(.1, .4, patch + .5 * cloud) * (1. - marks);
    }
    [branch] if (kind == 5.) {
        // Bays of six metres, poured in turn: each has a tone of its own, and the seal in the joint is dark.
        const float2 bay = p / 6., node = floor(bay);
        tone *= .955 + .09 * portHash(node + 211.).x;
        const float2 edge = (.5 - abs(bay - node - .5)) * 6.;
        const float2 pixel = fwidth(p);
        const float2 line2 = (1. - smoothstep(.006, .012 + pixel, edge)) * min(1., .018 / (.012 + pixel));
        const float joint = max(line2.x, line2.y);
        const float crumb = (1. - smoothstep(.01, .16, min(edge.x, edge.y) + .1 * cloud)) * close;
        tone *= 1. - .10 * crumb;
        dirt = max(dirt, .72 * joint);
        s.occlusion *= 1. - .3 * joint;
    }
    s.albedo *= max(.4, tone) * lerp(1., concrete ? float3(.10, .10, .105) : float3(.20, .20, .205), dirt);
    s.roughness = clamp(s.roughness + rough, .34, 1.);
    return s;
}
