// The large ships of the bay (src/sections/Ships.h): their lenses, the glare of every lamp from afar, lit windows, and the rooms that
// one sees into. All of it goes by one number per ship, so nothing here knows whether she lies at a berth or sails.
//
// InstanceDesc::custom: y the number of the place of this model in her, z 1 for the cards of her lamps (then y is the height of the
// sea), w the circuits that burn (ShipLamps.hlsli). On a bridge with live instruments xyz is ShipDisplay::pack.
// params[0].x, the kind (Ships::dress): 1 lenses, 2 panes of rooms, 3 a picture of her lights, 4 finishes of a saloon,
// 5 pool, 6 bridge display, 7 backlit keys, 8 pitch indicators, 9 cards, 10 pool lining. w: the
// strength of the normal map
#define QUENCH_SURFACE_ENVIRONMENT shipRoom
#define QUENCH_SURFACE_LOCAL
#include "quench/Surface.hlsli"
#include "ShipLamps.hlsli"

#if defined(QUENCH_STAGE_VERTEX)
#include "ShoreLight.hlsli"

// The spindle follows the rigid joint. A bellows vertex carries its coordinates in the hinge plane, in metres.
// Remove the part of its rigid rotation restrained by the base. Transform the normal by the inverse transpose
// of that bend so the compressed folds keep their highlights. See port_more_liner_console.bend in Saltwind.
void shipBellows(inout QuenchVertexIn v, float theta, float yaw) {
    if (v.uv.y <= 0. || theta == 0.) return;
    const float u = saturate((v.uv.y - .02025) / .051);
    const float undo = theta * (1. - u * u * (3. - 2. * u));
    if (undo == 0.) return;
    const float3 across = float3(cos(yaw), 0., -sin(yaw)), up = float3(0., 1., 0.);
    const float c = cos(undo), b = sin(undo);
    const float2 xy = v.uv;
    const float2 delta = (c - 1.) * xy + b * float2(-xy.y, xy.x);
    v.position += across * delta.x + up * delta.y;
    const float dx = dot(v.normal, across), dy = v.normal.y;
    const float g = -theta * 6. * u * (1. - u) / .051;
    const float bent = (dy + g * xy.y * dx) / max(.4, 1. + g * xy.x);
    v.normal = normalize(v.normal + across * ((c - 1.) * dx - b * bent) + up * (b * dx + c * bent - dy));
}

// One card for each lamp, all in one mesh. Its corner and its code share the texture coordinates: four times the circuit, with the states
// in which the lamp hangs here above it, and twice the arc of its sector. The normal is where the lamp looks. What is dark here folds up
// and costs no pixel.
void shipCard(inout QuenchVertexIn v, InstanceData instance) {
    if (instance.custom.z == -.5) shipBellows(v, instance.custom.x, instance.custom.y);
    if (instance.custom.z < .5) return;
    const float2 code = floor(.25 * v.uv + .5), corner = v.uv - 4. * code;
    const float3 centre = v.position - float3(.125 * corner, 0.), way = v.normal;
    const uint circuit = uint(code.x) & 31u;
    v.uv = corner;
    if (!shipBurns(instance.custom.w, circuit) || !shipIn(instance.custom.w, uint(code.x) >> 5)) {
        v.position = centre;
        v.color.a = 0.;
        return;
    }
    if (circuit > SHIP_SIGNAL) {
        // As the lamps on shore. A lamp that hangs under a deck shines on all sides of itself, a floodlight has no glare for an eye
        // behind it.
        shoreLight(v, instance);
        if (code.y == 0.) {
            // A globe clear of any deck. Its small lens is lost well before a window's.
            // Fade to the usual gain where neighbouring bulbs start to share pixels.
            float3 world = mul(instance.model, float4(centre, 1.)).xyz;
            float metres = distance(world, quenchFrame.cameraPos.xyz);
            v.color.a *= lerp(3.35, 1., smoothstep(128., 430., metres)) * lerp(1., .73, smoothstep(460., 950., metres));
        }
        v.color.a *= lerp(smoothstep(-.42, .12, dot(way, v.normal)), 1., smoothstep(-.80, -.96, way.y));
        return;
    }
    // The running and the anchor lights, as LampGlares.h draws those of the boats.
    const float3 eye = quenchFrame.cameraPos.xyz, world = mul(instance.model, float4(centre, 1.)).xyz;
    const float away = max(.01, length(eye - world));
    const float3 ray = mul((eye - world) / away, (float3x3)instance.model);
    const float2 heights = sqrt(max(0., float2(eye.y, world.y) - instance.custom.y));
    const float horizon = 3570. * (heights.x + heights.y);
    const float share = shipSector(shipBearing(ray.xz, way.xz), .5 * code.y) * smoothstep(20., 60., away) * (1. - smoothstep(.6, .9, abs(ray.y))) *
                        (1. - smoothstep(.88 * horizon, max(1., horizon), away)) / sqrt(1. + away * away / 3220000.);
    const float pixel = 2. * quenchFrame.screen.w / max(.1, length(quenchFrame.viewProjStable[1].xyz));
    const float radius = share > .004 ? max(.16 * sqrt(away / 12.), away * max(.0034, 4. * pixel)) : 0.;
    const float3 right = normalize(float3(ray.z, 0., -ray.x) + float3(1e-5, 0., 0.)), up = cross(ray, right);
    v.position = centre + (.06 + min(1.2 * radius, .22)) * ray + radius * (right * corner.x + up * corner.y);
    v.normal = ray;
    v.color.a = share;
    v.uv = corner + 8.; // another glow (shipGlare)
}
#endif

