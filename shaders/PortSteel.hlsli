// Sheet steel in the salt air: 15 the skins of the boxes, 16 enamel on posts and machines, 17 galvanised steel, 18 profiled
// sheet and painted walls. Include it after PortFinish.hlsli.
//
// The maps of Saltwind hold what every copy has: coat, lettering, form, and where a frame rusts first. What the years have done to the single
// box or post stands here and comes from a number of its own, so two boxes of one picture never look alike.
// References: the photographs linked in Saltwind's docs/port/steel-look.md.

// The prepass and the rays want the form and a colour that is right on the whole. Rust, scrapes and grain are drawn once, for the eye.
// The roughness of the sound coat has to be the same in both: reflections are traced by that of the prepass, and a pixel that turns out
// smoother has none, which shows as black specks.
#if defined(QUENCH_ENTRY_surface_gbuffer_fs) || QUENCH_SURFACE_HIT
#define PORT_STEEL_PLAIN 1
#else
#define PORT_STEEL_PLAIN 0
#endif

static const float3 steelDeep = float3(.040, .0145, .0085), steelRust = float3(.118, .034, .0125), steelFresh = float3(.245, .079, .0215);
static const float steelYard = 2.5; // m, height of the yard over the sea

// Four chances of one part, 0 to 1. custom.w holds a number of its own (Port.cpp). Without one the code of its lamps has to do.
float4 steelChance(QuenchSurfaceInput i) {
    const float seed = i.custom.w > 0. ? i.custom.w : frac(floor(i.custom.z * .25 + .5) * .6180339);
    return frac((seed + .137) * float4(91.7, 57.3, 133.1, 211.9));
}

// Place on a wall: along it and up, metres.
float2 steelFace(QuenchSurfaceInput i) {
    const float2 p = portPlan(i.world);
    const float3 n = abs(i.normal);
    return n.y > .7 ? p : float2(p.x + .83 * p.y, i.world.y); // both ways of the plan in one, so a fold in the sheet does not break it
}
// The same on a post or a machine, unrolled as the map lies on it. `metres`: the size of the map. Far levels have none.
float2 steelSkin(QuenchSurfaceInput i, float metres) {
    [branch] if (quenchHasTexture(0)) return i.uv * float2(metres, -metres);
    return steelFace(i);
}
float steelWide(float2 face) { return max(length(ddx(face)), length(ddy(face))); }
float steelGrey(float3 c) { return dot(c, float3(.2126, .7152, .0722)); }

// The lattice of the noise turned out of the plumb. Upright it drew small squares into every patch of rust.
float steelNoise(float2 p) { return valueNoise(float2(.819 * p.x - .574 * p.y, .574 * p.x + .819 * p.y)) - .5; }

// Four noises of one scale for little more than the price of one.
float4 steelHash(float2 node) {
    float4 h = frac(node.xyxy * float4(.1031, .1030, .0973, .1099));
    h += dot(h, h.wzxy + 33.33);
    return frac((h.xxyz + h.yzzw) * h.zywx);
}
float4 steelFour(float2 p) {
    p = float2(.819 * p.x - .574 * p.y, .574 * p.x + .819 * p.y);
    const float2 node = floor(p), f = p - node, k = f * f * (3. - 2. * f);
    return lerp(lerp(steelHash(node), steelHash(node + float2(1., 0.)), k.x), lerp(steelHash(node + float2(0., 1.)), steelHash(node + 1.), k.x), k.y);
}

// Where a coat has gone. x the stain round it and under it, y the rust, z its dark middle.
float3 steelMost(float3 a, float3 b) { return max(a, b); }

