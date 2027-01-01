// The ground of the island around the great bay (sections/GreatBay.cpp): beaches, dry grass on the spurs, soil and
// leaf litter under the trees, rock where the slope is too steep for either, and the bed of the bay. The survey's maps
// say what grows where at eight metres. This surface breaks their edges up and adds what is finer.
// InstanceDesc::custom.x: the tile's cells (m).

#define QUENCH_SURFACE_SUN_FILTER mountainShade
#if !QUENCH_SURFACE_HIT
#define QUENCH_SURFACE_TRACED_SUN mountainRays
#define QUENCH_SURFACE_ENVIRONMENT bayEnvironment
#endif
#include "quench/Surface.hlsli"

#if defined(QUENCH_STAGE_FRAGMENT)
#include "BayGround.hlsli"
#include "BayLamps.hlsli"

#if !QUENCH_SURFACE_HIT
#include "BaySky.hlsli"

// The shadow maps end a few hundred metres away. The mountains go on shading their valleys.
float mountainShade(QuenchSurfaceInput i, float visibility) {
    return visibility * quenchTexture2.SampleLevel(quenchSampler2, bayUV(i.world.xz), 0.0).w;
}
// Rays toward the sun end after a kilometre.
float3 mountainRays(QuenchSurfaceInput i, float3 visibility) { return visibility * mountainShade(i, 1.0); }
#endif

// 1 where a pattern of this size (m) shows at a pixel that covers w (m), 0 where it would alias.
float shows(float size, float w) { return 1.0 - smoothstep(0.3 * size, 0.8 * size, w); }

float2 turned(float2 p, float c, float s) { return float2(c * p.x + s * p.y, c * p.y - s * p.x); }

// The fine patterns behind a branch, where a quad may not agree on the way: the caller took the slopes before it.
float4 patterns(float2 p, float2 dx, float2 dy, float tile) {
    return quenchTexture3.SampleGrad(quenchSampler3, p / tile, dx / tile, dy / tile);
}
// The same with its slopes along p in 1/m. They come from lookups beside the first one: differences between
// neighbouring pixels show the squares of a 2 x 2 block wherever a texel covers several pixels.
struct Pattern {
    float4 v, x, y;
};
Pattern relieved(float2 p, float2 dx, float2 dy, float tile) {
    Pattern o;
    o.v = patterns(p, dx, dy, tile);
    const float e = max(1.6 * tile / 1024.0, 0.7 * max(length(dx), length(dy)));
    o.x = (patterns(p + float2(e, 0.0), dx, dy, tile) - o.v) / e;
    o.y = (patterns(p + float2(0.0, e), dx, dy, tile) - o.v) / e;
    return o;
}
QuenchSurface tilt(QuenchSurface s, float3 slope) {
    slope -= s.normal * dot(slope, s.normal);
    s.normal = normalize(s.normal - slope * rsqrt(1.0 + dot(slope, slope)));
    return s;
}

// Dry sand that feet, crabs and the wind have worked over, 0..1: soft pits of hands and feet, the grain between them.
float trodden(float2 p, float pits, float grain) {
    return 0.58 * valueNoise(p * 2.1 + 5.3) * pits + 0.30 * valueNoise(p * 5.7) * pits + 0.12 * valueNoise(p * 23.0 + 1.7) * grain;
}

// How much of the ground at the pixel is grass, litter and bushes (bayInRain).
static float bayBlades = 0.0;

// The pattern of a steep face hangs down the wall, dark where the rain runs. Laid on from above, as on the ground, it would be
// drawn out into stripes.
struct Wall {
    float tone;
    float3 slope;
};
Wall hanging(float3 world, float3 worldX, float3 worldY, bool east, float strata, float w) {
    const float2 wall = east ? float2(world.z, -world.y) : float2(world.x, -world.y);
    const float2 wx = east ? float2(worldX.z, -worldX.y) : float2(worldX.x, -worldX.y);
    const float2 wy = east ? float2(worldY.z, -worldY.y) : float2(worldY.x, -worldY.y);
    const Pattern face = relieved(wall, wx, wy, 3.1), big = relieved(wall, wx, wy, 17.0);
    const float streak = valueNoise(wall * float2(0.61, 0.055)) * 0.6 + valueNoise(wall * float2(2.3, 0.13)) * 0.4;
    const float2 hang = shows(1.1, w) * 0.016 * float2(face.x.y, face.y.y) + shows(5.0, w) * 0.13 * float2(big.x.y, big.y.y);
    Wall o;
    o.tone = saturate(0.34 * face.v.y + 0.40 * big.v.y + 0.22 * strata + 0.32 * (streak - 0.5));
    o.slope = east ? float3(0.0, -hang.y, hang.x) : float3(hang.x, -hang.y, 0.0);
    return o;
}
// Beds and joints of tens of metres in the rock, level along the slopes.
Pattern bedded(float3 world, float3 worldX, float3 worldY, bool east) {
    const float2 level = float2(1.0, 2.3);
    return relieved((east ? float2(world.z, -world.y) : float2(world.x, -world.y)) * level,
                    (east ? float2(worldX.z, -worldX.y) : float2(worldX.x, -worldX.y)) * level,
                    (east ? float2(worldY.z, -worldY.y) : float2(worldY.x, -worldY.y)) * level, 149.0);
}
float bedJoints(float bed) { return lerp(0.42, 1.16, smoothstep(0.24, 0.62, bed)); }
float rockStrata(float2 xz, float h, float mid) { return valueNoise(float2(h * 0.55 + 1.6 * mid, dot(xz, float2(0.031, 0.022)))); }

