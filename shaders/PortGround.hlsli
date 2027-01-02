// The ground of the port: asphalt, concrete and gravel under lorries. Kinds 1 to 5 of Port::finish, and the paint on it. Include it after PortFinish.hlsli.
//
// The maps hold what is smaller than half a metre: stones, sand, pits, the ridges of the broom. They are laid by the plan and not by the
// coordinates of the models, so a stone has its true size on every sheet. What the eye would find again is drawn here and never repeats: cracks,
// joints, tyres, oil, rust, the rims of dried water. Blue of a normal map is the height of the grain in its upper eighth (port_materials.py).

static float portTop = .5; // how high the grain stands at this pixel, 0 in the gaps and 1 on the stones. portStock leaves it for portPaving

// How much of a pixel a line `half` metres to each side of its middle covers. `away` is the distance from the middle, `pixel` the pixel across the line.
float portLine(float away, float half, float pixel) {
    return saturate((half + .5 * pixel - abs(away)) / max(pixel, 1e-5)) * saturate(2. * half / max(pixel, 1e-5));
}

// Cells of no regular form, one unit wide: how far a place lies from the edge of its own, and what the edge is called on both of its sides.
struct PortCell {
    float edge, name;
    float2 one;
};
PortCell portCells(float2 p) {
    const float2 base = floor(p);
    float2 one = 0., two = 0., wayOne = 1., wayTwo = 0.;
    float best = 9., next = 9.;
    for (int k = 0; k < 9; ++k) {
        const float2 cell = base + float2(k % 3 - 1, k / 3 - 1);
        const float2 way = cell + .5 + .84 * (portHash(cell) - .5) - p;
        const float d = dot(way, way);
        if (d < best) {
            next = best, two = one, wayTwo = wayOne;
            best = d, one = cell, wayOne = way;
        } else if (d < next) next = d, two = cell, wayTwo = way;
    }
    PortCell c;
    c.edge = (next - best) / max(2. * length(wayTwo - wayOne), 1e-4);
    c.name = hash12(one + two + 7.);
    c.one = one;
    return c;
}

// One map on a lattice of triangles of a metre, each corner with a piece of its own. Where two pieces meet the higher grain wins, so every stone
// stays whole and no seam shows. Most pixels read one piece alone.
struct PortPatch {
    float2 uv[2], dx, dy;
    float lead, soft; // of the first piece over the second, and over how much of it they blend
};
static const float portReach = .07; // how much lead a high stone makes up for
PortPatch portPatch(float2 uv, float pixel) {
    PortPatch p;
    p.dx = .75 * ddx(uv); // the filter over time takes a little of the grain
    p.dy = .75 * ddy(uv);
    const float2 grid = float2(uv.x - .57735027 * uv.y, 1.15470054 * uv.y) * 1.25;
    float2 cell = floor(grid), f = grid - cell;
    const float other = f.x + f.y > 1. ? -1. : 1.;
    if (other < 0.) {
        cell += 1.;
        f = 1. - f;
    }
    const float3 w = float3(1. - f.x - f.y, f);
    const float2 corner[3] = {cell, cell + float2(other, 0), cell + float2(0, other)};
    const int first = w.x >= w.y && w.x >= w.z ? 0 : w.y >= w.z ? 1 : 2, a = (first + 1) % 3, b = (first + 2) % 3, second = w[a] >= w[b] ? a : b;
    p.uv[0] = uv + portHash(corner[first]);
    p.uv[1] = uv + portHash(corner[second]);
    p.lead = w[first] - w[second];
    p.soft = .006 + 2.5 * pixel;
    return p;
}

// Asphalt after twenty years of sun, and concrete bleached by lime and salt (estimates beside the photographs in docs/port/ground-look.md). Here and
// not in the maps, because the far levels have a mean colour in their place.
float3 portBleached(float kind) { return kind == 2. || kind == 3. ? float3(1.48, 1.44, 1.38) : kind == 1. || kind == 5. ? float3(1.12, 1.10, 1.06) : float3(1, 1, 1); }
// Metres to a map.
float portSheet(float kind) { return kind == 4. ? 4. : 1.28; }

