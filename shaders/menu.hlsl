// The main menu's page: white paper with a field of cards on it, thin lines that move slowly in some. It stays while the
// game loads and Start's row fills up. Then the paper turns over in squares, a wave from the left, and the game is on
// their other side.
#include "quench/Bindings.hlsli"
#include "quench/Fullscreen.hlsli"

#if defined(QUENCH_ENTRY_menu_fs)
cbuffer Page : QUENCH_UNIFORM(0) {
    float4 screen;  // pixels, pixels per design point, seconds
    float4 card[14]; // centre and half size in pixels
    float4 kind[14]; // 0: pale and plain, 1: pale with lines, 2: dark, 3: mint
    float4 field;   // of all cards: centre in pixels, their corner radius in pixels, how much of them shows
    float4 row;     // Start's: centre and half size in pixels
    float4 look;    // its corner radius in pixels, how much of its progress shows, the progress, how pale the rest is
    float4 turn;    // square in pixels, seconds since the wave set out, 0, white of an HDR frame (0: SDR)
}
Texture2D<float4> game : QUENCH_TEXTURE(0);
SamplerState linearClamp : QUENCH_SAMPLER(0);

static const float PI = 3.14159265;

float3 hex(uint c) { return float3((c >> 16) & 255, (c >> 8) & 255, c & 255) / 255.0; }
#define PAPER hex(0xfefefe)
#define BRIGHT hex(0x79fae1)
#define TEAL hex(0x15776f)
#define DEEP hex(0x012b32)
#define PALE hex(0xdcf4ee)

float box(float2 p, float2 h, float r) {
    const float2 q = abs(p) - h + r;
    return length(max(q, 0)) + min(max(q.x, q.y), 0) - r;
}
float2 turned(float2 p, float a) {
    const float s = sin(a), c = cos(a);
    return float2(c * p.x - s * p.y, s * p.x + c * p.y);
}
float3 shown(float3 c) { return turn.w > 0 ? pow(c, 2.2) * turn.w : c; }
float shade(float k) { return turn.w > 0 ? pow(k, 2.2) : k; } // of a colour that is shown already
float cover(float d) { return saturate(.5 - d); } // d in pixels

// ---- the cards; p in design points from the middle, `h` half the size, `k` pixels each point
float thin(float d, float k) { return cover(abs(d) * k - .5 * max(1.2 * k, 1)); }

// Lines that keep one shape and flow outwards through it, slowly and always the same way.
float lineField(float2 p, float t) { // one line per whole number
    p = turned(p, .43);
    const float squeeze = lerp(.80, .16, smoothstep(-260, 420, p.x));
    p.y += 24 * sin(p.x * .0052 + .6) + 9 * sin(p.x * .0115 + 2);
    return length(float2(p.x * squeeze, p.y)) / 44 - .06 * t;
}
// The lines of the pale cards are one field behind them all and go on from card to card; p from the middle of all cards.
float3 current(float2 p, float t, float k) {
    const float along = .5 + p.x / 1500, e = .5;
    p -= float2(-60, -400);
    const float f = lineField(p, t);
    const float2 slope = float2(lineField(p + float2(e, 0), t) - f, lineField(p + float2(0, e), t) - f) / e;
    return lerp(PALE, TEAL, lerp(.05, .42, smoothstep(.05, .95, along)) * thin((abs(frac(f) - .5)) / max(length(slope), 1e-4), k));
}
float3 ripples(float2 p, float2 h, float t, float k) { // rings that leave one point
    const float l = length(p - float2(.34, -.06) * h), gap = 27;
    const float seen = smoothstep(0, 40, l) * lerp(1, .16, smoothstep(.1 * h.x, 1.5 * h.x, l));
    return lerp(DEEP, BRIGHT, .55 * seen * thin(abs(frac(l / gap - .10 * t) - .5) * gap, k));
}
float3 swell(float2 p, float2 h, float t, float k) { // nearer and higher from line to line
    float3 c = BRIGHT;
    [unroll] for (int i = 0; i < 9; ++i) {
        const float n = i / 8.0, f = lerp(.026, .013, n), amp = lerp(2, 13, n), x = p.x * f - .22 * t + .55 * i;
        const float d = p.y - h.y * lerp(-.30, .80, n * (.55 + .45 * n)) - amp * sin(x), slope = amp * f * cos(x);
        c = lerp(c, TEAL, lerp(.16, .42, n) * thin(d / sqrt(1 + slope * slope), k));
    }
    return c;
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
    [unroll] for (int i = 0; i < 14; ++i) {
        const float2 at = px - card[i].xy;
        const float seen = field.w * cover(box(at, card[i].zw, field.z));
        if (seen <= 0) continue;
        const float2 p = at / screen.z, h = card[i].zw / screen.z;
        float3 drawn = PALE;
        if (kind[i].x == 1) drawn = current((px - field.xy) / screen.z, screen.w, screen.z);
        else if (kind[i].x == 2) drawn = lerp(BRIGHT, ripples(p, h, screen.w, screen.z), field.w); // out of mint: over paper it is grey
        else if (kind[i].x == 3) drawn = swell(p, h, screen.w, screen.z);
        c = lerp(c, drawn, seen);
    }
    const float2 p = px - row.xy;
    const float3 bar = lerp(lerp(BRIGHT, PALE, look.w), BRIGHT, cover(p.x - row.z * (2 * look.z - 1)));
    return float4(shown(lerp(c, bar, look.y * cover(box(p, row.zw, look.x)))), 1);
}
#endif
