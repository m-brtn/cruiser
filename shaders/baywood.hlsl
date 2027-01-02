// The far woods of the great bay (sections/BayWoods.cpp). Every plant is one quad that turns to the eye and shows a
// picture of the catalogue's model, taken from the nearest of 32 directions (Saltwind, Library/impostors.py).
// With BAY_SHADE 1 (bayshade.hlsl) the quad lies on the ground instead: the shadow of the same plant, past the reach
// of the shadow maps.
//
// Vertex: position the middle of the picture (the foot in a shadow), normal the ground's, tangent.x the height of the
// middle over the foot / 32, tangent.y how far it leans with the slope, z half its width over the model's, uv the corner + 2 x
// (place in the sheet, turn of the plant in 256ths), color.r a warm or cool green, g how close the wood stands, a half
// the picture's side (m).
// Instance: custom.x the reach of the models, y where shadows on the ground begin, z where they end (m), w 1 where
// none begins before the model of its plant ends.
// Material: params[0].x light through the leaves, yzw the survey's west, north and 1 / side.
// Textures: colour, facing, growth (w: the share of the sun past the mountains), fine patterns (w: leaves).
#define QUENCH_SURFACE_BACKLIGHT quenchMaterial.params[0].x
#define QUENCH_SURFACE_SUN_FILTER crownShadow
#define QUENCH_SURFACE_TRACED_SUN ownShade
#define QUENCH_SURFACE_ENVIRONMENT bayEnvironment
#include "quench/Surface.hlsli"

#ifndef BAY_SHADE
#define BAY_SHADE 0
#endif

// The same numbers stand in BayWoods.h.
float bayModelRange(float halfSide) { return clamp(20.0 * halfSide, 28.0, 118.0); }
// Where the model of a plant ends (m). turn and hue are its bytes in the list of plants.
float bayModelEnd(float halfSide, float reach, uint turn, uint hue) {
    const float lot = float((75u * turn + 57u * hue) & 255u) / 255.0;
    const float range = bayModelRange(halfSide);
    const float own = lerp(min(reach, 4.0), reach, smoothstep(60.0, 118.0, range));
    return range * (max(min(own, 1.0), 0.75 * own) + 0.5 * own * lot);
}

#if defined(QUENCH_STAGE_VERTEX)
static float3 crownFront = float3(0.0, 0.0, 0.0);

// The picture's axes for something seen along d (toward the eye or the sun).
void bayAxes(float3 d, out float3 right, out float3 up) {
    right = normalize(float3(d.z, 0.0, -d.x) + float3(1e-4, 0.0, 0.0));
    up = cross(d, right);
}
// Which pictures stand on both sides of d, and how far between them it is. Packed to survive the way to the pixels.
void bayFrames(float3 d, float turn, out float2 frame, out float between) {
    const float around = frac((atan2(d.x, d.z) - turn) / 6.2831853) * 8.0;
    const float tilt = degrees(asin(clamp(d.y, -1.0, 1.0)));
    const float rise = clamp(tilt < 28.0 ? (tilt - 6.0) / 22.0 : tilt < 52.0 ? 1.0 + (tilt - 28.0) / 24.0
                                                                       : 2.0 + (tilt - 52.0) / 28.0, 0.0, 2.999);
    frame = float2(floor(around), floor(rise));
    between = floor(frac(around) * 63.0) + 0.05 + 0.9 * frac(rise);
}