// What frays the edge of a place that rusts, -1 to 1: lengths of a hand and more, flakes of 3 cm, crumbs of 1 cm, each as far as a pixel shows it.
// Only where there is rust to fray, for most of a wall is whole.
float steelRag(float2 own, float wide) {
    float rag = 0.;
    [branch] if (wide < .20) rag = (1. - smoothstep(.06, .20, wide)) * (.62 * steelNoise(own * 9.7) + .55 * steelNoise(own * 3.7 + 7.));
    [branch] if (wide < .020) rag += .80 * (1. - smoothstep(.010, .020, wide)) * steelNoise(own * 31. + 2. * rag);
    [branch] if (wide < .009) rag += .45 * (1. - smoothstep(.0025, .009, wide)) * steelNoise(own * 79. + 2. * rag);
    return rag;
}

// A bruise in some of the cells, each of its own size and place: a torn patch, the stain round it and a run of rusty water, much longer than
// the patch is wide. The cell holds the run, so nothing is cut off at its edge.
float3 steelBruise(float2 face, float2 cell, float share, float2 size, float wide) {
    const float2 q = face / cell, node = floor(q), h = portHash(node + 11.), k = portHash(node + 71.);
    [branch] if (frac(7.1 * h.x + 3.3 * k.y) >= share) return 0.;
    const float2 d = (q - node - float2(.25 + .5 * h.x, .66 + .20 * h.y)) * cell;
    const float r = lerp(size.x, size.y, k.y * k.y * k.y), seen = max(r, .8 * wide), thin = r / seen;
    const float down = -d.y, long_ = min(.60 * cell.y, r * lerp(5., 24., k.x) + .08);
    [branch] if (abs(d.x) > 2.6 * seen || d.y > 3.4 * seen || down > max(long_, 3.4 * seen)) return 0.;
    const float rag = steelRag(face, wide), t = saturate(down / long_);
    const float away = length(d * float2(1.2, .8)) + clamp(1.3 * rag, -.6, .7) * r;
    const float half_ = max(.55 * r * (1. - .35 * t), .7 * wide);
    const float run = smoothstep(-.6 * r, .3 * r, down) * (1. - t) * (1. - t) * smoothstep(half_, .25 * half_, abs(d.x + .5 * rag * r)) * min(1., .55 * r / half_);
    const float halo = smoothstep(2.0 * seen, .7 * seen, away) * thin * thin;
    return float3(max(run, .8 * halo), smoothstep(seen, .80 * seen, away) * thin * thin, smoothstep(.80 * seen, .35 * seen, away) * thin * thin);
}

// Rust over a coat: an orange stain, red brown in it, nearly black where it is old. From afar the eye has the orange only.
QuenchSurface steelRusted(QuenchSurface s, float3 gone, float tone, float far) {
    s.albedo = lerp(s.albedo, .45 * s.albedo * float3(.86, .48, .26) + .55 * lerp(steelRust, steelFresh, .75), .72 * gone.x * (1. - gone.y));
    const float3 iron = lerp(lerp(steelFresh, steelRust, saturate(.55 - .35 * far + 1.2 * tone)), steelDeep, .85 * gone.z * saturate(.8 + tone) * (1. - .7 * far));
    s.albedo = lerp(s.albedo, iron, .95 * gone.y);
    s.roughness = lerp(s.roughness, .92, gone.y);
    s.metallic *= 1. - gone.y;
    return s;
}

// The sun turns the binder of a coat to chalk: paler and greyer, never another hue.
float3 steelChalk(float3 coat, float much) {
    const float grey = steelGrey(coat);
    return lerp(coat, 1.10 * lerp(grey * float3(1.06, 1., .90), coat, .55) + .010, much);
}