QuenchSurface bay(QuenchSurfaceInput i) {
    const float2 xz = i.world.xz;
    const float h = i.world.y - quenchMaterial.params[0].w;
    const float2 gx = ddx(xz), gy = ddy(xz);
    const float3 worldX = ddx(i.world), worldY = ddy(i.world);
    const float w = length(max(abs(gx), abs(gy))) + 1e-4;
    const float2 uv = bayUV(xz);
    const float4 shape = quenchTexture0.Sample(quenchSampler0, uv);
    const float4 soil = quenchTexture1.Sample(quenchSampler1, uv);
    const float4 growth = quenchTexture2.Sample(quenchSampler2, uv);

    QuenchSurface s = (QuenchSurface)0;
    s.opacity = 1.0;
    s.metallic = 0.0;
    s.anisotropyDirection = i.tangent.xyz;
    s.backlightTint = float3(1.0, 1.0, 1.0);
    s.occlusion = 1.0;

    // The map holds the slopes that a coarse tile leaves out.
    float3 n;
    n.xz = shape.xy * 2.0 - 1.0;
    n.y = sqrt(max(0.04, 1.0 - dot(n.xz, n.xz)));
    const float fine = 1.0 - smoothstep(2.0, 4.0, i.custom.x);
    n = normalize(lerp(n, i.normal, fine));
    const float steep = 1.0 - n.y;

    // Patches of hundreds, tens and a few metres.
    const float wide = valueNoise(xz / 530.0 + 3.1) * 0.6 + valueNoise(xz / 190.0 + 7.7) * 0.4;
    const float mid = valueNoise(xz / 61.0 + 1.3) * 0.62 + valueNoise(xz / 23.0 + 9.1) * 0.38;
    const float small = lerp(0.5, valueNoise(xz / 7.3) * 0.6 + valueNoise(xz / 2.9 + 4.0) * 0.4, shows(7.0, w));

    const Pattern nearby = relieved(xz, gx, gy, 6.0);
    const Pattern wider = relieved(turned(xz, 0.83, 0.557), turned(gx, 0.83, 0.557), turned(gy, 0.83, 0.557), 43.0);
    const float4 near = nearby.v, far = wider.v;
    const float2 widerTurf = turned(float2(wider.x.x, wider.y.x), 0.83, -0.557), widerRock = turned(float2(wider.x.y, wider.y.y), 0.83, -0.557);
    const float turf = 0.62 * near.x + 0.38 * far.x;

    const float3 dampSand = float3(0.655, 0.62, 0.56), wetStone = float3(0.30, 0.29, 0.27);
    const bool east = abs(n.x) > abs(n.z);

    // Paths that feet have worn (SiteGround::way): the metres across and to the line, as if each were one metre wide. Its
    // edge wanders by a hand's breadth, and where the sward is thin it reaches further.
    float way = 0.0, verge = 0.0;
    float2 hollow = float2(0.0, 0.0);
    [branch] if (i.color.w < 4.0) {
        const float side = i.color.z + 0.30 * (valueNoise(xz * 0.42 + 7.0) - 0.5);
        const float off = max(abs(side), i.color.w - 0.71 * i.custom.x);
        const float ragged = 0.34 * (valueNoise(xz * 1.9 + 3.0) - 0.5) + 0.20 * (valueNoise(xz * 6.1) - 0.5) * shows(0.3, w) + 0.16 * (near.x - 0.5) * shows(0.3, w);
        way = 1.0 - smoothstep(0.36 - 0.5 * w, 0.60 + 0.5 * w, off + ragged);
        verge = 1.0 - smoothstep(0.45, 1.35, off + 1.5 * ragged);
        // Lowest where everybody walks. The slope across comes from the offset itself, which runs evenly over a triangle.
        const float det = gx.x * gy.y - gx.y * gy.x;
        const float2 d = float2(ddx(i.color.z), ddy(i.color.z));
        const float2 over = abs(det) > 1e-12 ? float2(d.x * gy.y - d.y * gx.y, d.y * gx.x - d.x * gy.x) / det : float2(0.0, 0.0);
        const float t = saturate((abs(side) - 0.10) / 0.62);
        hollow = shows(1.5, w) * (i.color.w < 1.2 ? 1.0 : 0.0) * 0.085 * 6.0 * t * (1.0 - t) / 0.62 * sign(side) * over;
    }

    // ---- under the water
    // A cliff goes on below the waves, whose troughs bare it. On it the change of finish wanders: a level one shows as a line.
    const float sheer = smoothstep(0.22, 0.42, steep);
    [branch] if (h < -0.35 - sheer * (0.3 + 2.2 * small)) {
        const float depth = -h;
        const float grain = patterns(xz, gx, gy, 3.1).z;
        // Bars of clean sand between the meadows, longer along the shore than across it.
        const float bars = valueNoise(turned(xz, 0.94, 0.34) * float2(0.021, 0.046) + 0.9 * mid);
        // The dark sand of the waterline pales on its way down.
        const float3 foot = baySand(saturate(0.45 + 0.6 * (mid - 0.5) + 0.35 * (grain - 0.5) * shows(0.6, w))) * dampSand;
        float3 bed = lerp(foot, lerp(float3(0.47, 0.40, 0.29), float3(0.66, 0.585, 0.44), 0.45 * bars + 0.35 * mid + 0.2 * grain),
                          smoothstep(0.35, 1.5 + 0.8 * mid, depth));
        const float edge = 0.46 * mid + 0.30 * bars + 0.24 * small;
        const float meadow = smoothstep(0.47, 0.60, edge + 0.78 * (soil.w - 0.5)) * smoothstep(1.0, 2.6, depth);
        const float coral = smoothstep(0.56, 0.72, edge * 0.4 + soil.w * 0.55 + 0.22 * (near.w - 0.5)) *
                            smoothstep(0.7, 1.8, depth) * (1.0 - smoothstep(11.0, 19.0, depth));
        const float3 grass = lerp(float3(0.028, 0.050, 0.026), float3(0.088, 0.105, 0.048), 0.55 * near.x + 0.45 * small);
        const float3 reef = lerp(float3(0.050, 0.046, 0.026), float3(0.290, 0.205, 0.100), near.w * near.w + 0.25 * (small - 0.5));
        bed = lerp(bed, grass, 0.90 * meadow);
        bed = lerp(bed, reef, coral);
        const float stone = smoothstep(0.36, 0.62, soil.x + 1.25 * max(steep - 0.30, 0.0) + 0.4 * (far.y - 0.5) + 0.3 * (small - 0.5));
        float tone = near.y, joints = 1.0;
        float3 wallSlope = float3(0.0, 0.0, 0.0);
        [branch] if (sheer > 0.0) {
            const Wall wall = hanging(i.world, worldX, worldY, east, rockStrata(xz, h, mid), w);
            const Pattern beds = bedded(i.world, worldX, worldY, east);
            const float2 bank = shows(30.0, w) * 0.85 * float2(beds.x.y, 2.3 * beds.y.y);
            tone = lerp(tone, wall.tone, sheer);
            joints = lerp(1.0, bedJoints(beds.v.y), sheer);
            wallSlope = sheer * (wall.slope + (east ? float3(0.0, -bank.y, bank.x) : float3(bank.x, -bank.y, 0.0)));
        }
        // Weed and shells keep a steep face dark as far down as the troughs of a storm bare it.
        const float3 below = lerp(lerp(wetStone, wetStone * lerp(float3(0.74, 0.86, 0.60), float3(1.18, 1.10, 0.96), small), sheer),
                                  float3(0.72, 0.78, 0.62), smoothstep(0.35 + 2.2 * sheer, 3.4 + 3.2 * sheer, depth + 1.1 * sheer * (mid - 0.5)));
        // Sand and coral do not hold on it. Their patterns are laid on from above and would stand there as pale dashes.
        bed = lerp(bed, bayRock(tone) * joints * below, lerp(stone * (1.0 - 0.6 * coral), 1.0, sheer));
        // Saltwind's survey records the cut and sand fraction in the
        // same two grids as the outer coast. Silt backs up in still water.
        // Undisturbed fragments of the old bottom show between the bars.
        float2 bedSlope = shows(2.0, w) * (0.10 * coral * float2(nearby.x.w, nearby.y.w) + 0.05 * stone * (1.0 - sheer) * float2(nearby.x.y, nearby.y.y));
        const float2 dock = xz - float2(-2310.0, -2750.0);
        const float2 outside = max(0.0, float2(abs(dock.y) - 65.0, dock.x + 0.19 * dock.y - 78.0));
        const float basin = smoothstep(-8.0, 0.0, dock.x) * (1.0 - smoothstep(0.0, 30.0, length(outside) + 9.0 * (mid - 0.5)));
        [branch] if (basin > 0.0) {
            const float shelf = lerp(1.0, 0.0, smoothstep(11.0, 93.0, dock.x + 16.0 * (small - 0.5)));
            const float fineGrain = shows(0.81, w) * (grain - 0.5);
            const float clumps = 0.38 * (far.x - 0.5) + 0.43 * (near.w - 0.5) + 0.23 * fineGrain;
            const float current = soil.y + 0.36 * (small - 0.5) + clumps;
            const float patches = smoothstep(0.32, 0.89, current);
            const float fans = smoothstep(0.58, 0.82, current + 0.22 * (near.z - 0.5));
            const float3 fines = lerp(float3(0.027, 0.034, 0.022), float3(0.104, 0.095, 0.062),
                                       saturate(0.23 + 0.59 * soil.y + clumps + 0.24 * (mid - 0.5)));
            const float3 grit = lerp(float3(0.108, 0.121, 0.069), float3(0.294, 0.245, 0.159), 0.50 * fans + 0.28 * near.y + 0.22 * small);
            // Ridges peter out at the shoulders. Keep wavelength in metres
            // and filter before a crest gets down to two camera samples.
            const float phase = dot(dock, float2(14.9, -5.3)) + 14.0 * small + 3.8 * near.x + 6.2 * mid;
            const float ripple = sin(phase) * shows(0.29, w) * patches;
            const float rough = 0.83 + 0.19 * small + 0.34 * fineGrain + 0.10 * ripple + 0.14 * clumps;
            const float3 mud = lerp(fines, grit, patches) * rough * (1.0 - 0.31 * shelf);
            // The dark runners remain visible long after the individual
            // blades disappear. Exposed bars wind through the meadow.
            const float shelter = smoothstep(0.20, 0.55, soil.w + 0.42*clumps + 0.17*(mid-0.5));
            const float3 barsAndSilt = lerp(mud, foot * 1.38, 0.73 * fans);
            bed = lerp(bed, lerp(barsAndSilt, grass, 0.82 * shelter), basin);
            // Strong derivatives of the packed reef noise read as rows
            // of identical chips. Keep only a low layer of grain in silt.
            const float2 gritSlope = .0032 * shows(.12, w) * float2(nearby.x.z, nearby.y.z);
            bedSlope = lerp(bedSlope, gritSlope + float2(.048, -.017) * ripple, basin);
        }
        // The channel opens onto a shallow, undredged shelf to the north.
        // The coverage comes from the same survey as the meadow roots.
        const float shelfEdge = smoothstep(82., 94., -dock.y) * (1.-smoothstep(149., 168., -dock.y))
                              * smoothstep(-6., 6., dock.x) * (1.-smoothstep(61., 83., dock.x));
        [branch] if (shelfEdge > 0.) {
            // Break the eight-metre grid at the edges of the meadow, where
            // the water is clear enough to see the gaps between runners.
            const float2 curl = float2(valueNoise(dock*.091), valueNoise(.16*dock.yx + 71.3)) - .5;
            const float2 shift = 7.6*curl + 2.8*(far.xy-.5);
            const float cover = quenchTexture1.SampleLevel(quenchSampler1, bayUV(xz + shift), 0).w;
            const float fringe = .52*(small-.5) + .27*(far.x-.5) + .25*(near.w-.5);
            const float runners = smoothstep(.16,.66,cover + fringe) * smoothstep(.39,1.02,depth);
            const float3 sand = lerp(foot * 1.36, float3(.63,.53,.39), smoothstep(.35,1.15,depth))
                              * (.98 + .23*(small-.5) + .16*(near.z-.5));
            const float3 turfBed = lerp(grass, float3(.184,.169,.103), .23+.49*(small-.5));
            bed = lerp(bed, lerp(sand, turfBed, .94*runners), shelfEdge);
            bedSlope = lerp(bedSlope, .0031*shows(.12,w)*float2(nearby.x.z, nearby.y.z), shelfEdge);
        }
        s.albedo = bed;
        s.normal = n;
        s.roughness = 0.95;
        s.occlusion = 1.0 - 0.4 * max(coral, 0.6 * meadow) * (1.0 - near.w);
        return tilt(s, float3(bedSlope.x, 0.0, bedSlope.y) + wallSlope);
    }

    // Patches with edges of their own, large enough to be seen from across the bay.
    const float4 broad = patterns(turned(xz, 0.6, 0.8), turned(gx, 0.6, 0.8), turned(gy, 0.6, 0.8), 167.0);
    Pattern beds = (Pattern)0;
    beds.v = float4(0.5, 0.5, 0.5, 0.5);
    [branch] if (soil.x > 0.12 || steep > 0.18) beds = bedded(i.world, worldX, worldY, east);

    // ---- grass and soil
    const float green = saturate(soil.z + 0.24 * (mid - 0.5) + 0.26 * (broad.x - 0.5) + 0.22 * (small - 0.5));
    const float tone = saturate(0.5 + 0.55 * (wide - 0.5) + 0.45 * (mid - 0.5) + 0.60 * (broad.x - 0.5) + 0.3 * (small - 0.5));
    // From afar a sward is darker and warmer than its blades: they shade each other.
    float3 grass = bayGrass(smoothstep(0.22, 0.80, green), tone) * (0.46 + 1.08 * turf) * float3(0.77, 0.74, 0.68);
    // Trodden ledges along the contours of steep grass.
    const float ledges = shows(1.6, w) * smoothstep(0.10, 0.24, steep) * (1.0 - smoothstep(0.38, 0.5, steep));
    const float tread = frac(h / 1.15 + 1.7 * mid + 0.7 * small);
    const float path = ledges * smoothstep(0.0, 0.16, tread) * (1.0 - smoothstep(0.24, 0.42, tread));
    const float bare = smoothstep(0.62, 0.78, 0.52 - 0.28 * mid + 0.52 * (0.5 - broad.x) - 0.26 + 0.36 * small + 1.1 * steep - 0.34 * green +
                                                  0.30 * (0.5 - turf));
    const float3 earth = baySoil(saturate(0.35 + 0.4 * near.z + 0.4 * (wide - 0.5)));
    float3 ground = lerp(grass, earth, saturate(0.78 * bare + 0.42 * path + 0.55 * verge * (1.0 - way)));
    // Trodden earth: pale and even where it is dry and hard, darker in the low spots, with sand that feet have brought along.
    const float packed = saturate(0.50 + 0.9 * (small - 0.5) + 0.5 * (near.z - 0.5) * shows(2.0, w));
    const float3 worn = lerp(baySoil(0.45 + 0.5 * packed) * 1.32, baySand(0.30 + 0.3 * packed) * 0.62, saturate(0.30 + 1.1 * (soil.y - 0.15) + 0.4 * (mid - 0.5)));
    ground = lerp(ground, worn, way);
    // Slopes of the relief along x and z.
    float2 bump = shows(1.2, w) * 0.009 * float2(nearby.x.x, nearby.y.x) + shows(8.0, w) * 0.07 * widerTurf;
    float3 wallBump = float3(0.0, 0.0, 0.0);
    // At the eye's feet: matted straw, crumbs of soil and pebbles between it.
    const float range = length(i.world - quenchFrame.cameraPos.xyz);
    const float feet = 1.0 - smoothstep(9.0, 24.0, range);
    [branch] if (feet > 0.0) {
        const Pattern straw = relieved(turned(xz, 0.28, -0.96), turned(gx, 0.28, -0.96), turned(gy, 0.28, -0.96), 1.7);
        const float pebble = smoothstep(0.63, 0.74, straw.v.z) * smoothstep(0.25, 0.7, bare + path + 0.45 * way);
        ground *= lerp(1.0, 0.62 + 0.76 * straw.v.x, feet * (1.0 - 0.62 * way));
        ground = lerp(ground, grass * 1.35 + 0.02, feet * 0.40 * smoothstep(0.56, 0.78, straw.v.x) * (1.0 - way));
        ground = lerp(ground, bayRock(0.45 + 0.5 * straw.v.y), feet * 0.8 * pebble);
        bump += feet * shows(0.3, w) * 0.0022 * turned(float2(straw.x.x + straw.x.z, straw.y.x + straw.y.z), 0.28, 0.96);
    }

    // ---- shrubs: the ground is darker and littered around them, and takes their colour past the reach of their pictures
    const float woods = growth.x;
    const float open = 1.0 - smoothstep(0.45, 0.8, woods);
    const float bushes = growth.y * open;
    const float clumps = smoothstep(0.50, 0.60, patterns(xz, gx, gy, 71.0).w + 0.30 * (bushes - 0.35));
    ground = lerp(ground, float3(0.050, 0.057, 0.022), lerp(bushes * (0.16 + 0.24 * smoothstep(0.35, 0.65, small)),
                                                            0.78 * clumps * smoothstep(0.03, 0.22, bushes), smoothstep(1500.0, 2100.0, range)) * (1.0 - way));

    // ---- rock: it breaks through in blocks, grass holds on in the cracks and on the ledges
    const float strata = rockStrata(xz, h, mid);
    const float crack = lerp(far.y, near.y, 0.55 * shows(5.0, w));
    const float ribs = frac(h / 4.3 + 1.9 * mid + 0.5 * small);
    const float ledge = shows(3.0, w) * smoothstep(0.12, 0.30, steep);
    const float stony = 0.92 * soil.x + 1.25 * max(steep - 0.30, 0.0) + 0.62 * (far.y - 0.5) + 0.36 * (small - 0.5) +
                        0.34 * (near.y - 0.5) * shows(3.0, w) - 0.22 * (turf - 0.5) - 0.16 * ledge * smoothstep(0.55, 0.95, ribs) +
                        0.62 * (beds.v.y - 0.5);
    const float rock = smoothstep(0.52, 0.64, stony);
    // The stone's own grain, at the size it was photographed in.
    float2 grainSlope = float2(0.0, 0.0);
    float grain = 0.5;
    [branch] if (rock > 0.0) {
        const Pattern fineRock = relieved(turned(xz, 0.36, 0.933), turned(gx, 0.36, 0.933), turned(gy, 0.36, 0.933), 2.3);
        grain = lerp(0.5, fineRock.v.y, shows(1.1, w));
        grainSlope = shows(0.8, w) * 0.010 * turned(float2(fineRock.x.y, fineRock.y.y), 0.36, -0.933);
    }
    float3 stone = bayRock(saturate(0.30 * crack + 0.30 * grain + 0.20 * strata + 0.14 * wide + 0.14 * mid));
    stone *= 1.0 - 0.30 * ledge * (1.0 - smoothstep(0.0, 0.16, ribs)) + 0.10 * ledge * smoothstep(0.7, 1.0, ribs);
    [branch] if (steep > 0.22) {
        const Wall wall = hanging(i.world, worldX, worldY, east, strata, w);
        const float on = smoothstep(0.22, 0.42, steep);
        stone = lerp(stone, bayRock(wall.tone), on);
        wallBump = on * rock * wall.slope;
    }
    stone *= bedJoints(beds.v.y);
    const float2 bank = rock * shows(30.0, w) * 0.85 * float2(beds.x.y, 2.3 * beds.y.y);
    wallBump += east ? float3(0.0, -bank.y, bank.x) : float3(bank.x, -bank.y, 0.0);
    // Lichen above, a dark belt that the spray keeps wet below.
    stone *= lerp(float3(1.0, 1.0, 1.0), float3(1.10, 1.06, 0.86), smoothstep(0.45, 0.7, small));
    const float splash = 1.0 - smoothstep(0.7, 2.1, h + 1.1 * (mid - 0.5) + 0.8 * (small - 0.5));
    stone *= lerp(float3(1.0, 1.0, 1.0), wetStone, splash);
    ground = lerp(ground, stone, rock);
    bump = lerp(bump, grainSlope + shows(2.0, w) * 0.010 * float2(nearby.x.y, nearby.y.y) + shows(9.0, w) * 0.16 * widerRock, rock);

    // ---- the floor of the woods, and the woods themselves far away
    const float under = smoothstep(0.24, 0.62, shape.w + 0.36 * (small - 0.5)) * (1.0 - 0.86 * way * (1.0 - smoothstep(110.0, 300.0, length(i.world - quenchFrame.cameraPos.xyz))));
    float2 fallen = float2(0.0, 0.0);
    [branch] if (under > 0.0) {
        // Dead leaves of a few centimetres around the eye, drifts of them further off.
        const Pattern leaves = relieved(turned(xz, 0.6, 0.8), turned(gx, 0.6, 0.8), turned(gy, 0.6, 0.8), 1.3);
        // From above the repeats of a few metres would show: a noise without any takes over.
        const float close = shows(0.045, w);
        const float drifts = 0.36 * far.w + 0.20 * near.w + 0.44 * (0.55 * valueNoise(xz / 2.3 + 6.0) + 0.45 * valueNoise(xz / 0.9 + 11.0));
        const float leaf = lerp(lerp(0.52, drifts, shows(1.6, w)), lerp(near.w, leaves.v.w, 0.75), close);
        const float3 brown = lerp(float3(0.150, 0.092, 0.044), float3(0.205, 0.152, 0.088), smoothstep(0.35, 0.7, small));
        const float3 litter = lerp(float3(0.026, 0.018, 0.010), brown, leaf * leaf) * (0.6 + 0.7 * small);
        const float shrubby = smoothstep(0.42, 0.62, 0.55 * mid + 0.45 * small + 0.28 * (soil.z - 0.5));
        // Far away saplings and bushes close every gap between the crowns.
        const float filled = lerp(0.75 * shrubby * smoothstep(25.0, 120.0, range), 0.96, smoothstep(110.0, 300.0, range));
        const float tuft = lerp(near.w, saturate(0.25 + 0.5 * small + 0.5 * (far.w - 0.5)), smoothstep(110.0, 300.0, range));
        ground = lerp(ground, lerp(litter, bayLeaves(tuft) * 1.15, filled), under * (1.0 - 0.7 * rock));
        fallen = close * 0.0055 * turned(float2(leaves.x.w, leaves.y.w), 0.6, -0.8);
    }
    // Past the reach of the pictures: the mean of the crowns with the shade between them.
    const float away = smoothstep(4600.0, 5400.0, range) * smoothstep(0.05, 0.4, woods);
    ground = lerp(ground, bayLeaves(saturate(0.42 + 0.5 * (wide - 0.5) + 0.4 * (mid - 0.5))) * 0.62, away);
    bump *= 1.0 - away;
    bump = lerp(bump, fallen + shows(1.2, w) * 0.012 * float2(nearby.x.w, nearby.y.w), under * (1.0 - rock));

    // ---- the beach
    const float grit = patterns(xz, gx, gy, 3.1).z;
    const float sandy = smoothstep(0.38, 0.56, soil.y + 0.34 * (small - 0.5) + 0.16 * (turf - 0.5) + 0.13 * way) * (1.0 - 0.8 * rock * step(soil.y, 0.6));
    [branch] if (sandy > 0.0) {
        const float tide = 0.42 + 0.30 * (valueNoise(xz / 9.0) - 0.5) + 0.10 * (small - 0.5);
        const float damp = 1.0 - smoothstep(tide - 0.10, tide + 0.16, h);
        float3 sand = baySand(saturate(0.45 + 0.6 * (mid - 0.5) + 0.35 * (grit - 0.5) * shows(0.6, w)));
        // Above the water the survey has no seagrass. There this channel marks the made ground of the port (SiteGround.cpp).
        const float made = smoothstep(0.30, 0.62, soil.w + 0.24 * (small - 0.5)) * smoothstep(0.45, 0.80, h);
        sand *= lerp(float3(1.0, 1.0, 1.0), dampSand, damp);
        // Weed and shells along the last tides.
        const float ragged = 0.16 * (valueNoise(xz * 0.9 + 2.0) - 0.5) + 0.07 * (valueNoise(xz * 4.3) - 0.5) * shows(0.5, w);
        // Lines of half a metre along the sand, however flat it lies, never narrower than a pixel.
        const float rise = clamp(length(n.xz) / n.y, 0.03, 0.4), thin = 0.45 / (0.45 + 0.9 * w);
        const float line1 = thin * (1.0 - smoothstep(0.10, 0.50 + 0.9 * w, abs(h - tide - 0.20 + ragged) / rise));
        const float line2 = thin * (1.0 - smoothstep(0.12, 0.70 + 0.9 * w, abs(h - tide - 0.66 + 1.7 * ragged) / rise));
        const float pieces = lerp(0.42, smoothstep(0.42, 0.66, 0.55 * valueNoise(xz * 13.0) + 0.45 * valueNoise(xz * 31.0 + 4.0)), shows(0.14, w));
        const float wrack = (line1 + 0.55 * line2) * pieces * smoothstep(0.34, 0.62, valueNoise(xz * 0.21 + 8.0));
        sand = lerp(sand, float3(0.092, 0.062, 0.033), 0.80 * saturate(wrack) * (1.0 - made) * (1.0 - way));
        // Footprint beside footprint: a little darker and greyer than the sand that nobody has turned over.
        sand *= lerp(float3(1.0, 1.0, 1.0), float3(0.86, 0.84, 0.80) * (0.90 + 0.22 * small), way * (1.0 - damp));
        const float pits = shows(0.6, w) * (1.0 - 0.92 * damp) * (1.0 - made), specks = shows(0.09, w);
        float2 dimple = float2(0.0, 0.0);
        [branch] if (pits > 0.0) {
            const float e = 0.018, here = trodden(xz, pits, specks);
            dimple = (0.034 + 0.022 * way) / e * float2(trodden(xz + float2(e, 0.0), pits, specks) - here, trodden(xz + float2(0.0, e), pits, specks) - here);
            sand *= 0.86 + 0.26 * here / max(pits, 0.2);
        }
        // Chips of shell and coral.
        const float chip = valueNoise(xz * 47.0 + 41.0);
        sand = lerp(sand, hash12(floor(xz * 47.0 + 41.0)) > 0.4 ? float3(0.74, 0.69, 0.60) : float3(0.22, 0.17, 0.13),
                    0.6 * smoothstep(0.86, 0.9, chip) * smoothstep(0.45, 0.7, valueNoise(xz * 0.9 + 17.0)) * shows(0.045, w));
        // The dune meadow past the reach of its plants, by the same rule (sections/BayGrass.cpp).
        const float distant = smoothstep(42.0, 70.0, range);
        [branch] if (distant > 0.0) {
            const float drift = 0.62 * valueNoise(xz / 13.0 + 21.0) + 0.38 * valueNoise(xz / 4.7 + 5.0);
            const float clear = 1.0 - smoothstep(0.30, 0.72, woods + 0.3 * (small - 0.5));
            const float meadow = smoothstep(0.95, 2.0, h + 0.9 * (mid - 0.5)) * smoothstep(0.36, 0.56, drift + 0.14 * h - 0.1) *
                                 (1.0 - smoothstep(0.11, 0.15, steep)) * (0.35 + 0.65 * clear) * (1.0 - made);
            // Tussocks with sand between them. Seen along the ground they close.
            const float leafs = patterns(turned(xz, 0.8, 0.6), turned(gx, 0.8, 0.6), turned(gy, 0.8, 0.6), 7.0).w;
            const float tufts = lerp(0.5, smoothstep(0.42, 0.56, leafs + 0.5 * (small - 0.5)), shows(0.5, w));
            const float slant = 1.0 - abs(quenchFrame.cameraPos.y - i.world.y) / max(range, 1.0);
            sand = lerp(sand, lerp(float3(0.030, 0.047, 0.014), float3(0.088, 0.106, 0.036), saturate(0.45 + 0.9 * (far.x - 0.5) + 0.6 * (small - 0.5))),
                        distant * saturate(1.15 * meadow) * lerp(0.92 * tufts, 0.94, 0.5 * slant) * (1.0 - way));
        }
        [branch] if (made > 0.0) {
            // Crushed coral limestone, rolled in: greyer than the beach, with dark fines where the rain stands and
            // coarse stones where wheels have swept the fines away.
            const float fines = smoothstep(0.46, 0.74, 0.62 * valueNoise(xz / 19.0 + 3.0) + 0.38 * valueNoise(xz / 5.6 + 9.0));
            const float swept = 0.5 + 0.9 * (wide - 0.5) + 0.55 * (mid - 0.5) + 0.35 * (small - 0.5);
            float3 gravel = lerp(float3(0.196, 0.169, 0.126), float3(0.362, 0.318, 0.240), saturate(swept - 0.42 * fines));
            gravel *= 1.0 + 0.55 * (grit - 0.5) * shows(0.6, w) + 0.50 * (near.z - 0.5) * shows(2.0, w);
            sand = lerp(sand, gravel, made);
            dimple = lerp(dimple, shows(1.0, w) * 0.011 * float2(nearby.x.z, nearby.y.z), made);
        }
        ground = lerp(ground, sand, sandy);
        bump = lerp(bump, dimple, sandy);
        s.roughness = lerp(0.95, 0.42, damp * sandy);
    } else {
        s.roughness = lerp(0.95, 0.86, rock);
    }

    bump += hollow * (1.0 - 0.6 * rock);
    bayBlades = (1.0 - rock) * (1.0 - sandy) * (1.0 - way);
    s.albedo = max(ground, 0.004);
    s.normal = n;
    s.occlusion *= quenchBakedShade(shape.z, i.world);
    // Between the tussocks around the eye (sections/BayGrass.cpp).
    const float sward = open * (1.0 - rock) * (1.0 - sandy) * (1.0 - under) * (1.0 - way) * smoothstep(1.2, 2.0, h) * (1.0 - smoothstep(52.0, 82.0, range));
    s.occlusion *= 1.0 - 0.34 * sward;
    s.albedo *= 1.0 - 0.14 * sward;
    s.emissive += s.albedo * bayLamplight(growth.z) * s.occlusion;
    return tilt(s, float3(bump.x, 0.0, bump.y) + wallBump * (1.0 - sandy));
}

// Rain darkens a meadow and the floor of the woods. They are blades and leaves, not a wet plate: with the gloss of one the
// dry hills mirrored the pale sky along the ground and stood between the woods as if under snow.
QuenchSurface bayInRain(QuenchSurfaceInput i) {
    QuenchSurface s = bay(i);
#if !QUENCH_SURFACE_HIT
    const float dry = s.roughness;
    quenchApplyRain(s, i);
    s.roughness = lerp(s.roughness, max(s.roughness, 0.94 * dry), bayBlades);
#endif
    return s;
}
#endif

#define QUENCH_SOLID_SURFACE 1
#define QUENCH_SURFACE_NO_RAIN
#define QUENCH_SURFACE bayInRain
#include "SolidEntries.hlsli"