void bayTurn(inout QuenchVertexIn v, InstanceData instance, bool caster) {
    const float side = v.color.a;
    const float2 number = floor(v.uv * 0.5);
    const float2 corner = v.uv - 2.0 * number;
    const float turn = number.y * (6.2831853 / 256.0);
    const float3 origin = mul(instance.model, float4(0.0, 0.0, 0.0, 1.0)).xyz;
    const float3 middle = v.position + origin;
    const float3 toEye = quenchFrame.cameraPos.xyz - middle;
    const float distance = length(toEye);
    const float3 sun = quenchFrame.sunDir.xyz;
    float3 right, up;
    float2 frame;
    float between;
    // Models stand near the eye. Each plant changes over at its own distance.
    const float end = bayModelEnd(side, instance.custom.x, uint(number.y + 0.5), uint(255.0 * v.color.r + 0.5));
    const float cover = smoothstep(end - max(12.0, 0.2 * end), end, distance);
    // Wide crowns are low (Flora::rise). From above a picture shows the width both ways.
    const float broad = 2.0 * v.tangent.z, rise = 1.5 - 0.5 * broad;
#if BAY_SHADE
    const float3 ground = normalize(v.normal);
    bayAxes(sun, right, up);
    bayFrames(sun, turn, frame, between);
    float3 p = float3(0.0, 32.0 * v.tangent.x, 0.0) + right * ((2.0 * corner.x - 1.0) * side * broad) +
               up * ((1.0 - 2.0 * corner.y) * side * lerp(rise, broad, sun.y * sun.y));
    // Down the light onto the slope.
    p -= sun * (dot(p, ground) / max(dot(sun, ground), 0.14));
    p += ground * (0.22 + 0.0011 * distance);
    const float shown = smoothstep(instance.custom.y - 30.0, instance.custom.y + 20.0, distance) *
                        lerp(1.0, smoothstep(end - 12.0, end, distance), instance.custom.w) *
                        (1.0 - smoothstep(0.72, 1.0, distance / instance.custom.z)) * smoothstep(0.05, 0.14, sun.y);
    v.position += side > 0.0 && shown > 0.0 ? p : float3(0.0, 0.0, 0.0);
    v.color.b = shown;
    v.normal = ground;
#else
    const float3 d = caster ? sun : toEye / max(distance, 1e-3);
    bayAxes(d, right, up);
    bayFrames(d, turn, frame, between);
    float3 p = right * ((2.0 * corner.x - 1.0) * side * broad) + up * ((1.0 - 2.0 * corner.y) * side * lerp(rise, broad, d.y * d.y));
    // Bushes and stones lie on the slope: they shear with it, and seen from below their foot comes further down.
    const float2 slope = v.tangent.y / max(v.normal.y, 0.35) * -v.normal.xz;
    p.y += dot(slope, p.xz);
    const float fall = max(0.0, -dot(slope, d.xz));
    p.y -= corner.y * min(1.2, 0.8 * fall * side / max(32.0 * v.tangent.x, 0.25 * side)) * side;
    // At grazing angles bring the picture forward so that the slope beside the trunk does not cut it.
    // From the air the picture turns about its centre. Pulling it toward the eye also brings its depth
    // forward, so reprojection moves the dark crown faster than the tree.
    const float3 sight = toEye - p;
    const float away = max(length(sight), 1e-3);
    // Keep clearance at the foot of bushes and stones that lie on the ground.
    const float overhead = smoothstep(0.18, 0.54, min(d.y, dot(d, v.normal))) * (1.0 - corner.y * v.tangent.y);
    const float front = 0.42 + 0.22 * saturate(1.4 * d.y);
    const float pull = caster ? 0.0 : min(side * lerp(front, 0.06, overhead), 0.3 * away);
    crownFront = caster ? float3(0.0, 0.0, 0.0) : sight * ((min(side * front, 0.3 * away) - pull) / away);
    p += sight * (pull / away);
    v.position += side > 0.0 && cover > (caster ? 0.5 : 0.0) ? p : float3(0.0, 0.0, 0.0);
    v.color.b = cover;
    v.normal = d;
#endif
    // The axes follow from the normal. The tangent brings half the picture's side.
    v.tangent = float4(side / 32.0, sqrt(1.0 - side * side / 1024.0), 0.0, 1.0);
    // Broadleaf crowns are lobed (bayLobes): none of them has exactly the width of its model. A shadow map is too coarse
    // to show it, and there it would cost several ms.
    v.uv = corner + 2.0 * float2(number.x, frame.x + 8.0 * frame.y + (!caster && abs(broad - 1.0) > 1e-3 ? 32.0 : 0.0));
    v.color.a = between;
    // Its own brightness beside its hue (BayWoods.h).
    v.color.r = floor(31.0 * v.color.r + 0.5) + 0.05 + 0.9 * frac(number.y * 0.6180339);
}
#endif