#if defined(QUENCH_STAGE_FRAGMENT)
#include "CubeLobe.hlsli"

static float3 roomAmbient = 0.;
static float4 roomMirror = 0.;

#if !QUENCH_SURFACE_HIT
// tools/assets/traffic_irradiance.py stores the light that comes back from both sides of each room, in the frame of the ship.
// params[1]: the low corner of the room and 1 where she has the same room on her other side, params[2]: its high corner and lamp circuit
float4 saloonLight(QuenchSurfaceInput i, inout QuenchSurface cabin) {
    const uint circuit = uint(quenchMaterial.params[2].w);
    const bool lit = shipBurns(i.custom.w, circuit), sky = quenchMaterial.params[0].z > .5;
    if ((!lit && !sky) || !quenchHasTexture(3)) return 0.;
    const bool twin = quenchMaterial.params[1].w > .5, other = twin && i.local.x < 0.;
    float3 low = quenchMaterial.params[1].xyz, high = quenchMaterial.params[2].xyz;
    if (other) {
        const float2 x = float2(-high.x, -low.x);
        low.x = x.x;
        high.x = x.y;
    }
    const float3 p = i.local + .075 * i.localNormal;
    if (any(p < low) || any(p > high)) return 0.;

    // Bilinear XZ within each slice, linear between the adjacent heights.
    const float3 size = float3(twin ? 16. : 32., 16., 128.);
    const float3 q = clamp((p - low) / (high - low) * size - .5, 0., size - 1.);
    const float slice = min(floor(q.y), 14.);
    const float block = sky ? .25 : .5;
    const float2 a = float2((q.x + .5 + 32. * slice + (twin && !other ? 16. : 0.)) / 512.,
                            (q.z + .5) * (block / 128.) + (lit ? 0. : .5));
    const float2 b = a + float2(32. / 512., 0.), neg = float2(0., block);
    float3 pos = lerp(quenchTexture3.SampleLevel(quenchSampler3, a, 0.).rgb, quenchTexture3.SampleLevel(quenchSampler3, b, 0.).rgb, q.y - slice);
    float3 back = lerp(quenchTexture3.SampleLevel(quenchSampler3, a + neg, 0.).rgb, quenchTexture3.SampleLevel(quenchSampler3, b + neg, 0.).rgb, q.y - slice);
    // The daylight texture is stored in square roots. Keep that compression
    // inside the broad, shaded lounge to approximate adaptation to the view
    // from a seat. A closed direction stays black and full sky stays at one.
    pos = lit ? 2. * pos * pos : 1.414214 * pos;
    back = lit ? 2. * back * back : 1.414214 * back;
    // The field stores energy, leaving the colour of the lamps and the receiving material to the same lighting pass as the direct light.
    // Estimated exposure of the indirect field against the moonlit bay. As the ceiling spots fade out, use the same occluded field to
    // approximate their contribution inside the room. Keep the panes clear.
    const float distant = smoothstep(117., 180., distance(quenchFrame.cameraPos.xyz, i.world));
    // The daylight block has the same six lobes. Sun shadows are live. Only
    // diffuse skylight and the return from the lit water belong in this term.
    const float3 down = quenchFrame.sunColor.rgb * (saturate(quenchFrame.sunDir.y) * quenchFrame.sunDir.w *
                                               (1. - quenchFrame.overcast.w) / QUENCH_PI);
    const float3 night = circuit == SHIP_BRIDGE ? lerp(8., 14., distant) * float3(1., .83, .52) :
                         sky ? lerp(16.8, 24., distant) * float3(1., .64, .35) :
                               lerp(5.2, 12., distant) * float3(1., .55, .22);
    const float3 lamp = lit ? night : quenchFrame.skyAmbient.rgb * float3(2.94, 2.32, 1.76) +
                                      down * float3(.95, .82, .72);
    roomAmbient = lamp * cubeLobe(mul(i.axes, cabin.normal), pos, back);
    // At close range Full replaces the ambient term with screen probes. Add only the missing diffuse radiance from the field, weighted by
    // the receiving finish. The probe result already includes part of this light.
    if ((uint(quenchFrame.options.w) & 512u) != 0u) {
        const QuenchGathered seen = quenchGathered(quenchRayIndirect, i.pixel);
        const float3 missing = max(roomAmbient - seen.front, 0.) * seen.found * quenchGatherNear(i.world);
        cabin.emissive += missing * cabin.albedo * (1. - cabin.metallic) * cabin.occlusion;
    }
    const float3 R = reflect(-i.view, cabin.normal);
    return float4(lamp * cubeLobe(mul(i.axes, R), pos, back), 1.);
}
#endif