// Letters nearer than the map was drawn for: where two colours meet in a texel or two, the edge stands half way between them, sharp.
float3 steelCrisp(float3 here, float2 uv, float much) {
    // Most of a wall has no letter near: the mean of eight texels is the coat itself.
    [branch] if (abs(steelGrey(quenchTexture0.SampleLevel(quenchSampler0, uv, 3.).rgb * quenchMaterial.baseColor.rgb) - steelGrey(here)) < .02) return here;
    float2 size;
    quenchTexture0.GetDimensions(size.x, size.y);
    float3 dark = here, pale = here;
    float low = steelGrey(here), high = low, mid = 0.;
    [unroll] for (int k = 0; k < 4; ++k) {
        const float2 way = float2(k & 1 ? 1. : -1., k & 2 ? 1. : -1.);
        mid += .25 * steelGrey(quenchTexture0.SampleLevel(quenchSampler0, uv + .5 * way / size, 0.).rgb * quenchMaterial.baseColor.rgb); // a smooth field, so the edge has no steps
        const float3 c = quenchTexture0.SampleLevel(quenchSampler0, uv + 1.25 * (k < 2 ? float2(way.x, 0.) : float2(0., way.x)) / size, 0.).rgb * quenchMaterial.baseColor.rgb;
        const float g = steelGrey(c);
        if (g < low) { low = g; dark = c; }
        if (g > high) { high = g; pale = c; }
    }
    const float t = (mid - low) / max(high - low, 1e-4);
    return lerp(here, lerp(dark, pale, smoothstep(.34, .60, t)), much * smoothstep(.24, .42, high - low));
}