#if defined(QUENCH_STAGE_FRAGMENT)
#include "IslandShade.hlsli"
#include "BayLamps.hlsli"
#include "BaySky.hlsli"

// The shadow maps end a few hundred metres away. The mountains go on shading their valleys.
float4 bayGrowth(QuenchSurfaceInput i) {
    return quenchTexture2.SampleLevel(quenchSampler2, (i.world.xz - quenchMaterial.params[0].yz) * quenchMaterial.params[0].w, 0.0);
}
float mountainShade(QuenchSurfaceInput i, float visibility) { return visibility * bayGrowth(i).w; }

// The share of the sun that the leaves at a pixel get past the rest of their own crown. baywood() works it out before
// the light is added up.
static float ownSun = 1.0;
float crownShadow(QuenchSurfaceInput i, float visibility) { return ownSun * mountainShade(i, visibility); }

// How far a crown is looked down upon, 0 from the side to 1 from 30 degrees above it.
float lookedDown(float3 toward) { return smoothstep(0.12, 0.50, toward.y); }

// Rays toward the sun start on the picture, which faces the eye and not the sun, and meet no other picture. A crown
// has its own shade below. Of the land around it the survey's map tells.
float3 ownShade(QuenchSurfaceInput i, float3 visibility) {
    // Seen across the light, a model's leaves shade each other more under rays than under shadow maps (measured).
    const float across = (dot(i.normal, quenchFrame.sunDir.xyz) - 0.08) / 0.32;
    return crownShadow(i, 1.0).xxx * (1.0 - 0.55 * exp(-across * across)) * (1.0 - 0.18 * lookedDown(i.normal));
}

// The share of the sun on the leaves of a crown's far side and of its lit side.
static const float crownShade = 0.10, crownLight = 0.64;

// Boughs of a broadleaf crown. Seen from the air a crown is no dome: it is a handful of rounded masses, each with its
// own light, with dark seams between them and notches where a seam meets the outline.
struct BayLobes {
    float2 lean; // of the nearest mass, out from its middle
    float seam;  // 1 between two masses
};
BayLobes bayLobes(float2 p) {
    const float2 cell = floor(p - 0.5), at = p - cell;
    float all = 1e-5, most = 0.0;
    float2 lean = float2(0.0, 0.0);
    [unroll] for (int y = 0; y <= 1; ++y)
        [unroll] for (int x = 0; x <= 1; ++x) {
            const float2 q = float2(x, y);
            const float2 r = q + 0.5 + 0.36 * (2.0 * hash22(cell + q) - 1.0) - at;
            // Shares instead of the nearest alone: the masses are round and meet without a crease.
            const float share = exp(-8.0 * dot(r, r));
            all += share;
            most = max(most, share);
            lean -= share * r;
        }
    BayLobes o;
    o.lean = lean / all;
    o.seam = smoothstep(0.08, 0.52, 1.0 - most / all);
    return o;
}

