// The main menu's page: white, with the cards of the journal's front page. Start lies on a chart of depths, Settings
// on a radar. After Start the page is empty but for a pill that fills with mint. Loaded, the white turns over in
// squares, a wave from the left, and the game is on their other side.
#include "quench/Bindings.hlsli"
#include "quench/Fullscreen.hlsli"

#if defined(QUENCH_ENTRY_menu_fs)
cbuffer Page : QUENCH_UNIFORM(0) {
    float4 screen; // pixels, seconds, white of an HDR frame (0: SDR)
    float4 start, settings, pill; // centre and half size in pixels
    float4 chart;  // the top right corner of the chart's drawing in pixels, pixels per unit of it, a point in pixels
    float4 radar;  // the radar's middle in pixels, pixels per unit of it, the cards' corner radius in pixels
    float4 seen;   // how much shows of Start, Settings and the pill, how far the pill is full
    float4 turn;   // square in pixels, seconds since the wave set out
    float4 coast[14]; // the chart's shore: heights over a slanted axis, every 15 units from -90
}
Texture2D<float4> game : QUENCH_TEXTURE(0);
SamplerState linearClamp : QUENCH_SAMPLER(0);

static const float PI = 3.14159265;

float3 hex(uint c) { return float3((c >> 16) & 255, (c >> 8) & 255, c & 255) / 255.0; }
#define PAPER hex(0xfefefe)
#define MINT hex(0x9bfae0)
#define NAVY hex(0x071e28)

float box(float2 p, float2 h, float r) {
    const float2 q = abs(p) - h + r;
    return length(max(q, 0)) + min(max(q.x, q.y), 0) - r;
}
float3 shown(float3 c) { return screen.w > 0 ? pow(c, 2.2) * screen.w : c; }
float shade(float k) { return screen.w > 0 ? pow(k, 2.2) : k; } // of a colour that is shown already
float cover(float d) { return saturate(.5 - d); } // d in pixels
// A line `wide` units wide whose middle is `d` units away, `k` pixels each: fainter where it is thinner than a pixel.
float thin(float d, float wide, float k) { return min(wide * k, 1) * cover(abs(d) * k - .5 * max(wide * k, 1)); }

// ---- the chart, in the units of the journal's chart.svg (489 x 292)
// Its shore is a smooth curve through `coast`. A table in the shader would be copied for every pixel at each look into
// it: that took 175 ms of a frame of 5120 x 2880.
float height(int i) { return coast[i >> 2][i & 3]; }
float shore(float s) {
    const float at = clamp((s + 90) / 15, 1, 53.99), t = frac(at);
    const int i = int(at);
    const float a = height(i - 1), b = height(i), c = height(i + 1), d = height(i + 2);
    return b + .5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
}
// Whole on a contour: 0 on the shore, more towards the deep, less on land. Each is the shore moved on and turned a bit.
float contour(float2 p) {
    const float2 away = float2(-10, 8.4), along = float2(8.4, 10) / 13.06;
    const float drift = 1.5 * sin(.031 * dot(p, along) - .45 * screen.z);
    float f = 0;
    [unroll] for (int i = 0; i < 3; ++i) {
        const float a = radians(.65) * clamp(f, 0, 11), s = sin(a), c = cos(a);
        float2 q = p - f * away - float2(420, 75);
        q = float2(c * q.x - s * q.y, s * q.x + c * q.y) + float2(420, 75);
        f += (dot(q, away) / 13.06 - shore(dot(q, along)) - drift) / 13.06;
    }
    return f;
}
float3 chartCard(float2 px) {
    const float k = chart.z, e = .5;
    const float2 p = (px - chart.xy) / k + float2(489, 0);
    const float f = contour(p);
    const float slope = max(length(float2(contour(p + float2(e, 0)) - f, contour(p + float2(0, e)) - f)) / e, 1e-4);
    float3 c = lerp(MINT, hex(0xb9ffea), cover(f / slope * k));
    // The lines do not grow with the drawing.
    const float line_ = chart.w / k;
    if (f > -.5) {
        const float i = round(f), d = (f - i) / slope;
        if (i <= 0) c = lerp(c, hex(0x4ab6a0), .75 * thin(d, line_, k));
        else if (i <= 11) c = lerp(c, hex(0x15776f), (.35 - .021 * i) * thin(d, 1.2 * line_, k));
    } else {
        const float g = 1.23 * f, i = round(g);
        if (i >= -5) c = lerp(c, hex(0x40b19b), .34 * thin((g - i) / (1.23 * slope), .9 * line_, k));
    }
    // Crosses every 58 units.
    const float2 cell = (p - float2(220, 12)) / 58, at = abs(cell - round(cell)) * 58;
    if (round(cell.x) >= 0 && max(at.x, at.y) < 2.6 * line_ && round(cell.y) <= 3)
        c = lerp(c, hex(0x257367), .42 * max(thin(at.x, line_, k), thin(at.y, line_, k)));
    return c;
}

