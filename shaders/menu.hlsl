// Black studio backdrop, graphics page and loading transition.
#include "quench/Bindings.hlsli"
#include "quench/Fullscreen.hlsli"

#if defined(QUENCH_ENTRY_menu_fs)
cbuffer Page : QUENCH_UNIFORM(0) {
    float4 screen; // pixels, spare, white of an HDR frame (0: SDR)
    float4 pill, seen; // pill bounds, page brightness and loading progress
    float4 chart; // survey origin and span in texture coordinates
    float4 turn;   // square in pixels, seconds since the wave set out
    float4 samples; // HDR comparison panel, centre and half size in pixels
    float4 calibration; // opacity, selected highlight in units of paper white, corner radius
}
Texture2D<float4> game : QUENCH_TEXTURE(0);
SamplerState linearClamp : QUENCH_SAMPLER(0);

static const float PI = 3.14159265;

float3 hex(uint c) { return float3((c >> 16) & 255, (c >> 8) & 255, c & 255) / 255.0; }
#define PAPER float3(0,0,0)

float box(float2 p, float2 h, float r) {
    const float2 q = abs(p) - h + r;
    return length(max(q, 0)) + min(max(q.x, q.y), 0) - r;
}
float3 shown(float3 c) { return screen.w > 0 ? pow(c, 2.2) * screen.w : c; }
float shade(float k) { return screen.w > 0 ? pow(k, 2.2) : k; } // of a colour that is shown already
float cover(float d) { return saturate(.5 - d); } // d in pixels

// Compare both suns against black. Only the right one goes above paper white.
// The UI compositor can draw the captions but its texture cannot hold these light levels.
float3 compareWhite(float3 background, float2 px) {
    if (calibration.x <= 0) return background;
    float2 p = px - samples.xy;
    float edge = box(p, samples.zw, calibration.z);
    if (edge >= .5) return background;
    float radius = min(.21 * samples.z, .41 * samples.w);
    float2 q = float2(abs(p.x) - .5 * samples.z, p.y + .36 * samples.w);
    float sun = cover(max(length(q) - radius, q.y - .24 * radius));
    // Ripples below the horizon grow shorter and dimmer.
    [unroll] for (int i = 0; i < 3; ++i) {
        float2 at = q - float2(0, (.42 + i * .23) * radius);
        float2 halfSize = float2(1.13 - i * .29, .057) * radius;
        sun += cover(box(at, halfSize, halfSize.y)) * (1 - i * .21);
    }
    float3 white = screen.w > 0 ? screen.www * (p.x > 0 ? calibration.y : 1) : float3(1,1,1);
    float3 panel = white * saturate(sun);
    panel = lerp(panel, shown(hex(0x48494a)), cover(-edge - 1));
    return lerp(background, panel, calibration.x * cover(edge));
}
// ---- the wave of squares that turn over
float3 side(bool over, float2 px) { return over ? game.SampleLevel(linearClamp, px / screen.xy, 0).rgb : shown(PAPER); }
// How far the square at a pixel has turned, 1 for over. The front leaves fast and slows down to the right, where it is
// after .65 s. Each square it meets is a spring: over in .23 s, an eighth too far, back, at rest a second later.
float sprung(float2 px, float since) {
    const float2 middle = floor(.5 * screen.xy); // between pixels, where the squares meet
    const float2 centre = (floor((px - middle) / turn.x) + .5) * turn.x + middle, way = normalize(float2(1, .30));
    const float along = saturate(dot(centre, way) / dot(screen.xy, way));
    const float t = since - .90 * (1 - sqrt(1 - .92 * along));
    if (t <= 0) return 0;
    if (t >= 1) return 1;
    const float damping = .55, speed = 11, swing = speed * sqrt(1 - damping * damping);
    return 1 - exp(-damping * speed * t) * (cos(swing * t) + damping * speed / swing * sin(swing * t));
}
float3 wave(float2 px, float a) {
    if (a <= 0 || a == 1) return side(a > 0, px);
    const float size = turn.x;
    const float2 middle = floor(.5 * screen.xy), at = (px - middle) / size, centre = (floor(at) + .5) * size + middle;
    float2 q = frac(at) - .5;
    const float angle = PI * a, c = cos(angle), s = sin(angle);
    q /= 1 - .16 * abs(s);
    const float depth = c - .55 * q.x * s;
    float u = q.x / (abs(depth) < 1e-3 ? 1e-3 : depth);
    const float v = q.y * (1 + .55 * u * s);
    // Behind a square lies paper in a light shade, and the game once the square covers its place again (the spring comes
    // back to .98). No blend of the two: it would be a veil over the picture.
    const float3 gap = a < .96 ? shown(.95 * PAPER) : shade(.96) * side(true, px);
    if (depth * c <= 0) return gap;
    const float inside = cover((max(abs(u), abs(v)) - .5) * size * max(abs(c), .05));
    if (inside <= 0) return gap;
    const bool over = c < 0;
    if (over) u = -u;
    const float3 face = side(over, centre + float2(u, v) * size);
    return lerp(gap, face * shade(lerp(.88, 1, abs(c))), inside);
}

