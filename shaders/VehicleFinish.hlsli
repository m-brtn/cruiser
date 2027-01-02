// The finishes of a vehicle (vehicle.hlsl). kind 20 lacquer, 21 glass, 22 lamp cover, 23 reflector, 24 chrome, 25 prism and lens,
// 26 rubber, 27 plastic, 28 bare metal, 29 cloth, 30 closed pane, 31 enamel, 32 the black print on glass, 33 the paint of a lorry.

float vehicleHash(float3 p) {
    p = frac(p * float3(.1031, .1030, .0973));
    p += dot(p, p.yzx + 33.33);
    return frac((p.x + p.y) * p.z);
}

struct VehiclePlace {
    float3 at;     // in the frame of the model (m): +Z ahead, +X her left side, 0 under the tyres
    float3 normal; // in that frame
    float own;     // a number of her own, 0..1
    float pixel;   // m
};
VehiclePlace vehiclePlace(QuenchSurfaceInput i) {
    VehiclePlace p;
    p.at = i.local;
    p.normal = i.localNormal;
    const float3 origin = i.world - mul(i.local, i.axes);
    p.own = vehicleHash(floor(float3(origin.xz * 4., 7.)));
    p.pixel = max(length(ddx(i.local)), length(ddy(i.local)));
    return p;
}

// Dust that the wheels throw up and the rain leaves: densest at the sills and behind the wheels, thin on everything that looks up.
float vehicleDust(VehiclePlace p) {
    const float broad = valueNoise(p.at.zy * 1.7 + 9. * p.own), fine = valueNoise(p.at.zy * 9. + p.at.x * 5.);
    const float low = 1. - smoothstep(.16, .78, p.at.y + .26 * (broad - .5) + .09 * (fine - .5));
    const float top = saturate(p.normal.y) * (.5 + .5 * valueNoise(p.at.xz * 2.3 + 5. * p.own));
    return saturate((.25 + .75 * p.own) * (.58 * low * low + .12 * top + .04 * broad));
}
static const float3 vehicleSoil = float3(.235, .215, .180);

// Single specks of dirt and dried drops. wide: the size of a cell (m).
float vehicleSpecks(VehiclePlace p, float wide, float share) {
    const float seen = 1. - smoothstep(.12 * wide, .45 * wide, p.pixel);
    if (seen <= 0.) return 0.;
    const float3 q = p.at / wide, node = floor(q);
    const float h = vehicleHash(node + 31. * p.own);
    const float3 off = frac(q) - .5 - .5 * (float3(frac(h * 17.), frac(h * 41.), frac(h * 73.)) - .5);
    return seen * step(1. - share, h) * (1. - smoothstep(.06, .09 + .16 * frac(h * 97.), length(off)));
}

// Chips that stones knock out of the lacquer: 1 to 4 mm wide, each with a hard, uneven edge. x the chip, y the primer that shows in it.
float2 vehicleStones(VehiclePlace p, float share) {
    const float wide = .034, seen = 1. - smoothstep(.0012, .0045, p.pixel);
    if (seen <= 0.) return 0.;
    const float3 q = p.at / wide, node = floor(q);
    const float h = vehicleHash(node + 17. * p.own);
    if (h < 1. - share) return 0.;
    const float3 off = (frac(q) - .5 - .6 * (float3(frac(h * 17.), frac(h * 41.), frac(h * 73.)) - .5)) * wide;
    const float r = .0005 + .0015 * pow(frac(h * 97.), 2.) , wave = .00045 * (valueNoise(p.at.zy * 1400. + p.at.x * 900.) - .5);
    return seen * float2(1. - smoothstep(r - .5 * p.pixel, r + .5 * p.pixel + .0001, length(off) + wave), frac(h * 29.));
}

// How sharply the sheet is bent here (1/m): a pressed edge has a radius of a few millimetres. Only where its bevel is wider than a pixel.
float vehicleBend(VehiclePlace p) {
    const float3 dx = ddx(p.normal), dy = ddy(p.normal);
    return max(length(dx), length(dy)) / max(p.pixel, 1e-5);
}