float4 shipRoom(QuenchSurfaceInput i, QuenchSurface s, float3 R, float roughness, float3 sunlight, inout float3 ambient) {
    ambient += roomAmbient;
    return roomMirror;
}

// The glow of a lamp within its card. Lamps on deck have the small core and the softer skirt of the yard, signals those of the boats.
QuenchSurface shipGlare(QuenchSurfaceInput i) {
    QuenchSurface s = quenchStandardSurface(i);
    s.albedo = 0.;
    s.emissive = i.color.rgb;
    [branch] if (i.uv.x > 4.) {
        const float r = length(i.uv - 8.);
        const float2 ring[7] = {float2(0., 1.), float2(.1, .42), float2(.2, .13), float2(.32, .045), float2(.48, .015), float2(.7, .004), float2(1., 0.)};
        float glow = 0.;
        [unroll] for (int k = 0; k < 6; ++k)
            if (r >= ring[k].x && r < ring[k + 1].x) glow = lerp(ring[k].y, ring[k + 1].y, (r - ring[k].x) / (ring[k + 1].x - ring[k].x));
        s.opacity = i.color.a * glow;
    } else {
        const float d2 = dot(i.uv, i.uv);
        s.opacity = i.color.a * (.21 * exp2(-37. * d2) + .023 * exp2(-6. * d2));
    }
    return s;
}

float shipHash(float n) { return frac(sin(n * 12.9898) * 43758.5453); }