QuenchSurface steelBox(QuenchSurface s, QuenchSurfaceInput i) {
    const float4 chance = steelChance(i);
    const float2 face = steelFace(i), own = face + 37. * chance.xy; // no two boxes cut the same piece out of the noise
    const float wide = steelWide(face);
    const float near = 1. - smoothstep(.0025, .009, wide), middling = 1. - smoothstep(.05, .22, wide);
    // From 430 m on one model stands for all boxes. Until then each comes back to the mean.
    const float self = 1. - smoothstep(240., 400., distance(i.world, quenchFrame.cameraPos.xyz));
    const float3 later = quenchTexture1.Sample(quenchSampler1, i.uv).rgb; // red: how soon rust, green: roughness and dirt, blue: 1 on a rib, 0 between
    const float upright = 1. - smoothstep(.5, .8, abs(i.normal.y));
    const float crown = smoothstep(.2, .8, later.b), pan = 1. - later.b;
#if !PORT_STEEL_PLAIN
    [branch] if (wide < .007) s.albedo = steelCrisp(s.albedo / max(i.color.rgb, .01), i.uv, 1. - smoothstep(.004, .007, wide)) * i.color.rgb;
#endif
    // The plan tints a box. A small difference between its colours made one box lilac and the next turquoise: that much a fleet never varies.
    const float3 tint = max(i.color.rgb, .01);
    const float whole = steelGrey(tint), strong = smoothstep(.20, .42, (max(tint.r, max(tint.g, tint.b)) - min(tint.r, min(tint.g, tint.b))) / whole);
    s.albedo *= lerp(whole / tint, 1., lerp(.30, 1., strong));
    // Two numbers for the coat of one box: how light and how warm.
    float4 slow = .5; // cloud, places that rust, families of flakes, where water runs
#if !PORT_STEEL_PLAIN
    slow = steelFour(own * float2(1.3, 1.1));
#endif
    const float cloud = self * (slow.x - .5);
    const float warm = self * .06 * (chance.w - .5);
    s.albedo *= (1. + self * .24 * (chance.y - .5) + .10 * cloud) * float3(1. + warm, 1., 1. - warm);

    const float grey = steelGrey(s.albedo), white = smoothstep(.28, .50, grey);
    const float weathered = lerp(.30, .10 + .75 * chance.x * chance.x, self), worn = .55 + .45 * crown;
    s.albedo = steelChalk(s.albedo, saturate(weathered + .5 * cloud) * worn * (1. - white));
    s.roughness = lerp(s.roughness, .82, .6 * weathered * worn);

    // Each web throws its shade into the fold and the crowns are rubbed pale. The near mesh has the folds itself and takes the light on
    // them. From some metres on the sheet is flat, and its folds would drown in the light of the sky.
    const float folded = upright * smoothstep(.006, .028, wide);
    s.albedo *= lerp(1., lerp(.56, 1.34, smoothstep(.08, 1., later.b)), folded * lerp(1., .36, white));

    // Dirt that the rain has carried down: between the ribs, under the rails, over the sill.
    const float soiled = saturate((later.g - .62) / .33);
    float thread = 0.;
#if !PORT_STEEL_PLAIN
    [branch] if (middling * upright > .01) thread = middling * upright * (valueNoise(own * float2(17.3, .31)) * (.4 + 1.2 * slow.w) - .5);
#endif
    const float grime = lerp(.46, .24 + .56 * chance.y * chance.y, self);
    const float soil = saturate((soiled + .42 * upright * pan + .10 * upright) * (.85 + 1.9 * thread)) * grime * lerp(1., .62, white);
    s.albedo = lerp(s.albedo, lerp(float3(.060, .048, .036), float3(.19, .145, .095), white) + .25 * s.albedo, soil);

    // The frame rusts where the map says. How far, and in which pieces, is the business of this box.
    const float age = lerp(.50, .22 + .62 * chance.z, self);
    const float cut = .93 - .56 * age, soft = lerp(.03, .16, smoothstep(.004, .05, wide));
    float rag = 0.;
#if !PORT_STEEL_PLAIN
    [branch] if (later.r > .08) rag = steelRag(own, wide);
#endif
    const float wear = later.r * (.34 + 1.20 * slow.y) + smoothstep(.10, .40, later.r) * .32 * rag;
    float3 gone = float3(smoothstep(cut - .26, cut + .04, wear), smoothstep(cut - soft, cut + soft, wear), smoothstep(cut + .06, cut + .26, wear));

#if !PORT_STEEL_PLAIN
    // In the fields between: here and there a place as large as a hand, flakes in families beside it, pin points close by. Most of a wall is whole.
    [branch] if (upright > .01 && self > .01 && wide < .12 && later.r < .45) {
        const float field = self * middling * smoothstep(.45, .30, later.r), hit = age * age;
        gone = steelMost(gone, field * steelBruise(own, float2(1.93, 1.37), (.10 + .75 * hit) * lerp(1., .5, white), float2(.005, .062) * lerp(1., .5, white), wide));
        const float family = smoothstep(.52, .80, slow.z);
        [branch] if (wide < .03) gone = steelMost(gone, field * steelBruise(own + 4.7, float2(.23, .31), (.02 + .42 * hit) * (.15 + family), float2(.0025, .011), wide));
        [branch] if (near * family > .01) gone = steelMost(gone, near * field * steelBruise(own + 9.1, .047, .30 * hit * family, float2(.0006, .0022), wide));
        // Other boxes and spreaders have scraped along the crowns: a bundle of scratches, 0.4 to 2 m, a little out of level.
        const float2 cell = float2(3.3, .83), q = own / cell, node = floor(q), h = portHash(node + 131.), k = portHash(node + 191.);
        const float2 d = (q - node - float2(.5, .3 + .4 * h.y)) * cell;
        [branch] if (frac(5.3 * h.y + 2.9 * k.x) < .14 + .55 * chance.w * chance.w && abs(d.y) < .25) {
            const float long_ = .30 + 1.0 * k.y, lean = k.x < .5 ? -.02 - .13 * k.x : .135 * k.x - .05;
            const float across = d.y - lean * d.x - .012 * (valueNoise(float2(d.x * 1.1, 9. * h.x)) - .5), half_ = .016 + .050 * h.x * h.x;
            const float taper = smoothstep(long_, .55 * long_, abs(d.x)) * smoothstep(half_, .3 * half_, abs(across));
            [branch] if (taper > .01) {
                const float torn = steelRag(own, wide);
                // Fine scratches from close by, then the two or three broad ones among them, from afar their mean.
                const float broad = smoothstep(.50, .72, valueNoise(float2(d.x * 1.3 + 7. * h.x, across * 75.)));
                const float fine = smoothstep(.50, .66, valueNoise(float2(d.x * .9 + 7. * h.x, across * 260.)) + .1 * torn);
                const float lines = lerp(lerp(.30, broad, 1. - smoothstep(.006, .016, wide)), max(fine, .6 * broad), 1. - smoothstep(.002, .006, wide));
                const float gaps = smoothstep(.22, .44, valueNoise(float2(own.x * 3.7, 7. * h.y)) + .4 * torn);
                const float scraped = taper * lines * gaps * smoothstep(.58, .82, later.b) * smoothstep(.5, .2, later.r);
                const float old = frac(3.7 * k.y + chance.z); // the fewest are fresh
                const float3 bare = old > .93 ? float3(.33, .32, .30) : old > .62 ? lerp(s.albedo, float3(.17, .16, .15), .8) : float3(.120, .043, .026);
                s.albedo = lerp(s.albedo, bare, .85 * scraped * middling);
                gone = steelMost(gone, float3(.8, .75, .3) * scraped * step(old, .62) * smoothstep(-.1, .35, torn + .45 * chance.z));
            }
        }
    }
    // The coat from close by: its orange peel and the hairs of a thousand washings.
    [branch] if (near > .01) s.albedo *= 1. + near * (.16 * steelNoise(own * 173.) + .17 * upright * (valueNoise(own * float2(97., 1.3)) - .5));
#endif
    s = steelRusted(s, saturate(gone), rag, smoothstep(.012, .045, wide));
    return s;
}