// Where the paint of a working lorry is gone: at edges that are knocked, and in small chips low on what faces ahead.
// x bare steel or primer, y the rust round it.
float2 vehicleChips(VehiclePlace p, float wear) {
    const float near = 1. - smoothstep(.003, .012, p.pixel);
    if (near <= 0.) return 0.;
    const float patch_ = valueNoise(p.at.zy * 3.7 + 2.9 * p.at.x + 11. * p.own);
    const float grain = .6 * valueNoise(p.at.zy * 61. + p.at.x * 47.) + .4 * valueNoise(p.at.xy * 173. + p.at.z * 131.);
    const float edge = smoothstep(25., 110., vehicleBend(p)) * smoothstep(.35, .75, patch_) * (1. - .8 * smoothstep(.7, 1.15, p.at.y)); // nothing knocks against a door up there
    const float ahead = smoothstep(.5, .9, p.normal.z) * (1. - smoothstep(.5, 1.7, p.at.y)) * .55;
    const float scuffs = smoothstep(.66, .9, patch_) * (1. - smoothstep(.35, 1.1, p.at.y)) * .5;
    const float gone = wear * saturate(edge + scuffs + ahead * .6);
    const float bare = smoothstep(1.02 - .55 * gone, 1.06 - .55 * gone, grain + .32 * gone);
    const float round_ = smoothstep(.94 - .6 * gone, 1.06 - .5 * gone, grain + .32 * gone);
    return near * float2(bare, saturate(round_ - bare));
}

// A car pane: clear, with the green of iron in it. Dust in a thin even veil, thicker along its lower edge, and single dried drops.
QuenchSurface vehicleGlass(QuenchSurface s, QuenchSurfaceInput i, VehiclePlace p, bool cover, bool closed) {
    const float grazing = pow(1. - saturate(abs(dot(i.view, i.normal))), 4.);
    const float veil = .35 + .65 * valueNoise(p.at.zy * 3.1 + p.at.x * 2.3 + 7. * p.own);
    const float runs = (1. - smoothstep(.35, .7, abs(p.normal.y))) * smoothstep(.45, .85, valueNoise(float2((p.at.z + p.at.x) * 34., p.at.y * 1.6)));
    // Dust lies as a film with the round marks of dried drops in it: no single bright specks, they look like snow.
    const float drops = smoothstep(.52, .78, valueNoise(p.at.zy * 210. + p.at.x * 170.)) * (1. - smoothstep(.0015, .006, p.pixel));
    const float foot = smoothstep(.30, .75, valueNoise(p.at.zy * float2(7., 11.) + 3. * p.own));
    const float dirt = saturate((.35 + .9 * p.own) * ((cover ? .05 : .085) * veil * (.8 + .4 * foot) + .07 * runs + (cover ? .01 : .045) * drops * veil));
    s.metallic = 0.;
    s.coat = 1.;
    s.coatRoughness = .03 + .22 * dirt;
    s.coatReflectance = .038;
    if (closed) {
        s.opacity = 1.;
        s.roughness = .3;
        return s;
    }
    s.opacity = lerp(lerp(s.opacity, 1., dirt), .9, grazing * (cover ? .5 : 1.));
    s.albedo = lerp(cover ? .02 : float3(.014, .019, .017), float3(.27, .255, .22), saturate(2.2 * dirt));
    const float closes = quenchMaterial.params[2].y, detail = max(i.custom.y, .1);
    const float shut = closes > 0. ? smoothstep(.55, .95, distance(i.world, quenchFrame.cameraPos.xyz) / (closes * detail)) : 0.;
    s.opacity = lerp(s.opacity, 1., shut);
    s.albedo = lerp(s.albedo, float3(.024, .028, .029), shut);
    s.roughness = lerp(s.roughness, .3, shut);
    return s;
}