// A cabin behind its pane, where the eye looks into it: the ceiling with its lamp, the far wall, what stands below the window. `pane` is the
// place within the pane, -1 to 1, and `size` the half of it in metres. The room is a guess: cabins are some three metres deep.
float3 shipCabin(float2 pane, float2 size, float3 eye, float number) {
    const float2 at = pane * size, slope = -eye.xy / max(eye.z, .08); // metres along and up for each metre inwards
    const float deep = 2.5 + 1.3 * shipHash(number + 41.), high = size.y + .45, low = -size.y - .8, wide = size.x + .9;
    const float side = (sign(slope.x) * wide - at.x) / (abs(slope.x) < 1e-3 ? 1e-3 * sign(slope.x + 1e-6) : slope.x);
    const float over = ((slope.y > 0. ? high : low) - at.y) / (abs(slope.y) < 1e-3 ? 1e-3 * sign(slope.y + 1e-6) : slope.y);
    const float z = min(deep, min(side, over));
    const float3 hit = float3(at + slope * z, z), lamp = float3(.5 * size.x * (shipHash(number + 47.) - .5), high - .06, .5 * deep);
    const float3 to = lamp - hit;
    const bool ceiling = over <= min(deep, side) && slope.y > 0.;
    float3 wall = ceiling ? float3(.86, .85, .82) : float3(.66, .59, .49);
    if (!ceiling && hit.y < size.y * (.35 * shipHash(number + 53.) - 1.)) wall *= .34; // a bunk, a desk, the back of a chair
    const float shine = .30 + .95 / (.55 + dot(to, to));
    const float glare = ceiling ? 3. * (1. - smoothstep(.10, .15, length(to.xz))) : 0.;
    return wall * shine + glare;
}

// A pane of a cabin: dark glass by day. At night some of the rooms are lit, no two alike, behind a curtain or not. Vertex colour: red the
// chance that she is lit, green how warm, blue the number of the room. With params[0].z the texture coordinates are the place within the pane
// (tools/assets/import_ships.py).
QuenchSurface shipPane(QuenchSurfaceInput i) {
    const float3 room = i.color.rgb;
    i.color = float4(1., 1., 1., i.color.a);
    QuenchSurface s = quenchStandardSurface(i);
    const float number = frac(room.b + .618034 * i.custom.y) * 97. + 3.;
    const bool lit = shipBurns(i.custom.w, uint(quenchMaterial.params[0].y)) && (room.r > .99 || shipHash(number) < room.r), framed = quenchMaterial.params[0].z > .5;
#if !QUENCH_SURFACE_HIT
    const float3 along = normalize(cross(i.localNormal, float3(0., 1., 0.)) + float3(1e-4, 0., 0.)), rise = cross(along, i.localNormal);
    const float2 metre = float2(dot(i.local, along), dot(i.local, rise));
    const float2 ux = float2(ddx(i.uv.x), ddy(i.uv.x)), uy = float2(ddx(i.uv.y), ddy(i.uv.y)), mx = float2(ddx(metre.x), ddy(metre.x)), my = float2(ddx(metre.y), ddy(metre.y));
#endif
    [branch] if (lit) {
        const float kind = shipHash(number + 11.); // the curtains: open, half drawn, drawn
        const float open = kind < .30 ? 1.01 : kind < .68 ? .30 + .5 * shipHash(number + 17.) : -1.;
        const float3 tone = lerp(float3(.86, .94, 1.), float3(1., .66, .34), saturate(room.g + .2 * (kind - .5)));
        float3 inside = .8, cloth = .40;
        float soft = .01;
#if !QUENCH_SURFACE_HIT
        const float fine = framed ? 1. - smoothstep(.03, .10, length(mx) + length(my)) : 0.;
        [branch] if (fine > 0.) {
            const float2 size = clamp(float2(dot(ux, mx) / max(dot(ux, ux), 1e-10), dot(uy, my) / max(dot(uy, uy), 1e-10)), .12, 3.);
            const float3 eye = mul(i.axes, i.view);
            inside = lerp(.8, shipCabin(i.uv, size, float3(dot(eye, along), dot(eye, rise), dot(eye, i.localNormal)), number), fine);
            // A curtain hangs in folds, lets a third through, and is brightest at the height of the lamp.
            const float folds = .5 + .5 * sin(metre.x * (44. + 11. * kind) + 1.3 * sin(metre.x * 17. + number));
            cloth = lerp(.40, .40 * (.66 + .5 * folds) * lerp(.72, 1.18, smoothstep(-1., 1., i.uv.y)), fine);
        }
        soft += length(ux);
#endif
        const float drawn = framed ? smoothstep(open - soft, open + soft, abs(i.uv.x)) : step(open, .5);
        s.emissive += tone * (.75 + .5 * shipHash(number + 31.)) * lerp(1.25 * inside, cloth, drawn);
    }
    s.coat = 1.;
    s.coatRoughness = .05;
    s.coatReflectance = .055;
    return s;
}