// Enamel on posts, plinths and machines: knocked off at the height of a bumper, dirty at the foot, whole elsewhere.
QuenchSurface steelEnamel(QuenchSurface s, QuenchSurfaceInput i) {
    const float4 chance = steelChance(i);
    const float2 face = steelSkin(i, 3.1), stand = portPlan(i.world);
    // The four posts round a mast are one model with one number: where each stands turns the marks round it.
    const float2 own = face + 37. * chance.xy + float2(.32 * sin(1.3 * stand.x + 2.1) + .32 * sin(1.1 * stand.y), 0.);
    const float wide = steelWide(face);
    const float near = 1. - smoothstep(.0025, .010, wide), middling = 1. - smoothstep(.03, .15, wide);
    const float upright = 1. - smoothstep(.4, .75, abs(i.normal.y));
    const float high = i.world.y - steelYard;
    float cloud = 0., patch_ = 0., thread = 0.;
#if !PORT_STEEL_PLAIN
    cloud = steelNoise(own * float2(1.3, .9));
    [branch] if (middling > .01) {
        patch_ = middling * steelNoise(own * 9.1 + cloud);
        thread = middling * upright * (valueNoise(own * float2(31., .8) + cloud) - .5);
    }
#endif
    s.albedo = steelChalk(s.albedo, saturate(.08 + .30 * chance.x * chance.x + .25 * cloud));
    s.albedo *= 1. + .10 * cloud;

    // Splashes of the yard on the lowest hand of it, and thin runs.
    const float foot = smoothstep(.20, .0, high + .10 * patch_ + .09 * thread) * step(-.3, high);
    s.albedo = lerp(s.albedo, float3(.085, .074, .060) + .25 * s.albedo, saturate(.06 + .22 * thread + .62 * foot) * (.55 + .4 * chance.y));
#if !PORT_STEEL_PLAIN
    float grain = 0., coarse = 0.;
    [branch] if (near > .01) {
        coarse = near * steelNoise(own * 47.);
        grain = near * steelNoise(own * 139. + 1.5 * coarse);
    }
    float3 gone = 0.;
    const float rag = patch_ + .7 * coarse + .3 * grain;
    // The band that bumpers, forks and boots reach: scuffs along the ground, black of the rubber, primer and steel in the middle of them.
    [branch] if (upright > .01 && high > .15 && high < 1.0 && middling > .01) {
        const float height = smoothstep(.20, .36, high) * smoothstep(.86, .62, high);
        const float2 cell = float2(.177, .083), q = own / cell, node = floor(q), h = portHash(node + 31.), k = portHash(node + 53.);
        const float2 d = (q - node - float2(.35 + .3 * h.x, .35 + .3 * h.y)) * cell;
        const float2 size = float2(.02 + .07 * k.x, .003 + .019 * k.y * k.y);
        const float in_ = length(float2(d.x, d.y + .12 * (k.x - .5) * d.x) / max(size, .7 * wide)) * (1. + .9 * rag);
        const float there = height * step(frac(3.1 * h.y + 7.7 * k.x), .16 + .34 * chance.w);
        const float lines = saturate(.35 + 1.1 * valueNoise(float2(own.x * 5., own.y * 230.) + 3. * patch_));
        s.albedo = lerp(s.albedo, .045, .55 * there * lines * smoothstep(1.5, .5, in_) * step(.5, k.y));
        const float bare = there * smoothstep(1., .75, in_);
        s.albedo = lerp(s.albedo, float3(.19, .175, .155), .85 * bare);
        gone = steelMost(gone, there * float3(smoothstep(1.35, .8, in_) * .5, smoothstep(.85, .6, in_ + .3 * coarse) * step(.35, h.x), smoothstep(.6, .2, in_) * step(.5, h.x)));
        s.roughness = lerp(s.roughness, .75, bare);
    }
    gone = steelMost(gone, upright * middling * steelBruise(own, float2(.61, .83), .05 + .16 * chance.z, float2(.003, .016), wide));
    s.albedo *= 1. + .08 * coarse + .08 * grain;
    s = steelRusted(s, saturate(gone), coarse + .5 * grain, 0.);
#endif
    return s;
}