// The stock of the ground: the grain of its map, and no direction or mark larger than that.
QuenchSurface portStock(QuenchSurfaceInput i, bool scattered, bool sheets) {
    const float kind = quenchMaterial.params[0].x;
    [branch] if (!scattered || !quenchHasTexture(0)) {
        QuenchSurface s = portPlain(i);
        // The cooker drops the scale of the normal map.
        const float3 detail = s.normal - i.normal * dot(s.normal, i.normal);
        s.normal = normalize(s.normal + (quenchMaterial.params[0].y - 1.) * detail);
        s.albedo *= portBleached(kind);
        return s;
    }
    // Flat ground lies in the plan. A kerb or a plinth takes the side that it shows most of.
    const float2 p = portPlan(i.world);
    const float3 axis = portAxis(), across = portAcross();
    const bool flat_ = i.normal.y > .7, along = abs(dot(i.normal, axis)) < .7, packed = kind != 4.;
    const float2 place = flat_ ? p : float2(along ? p.x : p.y, -i.world.y);
    const float3 u = flat_ || along ? axis : across, v = flat_ ? across : float3(0, -1, 0);
    const PortPatch patch = portPatch(place / portSheet(kind), pixelAcross(place) / portSheet(kind));
    float3 colour = quenchTexture0.SampleGrad(quenchSampler0, patch.uv[0], patch.dx, patch.dy).rgb;
    float3 n = quenchTexture2.SampleGrad(quenchSampler2, patch.uv[0], patch.dx, patch.dy).rgb;
    [branch] if (patch.lead < portReach + patch.soft) {
        const float3 colour2 = quenchTexture0.SampleGrad(quenchSampler0, patch.uv[1], patch.dx, patch.dy).rgb;
        const float3 n2 = quenchTexture2.SampleGrad(quenchSampler2, patch.uv[1], patch.dx, patch.dy).rgb;
        const float high = packed ? n.z * 8. - 7. : 2. * colour.g, high2 = packed ? n2.z * 8. - 7. : 2. * colour2.g;
        const float won = saturate(.5 + (patch.lead + portReach * clamp(high - high2, -1., 1.)) / (2. * patch.soft));
        colour = lerp(colour2, colour, won);
        n = lerp(n2, n, won);
    }
    QuenchSurface s = (QuenchSurface)0;
    s.albedo = colour * portBleached(kind) * quenchMaterial.baseColor.rgb * i.color.rgb;
    s.opacity = 1.;
    s.roughness = quenchMaterial.surface.x;
    s.metallic = 0.;
    portTop = packed ? saturate(n.z * 8. - 7.) : .5;
    float2 slope = (n.xy * 2. - 1.) * quenchMaterial.params[0].y * (!packed ? 1. : kind == 2. || kind == 3. ? 1.5 : 1.25);
    // A film of water rounds the grain, or wet asphalt looks like leather.
    [branch] if (quenchFrame.rain.x > 0. && quenchFrame.rain.w > 0.) slope *= 1. - .5 * saturate(quenchWetnessAt(quenchCloudShadowMap, quenchCloudShadowSampler, i.world.xz).r);
    s.normal = normalize(i.normal + u * slope.x - v * slope.y);
    s.occlusion = 1.;
    s.anisotropyDirection = i.tangent.xyz;
    s.backlightTint = 1.;
    return s;
}

// The map of the ground once more, enlarged: wear and dirt have the same forms at every size. Brighter or darker than its mean, some tenths to
// each side. `size` in metres to a map.
float portWorn(float2 p, float2 size, float2 shift, float pixel, float mean) {
    const float level = max(3.5, log2(max(pixel, 1e-4) * 1024. / min(size.x, size.y)));
    return dot(quenchTexture0.SampleLevel(quenchSampler0, p / size + shift, level).rgb, float3(.2126, .7152, .0722)) / mean - 1.;
}