// The cooker brings a normal map at its full strength. params[0].w is the one that the maker gave it, 0 leaves it as it is.
void shipRelief(QuenchSurfaceInput i, inout QuenchSurface s) {
    const float scale = quenchMaterial.params[0].w;
    if (scale <= 0.) return;
    const float3 flat = dot(s.normal, i.normal) * i.normal;
    s.normal = normalize(flat + scale * (s.normal - flat));
}

// Saltwind's Bridge LCD has two 992 by 744 faces. The ink in the circular scales and the strip
// under the helm is supplied by the same texture as the fixed figures. Use the original footprint
// across the cut, or the boundary will sample half the atlas when the needle turns.
float bridgeContact(float2 p, uint bits, float aa) {
    const uint id = bits & 262143u;
    if (id == 0u) return 0.;
    const float2 delta = p - (float2(id & 511u, id >> 9) - 256.) * (314. / 255.);
    const float r = length(delta);
    return 1. - smoothstep(1., 1. + aa, abs(r - 6.));
}

QuenchSurface shipDisplay(QuenchSurfaceInput i) {
    const float2 size = float2(2048., 1024.);
    const uint3 bits = uint3(round(abs(i.custom.xyz))); // ShipDisplay::pack
    const uint sweep = bits.x & 2047u;
    const float2 pixel = i.uv * size;
    float2 sampleAt = pixel;
    float3 light = 0.;
#if !QUENCH_SURFACE_HIT
    const float2 dx = ddx(i.uv), dy = ddy(i.uv);
    const float aa = max(1., max(length(dx * size), length(dy * size)));
#else
    const float aa = 1.;
#endif
    [branch] if (pixel.y < 776. && pixel.x > 1024.) {
        const float rpm = (float(bits.x >> 11) - 450.) / 3.;
        const float2 centre = float2(pixel.x < 1536. ? 1294. : 1778., 354.);
        const float2 q = pixel - centre;
        if (dot(q, q) < 124. * 124.) {
            const float a = radians(rpm), c = cos(a), s = sin(a);
            sampleAt = centre + float2(c * q.x + s * q.y, c * q.y - s * q.x);
        }
        if (pixel.y >= 648. && pixel.y <= 680. && abs(pixel.x - 1536.) < 420.) {
            const float rudder = (float((bits.y >> 18) + ((bits.z >> 18) << 4)) - 120.) / 3.;
            sampleAt.x = 1536. + clamp(pixel.x - 1536. - 10. * rudder, -16., 16.);
        }
    } else if (pixel.y < 776. && sweep > 0u) {
        if (length(pixel - float2(862., 91.)) < 9.) sampleAt.x += 97.;
        if (length(pixel - float2(959., 91.)) < 9.) sampleAt.x -= 97.;
        const float2 p = pixel - float2(382., 388.);
        const float r = length(p);
        if (r <= 314.) {
            const float a = float(sweep - 1u) * (6.283185307 / 2047.);
            const float2 forward = float2(sin(a), -cos(a));
            const float behind = dot(p, float2(forward.y, -forward.x));
            const float along = dot(p, forward);
            const float trailing = saturate(1. - max(0., behind) / max(along * .39, 1.));
            const float beam = 1. - smoothstep(.5, .5 + aa, abs(behind));
            const float shade = trailing * trailing * smoothstep(-aa, .1, behind);
            light = float3(.12, .94, .64) * (beam * .41 + shade * .13) * smoothstep(4., 13., along);
            light += float3(1., .57, .086) * max(bridgeContact(p, bits.y, aa), bridgeContact(p, bits.z, aa));
            light *= 1. - smoothstep(4., 15., aa);
        }
    }
    QuenchSurface s = quenchStandardSurface(i);
#if !QUENCH_SURFACE_HIT
    const float3 colour = quenchTexture0.SampleGrad(quenchSampler0, sampleAt / size, dx, dy).rgb;
#else
    const float3 colour = quenchTexture0.Sample(quenchSampler0, sampleAt / size).rgb;
#endif
    s.albedo = colour * quenchMaterial.baseColor.rgb * i.color.rgb;
    s.emissive = colour * quenchMaterial.emissive.rgb + light;
    return s;
}