// Hot-dipped steel after ten years: no mirror any more but a dull even grey. Its crystals show from close by, and thin streaks of the rain.
QuenchSurface steelZinc(QuenchSurface s, QuenchSurfaceInput i) {
    const float4 chance = steelChance(i);
    const float2 face = steelSkin(i, 2.), own = face + 37. * chance.xy;
    const float wide = steelWide(face);
    const float middling = 1. - smoothstep(.02, .12, wide);
    const float upright = 1. - smoothstep(.4, .75, abs(i.normal.y));
    const float high = i.world.y - steelYard;
    // The map keeps its crystals. Its clouds, drawn for plates seen close by, look like marble on a mast.
    [branch] if (quenchHasTexture(0)) {
        const float3 broad = quenchTexture0.SampleLevel(quenchSampler0, i.uv, 4.).rgb, mean = quenchTexture0.SampleLevel(quenchSampler0, i.uv, 9.).rgb;
        s.albedo *= lerp(1., steelGrey(mean) / max(steelGrey(broad), .01), .9);
    }
    const float shade = steelGrey(s.albedo), dull = smoothstep(.10, .22, shade); // bolts and dark fittings stay what they are
    s.metallic *= lerp(1., .18, dull);
    s.albedo = lerp(s.albedo, lerp(s.albedo, shade, .75) * float3(1., 1., .985), dull);
    float cloud = 0., thread = 0.;
#if !PORT_STEEL_PLAIN
    cloud = valueNoise(own * float2(.9, .23)) - .5;
    [branch] if (middling * upright > .01) thread = middling * upright * (.6 * valueNoise(own * float2(43., .45) + cloud) + .4 * valueNoise(own * float2(97., 1.1)) - .5);
#endif
    s.albedo *= 1. + dull * (.05 * cloud + .16 * thread + .18 * (chance.x - .5));
    s.roughness = lerp(s.roughness, .74, dull);
    const float foot = smoothstep(.16, .0, high + .15 * thread) * step(-.3, high);
    s.albedo = lerp(s.albedo, float3(.10, .09, .075), .40 * foot);
#if !PORT_STEEL_PLAIN
    // White bloom in the crannies of small parts, rust where the dip was thin or a bolt has lost it.
    const float near = 1. - smoothstep(.003, .010, wide);
    float fine = 0.;
    [branch] if (near > .01) fine = near * steelNoise(own * 83.);
    const float blot = middling * steelNoise(own * 17.);
    s.albedo = lerp(s.albedo, .52, .30 * near * smoothstep(.10, .40, blot + .6 * fine + .25 * (chance.z - .5)));
    s = steelRusted(s, upright * middling * steelBruise(own, float2(.53, 1.9), .10 + .34 * chance.z * chance.z, float2(.002, .012), wide), fine, 0.);
#endif
    return s;
}

