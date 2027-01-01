// What the port adds to the scans of Saltwind: ground that nobody has laid out in squares, and what the sea does to
// everything that stands in it. The frame of the site keeps both in place through every turn of its map.
//
// params[0]: x the kind (Port::finish), y the strength of the normal map, z what PortNight.hlsli makes of the lamps
// params[1]: cos and sin of the turn of the site, its origin (world xz)

float2 portPlan(float3 world) {
    const float4 f = quenchMaterial.params[1];
    const float2 d = world.xz - f.zw;
    return float2(f.x * d.x - f.y * d.y, f.y * d.x + f.x * d.y);
}
float3 portAxis() { return float3(quenchMaterial.params[1].x, 0, -quenchMaterial.params[1].y); }  // +X of the plan
float3 portAcross() { return float3(quenchMaterial.params[1].y, 0, quenchMaterial.params[1].x); } // +Z, towards the sea

float2 portHash(float2 node) {
    float3 h = frac(node.xyx * float3(.1031, .1030, .0973));
    h += dot(h, h.yzx + 33.33);
    return frac((h.xx + h.yz) * h.zy);
}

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

// The standard surface without an emissive picture: in that slot, or in the one for roughness and metal, lies the light of the lamps.
QuenchSurface portPlain(QuenchSurfaceInput i) {
    QuenchSurface s = (QuenchSurface)0;
    const float4 base = quenchMaterial.baseColor * quenchTexture0.Sample(quenchSampler0, i.uv) * i.color;
    float2 rough = 1.;
    [branch] if (quenchHasTexture(1) && quenchMaterial.params[0].z >= 0.) rough = quenchTexture1.Sample(quenchSampler1, i.uv).gb;
    s.albedo = base.rgb;
    s.opacity = base.a;
    s.roughness = saturate(quenchMaterial.surface.x * rough.x);
    s.metallic = saturate(quenchMaterial.surface.y * rough.y);
    s.normal = i.normal;
    [branch] if (quenchHasTexture(2)) s.normal = quenchNormalFromMap(i, quenchTexture2.Sample(quenchSampler2, i.uv).rgb);
    s.emissive = quenchMaterial.emissive.rgb;
    s.occlusion = 1.;
    s.anisotropyDirection = i.tangent.xyz;
    s.backlightTint = 1.;
    s.coat = quenchMaterial.coat.x;
    s.coatRoughness = quenchMaterial.coat.y;
    s.coatReflectance = quenchMaterial.coat.z;
    return s;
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

// The belts that a warm sea with hardly any tide leaves on a wall: grey where spray dries, black film above the water,
// a pale crust of oysters and barnacles at it, turf in olive and rust below. They wander and break off, and each
// surface keeps more or less of them. Heights in metres over the still sea.
// References: photographs of quay walls and piles in the Caribbean, linked in the devlog.
QuenchSurface portWaterline(QuenchSurface s, QuenchSurfaceInput i) {
    const float2 p = portPlan(i.world);
    const float3 n = abs(i.normal);
    const bool flat_ = n.y > .8;
    const float2 face = flat_ ? p : float2(p.x + .83 * p.y, i.world.y);
    const float wide = max(length(ddx(face)), length(ddy(face)));
    const float near = 1. - smoothstep(.012, .07, wide), middling = 1. - smoothstep(.05, .35, wide);
    const float long_ = valueNoise(face * float2(.23, .31) + 4.7) - .5;
    const float slow = valueNoise(face * float2(1.13, .9) + 3. * long_) - .5;
    const float clump = middling * (valueNoise(face * 5.3 + 1.7 * slow) - .5);
    const float grain = near * (valueNoise(face * 23. + 3. * clump) - .5);
    // Water runs down a wall and stands on a floor: a deck near the sea takes a pattern without a direction.
    const float runs = middling * (flat_ ? .6 * (valueNoise(p * 2.3 + slow) - .5) : valueNoise(face * float2(6.1, .55) + slow) - .5);
    const float y = i.world.y;
    const float h = y + .26 * long_ + .22 * slow + .12 * clump;

    // Spray keeps the lower metre damp, with runs up and down.
    const float damp = 1. - smoothstep(.45, 1.5, h + .5 * runs);
    s.albedo *= lerp(1., float3(.70, .69, .66), damp);
    // Salt dries at the upper edge of it.
    const float salt = smoothstep(.05, .4, slow + clump + .6 * runs) * smoothstep(.7, 1.1, h) * (1. - smoothstep(1.2, 1.7, h));
    s.albedo = lerp(s.albedo, float3(.42, .41, .38), .16 * salt * (1. - s.metallic));

    const float film = (1. - smoothstep(.22, .62, h + .22 * runs)) * saturate(.86 + .8 * slow + .5 * clump);
    const float3 black = float3(.036, .037, .030) * (1. + .5 * clump);
    s.albedo = lerp(s.albedo, black, .80 * film);

    // Barnacles and oysters grow over one another in a crust of small plates with dark gaps. The crust breaks off in
    // colonies. Further off only the share of the wall that it covers is left: drawn as patches it looked like leaves.
    const float belt = smoothstep(-.52, -.18, h) * (1. - smoothstep(.02, .26, h));
    const float colony = belt * smoothstep(-.20, .30, .62 * slow + .55 * clump + .25 * long_);
    float shells = .55 * colony, tone = .74, dome = 0.;
    [branch] if (near * colony > .01) {
        const float2 bent = float2(valueNoise(face * 31.), valueNoise(face * 31. + 57.)) - .5;
        const float2 q = face * float2(52., 44.) + 1.1 * bent, node = floor(q);
        float first = 9., second = 9.;
        float2 plate = 0.;
        for (int k = 0; k < 9; ++k) {
            const float2 c = node + float2(k % 3 - 1, k / 3 - 1);
            const float2 a = portHash(c + 17.), d = q - c - .5 - .86 * (a - .5);
            const float e = dot(d, d);
            if (e < first) {
                second = first;
                first = e;
                plate = a;
            } else {
                second = min(second, e);
            }
        }
        const float gap = sqrt(second) - sqrt(first);
        const float grown = smoothstep(-.05, .12, 1.15 * colony - .12 - .75 * frac(5.3 * plate.x + 3.1 * plate.y) * (1.2 - colony));
        const float whole = grown * smoothstep(.02, .16, gap);
        shells = lerp(shells, grown * (.62 + .38 * whole), near);
        tone = lerp(tone, (.46 + .62 * plate.y) * lerp(.42, 1., whole), near);
        dome = near * whole * (.5 + plate.x);
    }
    s.albedo = lerp(s.albedo, float3(.268, .250, .205) * tone, .86 * shells);

    const float below = 1. - smoothstep(-.42, -.02, h);
    const float turf = below * saturate(.88 + .5 * clump);
    const float sponge = smoothstep(.17, .30, slow * .7 + clump * .55 + .12 * long_);
    float3 green = lerp(float3(.060, .066, .026), float3(.105, .083, .042), saturate(.5 + 1.6 * slow + grain));
    green = lerp(green, lerp(float3(.155, .062, .030), float3(.170, .118, .034), step(0., long_)), .55 * sponge);
    s.albedo = lerp(s.albedo, green * (.82 + .8 * grain + .4 * clump), .93 * turf);

    const float covered = saturate(film + shells + turf);
    s.metallic *= 1. - covered;
    const float wet = 1. - smoothstep(-.05, .42, h);
    s.roughness = lerp(lerp(s.roughness, .86, covered), .34 + .22 * shells, .8 * wet);
    s.occlusion *= 1. - .30 * near * colony * (1. - shells);
    s.normal = normalize(lerp(s.normal, i.normal, .6 * covered));
    return relief(s, i.world, .0035 * dome + near * .006 * turf * (clump + grain));
}

// A pane seen from outside. By day it is dark and mirrors the sky. At night some rooms are lit, each as a whole and
// brightest under its ceiling. A pane with a warm colour of its own (red over .5) always is: a hall, a cab, a gate.
QuenchSurface portWindow(QuenchSurface s, QuenchSurfaceInput i, float night) {
    const float2 p = portPlan(i.world);
    const float3 n = i.normal;
    const float along = dot(p, abs(dot(n, portAxis())) > .7 ? float2(0, 1) : float2(1, 0));
    const float2 room = float2(along / 4.2, (i.world.y - .4) / 3.3), node = floor(room);
    const float2 h = portHash(node + floor(dot(p, float2(.013, .017))) * 5.);
    const bool always = i.color.r > .5;
    // What looks up is the solar panel of a mark or a skylight, and has no room behind it.
    const float lit = always ? 1. : step(.62, h.x) * step(abs(n.y), .45);
    const float ceiling = .55 + .45 * smoothstep(.15, .95, frac(room.y));
    const float inside = .75 + .5 * valueNoise(float2(along * 1.9, i.world.y * 1.3) + 9. * h);
    const float3 colour = always ? i.color.rgb : lerp(float3(1., .74, .46), float3(.82, .93, 1.), step(.55, h.y));
    s.emissive += night * lit * colour * ceiling * inside * (always ? 1.35 : .62 + .5 * h.y);
    if (always) s.albedo = float3(.05, .05, .052);
    s.coat = 1.;
    s.coatRoughness = .05 + .04 * h.x;
    s.coatReflectance = .055;
    return s;
}

// A pane that one looks through: a cab, a booth, the control room. Salt and dust lie on it in faint runs, more of them
// low down. From the side it is a mirror. params[2].y: how far off it has closed, over the detail of the part, because
// the coarse levels have a dark sheet in its place, which is `closed` from the start.
QuenchSurface portPane(QuenchSurface s, QuenchSurfaceInput i, float detail, bool closed) {
    const float2 p = portPlan(i.world);
    const float along = dot(p, abs(dot(i.normal, portAxis())) > .7 ? float2(0, 1) : float2(1, 0));
    // Runs of unlike width, broken on the way down, and none on a pane that leans back: rain washes that one evenly.
    const float upright = 1. - smoothstep(.25, .5, abs(i.normal.y));
    const float runs = valueNoise(float2(along * 41., i.world.y * 1.9)) * valueNoise(float2(along * 9., i.world.y * .8 + 3.1));
    const float film = .6 * valueNoise(float2(along * 1.3, i.world.y * .9) + 7.3) + .4 * valueNoise(i.world.xz * 7. + i.world.y * 5.);
    const float dirt = upright * .45 * smoothstep(.34, .8, runs) + .32 * film * film;
    const float grazing = pow(1. - saturate(abs(dot(i.view, i.normal))), 4.);
    s.opacity = lerp(s.opacity + .11 * dirt, .92, grazing);
    s.albedo = lerp(float3(.03, .034, .034), float3(.27, .26, .23), saturate(1.4 * dirt));
    s.coat = 1.;
    s.coatRoughness = .035 + .16 * dirt;
    s.coatReflectance = .055;
    s.metallic = 0.;
    const float closes = quenchMaterial.params[2].y;
    const float shut = closed ? 1. : closes > 0. ? smoothstep(.55, .95, distance(i.world, quenchFrame.cameraPos.xyz) / (closes * detail)) : 0.;
    s.opacity = lerp(s.opacity, 1., shut);
    if (!closed) s.albedo = lerp(s.albedo, float3(.024, .028, .029), shut);
    s.roughness = lerp(s.roughness, .3, shut); // the sheet in front mirrors, not the dark behind it
    return s;
}