// The indicators share the well and lettering of the exported panel. Light only the selected LEDs.
// A collective order repeats on three bow bars and one stern bar. Load is estimated from pitch.
float3 shipThrust(QuenchSurfaceInput i) {
    const float2 px = i.uv * float2(2048., 1024.);
    const bool bow = px.x < 1832.;
    const float demand = bow ? i.custom.x : i.custom.y;
    const float index = round((px.x - (bow ? 1732. : 1932.)) / 7.);
    const float col = px.x - (bow ? 1732. : 1932.) - 7. * index;
    const float row = bow ? clamp(round((px.y - 864.) / 25.), -1., 1.) : 0.;
    const bool loadBar = px.y > 919.;
    const float gap = max(abs(col) - 2.35, loadBar ? abs(px.y - 931.) - 6. : abs(px.y - 864. - 25. * row) - 7.);
    const float fill = loadBar ? saturate(21. * abs(demand) * abs(demand) - index - 10.) :
                       saturate(10. * abs(demand) - abs(index) + 1.) * (demand * index > 0. ? 1. : 0.);
    const float3 diode = loadBar ? float3(1., .48, .083) : (index < 0. ? float3(1., .091, .04) : float3(.04, .91, .54));
#if QUENCH_SURFACE_HIT
    const float edge = 1.;
    const float seen = 1.;
#else
    const float edge = max(.55, .55 * max(fwidth(px.x), fwidth(px.y)));
    const float seen = 1. - smoothstep(2.5, 6., edge);
#endif
    return abs(index) <= 10. ? diode * (fill * seen * (1. - smoothstep(-edge, edge, gap))) : 0.;
}