// Profiled sheet and painted walls: the map has the ribs, the laps and the screws. The building has the weather.
QuenchSurface steelSheet(QuenchSurface s, QuenchSurfaceInput i) {
    const float4 chance = steelChance(i);
    const float2 face = steelFace(i), own = face + 37. * chance.xy;
    const float wide = steelWide(face);
    const float near = 1. - smoothstep(.0025, .010, wide), middling = 1. - smoothstep(.05, .25, wide);
    const float upright = 1. - smoothstep(.4, .75, abs(i.normal.y));
    float high = i.world.y - steelYard;
    float3 gone = 0.;
    [branch] if (quenchHasTexture(0)) {
        // A sheet may stand on a kerb. Its map ends at the cut edge, 8.28 m to one run of it.
        const float cut = (1. - i.uv.y) * 8.28;
        if (cut > -.02 && cut < 1.) high = min(high, cut);
        // Every sheet of a wall came from one coil. The map has smears across the ribs and some sheets darker than others: kept are the ribs, as
        // the mean along them, and what is finer than a hand, screws and laps.
        const float3 tint = quenchMaterial.baseColor.rgb * i.color.rgb;
        const float3 mean = quenchTexture0.SampleLevel(quenchSampler0, i.uv, 9.).rgb;
#if PORT_STEEL_PLAIN
        s.albedo = tint * mean;
#else
        const float3 here = s.albedo / max(tint, .001);
        float ribs = 1., fine = 1.;
        [branch] if (wide < .12) {
            // The same three heights for the whole wall.
            ribs = (steelGrey(quenchTexture0.SampleLevel(quenchSampler0, float2(i.uv.x, .17), 2.).rgb) + steelGrey(quenchTexture0.SampleLevel(quenchSampler0, float2(i.uv.x, .46), 2.).rgb) +
                    steelGrey(quenchTexture0.SampleLevel(quenchSampler0, float2(i.uv.x, .83), 2.).rgb)) / (3. * max(steelGrey(quenchTexture0.SampleLevel(quenchSampler0, float2(i.uv.x, .5), 6.).rgb), .01));
            ribs = lerp(ribs, 1., smoothstep(.05, .12, wide));
        }
        const float ironed = smoothstep(1.10, 1.45, here.r * mean.g / max(here.g * mean.r, .0001)); // redder than its coat
        [branch] if (wide < .02) fine = clamp(steelGrey(here) / max(steelGrey(quenchTexture0.SampleLevel(quenchSampler0, i.uv, 3.).rgb), .01), .6, 1.08);
        s.albedo = tint * mean * clamp(ribs, .6, 1.35) * lerp(1., fine, .40 * (1. - ironed)); // more of it drew rings round the screws and flecks in clouds
#endif
    }
    float cloud = 0., thread = 0.;
#if !PORT_STEEL_PLAIN
    cloud = valueNoise(own * float2(.17, .11)) - .5;
    [branch] if (middling * upright > .01) thread = middling * upright * (valueNoise(own * float2(29., .21) + cloud) - .5);
#endif
    s.albedo = steelChalk(s.albedo, saturate(.22 + .3 * cloud));
    s.albedo *= 1. + .08 * cloud;
    // Thin runs along the ribs, and the splashes of the yard on the lowest two feet.
    const float splash = upright * smoothstep(.75, .0, high - .25 * thread) * step(-.5, high);
    s.albedo = lerp(s.albedo, float3(.095, .084, .066) + .30 * s.albedo, saturate(.05 + .30 * thread + .42 * splash));
#if !PORT_STEEL_PLAIN
    [branch] if (upright > .01 && middling > .01) {
        // Single screws that have lost their cap, with a run of two or three fingers. The cut edge at the foot goes first.
        gone = steelMost(gone, middling * steelBruise(own, float2(1.03, 1.9), .34, float2(.005, .017), wide));
        [branch] if (high > -.5 && high < .45) {
            const float2 reach = float2(valueNoise(float2(own.x * 1.7, 3.)), valueNoise(float2(own.x * 13., 5.)));
            // A finger of rust along the cut, here and there a tongue as long as a hand, and the water under it.
            const float rim = high / (.010 + .15 * pow(reach.x, 3.) * (.3 + reach.y)) + .7 * steelRag(own, wide);
            gone = steelMost(gone, float3(.60 * smoothstep(3.4, .5, rim), smoothstep(1.15, .80, rim), .7 * smoothstep(.6, .2, rim)));
        }
        [branch] if (near > .01) s.albedo *= 1. + near * (.10 * steelNoise(own * 131.) + .09 * (valueNoise(own * float2(83., 1.9)) - .5));
    }
#endif
    return steelRusted(s, saturate(gone), 0., smoothstep(.02, .06, wide));
}

