// The net of light that the waves throw at a boat (MaterialDesc::waterLight) stays on the outside of her. The engine asks
// the probes of the screen whether the water that a ray comes from lies in the sun, and they are too coarse for the thin
// walls of a boat: the net ran over the consoles in her cockpit. Here her own gunwale decides. Include this ahead of
// quench/Surface.hlsli and set seaLit in the surface function with waveReach().
#ifndef CRUISER_WAVE_LIGHT_HLSLI
#define CRUISER_WAVE_LIGHT_HLSLI

#include "quench/WaterLight.hlsli"

static float seaLit = 1.0; // 1 on the outside of a boat, 0 inside her

float quenchWaterLightShareOnBoard(float3 N, float3 L) {
    return seaLit > 0.0 ? seaLit*quenchWaterLightShare(N,L) : 0.0;
}
#define quenchWaterLightShare quenchWaterLightShareOnBoard

// Per boat eight stations from her bow aft, evenly spaced: half her width .1 m over the waterline, half her width at the
// gunwale and its height over the waterline, in metres. Measured on Saltwind's hulls at the first level.
#define GUNWALE_BOATS 8
#define GUNWALE_STATIONS 8
// Half her length as in boatwater::Hull, z of the first and the last station, half the width of her house over the gunwale.
static const float4 gunwaleSpan[GUNWALE_BOATS] = {
    float4(2.90,-2.70,1.95,1.00), // Jet 190
    float4(3.20,-2.95,2.35,1.00), // Bowrider
    float4(4.40,-3.90,3.80,0.75), // Angler
    float4(4.60,-6.30,5.95,1.50), // Sport Cruiser
    float4(5.28,-4.30,3.35,1.04), // Squall 33
    float4(3.35,-2.60,2.98,0.60), // Sloop 22
    float4(6.40,-5.40,6.20,0.90), // Thunder
    float4(5.85,-4.80,5.50,1.23), // Gale 38
};
static const float3 gunwales[GUNWALE_BOATS*GUNWALE_STATIONS] = {
    // Jet 190
    float3(0.00, 0.47, 0.80), float3(0.37, 0.93, 0.84), float3(0.86, 1.09, 0.86), float3(1.08, 1.11, 1.00),
    float3(1.12, 1.12, 0.88), float3(1.12, 1.10, 0.90), float3(1.10, 1.12, 0.74), float3(1.07, 1.08, 0.52),
    // Bowrider
    float3(0.00, 0.50, 0.82), float3(0.19, 0.92, 0.96), float3(0.80, 1.12, 1.02), float3(1.02, 1.17, 1.04),
    float3(1.09, 1.19, 1.04), float3(1.11, 1.18, 1.00), float3(1.11, 1.15, 0.86), float3(1.11, 1.10, 0.64),
    // Angler
    float3(0.00, 0.39, 1.50), float3(0.47, 0.98, 1.38), float3(0.93, 1.23, 1.24), float3(1.17, 1.30, 1.12),
    float3(1.23, 1.29, 1.04), float3(1.24, 1.31, 1.00), float3(1.23, 1.33, 0.98), float3(1.22, 1.29, 0.96),
    // Sport Cruiser
    float3(0.00, 0.61, 1.68), float3(1.05, 1.36, 1.52), float3(1.65, 1.76, 1.40), float3(1.83, 2.00, 1.30),
    float3(1.85, 2.03, 1.24), float3(1.82, 2.00, 1.22), float3(1.77, 1.95, 1.20), float3(1.71, 1.86, 1.10),
    // Squall 33
    float3(0.08, 0.66, 0.76), float3(0.73, 1.06, 0.68), float3(1.01, 1.22, 0.62), float3(1.32, 1.31, 0.56),
    float3(1.36, 1.32, 0.54), float3(1.37, 1.32, 0.52), float3(1.38, 1.31, 0.52), float3(1.38, 1.31, 0.52),
    // Sloop 22
    float3(0.18, 0.38, 0.78), float3(0.49, 0.73, 0.70), float3(0.71, 0.96, 0.66), float3(0.85, 1.11, 0.62),
    float3(0.90, 1.16, 0.60), float3(0.87, 1.15, 0.60), float3(0.75, 1.07, 0.60), float3(0.57, 0.92, 0.62),
    // Thunder
    float3(0.07, 0.55, 0.82), float3(0.61, 0.91, 0.86), float3(0.99, 1.10, 0.88), float3(1.16, 1.17, 0.92),
    float3(1.21, 1.26, 0.86), float3(1.22, 1.19, 0.88), float3(1.20, 1.20, 1.00), float3(0.00, 1.11, 0.90),
    // Gale 38
    float3(0.00, 0.95, 1.52), float3(0.98, 1.52, 1.46), float3(1.62, 2.03, 1.34), float3(1.78, 2.09, 1.18),
    float3(1.74, 1.85, 1.04), float3(1.70, 1.81, 1.02), float3(1.66, 1.76, 1.04), float3(1.34, 1.69, 1.10),
};

// p and n: the point and the unit normal in the frame of the boat, boat: MaterialDesc::params[2] (boatwater::reach), L: the
// way to the sun. A boat without a row here is lit all over.
float waveReach(float3 p, float3 n, float4 boat, float3 L) {
    int row = -1;
    for (int k = 0; k < GUNWALE_BOATS; ++k)
        if (abs(boat.x-gunwaleSpan[k].x) < 0.004) row = k;
    if (row < 0) return 1.0;
    const float2 ends = gunwaleSpan[row].yz;
    const float at = (p.z-boat.z-ends.x)/(ends.y-ends.x)*(GUNWALE_STATIONS-1.0);
    if (at <= 0.0 || at >= GUNWALE_STATIONS-1.0) return 1.0;
    const int from = row*GUNWALE_STATIONS+int(at);
    const float3 a = gunwales[from], b = gunwales[from+1], rail = lerp(a,b,frac(at));
    const float over = p.y-boat.w-rail.z;
    const float skin = lerp(rail.x,rail.y,saturate((p.y-boat.w)/rail.z));
    const float inboard = skin-abs(p.x);
    // Her side faces outward, and forward where she narrows to the bow. What faces inward is the inside of it.
    const float narrows = (b.y-a.y)*(GUNWALE_STATIONS-1.0)/(ends.y-ends.x);
    const float faces = dot(normalize(float2(1.0,-narrows)),float2(p.x < 0.0 ? -n.x : n.x,n.z));
    const float side = (1.0-smoothstep(0.0,0.06,inboard))*smoothstep(-0.35,-0.10,faces);
    // The flare lies a little inside the straight line from the waterline to the gunwale. Over the gunwale the light goes on
    // along its way up, so a house further inboard gets it from a greater height on. It ends at the walls of the house,
    // which narrows upward and toward the bow: the net does not go through the windows onto the seats.
    const float3 way = quenchWaterLightWay(L);
    const float climbs = way.y*rsqrt(max(1.0-way.y*way.y,0.01));
    const float flare = 1.0-smoothstep(0.20,0.30,inboard);
    const float wall = gunwaleSpan[row].w*min(1.0,1.03*rail.y/gunwales[row*GUNWALE_STATIONS+4].y)-0.15*max(over,0.0)-0.08;
    const float house = abs(p.x) > wall ? smoothstep(-0.05,0.10,over-max(inboard,0.0)*climbs) : 0.0;
    return max(side,smoothstep(0.05,0.25,faces)*lerp(flare,house,smoothstep(-0.04,0.02,over)));
}

#endif