// Mapping Great Bay. Interpolate the survey colours for relief and use steps for the chart.
static const float elevation[15] = {-100,-60,-40,-30,-20,-10,-5,-2,0,10,50,100,200,400,700};
static const uint relief[15] = {0x081e30,0x103547,0x17495a,0x205d69,0x307980,0x519391,0x74aaa0,0xa2bb9f,
                                 0xc4c6a1,0x93a586,0x718e74,0x597a66,0x476958,0x395948,0x2c4b42};
static const uint nautical[15] = {0x102d3a,0x123543,0x163d4b,0x184554,0x205666,0x2b6571,0x30707a,0x46888b,
                                   0x758971,0x69806c,0x617962,0x586e5c,0x506554,0x495e50,0x425848};
float heightAt(float2 uv) { return game.SampleLevel(linearClamp,uv,0).r; }
float3 survey(float2 uv) {
    float z=heightAt(uv);
    // Expand the palette on the two shallower maps. Soundings are always in metres.
    float h=z*(z>0 && screen.z>1 ? 10 : screen.z);
    int band=0;
    [unroll] for(int i=1;i<15;i++) if(h>=elevation[i]) band=i;
    float3 c=hex(nautical[band]);
    if(seen.y<1.5) {
        int lo=min(band,13);
        float t=saturate((h-elevation[lo])/(elevation[lo+1]-elevation[lo]));
        float2 d=float2(2*turn.z,0);
        float2 slope=float2(heightAt(uv+d)-heightAt(uv-d),heightAt(uv+d.yx)-heightAt(uv-d.yx))/(4*turn.w);
        float light=(.72*(slope.x+slope.y)+.65)*rsqrt(1+dot(slope,slope));
        float sun=1+(h>0?.4:.19)*clamp((light-.65)*1.7,-1,1);
        c=lerp(hex(relief[lo]),hex(relief[lo+1]),t)*sun;
    }
    float interval=z<0 ? 5 : 50;
    float width=fwidth(z);
    float contour=abs(frac(z/interval+.5)-.5)*interval;
    float isoline=saturate(1-contour/max(.001,width))*saturate(width*90);
    float coast=saturate(1.6-abs(z)/max(.001,width));
    return lerp(c,1,.13*isoline+.42*coast);
}