QuenchSurface vehicleFinish(QuenchSurfaceInput i, float kind) {
    const VehiclePlace p = vehiclePlace(i);
    QuenchSurface s = portPlain(i);
    const float3 detail = s.normal - i.normal * dot(s.normal, i.normal);
    s.normal = normalize(s.normal + (quenchMaterial.params[0].y - 1.) * detail);
    [branch] if (kind == 21. || kind == 22. || kind == 30.) return vehicleGlass(s, i, p, kind == 22., kind == 30.);
#if defined(QUENCH_ENTRY_surface_gbuffer_fs)
    const float dust = 0.; // the prepass takes the normal and how sharp the mirror is
#else
    const float dust = vehicleDust(p);
#endif
    const float facing = saturate(dot(i.view, i.normal));
    // An image in the lacquer of a car that is a few centimetres high on the screen is not worth a ray.
    const float far = smoothstep(.012, .03, p.pixel);
    [branch] if (kind == 20. || kind == 31. || kind == 33.) {
        // Flakes of aluminium under the lacquer of most colours, none under white, red and yellow.
        const float3 c = s.albedo;
        const float high = max(c.r, max(c.g, c.b)), low = min(c.r, min(c.g, c.b)), bright = luminance(c);
        const float flakes = kind != 20. ? 0. : (1. - smoothstep(.55, .72, bright)) * (1. - smoothstep(.45, .75, (high - low) / max(high, .01)));
        const float seen = 1. - smoothstep(.0004, .0022, p.pixel);
        const float spark = vehicleHash(floor(p.at * 1500.));
        // The flakes lie flat in the paint, so it is bright seen straight on and dark along the surface. Made of metal they
        // would take the sharp image of the lacquer over them and look like chrome.
        s.metallic = 0.;
        s.roughness = lerp(.5, .34, flakes);
        s.albedo = c * lerp(1., (.50 + .62 * facing) * (1. + seen * (.16 * (spark - .5) + .7 * step(.992, spark))), flakes);
        // Road film, and mud in specks behind the wheels.
        const float mud = vehicleSpecks(p, .012, .5 * saturate(dust * 1.6)) ;
        const float film = saturate(.75 * dust + .55 * mud);
        s.coat = kind == 31. ? .55 : 1.;
        s.coatRoughness = lerp(kind == 20. ? .055 : kind == 33. ? .11 : .32, .32, far) + .30 * dust;
        s.coatReflectance = .045 * (1. - .6 * mud);
        s.albedo = lerp(s.albedo, vehicleSoil, film);
        [branch] if (kind != 20.) {
            const float2 chips = vehicleChips(p, .55 + .45 * p.own);
            // Rain takes the rust down the sheet and leaves soot under ledges.
            const float streak = smoothstep(.55, .95, valueNoise(float2((p.at.x + p.at.z) * 26., p.at.y * 1.1 + 4. * p.own))) * (1. - abs(p.normal.y));
            s.albedo *= 1. - .16 * streak * bright;
            s.albedo = lerp(s.albedo, float3(.20, .095, .045), .75 * chips.y);
            s.albedo = lerp(s.albedo, lerp(float3(.13, .12, .115), float3(.16, .07, .035), step(.5, frac(7. * p.own + 3. * p.at.y))), chips.x);
            s.coat *= 1. - chips.x;
            s.roughness = lerp(s.roughness, .62, chips.x);
        } else {
            // Stones of the road on the nose.
            const float2 stones = vehicleStones(p, .16 * smoothstep(.45, .8, p.normal.z + .5 * p.normal.y) * smoothstep(.5, 1.3, p.at.z) * (.25 + p.own));
            s.albedo = lerp(s.albedo, lerp(float3(.30, .29, .27), float3(.07, .05, .04), step(.45, stones.y)), stones.x);
            s.coat *= 1. - stones.x;
            // The orange peel of sprayed lacquer: an image in it is never quite straight.
            const float still = 1. - smoothstep(.0012, .004, p.pixel);
            [branch] if (still > 0.) {
                const float3 q = p.at * 95.;
                s.normal = normalize(s.normal + still * .0016 * (float3(valueNoise(q.yz + q.x), valueNoise(q.zx + q.y), valueNoise(q.xy + q.z)) - .5));
            }
        }
        return s;
    }
    [branch] if (kind == 23.) {
        // A bowl of evaporated aluminium. vehicleSurroundings says what it mirrors: mostly itself, not the sky.
        s.metallic = .95;
        s.roughness = clamp(s.roughness, .30, .5);
        return s;
    }
    if (kind == 24.) s.metallic = 1., s.roughness = lerp(clamp(s.roughness, .08, .2), .32, far);
    if (kind == 25.) {
        s.coat = 1.;
        s.coatRoughness = lerp(.04, .32, far);
        s.coatReflectance = .045;
    }
    if (kind == 32.) s.roughness = .32;
    [branch] if (kind == 27.) {
        // Moulded plastic bleaches where the sun lies on it, and a knock leaves a pale scratch.
        const float old = (.25 + .75 * p.own) * (.25 + .75 * saturate(p.normal.y)) * (.5 + valueNoise(p.at.xz * 3.3 + p.at.y * 4.1));
        s.albedo = lerp(s.albedo, max(s.albedo, .5 * s.albedo + .060), .55 * saturate(old));
        const float near = 1. - smoothstep(.0015, .007, p.pixel);
        [branch] if (near > 0. && p.at.y < 1.3) {
            const float2 q = float2(p.at.x + p.at.z, p.at.y);
            const float lines_ = smoothstep(.80, .93, valueNoise(float2(q.x * 9. + 4. * q.y, 210. * (q.y + .12 * q.x)))) * smoothstep(.55, .8, valueNoise(q * 6.3 + 9. * p.own));
            const float knocked = smoothstep(40., 140., vehicleBend(p)) * smoothstep(.45, .8, valueNoise(q * 21. + 3.));
            s.albedo = lerp(s.albedo, .16, near * .55 * saturate(lines_ + .7 * knocked));
        }
    }
    if (kind == 26.) s.roughness = clamp(s.roughness, .55, 1.);
    s.albedo = lerp(s.albedo, vehicleSoil, (kind == 26. ? .45 : kind == 27. ? .6 : .5) * dust);
    s.roughness = lerp(s.roughness, .9, .8 * dust);
    s.metallic *= 1. - .8 * dust;
    return s;
}