QuenchSurface shipSurface(QuenchSurfaceInput i) {
    const float kind = quenchMaterial.params[0].x;
    [branch] if (kind == 9.) return shipGlare(i);
    [branch] if (kind == 2.) return shipPane(i);
    [branch] if (kind == 6.) return shipDisplay(i);
    // Two crossing trains of ripples on the ship's own pool. Keep both samples in the deck frame.
    [branch] if (kind == 5.) {
        const float t = frac(quenchFrame.cameraPos.w / 96.);
        const float2 uv = i.uv;
        i.uv = uv + float2(2., -3.) * t;
        QuenchSurface pool = quenchStandardSurface(i);
        i.uv = 1.37 * uv + float2(-4., 1.) * t;
        const float3 second = quenchNormalFromMap(i, quenchTexture2.Sample(quenchSampler2, i.uv).rgb);
        pool.normal = normalize(pool.normal + .69 * (second - i.normal));
        pool.albedo = lerp(pool.albedo, quenchTexture0.Sample(quenchSampler0, i.uv).rgb * i.color.rgb, .36);
        pool.emissive = shipBurns(i.custom.w, uint(quenchMaterial.params[0].y)) ? pool.albedo * quenchMaterial.emissive.rgb : 0.;
        shipRelief(i, pool);
        if (quenchMaterial.params[0].z > .5) {
            // Light through a short column of water reaches the tiles. At a grazing angle the surface takes over.
            const float edge = 1. - saturate(dot(pool.normal, i.view));
            pool.opacity = lerp(pool.opacity, .94, edge * edge * edge * edge);
        }
        return pool;
    }
    QuenchSurface s = quenchStandardSurface(i);
    shipRelief(i, s);
    [branch] if (kind == 10.) {
        // The same two travelling patterns as the surface. The tesserae repeat every 96 cm, the ripples every 4 m.
        const float t = frac(quenchFrame.cameraPos.w / 96.);
        const float2 uv = (.96 / 4.) * i.uv;
        const float3 a = quenchTexture3.Sample(quenchSampler3, uv + float2(2., -3.) * t).rgb;
        const float3 b = quenchTexture3.Sample(quenchSampler3, 1.37 * uv + float2(-4., 1.) * t).rgb;
        const float3 light = lerp(a, b, .36);
        const float energy = clamp(light.g / .269, .64, 2.);
        s.albedo = min(float3(.85, .96, .96), s.albedo * float3(.46, .84, .89) * energy);
        s.emissive = shipBurns(i.custom.w, uint(quenchMaterial.params[0].y)) ? light * quenchMaterial.emissive.rgb * (.38 + s.albedo) : 0.;
        return s;
    }
    [branch] if (kind == 1.) {
        // All lenses of a model make one draw. Texture coordinates: the circuit and the arc of its sector over 400, and the bearing of
        // the middle of that (tools/assets/import_ships.py).
        const uint circuit = uint(i.uv.x);
        float lit = shipBurns(i.custom.w, circuit) ? 1. : 0.;
#if !QUENCH_SURFACE_HIT
        [branch] if (lit > 0. && circuit <= SHIP_SIGNAL) {
            const float aim = radians(i.uv.y);
            const float3 to = mul(i.axes, i.view);
            lit = shipSector(shipBearing(to.xz, float2(sin(aim), -cos(aim))), 400. * frac(i.uv.x));
        }
#endif
        const float3 hue = i.color.rgb / max(max(i.color.r, i.color.g), max(i.color.b, .05));
        // At the radiance of the white lamps the film would turn red to orange and green to cyan.
        const bool side = hue.r < .3 || hue.g < .2;
        // A lamp over a step or along a passage is a weak one, and everybody stands next to it.
        const float glow = circuit == SHIP_STEP ? 2.4 : circuit == SHIP_PASSAGE ? 6. : 11.;
        s.emissive = glow * lit * hue * (side ? float3(.32, .32, .10) : float3(1., 1., 1.));
#if !QUENCH_SURFACE_HIT
        // Keep the diffuse term recovered from the room field on unlit opal glass.
        if (circuit == uint(quenchMaterial.params[2].w) && lit == 0. && quenchMaterial.params[0].z > .5)
            roomMirror = saloonLight(i, s);
#endif
    } else if (kind == 3.) {
        // What shines on her at night, painted into a map: rows of windows, a promenade under its lamps.
        s.emissive *= shipBurns(i.custom.w, uint(quenchMaterial.params[0].y)) ? quenchMaterial.params[0].z : 0.;
    } else if (kind == 4. || kind == 7. || kind == 8.) {
        if (kind != 4.) {
            s.roughness = quenchMaterial.surface.x;
            s.metallic = quenchMaterial.surface.y;
            s.emissive = quenchMaterial.emissive.rgb * quenchTexture1.Sample(quenchSampler1, i.uv).rgb;
            if (kind == 8.) s.emissive += shipThrust(i);
        }
#if !QUENCH_SURFACE_HIT
        // Some of the cats share their dark enamel with the ceiling of the saloon. Show its underside as the light, satin lining it is.
        const float3 low = quenchMaterial.params[1].xyz, high = quenchMaterial.params[2].xyz;
        if (quenchMaterial.params[0].y > 0. && abs(i.local.y - high.y) < .02 && i.localNormal.y < -.9 && abs(i.local.x) < high.x &&
            i.local.z > low.z && i.local.z < high.z) {
            s.albedo = .73;
            s.roughness = .58;
            s.coat = 0.;
            s.metallic = 0.;
        }
        roomMirror = saloonLight(i, s);
#endif
    }
    return s;
}
#endif
#define QUENCH_SURFACE_VERTEX shipCard
#define QUENCH_SURFACE shipSurface
#include "quench/SurfaceEntries.hlsli"