struct BayPicture {
    float2 uv, dx, dy;
    float2 cx, cy; // the corner's own slopes
    float2 corner; // 0..1 across the picture, 0 at the top
    float level;   // of the sheet
    BayLobes lobes;
    float lobed;   // how much of them shows
};
BayPicture bayPicture(QuenchSurfaceInput i) {
    BayPicture o;
    float2 number = floor(i.uv * 0.5);
    o.corner = i.uv - 2.0 * number;
    const float broadleaf = step(31.5, number.y);
    number.y -= 32.0 * broadleaf;
    const float slot = number.x;
    float2 frame = float2(fmod(number.y, 8.0), floor(number.y / 8.0));
    const float around = floor(i.color.a) / 63.0, rise = saturate((frac(i.color.a) - 0.05) / 0.9);
    // Two pictures share the pixels on the way from one direction to the next.
    const float2 pattern = float2(coveragePattern(i.pixel + 17.0), coveragePattern(i.pixel.yx + 41.0));
    frame += step(pattern, smoothstep(0.22, 0.78, float2(around, rise)));
    frame.x = fmod(frame.x, 8.0);
    frame.y = min(frame.y, 3.0);
    float2 sheet;
    quenchTexture0.GetDimensions(sheet.x, sheet.y);
    const float2 size = 128.0 / float2(4096.0, 4096.0 * sheet.y / sheet.x);
    const float2 place = float2(fmod(slot, 4.0) * 8.0, floor(slot / 4.0) * 4.0) + frame;
    float2 dx = ddx(i.uv), dy = ddy(i.uv);
    o.cx = dx;
    o.cy = dy;
    const float footprint = max(dot(dx, dx), dot(dy, dy));
    o.level = clamp(0.5 * log2(max(footprint, 1e-9)) + 7.0, 0.0, 4.0);
    // Past the fourth level a texel would hold parts of two pictures.
    const float keep = min(1.0, 0.125 / sqrt(max(footprint, 1e-9)));
    o.dx = dx * keep * size;
    o.dy = dy * keep * size;
    const float margin = 0.5 * exp2(o.level) / 128.0;
    float2 corner = o.corner;
    o.lobes = (BayLobes)0;
    o.lobed = 0.0;
#if !BAY_SHADE
    // Three to five masses across. Where they are smaller than a few pixels only the outline keeps its bends.
    const float masses = 3.4 + 1.5 * frac(i.color.r * 0.37), seen = masses * max(length(o.cx), length(o.cy));
    [branch] if (broadleaf > 0.0 && seen < 0.8) {
        const float2 own = i.color.r * float2(7.31, 3.17);
        const float2 bend = 0.16 * (sin(corner.yx * float2(6.1, 7.3) + own * 2.9) + sin(corner * float2(9.7, 8.9) + own.yx * 4.1));
        // Sprays of leaves fray the seams. Near the eye the picture's own boughs show, and the masses step back.
        const float2 spray = quenchTexture3.SampleGrad(quenchSampler3, corner * 0.9 + own, o.cx * 0.9, o.cy * 0.9).xw - 0.5;
        o.lobes = bayLobes(corner * masses + own + 0.9 * bend + 0.75 * spray);
        o.lobed = (1.0 - smoothstep(0.30, 0.80, seen)) * lerp(0.60, 1.0, smoothstep(0.02, 0.07, seen));
        corner += 0.15 * bend + 0.045 * spray + (corner - 0.5) * (0.20 * o.lobes.seam - 0.05) * o.lobed;
    }
#endif
    o.uv = (place + clamp(corner, margin, 1.0 - margin)) * size;
    return o;
}