// Cast concrete over the yard: plinths, kerbs, low walls. Water stands at the foot, runs down from the top, and the ties have left
// their holes. For kind 10 of port.hlsl.
QuenchSurface portStains(QuenchSurface s, QuenchSurfaceInput i) {
    const float high = i.world.y - steelYard;
    [branch] if (high > -.05 && high < 4. && abs(i.normal.y) < .5) {
        const float2 face = steelFace(i);
        const float wide = steelWide(face), middling = 1. - smoothstep(.03, .2, wide);
        const float near = 1. - smoothstep(.003, .012, wide);
        const float cloud = steelNoise(face * float2(.9, 1.3)), clump = middling * steelNoise(face * 11.);
        float grain = 0.;
        [branch] if (near > .01) grain = near * (.6 * steelNoise(face * 61.) + .4 * steelNoise(face * 149.));
        const float thread = middling * (.65 * valueNoise(face * float2(8.3, .5) + cloud) + .35 * valueNoise(face * float2(31., .9)) - .5);
        // A wall throws more dirt on itself than the kerb of a mast.
        const float damp = smoothstep(.22, .0, high + .25 * cloud + .3 * thread + .15 * clump + .1 * grain);
        const float run = smoothstep(.06, .26, thread + .40 * cloud + .10 * grain);
        s.albedo *= lerp(1., float3(.62, .61, .58), saturate(.50 * damp + .45 * run)) * (1. + .22 * grain + .10 * clump);
        const float moss = smoothstep(.14, .0, high + .2 * clump + .15 * cloud + .15 * grain) * smoothstep(.02, .20, .6 * cloud + .7 * clump + .9 * grain);
        s.albedo = lerp(s.albedo, float3(.048, .054, .026), .60 * moss);
        const float2 tie = (frac(float2(face.x / .9, high / .45 + .5)) - .5) * float2(.9, .45);
        const float hole = smoothstep(.016 + wide, .010, length(tie)) * middling * step(.25, high);
        s.albedo *= 1. - .7 * hole;
    }
    return s;
}

QuenchSurface portSteel(QuenchSurface s, QuenchSurfaceInput i, float kind) {
    [branch] if (kind == 15.) {
        [branch] if (quenchHasTexture(1) && quenchHasTexture(0)) s = steelBox(s, i);
    } else if (kind == 16.) {
        s = steelEnamel(s, i);
    } else if (kind == 17.) {
        s = steelZinc(s, i);
    } else if (kind == 18.) {
        s = steelSheet(s, i);
    }
    return s;
}