// One pair of tyres, 0..1: `across` is the distance from the middle of the vehicle, `along` the way it has gone. The shoulder of the tread presses most,
// so the outer edge is sharp and the inner one fades. Each block leaves a line of its own, until a pixel takes several of them.
float portWheels(float across, float half, float width, float pixel, float along, float lines) {
    const float off = abs(across) - half;
    const float mark = saturate((width - off) / (.014 + pixel)) * smoothstep(-width - pixel, -.1 * width, off);
    [branch] if (mark * lines < .02) return .62 * mark;
    float tread = valueNoise(float2(across * 41., along * .45));
    [branch] if (pixel < .012) tread = lerp(tread, valueNoise(float2(across * 155., along * .9)), .30 * (1. - smoothstep(.003, .012, pixel)));
    tread = smoothstep(.26, .70, tread + .25 * smoothstep(.5 * width, width, off));
    return mark * lerp(.62, tread, lines);
}

// Noise along a way, -0.5..0.5.
float portSlow(float along, float seed) {
    const float i = floor(along), u = along - i;
    return lerp(hash12(float2(i, seed)), hash12(float2(i + 1., seed)), u * u * (3. - 2. * u)) - .5;
}

// The rubber of all vehicles at a place, 0..1. The same on the ground and on the paint over it.
float portRubber(float2 p, float across, float lanewise, float uneven) {
    const float close = 1. - smoothstep(.5, 2.5, across);
    [branch] if (close <= 0.) return 0.;
    // Lorries keep to lanes for a while, drift and turn off. Each lane of eleven metres has a wander of its own and stretches without any mark.
    float marks = 0.;
    const float lane = floor(p.y / 11.);
    const float2 own = portHash(float2(lane, 17.));
    const float along = p.x + 380. * own.x;
    const float aside = p.y - 11. * (lane + .5) - 2.2 * (own.y - .5);
    [branch] if (abs(aside) < 3.6) {
        const float used = smoothstep(-.10, .18, portSlow(along * .013, lane * 5.3 + 11.));
        [branch] if (used > 0.) {
            const float drift = 2.6 * portSlow(along * .017, lane * 7.1) + 1.3 * portSlow(along * .051, lane * 3.7);
            const float middle = aside - drift, lines = .55 * (1. - smoothstep(.010, .04, lanewise));
            marks = portWheels(middle, 1.02, .24, across + .035, along, lines);
            const float second = .8 * portWheels(middle + .34 + .5 * drift, 1.02, .20, across + .02, along + 70., lines);
            [branch] if (second > 0.) marks += second * smoothstep(-.10, .16, portSlow(along * .021, lane + 40.));
            marks *= .62 * used * saturate(.62 + uneven); // rolling leaves a film, scrubbing leaves rubber
        }
    }
    // Where they turn, they scrub: arcs that begin faint and stop short, one behind the other for the axles of a trailer.
    const float2 field = p / 19.;
    const float2 cell = floor(field);
    const float2 h = portHash(cell + 3.), k = portHash(cell + 71.);
    [branch] if (frac(3.7 * (h.x + k.y)) > .32) {
        const float2 off = p - (cell + .5 + .36 * (k - .5)) * 19. - float2(h.x < .5 ? -1. : 1., h.y < .5 ? -1. : 1.) * 6.5;
        const float2 inside = abs(field - cell - .5);
        const float round = length(off), radius = 7. + 4. * h.y;
        [branch] if (abs(round - radius) < 2.6) {
            const float turn = frac(atan2(off.y, off.x) / 6.2831853 - k.x) * 6.2831853, sweep = .7 + 1.1 * frac(5.3 * h.y);
            const float gone = smoothstep(0., .30, turn) * (1. - smoothstep(sweep - .05, sweep, turn)) * smoothstep(.5, .44, max(inside.x, inside.y));
            [branch] if (gone > 0.) {
                const float curl = round - radius + .32 * turn, lines = 1. - smoothstep(.010, .04, across);
                float arc = portWheels(curl, 1.05, .16, across, 9. * turn, lines);
                arc = max(arc, .8 * portWheels(curl + .38 + .20 * turn, 1.05, .15, across, 9. * turn + 40., lines) * step(.3, frac(7.9 * k.x)));
                marks = max(marks, 1.15 * gone * arc * saturate(.75 + .8 * uneven));
            }
        }
    }
    return saturate(marks) * close;
}