QuenchSurface baywood(QuenchSurfaceInput i) {
    const BayPicture picture = bayPicture(i);
    const float4 leaf = quenchTexture0.SampleGrad(quenchSampler0, picture.uv, picture.dx, picture.dy);
    QuenchSurface s = (QuenchSurface)0;
    s.anisotropyDirection = i.tangent.xyz;
    s.occlusion = 1.0;
    s.roughness = 0.85;
#if BAY_SHADE
    // A shadow keeps the light of the sky, as much of it as bay.hlsl gives the ground, and with it the blue. Shadows of
    // neighbours lie over each other: each covers the ground with the same colour of dry grass in the shade, so that
    // ten of them are no bluer than one.
    const float3 sun = quenchFrame.sunColor.rgb * (saturate(dot(i.normal, quenchFrame.sunDir.xyz)) * mountainShade(i, 1.0) / QUENCH_PI);
    const float3 sky = bayOpenSky(i.normal);
    const float3 kept = sky / max(sun + sky, 1e-4);
    const float least = min(kept.r, min(kept.g, kept.b));
    s.opacity = saturate(1.25 * leaf.a) * i.color.b * 0.96 * (1.0 - 0.7 * least);
    s.emissive = 0.55 * sky * float3(0.24, 0.167, 0.071);
    s.albedo = float3(0.0, 0.0, 0.0);
    s.roughness = 1.0;
    s.normal = i.normal;
    return s;
#else
    const float grain = coveragePattern(i.pixel);
    if (grain < 1.0 - i.color.b) discard;
    // Near pictures keep a clean edge. In far ones the share of a pixel decides.
    const float crisp = lerp(3.5, 1.0, saturate(picture.level * 0.6));
    const float4 facing = quenchTexture1.SampleGrad(quenchSampler1, picture.uv, picture.dx, picture.dy);
    // Leaves let light through and differ from tree to tree. Wood and stone do neither.
    const float leafy = facing.z;
    // Sprays of leaves close a crown. Fronds (0.45) stand free of each other, and the light passes between them.
    const float spray = smoothstep(0.50, 0.90, leafy);
    // A crown has 128 texels in the sheet. Closer by, tufts of leaves of a hand's length or two stand in it.
    const float across = 2.0 * 32.0 * i.tangent.x; // m
    const float tufted = spray * (1.0 - smoothstep(0.17, 0.40, across * max(length(picture.cx), length(picture.cy))));
    float tuft = 0.0;
    float2 lean = float2(0.0, 0.0);
    [branch] if (tufted > 0.0) {
        const float tile = 15.0, scale = across / tile;
        const float2 at = picture.corner * scale + float2(0.618, 0.387) * i.color.r;
        const float2 gx = picture.cx * scale, gy = picture.cy * scale;
        const float e = max(0.0016, 0.7 * max(length(gx), length(gy)));
        const float leaves = quenchTexture3.SampleGrad(quenchSampler3, at, gx, gy).w;
        tuft = tufted * (leaves - 0.5);
        lean = tufted * 0.075 / (e * tile) *
               float2(leaves - quenchTexture3.SampleGrad(quenchSampler3, at + float2(e, 0.0), gx, gy).w,
                      quenchTexture3.SampleGrad(quenchSampler3, at + float2(0.0, e), gx, gy).w - leaves);
    }
    const float cover = saturate((leaf.a + 0.8 * tuft - 0.45) * crisp + 0.45) * step(0.02, leaf.a);
    s.opacity = cover > 0.06 + 0.88 * frac(grain * 3.7 + 0.31) ? 1.0 : 0.0;
    // The quad's own normal points at the eye, whichever side of it is seen.
    const float3 toward = i.front ? i.normal : -i.normal;
    const float3 right = normalize(float3(toward.z, 0.0, -toward.x) + float3(1e-4, 0.0, 0.0));
    const float3 up = cross(toward, right);
    float3 n = float3(facing.xy * 2.0 - 1.0, 0.0);
    n.z = sqrt(saturate(1.0 - dot(n.xy, n.xy)));
    // A crown stands in its own shade. Past its lit side the sun comes through more and more of it, and on the lit
    // side leaves shade each other. A model has both from the shadow maps.
    const float lit = dot(right * n.x + up * n.y + toward * n.z, quenchFrame.sunDir.xyz);
    const float2 sunny = lerp(float2(0.62, 0.78), float2(crownShade, crownLight), spray);
    float direct = lerp(1.0, saturate(lerp(sunny.x, sunny.y, smoothstep(-0.45, 0.20, lit)) + 0.5 * tuft), saturate(3.0 * leafy));
    // Looked down upon, a crown shows the shade between its boughs, more of it the farther the sun stands from the
    // eye's side: a wood seen from the air is brightest around the plane's own shadow (fitted to the models).
    const float down = spray * lookedDown(toward);
    direct *= lerp(1.0, lerp(0.42, 1.12, smoothstep(0.25, 0.70, facing.w)) / (1.38 - 0.55 * dot(toward, quenchFrame.sunDir.xyz)), down);
    // Against the sun its light comes through the upper leaves, and a low sun reaches under the boughs. Models take more
    // of it then (fitted at 41 and 18 degrees above the horizon).
    const float against = max(0.0, 0.35 - dot(toward, quenchFrame.sunDir.xyz));
    direct *= lerp(1.0, (1.0 + 0.9 * against) * (1.0 + 0.25 * smoothstep(0.60, 0.30, quenchFrame.sunDir.y)), spray);
    n.xy += lean;
    // Each mass of the crown turns its own top to the light, and the seams between them lie in the shade.
    const float lobed = picture.lobed * spray;
    const float seam = lobed * picture.lobes.seam;
    n.xy += 0.75 * lobed * float2(picture.lobes.lean.x, -picture.lobes.lean.y);
    const float own2 = dot(right * picture.lobes.lean.x - up * picture.lobes.lean.y, quenchFrame.sunDir.xyz);
    direct *= (1.0 + 0.9 * lobed * own2) * (1.0 - 0.58 * seam) * (1.0 + 0.30 * lobed);
    s.backlightTint = float3(1.55, 1.70, 0.60) * leafy * lerp(1.7, 1.0, spray) * (1.0 + 1.2 * tuft);
    s.normal = normalize(right * n.x + up * n.y + toward * max(n.z, 0.05));
    float shelter = facing.w * saturate(1.0 + 1.1 * tuft) * (1.0 - 0.50 * seam);
    // In a closed wood the lower half of a crown stands in the shade of its neighbours.
    const float high = 1.0 - picture.corner.y;
    shelter *= lerp(1.0, lerp(0.30, 1.0, smoothstep(0.30, 0.78, high)), i.color.g);
    const float hue = floor(i.color.r) / 31.0;
    const float3 own = lerp(lerp(float3(0.79, 0.96, 1.00), float3(1.12, 1.03, 0.64), min(1.0, hue / 0.82)),
                            float3(1.38, 1.00, 0.60), smoothstep(0.84, 0.92, hue)) *
                       lerp(0.66, 1.27, saturate((frac(i.color.r) - 0.05) / 0.9));
    const float3 tint = lerp(float3(0.89, 1.04, 0.97), own, leafy > 0.05 ? 1.0 : 0.0);
    s.albedo = leaf.rgb * tint * lerp(0.55, 1.0, smoothstep(0.05, 0.45, shelter)) * (1.0 + 1.1 * tuft);
    // A dead tree has no crown of its own. Those around it take the sun from its lower half.
    direct *= lerp(1.0, smoothstep(0.35, 0.80, high), i.color.g * (1.0 - saturate(3.0 * leafy)));
    ownSun = direct;
    // The crowns around take a part of the sky, too.
    s.occlusion = shelter * lerp(1.0, 0.90, saturate(3.0 * leafy));
#if !defined(QUENCH_ENTRY_surface_gbuffer_fs)
    [branch] if (bayDark()) s.emissive = s.albedo * s.occlusion * bayLamplight(bayGrowth(i).z);
#endif
    return s;
#endif
}
#endif

#define QUENCH_SURFACE baywood
#define QUENCH_SURFACE_VERTEX(v, instance) bayTurn(v, instance, quenchDraw.info.z > 0.5)
#if defined(QUENCH_ENTRY_surface_vs) && !BAY_SHADE
#define surface_vs bayPictureVertex
#endif
#include "quench/SurfaceEntries.hlsli"
#if defined(QUENCH_ENTRY_surface_vs) && !BAY_SHADE
#undef surface_vs
// The depth follows the tree. Light still falls on its outer leaves. Reading the shadow
// map at the centre of the tree would put those leaves in the shade of their own crown.
QuenchVaryings surface_vs(QuenchVertexIn v, uint instance : SV_InstanceID) {
    QuenchVaryings o = bayPictureVertex(v, instance);
    o.world += crownFront;
    return o;
}
#endif
