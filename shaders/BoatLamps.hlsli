// The lenses of the boats' lamps (src/sections/BoatLamps.h). Each glows in the colour that Saltwind gave it, and that
// colour tells which switch it belongs to.
#ifndef CRUISER_BOAT_LAMPS
#define CRUISER_BOAT_LAMPS

#define LAMP_SIDE 1u
#define LAMP_UNDERWATER 2u
#define LAMP_DOCKING 4u
#define LAMP_CABIN 8u
#define LAMP_WHITE 16u
#define LAMP_MAST 32u
#define LAMP_WHITE_AFT 64u
#define LAMP_MAST_AFT 128u
#define LAMP_MAST_AHEAD 256u
#define LAMP_SEARCH 512u

// Degrees from right ahead, positive to starboard. The bearing is taken from the keel, `inset` metres from either side
// lamp, so that both show dead ahead.
float lampBearing(float3 world, float turns, float side, float inset) {
    float s, c;
    sincos(6.2831853*turns, s, c);
    const float2 to = quenchFrame.cameraPos.xz - world.xz;
    return degrees(atan2(dot(to, float2(c, -s)) + side*inset, dot(to, float2(-s, -c))));
}

// A paired fitting identifies its two lenses in the frame of the
// hull so the sectors stay with them when the boat heels or heaves.
float whiteLens(bool mast, float3 world, uint on, float turns) {
    if (!(on & (mast ? LAMP_MAST : LAMP_WHITE))) return 0.0;
    const bool aft = (on & (mast ? LAMP_MAST_AFT : LAMP_WHITE_AFT)) != 0u, ahead = mast && (on & LAMP_MAST_AHEAD) != 0u;
    if (!aft && !ahead) return 1.0;
    const float astern = smoothstep(111.5, 113.5, abs(lampBearing(world, turns, 0.0, 0.0)));
    return aft ? astern : 1.0 - astern;
}

// The share of its full brightness with which the lens shows here (COLREGS 21).
float lampShows(float3 tint, float3 world, uint on, float turns, float inset) {
    if (max(tint.r, tint.g) < .04) return 0.0; // smoked glass without a lamp
    if (tint.r < .3 && tint.b > .8*tint.g) return (on & LAMP_UNDERWATER) ? 1.0 : 0.0;
    if (tint.r < .3 || tint.g < .2) {
        if (!(on & LAMP_SIDE)) return 0.0;
        const float side = tint.r > tint.g ? -1.0 : 1.0;
        const float bearing = side*lampBearing(world, turns, side, inset);
        return smoothstep(-2.0, .5, bearing) * (1.0 - smoothstep(112.5, 115.0, bearing));
    }
    if (tint.b < .55) return (on & LAMP_CABIN) ? 1.0 : 0.0;
    // Pure white is the searchlight. Its reflector sends nearly everything ahead.
    if (min(tint.r, tint.b) > .985)
        return (on & LAMP_SEARCH) ? 1.0 + 9.0*smoothstep(9.0, 2.0, abs(lampBearing(world, turns, 0.0, 0.0))) : 0.0;
    if (tint.b > .96) return (on & LAMP_DOCKING) ? 1.0 : 0.0;
    // A white lamp five metres over the sea is the one on a sailing mast.
    const bool mast = world.y > 5.0;
    return whiteLens(mast, world, on, turns);
}

// A lit lens has the hue of its tint. Some of the models have it darker than others. The red and the green are held back:
// at the radiance of the white lamps the film would turn them orange and cyan.
bool lampIsSide(float3 tint) { return (tint.r < .3 || tint.g < .2) && !(tint.r < .3 && tint.b > .8*tint.g); }
float3 lampColor(float3 tint) {
    const float3 hue = tint / max(max(tint.r, tint.g), max(tint.b, .05));
    return lampIsSide(tint) ? hue * float3(.32, .32, .10) : hue;
}

#endif