// ---- the radar, in the units of the journal's radar.svg
float3 radarCard(float2 px) {
    const float k = radar.z, wide = 1.1 * chart.w / k;
    const float2 p = (px - radar.xy) / k;
    const float r = length(p), north = degrees(atan2(p.x, -p.y)); // clockwise
    float3 c = lerp(NAVY, hex(0x0c2e38), .53 * cover((r - 156) * k));
    // The beam and what it leaves behind.
    if (r < 126) {
        const float beam = 14 * screen.z, behind = 360 * frac((beam - north) / 360);
        c = lerp(c, hex(0x84f1d7), .17 * saturate(1 - behind / 55));
        const float2 way = float2(sin(radians(beam)), -cos(radians(beam)));
        if (dot(p, way) > 0) c = lerp(c, hex(0x84f1d7), .6 * thin(dot(p, float2(-way.y, way.x)), 1.2 * wide, k));
    }
    float light = .25 * thin(r - 156, wide, k);
    [unroll] for (int i = 1; i <= 3; ++i) light = max(light, .38 * thin(r - 42 * i, wide, k));
    // Eight dashed bearings, the course brighter.
    const float bearing = north - 45 * round(north / 45);
    if (r > 14 && r < 125 && frac(r * cos(radians(bearing)) / 7) < .45)
        light = max(light, .28 * thin(r * sin(radians(bearing)), wide, k));
    c = lerp(c, hex(0xa3c7ce), light);
    if (abs(p.x) < 4 && p.y < -14 && p.y > -125 && frac(-p.y / 10) < .6)
        c = lerp(c, 1, .8 * thin(p.x, 1.2 * wide, k));
    // The scale around it: every 2 degrees, longer every 10.
    float scale = .48 * thin(r - 164, 1.3 * wide, k);
    if (r < 157) {
        if (r > 147) scale = max(scale, .87 * thin(r * radians(north - 10 * round(north / 10)), 1.5 * wide, k));
        if (r > 153) scale = max(scale, .36 * thin(r * radians(north - 2 * round(north / 2)), wide, k));
    }
    c = lerp(c, hex(0xf6ffff), scale);
    // It fades towards the words on the left.
    return lerp(c, NAVY, .95 * saturate(1 - (p.x + 190) / 170));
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

float4 menu_fs(FullscreenOut vin) : SV_Target0 {
    const float2 px = vin.uv * screen.xy;
    if (turn.y > 0) return float4(wave(px, sprung(px, turn.y)), 1);
    float3 c = PAPER;
    const float a = seen.x * cover(box(px - start.xy, start.zw, radar.w));
    if (a > 0) c = lerp(c, chartCard(px), a);
    const float b = seen.y * cover(box(px - settings.xy, settings.zw, radar.w));
    if (b > 0) c = lerp(c, radarCard(px), b);
    if (seen.z > 0) {
        const float2 at = px - pill.xy;
        const float round_ = pill.w, whole = cover(box(at, pill.zw, round_));
        // What is full has a round end, too, and lies within the pill.
        const float right = 2 * pill.z * seen.w - pill.z, reach = 2 * pill.z;
        const float full = cover(box(at - float2(right - reach, 0), float2(reach, pill.w), round_));
        c = lerp(c, lerp(hex(0xe6f7f1), hex(0x8af6d6), min(whole, full)), seen.z * whole);
    }
    return float4(shown(c), 1);
}
#endif