// What a vehicle mirrors where no ray was traced. Below the horizon the engine has the dark green of deep water. Here it is the
// yard: pale ground in the sun, dark close under the car, and the sheds and boxes that stand along the horizon.
float4 vehicleSurroundings(QuenchSurfaceInput i, QuenchSurface s, float3 R, float roughness, float3 sun, inout float3 ambient) {
    const float3 up = float3(0, 1, 0);
    const float3 open = quenchAmbient(up), light = quenchFrame.sunColor.rgb * (quenchFrame.sunDir.w * saturate(quenchFrame.sunDir.y) / QUENCH_PI);
    const float kind = quenchMaterial.params[0].x;
    [branch] if (kind == 23.) {
        // Inside a lamp every ray meets the bowl a few times before it leaves. Bright above, dark where it sees the housing.
        const float3 r = mul(i.axes, R);
        const float grey = luminance(open);
        const float ring = .5 + .5 * sin(26. * r.y + 9. * r.x);
        const float shine = lerp(.30, 1.5, smoothstep(-.35, .75, r.y)) * lerp(.55, 1.2, ring * ring);
        return float4(grey * shine * float3(1., 1.01, 1.03) + .10 * light * smoothstep(.2, .9, r.y), 1.);
    }
    const float down = smoothstep(.02, -.06 - roughness, R.y);
    if (down <= 0.) return 0.;
    // The ground where the mirrored ray meets it.
    const float away = max(i.local.y, .02) / max(-R.y, .05);
    const float shade = smoothstep(.1, 1.6, away);
    return float4((open + light * .8 * shade) * float3(.125, .120, .112) * lerp(.35, 1., shade), down);
}