float4 menu_fs(FullscreenOut vin) : SV_Target0 {
    const float2 px = vin.uv * screen.xy;
    if (seen.y < -1.5) {
        float2 offset = vin.uv - float2(.56, .54);
        float gain = (1 - .85 * dot(offset, offset)) * seen.x;
        if (seen.y < -2.5) {
            // Hold the white title and symbols against a sunlit sky.
            float2 d = max(abs(px - chart.xy) - chart.zw, 0);
            float2 title = max(abs(px - pill.xy) - pill.zw, 0);
            gain *= 1 - .38 * exp2(-36 * min(dot(d, d), dot(title, title)) / (screen.y * screen.y));
        }
        return float4(compareWhite(game.SampleLevel(linearClamp, vin.uv, 0).rgb * shade(gain), px), 1);
    }
    if (seen.y < 0) {
        // In the studio these are the two soft falloffs around the title and arrows.
        float2 a = (px - pill.xy) / pill.zw, b = (px - chart.xy) / chart.zw;
        float gain = 1 - .66 * exp2(-3 * min(dot(a, a), dot(b, b)));
        return float4(game.SampleLevel(linearClamp, vin.uv, 0).rgb * shade(gain), 1);
    }
    if (seen.y > .5) {
        // Keep white names and controls legible over sunlit sand.
        float distanceToEdge = pill.x > .5 ? screen.y - px.y : px.y;
        float gain = lerp(.46, 1, smoothstep(.42 * pill.y, 1.48 * pill.y, distanceToEdge));
        return float4(shown(survey(chart.xy+vin.uv*chart.zw) * gain * seen.x), 1);
    }
    if (turn.y > 0) return float4(wave(px, sprung(px, turn.y)), 1);
    float3 c = seen.xxx;
    if (seen.z > 0) {
        const float2 at = px - pill.xy;
        const float radius = max(pill.w, .001);
        const float distance = box(at, pill.zw, radius);
        [branch] if (distance < .5) {
            // The studio is already unloaded. Bend the mint boundary through
            // the lip of the capsule and reflect light from the same two corners.
            float halfLine = max(pill.z - radius, 0);
            float2 delta = at - float2(clamp(at.x, -halfLine, halfLine), 0);
            float2 normal = delta / max(length(delta), .001);
            float rim = saturate(1 + distance / (.26 * radius));
            float light = dot(normal, float2(-.6, -.8));
            float shine = light * light * light * light;
            float right = 2 * pill.z * seen.w - pill.z;
            float x = at.x + normal.x * rim * rim * (.24 * radius);
            float fill = seen.w >= 1 ? 1 : saturate(right - x + .5);
            float3 glass = lerp(hex(0x282b2d), hex(0x8af6d6), fill);
            glass *= 1 - .16 * rim;
            glass += (.075 + .16 * shine) * rim * rim;
            float outline = saturate(distance + 1.5);
            glass = lerp(glass, 1, outline * (.16 + (.32 + .12 * light) * shine));
            c = lerp(c, glass, cover(distance) * seen.z);
        }
    }
    return float4(compareWhite(shown(c), px), 1);
}
#endif

#if defined(QUENCH_ENTRY_dissolve_fs)
cbuffer Transition : QUENCH_UNIFORM(0) {
    float4 motion; // eased progress, lateral direction, blur radius in UVs
}
Texture2D<float4> outgoing : QUENCH_TEXTURE(0);
SamplerState edge : QUENCH_SAMPLER(0);

float4 dissolve_fs(FullscreenOut vin) : SV_Target0 {
    // The sea stays registered to the horizon as the weather changes.
    if (motion.y == 0)
        return float4(outgoing.SampleLevel(edge, vin.uv, 0).rgb, 1 - motion.x);
    // Drift into the cut. Only the backdrop moves, never the buttons or the pointer.
    const float2 focus = float2(.5 + .32 * motion.y, .46);
    const float2 uv = lerp(vin.uv, focus, .09 * motion.x);
    // Let the outgoing view fall out of focus as the new camera settles.
    const float2 radius = motion.zw * motion.x;
    float3 c = 4 * outgoing.SampleLevel(edge, uv, 0).rgb;
    [unroll] for (int k = 0; k < 8; ++k) {
        const float a = k * .7853981634;
        c += outgoing.SampleLevel(edge, uv + radius * float2(cos(a), sin(a)), 0).rgb;
    }
    return float4(c / 12, 1 - motion.x);
}
#endif

#if defined(QUENCH_ENTRY_helm_fs)
cbuffer Helm : QUENCH_UNIFORM(0) {
    float2 hudSize;
    float height, invUnit; // invUnit is used on the CPU to convert the regions to HUD units.
    float4 regions[7]; // centre and half size in HUD units, in MenuGlass::HeaderBlur order
}
Texture2D<float4> view : QUENCH_TEXTURE(0);
SamplerState edge : QUENCH_SAMPLER(0);