// Concrete, asphalt and gravel under lorries. kind 1 broomed concrete, 2 asphalt, 3 patched asphalt, 4 gravel, 5 slabs
// with sawn joints.
QuenchSurface portPaving(QuenchSurface s, QuenchSurfaceInput i, float kind) {
    const float2 p = portPlan(i.world), px = ddx(p), py = ddy(p);
    const float across = pixelAcross(p), lanewise = pixelAlong(p.y), wide = max(length(px), length(py));
    const bool concrete = kind == 1. || kind == 5.;
    const float broad = valueNoise(p * .021 + 7.3) - .5;
    const float patch = valueNoise(p * .083 + 1.9 * broad) - .5;
    const float drawn = 1. - .55 * smoothstep(.05, .25, wide); // from the air a stain of two metres is only a shade
    float tone = 1. + .20 * broad + .17 * patch, rough = .05 * patch, dirt = 0.;

    [branch] if (kind == 4.) {
        const float cloud = drawn * (valueNoise(p * .37 + 2.3 * patch) - .5);
        float fine = 0., small = 0.;
        [branch] if (wide < .34) fine = (1. - smoothstep(.10, .34, wide)) * (valueNoise(p * 2.9 + 1.7 * cloud) - .5);
        [branch] if (wide < .10) small = (1. - smoothstep(.03, .10, wide)) * (valueNoise(p * 11.3 + 2.1 * fine) - .5);
        tone += .07 * cloud + .04 * fine + .05 * small;
        // Lorries press the coral into pale ruts and leave dark fines where the rain has stood.
        const float drift = 2.4 * (valueNoise(float2(p.x * .031, 3.1)) - .5) + 1.1 * patch;
        const float lane = p.y - 14. * floor(p.y / 14.) - 7. - 3. * drift, off = abs(abs(lane) - 1.05), blur = .22 + .5 * across;
        const float ruts = (1. - smoothstep(.30 - blur, .30 + blur, off)) * smoothstep(.35, .62, valueNoise(p * float2(.019, .07) + 5.)) * (1. - smoothstep(.6, 3., across));
        const float fines = smoothstep(.10, .34, .7 * patch + .5 * cloud - .3 * ruts);
        tone += .10 * ruts - .26 * fines + .16 * broad;
        s.albedo *= max(.4, tone);
        s.roughness = clamp(s.roughness + rough + .05 * cloud - .06, .34, 1.);
        return s;
    }

    // Slabs of six metres, poured in turn: each has a tone of its own, and some have hardly been used.
    const float2 bay = p / 6., node = floor(bay), slab = portHash(node + 211.), use = portHash(node + 87.);
    const bool slabs = kind == 5.;
    const float2 edge = (.5 - abs(bay - node - .5)) * 6.;
    // Dirt goes with the traffic and with the water, both along the quay.
    const float cloud = drawn * (valueNoise(p * float2(.17, .40) + 2.3 * patch) - .5);
    float worn = 0., smear = 0.; // the map again, nine times and some twenty times its size
    const float shown = 1. - smoothstep(.10, .34, wide);
    [branch] if (shown > 0. && quenchHasTexture(0)) {
        const float mean = concrete ? .287 : .109, pixel = max(across, .3 * wide);
        worn = shown * (1. - .4 * smoothstep(.015, .06, wide)) * portWorn(p, 11.3, slabs ? slab : .03 * patch, pixel, mean);
        smear = shown * portWorn(p, concrete ? float2(31., 15.7) : float2(29., 21.), concrete ? float2(.37 * node.y, .61 * node.y) : .05 * patch, pixel, mean);
    }
    float small = 0., tiny = 0.;
    [branch] if (wide < .10) small = (1. - smoothstep(.03, .10, wide)) * (valueNoise(p * 11.3 + 3. * worn) - .5);
    [branch] if (wide < .02) tiny = (1. - smoothstep(.006, .02, wide)) * (valueNoise(p * 53.) - .5);
    const float uneven = 1.1 * cloud + 2.2 * worn + .5 * small;

    const float marks = portRubber(p, across, lanewise, uneven);
    float spent = 0.; // asphalt: how far the bitumen between the stones has gone
    [branch] if (concrete) {
        const float trodden = slabs ? lerp(.22, 1.25, use.x * use.x) : .7;
        const float film = saturate(.42 - 1.0 * cloud - 2.3 * worn - 2.3 * smear - .25 * small + .35 * marks) * trodden * (1.35 - .7 * portTop);
        tone += (slabs ? .17 * (slab.y - .5) : 0.) + .08 * trodden + .36 * worn + .3 * smear + .08 * small;
        s.albedo *= 1. - film * float3(.30, .325, .38); // brown, as everything that wheels bring along
        rough -= .04 * portTop;
    } else {
        // No clouds lie on asphalt. Where the sun and the wheels have taken the bitumen the stones stand bare and pale with dark gaps,
        // and where it still fills the gaps the ground is darker and even.
        spent = saturate(.5 + 1.0 * cloud + 1.1 * patch + 2.4 * worn * (1. - smoothstep(.02, .12, wide)) + 3.4 * smear);
        tone += (spent - .5) * lerp(-.24, .52, portTop) + .05 * small;
        rough -= .16 * portTop * spent - .03;
        // Oil and tracks of the model are darker colours. They fill the gaps and leave the tops.
        const float soaked = saturate(1. - dot(i.color.rgb, float3(.2126, .7152, .0722)) / .932);
        tone *= pow(1. - .9 * soaked, 1.1 * (.5 - portTop));
        rough -= .30 * soaked;
    }

    // Oil and hydraulic fluid drip where something has stood, and spread thin.
    const float2 drops = p / 6.3;
    const float2 spot = floor(drops), q = portHash(spot + 131.);
    float leaked = 0.;
    [branch] if (frac(7.3 * (q.x + q.y)) > .66) {
        const float size = lerp(.10, .62, q.x * q.x);
        const float shape = length((drops - spot - .5 - .5 * (q - .5)) * 6.3 * float2(1., 1. + .7 * q.y)) + size * (1.6 * worn + .5 * small + .25 * tiny);
        leaked = (1. - smoothstep(.45 * size, size + .5 * across, shape)) * saturate(1.1 - .5 * portTop);
    }
    // Small drops under engines and axles, and on the concrete also the rust of what has lain there.
    float rust = 0., drip = 0.;
#if !defined(QUENCH_ENTRY_surface_gbuffer_fs)
    [branch] if (wide < .06) {
        const float2 mesh = p / 1.3, one = floor(mesh), d = portHash(one + 57.);
        [branch] if (frac(5.1 * (d.x + d.y)) > .35) {
            const float wet = length((mesh - one - .5 - .7 * (d - .5)) * 1.3) + .035 * small + .022 * tiny, radius = .006 + .060 * d.x * d.x * d.x;
            drip = (1. - smoothstep(.03, .06, wide)) * (1. - smoothstep(.3 * radius, radius + .010 + across, wet));
            rust = concrete ? drip * step(.72, frac(9.7 * d.y)) : 0.;
            drip = (drip - rust) * smoothstep(.02, .20, patch + .8 * cloud + 2. * worn);
        }
    }
#endif

    // Where rain stands and dries it leaves silt, and a thin rim for each time that it has shrunk. These are the hollows of quenchApplyRain.
    const float hollow = .42 - quenchPuddleHeight(i.world.xz) + .10 * worn + .018 * small;
    const float seen = 1. - smoothstep(.01, .06, across);
    const float rims = seen * (smoothstep(-.006, .002, hollow) * smoothstep(.014, .003, hollow) + .6 * smoothstep(.034, .040, hollow) * smoothstep(.052, .042, hollow));
    const float silt = smoothstep(0., .10, hollow);
    const float shallow = smoothstep(-.16, 0., hollow) * (1. - silt);

    // Rubber stays on the high grains, oil runs into the low ones.
    const float crisp = 1. - smoothstep(.004, .016, across); // near the eye one sees that it lies on the tops alone
    const float laid = marks * lerp(lerp(.45, 1.25, portTop), 1.35 * smoothstep(.80 - marks, 1.45 - marks, portTop + .35), crisp);
    dirt = laid * (concrete ? .62 : .52) + max(leaked * (concrete ? .55 : .45), .6 * drip) * lerp(1.25, .75, portTop);
    rough -= .11 * marks + .22 * max(leaked, drip);
    s.albedo *= lerp(1., float3(.92, .66, .44), .55 * rust);
    tone += (concrete ? .055 : .05) * silt * (1. - .5 * portTop) + .10 * rims * (.4 + portTop) - .045 * shallow;
    rough -= .05 * silt;

#if !defined(QUENCH_ENTRY_surface_gbuffer_fs)
    // Cracks follow the edges of cells, so they branch and meet. Some edges hold, and a crack is as wide as its rank.
    const float bad = smoothstep(.05, .30, patch + .8 * cloud + (slabs ? use.y - .45 : .17 + .6 * smear)); // where the ground has given way
    [branch] if (bad > .03 && wide < .11 && (!slabs || slab.x < .42)) {
        const float2 bend = float2(valueNoise(p * 1.1 + 31.), valueNoise(p * 1.1 + 77.)) - .5;
        const float size = slabs ? 3.3 : 3.9;
        const PortCell c = portCells((p + .55 * bend + .10 * small + .022 * tiny) / size + (slabs ? 9. * slab : 0.));
        const float rank = saturate((.68 - c.name) / .5), away = c.edge * size;
        const float open = bad * rank, half = (.0008 + (slabs ? .0026 : .0044) * open) * (1. + 1.2 * tiny + .8 * small);
        const float crack = smoothstep(0., .12, open) * portLine(away, half, .6 * across + .4 * wide);
        // Old ones have lost their edges and drawn the dirt to them.
        const float beside = open * (1. - smoothstep(0., .03 + .05 * rank + across, away + .03 * small)) * saturate(.05 / (.05 + across));
        float net = 0.;
        const float torn = concrete ? 0. : bad * (.56 + 3. * worn + .8 * cloud) - .12;
        [branch] if (torn > .05 && wide < .05) {
            // Under the wheels the sheet has broken into pieces as large as a hand.
            const PortCell f = portCells((p + .09 * bend.yx + .05 * small + .020 * tiny) / .27);
            const float held = torn - .50 * f.name;
            net = smoothstep(0., .10, held) * portLine(f.edge * .27, .0007 + .0016 * saturate(held), .6 * across + .4 * wide) * (1. - smoothstep(.02, .05, wide));
        }
        dirt = max(dirt, .86 * max(crack, net));
        tone *= 1. - (slabs ? .20 : .34) * beside;
        s.occlusion *= 1. - .5 * max(crack, net);
        [branch] if (kind == 3.) {
            // A mat on the old quay: somebody has gone along its cracks with hot bitumen.
            const float seal = smoothstep(.0, .2, open) * smoothstep(.030 + across, .022, away + .012 * small);
            dirt = max(dirt, .92 * seal);
            rough -= .30 * seal;
        }
    }
#endif
    [branch] if (slabs) {
        const bool first = edge.x < edge.y;
        const float near = first ? edge.x : edge.y, run = first ? p.y : p.x, pixel = first ? pixelAlong(p.x) : lanewise;
        [branch] if (near < .7) {
            const float close = 1. - smoothstep(.006, .03, across);
            float broken = 0., fill = .5, ragged = 0.;
#if !defined(QUENCH_ENTRY_surface_gbuffer_fs)
            [branch] if (close > 0. && near < .12) {
                // The arris has gone in bites of all sizes, and here and there a whole corner. The stones of the concrete stand in the break.
                const float2 at = float2(run, near * (first ? sign(bay.x - node.x - .5) : 3. * sign(bay.y - node.y - .5)));
                const float bite = valueNoise(at * float2(3.1, 1.3) + 9.), nibble = valueNoise(at * float2(23., 11.)), grit = valueNoise(at * 96.);
                ragged = nibble - .5;
                const float depth = .004 + .120 * pow(saturate(1.7 * bite - .66), 2.) + .034 * saturate(nibble - .36) + .5 * saturate(.10 - max(edge.x, edge.y)) * use.y;
                broken = close * (1. - smoothstep(-.0015 - across, .0015 + across, near - .005 - depth + .006 * (portTop - .5) + .016 * (grit - .5) * saturate(40. * depth)));
                fill = valueNoise(float2(run * 1.7, 40. + node.x + node.y)) + .5 * ragged;
                [branch] if (broken > 0.) {
                    const PortCell stone = portCells(p / .0095);
                    const float3 side = first ? sign(bay.x - node.x - .5) * portAxis() : sign(bay.y - node.y - .5) * portAcross();
                    const float2 lean = portHash(stone.one + 5.) - .5;
                    const float gap = 1. - smoothstep(.0, .30 + across / .0095, stone.edge), low = smoothstep(.050, .006, near);
                    s.normal = normalize(s.normal + broken * (.12 * side + .34 * lean.x * portAxis() + .34 * lean.y * portAcross()));
                    tone *= 1. + broken * (.60 * (hash12(stone.one + 2.) - .38) - .16 * gap);
                    dirt = max(dirt, broken * (.04 + .36 * low + .16 * gap)); // what has gathered in it
                }
            }
#endif
            // The seal has sunk. Sand lies on it in places, and in places it is gone.
            const float joint = portLine(near, .0085 + .004 * fill * close + .006 * ragged, pixel);
            const float3 stuff = lerp(float3(.070, .067, .062), float3(.215, .20, .168), smoothstep(.36, .66, fill) * close + .5 * (1. - close));
            // Water brings the dirt to one side of a joint, and it dries there.
            const float below = first ? .5 : step(.5, bay.y - node.y);
            const float band = (.35 + .65 * below) * (1. - smoothstep(.02, .16 + .5 * use.x * below, near + .9 * worn + .25 * cloud)) * (1. - smoothstep(.02, .14, across));
            tone *= 1. - .17 * band * (1.3 - .6 * portTop);
            s.albedo = lerp(s.albedo, stuff / max(.4, tone), joint * .92);
            s.roughness = lerp(s.roughness, .92, joint);
            s.occlusion *= 1. - .35 * max(joint, .6 * broken);
        }
    }
    s.albedo *= max(.4, tone) * lerp(1., concrete ? float3(.10, .10, .105) : float3(.20, .20, .205), saturate(dirt));
    s.roughness = clamp(s.roughness + rough, .34, 1.);
    return s;
}