// Spread the blur outwards from the centre line of a label, or a point for an icon.
// The slope is zero at both ends. Two fades can meet without a crease between them.
float4 helm_fs(FullscreenOut vin) : SV_Target0 {
    const float2 uv = vin.uv * float2(1, height);
    const float2 p = uv * hudSize;
    float focus = 0;
    [unroll] for (int i = 0; i < 7; ++i) {
        const float4 box = regions[i];
        if (box.z <= 0.) continue;
        const float halfLine = max(0., box.z - box.w);
        const float2 delta = abs(p - box.xy);
        const float2 q = float2(max(delta.x - halfLine, 0.), delta.y);
        // The second row on a phone has less room below it.
        const float radius = max(1., .85 * min(24. + 1.5 * box.w, height * hudSize.y - box.y - 2.));
        const float falloff = saturate(1. - dot(q, q) / (radius * radius));
        focus += (1. - focus) * falloff * falloff;
    }
    if (focus <= 0.) return float4(view.SampleLevel(edge, uv, 0).rgb, 0);
    const float2 stepUV = (4.6 * focus) / hudSize;
    static const float w[5] = {1, 4, 6, 4, 1};
    float3 c = 0;
    [unroll] for (int y = 0; y < 5; ++y)
        [unroll] for (int x = 0; x < 5; ++x)
            c += w[x] * w[y] * view.SampleLevel(edge, uv + (float2(x, y) - 2) * stepUV, 0).rgb;
    c *= 1. / 256.;
    // Hide the sharp scene under the lettering. The blur fades as focus * (2 - focus).
    // Compensate for that extra factor so the light still fades as 0.5 * focus.
    const float coverage = 2. - focus;
    const float luma = dot(c, float3(.2126, .7152, .0722));
    c += (.5 / coverage) * .88 * max(.41 - luma, 0.) * float3(.94, 1., 1.04);
    return float4(c, focus * coverage);
}
#endif

#if defined(QUENCH_ENTRY_blur_fs)
cbuffer Blur : QUENCH_UNIFORM(0) {
    float2 stride;
    float reduce, paperWhite;
}
Texture2D<float4> backdrop : QUENCH_TEXTURE(0);
SamplerState edge : QUENCH_SAMPLER(0);

float3 tap(float2 uv) { return backdrop.SampleLevel(edge, uv, 0).rgb; }
float3 pairAt(float2 uv, float k) { return tap(uv - stride * k) + tap(uv + stride * k); }

float4 blur_fs(FullscreenOut vin) : SV_Target0 {
    float2 uv = vin.uv;
    const float3 weights = float3(.2126, .7152, .0722);
    if (reduce < 0) {
        float3 c = tap(uv);
        return float4(saturate(.34 + 1.55 * c + .45 * (c - dot(c, weights))), 1);
    }
    if (reduce > 0) {
        float3 c = 0;
        [unroll] for (int y = 0; y < 4; ++y)
            [unroll] for (int x = 0; x < 4; ++x)
                c += tap(uv + (float2(x, y) - 1.5) * stride * .25);
        c /= 16;
        // The UI compositor interprets images as SDR, including on an HDR display.
        if (paperWhite > 0) c = pow(saturate(c / paperWhite), 1.0 / 2.2);
        return float4(c, 1);
    }
    // Gaussian sigma 3.75 texels (15 design points). Each bilinear sample
    // combines adjacent weights of the 25-tap kernel on this axis.
    float3 c = tap(uv) * .106473
             + pairAt(uv, 1.47336) * .195111 + pairAt(uv, 3.43810) * .137595
             + pairAt(uv, 5.40345) * .073376 + pairAt(uv, 7.36974) * .029586
             + pairAt(uv, 9.33725) * .009018 + pairAt(uv, 11.30624) * .002078;
    if (stride.y > 0) {
        // Roll off bright reflections once, after the vertical pass, to keep white labels legible.
        float luma = dot(c, weights);
        c += .14 * (c - luma);
        float peak = max(luma - .32, 0);
        c *= min(1., (.32 + peak / (1 + 6 * peak)) / max(luma, .001));
    }
    return float4(c, 1);
}
#endif