// Road paint (kind 11): a film of some tenths of a millimetre over the stones of the ground. Wheels take it off their tops first, then whole flakes of
// it. Near the eye it is not there where it has gone, and the ground below shows. Farther off the tone of old ground stands for that.
QuenchSurface portPaint(QuenchSurface s, QuenchSurfaceInput i) {
    const float2 p = portPlan(i.world);
    const float across = pixelAcross(p), lanewise = pixelAlong(p.y), wide = max(length(ddx(p)), length(ddy(p)));
    const float slow = valueNoise(p * .23) - .5, patch = valueNoise(p * 1.1 + 5.) - .5;
    const float rubber = portRubber(p, across, lanewise, .6 * slow + .5 * patch);
    // The models give old white paint a grey tone. Here it stays white, and as much more of it has gone.
    const float pale = max(i.color.r, 1e-3), faded = clamp(.62 / pale, 1., 2.3), white = saturate(4. * i.color.b / pale - 2.4);
    s.albedo *= lerp(1., faded, white);
    const float age = .06 + .16 * (faded - 1.) * white + .30 * slow + .22 * patch + .30 * rubber; // how much of it has gone
    float gone = saturate(age), chip = 0., grain = 0.;
    [branch] if (wide < .05) {
        const float near = 1. - smoothstep(.02, .05, wide);
        const float flake = valueNoise(p * 17.) - .5;
        grain = valueNoise(p * 160.) - .5;
        const PortCell stone = portCells((p + .0035 * grain) / .011);
        const float off = age + .55 * flake - .52 * hash12(stone.one + 3.) + .25 * grain;
        chip = smoothstep(-.02, .02 + 2. * across, off) * smoothstep(0., .0010 + across, stone.edge * .011 + .02 * saturate(off - .25));
        gone = lerp(gone, chip, near);
#if !defined(QUENCH_STAGE_VERTEX)
        if (near >= 1. && chip > .5) discard;
#endif
    }
    s.albedo *= (1.04 + .16 * slow + .10 * patch + .22 * grain) * lerp(1., float3(.86, .84, .80), saturate(.5 + 1.4 * patch));
    s.albedo *= lerp(1., float3(.16, .16, .165), .62 * rubber);
    s.albedo = lerp(s.albedo, float3(.165, .160, .148), .9 * gone);
    s.roughness = lerp(s.roughness, .92, gone);
    return s;
}
